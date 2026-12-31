// What the screens show: the state turned into text and rows.
#include "backend.h"
#include "essayrule.h"

#include <numeric>
#include <QSet>
#include <QJsonDocument>
#include <QJsonObject>
#include <QDateTime>
#include <QLocale>
#include <algorithm>

using namespace planner;

namespace {

QString capitalized(QString text) {
    if (!text.isEmpty())
        text[0] = text[0].toUpper();
    return text;
}

constexpr int StreakMinutes = 15;
constexpr int MostFreezes = 2;  // streak freezes held at once

} // namespace

// A lap counts the cycles begun because the last one ran out: one rebuilt
// for a changed setting goes on with the same number.
static const char *LapSql = "SELECT COUNT(*) FROM cycles WHERE plan_id = ? AND number <= ? AND reason_code NOT LIKE '%\\_changed' ESCAPE '\\'";

QString Backend::kindName(const QString &kind) const {
    return kind == "theory" ? tr("Theory") : kind == "questions" ? tr("Questions") : kind == "review" ? tr("Review")
           : kind == "mock" ? tr("Mock exam") : kind == "mock_fix" ? tr("Correction") : kind == "essay" ? tr("Essay") : kind == "practice" ? tr("Practice") : kind == "lesson" ? tr("Lesson") : kind;
}

QString Backend::reason(const QString &code, const QVariantMap &args) const {
    QString text;
    if (code == "due")
        text = tr("Last seen %Ln days ago", "", args["days"].toInt());
    else if (code == "soon")
        text = tr("Due in the next days");
    else if (code == "new")
        text = tr("New topic, the subject's turn");
    else if (code == "new_weak")
        text = tr("New topic in a subject you find hard");
    else if (code == "continue")
        text = tr("Continues what you started");
    else if (code == "reinforce")
        text = args["again"].toBool() ? tr("Back to theory again: rereading hasn't held. Try commented questions on this topic (TEC or your materials) first")
                                      : tr("Back to theory after several hard reviews");
    else if (code == "asked")
        text = tr("The theory you asked for");
    else if (code == "fix") {
        // Planned behind the topic's last theory focus: it waits for the
        // user to say the theory is over.
        const int index = m_loaded.topicIndex.value(args["topic"].toInt(), -1);
        text = index >= 0 && !m_loaded.state.topics[index].theoryDone ? tr("Once the theory is over") : tr("Practice what you just learned");
    }
    else if (code == "known")
        text = tr("You know this well: straight to questions");
    else if (code == "practice")
        text = tr("More practice, the subject's turn");
    else if (code == "mock")
        text = args["full"].toBool() ? tr("The whole exam") : tr("Only what you have in review");
    else if (code == "mock_fix")
        text = tr("Go over what you got wrong");
    else if (code == "essay")
        text = args["name"].toString();
    else if (code == "notebook")
        text = tr("Cards and questions you got wrong");
    else if (code == "kept")
        text = tr("Kept for %1").arg(args["goal"].toString());
    else if (code == "lesson")
        text = tr("Foundation, beside the cycle");
    else if (code == "own")
        text = tr("Logged by you");
    return args["pinned"].toBool() ? tr("Pinned by you. %1").arg(text) : text;
}

QString Backend::statusName(const Topic &topic) const {
    if (topic.reinforceMin > 0)
        return topic.failStreak >= FailLimit ? tr("back to theory") : tr("theory asked");
    switch (status(topic)) {
    case Status::New: return tr("not seen");
    case Status::Studying: return tr("studying");
    case Status::Reviewing: return tr("in review");
    case Status::Mastered: return tr("mastered");
    }
    return {};
}

QString Backend::duration(int minutes) const {
    return minutes < 60 ? tr("%Ln min", "", minutes)
                        : tr("%1h%2").arg(minutes / 60).arg(minutes % 60, 2, 10, QChar('0'));
}

QString Backend::shortDay(Day day) const {
    if (day == todayNumber())
        return tr("today");
    const bool near = qAbs(day - todayNumber()) < 21;  // after that a day alone could be any month's
    return QLocale().toString(QDate::fromJulianDay(day), near ? tr("ddd, d") : tr("ddd, MMM d")).remove('.');
}

QString Backend::longDay(const QDate &date) const { return capitalized(QLocale().toString(date, tr("dddd, MMMM d"))); }

void Backend::buildToday() {
    const Day now = todayNumber();
    const State &state = m_loaded.state;
    QList<QVariantMap> rows, reviews;
    int planned = 0, done = 0, left = 0, apart = 0, reviewCount = 0, reviewsDone = 0;
    QStringList reviewNames;

    for (const Row &row : m_plan ? m_db->rows("SELECT k.*, t.name, s.name AS subject, t.subject_id FROM tasks k LEFT JOIN topics t ON t.id = k.topic_id "
                                              "LEFT JOIN subjects s ON s.id = t.subject_id WHERE k.planned_on = ? AND k.plan_id = ? "
                                              "AND k.status IN ('planned','done') ORDER BY k.is_pinned DESC, k.position, k.id", {Store::iso(now), m_plan})
                                 : Rows()) {
        const bool isDone = row["status"] == "done", review = row["kind"] == "review";
        const int focuses = row["planned_focus_count"].toInt(), topic = m_loaded.topicIndex.value(row["topic_id"].toInt(), -1);
        const QString subject = topic >= 0 ? subjectName(state.topics[topic].subject) : row["subject"].toString();
        QVariantMap view{{"key", "task" + row["id"].toString()}, {"row", "task"}, {"task", row["id"]}, {"topic", row["topic_id"]},
                         {"kind", row["kind"]}, {"kindName", kindName(row["kind"].toString())}, {"title", row["name"]},
                         {"detail", tr("%1. %2").arg(subject, reason(row["reason_code"].toString(), QJsonDocument::fromJson(row["reason_args"].toString().toUtf8()).object().toVariantMap()))},
                         {"done", isDone}, {"focuses", focuses}, {"pinned", row["is_pinned"].toBool()}, {"inBlock", review},
                         {"outside", topic >= 0 ? m_loaded.subjects.value(state.topics[topic].subject).guess : QString()}};
        if (row["topic_id"].isNull()) {
            const QVariantMap args = QJsonDocument::fromJson(row["reason_args"].toString().toUtf8()).object().toVariantMap();
            view["title"] = row["kind"] == "mock" ? tr("%Ln questions", "", args["questions"].toInt()) : kindName(row["kind"].toString());
            view["detail"] = reason(row["reason_code"].toString(), args);
        }
        if (review) {
            ++reviewCount;
            reviewsDone += isDone;
            reviewNames << row["name"].toString();
            reviews << view;
            continue;
        }
        rows << view;
        if (row["kind"] == "lesson" && !m_settings.study.baseCounts) {
            apart += focuses;
            left += isDone ? 0 : focuses;  // the clock still has to pass
            continue;
        }
        planned += focuses;
        (isDone ? done : left) += focuses;
    }
    if (reviewCount) {
        const int block = reviewFocuses(state.config, reviewCount), blockDone = reviewsDone == reviewCount ? block : reviewsDone * block / reviewCount;
        planned += block;
        done += blockDone;
        left += block - blockDone;
        const bool over = reviewsDone == reviewCount;
        QList<QVariantMap> head{{{"key", "reviews"}, {"row", "reviews"}, {"task", 0}, {"kind", "review"}, {"kindName", tr("Reviews")},
                                 {"title", tr("%Ln topics", "", reviewCount)}, {"detail", reviewNames.join(", ")}, {"done", over},
                                 {"focuses", block}, {"doneFocuses", blockDone}, {"pinned", false}, {"inBlock", false}}};
        int place = 0;  // after the pinned ones
        while (place < rows.size() && rows[place]["pinned"].toBool())
            ++place;
        if (!over)
            head += reviews;
        rows = rows.mid(0, place) + head + rows.mid(place);
    }
    m_todayRows.setRows(rows);

    QString kind = "tasks", message, action;
    const DayKind type = dayKind(state, now);
    const Phase fase = m_plan ? phase(state, now) : Phase::Normal;
    const int doneMinutes = m_db->value("SELECT COALESCE(SUM(focus_secs), 0) / 60 FROM sessions WHERE study_on = ? AND is_extra = 0 AND " + counted(), {Store::iso(now)}).toInt();
    if (m_plan && state.topics.isEmpty()) {
        kind = "empty";
        message = tr("This plan has no topics yet.");
        action = tr("Open the syllabus");
    } else if (m_plan && fase == Phase::Over) {
        kind = state.exam == now ? "exam" : "over";
        message = kind == "exam" ? tr("Good luck today.") : tr("The exam has passed. What now?");
        action = kind == "exam" ? QString() : tr("Plan settings");
        if (const Row goal = goalRow(); kind == "over" && !goal.isEmpty() && goal["id"].toInt() != m_plan) {
            kind = "back";
            message = tr("The exam has passed. Back to “%1”?").arg(goal["name"].toString());
            action = tr("Back to it");
        }
    } else if (m_plan && now < state.start) {
        kind = "future";
        message = tr("The plan starts on %1.").arg(longDay(QDate::fromJulianDay(state.start)));
        action = tr("Start today");
    } else if (left == 0 && rows.isEmpty()) {
        kind = type == DayKind::Light ? "light" : "off";
        message = type == DayKind::Light     ? tr("Nothing to review today. Your streak is safe.")
                  : capacity(state, now) == 0 ? tr("A day off. Your streak is safe.")
                                              : tr("Nothing left for today.");
        action = tr("Study more");
    } else if (left == 0) {
        kind = "done";
        message = tr("Day done: %1 of focus.").arg(duration(doneMinutes));
        action = tr("Study more");
    }
    QString summary = tr("%Ln focuses planned", "", planned) + ", " + tr("%Ln done", "", done) + ".";
    if (apart > 0)
        summary += " " + tr("Foundation: %1.").arg(duration(apart * state.config.focusMin));
    if (left > 0)
        summary += " " + tr("Ends around %1.").arg(QLocale().toString(m_clock->now().addSecs(60 * (clockMinutes(state.config, left) + m_timer.addedMin())).time(), QLocale::ShortFormat));
    if (fase == Phase::Eve)
        summary = tr("The exam is tomorrow: only reviews, half the time.");
    m_todayView = {{"title", longDay(QDate::fromJulianDay(now))}, {"date", Store::iso(now)}, {"summary", summary}, {"kind", kind}, {"message", message},
                   {"action", action}, {"left", left}, {"planned", planned}, {"done", done}, {"doneMinutes", doneMinutes}};
    // What the notice changed, until it is dismissed.
    const QJsonObject told = QJsonDocument::fromJson(m_db->value("SELECT notice_summary FROM plans WHERE id = ?", {m_plan}).toString().toUtf8()).object();
    if (told.contains("left")) {
        auto names = [](const QJsonValue &list) {
            QStringList out;
            for (const QJsonValue &v : list.toArray())
                out << v.toString();
            return out;
        };
        QVariantList lines;
        auto add = [&](const QStringList &list, const QString &label, const QString &tone) {
            if (!list.isEmpty())
                lines << QVariantMap{{"label", label}, {"names", QLocale().createSeparatedList(list)}, {"tone", tone}};
        };
        const QStringList subjectsIn = names(told["subjectsIn"]), subjectsOut = names(told["subjectsOut"]);
        const QStringList topicsIn = names(told["topicsIn"]), topicsOut = names(told["topicsOut"]);
        add(subjectsIn, tr("%Ln new subjects", "", subjectsIn.size()), "in");
        add(subjectsOut, tr("%Ln subjects left the plan", "", subjectsOut.size()), "out");
        add(topicsIn, tr("%Ln new topics", "", topicsIn.size()), "in");
        add(topicsOut, tr("%Ln topics left the plan", "", topicsOut.size()), "out");
        const QStringList out = names(told["left"]);
        const bool fits = out.isEmpty();
        m_todayView["notice"] = QVariantMap{
            {"lines", lines},
            {"fits", fits},
            {"fitText", fits ? tr("Everything fits before the final stretch.")
                             : tr("It doesn't all fit: %1 focuses needed, about %2 available before the final stretch.").arg(told["needed"].toInt()).arg(told["capacity"].toInt())},
            {"left", fits ? QString() : tr("Left out for now, the lightest first: %1.").arg(QLocale().createSeparatedList(out))},
            {"same", lines.isEmpty()}};
    }
}

