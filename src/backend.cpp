#include "backend.h"
#include "essayrule.h"
#include "amendment.h"

#include <QDir>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocale>
#include <algorithm>
#include <cmath>

using namespace planner;

namespace {

constexpr int MaxYears = 10;  // further than that a date is a typing mistake

QString toJson(const QVariantMap &map) {
    return QString::fromUtf8(QJsonDocument(QJsonObject::fromVariantMap(map)).toJson(QJsonDocument::Compact));
}

QString activityName(Activity kind) {
    return kind == Activity::Theory ? "theory" : kind == Activity::Review ? "review" : "questions";
}

constexpr int ReviewMinutes = 12;

} // namespace

Backend::Backend(const QString &folder, Clock *clock, QObject *parent)
    : QObject(parent), m_folder(folder), m_clock(clock), m_backups(folder + "/backups"), m_timer(clock) {
    m_turn.setSingleShot(true);
    connect(&m_turn, &QTimer::timeout, this, &Backend::dayMayHaveTurned);
    m_autosave.setInterval(15000);
    connect(&m_autosave, &QTimer::timeout, this, &Backend::saveSession);
    connect(&m_timer, &StudyTimer::changed, this, [this] {
        saveSession();
        if (m_timer.running())
            m_autosave.start();
        else
            m_autosave.stop();
        buildSession();
        emit sessionChanged();
        // Minutes added to a focus move the end of the day.
        if (m_timer.addedMin() != m_addedShown) {
            m_addedShown = m_timer.addedMin();
            if (m_db) {
                buildToday();
                emit changed();
            }
        }
    });
    connect(&m_timer, &StudyTimer::focusEnded, this, [this](int number, int target, int breakMin) {
        if (m_db)
            setState("focuses", QVariantMap{{"day", openDate().toString(Qt::ISODate)}, {"count", m_timer.focusesToday()}});
        if (m_settings.notifyTimer)
            emit notify(number >= target ? tr("Focuses done") : tr("Focus %1 of %2 done").arg(number).arg(target),
                        m_settings.autoBreak ? tr("%Ln min break", "", breakMin) : tr("Space starts the next focus."),
                        m_settings.sound);
        // A focus that ran past 04:00 was holding the day open.
        if (m_clock->today() != m_openedOn)
            dayMayHaveTurned();
    });
    connect(&m_timer, &StudyTimer::breakEnded, this, [this](int next, bool finished) {
        // The task's focuses are over and nothing else is planned today (a
        // day pulled one by one from "Study more"): the day is done, not
        // waiting for a next task.
        if (m_settings.notifyTimer)
            emit notify(tr("Break over"), !finished ? tr("Ready for focus %1.").arg(next) : moreToday() ? tr("Ready for the next task.")
                                                                                                : tr("Nothing else planned today. More in Study more, if you want."),
                        m_settings.sound);
    });
    connect(&m_timer, &StudyTimer::nudge, this, [this](bool paused) {
        if (!paused && !moreToday())
            return;
        if (m_settings.notifyTimer)
            emit notify(paused ? tr("Still paused") : tr("The next focus is waiting"), m_sessionView["title"].toString(), false);
    });
}

Backend::~Backend() { m_timer.disconnect(this); }

bool Backend::subjectIsWeak(int subject) const {
    for (int s = 0; s < m_loaded.subjects.size(); ++s)
        if (m_loaded.subjects[s].id == subject)
            return isWeak(m_loaded.state, s);
    return false;
}

// Whether today still has a planned task besides the one on the clock.
bool Backend::moreToday() const {
    if (!m_db)
        return false;
    return !m_db->value("SELECT 1 FROM tasks WHERE planned_on = ? AND status = 'planned' AND id <> ? LIMIT 1",
                        {openDate().toString(Qt::ISODate), m_timer.taskId()}).isNull();
}

// --- opening, the day, and the one way to change things

