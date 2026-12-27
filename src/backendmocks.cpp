// Mock exams and foundation lessons: what runs beside the cycle.
#include "backend.h"

#include <QJsonDocument>
#include <QJsonObject>
#include <QLocale>
#include <QUrl>
#include <algorithm>
#include <cmath>

using namespace planner;

namespace {

struct LessonSet {
    const char *code;
    QStringList names;
};

// Short enough to finish, in the order each one needs the one before. The
// names are content, as the topics of a syllabus are, so they aren't translated.
const QList<LessonSet> &lessonList() {
    static const QList<LessonSet> sets{
        {"math", {"Operações com números inteiros e prioridade", "Frações: simplificar, somar e multiplicar", "Números decimais", "Potenciação e radiciação",
                  "Múltiplos, divisores, MMC e MDC", "Razão e proporção básicas", "Regra de três simples", "Regra de três composta", "Porcentagem básica",
                  "Expressões algébricas", "Equação do primeiro grau", "Sistemas de equações", "Equação do segundo grau", "Conjuntos", "Leitura de gráficos e tabelas"}},
        {"portuguese", {"Classes de palavras: visão geral", "Substantivo, adjetivo e advérbio", "Pronomes", "Verbo: tempos e modos", "Preposição e conjunção",
                        "Sujeito e predicado", "Complementos do verbo", "Período simples e composto", "Acentuação gráfica", "Vírgula: usos básicos"}}};
    return sets;
}

QString setName(const QString &code) { return code == "math" ? "Matemática básica" : "Português básico"; }

QString cleanUrl(const QString &text) {
    const QUrl url = QUrl::fromUserInput(text.trimmed());
    return url.isValid() && (url.scheme() == "https" || url.scheme() == "http") ? url.toString() : QString();
}

} // namespace

// --- the day

void Backend::addExtras(int &position) {
    const Day now = todayNumber();
    const State ahead = afterToday();
    const Extras extra = extras(ahead, now, usedToday(ahead));
    auto add = [&](const QString &kind, int focuses, const QVariant &topic, const QVariantMap &args) {
        m_db->insert("tasks", {{"plan_id", m_plan}, {"topic_id", topic}, {"kind", kind}, {"planned_on", Store::iso(now)}, {"position", ++position},
                               {"planned_min", qMax(1, args.value("minutes", focuses * m_settings.study.focusMin).toInt())}, {"planned_focus_count", focuses},
                               {"reason_code", kind}, {"reason_args", QString::fromUtf8(QJsonDocument(QJsonObject::fromVariantMap(args)).toJson(QJsonDocument::Compact))}});
    };
    if (extra.questions) {
        const int minutes = int(std::lround(extra.questions * ahead.mocks.minutesEach));
        add("mock", extra.mock, QVariant(), {{"questions", extra.questions}, {"full", extra.full}, {"minutes", minutes}});
        add("mock_fix", extra.fix, QVariant(), {});
    }
    if (extra.practice)
        m_db->insert("tasks", {{"plan_id", m_plan}, {"kind", "practice"}, {"planned_on", Store::iso(now)}, {"position", ++position}, {"planned_min", m_settings.study.focusMin},
                               {"planned_focus_count", 1}, {"reason_code", "notebook"}});
    if (extra.essay) {
        const Row part = m_store->nextEssayPart(m_plan);
        add("essay", extra.essay, QVariant(), {{"part", part["id"]}, {"name", part["name"]}});
    }
    if (const QVariantMap lesson = extra.lesson ? nextLesson() : QVariantMap(); !lesson.isEmpty())
        add("lesson", extra.lesson, lesson["topic"], {});
}

// Two tracks take turns: the one that has waited longer goes first.
QVariantMap Backend::nextLesson() const {
    return m_db->row("SELECT l.topic_id AS topic FROM lessons l JOIN base_tracks b ON b.id = l.track_id JOIN topics t ON t.id = l.topic_id "
                     "WHERE b.is_enabled = 1 AND t.theory_done_on IS NULL ORDER BY COALESCE((SELECT MAX(s.started_at) FROM sessions s JOIN lessons o ON o.topic_id = s.topic_id "
                     "WHERE o.track_id = b.id AND s.kind = 'lesson'), 0), b.position, b.id, l.position, l.id LIMIT 1");
}