void Backend::buildCycle() {
    m_cycleView.clear();
    QList<QVariantMap> queue, days;
    if (!m_plan) {
        m_queueRows.setRows({});
        m_dayRows.setRows({});
        m_trailRows.setRows({});
        m_planView.clear();
        return;
    }
    const Day now = todayNumber();
    const State &state = m_loaded.state;

    // The cycle on show: the one the next turn belongs to, unless it was
    // closed early and only today's tasks still come from it.
    int cycleId = m_db->value("SELECT c.id FROM cycle_turns t JOIN cycles c ON c.id = t.cycle_id WHERE c.plan_id = ? AND t.status = 'waiting' "
                              "AND c.closed_on IS NULL ORDER BY t.position LIMIT 1", {m_plan}).toInt();
    if (!cycleId)
        cycleId = m_db->value("SELECT id FROM cycles WHERE plan_id = ? ORDER BY number DESC LIMIT 1", {m_plan}).toInt();
    const Row cycle = m_db->row("SELECT * FROM cycles WHERE id = ?", {cycleId});

    struct Foreseen {
        Day day;
        Task task;
    };
    QHash<int, Foreseen> foreseen;
    for (const auto &day : m_forecast.days)
        for (const Task &task : day.tasks)
            if (task.turn && !foreseen.contains(task.turn))
                foreseen[task.turn] = {day.day, task};

    QHash<int, Row> todays;  // turn: its task of today
    for (const Row &row : m_db->rows("SELECT k.id, k.turn_id, k.kind, k.status, k.reason_code, t.name FROM tasks k JOIN topics t ON t.id = k.topic_id "
                                     "WHERE k.planned_on = ? AND k.turn_id IS NOT NULL AND k.status IN ('planned','done') ORDER BY k.position", {Store::iso(now)}))
        if (!todays.contains(row["turn_id"].toInt()) || row["status"] == "planned")
            todays[row["turn_id"].toInt()] = row;

    QVariantList segments;
    QStringList next;
    int total = 0, done = 0, finished = 0, endNumber = 0;
    Day end = NoDay;
    // A lap may have been rebuilt for a changed setting: what was done in it
    // before still counts in it.
    const int lapStart = qMax(1, m_db->value("SELECT MAX(number) FROM cycles WHERE plan_id = ? AND number <= ? AND reason_code NOT LIKE '%\\_changed' ESCAPE '\\'",
                                             {m_plan, cycle["number"]}).toInt());
    const Rows turns = m_db->rows("SELECT t.*, c.number, c.closed_on FROM cycle_turns t JOIN cycles c ON c.id = t.cycle_id WHERE c.plan_id = ? AND c.number >= ? "
                                  "AND (c.number >= ? AND t.status <> 'dropped' OR c.number < ? AND t.status <> 'dropped' OR c.number < ? AND t.done_count > 0) ORDER BY t.cycle_id, t.id",
                                  {m_plan, lapStart, cycle["number"], cycle["number"], cycle["number"]});
    // Of a cycle rebuilt since, but not kept for today.
    auto earlier = [&](const Row &turn) {
        if (turn["number"].toInt() >= cycle["number"].toInt())
            return false;
        const auto today = todays.constFind(turn["id"].toInt());
        return !(turn["status"] == "waiting" && today != todays.constEnd() && (*today)["status"] == "planned");
    };
    QHash<int, int> numbers;  // a turn keeps its number even when moved
    QHash<int, int> counter;
    for (const Row &turn : turns)
        numbers[turn["id"].toInt()] = ++counter[turn["cycle_id"].toInt()];
    QList<Row> shown = turns;
    auto place = [&](const Row &turn) {  // today's, the rest of this cycle, the next one
        const auto today = todays.constFind(turn["id"].toInt());
        return turn["cycle_id"].toInt() != cycleId && !(today != todays.constEnd() && (*today)["status"] == "planned") ? 2
               : today != todays.constEnd() && (*today)["status"] == "planned"                                         ? 0
                                                                                                                       : 1;
    };
    std::stable_sort(shown.begin(), shown.end(), [&](const Row &a, const Row &b) {
        const int x = place(a), y = place(b);
        return x != y ? x < y : a["position"].toInt() < b["position"].toInt();
    });
    QList<Row> ruled = turns;  // the ruler keeps the order of the queue
    std::stable_sort(ruled.begin(), ruled.end(), [](const Row &a, const Row &b) { return a["position"].toInt() < b["position"].toInt(); });
    for (const Row &turn : std::as_const(ruled)) {
        const int id = turn["id"].toInt(), focuses = turn["focus_count"].toInt(), doneCount = turn["done_count"].toInt();
        const bool waiting = turn["status"] == "waiting", today = waiting && todays.contains(id) && todays[id]["status"] == "planned";
        const bool kept = turn["number"].toInt() < cycle["number"].toInt() && !earlier(turn);  // today's
        if (turn["cycle_id"].toInt() != cycleId && !earlier(turn) && !kept)
            continue;
        if (earlier(turn) && turn["status"] != "done" && turn["status"] != "skipped") {
            if (!doneCount)
                continue;
            // Cut short by the rebuild: only what was done of it.
            total += doneCount;
            done += doneCount;
            segments << QVariantMap{{"turn", id}, {"focuses", doneCount}, {"done", doneCount}, {"subject", subjectName(m_loaded.subjectIndex.value(turn["subject_id"].toInt(), -1))}, {"state", "done"}};
            continue;
        }
        total += focuses;
        done += doneCount;
        finished += !waiting;
        segments << QVariantMap{{"turn", id}, {"focuses", focuses}, {"done", doneCount}, {"subject", subjectName(m_loaded.subjectIndex.value(turn["subject_id"].toInt(), -1))},
                                {"state", turn["status"] == "skipped" ? "skipped" : !waiting ? "done" : today ? "today" : "later"}};
        if (waiting && foreseen.contains(id) && foreseen[id].day > end)
            end = foreseen[id].day;
    }
    QString group;
    for (const Row &turn : std::as_const(shown)) {
        const int id = turn["id"].toInt(), focuses = turn["focus_count"].toInt(), doneCount = turn["done_count"].toInt();
        const bool here = turn["cycle_id"].toInt() == cycleId, waiting = turn["status"] == "waiting";
        const bool today = waiting && todays.contains(id) && todays[id]["status"] == "planned";
        const QString subject = subjectName(m_loaded.subjectIndex.value(turn["subject_id"].toInt(), -1));
        if (!waiting || turn["number"].toInt() < cycle["number"].toInt())  // the queue, as before: only the ruler looks back
            continue;
        QVariantMap row{{"key", "turn" + QString::number(id)}, {"row", "turn"}, {"turn", id}, {"number", numbers[id]}, {"subject", subject},
                        {"focuses", focuses}, {"done", doneCount}, {"today", today}, {"kind", ""}, {"topic", ""}, {"day", ""}, {"essential", false}, {"task", 0}};
        Day pinnedOn = NoDay;
        for (const Turn &queued : state.queue)
            if (queued.id == id)
                pinnedOn = queued.pinnedOn;
        if (today) {
            row["kind"] = todays[id]["kind"];
            row["topic"] = todays[id]["name"];
            row["task"] = todays[id]["id"];
            row["day"] = tr("today");
        } else if (foreseen.contains(id)) {
            const Foreseen &f = foreseen[id];
            row["kind"] = f.task.kind == Activity::Theory ? "theory" : "questions";
            row["topic"] = m_loaded.topics[f.task.topic].name;
            row["day"] = f.day - now < 7 ? QLocale().toString(QDate::fromJulianDay(f.day), "ddd").remove('.') : shortDay(f.day);
            row["essential"] = state.depth.value(f.task.topic, Depth::Complete) == Depth::Essential;
            if (next.size() < 3 && !next.contains(subject))
                next << subject;
        }
        row["pinned"] = pinnedOn != NoDay;
        if (pinnedOn != NoDay && !today)
            row["day"] = shortDay(pinnedOn);
        const QString wanted = today ? "today" : here ? "next" : "cycle" + turn["number"].toString();
        if (wanted != group) {
            group = wanted;
            queue << QVariantMap{{"key", "head" + wanted + QString::number(id)}, {"row", "head"}, {"turn", 0},
                                 {"title", today ? tr("Today") : here ? tr("Next") : tr("Cycle %1").arg(qMax(1, m_db->value(LapSql, {m_plan, turn["number"]}).toInt()))}};
        }
        queue << row;
    }
    m_queueRows.setRows(queue);
    endNumber = qMax(1, m_db->value(LapSql, {m_plan, cycle["number"]}).toInt());
    const QString why = cycle["reason_code"].toString();
    QString text = tr("%1 of %2 focuses.").arg(done).arg(total);
    if (end != NoDay)
        text += " " + tr("Should end around %1.").arg(shortDay(end));
    QString because;
    if (cycle["started_on"].toString() == Store::iso(now))
        because = why == "level_changed"      ? tr("Built today because a level changed.")
                  : why == "exam_changed"     ? tr("Built today because the dates changed.")
                  : why == "syllabus_changed" ? tr("Built today because the syllabus changed.")
                  : why == "weights_changed"  ? tr("Built today because the weights changed.")
                  : why == "phase_changed"    ? tr("Built today because the final stretch began.")
                  : why == "profile_changed"  ? tr("Built today because the profile changed.")
                                              : QString();
    m_cycleView = {{"number", endNumber}, {"title", tr("Cycle %1").arg(endNumber)}, {"done", done}, {"total", total},
                   {"count", tr("%1 of %2 focuses").arg(done).arg(total)}, {"text", text}, {"because", because}, {"segments", segments},
                   {"finished", tr("%Ln turns done", "", finished)},
                   {"upcoming", QLocale().createSeparatedList(next)}};

    // The days ahead: subjects for a week, then only what is certain.
    auto addDay = [&](Day day, DayKind kind, int focuses, const QString &count, const QStringList &subjects, int reviews, const QString &note) {
        QStringList words;
        if (kind == DayKind::Light && focuses > 0)
            words << tr("light day");
        if (state.dayMinutes.contains(day))
            words << tr("adjusted");
        days << QVariantMap{{"key", "day" + QString::number(day)}, {"date", Store::iso(day)}, {"title", capitalized(day == now ? tr("today") + QLocale().toString(QDate::fromJulianDay(day), ", d") : QLocale().toString(QDate::fromJulianDay(day), tr("ddd, d")).remove('.'))},
                            {"count", (QStringList{focuses == 0 ? tr("day off") : count} + words).join(", ")}, {"subjects", subjects.join(", ")},
                            {"reviews", reviews ? tr("%Ln reviews", "", reviews) : QString()}, {"note", note}};
    };
    const Used used = usedToday(state);
    const int doneToday = m_db->value("SELECT COALESCE(SUM(planned_focus_count), 0) FROM tasks WHERE planned_on = ? AND plan_id = ? AND status = 'done'", {Store::iso(now), m_plan}).toInt();
    addDay(now, dayKind(state, now), qMax(1, used.focuses), tr("%1 of %2 focuses").arg(doneToday).arg(used.focuses), {}, 0, {});
    for (int i = 0; i < m_forecast.days.size() && i < 27; ++i) {
        const auto &day = m_forecast.days[i];
        QStringList subjects;
        int reviews = int(day.kept.size());
        for (const Task &task : day.tasks) {
            if (task.kind == Activity::Review) {
                ++reviews;
                continue;
            }
            const QString name = subjectName(state.topics[task.topic].subject);
            if ((i < 6 || task.pinned) && !subjects.contains(name))
                subjects << name;
        }
        QString note;
        if (day.day == state.exam)
            note = tr("Exam day");
        else if (day.cycleEnded)
            note = tr("End of cycle %1").arg(day.cycleEnded);
        addDay(day.day, day.kind, day.capacity, tr("%Ln focuses", "", day.capacity), subjects, i < 6 ? reviews : 0, note);
    }
    m_dayRows.setRows(days);
    buildTrail();

    const Row plan = m_db->row("SELECT * FROM plans WHERE id = ?", {m_plan});
    m_planView = {{"id", m_plan}, {"name", plan["name"]}, {"start", plan["start_on"]}, {"exam", plan["exam_on"].toString()}, {"hasExam", state.exam != NoDay}, {"notice", plan["notice_out"].toBool()}, {"board", plan["board_name"].toString()}, {"minutes", plan["exam_minutes"].toInt()},
                  {"penalty", -m_db->value("SELECT points_wrong FROM exam_parts WHERE plan_id = ? AND kind = 'objective' ORDER BY position LIMIT 1", {m_plan}).toDouble()},
                  {"options", m_db->value("SELECT option_count FROM exam_parts WHERE plan_id = ? AND kind = 'objective' ORDER BY position LIMIT 1", {m_plan}).toInt()}};
    // The profile's horizon: in force, waiting behind the exam date, or passed.
    if (state.horizon != NoDay) {
        const Day now = todayNumber();
        const QDate on = QDate::fromJulianDay(state.horizon);
        QVariantMap h{{"date", on.toString(Qt::ISODate)}, {"text", QLocale().toString(on, tr("MMMM d, yyyy"))}};
        if (state.exam != NoDay)
            h["state"] = "exam";
        else if (state.horizon <= std::max(now, state.start))
            h["state"] = "passed";
        else {
            const Fit f = fit(state, now);
            h["state"] = f.short_ > 0 ? "short" : "fits";
            h["essential"] = f.essential;
            const int weekly = std::max(1, focuses(state.config, std::accumulate(std::begin(state.config.weekMinutes), std::end(state.config.weekMinutes), 0)));
            h["moreWeeks"] = int(std::ceil(f.short_ / (weekly * .6)));
        }
        m_planView["horizon"] = h;
    }
    QVariantList essays;
    for (const Row &row : m_db->rows("SELECT id, name, essay_rule FROM exam_parts WHERE plan_id = ? AND kind = 'essay' ORDER BY position", {m_plan})) {
        const EssayRule rule = EssayRule::read(row["essay_rule"].toString());
        essays << QVariantMap{{"id", row["id"]}, {"name", row["name"]}, {"lines", rule.lines}, {"points", rule.points}};
    }
    m_planView["essays"] = essays;
    const bool out = plan["notice_out"].toBool();
    QString when = out ? tr("no exam date") : tr("pre-notice"), fase;
    if (state.exam != NoDay) {
        const int left = state.exam - now;
        when = left > 0 ? tr("exam in %Ln days", "", left) : left == 0 ? tr("exam today") : tr("exam done");
        m_planView["daysLeft"] = std::max(0, left);
        m_planView["elapsed"] = state.exam > state.start ? std::clamp(double(now - state.start) / (state.exam - state.start), 0., 1.) : 0.;
        const Phase p = phase(state, now);
        fase = p == Phase::Final ? tr("final stretch") : p == Phase::Last || p == Phase::Eve ? tr("last week") : out ? tr("post-notice") : QString();
        const int stretch = finalStretch(state);
        m_planView["examTitle"] = p == Phase::Final  ? tr("Final stretch. Nothing new.")
                                  : p == Phase::Last ? tr("Last week. Only reviews and questions.")
                                  : left > 0         ? tr("Exam in %Ln days", "", left) + ", " + shortDay(state.exam)
                                                     : when;
        m_planView["examFinal"] = p == Phase::Normal ? tr("Final stretch from %1").arg(QLocale().toString(QDate::fromJulianDay(state.exam - stretch), tr("MMMM d"))) : QString();
        m_planView["examFit"] = m_fit.needed <= m_fit.capacity ? tr("Everything fits.") : tr("%1 of %2 focuses fit.").arg(m_fit.capacity).arg(m_fit.needed);
        m_planView["complete"] = tr("%Ln in full", "", m_fit.complete);
        m_planView["essential"] = m_fit.essential ? tr("%Ln essential", "", m_fit.essential) : QString();
        m_planView["out"] = m_fit.out ? tr("%Ln left out", "", m_fit.out) : QString();
        m_planView["coverage"] = tr("If you keep to the plan: %1% of the weight in review by the exam").arg(qRound(100 * m_forecast.coverage));
    }
    m_planView["when"] = fase.isEmpty() ? when : when + ", " + fase;
}