void Backend::open() {
    m_failure.clear();
    m_store.reset();
    m_db.reset();
    m_plan = 0;
    try {
        if (!QDir().mkpath(m_folder))
            throw DatabaseError("can't create " + m_folder);
        // Study data is nobody else's business.
        QFile::setPermissions(m_folder, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
        auto db = std::make_unique<Database>(m_folder + "/omastudy.db");
        db->open();
        m_db = std::move(db);
        m_store = std::make_unique<Store>(*m_db);
        m_openedOn = QDate::fromString(state("openedOn").toString(), Qt::ISODate);
        if (!m_backups.hasDaily(m_clock->today()) && m_db->value("SELECT COUNT(*) FROM plans").toInt() > 0)
            m_backups.makeDaily(*m_db, m_clock->today());
    } catch (const DatabaseError &error) {
        if (!m_db) {
            m_failure = error.kind == DatabaseError::Newer ? "newer" : error.kind == DatabaseError::Damaged ? "damaged" : "failed";
            qWarning("%s", error.what());
            emit changed();
            return;
        }
        setNotice("backup", tr("Today's backup failed: %1").arg(QString::fromUtf8(error.what())));
    }
    applyRhythm();

    // A session left open comes back paused.
    const Row session = m_db->row("SELECT * FROM active_session");
    if (!session.isEmpty()) {
        StudyTimer::State s;
        s.task = session["task_id"].toInt();
        s.topic = session["topic_id"].toInt();
        s.kind = session["kind"].toString();
        s.day = QDate::fromString(session["study_on"].toString(), Qt::ISODate);
        s.startedAt = session["started_at"].toLongLong();
        s.focusSecs = session["focus_secs"].toInt();
        s.pomodoro = session["timer_mode"] == "pomodoro";
        s.phase = StudyTimer::Phase(QStringList{"focus", "break", "long_break", "waiting"}.indexOf(session["phase"].toString()));
        s.phaseSecs = session["phase_secs"].toInt();
        s.phaseLength = session["phase_len_secs"].toInt();
        s.focusNumber = session["focus_number"].toInt();
        const Row task = m_db->row("SELECT kind, planned_on, planned_focus_count FROM tasks WHERE id = ?", {s.task});
        s.target = qMax(1, task["planned_focus_count"].toInt());
        if (task["kind"] == "review")
            s.target = qMax(1, reviewFocuses(m_settings.study, m_db->value("SELECT COUNT(*) FROM tasks WHERE kind = 'review' "
                "AND planned_on = ? AND status IN ('planned','done')", {task["planned_on"]}).toInt()));
        m_timer.restore(s);
    }
    dayMayHaveTurned();
    m_restartReason = state("restart").toString();
    restartIfNeeded();
}

void Backend::setLogging(bool open) {
    m_logging = open;
    if (!open && m_db && m_clock->today() != openDate())
        dayMayHaveTurned();
}

void Backend::applyRhythm() {
    m_settings = Settings::load(*m_db);
    const Config &c = m_settings.study;
    m_timer.setRhythm({c.focusMin, c.breakMin, c.longBreakMin, c.longEvery, m_settings.autoBreak, m_settings.autoFocus});
    const QVariantMap done = state("focuses").toMap();
    m_timer.setFocusesToday(done["day"].toString() == openDate().toString(Qt::ISODate) ? done["count"].toInt() : 0);
}

void Backend::dayMayHaveTurned() {
    if (!m_db)
        return;
    m_turn.start(int(qMin<qint64>(m_clock->msToTurn(), 24 * 3600 * 1000)));
    const QDate today = m_clock->today();
    if (m_logging) {  // the form closes first, or its session would be written twice
        m_turn.start(30000);
        return;
    }
    if (m_timer.active() && m_timer.state().day != today) {
        if (m_timer.focusing()) {  // the focus under way finishes first (A23)
            m_turn.start(30000);
            return;
        }
        endSession(true);
    }
    openDay();
    applyRhythm();
    reload();
}

// Today is built once, the first time the app sees it, and stays put (T34).
void Backend::openDay() {
    const QDate today = m_clock->today();
    const QString date = today.toString(Qt::ISODate);
    m_plan = m_db->value("SELECT id FROM plans WHERE is_active = 1").toInt();
    const QDate before = m_openedOn;
    try {
        m_db->begin();
        if (m_openedOn.isValid() && m_openedOn < today)
            closeDays(today.addDays(-1));
        const bool fresh = m_openedOn != today;
        m_openedOn = today;
        if (m_plan && fresh) {
            // The clock went back: the day that was closed is open again.
            m_db->run("UPDATE tasks SET status = 'planned', closed_at = NULL WHERE status = 'missed' AND planned_on = ? AND NOT EXISTS("
                      "SELECT 1 FROM sessions WHERE task_id = tasks.id)", {date});
            m_db->run("DELETE FROM tasks WHERE status = 'planned' AND is_pinned = 0 AND planned_on > ?", {date});
            m_db->run("DELETE FROM study_days WHERE day_on >= ?", {date});
            loadState();
            m_store->refill(m_plan, m_loaded.state, todayNumber(), "queue_low");
            fillToday();
        }
        m_db->run("INSERT INTO app_state VALUES('openedOn', ?) ON CONFLICT(key) DO UPDATE SET value = excluded.value",
                  {"\"" + date + "\""});
        m_db->commit();
        if (fresh)
            m_db->clearHistory();
    } catch (const DatabaseError &error) {
        m_db->rollback();
        m_openedOn = before;  // or the next try would find nothing to do
        setNotice("error", tr("Couldn't open the day: %1").arg(QString::fromUtf8(error.what())));
    }
}

// Writes what each past day was meant to be, for the streak, and lets go of
// what wasn't done: nothing piles up (T39).
void Backend::closeDays(const QDate &last) {
    int missed = 0;
    if (m_plan)
        loadState();
    for (QDate day = m_openedOn; day <= last; day = day.addDays(1)) {
        const QString date = day.toString(Qt::ISODate);
        const Day number = Day(day.toJulianDay());
        int planned = 0;
        if (day == m_openedOn) {
            planned = m_db->value("SELECT COALESCE(SUM(planned_focus_count), 0) FROM tasks WHERE planned_on = ? "
                                  "AND status IN ('planned','done') AND " + counted(), {date}).toInt();
            planned += reviewFocuses(m_settings.study, m_db->value("SELECT COUNT(*) FROM tasks WHERE planned_on = ? AND "
                                                                   "kind = 'review' AND status IN ('planned','done')", {date}).toInt());
        } else if (m_plan && number >= m_loaded.state.start && phase(m_loaded.state, number) != Phase::Over) {
            planned = capacity(m_loaded.state, number);
        }
        DayKind kind = m_settings.study.weekKind[number % 7];
        if (m_plan && number < m_loaded.state.start)
            planned = 0;
        if (m_plan && phase(m_loaded.state, number) == Phase::Eve)
            kind = DayKind::Light;
        const int done = m_db->value("SELECT COALESCE(SUM(focus_secs), 0) FROM sessions WHERE study_on = ?", {date}).toInt();
        if (kind != DayKind::Light && kind != DayKind::Off && planned > 0 && done == 0)
            ++missed;
        if (m_db->value("SELECT 1 FROM study_days WHERE day_on = ?", {date}).isNull())
            m_db->insert("study_days", {{"day_on", date}, {"planned_focus_count", planned},
                                        {"kind", QStringList{"normal", "mock", "light", "off"}[int(kind)]}});
    }
    m_db->run("UPDATE tasks SET status = 'missed', closed_at = ?, is_pinned = 0 WHERE status = 'planned' AND planned_on <= ?",
              {m_clock->secs(), last.toString(Qt::ISODate)});
    if (missed > 0 && m_plan) {
        const int due = m_db->value("SELECT COUNT(*) FROM topic_memory WHERE due_on < ?",
                                    {m_clock->today().toString(Qt::ISODate)}).toInt();
        // The days in a row without study up to yesterday, not only those since
        // the app last looked: it may have been open on the days missed.
        int run = 0;
        for (QDate day = m_clock->today().addDays(-1); run < 400; day = day.addDays(-1)) {
            const Row kept = m_db->row("SELECT kind, planned_focus_count FROM study_days WHERE day_on = ?", {day.toString(Qt::ISODate)});
            if (kept.isEmpty())
                break;
            if (m_db->value("SELECT COALESCE(SUM(focus_secs), 0) FROM sessions WHERE study_on = ?", {day.toString(Qt::ISODate)}).toInt() > 0)
                break;
            if (kept["kind"] != "light" && kept["kind"] != "off" && kept["planned_focus_count"].toInt() > 0)
                ++run;
        }
        QString text = tr("%Ln days without studying. The cycle goes on from where it stopped.", "", qMax(missed, run));
        if (due > 0)
            text += " " + tr("%Ln reviews are due.", "", due);
        setNotice("back", text);
    } else if (m_notice.value("code") == "back") {
        // It speaks of the day of the return only: the next day it goes.
        m_notice.clear();
        emit noticeChanged();
    }
}

bool Backend::perform(const QString &label, const std::function<void()> &change, const QString &message) {
    if (!m_db)
        return false;
    try {
        m_db->begin();
        m_db->beginGroup(label);
        change();
        m_db->endGroup();
        m_db->commit();
    } catch (const DatabaseError &error) {
        m_db->rollback();
        m_db->dropGroup();
        setNotice("error", tr("Nothing was changed: %1").arg(QString::fromUtf8(error.what())));
        reload();
        return false;
    }
    reload();
    if (!message.isEmpty())
        emit toast(message, true);
    return true;
}

// The reason goes first, so that what the change shows already knows of it,
// and goes back if nothing changed.
bool Backend::performThenRestart(const QString &why, const QString &label, const std::function<void()> &change, const QString &message) {
    const QString before = m_restartReason;
    needRestart(why);
    const bool ok = perform(label, change, message);
    if (!ok)
        needRestart(before);
    return ok;
}

void Backend::undo() {
    if (!canUndo())
        return;
    const QString label = m_db->undoLabel();
    try {
        m_db->undo();
        // The session under way must not lose its task (A17).
        if (m_timer.active() && m_timer.taskId()
            && m_db->value("SELECT 1 FROM tasks WHERE id = ? AND status = 'planned'", {m_timer.taskId()}).isNull()) {
            m_db->redo();
            emit toast(tr("Log or discard the current session first."), false);
            return;
        }
        applyRhythm();
        if (m_visiting && m_db->undoDepth() <= m_visitDepth)
            needRestart({});
        reload();
        emit toast(tr("Undone: %1").arg(label), false);
        emit settingsSaved();
    } catch (const DatabaseError &error) {
        if (QString::fromUtf8(error.what()).contains("imports_one_open")) {
            emit toast(tr("Give up the other import first: undoing this one opens it again."), false);
            return;
        }
        setNotice("error", tr("Nothing was changed: %1").arg(QString::fromUtf8(error.what())));
    }
}

void Backend::redo() {
    if (!canRedo())
        return;
    try {
        m_db->redo();
        applyRhythm();
        reload();
        emit toast(tr("Redone: %1").arg(m_db->undoLabel()), true);
        emit settingsSaved();
    } catch (const DatabaseError &error) {
        setNotice("error", tr("Nothing was changed: %1").arg(QString::fromUtf8(error.what())));
    }
}

void Backend::setNotice(const QString &code, const QString &text, const QString &action) {
    m_notice = {{"code", code}, {"text", text}, {"action", action}};
    emit noticeChanged();
}

void Backend::dismissNotice() {
    m_notice.clear();
    emit noticeChanged();
}

QVariantList Backend::newAchievements() {
    QVariantList fresh;
    if (!m_db)
        return fresh;
    const QVariant before = state("achievementsSeen");
    QStringList seen = before.toStringList();
    bool grew = false;
    for (const QVariant &one : m_progressView.value("achievements").toList()) {
        const QVariantMap a = one.toMap();
        const QString code = a.value("code").toString();
        if (!a.value("earned").toBool() || seen.contains(code))
            continue;
        seen << code;
        grew = true;
        if (before.isValid())
            fresh << a;
    }
    if (grew || !before.isValid())
        setState("achievementsSeen", seen);
    return fresh;
}

QVariant Backend::state(const QString &key) const {
    if (!m_db)
        return {};
    const QString text = m_db->value("SELECT value FROM app_state WHERE key = ?", {key}).toString();
    return text.isEmpty() ? QVariant() : QJsonDocument::fromJson("[" + text.toUtf8() + "]").toVariant().toList().value(0);
}

void Backend::setState(const QString &key, const QVariant &value) {
    if (!m_db)
        return;
    const QByteArray text = QJsonDocument(QJsonArray{QJsonValue::fromVariant(value)}).toJson(QJsonDocument::Compact);
    try {
    m_db->run("INSERT INTO app_state VALUES(?, ?) ON CONFLICT(key) DO UPDATE SET value = excluded.value",
              {key, QString::fromUtf8(text.mid(1, text.size() - 2))});
    } catch (const DatabaseError &error) {
        qWarning("%s", error.what());
    }
}

void Backend::shutdown() {
    if (!m_db)
        return;
    setVisiting(false);
    m_timer.pause();
    saveSession();
}

// --- the state behind the views

void Backend::loadState() {
    m_loaded = m_store->load(m_plan, m_settings);
    // A goal whose own exam is over has nothing left to be kept for.
    if (const Row goal = goalRow(); !goal["exam_on"].isNull() && goal["exam_on"].toString() < Store::iso(todayNumber()))
        m_loaded.state.kept.clear();
    Foundation &base = m_loaded.state.base;
    base.week = todayNumber() - todayNumber() % 7;
    base.done = int(std::lround(m_db->value("SELECT COALESCE(SUM(focus_secs), 0) FROM sessions WHERE kind = 'lesson' AND study_on >= ?", {Store::iso(base.week)}).toInt()
                                / 60. / m_settings.study.focusMin));
}

void Backend::refresh() {
    if (m_db)
        reload();
}

void Backend::reload() {
    m_plan = m_db->value("SELECT id FROM plans WHERE is_active = 1").toInt();
    if (m_plan) {
        loadState();
        const Day now = todayNumber();
        const State ahead = afterToday();
        const int days = m_loaded.state.exam > now ? std::clamp(m_loaded.state.exam - now, 28, 500) : 28;
        m_forecast = forecast(ahead, now + 1, days);
        m_fit = fit(m_loaded.state, now);
    } else {
        m_loaded = {};
        m_forecast = {};
        m_fit = {};
    }
    buildCycle();
    buildToday();
    buildWeek();
    buildSyllabus();
    buildLessons();
    buildProgress();
    buildSession();
    buildComeback();
    emit changed();
    emit sessionChanged();
}

// The plan as it will be once the rest of today is done.
State Backend::afterToday() const {
    const Day now = todayNumber();
    State ahead = m_loaded.state;
    for (const Row &row : m_db->rows("SELECT topic_id, turn_id, kind, planned_focus_count FROM tasks WHERE plan_id = ? AND "
                                     "planned_on = ? AND status = 'planned' ORDER BY position", {m_plan, Store::iso(now)})) {
        const int topic = m_loaded.topicIndex.value(row["topic_id"].toInt(), -1);
        if (topic < 0) {
            ahead.kept.removeIf([&](const Kept &one) { return one.id == row["topic_id"].toInt(); });
            continue;
        }
        const QString kind = row["kind"].toString();
        const Task task{kind == "theory" ? Activity::Theory : kind == "review" ? Activity::Review : Activity::Questions,
                        topic, row["planned_focus_count"].toInt(), row["turn_id"].toInt(), false, false};
        record(ahead, now, task, task.focuses * ahead.config.focusMin,
               task.kind == Activity::Theory ? 0 : task.kind == Activity::Review ? 7 : 14 * task.focuses,
               ahead.topics[topic].mastery(), 3);
    }
    // Tomorrow on, what today holds of these has had its turn.
    ahead.base.done += m_db->value("SELECT COALESCE(SUM(planned_focus_count), 0) FROM tasks WHERE kind = 'lesson' AND status = 'planned' AND planned_on = ?",
                                   {Store::iso(now)}).toInt();
    if (!m_db->value("SELECT 1 FROM tasks WHERE kind = 'essay' AND status = 'planned' AND planned_on = ? AND plan_id = ?", {Store::iso(now), m_plan}).isNull())
        ahead.essays.last = now;
    if (!m_db->value("SELECT 1 FROM tasks WHERE kind = 'practice' AND status = 'planned' AND planned_on = ? AND plan_id = ?", {Store::iso(now), m_plan}).isNull())
        ahead.practice.removeIf([&](Day due) { return due <= now; });
    if (!m_db->value("SELECT 1 FROM tasks WHERE kind = 'mock' AND status = 'planned' AND planned_on = ? AND plan_id = ?", {Store::iso(now), m_plan}).isNull())
        ahead.mocks.last = now;
    return ahead;
}

// What today already holds, so that a new task doesn't repeat it. A topic may
// come back on the same day until its first review is scheduled.
Used Backend::usedToday(const State &ahead) const {
    Used used;
    for (const Row &row : m_db->rows("SELECT * FROM tasks WHERE planned_on = ? AND plan_id = ?", {Store::iso(todayNumber()), m_plan})) {
        const int turn = row["turn_id"].toInt(), topic = m_loaded.topicIndex.value(row["topic_id"].toInt(), -1);
        if (turn)
            used.turns << turn;
        used.mock = used.mock || row["kind"] == "mock";
        used.practice = used.practice || row["kind"] == "practice";
        used.essay = used.essay || row["kind"] == "essay";
        used.lesson = used.lesson || row["kind"] == "lesson";
        if (topic < 0 && row["kind"] == "review")
            used.kept << row["topic_id"].toInt();
        if (row["status"] == "skipped") {
            if (topic >= 0 && row["kind"] == "review")
                used.topics << topic;  // postponed means not today
            continue;
        }
        if (topic >= 0) {
            if (ahead.topics[topic].memory || ahead.topics[topic].reinforceMin > 0)
                used.topics << topic;
            if (row["kind"] != "review")
                used.subjects[m_loaded.state.topics[topic].subject] += row["planned_focus_count"].toInt();
        }
        if (row["kind"] != "lesson" || m_settings.study.baseCounts)
            used.focuses += row["planned_focus_count"].toInt();
        used.reviews += row["kind"] == "review";
    }
    used.focuses += reviewFocuses(m_settings.study, used.reviews);
    return used;
}

QSet<int> Backend::turnsInUse() const {
    QSet<int> turns;
    for (const Row &row : m_db->rows("SELECT turn_id FROM tasks WHERE turn_id IS NOT NULL AND status = 'planned'"))
        turns << row["turn_id"].toInt();
    return turns;
}

int Backend::addTask(const Task &task, Day day, int position, const State &state) {
    const Topic &topic = state.topics[task.topic];
    const Status now = status(topic);
    QString code;
    QVariantMap args;
    if (task.kind == Activity::Review) {
        code = topic.dueOn > day ? "soon" : "due";
        args["days"] = day - topic.reviewedOn;
    } else if (task.kind == Activity::Theory) {
        code = topic.reinforceMin > 0 ? (topic.failStreak >= FailLimit ? "reinforce" : "asked") : now == Status::Studying ? "continue" : task.weak ? "new_weak" : "new";
        // Theory again after a reinforcement that didn't hold: reading once
        // more is unlikely to help, another way of studying might.
        if (code == "reinforce" && topic.reinforcedOn != NoDay)
            args["again"] = true;
    } else {
        code = topic.memory ? "practice" : topic.theoryGoal == 0 ? "known" : "fix";
        if (code == "fix")
            args["topic"] = topic.id;
    }
    if (task.pinned)
        args["pinned"] = true;
    const int focuses = task.kind == Activity::Review ? 0 : task.focuses;
    return m_db->insert("tasks", {{"plan_id", m_plan}, {"topic_id", topic.id}, {"turn_id", task.turn > 0 ? task.turn : QVariant()},
                                  {"kind", activityName(task.kind)}, {"planned_on", Store::iso(day)}, {"position", position},
                                  {"planned_min", focuses ? focuses * state.config.focusMin : ReviewMinutes},
                                  {"planned_focus_count", focuses}, {"is_pinned", task.pinned}, {"reason_code", code},
                                  {"reason_args", toJson(args)}});
}

void Backend::addKept(const QList<int> &topics, int &position) {
    const QString goal = goalRow()["name"].toString();
    for (int topic : topics)
        m_db->insert("tasks", {{"plan_id", m_plan}, {"topic_id", topic}, {"kind", "review"}, {"planned_on", Store::iso(todayNumber())}, {"position", ++position},
                               {"planned_min", ReviewMinutes}, {"planned_focus_count", 0}, {"reason_code", "kept"}, {"reason_args", toJson({{"goal", goal}})}});
}

Row Backend::goalRow() const { return m_db->row("SELECT * FROM plans WHERE is_goal = 1 AND archived_at IS NULL LIMIT 1"); }

// There is always one, while there is a plan: the focus, when nothing else is.
void Backend::settleGoal() {
    if (goalRow().isEmpty()) {
        m_db->run("UPDATE plans SET is_goal = 0 WHERE is_goal = 1");
        m_db->run("UPDATE plans SET is_goal = 1 WHERE is_active = 1");
    }
}

bool Backend::setGoal(int id) {
    if (!m_db || m_db->value("SELECT 1 FROM plans WHERE id = ? AND archived_at IS NULL", {id}).isNull())
        return false;
    return perform(tr("final goal"), [&] {
        m_db->run("UPDATE plans SET is_goal = 0 WHERE is_goal = 1");
        m_db->update("plans", id, {{"is_goal", 1}});
    }, tr("It is the final goal now."));
}

void Backend::buildComeback() {
    m_comeback.clear();
    if (!m_plan)
        return;
    const Row now = m_db->row("SELECT * FROM plans WHERE id = ?", {m_plan}), goal = goalRow();
    const QString today = Store::iso(todayNumber());
    if (goal.isEmpty() || goal["id"] == now["id"])
        return;
    m_comeback = {{"goal", goal["id"]}, {"goalName", goal["name"]}, {"plan", m_plan}, {"name", now["name"]}, {"due", false}};
    if (now["exam_on"].isNull() || now["exam_on"].toString() >= today)
        return;
    m_comeback["due"] = true;
    m_comeback["ask"] = state("comebackLater").toString() < today;
}

bool Backend::comeBack() {
    if (!m_comeback["due"].toBool())
        return false;
    if (m_timer.active()) {
        emit toast(tr("Finish the current task first."), false);
        return false;
    }
    const int over = m_plan;
    const QString goal = m_comeback["goalName"].toString();
    return perform(tr("back to the goal"), [&] {
        switchTo(m_comeback["goal"].toInt());
        m_db->update("plans", over, {{"archived_at", m_clock->secs()}});
    }, tr("The focus is “%1” again.").arg(goal));
}

// "Not now" is for today: with the exam over, this plan has nothing to offer.
void Backend::comeBackLater() {
    setState("comebackLater", Store::iso(todayNumber()));
    buildComeback();
    emit changed();
}

// Builds what is left of today from the state just loaded.
void Backend::fillToday() {
    const Day now = todayNumber();
    const QString date = Store::iso(now);
    // A pinned task was a promise of a day; now it becomes a real one.
    m_db->run("DELETE FROM tasks WHERE planned_on = ? AND status = 'planned' AND is_pinned = 1", {date});
    int position = m_db->value("SELECT COALESCE(MAX(position), 0) FROM tasks WHERE planned_on = ?", {date}).toInt();
    addExtras(position);
    State ahead = afterToday();
    Used used = usedToday(ahead);
    used.mock = used.lesson = used.essay = used.practice = true;  // decided just above
    QList<int> kept;
    const QList<Task> tasks = buildDay(ahead, now, used, &kept);
    addKept(kept, position);
    for (const Task &task : tasks) {
        addTask(task, now, ++position, ahead);
        if (task.kind == Activity::Theory)  // the next one on it continues, rather than starts
            ahead.topics[task.topic].theoryMin += task.focuses * ahead.config.focusMin;
    }
}

// Planned tasks of topics that left the plan have nothing to stand on.
void Backend::dropOrphans() {
    m_db->run("DELETE FROM tasks WHERE status = 'planned' AND plan_id = ? AND kind <> 'lesson' AND reason_code <> 'kept' AND topic_id NOT IN (SELECT t.topic_id FROM "
              "syllabus_item_topics t JOIN syllabus_items i ON i.id = t.item_id JOIN plan_subjects ps ON ps.id = i.plan_subject_id "
              "WHERE ps.plan_id = ? AND i.removed_at IS NULL)", {m_plan, m_plan});
}

// Kept in the database too, so a crash on the way out doesn't lose it.
void Backend::needRestart(const QString &reason) {
    if (reason == m_restartReason)
        return;
    m_restartReason = reason;
    setState("restart", reason);
}

void Backend::setVisiting(bool visiting) {
    if (visiting == m_visiting || !m_db)
        return;
    m_visiting = visiting;
    if (visiting) {
        m_visitDepth = m_db->undoDepth();
        return;
    }
    restartIfNeeded();
    if (m_db->undoDepth() - m_visitDepth > 1)
        m_db->mergeFrom(m_visitDepth, tr("changes to the plan"));
    emit changed();
}

// The queue starts over once, after the last change (T51), and today is left
// alone unless it is empty.
void Backend::restartIfNeeded() {
    if (!m_plan || m_restartReason.isEmpty())
        return;
    const QString why = m_restartReason;
    needRestart({});
    const int depth = m_db->undoDepth();
    if (!perform(tr("changes to the plan"), [&] {
            dropOrphans();
            loadState();
            m_store->restartCycle(m_plan, m_loaded, todayNumber(), why, turnsInUse());
            loadState();
            noticeSettled();
            if (m_db->value("SELECT 1 FROM tasks WHERE planned_on = ? AND plan_id = ? LIMIT 1", {Store::iso(todayNumber()), m_plan}).isNull())
                fillToday();
        }))
        return;
    // The new queue is undone with the change that asked for it.
    if (depth > 0 && m_db->undoDepth() > depth)
        m_db->mergeFrom(depth - 1, tr("changes to the plan"));
    if (m_loaded.state.cycle > 1)
        emit toast(tr("New cycle, from tomorrow."), true);
}

// --- turns

int Backend::nextTurnOf(int subject) const {
    const QSet<int> busy = turnsInUse();
    for (const Turn &turn : m_loaded.state.queue)
        if (turn.subject == subject && !busy.contains(turn.id))
            return turn.id;
    return 0;
}

void Backend::consumeTurn(int turn, int focuses, bool skipped) {
    if (!turn)
        return;
    m_db->run("UPDATE cycle_turns SET done_count = MIN(focus_count, done_count + ?) WHERE id = ?", {focuses, turn});
    m_db->run("UPDATE cycle_turns SET status = ? WHERE id = ? AND done_count >= focus_count", {skipped ? "skipped" : "done", turn});
}

void Backend::giveBackTurn(int turn, int focuses) {
    if (turn)
        m_db->run("UPDATE cycle_turns SET done_count = MAX(0, done_count - ?), status = 'waiting' WHERE id = ?", {focuses, turn});
}

void Backend::toFront(int turn) {
    if (turn)
        m_db->run("UPDATE cycle_turns SET position = (SELECT MIN(t.position) - 1 FROM cycle_turns t JOIN cycles c ON c.id = t.cycle_id "
                  "WHERE c.plan_id = ?) WHERE id = ?", {m_plan, turn});
}

// --- the session

bool Backend::startTask(int id) {
    if (!m_db)
        return false;
    if (m_timer.active()) {
        // A review handed the focus but not begun yet lets another task go first.
        if (!switchable(id)) {
            emit toast(tr("Finish the current task first."), false);
            return false;
        }
        m_timer.stop();
    }
    if (m_clock->today() != openDate())
        dayMayHaveTurned();
    const Row task = m_db->row("SELECT * FROM tasks WHERE id = ? AND status = 'planned' AND planned_on = ?",
                               {id, Store::iso(todayNumber())});
    if (task.isEmpty())
        return false;
    int target = task["planned_focus_count"].toInt();
    if (task["kind"] == "review")
        target = reviewFocuses(m_settings.study, m_db->value("SELECT COUNT(*) FROM tasks WHERE planned_on = ? AND kind = 'review' "
                                                             "AND status = 'planned'", {task["planned_on"]}).toInt());
    // A mock exam runs like the exam: no breaks.
    m_timer.start(id, task["topic_id"].toInt(), task["kind"].toString(), target, m_settings.pomodoro && task["kind"] != "mock" && task["kind"] != "essay");
    return true;
}

bool Backend::switchable(int task) {
    return m_timer.active() && task && task != m_timer.taskId() && m_timer.state().kind == "review" && m_timer.state().focusSecs < 60;
}

void Backend::space(int task) {
    if (m_timer.active())
        m_timer.toggle();
    else if (task)
        startTask(task);
    else
        emit toast(tr("No task under way."), false);
}

void Backend::saveSession() {
    if (!m_db || !m_db->isOpen())
        return;
    try {
        if (!m_timer.active()) {
            m_db->run("DELETE FROM active_session");
            return;
        }
        const StudyTimer::State s = m_timer.state();
        if (!m_timer.active())
            return;
        m_db->run("INSERT INTO active_session(id, task_id, topic_id, kind, study_on, started_at, saved_at, focus_secs, timer_mode, "
                  "phase, phase_secs, phase_len_secs, focus_number, is_paused) VALUES(1, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?) "
                  "ON CONFLICT(id) DO UPDATE SET task_id = excluded.task_id, topic_id = excluded.topic_id, kind = excluded.kind, "
                  "study_on = excluded.study_on, started_at = excluded.started_at, saved_at = excluded.saved_at, "
                  "focus_secs = excluded.focus_secs, timer_mode = excluded.timer_mode, phase = excluded.phase, "
                  "phase_secs = excluded.phase_secs, phase_len_secs = excluded.phase_len_secs, "
                  "focus_number = excluded.focus_number, is_paused = excluded.is_paused",
                  {s.task ? s.task : QVariant(), s.topic ? s.topic : QVariant(), s.kind, s.day.toString(Qt::ISODate), s.startedAt, m_clock->secs(), s.focusSecs,
                   s.pomodoro ? "pomodoro" : "free", m_timer.phaseName(), s.phaseSecs, s.phaseLength ? s.phaseLength : QVariant(),
                   s.focusNumber, s.paused});
    } catch (const DatabaseError &error) {
        setNotice("error", tr("The session isn't being saved: %1").arg(QString::fromUtf8(error.what())));
    }
}

// Ends the session at the turn of the day: the minutes count, nothing is
// rated, and the turn stays in the queue (A23).
void Backend::endSession(bool log) {
    const StudyTimer::State s = m_timer.state();
    m_timer.stop();
    if (!log || s.focusSecs < 60)
        return;
    try {
        m_db->begin();
        m_db->insert("sessions", {{"task_id", s.task ? s.task : QVariant()}, {"plan_id", m_plan ? m_plan : QVariant()},
                                  {"topic_id", s.topic ? s.topic : QVariant()}, {"kind", s.kind}, {"study_on", s.day.toString(Qt::ISODate)},
                                  {"started_at", s.startedAt}, {"ended_at", m_clock->secs()}, {"focus_secs", s.focusSecs},
                                  {"timer_mode", s.pomodoro ? "pomodoro" : "free"}});
        if (s.topic)
            m_store->rebuild(s.topic);
        m_db->commit();
        setNotice("turned", tr("Yesterday's session was closed with %1 of focus.").arg(duration(s.focusSecs / 60)));
    } catch (const DatabaseError &error) {
        m_db->rollback();
        setNotice("error", tr("Nothing was changed: %1").arg(QString::fromUtf8(error.what())));
    }
}

void Backend::discardSession() {
    if (!m_timer.active())
        return;
    const StudyTimer::State s = m_timer.state();
    m_timer.stop();
    emit toast(tr("%1 discarded.").arg(duration(s.focusSecs / 60)), false);
    if (m_clock->today() != openDate())
        dayMayHaveTurned();
    else
        reload();
}

// --- logging

QVariantMap Backend::formFor(int topicId, const QString &kind) const {
    const Row topic = m_db->row("SELECT t.name, t.theory_done_on, t.note, s.name AS subject, m.theory_done_min, m.practice_done_min, "
                                "m.reinforce_min, m.stability, m.last_reviewed_on FROM topics t JOIN subjects s ON s.id = t.subject_id "
                                "LEFT JOIN topic_memory m ON m.topic_id = t.id WHERE t.id = ?", {topicId});
    const bool mock = !topicId;
    return {{"task", 0}, {"session", 0}, {"topic", topicId}, {"title", mock ? kindName(kind) : topic["name"]}, {"subject", topic["subject"]},
            {"kind", kind}, {"kindName", kindName(kind)}, {"date", openDate().toString(Qt::ISODate)}, {"minutes", 0},
            {"secs", 0}, {"correct", 0}, {"wrong", 0}, {"blank", 0}, {"rating", 0},
            {"reinforce", topic["reinforce_min"].toInt()}, {"theoryDone", kind == "lesson"}, {"manual", true}, {"note", topic["note"].toString()}};
}

QVariantMap Backend::logForm(int id) {
    const Row task = m_db->row("SELECT * FROM tasks WHERE id = ?", {id});
    if (task.isEmpty())
        return {};
    if (task["status"] == "done") {
        const int session = m_db->value("SELECT id FROM sessions WHERE task_id = ? ORDER BY id DESC LIMIT 1", {id}).toInt();
        return session ? logFormForSession(session) : QVariantMap();
    }
    QVariantMap form = formFor(task["topic_id"].toInt(), task["kind"].toString());
    form["task"] = id;
    form["date"] = task["planned_on"];
    if (m_timer.active() && m_timer.taskId() == id) {
        const int secs = m_timer.state().focusSecs;
        form["secs"] = secs;
        form["minutes"] = qMax(1, int(std::lround(secs / 60.0)));
        form["manual"] = false;
    } else {
        form["minutes"] = task["planned_min"];
    }
    const int topic = m_loaded.topicIndex.value(task["topic_id"].toInt(), -1);
    if (topic >= 0) {
        const Topic &t = m_loaded.state.topics[topic];
        const int goal = m_loaded.state.depth.value(topic, Depth::Complete) == Depth::Essential ? qMin(25, t.theoryGoal) : t.theoryGoal;
        // Reaching the goal makes it likely over; the window asks rather
        // than ticks it (goalReached), so only the user says so.
        form["theoryDone"] = t.theoryDone || t.theoryMin + form["minutes"].toInt() >= goal;
        form["theoryGoal"] = goal;
        form["goalReached"] = !t.theoryDone && goal > 0 && t.theoryMin + form["minutes"].toInt() >= goal;
    }
    return form;
}

QVariantMap Backend::logFormForTopic(int topic) {
    const int index = m_loaded.topicIndex.value(topic, -1);
    QString kind = "questions";
    if (index >= 0) {
        const Topic &t = m_loaded.state.topics[index];
        kind = t.memory && t.reinforceMin == 0 ? "review" : !t.theoryDone && t.theoryMin < t.theoryGoal ? "theory" : "questions";
    }
    QVariantMap form = formFor(topic, kind);
    form["minutes"] = kind == "review" ? ReviewMinutes : m_settings.study.focusMin;
    return form;
}

QVariantMap Backend::logFormForExtra(int topic) {
    QVariantMap form = formFor(topic, "questions");
    form["extra"] = true;
    form["kindName"] = tr("Extra questions");
    form["minutes"] = 0;
    return form;
}

int Backend::pointFor(int topic, const QString &name, const QString &date) {
    const QString clean = name.simplified().left(80), key = Store::key(clean);
    if (key.isEmpty() || !topic)
        return 0;
    if (const Row found = m_db->row("SELECT id, created_on FROM topic_points WHERE topic_id = ? AND name_key = ?", {topic, key}); !found.isEmpty()) {
        // Seen on a day logged afterwards, before it was written down.
        if (date < found["created_on"].toString())
            m_db->update("topic_points", found["id"].toInt(), {{"created_on", date}});
        return found["id"].toInt();
    }
    return int(m_db->insert("topic_points", {{"topic_id", topic}, {"name", clean}, {"name_key", key}, {"created_on", date}}));
}

QVariantList Backend::pointsOf(int topic) const {
    QVariantList out;
    if (!m_db || !topic)
        return out;
    // When each was seen comes from the sessions, so an edited or deleted
    // session leaves no stale date.
    for (const Row &row : m_db->rows("SELECT p.id, p.name, p.created_on, COUNT(s.session_id) AS seen, MAX(x.study_on) AS last "
                                     "FROM topic_points p LEFT JOIN session_points s ON s.point_id = p.id LEFT JOIN sessions x ON x.id = s.session_id "
                                     "WHERE p.topic_id = ? GROUP BY p.id ORDER BY p.created_on, p.id", {topic})) {
        const QDate created = QDate::fromString(row["created_on"].toString(), Qt::ISODate), last = QDate::fromString(row["last"].toString(), Qt::ISODate);
        out << QVariantMap{{"point", row["id"]}, {"name", row["name"]}, {"createdOn", row["created_on"]}, {"seen", row["seen"].toInt()},
                           {"created", QLocale().toString(created, tr("d MMM"))},
                           {"last", last.isValid() ? QLocale().toString(last, tr("d MMM")) : QString()}};
    }
    return out;
}

bool Backend::addPoint(int topic, const QString &name) {
    if (!m_db || Store::key(name).isEmpty())
        return false;
    return perform(tr("add a point"), [&] { pointFor(topic, name, openDate().toString(Qt::ISODate)); });
}

bool Backend::renamePoint(int point, const QString &name) {
    const QString clean = name.simplified().left(80), key = Store::key(clean);
    if (!m_db || key.isEmpty())
        return false;
    const Row row = m_db->row("SELECT topic_id FROM topic_points WHERE id = ?", {point});
    if (row.isEmpty())
        return false;
    // A name another point has: the two become one, with both histories.
    const int other = m_db->value("SELECT id FROM topic_points WHERE topic_id = ? AND name_key = ? AND id <> ?", {row["topic_id"], key, point}).toInt();
    return perform(tr("rename a point"), [&] {
        if (other) {
            m_db->run("INSERT OR IGNORE INTO session_points(session_id, point_id) SELECT session_id, ? FROM session_points WHERE point_id = ?", {other, point});
            m_db->run("UPDATE topic_points SET created_on = MIN(created_on, (SELECT created_on FROM topic_points WHERE id = ?)) WHERE id = ?", {point, other});
            m_db->run("DELETE FROM topic_points WHERE id = ?", {point});
        } else {
            m_db->update("topic_points", point, {{"name", clean}, {"name_key", key}});
        }
    });
}

bool Backend::removePoint(int point) {
    if (!m_db)
        return false;
    return perform(tr("remove a point"), [&] { m_db->run("DELETE FROM topic_points WHERE id = ?", {point}); });
}

QVariantMap Backend::logFormForSession(int id) {
    const Row s = m_db->row("SELECT s.*, q.correct_count, q.wrong_count, q.blank_count, r.user_rating FROM sessions s "
                            "LEFT JOIN question_results q ON q.session_id = s.id LEFT JOIN reviews r ON r.session_id = s.id "
                            "WHERE s.id = ?", {id});
    if (s.isEmpty())
        return {};
    QVariantMap form = formFor(s["topic_id"].toInt(), s["kind"].toString());
    form["session"] = id;
    form["task"] = s["task_id"].toInt();
    form["extra"] = s["is_extra"].toInt() == 1;
    if (form["extra"].toBool())
        form["kindName"] = tr("Extra questions");
    QVariantList points;
    for (const Row &row : m_db->rows("SELECT p.name FROM session_points s JOIN topic_points p ON p.id = s.point_id WHERE s.session_id = ? ORDER BY p.created_on, p.id", {id}))
        points << row["name"];
    form["points"] = points;
    for (const char *key : {"redone", "redone_wrong", "new_errors"})
        if (!s[key].isNull())
            form[QString(key) == "redone_wrong" ? "redoneWrong" : QString(key) == "new_errors" ? "newErrors" : "redone"] = s[key].toInt();
    form["note"] = s["note"].toString();
    form["date"] = s["study_on"];
    form["secs"] = s["focus_secs"];
    form["minutes"] = form["extra"].toBool() ? int(std::lround(s["focus_secs"].toInt() / 60.0)) : qMax(1, int(std::lround(s["focus_secs"].toInt() / 60.0)));
    // The new questions alone, as the form asks for them: the results hold
    // the redone too (wrong again among the wrong, the rest right).
    const int total = s["correct_count"].toInt() + s["wrong_count"].toInt() + s["blank_count"].toInt();
    const int redone = std::min(s["redone"].toInt(), total), missed = std::min({s["redone_wrong"].toInt(), redone, s["wrong_count"].toInt()});
    form["correct"] = std::max(0, s["correct_count"].toInt() - (redone - missed));
    form["wrong"] = s["wrong_count"].toInt() - missed;
    form["blank"] = s["blank_count"].toInt();
    form["editingAt"] = QDateTime::fromSecsSinceEpoch(s["ended_at"].toLongLong()).time().toString("HH:mm");
    form["rating"] = s["user_rating"].toInt();
    form["theoryDone"] = !m_db->value("SELECT theory_done_on FROM topics WHERE id = ?", {s["topic_id"]}).isNull();
    return form;
}

// Right or wrong, or how many options: of the goal, when only it has the topic.
int Backend::optionsFor(int topic) const {
    const int plan = topic && !m_loaded.topicIndex.contains(topic) && goalRow()["id"].toInt() ? goalRow()["id"].toInt() : m_plan;
    return m_db->value("SELECT option_count FROM exam_parts WHERE plan_id = ? AND kind = 'objective' ORDER BY position LIMIT 1", {plan}).toInt();
}

// Recall is asked only when it will be used: in a review, in questions on a
// topic under review, and in the session that completes its practice (T25).
QVariantMap Backend::ratingFor(const QVariantMap &form) const {
    QVariantMap none{{"needed", false}, {"suggested", 0}};
    const QString kind = form["kind"].toString();
    const int topic = form["topic"].toInt(), session = form["session"].toInt();
    if (!m_db || (kind != "questions" && kind != "review"))
        return none;
    const int n = form["correct"].toInt() + form["wrong"].toInt() + form["blank"].toInt();
    int suggested = 0;
    if (n >= 5) {
        const int options = optionsFor(topic);
        suggested = ratingFromScore(netScore(form["correct"].toInt(), form["wrong"].toInt(), form["blank"].toInt(), qMax(2, options)));
    }
    if (session) {
        const bool rated = !m_db->value("SELECT 1 FROM reviews WHERE session_id = ?", {session}).isNull();
        return rated ? QVariantMap{{"needed", true}, {"suggested", form["rating"].toInt() ? form["rating"].toInt() : suggested}} : none;
    }
    if (!m_db->value("SELECT 1 FROM reviews WHERE topic_id = ? AND reviewed_on = ?", {topic, form["date"]}).isNull())
        return none;
    if (kind == "questions") {
        const int index = m_loaded.topicIndex.value(topic, -1);
        if (index < 0)
            return none;
        const Topic &t = m_loaded.state.topics[index];
        // Once in review, practice feeds the mastery, not the memory: only a
        // review task rates it, so early practice doesn't inflate the intervals.
        if (t.memory)
            return none;
        // Extra questions never start the reviews before the theory is over,
        // and their minutes don't bring them on.
        if (form["extra"].toBool() && !t.memory) {
            if (!t.theoryDone)
                return none;
            const int goal = m_loaded.state.depth.value(index, Depth::Complete) == Depth::Essential ? 25 : t.practiceGoal;
            if (t.practiceMin < goal)
                return none;
        } else if (!t.memory) {
            const int goal = m_loaded.state.depth.value(index, Depth::Complete) == Depth::Essential ? 25 : t.practiceGoal;
            if (t.practiceMin + form["minutes"].toInt() < goal)
                return none;
        }
    }
    // The first one starts the reviews: it rates the topic, not the session.
    const int index = m_loaded.topicIndex.value(topic, -1);
    return {{"needed", true}, {"suggested", suggested}, {"first", index >= 0 && !m_loaded.state.topics[index].memory}};
}

bool Backend::save(const QVariantMap &form) {
    if (!m_db)
        return false;
    const int minutes = form["minutes"].toInt(), taskId = form["task"].toInt(), sessionId = form["session"].toInt(),
              topic = form["topic"].toInt();
    int correct = form["correct"].toInt(), wrong = form["wrong"].toInt(), blank = form["blank"].toInt();
    // The form counts the new questions apart from the notebook's redone;
    // the results keep them together, and the session says how many redone.
    if (const int redone = std::max(0, form["redone"].toInt()); redone > 0) {
        const int missed = std::clamp(form["redoneWrong"].toInt(), 0, redone);
        wrong += missed;
        correct += redone - missed;
    }
    const bool extra = form["extra"].toBool();
    const QString kind = extra ? QString("questions") : form["kind"].toString(), date = form["date"].toString();
    const QDate day = QDate::fromString(date, Qt::ISODate);
    if ((kind == "mock" || kind == "essay") && !sessionId)
        return false;  // saveMock and logEssay do it
    const QVariant topicValue = topic ? QVariant(topic) : QVariant();
    if (extra && (!topic || correct + wrong + blank < 1))
        return false;
    if (minutes < (extra ? 0 : 1) || minutes > 16 * 60 || correct < 0 || wrong < 0 || blank < 0 || !day.isValid() || day > openDate())
        return false;
    const QVariantMap rating = ratingFor(form);
    if (rating["needed"].toBool() && form["rating"].toInt() < 1)
        return false;
    const int options = qMax(2, optionsFor(topic));
    const bool timed = !extra && m_timer.active() && taskId && m_timer.taskId() == taskId && !sessionId;
    const StudyTimer::State timer = timed ? m_timer.state() : StudyTimer::State();
    const int secs = form["secs"].toInt() > 0 && std::lround(form["secs"].toInt() / 60.0) == minutes ? form["secs"].toInt() : minutes * 60;

    const bool ok = perform(tr("log"), [&] {
        int session = sessionId, task = taskId;
        const int index = m_loaded.topicIndex.value(topic, -1);
        if (sessionId) {
            m_db->update("sessions", sessionId, {{"focus_secs", secs}});
            m_db->run("DELETE FROM question_results WHERE session_id = ?", {sessionId});
        } else if (extra) {
            // Done after the focuses: no task, no turn of the cycle.
            const qint64 ended = day == openDate() ? m_clock->secs() : QDateTime(day, QTime(22, 0)).toSecsSinceEpoch();
            session = m_db->insert("sessions", {{"plan_id", m_plan ? m_plan : QVariant()}, {"topic_id", topicValue}, {"kind", kind},
                                                {"study_on", date}, {"started_at", ended - secs}, {"ended_at", ended},
                                                {"focus_secs", secs}, {"timer_mode", "manual"}, {"is_extra", 1}});
        } else {
            // Logged by hand, it may be what today already asked for.
            if (!task && day == openDate())
                task = m_db->value("SELECT id FROM tasks WHERE plan_id = ? AND topic_id = ? AND kind = ? AND planned_on = ? AND status = 'planned' "
                                   "AND id <> ? ORDER BY position LIMIT 1", {m_plan, topic, kind, date, m_timer.active() ? m_timer.taskId() : 0}).toInt();
            if (!task) {
                // Study without a task takes the subject's next turn (A8, T38).
                const int turn = index >= 0 && (kind == "theory" || kind == "questions") ? nextTurnOf(m_loaded.state.topics[index].subject) : 0;
                const int focuses = kind == "review" ? 0 : rounded(m_settings.study, minutes);
                task = m_db->insert("tasks", {{"plan_id", m_plan ? m_plan : QVariant()}, {"topic_id", topicValue}, {"turn_id", turn ? turn : QVariant()},
                                              {"kind", kind}, {"planned_on", date}, {"planned_min", minutes}, {"planned_focus_count", focuses},
                                              {"position", m_db->value("SELECT COALESCE(MAX(position), 0) + 1 FROM tasks WHERE planned_on = ?", {date})},
                                              {"status", "done"}, {"origin", "user"}, {"reason_code", "own"}, {"closed_at", m_clock->secs()}});
                consumeTurn(turn, focuses, false);
            } else {
                const Row row = m_db->row("SELECT * FROM tasks WHERE id = ?", {task});
                if (row["status"] == "planned") {
                    m_db->update("tasks", task, {{"status", "done"}, {"closed_at", m_clock->secs()}});
                    consumeTurn(row["turn_id"].toInt(), row["planned_focus_count"].toInt(), false);
                }
            }
            const qint64 ended = day == openDate() ? m_clock->secs() : QDateTime(day, QTime(22, 0)).toSecsSinceEpoch();
            session = m_db->insert("sessions", {{"task_id", task}, {"plan_id", m_plan ? m_plan : QVariant()}, {"topic_id", topicValue}, {"kind", kind},
                                                {"study_on", date}, {"started_at", timed ? timer.startedAt : ended - secs}, {"ended_at", ended},
                                                {"focus_secs", secs},
                                                {"timer_mode", !timed ? "manual" : timer.pomodoro ? "pomodoro" : "free"}});
        }
        if (topic && correct + wrong + blank > 0)
            m_db->insert("question_results", {{"session_id", session}, {"topic_id", topic},
                                              {"subject_id", m_db->value("SELECT subject_id FROM topics WHERE id = ?", {topic})},
                                              {"answered_on", date}, {"option_count", options}, {"correct_count", correct},
                                              {"wrong_count", wrong}, {"blank_count", blank}});
        if (rating["needed"].toBool()) {
            // Placeholders: rebuild() works out the memory from the whole history.
            if (sessionId)
                m_db->run("UPDATE reviews SET user_rating = ? WHERE session_id = ?", {form["rating"], session});
            else {
                m_db->insert("reviews", {{"topic_id", topic}, {"session_id", session}, {"reviewed_on", date}, {"user_rating", form["rating"]},
                                         {"rating", form["rating"]}, {"stability", 1}, {"difficulty", 5}, {"created_at", m_clock->secs()}});
                // That was the topic's review: today's, if it waits, is done.
                m_db->run("UPDATE tasks SET status = 'done', closed_at = ? WHERE topic_id = ? AND kind = 'review' AND planned_on = ? "
                          "AND status = 'planned' AND id <> ?", {m_clock->secs(), topic, date, m_timer.active() ? m_timer.taskId() : 0});
            }
        }
        if (kind == "theory" && form["reinforce"].toInt() == 0) {
            const bool done = form["theoryDone"].toBool();
            m_db->run(done ? "UPDATE topics SET theory_done_on = COALESCE(theory_done_on, ?) WHERE id = ?"
                           : "UPDATE topics SET theory_done_on = NULL WHERE ? <> '' AND id = ?", {date, topic});
            // What is left of it today follows: questions once the theory is
            // over, more theory while it isn't.
            const QString rest = " WHERE topic_id = ? AND planned_on = ? AND status = 'planned' AND id <> ? AND ";
            const QVariantList which{topic, Store::iso(todayNumber()), m_timer.active() && !timed ? m_timer.taskId() : 0};
            if (done)
                m_db->run("UPDATE tasks SET kind = 'questions', reason_code = 'fix'" + rest + "kind = 'theory'", which);
            else
                m_db->run("UPDATE tasks SET kind = 'theory', reason_code = 'continue'" + rest + "kind = 'questions' AND reason_code = 'fix'", which);
        }
        if (kind == "lesson")
            m_db->run(form["theoryDone"].toBool() ? "UPDATE topics SET theory_done_on = COALESCE(theory_done_on, ?) WHERE id = ?"
                                                  : "UPDATE topics SET theory_done_on = NULL WHERE ? <> '' AND id = ?", {date, topic});
        // The points seen, as the form lists them: a session edited loses
        // the ones taken off.
        if (topic && form.contains("points")) {
            if (sessionId)
                m_db->run("DELETE FROM session_points WHERE session_id = ?", {session});
            for (const QVariant &name : form["points"].toList())
                if (const int point = pointFor(topic, name.toString(), date))
                    m_db->run("INSERT OR IGNORE INTO session_points(session_id, point_id) VALUES (?, ?)", {session, point});
        }
        // What was done with the topic's notebooks elsewhere, and a word for
        // next time: as the form has them, blank meaning not said.
        auto count = [&](const char *key) { const QVariant v = form.value(key); return v.isNull() || v.toString().isEmpty() || v.toInt() < 0 ? QVariant() : QVariant(v.toInt()); };
        if (form.contains("redone") || form.contains("newErrors") || form.contains("note")) {
            const QVariant redone = count("redone"), again = count("redoneWrong");
            // The topic keeps the word for next time, as the new log leaves it.
            if (!sessionId && topic && form.contains("note")) {
                const QString word = form["note"].toString().trimmed();
                if (word != m_db->value("SELECT COALESCE(note, '') FROM topics WHERE id = ?", {topic}).toString())
                    m_db->run("UPDATE topics SET note = ?, note_on = ? WHERE id = ?", {word.isEmpty() ? QVariant() : QVariant(word), word.isEmpty() ? QVariant() : QVariant(date), topic});
            }
            if (topic && form["askTheory"].toInt() > 0)
                m_db->run("UPDATE topics SET theory_ask_min = ?, theory_ask_at = ? WHERE id = ?", {form["askTheory"].toInt() * m_settings.study.focusMin, m_clock->secs() + 1, topic});
            m_db->update("sessions", session, {{"redone", redone}, {"redone_wrong", redone.isNull() || again.isNull() ? QVariant() : QVariant(qMin(again.toInt(), redone.toInt()))},
                                               {"new_errors", count("newErrors")}, {"note", form["note"].toString().trimmed().isEmpty() ? QVariant() : QVariant(form["note"].toString().trimmed())}});
        }
        if (topic)
            m_store->rebuild(topic);
    });
    if (!ok)
        return false;

    if (timed) {
        // In the block of reviews the next one takes over the same focus,
        // while it lasts: once the focus is over, the next starts its own.
        int next = 0;
        if (timer.kind == "review" && !m_timer.finished())
            next = m_db->value("SELECT id FROM tasks WHERE planned_on = ? AND kind = 'review' AND status = 'planned' ORDER BY position LIMIT 1",
                               {date}).toInt();
        if (next)
            m_timer.handOver(next, m_db->value("SELECT topic_id FROM tasks WHERE id = ?", {next}).toInt(), "review");
        else
            m_timer.stop();
        reload();
    }
    QString message = tr("Logged.");
    if (const QString due = m_db->value("SELECT due_on FROM topic_memory WHERE topic_id = ?", {topic}).toString();
        rating["needed"].toBool() && !due.isEmpty())
        message = tr("Logged. Next review in %Ln days.", "", qMax(0, Store::day(due) - todayNumber()));
    emit toast(message, true);
    if (timed && m_clock->today() != openDate())
        dayMayHaveTurned();
    return true;
}

bool Backend::removeSession(int id) {
    const Row session = m_db->row("SELECT * FROM sessions WHERE id = ?", {id});
    if (session.isEmpty())
        return false;
    return perform(tr("remove the session"), [&] {
        m_db->run("DELETE FROM sessions WHERE id = ?", {id});
        m_db->run("UPDATE topics SET theory_done_on = NULL WHERE id = ? AND theory_done_on = ? AND NOT EXISTS("
                  "SELECT 1 FROM sessions WHERE topic_id = topics.id AND kind IN ('theory','lesson') AND study_on = theory_done_on)",
                  {session["topic_id"], session["study_on"]});
        const Row task = m_db->row("SELECT * FROM tasks WHERE id = ?", {session["task_id"]});
        if (!task.isEmpty() && m_db->value("SELECT 1 FROM sessions WHERE task_id = ?", {task["id"]}).isNull()) {
            const bool today = task["planned_on"].toString() == Store::iso(todayNumber());
            if (today)
                giveBackTurn(task["turn_id"].toInt(), task["planned_focus_count"].toInt());
            if (task["origin"] == "user" && task["reason_code"] == "own")
                m_db->run("DELETE FROM tasks WHERE id = ?", {task["id"]});
            else
                m_db->update("tasks", task["id"].toInt(), {{"status", today ? "planned" : "missed"},
                                                           {"closed_at", today ? QVariant() : QVariant(m_clock->secs())}});
        }
        if (session["topic_id"].toInt())
            m_store->rebuild(session["topic_id"].toInt());
    }, tr("Session removed."));
}

// --- today

bool Backend::postpone(int id) {
    const Row task = m_db->row("SELECT * FROM tasks WHERE id = ? AND status = 'planned'", {id});
    if (task.isEmpty() || m_timer.taskId() == id)
        return false;
    return perform(tr("postpone"), [&] {
        m_db->update("tasks", id, {{"status", "skipped"}, {"closed_at", m_clock->secs()}, {"is_pinned", 0}, {"reason_code", "postponed"}});
        toFront(task["turn_id"].toInt());
    }, task["kind"] == "review" ? tr("Postponed. The review is still due.")
          : task["turn_id"].isNull() ? tr("Skipped. It comes back on another day.") : tr("Postponed. It comes first on your next day."));
}

bool Backend::skip(int id) {
    const Row task = m_db->row("SELECT * FROM tasks WHERE id = ? AND status = 'planned'", {id});
    if (task.isEmpty() || m_timer.taskId() == id)
        return false;
    if (task["kind"] == "review") {
        emit toast(tr("A review can only be postponed."), false);
        return false;
    }
    return perform(tr("skip"), [&] {
        m_db->update("tasks", id, {{"status", "skipped"}, {"closed_at", m_clock->secs()}, {"is_pinned", 0}, {"reason_code", "skipped"}});
        consumeTurn(task["turn_id"].toInt(), task["planned_focus_count"].toInt(), true);
    }, task["turn_id"].isNull() ? tr("Skipped. It comes back on another day.") : tr("Skipped. The subject comes back on its next turn."));
}

QVariantList Backend::swapOptions(int id) const {
    QVariantList options;
    const Row task = m_db->row("SELECT * FROM tasks WHERE id = ? AND status = 'planned'", {id});
    if (task.isEmpty() || task["turn_id"].isNull() || m_timer.taskId() == id)
        return options;
    const State ahead = afterToday();
    const Used used = usedToday(ahead);
    const int topic = m_loaded.topicIndex.value(task["topic_id"].toInt(), -1);
    QSet<int> seen;
    if (topic >= 0)
        seen << m_loaded.state.topics[topic].subject;
    const Day now = todayNumber();
    for (const Turn &turn : m_loaded.state.queue) {
        if (options.size() == 3)
            break;
        if (used.turns.contains(turn.id) || seen.contains(turn.subject) || turn.pinnedOn != NoDay)
            continue;
        const Task next = activity(ahead, now, turn.subject, used.topics, phase(ahead, now));
        if (next.kind == Activity::None)
            continue;
        seen << turn.subject;
        options << QVariantMap{{"turn", turn.id}, {"subject", subjectName(turn.subject)}, {"kind", activityName(next.kind)},
                               {"kindName", kindName(activityName(next.kind))}, {"title", m_loaded.topics[next.topic].name},
                               {"focuses", qMin(next.focuses, turn.focuses)}};
    }
    return options;
}

bool Backend::swap(int id, int turnId) {
    const Row task = m_db->row("SELECT * FROM tasks WHERE id = ? AND status = 'planned'", {id});
    if (task.isEmpty() || m_timer.taskId() == id)
        return false;
    for (const Turn &turn : std::as_const(m_loaded.state.queue)) {
        if (turn.id != turnId)
            continue;
        const Day now = todayNumber();
        const State ahead = afterToday();
        Task next = activity(ahead, now, turn.subject, usedToday(ahead).topics, phase(ahead, now));
        if (next.kind == Activity::None)
            return false;
        next.focuses = qMin(next.focuses, turn.focuses);
        next.turn = turnId;
        return perform(tr("swap"), [&] {
            m_db->update("tasks", id, {{"status", "skipped"}, {"closed_at", m_clock->secs()}, {"is_pinned", 0}, {"reason_code", "postponed"}});
            toFront(task["turn_id"].toInt());
            addTask(next, now, task["position"].toInt(), ahead);
        }, tr("Swapped. The other one comes first on your next day."));
    }
    return false;
}

bool Backend::studyMore() {
    if (!m_plan)
        return false;
    bool found = false;
    const bool ok = perform(tr("study more"), [&] {
        const Day now = todayNumber();
        State ahead = afterToday();
        Task next = nextTask(ahead, now, usedToday(ahead));
        if (next.kind == Activity::None) {
            m_store->refill(m_plan, m_loaded.state, now, "queue_low");
            ahead = afterToday();
            next = nextTask(ahead, now, usedToday(ahead));
        }
        if (next.kind == Activity::None)
            return;
        found = true;
        addTask(next, now, m_db->value("SELECT COALESCE(MAX(position), 0) + 1 FROM tasks WHERE planned_on = ?",
                                       {Store::iso(now)}).toInt(), ahead);
    });
    if (ok && !found)
        emit toast(tr("Nothing left to study in the cycle."), false);
    return ok && found;
}

bool Backend::replanToday() {
    if (!m_plan)
        return false;
    return perform(tr("plan today again"), [&] {
        m_db->run("DELETE FROM tasks WHERE planned_on = ? AND plan_id = ? AND status = 'planned' AND is_pinned = 0 AND id <> ?",
                  {Store::iso(todayNumber()), m_plan, m_timer.taskId()});
        loadState();
        m_store->refill(m_plan, m_loaded.state, todayNumber(), "queue_low");
        loadState();
        fillToday();
    }, tr("Today was planned again."));
}

QVariantMap Backend::dayHours(const QString &date) const {
    const Day day = Store::day(date);
    const bool own = m_loaded.state.dayMinutes.contains(day);
    const int usual = m_settings.study.weekKind[day % 7] == DayKind::Off ? 0 : m_settings.study.weekMinutes[day % 7];
    return {{"date", date}, {"title", longDay(QDate::fromJulianDay(day))}, {"own", own}, {"usual", usual},
            {"minutes", own ? m_loaded.state.dayMinutes[day] : usual}};
}

bool Backend::setDayMinutes(const QString &date, int minutes) {
    const Day day = Store::day(date), now = todayNumber();
    if (day < now || minutes > 1440)
        return false;
    return perform(tr("hours of the day"), [&] {
        if (minutes < 0)
            m_db->run("DELETE FROM day_overrides WHERE day_on = ?", {date});
        else
            m_db->run("INSERT INTO day_overrides(day_on, minutes) VALUES(?, ?) ON CONFLICT(day_on) DO UPDATE SET minutes = excluded.minutes",
                      {date, minutes});
        if (day != now || !m_plan)
            return;
        // Less time cuts from the end of the list; more brings the next turns (T6).
        loadState();
        const int room = capacity(m_loaded.state, now);
        int used = usedToday(m_loaded.state).focuses;
        if (room == 0)
            m_db->run("DELETE FROM tasks WHERE planned_on = ? AND kind = 'lesson' AND status = 'planned' AND id <> ?", {date, m_timer.taskId()});
        for (const Row &task : m_db->rows("SELECT * FROM tasks WHERE planned_on = ? AND plan_id = ? AND status = 'planned' AND is_pinned = 0 "
                                          "AND id <> ? AND " + counted() + " ORDER BY position DESC", {date, m_plan, m_timer.taskId()})) {
            if (used <= room)
                break;
            m_db->run("DELETE FROM tasks WHERE id = ?", {task["id"]});
            used = usedToday(m_loaded.state).focuses;
        }
        int position = m_db->value("SELECT COALESCE(MAX(position), 0) FROM tasks WHERE planned_on = ?", {date}).toInt();
        addExtras(position);
        const State ahead = afterToday();
        Used had = usedToday(ahead);
        had.mock = had.lesson = had.essay = had.practice = true;
        QList<int> kept;
        const QList<Task> tasks = buildDay(ahead, now, had, &kept);
        addKept(kept, position);
        for (const Task &task : tasks)
            addTask(task, now, ++position, ahead);
    }, tr("Hours changed."));
}

bool Backend::pin(int turnId, int shift) {
    const Day now = todayNumber();
    int index = -1;
    for (int i = 0; i < m_loaded.state.queue.size(); ++i)
        if (m_loaded.state.queue[i].id == turnId)
            index = i;
    if (index < 0)
        return false;
    const Turn turn = m_loaded.state.queue[index];
    if (turnsInUse().contains(turnId) && turn.pinnedOn == NoDay) {
        emit toast(tr("It is already in today."), false);
        return false;
    }
    Day target = turn.pinnedOn;
    Task foreseen;
    for (const auto &day : m_forecast.days)
        for (const Task &task : day.tasks)
            if (task.turn == turnId && foreseen.kind == Activity::None) {
                foreseen = task;
                if (target == NoDay)
                    target = day.day;
            }
    if (foreseen.kind == Activity::None)
        return false;
    if (shift == 0 && turn.pinnedOn != NoDay)
        return perform(tr("let go"), [&] {
            m_db->run("DELETE FROM tasks WHERE turn_id = ? AND is_pinned = 1 AND status = 'planned'", {turnId});
        }, tr("Not pinned anymore."));
    target += shift;
    if (target <= now) {
        emit toast(tr("It can't be pinned before tomorrow."), false);
        return false;
    }
    if (m_loaded.state.exam != NoDay && target >= m_loaded.state.exam) {
        emit toast(tr("That is after the exam."), false);
        return false;
    }
    if (shift) {  // the trail follows it
        m_trailDay = target;
        m_trailFar = m_trailFar || target > now + 3;
    }
    const int room = capacity(m_loaded.state, target);
    int pinned = turn.focuses;
    for (const Turn &other : std::as_const(m_loaded.state.queue))
        if (other.pinnedOn == target && other.id != turnId)
            pinned += other.focuses;
    QString message = tr("Pinned on %1.").arg(shortDay(target));
    if (pinned > room)
        message += " " + tr("The day only holds %Ln focuses.", "", room);
    return perform(tr("pin"), [&] {
        m_db->run("DELETE FROM tasks WHERE turn_id = ? AND is_pinned = 1 AND status = 'planned'", {turnId});
        foreseen.focuses = turn.focuses;
        foreseen.turn = turnId;
        foreseen.pinned = true;
        const int id = addTask(foreseen, target, 0, m_loaded.state);
        m_db->update("tasks", id, {{"origin", "user"}});
    }, message);
}

bool Backend::unpinTask(int id) {
    const Row task = m_db->row("SELECT * FROM tasks WHERE id = ? AND is_pinned = 1 AND status = 'planned'", {id});
    if (task.isEmpty())
        return false;
    return perform(tr("let go"), [&] { m_db->update("tasks", id, {{"is_pinned", 0}}); }, tr("Not pinned anymore."));
}

// --- plans

QVariantList Backend::plans() const {
    QVariantList list;
    if (!m_db)
        return list;
    for (const Row &row : m_db->rows("SELECT p.*, (SELECT COUNT(*) FROM plan_subjects WHERE plan_id = p.id) AS subjects FROM plans p "
                                     "ORDER BY archived_at IS NOT NULL, is_active DESC, created_at DESC")) {
        const QDate exam = QDate::fromString(row["exam_on"].toString(), Qt::ISODate);
        list << QVariantMap{{"id", row["id"]}, {"name", row["name"]}, {"active", row["is_active"].toBool()}, {"goal", row["is_goal"].toBool()},
                            {"archived", !row["archived_at"].isNull()}, {"exam", exam.isValid() ? tr("exam on %1").arg(QLocale().toString(exam, QLocale::ShortFormat)) : tr("no exam date")},
                            {"subjects", tr("%Ln subjects", "", row["subjects"].toInt())}};
    }
    return list;
}

int Backend::createPlan(const QString &name, int options, const QString &start, const QString &exam, bool noticeOut) {
    const QDate from = start.isEmpty() ? openDate() : QDate::fromString(start, Qt::ISODate);
    const QDate to = QDate::fromString(exam, Qt::ISODate);
    if (name.trimmed().isEmpty() || options < 2 || options > 10 || !from.isValid() || (!exam.isEmpty() && (!to.isValid() || to < from || to > from.addYears(MaxYears))))
        return 0;
    if (m_timer.active()) {
        emit toast(tr("Finish the current task first."), false);
        return 0;
    }
    int id = 0;
    perform(tr("new plan"), [&] {
        m_db->run("DELETE FROM tasks WHERE status = 'planned' AND planned_on = ?", {Store::iso(todayNumber())});
        m_db->run("UPDATE plans SET is_active = 0 WHERE is_active = 1");
        id = m_db->insert("plans", {{"name", name.trimmed()}, {"start_on", from.toString(Qt::ISODate)},
                                    {"exam_on", exam.isEmpty() ? QVariant() : exam}, {"exam_known_on", exam.isEmpty() ? QVariant() : QVariant(from.toString(Qt::ISODate))},
                                    {"notice_out", noticeOut}, {"is_active", 1}, {"created_at", m_clock->secs()}});
        m_db->insert("exam_parts", {{"plan_id", id}, {"position", 1}, {"name", "P1"}, {"kind", "objective"}, {"option_count", options}});
        settleGoal();
    });
    if (id)
        needRestart("first");
    return id;
}

bool Backend::amendPlan(const Amendment &amendment, int plan, int document, int import) {
    if (!m_db || !amendment.chosen())
        return false;
    if (m_timer.active()) {
        emit toast(tr("Finish the current task first."), false);
        return false;
    }
    auto optional = [](const QString &value) { return value.isEmpty() ? QVariant() : QVariant(value); };
    auto amount = [](const QString &value) { return value.isEmpty() ? QVariant() : QVariant(value.toDouble()); };
    auto whole = [](const QString &value) { return value.toInt() > 0 ? QVariant(value.toInt()) : QVariant(); };
    QHash<QString, int> made;
    // An id of the plan as it was read, or of something added just now. What
    // has left the plan since is no longer there.
    auto idOf = [&](const QString &id, const char *table) {
        if (made.contains(id))
            return made[id];
        return m_db->value(QString("SELECT id FROM %1 WHERE id = ?").arg(QLatin1String(table)), {id.mid(1).toInt()}).toInt();
    };
    bool fresh = false;
    for (const Amendment::Change &change : amendment.changes)
        fresh = fresh || (change.on && change.op == "add" && change.target == "subject");
    const int focus = m_plan;
    const auto change = [&] {
        m_plan = plan;  // what is added goes to it, focus or not
        if (m_db->value("SELECT 1 FROM plan_documents WHERE plan_id = ? AND document_id = ?", {plan, document}).isNull())
            m_db->insert("plan_documents", {{"plan_id", plan}, {"document_id", document}, {"kind", amendment.full ? "syllabus" : "amendment"}, {"added_at", m_clock->secs()}});
        auto link = [&](int item, int subject, const QList<Amendment::Topic> &topics) {
            QSet<int> linked;
            for (const Amendment::Topic &topic : topics) {
                const int id = topic.id && !m_db->value("SELECT 1 FROM topics WHERE id = ?", {topic.id}).isNull() ? topic.id : topicFor(subject, topic.name, topic.size, false);
                if (linked.contains(id))
                    continue;
                linked << id;
                m_db->insert("syllabus_item_topics", {{"item_id", item}, {"topic_id", id}});
            }
        };
        // Tests, then subjects, then the rest, which may belong to them.
        for (const char *target : {"plan", "part", "date", "subject", "item"})
            for (const Amendment::Change &change : amendment.changes) {
                if (!change.on || change.target != QLatin1String(target))
                    continue;
                const QString &now = change.after, &field = change.field;
                if (change.target == "plan") {
                    if (field == "data_prova") {
                        // The plan can't start after its exam.
                        m_db->run("UPDATE plans SET start_on = ? WHERE id = ? AND start_on > ?", {qMin(now, Store::iso(todayNumber())), plan, now});
                        m_db->update("plans", plan, {{"exam_on", now}, {"exam_is_tentative", 0}});
                        examKnown(plan);
                    } else if (field == "edital_publicado") {
                        m_db->update("plans", plan, {{"notice_out", 1}});
                    } else {
                        m_db->update("plans", plan, field == "cargo" ? Row{{"role_name", now}}
                                                    : field == "duracao_minutos" ? Row{{"exam_minutes", whole(now)}}
                                                    : field == "minimo_pontos" ? Row{{"min_total_points", amount(now)}} : Row{{"min_essay_points", amount(now)}});
                    }
                } else if (change.target == "part") {
                    if (change.op == "add") {
                        const QJsonObject from = change.value;
                        const QString kind = from["kind"].toString();
                        made[change.id] = m_db->insert("exam_parts", {{"plan_id", plan}, {"position", m_db->value("SELECT COALESCE(MAX(position), 0) + 1 FROM exam_parts WHERE plan_id = ?", {plan})},
                                                                     {"name", change.name}, {"kind", kind}, {"question_count", from["questions"].toInt() ? QVariant(from["questions"].toInt()) : QVariant()},
                                                                     {"option_count", kind == "objective" ? QVariant(from["options"].toInt()) : QVariant()}, {"points_right", from["right"].toDouble(1)},
                                                                     {"points_wrong", from["wrong"].toDouble()}, {"points_blank", from["blank"].toDouble()}, {"min_points", amount(from["least"].toString())},
                                                                     {"essay_rule", kind == "essay" && !from["essay"].toObject().isEmpty() ? QVariant(toJson(from["essay"].toObject().toVariantMap())) : QVariant()}});
                        continue;
                    }
                    const int id = idOf(change.id, "exam_parts");
                    if (!id)
                        continue;
                    if (change.op == "remove") {
                        m_db->run("DELETE FROM exam_parts WHERE id = ?", {id});
                    } else if (field == "linhas_max" || field == "pontos") {
                        QJsonObject rule = QJsonDocument::fromJson(m_db->value("SELECT essay_rule FROM exam_parts WHERE id = ?", {id}).toString().toUtf8()).object();
                        rule[field] = QJsonObject{{"valor", now}, {"trecho", change.quote}, {"pagina", change.page}};
                        m_db->update("exam_parts", id, {{"essay_rule", toJson(rule.toVariantMap())}});
                    } else {
                        m_db->update("exam_parts", id, field == "nome" ? Row{{"name", now}} : field == "questoes" ? Row{{"question_count", whole(now)}}
                                                       : field == "alternativas" ? Row{{"option_count", whole(now)}} : field == "pontos_por_acerto" ? Row{{"points_right", now.toDouble()}}
                                                       : field == "pontos_por_erro" ? Row{{"points_wrong", now.toDouble()}} : Row{{"min_points", amount(now)}});
                    }
                } else if (change.target == "date") {
                    const QVariant page = change.page > 0 ? QVariant(change.page) : QVariant();
                    if (change.op == "add") {
                        m_db->insert("plan_dates", {{"plan_id", plan}, {"document_id", document}, {"kind", change.value["tipo"].toString()}, {"name", change.name},
                                                    {"starts_on", change.value["inicio"].toString()}, {"ends_on", optional(change.value["fim"].toString())},
                                                    {"quote", optional(change.quote)}, {"page", page}});
                        continue;
                    }
                    const int id = idOf(change.id, "plan_dates");
                    if (!id)
                        continue;
                    if (change.op == "remove") {
                        m_db->run("DELETE FROM plan_dates WHERE id = ?", {id});
                        continue;
                    }
                    // One end may move past the other before its own turn comes.
                    Row row{{"document_id", document}, {"quote", optional(change.quote)}, {"page", page}};
                    if (field == "nome")
                        row["name"] = now;
                    const Row was = m_db->row("SELECT starts_on, ends_on FROM plan_dates WHERE id = ?", {id});
                    if (field == "inicio") {
                        row["starts_on"] = now;
                        if (was["ends_on"].toString() < now)
                            row["ends_on"] = QVariant();
                    }
                    if (field == "fim")
                        row["ends_on"] = now >= was["starts_on"].toString() ? QVariant(now) : QVariant();
                    m_db->update("plan_dates", id, row);
                } else if (change.target == "subject") {
                    if (change.op == "add") {
                        const int id = made[change.id] = addPlanSubject(change.name);
                        const int part = idOf(change.value["prova_id"].toString(), "exam_parts");
                        Row row{{"question_count", whole(change.value["questoes"].toString())}, {"points_right", amount(change.value["peso"].toString())}, {"scope", change.value["cobrada_em"].toString()}};
                        if (part)
                            row["exam_part_id"] = part;
                        m_db->update("plan_subjects", id, row);
                        continue;
                    }
                    const int id = idOf(change.id, "plan_subjects");
                    if (!id)
                        continue;
                    if (change.op == "remove")
                        m_db->run("DELETE FROM plan_subjects WHERE id = ?", {id});
                    else if (field == "aposta")
                        m_db->run("UPDATE plan_subjects SET guess = NULL WHERE id = ?", {id});
                    else if (field == "prova_id") {
                        if (const int part = idOf(now, "exam_parts"))
                            m_db->update("plan_subjects", id, {{"exam_part_id", part}});
                    } else
                        m_db->update("plan_subjects", id, field == "nome" ? Row{{"label", now}} : field == "questoes" ? Row{{"question_count", whole(now)}} : field == "peso" ? Row{{"points_right", amount(now)}} : Row{{"scope", now}});
                } else {
                    if (change.op == "add") {
                        const int subject = idOf(change.parent, "plan_subjects");
                        if (!subject)
                            continue;
                        const int id = m_db->insert("syllabus_items", {{"plan_subject_id", subject}, {"position", m_db->value("SELECT COALESCE(MAX(position), 0) + 1 FROM syllabus_items WHERE plan_subject_id = ?", {subject})},
                                                                       {"number_label", optional(change.value["numero"].toString())}, {"text", now}, {"document_id", document},
                                                                       {"page_start", change.page > 0 ? QVariant(change.page) : QVariant()}, {"page_end", change.page > 0 ? QVariant(change.page) : QVariant()},
                                                                       {"check_status", change.doubt.isEmpty() ? "verified" : "accepted"}});
                        link(id, subject, change.topics);
                        continue;
                    }
                    const int id = idOf(change.id, "syllabus_items");
                    if (!id)
                        continue;
                    if (change.op == "remove") {
                        m_db->update("syllabus_items", id, {{"removed_at", m_clock->secs()}});
                        continue;
                    }
                    m_db->update("syllabus_items", id, {{"text", now}, {"document_id", document}, {"page_start", change.page > 0 ? QVariant(change.page) : QVariant()},
                                                        {"page_end", change.page > 0 ? QVariant(change.page) : QVariant()}, {"check_status", change.doubt.isEmpty() ? "verified" : "accepted"}});
                    if (!change.topics.isEmpty()) {
                        m_db->run("DELETE FROM syllabus_item_topics WHERE item_id = ?", {id});
                        link(id, m_db->value("SELECT plan_subject_id FROM syllabus_items WHERE id = ?", {id}).toInt(), change.topics);
                    }
                }
            }
        m_db->update("imports", import, {{"status", "confirmed"}});
        m_plan = focus;
    };
    const QString message = fresh ? tr("Plan updated. Set your level in the new subjects.") : tr("Plan updated. What you had studied is kept.");
    return plan == focus ? performThenRestart("syllabus_changed", tr("update the plan"), change, message) : perform(tr("update the plan"), change, message);
}

bool Backend::importPlan(const Proposal &proposal, const QJsonObject &overview, const QVariantMap &values, int document, int import) {
    const QString name = values["name"].toString().simplified();
    const int options = values["options"].toInt();
    const QDate start = QDate::fromString(values["start"].toString(), Qt::ISODate), exam = QDate::fromString(values["exam"].toString(), Qt::ISODate);
    if (!m_db || name.isEmpty() || options < 2 || options > 10 || !start.isValid() || (exam.isValid() && (exam < start || exam > start.addYears(MaxYears))) || proposal.pending())
        return false;
    if (m_timer.active()) {
        emit toast(tr("Finish the current task first."), false);
        return false;
    }
    auto known = [](const std::optional<double> &value) { return value ? QVariant(*value) : QVariant(); };
    auto text = [](const QString &value) { return value.isEmpty() ? QVariant() : QVariant(value); };
    int first = 0;
    // Only kept for later, it leaves the focus and the day alone.
    const int before = m_plan;
    const bool focus = !before || values.value("focus", true).toBool();
    const auto change = [&] {
        if (focus) {
            m_db->run("DELETE FROM tasks WHERE status = 'planned' AND planned_on = ?", {Store::iso(todayNumber())});
            m_db->run("UPDATE plans SET is_active = 0 WHERE is_active = 1");
        }
        m_plan = m_db->insert("plans", {{"name", name}, {"role_name", text(proposal.role)}, {"organization_name", text(proposal.organization)},
                                        {"board_name", text(values.contains("board") ? values["board"].toString() : proposal.board)}, {"start_on", start.toString(Qt::ISODate)},
                                        {"exam_on", exam.isValid() ? QVariant(exam.toString(Qt::ISODate)) : QVariant()},
                                        {"exam_is_tentative", exam.isValid() && proposal.tentative},
                                        {"exam_known_on", exam.isValid() ? QVariant(start.toString(Qt::ISODate)) : QVariant()},
                                        {"notice_out", values["notice"].toBool()},
                                        {"exam_minutes", proposal.minutes ? QVariant(proposal.minutes) : QVariant()},
                                        {"min_total_points", known(proposal.least)}, {"min_essay_points", known(proposal.leastEssay)},
                                        {"overview", toJson(overview.toVariantMap())}, {"is_active", focus}, {"created_at", m_clock->secs()}});
        m_db->insert("plan_documents", {{"plan_id", m_plan}, {"document_id", document}, {"kind", "syllabus"}, {"number_label", text(proposal.number)},
                                        {"added_at", m_clock->secs()}});
        for (const QJsonValue &value : overview["datas"].toArray()) {
            static const QMap<QString, QString> kinds{{"inscricao", "registration"}, {"pagamento", "payment"}, {"prova_objetiva", "exam"},
                                                      {"prova_discursiva", "essay"}, {"outra_fase", "phase"}, {"resultado", "result"}};
            const QJsonObject one = value.toObject();
            const QDate from = QDate::fromString(one["inicio"].toString(), Qt::ISODate), to = QDate::fromString(one["fim"].toString(), Qt::ISODate);
            if (from.isValid() && !one["nome"].toString().trimmed().isEmpty())
                m_db->insert("plan_dates", {{"plan_id", m_plan}, {"document_id", document}, {"kind", kinds.value(one["evento"].toString(), "other")},
                                            {"name", one["nome"].toString().simplified()}, {"starts_on", from.toString(Qt::ISODate)},
                                            {"ends_on", to.isValid() && to >= from ? QVariant(to.toString(Qt::ISODate)) : QVariant()},
                                            {"is_tentative", one["certeza"] != "confirmada"}, {"quote", text(one["trecho"].toString())},
                                            {"page", one["pagina"].toInt() > 0 ? QVariant(one["pagina"].toInt()) : QVariant()}});
        }
        QHash<QString, int> parts;
        int position = 0;
        bool objective = false;
        for (const Proposal::Part &part : proposal.parts) {
            const bool counts = part.kind == "objective";
            objective = objective || counts;
            // The form speaks for the first one, and for any the document is silent on.
            const int choices = !part.options || part.options == proposal.options() ? options : part.options;
            parts[part.id] = m_db->insert("exam_parts", {{"plan_id", m_plan}, {"position", ++position}, {"name", part.name.isEmpty() ? "P" + QString::number(position) : part.name},
                                                         {"kind", part.kind}, {"question_count", part.questions ? QVariant(part.questions) : QVariant()},
                                                         {"option_count", counts ? QVariant(choices) : QVariant()}, {"points_right", part.right},
                                                         {"points_wrong", part.wrong}, {"points_blank", part.blank}, {"min_points", known(part.least)},
                                                         {"essay_rule", part.essay.isEmpty() ? QVariant() : QVariant(toJson(part.essay.toVariantMap()))}});
        }
        if (!objective)
            m_db->insert("exam_parts", {{"plan_id", m_plan}, {"position", ++position}, {"name", "P1"}, {"kind", "objective"}, {"option_count", options}});

        for (const Proposal::Subject &from : proposal.subjects) {
            const int subject = addPlanSubject(from.name);
            if (!first)
                first = subject;
            Row row{{"scope", from.scope}, {"question_count", from.questions ? QVariant(from.questions) : QVariant()},
                    {"points_right", from.points > 0 ? QVariant(from.points) : QVariant()}};
            if (parts.contains(from.part))
                row["exam_part_id"] = parts[from.part];
            m_db->update("plan_subjects", subject, row);
            int order = m_db->value("SELECT COALESCE(MAX(position), 0) FROM syllabus_items WHERE plan_subject_id = ?", {subject}).toInt();
            for (const Proposal::Item &item : from.items) {
                if (item.status == "removed" || item.topics.isEmpty())
                    continue;
                const bool own = item.status == "manual";
                const int id = m_db->insert("syllabus_items", {{"plan_subject_id", subject}, {"position", ++order}, {"number_label", text(item.number)},
                                                               {"text", item.quote}, {"document_id", own ? QVariant() : QVariant(document)},
                                                               {"page_start", !own && item.page > 0 ? QVariant(item.page) : QVariant()},
                                                               {"page_end", !own && item.page > 0 ? QVariant(qMax(item.page, item.pageEnd)) : QVariant()},
                                                               {"check_status", item.status}});
                QSet<int> linked;
                for (const Proposal::Topic &topic : item.topics)
                    if (const int same = proposal.linked(from.name, topic.name),
                        found = same && !m_db->value("SELECT 1 FROM topics WHERE id = ?", {same}).isNull() ? same : topicFor(subject, topic.name, topic.size, false);
                        !linked.contains(found)) {
                        linked << found;
                        m_db->insert("syllabus_item_topics", {{"item_id", id}, {"topic_id", found}});
                    }
            }
        }
        // A subject under a new name, but made of topics already known, starts
        // at the level of the subject they came from.
        m_db->run("UPDATE subjects SET initial_level = (SELECT o.initial_level FROM plan_subjects ps JOIN syllabus_items i ON i.plan_subject_id = ps.id "
                  "JOIN syllabus_item_topics x ON x.item_id = i.id JOIN topics t ON t.id = x.topic_id JOIN subjects o ON o.id = t.subject_id "
                  "WHERE ps.plan_id = ? AND ps.subject_id = subjects.id AND o.id <> subjects.id GROUP BY o.id ORDER BY COUNT(*) DESC, o.id LIMIT 1) "
                  "WHERE level_set_at IS NULL AND initial_level = 0 AND id IN (SELECT ps.subject_id FROM plan_subjects ps JOIN syllabus_items i ON i.plan_subject_id = ps.id "
                  "JOIN syllabus_item_topics x ON x.item_id = i.id JOIN topics t ON t.id = x.topic_id WHERE ps.plan_id = ? AND t.subject_id <> ps.subject_id)", {m_plan, m_plan});
        m_db->update("imports", import, {{"status", "confirmed"}, {"plan_id", m_plan}});
        if (focus)
            settleGoal();
        else
            m_plan = before;
    };
    if (!focus)
        return perform(tr("import the syllabus"), change, tr("Plan kept for later. Your focus is still the same."));
    if (!performThenRestart("first", tr("import the syllabus"), change, tr("Plan created. Now set your level in each subject.")))
        return false;
    selectSubject(first);
    if (!m_visiting)
        restartIfNeeded();
    return true;
}

void Backend::setBoard(const QString &board) {
    if (!m_plan)
        return;
    perform(tr("plan"), [&] { m_db->update("plans", m_plan, {{"board_name", board.trimmed().isEmpty() ? QVariant() : QVariant(board.trimmed())}}); });
    refresh();
}

// The day the exam date came to be known stays put while the date is edited,
// and goes with it when it is taken away.
void Backend::examKnown(int plan) {
    m_db->run("UPDATE plans SET exam_known_on = NULL, notice_summary = NULL WHERE id = ? AND exam_on IS NULL", {plan});
    const Row row = m_db->row("SELECT exam_on, exam_known_on FROM plans WHERE id = ?", {plan});
    if (row["exam_on"].isNull() || !row["exam_known_on"].isNull())
        return;
    // The date arrives with the notice: what the plan held until now is kept,
    // so the change can be told once the syllabus settles (noticeSettled).
    QJsonArray subjects, topics;
    if (plan == m_plan) {
        for (const Store::SubjectInfo &s : std::as_const(m_loaded.subjects))
            subjects << s.id;
        for (const planner::Topic &t : std::as_const(m_loaded.state.topics))
            topics << t.id;
    }
    m_db->run("UPDATE plans SET exam_known_on = ?, notice_summary = ? WHERE id = ?",
              {Store::iso(todayNumber()), QString::fromUtf8(QJsonDocument(QJsonObject{{"pending", true}, {"subjects", subjects}, {"topics", topics}}).toJson(QJsonDocument::Compact)), plan});
}

// On the day the exam date came, after each change of the plan: what entered
// and left since, and whether it all fits, for the card on the Today page.
void Backend::noticeSettled() {
    const Row row = m_db->row("SELECT exam_known_on, notice_summary FROM plans WHERE id = ?", {m_plan});
    if (row["notice_summary"].isNull())
        return;
    QJsonObject before = QJsonDocument::fromJson(row["notice_summary"].toString().toUtf8()).object();
    if (!before.contains("subjects"))
        return;  // already told
    if (row["exam_known_on"].toString() != Store::iso(todayNumber())) {
        before.remove("subjects");
        before.remove("topics");
        before.remove("pending");
        m_db->update("plans", m_plan, {{"notice_summary", QString::fromUtf8(QJsonDocument(before).toJson(QJsonDocument::Compact))}});
        return;
    }
    QSet<int> oldSubjects, oldTopics, nowSubjects, nowTopics;
    for (const QJsonValue &v : before["subjects"].toArray())
        oldSubjects << v.toInt();
    for (const QJsonValue &v : before["topics"].toArray())
        oldTopics << v.toInt();
    QJsonArray subjectsIn, subjectsOut, topicsIn, topicsOut, left;
    for (const Store::SubjectInfo &s : std::as_const(m_loaded.subjects)) {
        nowSubjects << s.id;
        if (!oldSubjects.isEmpty() && !oldSubjects.contains(s.id))
            subjectsIn << s.name;
    }
    for (int id : std::as_const(oldSubjects))
        if (!nowSubjects.contains(id))
            subjectsOut << m_db->value("SELECT name FROM subjects WHERE id = ?", {id}).toString();
    const planner::Fit fitted = planner::fit(m_loaded.state, todayNumber());
    for (int t = 0; t < m_loaded.state.topics.size(); ++t) {
        const planner::Topic &topic = m_loaded.state.topics[t];
        nowTopics << topic.id;
        const bool newSubject = !oldSubjects.isEmpty() && !oldSubjects.contains(m_loaded.subjects[topic.subject].id);
        if (!oldTopics.isEmpty() && !oldTopics.contains(topic.id) && !newSubject)
            topicsIn << m_loaded.topics[t].name;
        if (fitted.depth.value(t, planner::Depth::Complete) == planner::Depth::Out)
            left << m_loaded.topics[t].name;
    }
    for (int id : std::as_const(oldTopics))
        if (!nowTopics.contains(id)) {
            const Row topic = m_db->row("SELECT t.name, t.subject_id FROM topics t WHERE t.id = ?", {id});
            if (nowSubjects.contains(topic["subject_id"].toInt()))
                topicsOut << topic["name"].toString();
        }
    before["subjectsIn"] = subjectsIn;
    before["subjectsOut"] = subjectsOut;
    before["topicsIn"] = topicsIn;
    before["topicsOut"] = topicsOut;
    before["left"] = left;
    before["needed"] = fitted.needed;
    before["capacity"] = fitted.capacity;
    m_db->update("plans", m_plan, {{"notice_summary", QString::fromUtf8(QJsonDocument(before).toJson(QJsonDocument::Compact))}});
}

void Backend::dismissNoticeCard() {
    if (!m_db || !m_plan)
        return;
    perform(tr("notice"), [&] { m_db->update("plans", m_plan, {{"notice_summary", QVariant()}}); });
    refresh();
}

bool Backend::updatePlan(const QVariantMap &values) {
    const QDate start = QDate::fromString(values["start"].toString(), Qt::ISODate), exam = QDate::fromString(values["exam"].toString(), Qt::ISODate);
    const int options = values["options"].toInt();
    if (!m_plan || values["name"].toString().trimmed().isEmpty() || !start.isValid() || (!values["exam"].toString().isEmpty() && !exam.isValid())
        || (exam.isValid() && (exam < start || exam > start.addYears(MaxYears))) || options < 2 || options > 10)
        return false;
    const Row before = m_db->row("SELECT * FROM plans WHERE id = ?", {m_plan});
    const QVariant examText = exam.isValid() ? QVariant(exam.toString(Qt::ISODate)) : QVariant();
    const bool dates = before["start_on"].toString() != start.toString(Qt::ISODate) || before["exam_on"].toString() != examText.toString();
    bool weights = false;
    const bool ok = perform(tr("plan"), [&] {
        weights = updateWeights(values["subjects"].toList());
        if (values.contains("essays"))
            updateEssays(values["essays"].toList());
        m_db->update("plans", m_plan, {{"name", values["name"].toString().trimmed()}, {"start_on", start.toString(Qt::ISODate)}, {"exam_on", examText},
                                       {"notice_out", values.value("notice", before["notice_out"]).toBool()}});
        examKnown(m_plan);
        if (values.contains("board"))
            m_db->update("plans", m_plan, {{"board_name", values["board"].toString().trimmed().isEmpty() ? QVariant() : QVariant(values["board"].toString().trimmed())}});
        m_db->run("UPDATE exam_parts SET option_count = ? WHERE plan_id = ? AND kind = 'objective'", {options, m_plan});
        if (values.contains("minutes"))
            m_db->update("plans", m_plan, {{"exam_minutes", values["minutes"].toInt() > 0 ? QVariant(qMin(values["minutes"].toInt(), 900)) : QVariant()}});
        if (values.contains("penalty"))
            m_db->run("UPDATE exam_parts SET points_wrong = ? WHERE plan_id = ? AND kind = 'objective'", {-qBound(0., values["penalty"].toDouble(), 10.), m_plan});
    });
    if (ok && (dates || weights)) {
        needRestart(dates ? "exam_changed" : "weights_changed");
        if (!m_visiting)
            restartIfNeeded();
    }
    return ok;
}

// How many questions each subject has and what they are worth. True if any
// of it is new.
bool Backend::updateWeights(const QVariantList &subjects) {
    bool changed = false;
    for (const QVariant &value : subjects) {
        const QVariantMap one = value.toMap();
        const Row was = m_db->row("SELECT ps.id, ps.question_count, ps.points_right, COALESCE(e.points_right, 1) AS part FROM plan_subjects ps "
                                  "LEFT JOIN exam_parts e ON e.id = ps.exam_part_id WHERE ps.id = ? AND ps.plan_id = ?", {one["subject"], m_plan});
        if (was.isEmpty())
            continue;
        const int questions = qBound(0, one["questions"].toInt(), 500);
        // The same as its test, or blank, is what the test says.
        double points = qBound(0., one["points"].toDouble(), 100.);
        if (points == was["part"].toDouble())
            points = 0;
        if (questions == was["question_count"].toInt() && points == was["points_right"].toDouble())
            continue;
        changed = true;
        m_db->update("plan_subjects", was["id"].toInt(), {{"question_count", questions ? QVariant(questions) : QVariant()}, {"points_right", points > 0 ? QVariant(points) : QVariant()}});
    }
    return changed;
}

// The essays of the exam, as the user has them: those that aren't in the list
// are gone. What was written stays, and so does what the syllabus says of each.
void Backend::updateEssays(const QVariantList &essays) {
    QSet<int> kept;
    for (const QVariant &value : essays) {
        const QVariantMap one = value.toMap();
        const Row was = m_db->row("SELECT id, name, essay_rule FROM exam_parts WHERE id = ? AND plan_id = ? AND kind = 'essay'", {one["id"], m_plan});
        const QString name = one["name"].toString().simplified().isEmpty() ? tr("Essay") : one["name"].toString().simplified();
        const EssayRule rule = EssayRule::read(was["essay_rule"].toString());
        const int lines = one["lines"].toInt() > 0 ? qMin(one["lines"].toInt(), 300) : EssayRule().lines;
        const double points = one["points"].toDouble() > 0 ? qMin(one["points"].toDouble(), 1000.) : EssayRule().points;
        QJsonObject json = QJsonDocument::fromJson(was["essay_rule"].toString().toUtf8()).object();
        auto put = [&](const char *key, double number) { json[QLatin1String(key)] = QJsonObject{{"valor", QString::number(number, 'g', 10).replace('.', ',')}, {"trecho", ""}, {"pagina", 0}}; };
        if (was.isEmpty() || lines != rule.lines)
            put("linhas_max", lines);
        if (was.isEmpty() || points != rule.points)
            put("pontos", points);
        const QVariant text = json.isEmpty() ? QVariant() : QVariant(toJson(json.toVariantMap()));
        if (was.isEmpty())
            kept << m_db->insert("exam_parts", {{"plan_id", m_plan}, {"position", m_db->value("SELECT COALESCE(MAX(position), 0) + 1 FROM exam_parts WHERE plan_id = ?", {m_plan})},
                                                {"name", name}, {"kind", "essay"}, {"essay_rule", text}});
        else {
            kept << was["id"].toInt();
            if (name != was["name"].toString() || lines != rule.lines || points != rule.points)
                m_db->update("exam_parts", was["id"].toInt(), {{"name", name}, {"essay_rule", text}});
        }
    }
    for (const Row &row : m_db->rows("SELECT id FROM exam_parts WHERE plan_id = ? AND kind = 'essay'", {m_plan}))
        if (!kept.contains(row["id"].toInt()))
            m_db->run("DELETE FROM exam_parts WHERE id = ?", {row["id"]});
    if (kept.isEmpty())
        m_db->run("DELETE FROM tasks WHERE plan_id = ? AND kind = 'essay' AND status = 'planned' AND id <> ?", {m_plan, m_timer.active() ? m_timer.taskId() : 0});
}

bool Backend::activatePlan(int id) {
    if (id == m_plan)
        return true;
    if (m_timer.active()) {
        emit toast(tr("Finish the current task first."), false);
        return false;
    }
    return perform(tr("change plan"), [&] { switchTo(id); }, tr("Plan changed."));
}

void Backend::switchTo(int id) {
    m_db->run("DELETE FROM tasks WHERE status = 'planned' AND planned_on = ?", {Store::iso(todayNumber())});
    m_db->run("UPDATE plans SET is_active = 0 WHERE is_active = 1");
    m_db->update("plans", id, {{"is_active", 1}, {"archived_at", QVariant()}});
    m_plan = id;
    settleGoal();
    loadState();
    m_store->restartCycle(m_plan, m_loaded, todayNumber(), "plan_changed", {});
    loadState();
    fillToday();
}

bool Backend::archivePlan(int id, bool archived) {
    if (archived && id == m_plan) {
        emit toast(tr("Activate another plan first."), false);
        return false;
    }
    return perform(tr("archive"), [&] { m_db->update("plans", id, {{"archived_at", archived ? QVariant(m_clock->secs()) : QVariant()}}); settleGoal(); });
}

bool Backend::removePlan(int id) {
    if (m_timer.active()) {
        emit toast(tr("Finish the current task first."), false);
        return false;
    }
    try {
        m_backups.makeSpecial(*m_db, "remove", m_clock->secs());
    } catch (const DatabaseError &error) {
        setNotice("backup", tr("The plan wasn't removed, because the backup failed: %1").arg(QString::fromUtf8(error.what())));
        return false;
    }
    const bool active = id == m_plan;
    QString next;
    const bool ok = perform(tr("remove plan"), [&] {
        m_db->run("DELETE FROM plans WHERE id = ?", {id});
        settleGoal();
        const Row other = active ? m_db->row("SELECT id, name FROM plans ORDER BY archived_at IS NOT NULL, created_at DESC, id DESC LIMIT 1") : Row();
        if (!other.isEmpty()) {
            switchTo(other["id"].toInt());
            next = other["name"].toString();
        }
    });
    if (ok)
        m_db->clearHistory();
    if (ok && active)
        needRestart({});
    emit changed();
    if (!next.isEmpty())
        emit toast(tr("“%1” is the active plan now.").arg(next), false);
    return ok;
}

QVariantMap Backend::foresee(const QString &start, const QString &exam, bool fresh) const {
    State state = m_loaded.state;
    const QDate from = QDate::fromString(start, Qt::ISODate), to = QDate::fromString(exam, Qt::ISODate);
    if (!from.isValid() || (!exam.isEmpty() && !to.isValid()))
        return {{"valid", false}, {"text", tr("That isn't a date.")}};
    if (to.isValid() && to < from)
        return {{"valid", false}, {"text", tr("The exam can't come before the start.")}};
    if (to.isValid() && to > from.addYears(MaxYears))
        return {{"valid", false}, {"text", tr("The exam can be at most %Ln years away.", "", MaxYears)}};
    if (fresh && to.isValid())  // its topics aren't known here
        return {{"valid", true}, {"text", QString()}};
    state.start = Day(from.toJulianDay());
    state.exam = to.isValid() ? Day(to.toJulianDay()) : NoDay;
    if (state.exam == NoDay)
        return {{"valid", true}, {"text", tr("Without an exam date, the cycle simply goes on.")}};
    const Fit result = fit(state, todayNumber());
    return {{"valid", true}, {"text", result.needed <= result.capacity
                                          ? tr("Everything fits: %Ln topics in full.", "", result.complete)
                                          : tr("%1 of %2 focuses fit. %3 in full, %4 essential, %5 left out.")
                                                .arg(result.capacity).arg(result.needed).arg(result.complete).arg(result.essential).arg(result.out)}};
}

// --- the syllabus

void Backend::selectSubject(int planSubject) {
    m_selectedSubject = planSubject;
    if (!m_db)
        return;
    buildTopicRows();
    emit changed();
}

int Backend::subjectFor(const QString &name) {
    const QString key = Store::key(name);
    const QVariant found = m_db->value("SELECT id FROM subjects WHERE name_key = ?", {key});
    return found.isNull() ? m_db->insert("subjects", {{"name", name.simplified()}, {"name_key", key}}) : found.toInt();
}

int Backend::addPlanSubject(const QString &name) {
    const int subject = subjectFor(name);
    const QVariant found = m_db->value("SELECT id FROM plan_subjects WHERE plan_id = ? AND subject_id = ?", {m_plan, subject});
    if (!found.isNull())
        return found.toInt();
    return m_db->insert("plan_subjects", {{"plan_id", m_plan}, {"subject_id", subject}, {"label", name.simplified()},
                                          {"exam_part_id", m_db->value("SELECT id FROM exam_parts WHERE plan_id = ? AND kind = 'objective' ORDER BY position LIMIT 1", {m_plan})},
                                          {"position", m_db->value("SELECT COALESCE(MAX(position), 0) + 1 FROM plan_subjects WHERE plan_id = ?", {m_plan})}});
}

bool Backend::addSubject(const QString &name) {
    if (name.trimmed().isEmpty() || !m_plan)
        return false;
    int id = 0;
    const bool ok = performThenRestart("syllabus_changed", tr("new subject"), [&] { id = addPlanSubject(name); });
    if (ok)
        selectSubject(id);
    return ok;
}

// The same name under another subject might be the same topic, or not: ask.
QVariantMap Backend::conflict(int planSubject, const QString &name) const {
    const int subject = m_db->value("SELECT subject_id FROM plan_subjects WHERE id = ?", {planSubject}).toInt();
    const QString key = Store::key(name);
    if (!m_db->value("SELECT 1 FROM topics WHERE subject_id = ? AND name_key = ?", {subject, key}).isNull())
        return {};
    return m_db->row("SELECT t.id, t.name, s.name AS subject FROM topics t JOIN subjects s ON s.id = t.subject_id "
                     "WHERE t.name_key = ? AND t.subject_id <> ? ORDER BY t.id LIMIT 1", {key, subject});
}

int Backend::topicFor(int planSubject, const QString &name, const QString &size, bool link) {
    const int subject = m_db->value("SELECT subject_id FROM plan_subjects WHERE id = ?", {planSubject}).toInt();
    const QString key = Store::key(name);
    QVariant found = m_db->value("SELECT id FROM topics WHERE subject_id = ? AND name_key = ?", {subject, key});
    if (found.isNull())
        found = m_db->value("SELECT a.topic_id FROM topic_aliases a JOIN topics t ON t.id = a.topic_id WHERE t.subject_id = ? AND a.name_key = ?",
                            {subject, key});
    if (found.isNull() && link)
        found = m_db->value("SELECT id FROM topics WHERE name_key = ? ORDER BY id LIMIT 1", {key});
    if (!found.isNull())
        return found.toInt();
    return m_db->insert("topics", {{"subject_id", subject}, {"name", name.simplified()}, {"name_key", key}, {"size", size}});
}

int Backend::addItemRow(int planSubject, int topic, const QString &text) {
    const QVariant same = m_db->value("SELECT i.id FROM syllabus_items i JOIN syllabus_item_topics t ON t.item_id = i.id "
                                      "WHERE i.plan_subject_id = ? AND t.topic_id = ? AND i.removed_at IS NULL", {planSubject, topic});
    if (!same.isNull())
        return same.toInt();
    const int item = m_db->insert("syllabus_items", {{"plan_subject_id", planSubject}, {"text", text.simplified()}, {"check_status", "manual"},
                                                     {"position", m_db->value("SELECT COALESCE(MAX(position), 0) + 1 FROM syllabus_items WHERE plan_subject_id = ?", {planSubject})}});
    m_db->insert("syllabus_item_topics", {{"item_id", item}, {"topic_id", topic}});
    return item;
}

bool Backend::addItem(int planSubject, const QString &name, const QString &size, bool link) {
    if (Store::key(name).isEmpty() || !planSubject)
        return false;
    return performThenRestart("syllabus_changed", tr("new topic"), [&] { addItemRow(planSubject, topicFor(planSubject, name, size, link), name); });
}

bool Backend::editSubject(int planSubject, const QString &name, int questions) {
    if (Store::key(name).isEmpty() || questions < 0 || questions > 500)
        return false;
    const Row before = m_db->row("SELECT ps.*, s.name_key FROM plan_subjects ps JOIN subjects s ON s.id = ps.subject_id WHERE ps.id = ?", {planSubject});
    if (before.isEmpty())
        return false;
    // The plan's own name for it may differ from the catalog's; only a name
    // that was changed here is a new one.
    const bool renamed = name.simplified() != before["label"].toString();
    const QString key = Store::key(name);
    if (renamed && key != before["name_key"].toString() && !m_db->value("SELECT 1 FROM subjects WHERE name_key = ?", {key}).isNull()) {
        emit toast(tr("There is already a subject with that name."), false);
        return false;
    }
    return performThenRestart(questions != before["question_count"].toInt() ? "weights_changed" : m_restartReason, tr("edit the subject"), [&] {
        m_db->update("plan_subjects", planSubject, {{"label", name.simplified()}, {"question_count", questions ? questions : QVariant()}});
        if (renamed)
            m_db->update("subjects", before["subject_id"].toInt(), {{"name", name.simplified()}, {"name_key", key}});
    });
}

bool Backend::editTopic(int topic, const QString &name, const QString &size, const QVariantList &requires_) {
    const Row before = m_db->row("SELECT * FROM topics WHERE id = ?", {topic});
    const QString key = Store::key(name);
    if (key.isEmpty() || before.isEmpty())
        return false;
    if (!m_db->value("SELECT 1 FROM topics WHERE subject_id = ? AND name_key = ? AND id <> ?", {before["subject_id"], key, topic}).isNull()) {
        emit toast(tr("There is already a topic with that name."), false);
        return false;
    }
    // Following the prerequisites from the new ones must never come back here.
    QSet<int> seen;
    QList<int> look;
    for (const QVariant &id : requires_)
        look << id.toInt();
    while (!look.isEmpty()) {
        const int id = look.takeLast();
        if (id == topic) {
            emit toast(tr("Those topics would wait for each other forever."), false);
            return false;
        }
        if (seen.contains(id))
            continue;
        seen << id;
        for (const Row &row : m_db->rows("SELECT requires_id FROM topic_prerequisites WHERE topic_id = ?", {id}))
            look << row["requires_id"].toInt();
    }
    return performThenRestart("syllabus_changed", tr("edit the topic"), [&] {
        m_db->update("topics", topic, {{"name", name.simplified()}, {"name_key", key}, {"size", size}});
        m_db->run("DELETE FROM topic_prerequisites WHERE topic_id = ?", {topic});
        for (const QVariant &id : requires_)
            m_db->insert("topic_prerequisites", {{"topic_id", topic}, {"requires_id", id.toInt()}});
        m_store->rebuild(topic);
    });
}

bool Backend::removeSubject(int planSubject) {
    if (m_timer.active() && m_loaded.subjectIndex.contains(m_db->value("SELECT subject_id FROM plan_subjects WHERE id = ?", {planSubject}).toInt())
        && !m_db->value("SELECT 1 FROM syllabus_items i JOIN syllabus_item_topics t ON t.item_id = i.id WHERE i.plan_subject_id = ? AND t.topic_id = ?",
                        {planSubject, m_timer.state().topic}).isNull()) {
        emit toast(tr("Finish the current task first."), false);
        return false;
    }
    return performThenRestart("syllabus_changed", tr("remove the subject"), [&] { m_db->run("DELETE FROM plan_subjects WHERE id = ?", {planSubject}); },
                   tr("Removed from the plan. Its history is kept."));
}

bool Backend::removeTopic(int topic) {
    if (m_timer.active() && m_timer.state().topic == topic) {
        emit toast(tr("Finish the current task first."), false);
        return false;
    }
    return performThenRestart("syllabus_changed", tr("remove the topic"), [&] {
        // An item may list several topics: only this one leaves.
        const QString mine = "SELECT i.id FROM syllabus_items i JOIN plan_subjects ps ON ps.id = i.plan_subject_id WHERE ps.plan_id = ?";
        const Rows items = m_db->rows("SELECT item_id FROM syllabus_item_topics WHERE topic_id = ? AND item_id IN (" + mine + ")", {topic, m_plan});
        m_db->run("DELETE FROM syllabus_item_topics WHERE topic_id = ? AND item_id IN (" + mine + ")", {topic, m_plan});
        for (const Row &item : items)
            m_db->run("DELETE FROM syllabus_items WHERE id = ? AND NOT EXISTS (SELECT 1 FROM syllabus_item_topics WHERE item_id = ?)",
                      {item["item_id"], item["item_id"]});
    }, tr("Removed from the plan. Its history is kept."));
}

bool Backend::changeSubjectLevel(int planSubject, int by) {
    const Row row = m_db->row("SELECT s.id, s.initial_level FROM plan_subjects ps JOIN subjects s ON s.id = ps.subject_id WHERE ps.id = ?", {planSubject});
    const int level = row["initial_level"].toInt() + by;
    if (row.isEmpty() || level < 0 || level > 5)
        return false;
    return performThenRestart("level_changed", tr("level"), [&] {
        m_db->update("subjects", row["id"].toInt(), {{"initial_level", level}, {"level_set_at", m_clock->secs()}});
        m_store->rebuildSubject(row["id"].toInt());
    });
}

bool Backend::changeTopicLevel(int topic, int by) {
    const Row row = m_db->row("SELECT COALESCE(t.initial_level, s.initial_level) AS level FROM topics t JOIN subjects s ON s.id = t.subject_id WHERE t.id = ?", {topic});
    const int level = row["level"].toInt() + by;
    if (row.isEmpty() || level < 0 || level > 5)
        return false;
    return performThenRestart("level_changed", tr("level"), [&] {
        m_db->update("topics", topic, {{"initial_level", level}, {"level_set_at", m_clock->secs()}});
        m_store->rebuild(topic);
    });
}

bool Backend::inheritLevel(int topic) {
    return performThenRestart("level_changed", tr("level"), [&] {
        m_db->update("topics", topic, {{"initial_level", QVariant()}, {"level_set_at", QVariant()}});
        m_store->rebuild(topic);
    });
}

QVariantMap Backend::guessPreview(const QString &name, const QString &text) const {
    const QStringList topics = Store::splitTopics(text);
    const QString key = Store::key(name);
    QVariantList questions;
    const int subject = m_db ? m_db->value("SELECT id FROM subjects WHERE name_key = ?", {key}).toInt() : 0;
    const bool clash = subject && m_plan && !m_db->value("SELECT 1 FROM plan_subjects WHERE plan_id = ? AND subject_id = ?", {m_plan, subject}).isNull();
    for (const QString &topic : topics) {
        const QString k = Store::key(topic);
        if (subject && !m_db->value("SELECT 1 FROM topics WHERE subject_id = ? AND name_key = ?", {subject, k}).isNull())
            continue;
        const Row other = m_db->row("SELECT s.name AS subject FROM topics t JOIN subjects s ON s.id = t.subject_id WHERE t.name_key = ? ORDER BY t.id LIMIT 1", {k});
        if (!other.isEmpty())
            questions << QVariantMap{{"key", key + "/" + k}, {"name", topic}, {"other", other["subject"]}};
    }
    QString problem = key.isEmpty() ? tr("Give the subject a name.")
                      : clash      ? tr("This subject is already in the plan.")
                      : topics.isEmpty() ? tr("Write its topics, with a full stop after each.")
                                         : QString();
    return {{"topics", topics}, {"count", topics.size()}, {"valid", problem.isEmpty()}, {"problem", problem}, {"questions", questions}};
}

bool Backend::addGuess(const QString &name, const QString &text, const QString &kind, int level, const QStringList &linked) {
    static const QStringList kinds{"bet", "high", "medium", "low"};
    const QVariantMap preview = guessPreview(name, text);
    if (!m_plan || !preview["valid"].toBool() || !kinds.contains(kind))
        return false;
    int planSubject = 0;
    const bool ok = performThenRestart("syllabus_changed", kind == "bet" ? tr("add a bet") : tr("add a likely subject"), [&] {
        planSubject = addPlanSubject(name);
        m_db->run("UPDATE plan_subjects SET guess = ? WHERE id = ?", {kind, planSubject});
        const QString key = Store::key(name);
        for (const QVariant &topic : preview["topics"].toList())
            addItemRow(planSubject, topicFor(planSubject, topic.toString(), "normal", linked.contains(key + "/" + Store::key(topic.toString()))), topic.toString());
        if (level >= 0 && level <= 5) {
            const int subject = m_db->value("SELECT subject_id FROM plan_subjects WHERE id = ?", {planSubject}).toInt();
            m_db->update("subjects", subject, {{"initial_level", level}, {"level_set_at", m_clock->secs()}});
            m_store->rebuildSubject(subject);
        }
    }, kind == "bet" ? tr("Bet added: it is planned as any other subject, from tomorrow.") : tr("Likely subject added: it comes a little each cycle, from tomorrow."));
    if (ok)
        selectSubject(planSubject);
    return ok;
}

bool Backend::setGuess(int planSubject, const QString &kind) {
    static const QStringList kinds{"", "bet", "high", "medium", "low"};
    if (!m_db || !kinds.contains(kind))
        return false;
    const QVariant now = m_db->value("SELECT COALESCE(guess, '') FROM plan_subjects WHERE id = ? AND plan_id = ?", {planSubject, m_plan});
    if (now.isNull() || now.toString() == kind)
        return false;
    return performThenRestart("guess_changed", tr("bet or likely"), [&] {
        m_db->run("UPDATE plan_subjects SET guess = ? WHERE id = ?", {kind.isEmpty() ? QVariant() : QVariant(kind), planSubject});
    });
}

bool Backend::reviewedOn(int topic, const QString &date) const {
    return m_db && !m_db->value("SELECT 1 FROM sessions WHERE topic_id = ? AND kind = 'review' AND study_on = ? LIMIT 1", {topic, date}).isNull();
}

QString Backend::outsideOf(const QString &subject) const {
    for (const Store::SubjectInfo &info : m_loaded.subjects)
        if (info.name == subject)
            return info.guess;
    return {};
}

QVariantMap Backend::pastePreview(const QString &text) const {
    const QList<Store::Pasted> found = Store::parse(text);
    int items = 0, known = 0;
    QVariantList questions;
    for (const auto &subject : found) {
        const int id = m_db->value("SELECT id FROM subjects WHERE name_key = ?", {Store::key(subject.subject)}).toInt();
        for (const QString &item : subject.items) {
            ++items;
            const QString key = Store::key(item);
            if (!m_db->value("SELECT 1 FROM topics WHERE subject_id = ? AND name_key = ?", {id, key}).isNull()) {
                ++known;
                continue;
            }
            const Row other = m_db->row("SELECT t.name, s.name AS subject FROM topics t JOIN subjects s ON s.id = t.subject_id WHERE t.name_key = ? ORDER BY t.id LIMIT 1", {key});
            if (!other.isEmpty())
                questions << QVariantMap{{"key", Store::key(subject.subject) + "/" + key}, {"name", item}, {"subject", subject.subject}, {"other", other["subject"]}};
        }
    }
    QStringList parts{tr("%Ln subjects", "", found.size()), tr("%Ln topics", "", items)};
    if (known)
        parts << tr("%Ln already in the catalog", "", known);
    const bool stray = found.isEmpty() && !text.trimmed().isEmpty();
    return {{"valid", !found.isEmpty()}, {"text", stray ? tr("Start each subject with #, like # Portuguese.") : parts.join(", ")}, {"questions", questions}};
}

bool Backend::paste(const QString &text, const QStringList &linked) {
    const QList<Store::Pasted> found = Store::parse(text);
    if (found.isEmpty() || !m_plan)
        return false;
    int first = 0;
    const bool ok = performThenRestart("syllabus_changed", tr("paste the syllabus"), [&] {
        for (const auto &subject : found) {
            if (Store::key(subject.subject).isEmpty())
                continue;
            const int ps = addPlanSubject(subject.subject);
            if (!first)
                first = ps;
            for (const QString &item : subject.items)
                if (!Store::key(item).isEmpty())
                    addItemRow(ps, topicFor(ps, item, "normal", linked.contains(Store::key(subject.subject) + "/" + Store::key(item))), item);
        }
    }, tr("Syllabus added. Now set your level in each subject."));
    if (ok)
        selectSubject(first);
    return ok;
}

// --- settings and data

bool Backend::set(const QString &key, const QVariant &value) {
    if (!m_db || m_settings.toMap().value(key) == value)
        return false;
    bool valid = false;
    perform(tr("settings"), [&] { valid = Settings::store(*m_db, key, value); });
    applyRhythm();
    reload();
    emit settingsSaved();
    if (valid && m_plan && (Settings::planning().contains(key) || key.startsWith("minutes") || key.startsWith("kind")))
        emit toast(tr("It counts from tomorrow, in this same cycle. For today, Ctrl+R in Today."), false);
    return valid;
}

bool Backend::setProfile(const QString &name, int months) {
    if (!m_db || (name != "custom" && Settings::profileValues(name).isEmpty()))
        return false;
    const QString before = m_settings.profileNow();
    QVariantMap values = name == "custom" ? state("customProfile").toMap() : Settings::profileValues(name);
    months = std::clamp(months, MinHorizonMonths, MaxHorizonMonths);
    // Its own values are kept when leaving them, to come back to.
    if (before == "custom" && name != "custom") {
        QVariantMap own;
        for (const QString &key : Settings::profileKeys())
            own[key] = m_settings.toMap().value(key);
        setState("customProfile", own);
    }
    const int depth = m_db->undoDepth();
    const bool ok = performThenRestart("profile_changed", tr("profile"), [&] {
        for (const QString &key : Settings::profileKeys())
            if (values.contains(key))
                Settings::store(*m_db, key, values[key]);
        Settings::store(*m_db, "profile", name == "custom" ? QString() : name);
        if (m_plan) {
            // From today, or the plan's start if later; never under a month.
            QDate from = openDate();
            const QDate start = QDate::fromString(m_db->value("SELECT start_on FROM plans WHERE id = ?", {m_plan}).toString(), Qt::ISODate);
            if (start.isValid() && start > from)
                from = start;
            m_db->run("UPDATE plans SET horizon_on = ? WHERE id = ?",
                      {name == "close" ? QVariant(from.addMonths(months).toString(Qt::ISODate)) : QVariant(), m_plan});
        }
    });
    if (!ok)
        return false;
    applyRhythm();
    restartIfNeeded();
    // The rest of today too: what is done, pinned or on the clock stays.
    if (m_plan)
        perform(tr("profile"), [&] {
            m_db->run("DELETE FROM tasks WHERE planned_on = ? AND plan_id = ? AND status = 'planned' AND is_pinned = 0 AND id <> ?",
                      {Store::iso(todayNumber()), m_plan, m_timer.taskId()});
            loadState();
            m_store->refill(m_plan, m_loaded.state, todayNumber(), "queue_low");
            loadState();
            fillToday();
        });
    if (m_db->undoDepth() - depth > 1)
        m_db->mergeFrom(depth, tr("profile"));
    emit settingsSaved();
    emit toast(tr("Profile applied: a new cycle and the rest of today follow it. What you have done stays."), true);
    return true;
}

void Backend::resetPlanning() {
    if (!m_db)
        return;
    perform(tr("settings"), [&] {
        for (const QString &key : Settings::planning())
            m_db->run("DELETE FROM settings WHERE key = ?", {key});
        m_db->run("DELETE FROM settings WHERE key = 'profile'");
        if (m_plan)
            m_db->run("UPDATE plans SET horizon_on = NULL WHERE id = ?", {m_plan});
    }, tr("The plan is back to the usual values."));
    applyRhythm();  // which reads the settings again
    reload();
    emit settingsSaved();
}

QVariantList Backend::backups() const {
    QVariantList list;
    for (const QString &name : m_backups.list()) {
        const QDate day = QDate::fromString(name.mid(9, 10), Qt::ISODate);
        const qint64 stamp = name.section('-', -1).section('.', 0, 0).toLongLong();
        const QString label = day.isValid() ? longDay(day)
                                            : tr("Before a change, %1").arg(QLocale().toString(QDateTime::fromSecsSinceEpoch(stamp), QLocale::ShortFormat));
        list << QVariantMap{{"name", name}, {"label", label}};
    }
    return list;
}

bool Backend::restoreBackup(const QString &name) {
    if (m_timer.active()) {
        emit toast(tr("Finish the current task first."), false);
        return false;
    }
    const QString path = m_folder + "/omastudy.db";
    try {
        Database::check(m_backups.folder() + "/" + name);
        if (m_db)
            m_backups.makeSpecial(*m_db, "restore", m_clock->secs(), name);
        m_visiting = false;
        m_restartReason.clear();
        m_store.reset();
        m_db.reset();
        m_backups.restore(name, path);
    } catch (const DatabaseError &error) {
        open();
        setNotice("backup", tr("The backup wasn't restored: %1").arg(QString::fromUtf8(error.what())));
        return false;
    }
    open();
    emit restored();
    emit settingsSaved();
    if (m_failure.isEmpty())
        emit toast(tr("Backup restored."), false);
    return m_failure.isEmpty();
}

// A topic's question notebooks on another site, how far through and how many
// wrong ones wait, and the word left for next time.
QVariantMap Backend::topicBank(int topic) const {
    if (!m_db || !topic)
        return {};
    const Row t = m_db->row("SELECT t.bank_link, t.bank_errors_link, t.bank_total, t.bank_total_on, t.note, t.note_on, t.theory_done_on, t.theory_ask_min, "
                            "m.reinforce_min, m.fail_streak, m.stability FROM topics t LEFT JOIN topic_memory m ON m.topic_id = t.id WHERE t.id = ?", {topic});
    const Row q = m_db->row("SELECT COALESCE(SUM(q.correct_count + q.wrong_count + q.blank_count), 0) AS n, COALESCE(SUM(s.redone), 0) AS redone, "
                            "COALESCE(SUM(s.redone - COALESCE(s.redone_wrong, 0)), 0) AS cleared, COALESCE(SUM(s.new_errors), 0) AS added, "
                            "COALESCE(SUM(CASE WHEN q.session_id IS NOT NULL THEN s.focus_secs END), 0) AS secs "
                            "FROM sessions s LEFT JOIN question_results q ON q.session_id = s.id WHERE s.topic_id = ?", {topic});
    const int total = t["bank_total"].toInt(), done = qMax(0, q["n"].toInt() - q["redone"].toInt());
    const int errors = qMax(0, q["added"].toInt() - q["cleared"].toInt());
    const double focusSecs = m_settings.study.focusMin * 60.0;
    const int perFocus = q["secs"].toInt() >= focusSecs ? qMax(1, int(std::lround(q["n"].toInt() * focusSecs / q["secs"].toInt()))) : 0;
    QString progress;
    if (total) {
        if (done >= total)
            progress = tr("%1 of %2 · notebook done").arg(total).arg(total);
        else if (perFocus)
            progress = tr("%1 of %2 · about %Ln focuses left", "", qCeil(double(total - done) / perFocus)).arg(done).arg(total);
        else
            progress = tr("%1 of %2").arg(done).arg(total);
    }
    return {{"link", t["bank_link"].toString()}, {"errorsLink", t["bank_errors_link"].toString()}, {"total", total},
            {"totalOn", t["bank_total_on"].isNull() ? QString() : QLocale().toString(QDate::fromString(t["bank_total_on"].toString(), Qt::ISODate), tr("MMM d"))},
            {"done", done}, {"errors", errors}, {"perFocus", perFocus}, {"progress", progress}, {"over", total && done > total},
            {"note", t["note"].toString()}, {"noteIso", t["note_on"].toString()},
            {"noteOn", t["note"].isNull() ? QString() : QLocale().toString(QDate::fromString(t["note_on"].toString(), Qt::ISODate), tr("MMM d"))},
            // Theory may be asked for once the topic has moved past it.
            {"canAsk", !t["theory_done_on"].isNull() || !t["stability"].isNull()},
            {"asked", t["theory_ask_min"].toInt() > 0 && t["fail_streak"].toInt() < FailLimit ? t["reinforce_min"].toInt() : 0}};
}

bool Backend::setTopicNote(int topic, const QString &text) {
    if (!m_db || !topic)
        return false;
    const QString word = text.simplified().left(300);
    return perform(tr("change the note"), [&] {
        m_db->run("UPDATE topics SET note = ?, note_on = ? WHERE id = ?",
                  {word.isEmpty() ? QVariant() : QVariant(word), word.isEmpty() ? QVariant() : QVariant(openDate().toString(Qt::ISODate)), topic});
    });
}

bool Backend::askTheory(int topic, int focuses, const QString &why) {
    if (!m_db || !topic || focuses < 0 || focuses > 3)
        return false;
    const QString word = why.simplified().left(300);
    return perform(focuses ? tr("ask for theory") : tr("call off the theory"), [&] {
        m_db->run("UPDATE topics SET theory_ask_min = ?, theory_ask_at = ? WHERE id = ?",
                  {focuses ? QVariant(focuses * m_settings.study.focusMin) : QVariant(), focuses ? QVariant(m_clock->secs()) : QVariant(), topic});
        if (focuses && !word.isEmpty())
            m_db->run("UPDATE topics SET note = ?, note_on = ? WHERE id = ?", {word, openDate().toString(Qt::ISODate), topic});
        m_store->rebuild(topic);
    }, focuses ? tr("Asked: %Ln focuses of theory, the next time the subject comes.", "", focuses) : tr("Theory called off."));
}

bool Backend::setTopicBank(int topic, const QString &link, const QString &errorsLink, int total) {
    if (!m_db || !topic || total < 0)
        return false;
    const auto clean = [](const QString &text) { const QString t = text.trimmed(); return t.isEmpty() ? QVariant() : QVariant(t); };
    const int before = m_db->value("SELECT COALESCE(bank_total, 0) FROM topics WHERE id = ?", {topic}).toInt();
    return perform(tr("change the notebooks"), [&] {
        m_db->run("UPDATE topics SET bank_link = ?, bank_errors_link = ?, bank_total = ?, bank_total_on = CASE WHEN ? THEN ? ELSE bank_total_on END WHERE id = ?",
                  {clean(link), clean(errorsLink), total ? QVariant(total) : QVariant(), total != before, total ? QVariant(openDate().toString(Qt::ISODate)) : QVariant(), topic});
    });
}