// --- mock exams

// Every subject of the plan with all its topics, for the questions of an
// exam taken from a PDF, which may ask about anything in the plan.
QVariantList Backend::mockSubjectsAll() const {
    QVariantList list;
    const planner::State &state = m_loaded.state;
    for (int s = 0; s < state.subjects.size(); ++s) {
        if (m_loaded.subjects[s].weight <= 0 || state.subjects[s].topics.isEmpty())
            continue;
        QVariantList topics;
        QStringList names;
        for (int t : state.subjects[s].topics) {
            topics << QVariantMap{{"topic", state.topics[t].id}, {"name", m_loaded.topics[t].name}};
            names << m_loaded.topics[t].name;
        }
        list << QVariantMap{{"subject", m_loaded.subjects[s].id}, {"planSubject", m_loaded.subjects[s].planSubject}, {"name", m_loaded.subjects[s].name},
                            {"count", 0}, {"countText", QString()}, {"topics", topics}, {"names", names.join(", ")}};
    }
    return list;
}

QVariantMap Backend::mockForm(int task) const {
    const State &state = m_loaded.state;
    const Row row = task ? m_db->row("SELECT * FROM tasks WHERE id = ? AND kind = 'mock' AND status = 'planned'", {task}) : Row();
    if (!m_plan || (task && row.isEmpty()))
        return {};
    const QVariantMap args = QJsonDocument::fromJson(row["reason_args"].toString().toUtf8()).object().toVariantMap();
    auto seen = [&](int subject) {
        QList<int> topics;
        for (int t : state.subjects[subject].topics)
            if (state.topics[t].memory)
                topics << t;
        return topics;
    };
    bool full = args["full"].toBool();
    if (!task)
        full = coverage(state) <= 0 || mockSize(state, false) >= state.mocks.questions;
    const int questions = task ? args["questions"].toInt() : mockSize(state, full);

    // Questions by weight, whole ones, the largest remainders first.
    QList<int> subjects;
    double total = 0;
    for (int s = 0; s < state.subjects.size(); ++s)
        if (m_loaded.subjects[s].weight > 0 && !state.subjects[s].topics.isEmpty() && (full || !seen(s).isEmpty())) {
            subjects << s;
            total += m_loaded.subjects[s].weight;
        }
    QHash<int, int> count;
    int given = 0;
    QList<QPair<double, int>> rest;
    for (int s : subjects) {
        const double part = questions * m_loaded.subjects[s].weight / total;
        count[s] = int(part);
        given += int(part);
        rest << QPair<double, int>{part - int(part), s};
    }
    std::stable_sort(rest.begin(), rest.end(), [](const auto &a, const auto &b) { return a.first > b.first; });
    for (int i = 0; i < rest.size() && given < questions; ++i, ++given)
        ++count[rest[i].second];

    QVariantList list;
    QStringList text;
    for (int s : subjects) {
        if (!count[s])
            continue;
        QVariantList topics;
        QStringList names;
        for (int t : full ? state.subjects[s].topics : seen(s)) {
            topics << QVariantMap{{"topic", state.topics[t].id}, {"name", m_loaded.topics[t].name}};
            names << m_loaded.topics[t].name;
        }
        list << QVariantMap{{"subject", m_loaded.subjects[s].id}, {"planSubject", m_loaded.subjects[s].planSubject}, {"name", m_loaded.subjects[s].name},
                            {"count", count[s]}, {"countText", tr("%Ln questions", "", count[s])}, {"topics", topics}, {"names", names.join(", ")}};
        text << m_loaded.subjects[s].name + ": " + QString::number(count[s]) + "\n- " + names.join("\n- ");
    }
    const bool timed = task && m_timer.active() && m_timer.taskId() == task;
    return {{"task", task}, {"questions", questions}, {"full", full}, {"title", tr("Mock exam") + ", " + tr("%Ln questions", "", questions)}, {"subjects", list},
            {"detail", full ? tr("The whole exam") : tr("Only what you have in review")}, {"text", text.join("\n\n")}, {"running", timed},
            {"planned", duration(int(std::lround(questions * state.mocks.minutesEach)))},
            {"minutes", timed ? qMax(1, const_cast<StudyTimer &>(m_timer).state().focusSecs / 60) : int(std::lround(questions * state.mocks.minutesEach))}};
}