// Three days say what is next; a week, when asked, is as far as the forecast
// is worth reading.
void Backend::buildTrail() {
    QList<QVariantMap> rows;
    QSet<QString> keys;
    const State &state = m_loaded.state;
    const Day now = todayNumber();
    for (int i = 0; !state.topics.isEmpty() && i < m_forecast.days.size() && i < (m_trailFar ? 7 : 3); ++i) {
        const auto &day = m_forecast.days[i];
        const bool open = day.day == m_trailDay;
        const QString date = Store::iso(day.day);
        QStringList subjects;
        int reviews = int(day.kept.size());
        QVariantList reviewList;  // which topics, for its details
        for (int id : day.kept) {
            const Row t = m_db->row("SELECT t.id, t.name, s.name AS subject FROM topics t JOIN subjects s ON s.id = t.subject_id WHERE t.id = ?", {id});
            if (!t.isEmpty())
                reviewList << QVariantMap{{"topic", t["id"]}, {"name", t["name"]}, {"subject", t["subject"]}, {"kept", true}};
        }
        QList<QVariantMap> inside;
        for (const Task &task : day.tasks) {
            if (task.kind == Activity::Review) {
                ++reviews;
                reviewList << QVariantMap{{"topic", state.topics[task.topic].id}, {"name", m_loaded.topics[task.topic].name},
                                          {"subject", subjectName(state.topics[task.topic].subject)}, {"kept", false}};
                continue;
            }
            const QString subject = subjectName(state.topics[task.topic].subject);
            if (!subjects.contains(subject))
                subjects << subject;
            // A turn may come in two pieces, theory and then questions.
            QString key = "turn" + QString::number(task.turn);
            if (task.turn <= 0 || keys.contains(key))
                key += '-' + date + QString::number(inside.size());
            keys << key;
            inside << QVariantMap{{"row", "turn"}, {"key", key},
                                  {"turn", task.turn}, {"date", date}, {"title", ""}, {"kind", task.kind == Activity::Theory ? "theory" : "questions"},
                                  {"text", subject + ": " + m_loaded.topics[task.topic].name},
                                  {"count", task.pinned ? tr("pinned") : tr("%Ln focuses", "", task.focuses)}};
        }
        QList<QVariantMap> first;
        auto add = [&](const QString &kind, const QString &text, int focuses) {
            first << QVariantMap{{"row", "turn"}, {"key", kind + date}, {"turn", 0}, {"date", date}, {"title", ""}, {"kind", kind}, {"text", text},
                                 {"count", tr("%Ln focuses", "", focuses)}};
        };
        if (day.extras.lesson)
            add("lesson", tr("Lesson"), day.extras.lesson);
        if (day.extras.practice)
            add("practice", tr("Practice"), day.extras.practice);
        if (day.extras.essay) {
            subjects.prepend(tr("Essay"));
            add("essay", tr("Essay"), day.extras.essay);
        }
        if (day.extras.questions) {
            subjects.prepend(tr("Mock exam"));
            add("mock", tr("Mock exam") + ", " + tr("%Ln questions", "", day.extras.questions), day.extras.mock);
            add("mock_fix", tr("Correction"), day.extras.fix);
        }
        const QString reviewText = tr("%Ln reviews", "", reviews);
        QString text = day.day == state.exam ? tr("Exam day") : day.capacity == 0 ? tr("day off") : !subjects.isEmpty() ? subjects.join(", ") : reviews ? reviewText : tr("nothing planned");
        rows << QVariantMap{{"row", "day"}, {"key", "day" + date}, {"date", date}, {"open", open}, {"kind", ""}, {"turn", 0},
                            {"title", day.day == now + 1 ? tr("Tomorrow") : capitalized(QLocale().toString(QDate::fromJulianDay(day.day), tr("ddd, d")).remove('.'))},
                            {"text", text}, {"count", day.capacity && day.day != state.exam ? tr("%Ln focuses", "", day.capacity) : QString()}};
        if (!open)
            continue;
        rows << first;
        if (reviews)
            rows << QVariantMap{{"row", "turn"}, {"key", "reviews" + date}, {"turn", 0}, {"date", date}, {"title", ""}, {"kind", "review"}, {"text", reviewText}, {"count", ""},
                                {"reviews", reviewList}, {"dayTitle", capitalized(QLocale().toString(QDate::fromJulianDay(day.day), tr("dddd, MMMM d")))}};
        rows << inside;
    }
    m_trailRows.setRows(rows);
}

void Backend::openTrailDay(const QString &date) {
    m_trailDay = date.isEmpty() ? NoDay : Store::day(date);
    buildTrail();
    emit changed();
}

void Backend::setTrailFar(bool far) {
    m_trailFar = far;
    buildTrail();
    emit changed();
}

void Backend::buildWeek() {
    const QDate today = openDate(), monday = today.addDays(1 - today.dayOfWeek());
    QHash<QString, int> minutes;
    for (const Row &row : m_db->rows("SELECT study_on, SUM(focus_secs) / 60 AS m FROM sessions WHERE study_on >= ? AND " + counted() + " GROUP BY study_on", {monday.toString(Qt::ISODate)}))
        minutes[row["study_on"].toString()] = row["m"].toInt();
    QVariantList days;
    int planned = 0, done = 0;
    for (int i = 0; i < 7; ++i) {
        const QDate day = monday.addDays(i);
        const QString date = day.toString(Qt::ISODate);
        int focuses = 0;
        if (m_plan && day >= today)
            focuses = day == today && m_todayView["planned"].toInt() > 0 ? m_todayView["planned"].toInt() : capacity(m_loaded.state, Day(day.toJulianDay()));
        else if (day < today)
            focuses = m_db->value("SELECT planned_focus_count FROM study_days WHERE day_on = ?", {date}).toInt();
        planned += focuses * m_settings.study.focusMin;
        done += minutes.value(date);
        days << QVariantMap{{"label", QLocale().dayName(i + 1, QLocale::NarrowFormat).toUpper()}, {"planned", focuses * m_settings.study.focusMin},
                            {"done", minutes.value(date)}, {"today", day == today}};
    }
    m_weekView = {{"days", days}, {"text", tr("%1 of %2").arg(duration(done), duration(planned))}};
}

void Backend::buildSyllabus() {
    m_syllabusView.clear();
    if (!m_plan) {
        m_subjectRows.setRows({});
        m_topicRows.setRows({});
        return;
    }
    const State &state = m_loaded.state;
    // A subject with no number of its own still has a share of the exam.
    double weight = 0, points = 0;
    for (const Store::SubjectInfo &info : m_loaded.subjects)
        if (info.questions > 0 && !info.essayOnly) {
            weight += info.weight;
            points += info.questions * info.points;
        }
    const int told = m_db->value("SELECT SUM(question_count) FROM exam_parts WHERE plan_id = ? AND kind = 'objective'", {m_plan}).toInt();
    if (weight <= 0 && told > 0)
        for (const Store::SubjectInfo &info : m_loaded.subjects)
            weight += info.points > 0 ? info.weight / info.points : 0, points = told;
    auto guess = [&](const Store::SubjectInfo &info) { return weight > 0 && info.points > 0 ? qMax(1, qRound(info.weight * points / weight / info.points)) : 0; };
    QList<QVariantMap> rows;
    for (int i = 0; i < m_loaded.subjects.size(); ++i) {
        const Store::SubjectInfo &info = m_loaded.subjects[i];
        double weight = 0, reviewed = 0;
        int topics = 0;
        for (int t : state.subjects[i].topics) {
            weight += state.topics[t].weight;
            reviewed += state.topics[t].memory ? state.topics[t].weight : 0;
            ++topics;
        }
        rows << QVariantMap{{"key", "subject" + QString::number(info.planSubject)}, {"subject", info.planSubject}, {"name", info.name},
                            {"weight", QString("%1%").arg(qRound(info.weight * 100))}, {"estimated", info.estimated}, {"essayOnly", info.essayOnly},
                            {"level", state.subjects[i].level}, {"reviewed", weight > 0 ? reviewed / weight : 0.}, {"topics", topics}, {"questions", info.questions}, {"points", info.points},
                            {"guess", info.estimated && !info.essayOnly ? guess(info) : 0}, {"outside", info.guess}};
    }
    m_subjectRows.setRows(rows);
    if (m_subjectRows.indexOf("subject" + QString::number(m_selectedSubject)) < 0)
        m_selectedSubject = m_loaded.subjects.isEmpty() ? 0 : m_loaded.subjects.first().planSubject;
    const QString covered = state.exam != NoDay ? m_planView["coverage"].toString()
                                                : tr("%1% of the weight in review").arg(qRound(100 * coverage(state)));
    m_syllabusView["text"] = covered;
    m_syllabusView["unbuilt"] = !m_restartReason.isEmpty();
    buildTopicRows();
}