namespace {

struct Score {
    double points = 0, most = 0;
    int right = 0, total = 0;
    QHash<int, double> byPart;
};

} // namespace

static Score scoreOf(const Database &db, int plan, const QVariantList &results) {
    Score out;
    for (const QVariant &value : results) {
        const QVariantMap one = value.toMap();
        const Row rule = db.row("SELECT e.id, COALESCE(ps.points_right, e.points_right, 1) AS r, COALESCE(e.points_wrong, 0) AS w, COALESCE(e.points_blank, 0) AS b "
                                "FROM plan_subjects ps LEFT JOIN exam_parts e ON e.id = ps.exam_part_id WHERE ps.plan_id = ? AND ps.subject_id = ?", {plan, one["subject"]});
        const int c = one["correct"].toInt(), w = one["wrong"].toInt(), b = one["blank"].toInt();
        const double points = c * rule["r"].toDouble() + w * rule["w"].toDouble() + b * rule["b"].toDouble();
        out.points += points;
        out.byPart[rule["id"].toInt()] += points;
        out.most += (c + w + b) * rule["r"].toDouble();
        out.right += c;
        out.total += c + w + b;
    }
    return out;
}

QString Backend::mockScore(const QVariantList &results) const {
    if (!m_db)
        return {};
    const Score score = scoreOf(*m_db, m_plan, results);
    if (!score.total)
        return {};
    auto number = [](double value) { return QLocale().toString(value, 'g', 4); };
    return tr("%1 of %2 points").arg(number(score.points), number(score.most)) + ", " + tr("%1 of %2 right").arg(score.right).arg(score.total);
}