QList<int> Backend::topicOrder(int planSubject) const {
    QList<int> out;
    for (const Row &row : m_db->rows("SELECT t.topic_id, MIN(i.position * 100000 + i.id) AS place, p.learn_order FROM syllabus_items i JOIN syllabus_item_topics t ON t.item_id = i.id "
                                     "JOIN topics p ON p.id = t.topic_id WHERE i.plan_subject_id = ? AND i.removed_at IS NULL GROUP BY t.topic_id "
                                     "ORDER BY p.learn_order IS NULL, p.learn_order, place", {planSubject}))
        out << row["topic_id"].toInt();
    return out;
}

bool Backend::orderTopics(const QList<QList<int>> &lists) {
    return m_db && perform(tr("order of the topics"), [&] {
        for (const QList<int> &list : lists)
            for (int i = 0; i < list.size(); ++i)
                m_db->update("topics", list[i], {{"learn_order", i + 1}});
    });
}

bool Backend::moveTopic(int topic, int by) {
    QList<int> order = topicOrder(m_selectedSubject);
    const int from = order.indexOf(topic), to = from + by;
    if (from < 0 || to < 0 || to >= order.size() || !by)
        return false;
    order.move(from, to);
    return orderTopics({order});
}

void Backend::buildTopicRows() {
    QList<QVariantMap> rows;
    const State &state = m_loaded.state;
    int subject = -1;
    for (int i = 0; i < m_loaded.subjects.size(); ++i)
        if (m_loaded.subjects[i].planSubject == m_selectedSubject)
            subject = i;
    m_syllabusView["subject"] = m_selectedSubject;
    if (subject >= 0) {
        const Store::SubjectInfo &info = m_loaded.subjects[subject];
        int place = 0;
        bool ordered = false;
        for (const int id : topicOrder(m_selectedSubject)) {
            const int t = m_loaded.topicIndex.value(id, -1);
            if (t < 0)
                continue;
            ++place;
            ordered = ordered || state.topics[t].learn > 0;
            const Topic &topic = state.topics[t];
            QStringList marks{statusName(topic)};
            if (topic.subject != subject)
                marks = {tr("studied in %1").arg(subjectName(topic.subject))};
            else if (status(topic) == Status::New && !isFree(state, topic)) {
                for (int r : topic.requires_)
                    if (!state.topics[r].memory)
                        marks = {tr("waits for %1").arg(m_loaded.topics[r].name)};
            }
            if (state.depth.value(t, Depth::Complete) == Depth::Essential && !topic.memory)
                marks << tr("essential");
            else if (state.depth.value(t, Depth::Complete) == Depth::Out && !topic.memory)
                marks = {tr("out until the exam")};
            rows << QVariantMap{{"key", "topic" + QString::number(topic.id)}, {"topic", topic.id}, {"name", m_loaded.topics[t].name}, {"status", marks.join(", ")}, {"place", topic.learn > 0 ? place : 0},
                                {"state", topic.subject != subject ? "elsewhere" : QStringList{"new", "studying", "reviewing", "mastered"}[int(status(topic))]},
                                {"level", m_loaded.topics[t].level}, {"ownLevel", m_loaded.topics[t].ownLevel}};
        }
        m_syllabusView["ordered"] = ordered;
        QString back;
        for (const auto &day : m_forecast.days) {
            for (const Task &task : day.tasks)
                if (task.kind != Activity::Review && state.topics[task.topic].subject == subject && back.isEmpty())
                    back = tr("Back on %1.").arg(shortDay(day.day));
            if (!back.isEmpty())
                break;
        }
        QStringList words{info.questions ? tr("%Ln questions.", "", info.questions) : tr("Weight estimated.")};
        if (info.essayOnly)
            words = {tr("Essay only, out of the cycle.")};
        else if (!back.isEmpty())
            words << back;
        m_syllabusView["subjectName"] = info.name;
        m_syllabusView["subjectText"] = words.join(" ");
        m_syllabusView["level"] = state.subjects[subject].level;
        m_syllabusView["questions"] = info.questions;
    }
    m_topicRows.setRows(rows);
}