bool Backend::saveMock(const QVariantMap &form) {
    if (!m_db || !m_plan)
        return false;
    const int task = form["task"].toInt(), minutes = form["minutes"].toInt();
    const QDate day = form["date"].toString().isEmpty() ? openDate() : QDate::fromString(form["date"].toString(), Qt::ISODate);
    QVariantList results;
    for (const QVariant &value : form["results"].toList()) {
        QVariantMap one = value.toMap();
        const int c = one["correct"].toInt(), w = one["wrong"].toInt();
        int b = one["blank"].toInt();
        if (c < 0 || w < 0 || b < 0 || c + w + b > 500)
            return false;
        // What the subject's part had but wasn't told counts as left blank, so
        // a mock with only its right answers isn't read as a perfect one.
        if (c + w + b > 0 && one["count"].toInt() > c + w + b && one["count"].toInt() <= 500) {
            b = one["count"].toInt() - c - w;
            one["blank"] = b;
        }
        if (c + w + b > 0)
            results << one;
    }
    if (results.isEmpty() || minutes < 1 || minutes > 960 || !day.isValid() || day > openDate())
        return false;
    const bool timed = task && m_timer.active() && m_timer.taskId() == task;
    const StudyTimer::State timer = timed ? m_timer.state() : StudyTimer::State();
    const Score score = scoreOf(*m_db, m_plan, results);
    const QString date = day.toString(Qt::ISODate);
    QStringList missed;
    const bool ok = perform(tr("mock exam"), [&] {
        const int mock = m_db->insert("mock_exams", {{"plan_id", m_plan}, {"scope", form["full"].toBool() ? "full" : "partial"}, {"question_count", score.total},
                                                     {"taken_on", date}, {"score_points", score.points}, {"max_points", score.most},
                                                     {"outside_count", qBound(0, form["outside"].toInt(), 500)}});
        for (const QVariant &value : std::as_const(results)) {
            const QVariantMap one = value.toMap();
            const int options = m_db->value("SELECT e.option_count FROM plan_subjects ps JOIN exam_parts e ON e.id = ps.exam_part_id WHERE ps.plan_id = ? AND ps.subject_id = ?",
                                            {m_plan, one["subject"]}).toInt();
            // Question by question (an imported exam), each topic gets its own
            // answers; what has no topic stays with the subject.
            int c = one["correct"].toInt(), w = one["wrong"].toInt(), b = one["blank"].toInt();
            for (const QVariant &part : one["byTopic"].toList()) {
                const QVariantMap t = part.toMap();
                const int tc = qBound(0, t["correct"].toInt(), c), tw = qBound(0, t["wrong"].toInt(), w), tb = qBound(0, t["blank"].toInt(), b);
                // A part may have no topic, only the board that set it.
                const bool topic = t["topic"].toInt() > 0;
                const QString board = t["board"].toString().simplified().left(40);
                const bool mine = !topic || !m_db->value("SELECT 1 FROM topics WHERE id = ? AND subject_id = ?", {t["topic"], one["subject"]}).isNull();
                if (!mine || tc + tw + tb == 0 || (!topic && board.isEmpty()))
                    continue;
                m_db->insert("question_results", {{"mock_exam_id", mock}, {"subject_id", one["subject"]}, {"topic_id", topic ? t["topic"] : QVariant()},
                                                  {"answered_on", date}, {"option_count", qMax(2, options)}, {"correct_count", tc}, {"wrong_count", tw},
                                                  {"blank_count", tb}, {"board", board.isEmpty() ? QVariant() : board}});
                c -= tc;
                w -= tw;
                b -= tb;
            }
            if (c + w + b > 0)
                m_db->insert("question_results", {{"mock_exam_id", mock}, {"subject_id", one["subject"]}, {"answered_on", date}, {"option_count", qMax(2, options)},
                                                  {"correct_count", c}, {"wrong_count", w}, {"blank_count", b}});
            const QVariantList weak = one["weak"].toList();
            int marked = 0;
            for (const QVariant &topic : one["topics"].toList()) {
                const int id = topic.toMap()["topic"].toInt();
                const bool bad = weak.contains(id) && marked < 3;
                marked += bad;
                m_db->insert("mock_exam_topics", {{"mock_exam_id", mock}, {"topic_id", id}, {"is_weak", bad}});
            }
        }
        int done = task;
        if (done)
            m_db->update("tasks", done, {{"status", "done"}, {"closed_at", m_clock->secs()}, {"mock_exam_id", mock}});
        else
            done = m_db->insert("tasks", {{"plan_id", m_plan}, {"mock_exam_id", mock}, {"kind", "mock"}, {"planned_on", date}, {"planned_min", minutes},
                                          {"planned_focus_count", rounded(m_settings.study, minutes)}, {"status", "done"}, {"origin", "user"}, {"reason_code", "own"},
                                          {"position", m_db->value("SELECT COALESCE(MAX(position), 0) + 1 FROM tasks WHERE planned_on = ?", {date})},
                                          {"reason_args", QString("{\"questions\":%1}").arg(score.total)}, {"closed_at", m_clock->secs()}});
        const qint64 ended = day == openDate() ? m_clock->secs() : QDateTime(day, QTime(22, 0)).toSecsSinceEpoch();
        m_db->insert("sessions", {{"task_id", done}, {"plan_id", m_plan}, {"kind", "mock"}, {"study_on", date}, {"started_at", timed ? timer.startedAt : ended - minutes * 60},
                                  {"ended_at", ended}, {"focus_secs", minutes * 60}, {"timer_mode", timed ? "free" : "manual"}});
        rebuildMock(mock);
        // Minimums speak of the whole exam only (T45).
        if (form["full"].toBool()) {
            for (const Row &part : m_db->rows("SELECT id, name, min_points FROM exam_parts WHERE plan_id = ? AND min_points IS NOT NULL AND kind = 'objective'", {m_plan}))
                if (score.byPart.contains(part["id"].toInt()) && score.byPart[part["id"].toInt()] < part["min_points"].toDouble())
                    missed << part["name"].toString();
            const QVariant least = m_db->value("SELECT min_total_points FROM plans WHERE id = ?", {m_plan});
            if (!least.isNull() && score.points < least.toDouble())
                missed << tr("the whole");
        }
    });
    if (!ok)
        return false;
    if (timed) {
        m_timer.stop();
        reload();
    }
    QString text = tr("Mock exam logged: %1.").arg(mockScore(results));
    if (!missed.isEmpty())
        text += " " + tr("Under the minimum in: %1.").arg(missed.join(", "));
    emit toast(text, true);
    if (timed && m_clock->today() != openDate())
        dayMayHaveTurned();
    return true;
}