// A day with 15 minutes counts; a day off, a light day or one with nothing
// planned neither counts nor breaks; today hasn't broken anything yet (T47).
void Backend::buildProgress() {
    const QDate today = openDate();
    QHash<QDate, int> minutes, studied;  // all of it, for the streak, and what counts
    QHash<QDate, QPair<QString, int>> meant;
    for (const Row &row : m_db->rows("SELECT study_on, SUM(focus_secs) / 60 AS m FROM sessions GROUP BY study_on"))
        minutes[QDate::fromString(row["study_on"].toString(), Qt::ISODate)] = row["m"].toInt();
    for (const Row &row : m_db->rows("SELECT study_on, SUM(focus_secs) / 60 AS m FROM sessions WHERE " + counted() + " GROUP BY study_on"))
        studied[QDate::fromString(row["study_on"].toString(), Qt::ISODate)] = row["m"].toInt();
    QDate first = today;
    for (auto it = minutes.begin(); it != minutes.end(); ++it)
        first = qMin(first, it.key());
    for (const Row &row : m_db->rows("SELECT day_on, kind, planned_focus_count FROM study_days"))
        meant[QDate::fromString(row["day_on"].toString(), Qt::ISODate)] = {row["kind"].toString(), row["planned_focus_count"].toInt()};

    // The streak, as Duolingo keeps it: every seven days in a row earn a
    // freeze, two at most, and a missed day spends one instead of the streak.
    int current = 0, best = 0, hours = 0, freezes = 0;
    QHash<QDate, QString> status;  // studied, frozen, missed, rest
    QMap<int, QDate> streakOn;     // when the streak first got this long
    QDate lastStudied, comeback, longDay;
    for (QDate day = first; day <= today; day = day.addDays(1)) {
        hours += studied.value(day);
        if (!longDay.isValid() && minutes.value(day) >= 240)
            longDay = day;
        if (minutes.value(day) >= StreakMinutes) {
            best = qMax(best, ++current);
            if (!streakOn.contains(current))
                streakOn[current] = day;
            if (!comeback.isValid() && lastStudied.isValid() && lastStudied.daysTo(day) > 7)
                comeback = day;
            lastStudied = day;
            if (current % 7 == 0 && freezes < MostFreezes)
                ++freezes;
            status[day] = "studied";
        } else if (day != today) {
            const auto plan = meant.value(day, {"off", 0});
            if (plan.first != "off" && plan.first != "light" && plan.second > 0) {
                if (current > 0 && freezes > 0) {
                    --freezes;
                    status[day] = "frozen";
                } else {
                    current = 0;
                    status[day] = "missed";
                }
            } else {
                status[day] = "rest";
            }
        }
    }
    QVariantList week;
    for (QDate day = today.addDays(-6); day <= today; day = day.addDays(1))
        week << QVariantMap{{"letter", QLocale().dayName(day.dayOfWeek(), QLocale::NarrowFormat)}, {"today", day == today},
                            {"status", day < first && day != today ? QString("rest") : status.value(day, day == today ? "pending" : "rest")}};
    static const int milestones[] = {3, 7, 14, 30, 50, 100, 150, 200, 365, 500, 1000};
    int next = 0;
    for (int m : milestones)
        if (!next && m > current)
            next = m;
    const int todayMinutes = minutes.value(today);

    // Whole weeks, oldest first, the last one holding today.
    const QDate end = today.addDays(7 - today.dayOfWeek()), start = end.addDays(-52 * 7 + 1);
    QVariantList cells, months;
    int lastMonth = 0;
    for (QDate day = start; day <= end; day = day.addDays(1)) {
        const int m = studied.value(day);
        cells << QVariantMap{{"date", day.toString(Qt::ISODate)}, {"level", day > today ? -1 : m == 0 ? 0 : m < 60 ? 1 : m < 120 ? 2 : m < 210 ? 3 : 4}};
        if (day.dayOfWeek() == 1) {
            const bool fresh = day.month() != lastMonth && day.day() <= 7;
            months << (fresh ? QLocale().monthName(day.month(), QLocale::ShortFormat).remove('.') : QString());
            lastMonth = day.month();
        }
    }

    QVariantList subjects;
    int most = 1;
    const Rows bySubject = m_db->rows("SELECT s.name, SUM(x.focus_secs) / 60 AS m, SUM(q.correct_count) AS c, SUM(q.wrong_count + q.blank_count) AS w FROM sessions x "
                                      "JOIN topics t ON t.id = x.topic_id JOIN subjects s ON s.id = t.subject_id LEFT JOIN question_results q ON q.session_id = x.id "
                                      "WHERE x.study_on > ? AND " + QString(m_settings.study.baseCounts ? "1" : "x.kind <> 'lesson'") + " GROUP BY s.id ORDER BY m DESC", {today.addDays(-30).toString(Qt::ISODate)});
    for (const Row &row : bySubject)
        most = qMax(most, row["m"].toInt());
    for (const Row &row : bySubject)
        subjects << QVariantMap{{"name", row["name"]}, {"time", duration(row["m"].toInt())}, {"share", double(row["m"].toInt()) / most}};

    // How much is right, by subject, and what is weakest among what was seen.
    QVariantList right, weak, mocks;
    for (const Row &row : m_db->rows("SELECT s.id, s.name, SUM(q.correct_count) AS c, SUM(q.correct_count + q.wrong_count + q.blank_count) AS n FROM question_results q "
                                     "JOIN subjects s ON s.id = q.subject_id WHERE s.id IN (SELECT subject_id FROM plan_subjects WHERE plan_id = ?) GROUP BY s.id ORDER BY n DESC", {m_plan})) {
        const int n = row["n"].toInt(), c = row["c"].toInt();
        right << QVariantMap{{"subject", row["id"]}, {"name", row["name"]}, {"share", double(c) / n}, {"enough", n >= 10},
                             {"text", n >= 10 ? tr("%1% of %2").arg(qRound(100. * c / n)).arg(n) : tr("%Ln questions", "", n)}};
    }
    // By the board that set the questions, from imported exams.
    QVariantList boards;
    for (const Row &row : m_db->rows("SELECT q.board, SUM(q.correct_count) AS c, SUM(q.correct_count + q.wrong_count + q.blank_count) AS n FROM question_results q "
                                     "WHERE q.board IS NOT NULL AND q.subject_id IN (SELECT subject_id FROM plan_subjects WHERE plan_id = ?) GROUP BY q.board COLLATE NOCASE ORDER BY n DESC", {m_plan})) {
        const int n = row["n"].toInt(), c = row["c"].toInt();
        boards << QVariantMap{{"name", row["board"]}, {"share", double(c) / n}, {"text", tr("%1% of %2").arg(qRound(100. * c / n)).arg(n)}};
    }
    // This week against the one before, by subject: whether practice moves it.
    const QString weekAgo = today.addDays(-7).toString(Qt::ISODate), twoWeeksAgo = today.addDays(-14).toString(Qt::ISODate);
    for (QVariant &value : right) {
        QVariantMap one = value.toMap();
        const Row recent = m_db->row("SELECT SUM(q.correct_count) AS c, SUM(q.correct_count + q.wrong_count + q.blank_count) AS n FROM question_results q JOIN subjects s ON s.id = q.subject_id "
                                     "WHERE s.name = ? AND q.answered_on > ?", {one["name"], weekAgo});
        const Row before = m_db->row("SELECT SUM(q.correct_count) AS c, SUM(q.correct_count + q.wrong_count + q.blank_count) AS n FROM question_results q JOIN subjects s ON s.id = q.subject_id "
                                     "WHERE s.name = ? AND q.answered_on > ? AND q.answered_on <= ?", {one["name"], twoWeeksAgo, weekAgo});
        if (recent["n"].toInt() >= 10 && before["n"].toInt() >= 10) {
            const int delta = qRound(100. * recent["c"].toInt() / recent["n"].toInt() - 100. * before["c"].toInt() / before["n"].toInt());
            one["trend"] = delta;
            one["trendText"] = delta > 0 ? tr("+%1 pts this week").arg(delta) : delta < 0 ? tr("%1 pts this week").arg(delta) : tr("steady this week");
        }
        value = one;
    }

    // The score the exam would give today: each subject's questions at the
    // rate of the last 30 days, with the exam's points and penalty.
    // A subject without enough answers yet counts as guessed: a fifth of a
    // five-option exam, nothing where a wrong answer costs a right one. The
    // low end takes each rate's margin of error.
    double got = 0, low = 0, ceiling = 0;
    int practised = 0, all = 0;
    QStringList missing;
    for (const Row &row : m_db->rows("SELECT ps.label, ps.subject_id, COALESCE(ps.question_count, 0) AS q, COALESCE(ps.points_right, e.points_right, 1) AS r, "
                                     "COALESCE(e.points_wrong, 0) AS w, COALESCE(e.option_count, 5) AS o FROM plan_subjects ps LEFT JOIN exam_parts e ON e.id = ps.exam_part_id "
                                     "WHERE ps.plan_id = ? AND ps.scope <> 'essay' AND (ps.guess IS NULL OR ps.guess = 'bet')", {m_plan})) {
        const int q = row["q"].toInt();
        if (q <= 0)
            continue;
        all += q;
        ceiling += q * row["r"].toDouble();
        const Row rate = m_db->row("SELECT SUM(correct_count) AS c, SUM(correct_count + wrong_count + blank_count) AS n FROM question_results WHERE subject_id = ? AND answered_on > ?",
                                   {row["subject_id"], today.addDays(-30).toString(Qt::ISODate)});
        auto worth = [&](double p) { return q * (p * row["r"].toDouble() + (1 - p) * row["w"].toDouble()); };
        if (rate["n"].toInt() < 10) {
            missing << row["label"].toString();
            const double guess = qMax(0., worth(1. / qMax(2, row["o"].toInt())));
            got += guess;
            low += guess;
            continue;
        }
        const double p = rate["c"].toDouble() / rate["n"].toInt();
        got += worth(p);
        low += worth(qMax(0., p - 1.64 * std::sqrt(p * (1 - p) / rate["n"].toInt())));
        practised += q;
    }
    QVariantMap estimate;
    if (ceiling > 0 && practised > 0) {
        got = qMax(0., got);
        low = qBound(0., low, got);
        estimate = {{"points", QLocale().toString(got, 'f', 1)}, {"most", QLocale().toString(ceiling, 'g', 4)}, {"share", got / ceiling},
                    {"low", QLocale().toString(low, 'f', 1)}, {"lowShare", low / ceiling},
                    {"range", tr("Between %1 and %2").arg(QLocale().toString(low, 'f', 0), QLocale().toString(got, 'f', 0))},
                    {"text", missing.isEmpty() ? tr("At your rate of the last 30 days, with the exam's points and penalty.")
                                               : tr("At your rate of the last 30 days. Counted as guessed, not practised enough yet: %1.").arg(QLocale().createSeparatedList(missing))}};
    }

    QList<int> order;
    for (int t = 0; t < m_loaded.state.topics.size(); ++t)
        if (const Topic &topic = m_loaded.state.topics[t]; topic.weight > 0 && topic.realQuestions >= 5 && topic.mastery() < .66)
            order << t;
    std::stable_sort(order.begin(), order.end(), [&](int x, int y) { return m_loaded.state.topics[x].mastery() < m_loaded.state.topics[y].mastery(); });
    for (int t : order.mid(0, 5))
        weak << QVariantMap{{"topic", m_loaded.state.topics[t].id}, {"name", m_loaded.topics[t].name}, {"subject", subjectName(m_loaded.state.topics[t].subject)},
                            {"mastery", tr("%1% mastery").arg(qRound(100 * m_loaded.state.topics[t].mastery()))}};
    // Mastery by subject: only the topics measured enough, the weakest first,
    // and the subjects with the weakest topic first.
    QVariantList weakSubjects;
    {
        QMap<int, QList<int>> bySubject;
        for (int t = 0; t < m_loaded.state.topics.size(); ++t)
            if (const Topic &topic = m_loaded.state.topics[t]; topic.weight > 0 && topic.realQuestions >= 5)
                bySubject[topic.subject] << t;
        QList<QPair<double, QVariantMap>> rows;
        for (auto it = bySubject.begin(); it != bySubject.end(); ++it) {
            QList<int> &list = it.value();
            std::stable_sort(list.begin(), list.end(), [&](int x, int y) { return m_loaded.state.topics[x].mastery() < m_loaded.state.topics[y].mastery(); });
            QVariantList topics;
            int low = 0;
            double sum = 0;
            for (int t : list) {
                const double m = m_loaded.state.topics[t].mastery();
                low += m < .66;
                sum += m;
                topics << QVariantMap{{"topic", m_loaded.state.topics[t].id}, {"name", m_loaded.topics[t].name}, {"share", m}, {"weak", m < .66},
                                      {"percent", QString::number(qRound(100 * m)) + "%"}};
            }
            rows << qMakePair(m_loaded.state.topics[list.first()].mastery(),
                              QVariantMap{{"subject", it.key()}, {"name", subjectName(it.key())}, {"share", sum / list.size()}, {"weak", low},
                                          {"text", low ? tr("%Ln to strengthen", "", low) : tr("%Ln measured", "", int(list.size()))}, {"topics", topics}});
        }
        std::stable_sort(rows.begin(), rows.end(), [](const auto &x, const auto &y) { return x.first < y.first; });
        for (const auto &row : rows)
            weakSubjects << row.second;
    }
    // The other way round: the topics mastered, the strongest first, and the
    // subjects with the strongest topic first.
    QVariantList strongSubjects;
    {
        QMap<int, QList<int>> bySubject;
        for (int t = 0; t < m_loaded.state.topics.size(); ++t)
            if (const Topic &topic = m_loaded.state.topics[t]; topic.weight > 0 && topic.realQuestions >= 5 && topic.mastery() >= .66)
                bySubject[topic.subject] << t;
        QList<QPair<double, QVariantMap>> rows;
        for (auto it = bySubject.begin(); it != bySubject.end(); ++it) {
            QList<int> &list = it.value();
            std::stable_sort(list.begin(), list.end(), [&](int x, int y) { return m_loaded.state.topics[x].mastery() > m_loaded.state.topics[y].mastery(); });
            QVariantList topics;
            double sum = 0;
            for (int t : list) {
                const double m = m_loaded.state.topics[t].mastery();
                sum += m;
                topics << QVariantMap{{"topic", m_loaded.state.topics[t].id}, {"name", m_loaded.topics[t].name}, {"share", m}, {"weak", false},
                                      {"percent", QString::number(qRound(100 * m)) + "%"}};
            }
            rows << qMakePair(m_loaded.state.topics[list.first()].mastery(),
                              QVariantMap{{"subject", it.key()}, {"name", subjectName(it.key())}, {"share", sum / list.size()}, {"weak", 0},
                                          {"text", tr("%Ln strong", "", int(list.size()))}, {"topics", topics}});
        }
        std::stable_sort(rows.begin(), rows.end(), [](const auto &x, const auto &y) { return x.first > y.first; });
        for (const auto &row : rows)
            strongSubjects << row.second;
    }
    for (const Row &row : m_db->rows("SELECT * FROM mock_exams WHERE plan_id = ? AND taken_on IS NOT NULL ORDER BY taken_on DESC, id DESC LIMIT 10", {m_plan}))
        mocks << QVariantMap{{"mock", row["id"]}, {"date", QLocale().toString(QDate::fromString(row["taken_on"].toString(), Qt::ISODate), tr("MMM d")).remove('.')},
                             {"size", tr("%Ln questions", "", row["question_count"].toInt())},
                             {"share", row["max_points"].toDouble() > 0 ? qMax(0., row["score_points"].toDouble() / row["max_points"].toDouble()) : 0.},
                             {"text", tr("%1 of %2 points").arg(QLocale().toString(row["score_points"].toDouble(), 'g', 4), QLocale().toString(row["max_points"].toDouble(), 'g', 4))}};
    QString mockText;
    if (m_plan && m_loaded.state.mocks.on) {
        Day next = NoDay;
        for (const auto &day : m_forecast.days)
            if (next == NoDay && day.extras.questions)
                next = day.day;
        mockText = next != NoDay ? tr("Next one on %1.").arg(shortDay(next))
                   : coverage(m_loaded.state) < .2 ? tr("They join the plan once 20% of the weight is in review. You can log one taken elsewhere at any time.")
                                                   : tr("None foreseen. The days for them are set in the routine.");
    }

    const int questions = m_db->value("SELECT COALESCE(SUM(correct_count + wrong_count + blank_count), 0) FROM question_results").toInt();

    // The syllabus: how much of it has been seen, and when all of it will be
    // at the pace of the last four weeks.
    QVariantMap syllabus;
    if (m_plan && !m_loaded.state.topics.isEmpty()) {
        // A subject only likely to come is counted apart: the syllabus is what
        // the notice holds, and a bet, which is planned as if it did.
        int counts[4] = {0, 0, 0, 0}, likely = 0, likelySeen = 0;
        QStringList aside{"0"};
        for (const Topic &topic : m_loaded.state.topics)
            if (m_loaded.state.subjects[topic.subject].probable) {
                ++likely;
                likelySeen += planner::status(topic) != Status::New;
                aside << QString::number(topic.id);
            } else
                ++counts[int(planner::status(topic))];
        const int total = int(m_loaded.state.topics.size()) - likely, fresh = counts[int(Status::New)];
        const QString firm = " AND topic_id NOT IN (" + aside.join(',') + ")";
        // The last four weeks, or the days since study began when fewer: a
        // plan five days old has five days of pace, not four weeks'.
        const QDate first = QDate::fromString(m_db->value("SELECT MIN(study_on) FROM sessions WHERE topic_id IS NOT NULL" + firm).toString(), Qt::ISODate);
        const int window = first.isValid() ? int(std::min<qint64>(28, first.daysTo(today) + 1)) : 0;
        const int recent = m_db->value("SELECT COUNT(*) FROM (SELECT topic_id, MIN(study_on) AS first FROM sessions WHERE topic_id IS NOT NULL" + firm + " GROUP BY topic_id) WHERE first > ?",
                                       {today.addDays(-window).toString(Qt::ISODate)}).toInt();
        QString pace;
        bool late = false;
        if (total == 0)
            pace = tr("Only likely subjects so far: add the notice's to see the pace.");
        else if (fresh == 0)
            pace = tr("Every topic has been seen.");
        else if (window < 7)
            pace = tr("After a week of study, this says when all of it will have been seen.");
        else if (recent > 0) {
            const double weekly = recent * 7. / window;
            const QDate done = today.addDays(qCeil(fresh * 7. / weekly));
            pace = tr("At %1 new topics a week, all of it seen by %2.").arg(QLocale().toString(weekly, 'f', weekly == std::floor(weekly) ? 0 : 1), QLocale().toString(done, tr("MMMM d")));
            late = m_loaded.state.exam != NoDay && done.toJulianDay() > m_loaded.state.exam;
            if (late)
                pace += " " + tr("That is after the exam.");
        } else
            pace = tr("No new topic in the last four weeks.");
        syllabus = {{"total", total}, {"seen", total - fresh}, {"mastered", counts[int(Status::Mastered)]}, {"reviewing", counts[int(Status::Reviewing)]},
                    {"studying", counts[int(Status::Studying)]}, {"new", fresh}, {"share", total ? double(total - fresh) / total : 0.}, {"pace", pace},
                    {"late", late}, {"likely", likely}, {"likelySeen", likelySeen}};
    }

    // Hours by week, the last eight, against what was planned.
    QVariantList weeks;
    double weekMost = 1;
    const QDate monday = today.addDays(1 - today.dayOfWeek());
    for (int w = 7; w >= 0; --w) {
        const QDate from = monday.addDays(-7 * w), to = from.addDays(6);
        const Row sums = m_db->row("SELECT COALESCE(SUM(CASE WHEN is_extra = 0 THEN focus_secs END), 0) / 60 AS done, "
                                   "COALESCE(SUM(CASE WHEN is_extra = 1 THEN focus_secs END), 0) / 60 AS extra FROM sessions WHERE study_on BETWEEN ? AND ? AND " + counted(),
                                   {from.toString(Qt::ISODate), to.toString(Qt::ISODate)});
        const int done = sums["done"].toInt(), extra = sums["extra"].toInt();
        const int planned = m_db->value("SELECT COALESCE(SUM(planned_focus_count), 0) FROM study_days WHERE day_on BETWEEN ? AND ?",
                                        {from.toString(Qt::ISODate), to.toString(Qt::ISODate)}).toInt() * m_settings.study.focusMin;
        weekMost = std::max({weekMost, double(done + extra), double(planned)});
        weeks << QVariantMap{{"label", QLocale().toString(from, tr("d/M"))}, {"done", done}, {"extra", extra}, {"planned", planned},
                             {"text", extra ? tr("%1 + %2 extra").arg(duration(done), duration(extra)) : duration(done)}, {"current", w == 0}};
    }
    for (QVariant &value : weeks) {
        QVariantMap one = value.toMap();
        one["doneShare"] = one["done"].toDouble() / weekMost;
        one["plannedShare"] = one["planned"].toDouble() / weekMost;
        one["extraShare"] = one["extra"].toDouble() / weekMost;
        value = one;
    }

    // How much of what was planned in the last 30 days was done.
    const int plannedMonth = m_db->value("SELECT COALESCE(SUM(planned_focus_count), 0) FROM study_days WHERE day_on >= ? AND day_on < ?",
                                         {today.addDays(-30).toString(Qt::ISODate), today.toString(Qt::ISODate)}).toInt() * m_settings.study.focusMin;
    const int doneMonth = m_db->value("SELECT COALESCE(SUM(focus_secs), 0) / 60 FROM sessions WHERE study_on >= ? AND study_on < ? AND is_extra = 0 AND " + counted(),
                                      {today.addDays(-30).toString(Qt::ISODate), today.toString(Qt::ISODate)}).toInt();
    const QVariantMap kept = plannedMonth > 0 ? QVariantMap{{"share", double(doneMonth) / plannedMonth}, {"text", tr("%1 of %2 planned").arg(duration(doneMonth), duration(plannedMonth))}}
                                              : QVariantMap();
    // Reviews: what is due, and how the last 30 days of them went.
    const int due = m_db->value("SELECT COUNT(*) FROM topic_memory WHERE due_on <= ?", {today.toString(Qt::ISODate)}).toInt();
    const Row reviewed = m_db->row("SELECT COUNT(*) AS n, SUM(rating >= 3) AS good FROM reviews WHERE reviewed_on > ?", {today.addDays(-30).toString(Qt::ISODate)});
    const QVariantMap reviews{{"due", due}, {"done", reviewed["n"].toInt()},
                              {"recall", reviewed["n"].toInt() ? QVariant(qRound(100. * reviewed["good"].toInt() / reviewed["n"].toInt())) : QVariant()}};

    // Which subjects, and which of their topics, have come back most often in
    // review: every review focus logged for a topic of this plan.
    QVariantList mostReviewed;
    int reviewTotal = 0;
    {
        QSet<int> mine;
        for (const Topic &topic : m_loaded.state.topics)
            mine.insert(topic.id);
        struct One { QString name; int count = 0; QList<QPair<int, QString>> topics; };
        QMap<int, One> bySubject;
        for (const Row &row : m_db->rows("SELECT t.id, t.name, t.subject_id, sj.name AS subject, COUNT(*) AS n FROM sessions s JOIN topics t ON t.id = s.topic_id "
                                         "JOIN subjects sj ON sj.id = t.subject_id WHERE s.kind = 'review' GROUP BY t.id ORDER BY n DESC, t.name")) {
            if (!mine.contains(row["id"].toInt()))
                continue;
            One &one = bySubject[row["subject_id"].toInt()];
            one.name = row["subject"].toString();
            one.count += row["n"].toInt();
            one.topics << qMakePair(row["n"].toInt(), row["name"].toString());
            reviewTotal += row["n"].toInt();
        }
        QList<One> ranked = bySubject.values();
        std::stable_sort(ranked.begin(), ranked.end(), [](const One &a, const One &b) { return a.count > b.count; });
        const int most = ranked.isEmpty() ? 1 : ranked.first().count;
        for (const One &one : ranked) {
            QStringList top;
            for (int i = 0; i < one.topics.size() && i < 3; ++i)
                top << tr("%1 %2×").arg(one.topics[i].second).arg(one.topics[i].first);
            if (one.topics.size() > 3)
                top << tr("+%Ln more", "", int(one.topics.size()) - 3);
            mostReviewed << QVariantMap{{"name", one.name}, {"count", tr("%Ln×", "", one.count)}, {"share", double(one.count) / most}, {"topics", top.join("  ·  ")}};
        }
    }

    // Achievements, worked out from the history each time: the date is when
    // it was first true, and a few stay hidden until then.
    QVariantList achievements;
    int earnedCount = 0;
    {
        auto dateOf = [&](const QVariant &v) { return QDate::fromString(v.toString(), Qt::ISODate); };
        // The day a running total, day by day, first reached `goal`.
        auto reached = [&](const QString &sql, int goal) {
            int sum = 0;
            for (const Row &row : m_db->rows(sql)) {
                sum += row["n"].toInt();
                if (sum >= goal)
                    return std::make_pair(sum, dateOf(row["d"]));
            }
            return std::make_pair(sum, QDate());
        };
        const QString questionsSql = "SELECT answered_on AS d, SUM(correct_count + wrong_count + blank_count) AS n FROM question_results GROUP BY answered_on ORDER BY answered_on";
        const QString reviewsSql = "SELECT study_on AS d, COUNT(*) AS n FROM sessions WHERE kind = 'review' GROUP BY study_on ORDER BY study_on";
        auto add = [&](const QString &code, const QString &title, const QString &text, const QString &icon, QDate on, int have = -1, int goal = 0, bool hidden = false) {
            const bool earned = on.isValid();
            earnedCount += earned;
            // The group gives the emblem its colour, the tier its rim.
            static const QHash<QString, QPair<QString, int>> kinds{
                {"first", {"streak", 1}}, {"streak7", {"streak", 1}}, {"streak30", {"streak", 2}}, {"streak100", {"streak", 3}},
                {"comeback", {"streak", 1}}, {"marathon", {"secret", 2}}, {"q100", {"questions", 1}}, {"q500", {"questions", 1}},
                {"q2000", {"questions", 2}}, {"q5000", {"questions", 3}}, {"sharp", {"questions", 2}}, {"redo", {"method", 2}},
                {"deck", {"method", 1}}, {"notes", {"method", 1}}, {"review1", {"review", 1}}, {"review50", {"review", 2}},
                {"insist", {"review", 2}}, {"mastered", {"syllabus", 1}}, {"half", {"syllabus", 2}}, {"all", {"syllabus", 3}},
                {"subject", {"syllabus", 2}}, {"cycle1", {"routine", 1}}, {"cycle5", {"routine", 3}}, {"week", {"routine", 2}},
                {"mock1", {"mock", 1}}, {"mock5", {"mock", 2}}, {"early", {"secret", 1}}, {"night", {"secret", 1}}};
            const auto kind = kinds.value(code, {"method", 1});
            achievements << QVariantMap{{"code", code}, {"group", kind.first}, {"tier", kind.second}, {"title", title}, {"text", text}, {"icon", icon}, {"earned", earned}, {"hidden", hidden && !earned},
                                        {"date", earned ? QLocale().toString(on, tr("MMM d, yyyy")) : QString()},
                                        {"progress", !earned && goal > 0 ? tr("%1 of %2").arg(QLocale().toString(qMin(have, goal)), QLocale().toString(goal)) : QString()},
                                        {"share", !earned && goal > 0 ? double(qMin(have, goal)) / goal : 0.}};
        };
        const QDate firstSession = dateOf(m_db->value("SELECT MIN(study_on) FROM sessions"));
        add("first", tr("First step"), tr("Log your first focus."), "play", firstSession);
        add("streak7", tr("One week"), tr("Study 7 days in a row."), "fire", streakOn.value(7), best, 7);
        add("streak30", tr("One month"), tr("Study 30 days in a row."), "fire", streakOn.value(30), best, 30);
        add("streak100", tr("Hundred"), tr("Study 100 days in a row."), "fire", streakOn.value(100), best, 100);
        add("comeback", tr("Back again"), tr("Study again after more than a week away. Starting over counts."), "refresh", comeback);
        add("marathon", tr("Marathon"), tr("Four hours of focus in one day."), "timer", longDay, -1, 0, true);
        for (const auto &[goal, code, title] : {std::tuple{100, "q100", tr("Warm-up")}, {500, "q500", tr("Five hundred")}, {2000, "q2000", tr("Two thousand")}, {5000, "q5000", tr("Five thousand")}}) {
            const auto [have, on] = reached(questionsSql, goal);
            add(code, title, tr("Answer %1 questions.").arg(QLocale().toString(goal)), "target", on, have, goal);
        }
        add("sharp", tr("Sharp"), tr("90% right in a session of 30 questions or more."), "bolt",
            dateOf(m_db->value("SELECT MIN(answered_on) FROM question_results WHERE correct_count + wrong_count + blank_count >= 30 "
                               "AND correct_count * 10 >= 9 * (correct_count + wrong_count + blank_count)")));
        {
            const QString sql = "SELECT study_on AS d, COUNT(*) AS n FROM sessions WHERE redone > 0 GROUP BY study_on ORDER BY study_on";
            const auto [have, on] = reached(sql, 10);
            add("redo", tr("No dodging"), tr("Redo the mistakes notebook 10 times."), "history", on, have, 10);
        }
        {
            const QString sql = "SELECT date(created_at, 'unixepoch', 'localtime') AS d, COUNT(*) AS n FROM flashcards GROUP BY d ORDER BY d";
            const auto [have, on] = reached(sql, 25);
            add("deck", tr("Deck"), tr("Make 25 flashcards."), "notebook", on, have, 25);
        }
        {
            const QString sql = "SELECT study_on AS d, COUNT(*) AS n FROM sessions WHERE note IS NOT NULL GROUP BY study_on ORDER BY study_on";
            const auto [have, on] = reached(sql, 10);
            add("notes", tr("Notes ahead"), tr("Leave 10 notes for next time."), "edit", on, have, 10);
        }
        {
            const auto [have, on] = reached(reviewsSql, 1);
            add("review1", tr("Look back"), tr("Do your first review."), "eye", on);
            const auto [many, at] = reached(reviewsSql, 50);
            add("review50", tr("Memory"), tr("Do 50 reviews."), "bulb", at, many, 50);
        }
        add("insist", tr("Persistent"), tr("Review the same topic 5 times."), "refresh",
            dateOf(m_db->value("SELECT MIN(d) FROM (SELECT study_on AS d, ROW_NUMBER() OVER (PARTITION BY topic_id ORDER BY study_on, started_at) AS k "
                               "FROM sessions WHERE kind = 'review') WHERE k = 5")));
        // The syllabus has no history of statuses: these carry today's date
        // the first time they show up, and none after.
        const int total = syllabus.value("total").toInt(), seen = syllabus.value("seen").toInt(), mastered = syllabus.value("mastered").toInt();
        const QDate now = total ? today : QDate();
        auto undated = [&] { QVariantMap last = achievements.last().toMap(); last["date"] = QString(); achievements.last() = last; };
        add("mastered", tr("Mastered"), tr("Master a topic."), "decagram", mastered > 0 ? now : QDate(), mastered, 1);
        undated();
        add("half", tr("Halfway"), tr("See half of the syllabus."), "syllabus", total && seen * 2 >= total ? now : QDate(), seen, qMax(1, (total + 1) / 2));
        undated();
        add("all", tr("Whole syllabus"), tr("See every topic of the syllabus."), "trophy", total && seen >= total ? now : QDate(), seen, qMax(1, total));
        undated();
        {
            bool closed = false;
            QVector<int> left(m_loaded.state.subjects.size(), 0), any(m_loaded.state.subjects.size(), 0);
            for (const Topic &topic : m_loaded.state.topics) {
                any[topic.subject] = 1;
                left[topic.subject] += planner::status(topic) == Status::New;
            }
            for (int i = 0; i < left.size(); ++i)
                closed = closed || (any[i] && !left[i]);
            add("subject", tr("Subject done"), tr("See every topic of one subject."), "checkCircle", closed ? now : QDate());
        undated();
        }
        // Laps, not rebuilds: see LapSql.
        const Rows laps = m_db->rows("SELECT started_on FROM cycles WHERE plan_id = ? AND reason_code NOT LIKE '%\\_changed' ESCAPE '\\' ORDER BY number", {m_plan});
        const int cycle = int(laps.size());
        auto cycleOn = [&](int number) { return number <= cycle ? dateOf(laps[number - 1]["started_on"]) : QDate(); };
        add("cycle1", tr("Full circle"), tr("Close a cycle of the plan."), "chartLine", cycleOn(2), qMax(0, cycle - 1), 1);
        add("cycle5", tr("Five laps"), tr("Close five cycles of the plan."), "trend", cycleOn(6), qMax(0, cycle - 1), 5);
        {
            // A week whose planned focuses were all done.
            QDate on;
            for (const Row &row : m_db->rows("SELECT strftime('%Y-%W', day_on) AS w, MAX(day_on) AS d, SUM(planned_focus_count) AS p FROM study_days "
                                             "GROUP BY w HAVING p > 0 ORDER BY w")) {
                const QDate last = dateOf(row["d"]);
                if (last.addDays(7 - last.dayOfWeek()) >= today)
                    continue;  // not over yet
                const int done = m_db->value("SELECT COALESCE(SUM(focus_secs), 0) / 60 FROM sessions WHERE strftime('%Y-%W', study_on) = ? AND is_extra = 0 AND " + counted(), {row["w"]}).toInt();
                if (done >= row["p"].toInt() * m_settings.study.focusMin) {
                    on = last;
                    break;
                }
            }
            add("week", tr("Full week"), tr("Do every focus planned for a week."), "calendar", on);
        }
        {
            const auto [have, on] = reached("SELECT taken_on AS d, COUNT(*) AS n FROM mock_exams WHERE taken_on IS NOT NULL GROUP BY taken_on ORDER BY taken_on", 1);
            add("mock1", tr("Rehearsal"), tr("Take a mock exam."), "flag", on);
            const auto [many, at] = reached("SELECT taken_on AS d, COUNT(*) AS n FROM mock_exams WHERE taken_on IS NOT NULL GROUP BY taken_on ORDER BY taken_on", 5);
            add("mock5", tr("Dress rehearsal"), tr("Take five mock exams."), "school", at, many, 5);
        }
        add("early", tr("Early bird"), tr("Start a focus before 7 in the morning."), "coffee",
            dateOf(m_db->value("SELECT MIN(study_on) FROM sessions WHERE timer_mode <> 'manual' AND CAST(strftime('%H', started_at, 'unixepoch', 'localtime') AS INTEGER) < 7")), -1, 0, true);
        add("night", tr("Night owl"), tr("Study past 11 at night."), "clock",
            dateOf(m_db->value("SELECT MIN(study_on) FROM sessions WHERE timer_mode <> 'manual' AND CAST(strftime('%H', ended_at, 'unixepoch', 'localtime') AS INTEGER) >= 23")), -1, 0, true);
    }

    m_progressView = {{"syllabus", syllabus}, {"weeks", weeks}, {"kept", kept}, {"reviews", reviews}, {"cells", cells}, {"months", months}, {"hours", hours < 60 ? duration(hours) : tr("%1h").arg(QLocale().toString(hours / 60))}, {"questions", QLocale().toString(questions)},
                      {"streak", tr("%Ln days", "", current)}, {"best", tr("%Ln days", "", best)}, {"streakDays", current}, {"bestDays", best},
                      {"freezes", freezes}, {"mostFreezes", MostFreezes}, {"week", week}, {"nextMilestone", next}, {"todayMinutes", todayMinutes},
                      {"streakGoal", StreakMinutes}, {"litToday", todayMinutes >= StreakMinutes}, {"estimate", estimate}, {"subjects", subjects}, {"empty", minutes.isEmpty()},
                      {"right", right}, {"boards", boards}, {"weak", weak}, {"weakSubjects", weakSubjects}, {"strongSubjects", strongSubjects}, {"mocks", mocks}, {"mockText", mockText}, {"reviewed", mostReviewed}, {"achievements", achievements}, {"achieved", tr("%1 of %2").arg(earnedCount).arg(achievements.size())}, {"achievedShort", QString("%1/%2").arg(earnedCount).arg(achievements.size())}, {"reviewTotal", reviewTotal ? tr("%Ln reviews done", "", reviewTotal) : QString()}};
}