bool Backend::logEssay(int essay, int task, int minutes) {
    if (!m_db)
        return false;
    const QString date = openDate().toString(Qt::ISODate);
    const bool timed = task && m_timer.active() && m_timer.taskId() == task;
    const StudyTimer::State timer = timed ? m_timer.state() : StudyTimer::State();
    if (timed)
        minutes = timer.focusSecs / 60;
    minutes = qBound(1, minutes, 960);
    const bool ok = perform(tr("essay"), [&] {
        int done = task;
        if (!done || m_db->value("SELECT 1 FROM tasks WHERE id = ? AND status = 'planned'", {done}).isNull())
            done = m_timer.active() && !timed ? 0 : m_db->value("SELECT id FROM tasks WHERE kind = 'essay' AND status = 'planned' AND planned_on = ? AND plan_id = ?", {date, m_plan}).toInt();
        if (done)
            m_db->update("tasks", done, {{"status", "done"}, {"closed_at", m_clock->secs()}});
        else
            done = m_db->insert("tasks", {{"plan_id", m_plan ? m_plan : QVariant()}, {"kind", "essay"}, {"planned_on", date}, {"planned_min", minutes},
                                          {"planned_focus_count", rounded(m_settings.study, minutes)}, {"status", "done"}, {"origin", "user"}, {"reason_code", "own"},
                                          {"position", m_db->value("SELECT COALESCE(MAX(position), 0) + 1 FROM tasks WHERE planned_on = ?", {date})},
                                          {"closed_at", m_clock->secs()}});
        m_db->insert("sessions", {{"task_id", done}, {"plan_id", m_plan ? m_plan : QVariant()}, {"kind", "essay"}, {"study_on", date},
                                  {"started_at", timed ? timer.startedAt : m_clock->secs() - minutes * 60}, {"ended_at", m_clock->secs()}, {"focus_secs", minutes * 60},
                                  {"timer_mode", timed ? "free" : "manual"}});
        m_db->update("essays", essay, {{"task_id", done}});
    });
    if (ok && timed) {
        m_timer.stop();
        reload();
    }
    if (timed && m_clock->today() != openDate())
        dayMayHaveTurned();
    return ok;
}

void Backend::rebuildMock(int mock) {
    for (const Row &row : m_db->rows("SELECT topic_id FROM mock_exam_topics WHERE mock_exam_id = ?", {mock}))
        m_store->rebuild(row["topic_id"].toInt());
}

bool Backend::removeMock(int mock) {
    const Row row = m_db->row("SELECT * FROM mock_exams WHERE id = ?", {mock});
    if (row.isEmpty())
        return false;
    return perform(tr("remove the mock exam"), [&] {
        const Rows topics = m_db->rows("SELECT topic_id FROM mock_exam_topics WHERE mock_exam_id = ?", {mock});
        for (const Row &task : m_db->rows("SELECT * FROM tasks WHERE mock_exam_id = ?", {mock})) {
            m_db->run("DELETE FROM sessions WHERE task_id = ?", {task["id"]});
            const bool today = task["planned_on"].toString() == Store::iso(todayNumber());
            if (task["origin"] == "user")
                m_db->run("DELETE FROM tasks WHERE id = ?", {task["id"]});
            else
                m_db->update("tasks", task["id"].toInt(), {{"mock_exam_id", QVariant()}, {"status", today ? "planned" : "missed"},
                                                           {"closed_at", today ? QVariant() : QVariant(m_clock->secs())}});
        }
        m_db->run("DELETE FROM mock_exams WHERE id = ?", {mock});
        for (const Row &topic : topics)
            m_store->rebuild(topic["topic_id"].toInt());
    }, tr("Mock exam removed."));
}