QVariantMap Backend::activityOn(const QString &date) const {
    const QDate day = QDate::fromString(date, Qt::ISODate);
    const int minutes = m_db->value("SELECT COALESCE(SUM(focus_secs), 0) / 60 FROM sessions WHERE study_on = ? AND " + counted(), {date}).toInt();
    const int lessons = m_settings.study.baseCounts ? 0 : m_db->value("SELECT COALESCE(SUM(focus_secs), 0) / 60 FROM sessions WHERE study_on = ? AND kind = 'lesson'", {date}).toInt();
    const int questions = m_db->value("SELECT COALESCE(SUM(correct_count + wrong_count + blank_count), 0) FROM question_results WHERE answered_on = ?", {date}).toInt();
    QString text = minutes ? tr("%1 of focus").arg(duration(minutes)) : lessons ? QString() : tr("nothing logged");
    if (lessons)
        text += (text.isEmpty() ? QString() : ", ") + tr("%1 of foundation").arg(duration(lessons));
    if (questions)
        text += ", " + tr("%Ln questions", "", questions);
    return {{"text", tr("%1: %2").arg(longDay(day), text)}};
}

void Backend::buildSession() {
    m_sessionView.clear();
    if (!m_db || !m_timer.active())
        return;
    Row row = m_db->row("SELECT t.name, s.name AS subject FROM topics t JOIN subjects s ON s.id = t.subject_id WHERE t.id = ?", {m_timer.state().topic});
    const QString kind = m_timer.state().kind;
    if (row.isEmpty())
        row = {{"name", kindName(kind)}, {"subject", ""}};
    m_sessionView = {{"title", row["name"]}, {"subject", row["subject"]}, {"kind", kind}, {"kindName", kindName(kind)}, {"task", m_timer.taskId()}, {"topic", m_timer.state().topic}};
}