// --- foundation lessons

void Backend::buildLessons() {
    QList<QVariantMap> rows;
    for (const Row &track : m_db->rows("SELECT * FROM base_tracks ORDER BY position, id")) {
        QList<QVariantMap> lessons;
        int done = 0;
        for (const Row &row : m_db->rows("SELECT l.topic_id, l.url, t.name, t.theory_done_on FROM lessons l JOIN topics t ON t.id = l.topic_id WHERE l.track_id = ? "
                                         "ORDER BY l.position, l.id", {track["id"]})) {
            const bool over = !row["theory_done_on"].isNull();
            done += over;
            lessons << QVariantMap{{"row", "lesson"}, {"key", "lesson" + row["topic_id"].toString()}, {"track", track["id"]}, {"topic", row["topic_id"]},
                                   {"name", row["name"]}, {"url", row["url"].toString()}, {"done", over}, {"detail", over ? tr("done") : QString()}};
        }
        const bool on = track["is_enabled"].toBool();
        const int spent = m_db->value("SELECT COALESCE(SUM(s.focus_secs), 0) / 60 FROM sessions s JOIN lessons l ON l.topic_id = s.topic_id WHERE l.track_id = ? AND s.kind = 'lesson'",
                                      {track["id"]}).toInt();
        rows << QVariantMap{{"row", "track"}, {"key", "track" + track["id"].toString()}, {"track", track["id"]}, {"topic", 0}, {"name", track["name"]}, {"url", ""},
                            {"enabled", on}, {"done", false},
                            {"detail", tr("%1 of %2 lessons").arg(done).arg(lessons.size()) + (spent ? ", " + duration(spent) : QString()) + (on ? QString() : ", " + tr("paused"))}};
        rows += lessons;
    }
    m_lessonRows.setRows(rows);
}

QVariantList Backend::lessonSets() const {
    QVariantList list;
    for (const LessonSet &set : lessonList())
        if (m_db && m_db->value("SELECT 1 FROM base_tracks WHERE name = ?", {setName(set.code)}).isNull())
            list << QVariantMap{{"code", set.code}, {"name", setName(set.code)}, {"count", tr("%Ln lessons", "", set.names.size())}};
    return list;
}

bool Backend::addTrack(const QString &name) {
    if (!m_db || Store::key(name).isEmpty())
        return false;
    if (!m_db->value("SELECT 1 FROM base_tracks WHERE name = ?", {name.simplified()}).isNull()) {
        emit toast(tr("There is already a track with that name."), false);
        return false;
    }
    return perform(tr("new track"), [&] {
        m_db->insert("base_tracks", {{"name", name.simplified()}, {"position", m_db->value("SELECT COALESCE(MAX(position), 0) + 1 FROM base_tracks")}});
    });
}

bool Backend::addLessonSet(const QString &code) {
    for (const LessonSet &set : lessonList()) {
        if (code != set.code)
            continue;
        return perform(tr("new track"), [&] {
            const int track = m_db->insert("base_tracks", {{"name", setName(code)}, {"position", m_db->value("SELECT COALESCE(MAX(position), 0) + 1 FROM base_tracks")}});
            for (const QString &name : set.names)
                insertLesson(track, name, {});
        }, tr("Track added. Its lessons join your next days."));
    }
    return false;
}

// A lesson is a topic of the catalog, under a subject with the track's name,
// so that other topics may wait for it.
bool Backend::insertLesson(int track, const QString &name, const QString &url) {
    const int subject = subjectFor(m_db->value("SELECT name FROM base_tracks WHERE id = ?", {track}).toString());
    const QString key = Store::key(name);
    int topic = m_db->value("SELECT id FROM topics WHERE subject_id = ? AND name_key = ?", {subject, key}).toInt();
    if (!topic)
        topic = m_db->insert("topics", {{"subject_id", subject}, {"name", name.simplified()}, {"name_key", key}});
    if (!m_db->value("SELECT 1 FROM lessons WHERE topic_id = ?", {topic}).isNull())
        return false;
    m_db->insert("lessons", {{"track_id", track}, {"topic_id", topic}, {"url", url.isEmpty() ? QVariant() : url},
                             {"position", m_db->value("SELECT COALESCE(MAX(position), 0) + 1 FROM lessons WHERE track_id = ?", {track})}});
    return true;
}