QVariantMap Backend::taskDetail(int task, int turn) const {
    QVariantMap view;
    int topic = -1;
    if (task) {
        const Row row = m_db->row("SELECT * FROM tasks WHERE id = ?", {task});
        topic = m_loaded.topicIndex.value(row["topic_id"].toInt(), -1);
        view = {{"task", task}, {"kind", row["kind"]}, {"reason", reason(row["reason_code"].toString(), QJsonDocument::fromJson(row["reason_args"].toString().toUtf8()).object().toVariantMap())},
                {"when", tr("today")}, {"length", row["planned_focus_count"].toInt() ? tr("%Ln focuses", "", row["planned_focus_count"].toInt()) : tr("About %Ln min", "", row["planned_min"].toInt())},
                {"planned", row["status"] == "planned"}};
    } else {
        for (const auto &day : m_forecast.days)
            for (const Task &t : day.tasks)
                if (t.turn == turn && topic < 0) {
                    topic = t.topic;
                    const QString kind = t.kind == Activity::Theory ? "theory" : "questions";
                    view = {{"task", 0}, {"kind", kind}, {"reason", tr("The subject's turn in the cycle")}, {"when", tr("%1, foreseen").arg(shortDay(day.day))},
                            {"length", tr("%Ln focuses", "", t.focuses)}, {"planned", false}};
                }
    }
    if (topic < 0) {
        if (!task || view["kind"].toString().isEmpty())
            return {};
        const QVariantMap row = m_todayRows.at(m_todayRows.indexOf("task" + QString::number(task)));
        view.insert({{"topic", 0}, {"title", row["title"]}, {"subject", ""}, {"kindName", kindName(view["kind"].toString())}, {"status", ""}, {"mastery", ""}});
        if (view["kind"] == "lesson")
            view["url"] = m_db->value("SELECT l.url FROM lessons l JOIN tasks k ON k.topic_id = l.topic_id WHERE k.id = ?", {task});
        return view;
    }
    const Topic &t = m_loaded.state.topics[topic];
    view["topic"] = t.id;
    view["title"] = m_loaded.topics[topic].name;
    view["subject"] = subjectName(t.subject);
    view["kindName"] = kindName(view["kind"].toString());
    view["status"] = statusName(t);
    view["mastery"] = tr("%1% estimated mastery").arg(qRound(100 * t.mastery()));
    return view;
}

// "reviewed 4×, last on Dec 20": how often a topic came back in review.
static QString reviewedLine(Database *db, int topic) {
    const Row row = db->row("SELECT COUNT(*) AS n, MAX(study_on) AS last FROM sessions WHERE topic_id = ? AND kind = 'review'", {topic});
    if (!row["n"].toInt())
        return {};
    return Backend::tr("reviewed %Ln×, last on %1", "", row["n"].toInt()).arg(QLocale().toString(QDate::fromString(row["last"].toString(), Qt::ISODate), Backend::tr("MMM d")));
}

QVariantMap Backend::topicQuestionHistory(int topic) const {
    if (!m_db)
        return {};
    // Two kinds of questions: new ones, from question days, extra practice,
    // mock exams and what a review had time for, which compare with a
    // question bank; and the mistakes notebook's, redone in reviews. A
    // session's results hold both; it says how many were redone and, when
    // told, how many of those were wrong again.
    QVariantList rows;
    int fresh[3] = {}, notebook[2] = {};  // right, wrong, blank; right, wrong
    bool known = true;                     // every redoing said its wrong again
    for (const Row &row : m_db->rows("SELECT q.correct_count AS c, q.wrong_count AS w, q.blank_count AS b, q.answered_on AS d, s.kind, s.ended_at, s.is_extra, "
                                     "q.mock_exam_id AS mock, s.redone, s.redone_wrong "
                                     "FROM question_results q LEFT JOIN sessions s ON s.id = q.session_id WHERE q.topic_id = ? "
                                     "ORDER BY q.answered_on, COALESCE(s.ended_at, 0), q.id", {topic})) {
        const int c = row["c"].toInt(), w = row["w"].toInt(), b = row["b"].toInt();
        const int redone = qMin(row["redone"].toInt(), c + w + b);
        const bool told = !redone || !row["redone_wrong"].isNull();
        known = known && told;
        const int missed = std::min({row["redone_wrong"].toInt(), redone, w});
        const int newRight = c - (redone - missed), newWrong = w - missed;
        fresh[0] += newRight;
        fresh[1] += newWrong;
        fresh[2] += b;
        notebook[0] += redone - missed;
        notebook[1] += missed;
        const QDate day = QDate::fromString(row["d"].toString(), Qt::ISODate);
        QString when = QLocale().toString(day, tr("MMM d")).remove('.');
        if (!row["ended_at"].isNull())
            when += " · " + QLocale().toString(QDateTime::fromSecsSinceEpoch(row["ended_at"].toLongLong()).time(), "HH:mm");
        const QString kind = !row["mock"].isNull() ? QString("mock") : row["is_extra"].toInt() == 1 ? QString("extra") : row["kind"].toString();
        const int asked = newRight + newWrong + b;
        rows.prepend(QVariantMap{{"when", when}, {"kind", kind == "extra" ? QString("questions") : kind}, {"kindName", kind == "extra" ? tr("Extra") : kindName(kind)},
                                 {"newDone", asked}, {"newRight", told ? QVariant(newRight) : QVariant()}, {"newWrong", told ? QVariant(newWrong) : QVariant()}, {"blank", b},
                                 {"redone", redone}, {"redoneWrong", told ? QVariant(missed) : QVariant()},
                                 {"share", c + w + b ? double(c) / (c + w + b) : 0.}});
    }
    auto sum = [&](const QString &key, const QString &name, int r, int w, int b, bool sure) {
        return QVariantMap{{"key", key}, {"name", name}, {"done", r + w + b}, {"right", sure ? QVariant(r) : QVariant()}, {"wrong", sure ? QVariant(w) : QVariant()},
                           {"blank", b}, {"share", r + w + b && sure ? double(r) / (r + w + b) : -1.}};
    };
    const int right = fresh[0] + notebook[0], wrong = fresh[1] + notebook[1];
    const QVariantList totals{sum("new", tr("New questions"), fresh[0], fresh[1], fresh[2], known),
                              sum("notebook", tr("Mistakes notebook"), notebook[0], notebook[1], 0, known),
                              sum("all", tr("All"), right, wrong, fresh[2], true)};
    return {{"rows", rows}, {"totals", totals}, {"right", right}, {"wrong", wrong}, {"blank", fresh[2]}, {"done", right + wrong + fresh[2]}};
}