bool Backend::addLesson(int track, const QString &name, const QString &url) {
    if (!m_db || Store::key(name).isEmpty() || m_db->value("SELECT 1 FROM base_tracks WHERE id = ?", {track}).isNull())
        return false;
    bool added = false;
    const bool ok = perform(tr("new lesson"), [&] { added = insertLesson(track, name, cleanUrl(url)); });
    if (ok && !added)
        emit toast(tr("That lesson is already in a track."), false);
    return ok && added;
}

bool Backend::editTrack(int track, const QString &name, bool enabled) {
    if (Store::key(name).isEmpty())
        return false;
    return perform(tr("edit the track"), [&] { m_db->update("base_tracks", track, {{"name", name.simplified()}, {"is_enabled", enabled}}); });
}

bool Backend::editLesson(int topic, const QString &name, const QString &url, bool done) {
    const Row before = m_db->row("SELECT * FROM topics WHERE id = ?", {topic});
    const QString key = Store::key(name);
    if (before.isEmpty() || key.isEmpty())
        return false;
    if (!m_db->value("SELECT 1 FROM topics WHERE subject_id = ? AND name_key = ? AND id <> ?", {before["subject_id"], key, topic}).isNull()) {
        emit toast(tr("That lesson is already in a track."), false);
        return false;
    }
    return perform(tr("edit the lesson"), [&] {
        m_db->update("topics", topic, {{"name", name.simplified()}, {"name_key", key},
                                       {"theory_done_on", !done ? QVariant() : before["theory_done_on"].isNull() ? QVariant(Store::iso(todayNumber())) : before["theory_done_on"]}});
        const QString link = cleanUrl(url);
        m_db->run("UPDATE lessons SET url = ? WHERE topic_id = ?", {link.isEmpty() ? QVariant() : link, topic});
        if (done)
            m_db->run("DELETE FROM tasks WHERE topic_id = ? AND kind = 'lesson' AND status = 'planned' AND id <> ?", {topic, m_timer.active() ? m_timer.taskId() : 0});
    });
}

bool Backend::removeLesson(const QVariantMap &row) {
    const bool track = row["row"] == "track";
    const QString mine = track ? "SELECT topic_id FROM lessons WHERE track_id = ?" : "SELECT topic_id FROM lessons WHERE topic_id = ?";
    const QVariant id = track ? row["track"] : row["topic"];
    if (m_timer.active() && m_timer.state().kind == "lesson" && !m_db->value(mine + " AND topic_id = ?", {id, m_timer.state().topic}).isNull()) {
        emit toast(tr("Finish the current task first."), false);
        return false;
    }
    return perform(track ? tr("remove the track") : tr("remove the lesson"), [&] {
        m_db->run("DELETE FROM tasks WHERE kind = 'lesson' AND status = 'planned' AND topic_id IN (" + mine + ")", {id});
        m_db->run(track ? "DELETE FROM base_tracks WHERE id = ?" : "DELETE FROM lessons WHERE topic_id = ?", {id});
    }, tr("Removed from the plan. Its history is kept."));
}

bool Backend::moveLesson(int topic, int by) {
    const Row row = m_db->row("SELECT * FROM lessons WHERE topic_id = ?", {topic});
    const Row other = m_db->row(by < 0 ? "SELECT * FROM lessons WHERE track_id = ? AND position < ? ORDER BY position DESC LIMIT 1"
                                       : "SELECT * FROM lessons WHERE track_id = ? AND position > ? ORDER BY position LIMIT 1", {row["track_id"], row["position"]});
    if (row.isEmpty() || other.isEmpty())
        return false;
    return perform(tr("order of the lessons"), [&] {
        m_db->update("lessons", row["id"].toInt(), {{"position", other["position"]}});
        m_db->update("lessons", other["id"].toInt(), {{"position", row["position"]}});
    });
}