QVariantMap Backend::topicView(int id) const {
    const int index = m_loaded.topicIndex.value(id, -1);
    if (!m_db || index < 0)
        return {};
    const Topic &t = m_loaded.state.topics[index];
    const Store::TopicInfo &info = m_loaded.topics[index];
    QVariantList sessions, needs;
    for (const Row &row : m_db->rows("SELECT s.*, q.correct_count AS c, q.correct_count + q.wrong_count + q.blank_count AS n, r.rating FROM sessions s "
                                     "LEFT JOIN question_results q ON q.session_id = s.id LEFT JOIN reviews r ON r.session_id = s.id "
                                     "WHERE s.topic_id = ? ORDER BY s.study_on DESC, s.started_at DESC", {id})) {
        QStringList words{duration(row["focus_secs"].toInt() / 60)};
        if (row["n"].toInt())
            words << tr("%1 of %2 right").arg(row["c"].toInt()).arg(row["n"].toInt());
        if (row["rating"].toInt())
            words << QStringList{tr("forgot"), tr("hard"), tr("good"), tr("easy")}.value(row["rating"].toInt() - 1);
        sessions << QVariantMap{{"session", row["id"]}, {"kind", row["kind"]}, {"kindName", kindName(row["kind"].toString())},
                                {"date", QLocale().toString(QDate::fromString(row["study_on"].toString(), Qt::ISODate), tr("MMM d")).remove('.')}, {"text", words.join(", ")}};
    }
    for (const Row &row : m_db->rows("SELECT t.id, t.name FROM topic_prerequisites p JOIN topics t ON t.id = p.requires_id WHERE p.topic_id = ? ORDER BY p.id", {id}))
        if (!m_loaded.topicIndex.contains(row["id"].toInt()))  // a lesson
            needs << QVariantMap{{"topic", row["id"]}, {"name", row["name"]}};
    for (int r : t.requires_)
        needs << QVariantMap{{"topic", m_loaded.state.topics[r].id}, {"name", m_loaded.topics[r].name}};
    QString ahead;
    if (t.reinforceMin > 0)
        ahead = t.failStreak >= FailLimit ? tr("Several hard reviews in a row. Reviews wait for %Ln min of theory.", "", t.reinforceMin)
                                  : tr("Theory asked for: the reviews wait for %Ln min of it.", "", t.reinforceMin);
    else if (t.memory && t.dueOn <= todayNumber())
        ahead = tr("Review due now.");
    else if (t.memory)
        ahead = tr("Next review on %1.").arg(shortDay(t.dueOn));
    else if (!t.theoryDone && t.theoryMin < t.theoryGoal)
        ahead = tr("%1 of %2 of theory.").arg(duration(t.theoryMin), duration(t.theoryGoal));
    else
        ahead = tr("%1 of %2 of practice before the first review.").arg(duration(t.practiceMin), duration(t.practiceGoal));
    return {{"topic", id}, {"name", info.name}, {"size", info.size}, {"subject", subjectName(t.subject)}, {"status", statusName(t)}, {"level", info.level},
            {"ownLevel", info.ownLevel}, {"mastery", qRound(100 * t.mastery())}, {"questions", tr("%Ln questions answered", "", t.realQuestions)}, {"reviewed", reviewedLine(m_db.get(), id)},
            {"ahead", ahead}, {"sessions", sessions}, {"needs", needs}};
}

QVariantList Backend::otherTopics(int id) const {
    QVariantList list;
    for (int i = 0; i < m_loaded.topics.size(); ++i)
        if (m_loaded.state.topics[i].id != id)
            list << QVariantMap{{"topic", m_loaded.state.topics[i].id}, {"name", m_loaded.topics[i].name}, {"subject", subjectName(m_loaded.state.topics[i].subject)}};
    for (const Row &row : m_db->rows("SELECT t.id, t.name, b.name AS track FROM lessons l JOIN topics t ON t.id = l.topic_id JOIN base_tracks b ON b.id = l.track_id "
                                     "ORDER BY b.position, l.position"))
        if (!m_loaded.topicIndex.contains(row["id"].toInt()) && row["id"].toInt() != id)
            list << QVariantMap{{"topic", row["id"]}, {"name", row["name"]}, {"subject", row["track"]}};
    return list;
}

QVariantList Backend::topicAnswers(int subject) const {
    QVariantList list;
    if (!m_db)
        return list;
    for (const Row &row : m_db->rows("SELECT t.id, t.name, SUM(q.correct_count) AS c, SUM(q.correct_count + q.wrong_count + q.blank_count) AS n "
                                     "FROM question_results q JOIN topics t ON t.id = q.topic_id WHERE t.subject_id = ? AND q.mock_exam_id IS NULL "
                                     "GROUP BY t.id HAVING n > 0 ORDER BY 1.0 * c / n, n DESC", {subject})) {
        const int n = row["n"].toInt(), c = row["c"].toInt();
        list << QVariantMap{{"topic", row["id"]}, {"name", row["name"]}, {"share", double(c) / n}, {"enough", n >= 5},
                            {"text", tr("%1 of %2").arg(c).arg(n)}, {"percent", QString("%1%").arg(qRound(100. * c / n))}};
    }
    return list;
}

QVariantList Backend::studiedToday() const {
    QVariantList list;
    if (!m_db)
        return list;
    for (const Row &row : m_db->rows("SELECT topic_id, MAX(ended_at) AS last FROM sessions WHERE study_on = ? AND topic_id IS NOT NULL "
                                     "GROUP BY topic_id ORDER BY last DESC", {openDate().toString(Qt::ISODate)})) {
        const int i = m_loaded.topicIndex.value(row["topic_id"].toInt(), -1);
        if (i >= 0)
            list << QVariantMap{{"topic", m_loaded.state.topics[i].id}, {"name", m_loaded.topics[i].name}, {"subject", subjectName(m_loaded.state.topics[i].subject)}};
    }
    return list;
}

QString Backend::focusText(int minutes) const {
    const int count = focuses(m_settings.study, minutes);
    return count ? tr("about %Ln focuses", "", count) + " (" + duration(count * m_settings.study.focusMin) + ")" : tr("day off");
}

QString Backend::dateText(const QString &iso) const {
    const QDate date = QDate::fromString(iso, Qt::ISODate);
    return date.isValid() ? date.toString(tr("yyyy-MM-dd")) : QString();
}

QString Backend::parseDate(const QString &text) const {
    QDate date = QDate::fromString(text.trimmed(), tr("yyyy-MM-dd"));
    if (!date.isValid())
        date = QDate::fromString(text.trimmed(), Qt::ISODate);
    return date.isValid() ? date.toString(Qt::ISODate) : QString();
}

QString Backend::dateHint() const { return tr("year-month-day"); }

QString Backend::dayName(int weekday) const { return capitalized(QLocale().standaloneDayName(weekday + 1)); }

QString Backend::reminderTitle() const { return tr("Before the day ends"); }

// What `omastudy remind` says in the evening of a day with no study yet, or
// nothing. The app may not have been opened today, so today's list may have
// to be foreseen.
QString Backend::reminderText() const {
    if (!m_plan)
        return {};
    const Day now = todayNumber();
    const State &state = m_loaded.state;
    const int minutes = m_db->value("SELECT COALESCE(SUM(focus_secs), 0) / 60 FROM sessions WHERE study_on = ?", {Store::iso(now)}).toInt();
    const Phase fase = phase(state, now);
    if (minutes >= StreakMinutes || now < state.start || fase == Phase::Over || fase == Phase::Eve
        || !m_db->value("SELECT 1 FROM active_session WHERE study_on = ?", {Store::iso(now)}).isNull())
        return {};
    const int focuses = m_todayView["left"].toInt();
    if (focuses == 0 || capacity(state, now) == 0)
        return {};
    // A light day can't break the streak, so it only says what is left.
    const int streak = dayKind(state, now) == DayKind::Light ? 0 : m_progressView["streakDays"].toInt();
    if (streak > 0)
        return tr("There is still time: 15 minutes keep your %Ln day streak.", "", streak);
    int reviews = 0;
    QString first;
    for (const QVariantMap &row : m_todayRows.rows()) {
        if (row["done"].toBool())
            continue;
        if (row["kind"] == "review")
            reviews += row["row"] == "task";
        else if (first.isEmpty())
            first = row["title"].toString();
    }
    QStringList parts{tr("You haven't studied today yet."), tr("%Ln focuses today.", "", focuses)};
    if (reviews)
        parts << tr("%Ln reviews.", "", reviews);
    if (!first.isEmpty())
        parts << tr("First up: %1.").arg(first);
    return parts.join(" ");
}

// Two sets of topics side by side: what they share, how much of it was
// already studied, and what each has alone.
QVariantMap comparison(const QString &other, const QString &mine, const QList<ComparedTopic> &theirs, const QList<ComparedTopic> &ours) {
    QHash<int, int> had;
    for (int i = 0; i < ours.size(); ++i)
        had[ours[i].id] = i;
    QVariantList shared, fresh, left;
    QSet<int> met;
    int studied = 0;
    auto row = [](const ComparedTopic &one) {
        return QVariantMap{{"row", "topic"}, {"name", one.name}, {"subject", one.subject}, {"studied", one.studied},
                           {"detail", one.studied ? Backend::tr("%1, studied").arg(one.subject) : one.subject}};
    };
    int known = 0;
    for (const ComparedTopic &one : theirs) {
        if (one.id && had.contains(one.id)) {
            if (met.contains(one.id))
                continue;
            met << one.id;
            shared << row(one);
            studied += one.studied;
        } else {
            fresh << row(one);
            known += one.studied;
        }
    }
    for (const ComparedTopic &one : ours)
        if (!met.contains(one.id))
            left << row(one);
    QVariantList rows;
    auto add = [&](const QString &name, const QVariantList &list) {
        if (list.isEmpty())
            return;
        rows << QVariantMap{{"row", "group"}, {"name", name}, {"detail", Backend::tr("%Ln topics", "", list.size())}};
        rows += list;
    };
    add(Backend::tr("In both"), shared);
    add(Backend::tr("Only in %1").arg(other), fresh);
    add(Backend::tr("Only in %1").arg(mine), left);
    return {{"other", other}, {"mine", mine}, {"shared", shared.size()}, {"studied", studied}, {"fresh", fresh.size()}, {"known", known}, {"left", left.size()}, {"rows", rows}};
}

QList<ComparedTopic> Backend::topicsOf(int plan) const {
    QList<ComparedTopic> out;
    for (const Row &row : m_db->rows("SELECT t.id, t.name, ps.label, MIN(ps.position * 100000 + i.position) AS place, "
                                     "EXISTS(SELECT 1 FROM topic_memory m WHERE m.topic_id = t.id) OR t.theory_done_on IS NOT NULL AS studied "
                                     "FROM topics t JOIN syllabus_item_topics x ON x.topic_id = t.id JOIN syllabus_items i ON i.id = x.item_id "
                                     "JOIN plan_subjects ps ON ps.id = i.plan_subject_id WHERE ps.plan_id = ? AND i.removed_at IS NULL GROUP BY t.id ORDER BY place", {plan}))
        out << ComparedTopic{row["id"].toInt(), row["name"].toString(), row["label"].toString(), row["studied"].toBool()};
    return out;
}

QVariantMap Backend::comparePlans(int mine, int other) const {
    if (!m_db)
        return {};
    auto name = [&](int id) { return m_db->value("SELECT name FROM plans WHERE id = ?", {id}).toString(); };
    return comparison(name(other), name(mine), topicsOf(other), topicsOf(mine));
}
