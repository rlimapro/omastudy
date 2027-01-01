#include "store.h"

#include "essayrule.h"

#include <QRegularExpression>
#include <cmath>
#include <limits>

using namespace planner;

namespace {
constexpr int ExtraMinutesEach = 3;  // a question logged with no time

const QStringList phases{"normal", "final", "last", "eve", "eve"};

} // namespace

QString Store::key(const QString &name) {
    QString out;
    for (const QChar c : name.normalized(QString::NormalizationForm_KD))
        if (c.category() != QChar::Mark_NonSpacing)
            out += c.toLower();
    return out.simplified();
}

namespace {
QString words(const QString &text) {
    QString out;
    for (const QChar c : Store::key(text))
        out += c.isLetterOrNumber() ? c : QChar(' ');
    return ' ' + out.simplified() + ' ';
}
}

bool Store::inText(const QString &name, const QString &text) {
    const QString piece = words(name);
    return piece.trimmed().size() > 0 && words(text).contains(piece);
}

bool Store::covers(const QStringList &pieces, const QString &text) {
    static const QStringList little{"e", "ou", "de", "da", "do", "das", "dos", "a", "o", "as", "os", "em", "na", "no", "nas", "nos", "com", "para", "por", "entre", "sobre", "seus", "suas", "sua", "seu"};
    QStringList found;
    for (const QString &piece : pieces)
        found << words(piece).split(' ', Qt::SkipEmptyParts);
    for (const QString &word : words(text).split(' ', Qt::SkipEmptyParts))
        if (!little.contains(word) && !found.contains(word))
            return false;
    return true;
}

QStringList Store::splitTopics(const QString &text) {
    static const QStringList abbreviations{"art", "arts", "nº", "n", "inc", "ex", "etc", "dr", "sr", "sra", "p", "pág", "cap", "fig", "obs", "vs", "e.g", "i.e"};
    QStringList pieces;
    for (const QString &line : text.split('\n')) {
        QString piece;
        for (int i = 0; i < line.size(); ++i) {
            piece += line[i];
            if (line[i] != '.' || (i + 1 < line.size() && !line[i + 1].isSpace()))
                continue;
            const QString last = piece.chopped(1).section(' ', -1).toLower();
            const QString rest = line.mid(i + 1).trimmed();
            if (abbreviations.contains(last) || (!rest.isEmpty() && rest[0].isLower()))
                continue;  // not the end of the topic
            pieces << piece;
            piece.clear();
        }
        pieces << piece;
    }
    QStringList out, keys;
    for (const QString &raw : std::as_const(pieces)) {
        const QString name = wholeName(raw).left(200);
        if (key(name).isEmpty() || keys.contains(key(name)))
            continue;
        keys << key(name);
        out << name;
    }
    return out.mid(0, 100);
}

QString Store::wholeName(const QString &text) {
    // The item's number, if one came with it: "2. Git", not "802.11 (Wi-Fi)".
    static const QRegularExpression head(R"(^(?:\d+(?:\.\d+)*[.)]\s+|[-–•]\s+)+)");
    QString name = text.simplified();
    name.remove(head);
    while (name.endsWith('.') || name.endsWith(';') || name.endsWith(',') || name.endsWith(':'))
        name.chop(1);
    return name.trimmed();
}

// "# Subject" opens a subject; every other line is an item, without the
// bullet or the number in front of it.
QList<Store::Pasted> Store::parse(const QString &text) {
    static const QRegularExpression marker(R"re(^(?:[-*•–]\s+|\d+(?:\.\d+)*[.)]?\s+))re");
    QList<Pasted> found;
    for (QString line : text.split('\n')) {
        line = line.simplified();
        if (line.startsWith('#')) {
            line = line.remove(QRegularExpression("^#+")).trimmed();
            if (!line.isEmpty())
                found << Pasted{line, {}};
        } else if (!line.isEmpty() && !found.isEmpty()) {
            line.remove(marker);
            if (!line.isEmpty())
                found.last().items << line;
        }
    }
    return found;
}

Store::Loaded Store::load(int plan, const Settings &settings) const {
    Loaded out;
    State &state = out.state;
    state.config = settings.study;
    const Row planRow = m_db.row("SELECT * FROM plans WHERE id = ?", {plan});
    state.start = day(planRow["start_on"]);
    state.exam = day(planRow["exam_on"]);
    state.examKnown = planRow["exam_known_on"].isNull() ? NoDay : day(planRow["exam_known_on"]);
    state.horizon = planRow["horizon_on"].isNull() ? NoDay : day(planRow["horizon_on"]);

    // Subjects, each with its share of the exam (T16).
    double known = 0;
    int counted = 0;
    const Rows subjects = m_db.rows(
        "SELECT ps.id, ps.subject_id, ps.label, ps.scope, ps.question_count, ps.is_estimated, s.initial_level, COALESCE(ps.guess, '') AS guess, "
        "COALESCE(ps.points_right, e.points_right, 1) AS points, e.id AS part, e.question_count AS part_total "
        "FROM plan_subjects ps JOIN subjects s ON s.id = ps.subject_id LEFT JOIN exam_parts e ON e.id = ps.exam_part_id "
        "WHERE ps.plan_id = ? ORDER BY ps.position, ps.id", {plan});
    // A test that gives only its total shares it among the subjects it has (I16).
    QHash<int, int> given, silent;
    // A probable subject takes no share of a test's questions, nor counts in
    // the mean the silent ones get: the firm subjects keep their weight.
    auto probable = [](const Row &row) { const QString g = row["guess"].toString(); return !g.isEmpty() && g != "bet"; };
    for (const Row &row : subjects)
        if (row["scope"] != "essay" && !probable(row)) {
            given[row["part"].toInt()] += row["question_count"].toInt();
            silent[row["part"].toInt()] += row["question_count"].toInt() <= 0;
        }
    for (const Row &row : subjects) {
        SubjectInfo info{row["id"].toInt(), row["subject_id"].toInt(), row["label"].toString(),
                         row["question_count"].toInt(), 0, false, row["scope"] == "essay", row["points"].toDouble(), row["guess"].toString()};
        if (info.probable() || info.essayOnly) {
            // weighed below, from the firm ones
        } else if (info.questions > 0) {
            info.weight = info.questions * row["points"].toDouble();
            known += info.weight;
            ++counted;
        } else if (const int part = row["part"].toInt(), left = row["part_total"].toInt() - given[part]; !info.essayOnly && left > 0) {
            info.weight = left / double(silent[part]) * row["points"].toDouble();
            info.estimated = true;
            known += info.weight;
            ++counted;
        }
        out.subjectIndex[info.id] = out.subjects.size();
        out.subjects << info;
        state.subjects << Subject{info.id, row["initial_level"].toInt(), {}, info.probable()};
    }
    double total = 0;
    for (SubjectInfo &info : out.subjects) {
        if (info.probable() && !info.essayOnly) {
            // The mean of the firm subjects, by how likely it is to come.
            const double likely = info.guess == "high" ? 1 : info.guess == "low" ? .25 : .5;
            info.weight = (counted ? known / counted : 1) * likely;
            info.estimated = true;
        } else if (!info.essayOnly && info.questions <= 0 && !info.estimated) {
            info.weight = counted ? known / counted : 1;
            info.estimated = true;
        }
        total += info.weight;
    }
    for (SubjectInfo &info : out.subjects)
        info.weight = total > 0 ? info.weight / total : 0;

    // Items share the subject's weight equally, and topics share the item's.
    // A topic under two subjects is studied once, with the heavier one (T18).
    struct Share {
        double total = 0, best = -1;
        int subject = -1;
    };
    QHash<int, Share> shares;
    QList<int> order;
    QHash<int, int> itemCount;
    const Rows links = m_db.rows(
        "SELECT i.plan_subject_id, i.id, t.topic_id, COUNT(*) OVER (PARTITION BY i.id) AS siblings "
        "FROM syllabus_items i JOIN plan_subjects ps ON ps.id = i.plan_subject_id "
        "JOIN syllabus_item_topics t ON t.item_id = i.id "
        "WHERE ps.plan_id = ? AND i.removed_at IS NULL ORDER BY ps.position, ps.id, i.position, i.id, t.id", {plan});
    QSet<int> seen;
    for (const Row &row : links)
        if (!seen.contains(row["id"].toInt())) {
            seen << row["id"].toInt();
            ++itemCount[row["plan_subject_id"].toInt()];
        }
    QHash<int, int> subjectOf;
    for (int i = 0; i < out.subjects.size(); ++i)
        subjectOf[out.subjects[i].planSubject] = i;
    for (const Row &row : links) {
        const int ps = row["plan_subject_id"].toInt(), s = subjectOf[ps], topic = row["topic_id"].toInt();
        const double weight = out.subjects[s].weight / itemCount[ps] / row["siblings"].toInt();
        if (!shares.contains(topic))
            order << topic;
        Share &share = shares[topic];
        share.total += weight;
        if (out.subjects[s].weight > share.best) {
            share.best = out.subjects[s].weight;
            share.subject = s;
        }
    }

    QHash<int, Row> details;
    for (const Row &row : m_db.rows(
             "SELECT t.id, t.name, t.size, t.learn_order, t.initial_level, t.theory_done_on, s.initial_level AS subject_level, m.*, "
             "EXISTS(SELECT 1 FROM syllabus_item_topics o JOIN syllabus_items i ON i.id = o.item_id "
             "JOIN plan_subjects ps ON ps.id = i.plan_subject_id JOIN plans p ON p.id = ps.plan_id "
             "WHERE o.topic_id = t.id AND i.removed_at IS NULL AND p.id <> ? AND p.archived_at IS NULL) AS reused "
             "FROM topics t JOIN subjects s ON s.id = t.subject_id LEFT JOIN topic_memory m ON m.topic_id = t.id", {plan}))
        details[row["id"].toInt()] = row;

    for (int id : order) {
        const Row row = details[id];
        Topic t;
        t.id = id;
        t.subject = shares[id].subject;
        t.order = state.topics.size();
        t.weight = shares[id].total;
        t.learn = row["learn_order"].toInt();
        const bool own = !row["initial_level"].isNull();
        const int level = (own ? row["initial_level"] : row["subject_level"]).toInt();
        setGoals(t, level, row["size"].toString(), state.config);
        t.a = t.n * startingMastery(level);
        t.theoryDone = !row["theory_done_on"].isNull();
        t.reuse = row["reused"].toBool() ? 1.15 : 1;
        if (!row["topic_id"].isNull()) {
            t.a = row["mastery_a"].toDouble();
            t.n = row["mastery_n"].toDouble();
            t.realQuestions = row["real_question_count"].toInt();
            t.theoryMin = row["theory_done_min"].toInt();
            t.practiceMin = row["practice_done_min"].toInt();
            t.contactOn = day(row["last_contact_on"]);
            if (!row["stability"].isNull())
                t.memory = Memory{row["stability"].toDouble(), row["difficulty"].toDouble()};
            t.reviewedOn = day(row["last_reviewed_on"]);
            t.dueOn = day(row["due_on"]);
            t.failStreak = row["fail_streak"].toInt();
            t.reinforceMin = row["reinforce_min"].toInt();
            t.reinforcedOn = day(row["reinforced_on"]);
        }
        t.theoryMore = !t.theoryDone && t.theoryMin > 0;
        out.topicIndex[id] = state.topics.size();
        state.subjects[t.subject].topics << state.topics.size();
        out.topics << TopicInfo{row["name"].toString(), row["size"].toString(), own, level};
        state.topics << t;
    }
    for (const Row &row : m_db.rows("SELECT topic_id, requires_id FROM topic_prerequisites ORDER BY id"))
        if (out.topicIndex.contains(row["topic_id"].toInt()) && out.topicIndex.contains(row["requires_id"].toInt()))
            state.topics[out.topicIndex[row["topic_id"].toInt()]].requires_ << out.topicIndex[row["requires_id"].toInt()];

    // A lesson that a topic waits for isn't in the syllabus (T41).
    for (const Row &row : m_db.rows("SELECT p.topic_id FROM topic_prerequisites p JOIN lessons l ON l.topic_id = p.requires_id "
                                    "JOIN base_tracks b ON b.id = l.track_id JOIN topics t ON t.id = p.requires_id "
                                    "WHERE b.is_enabled = 1 AND t.theory_done_on IS NULL"))
        if (const int index = out.topicIndex.value(row["topic_id"].toInt(), -1); index >= 0)
            state.topics[index].blockedOutside = true;

    int questions = 0;
    for (const SubjectInfo &info : std::as_const(out.subjects))
        questions += info.essayOnly ? 0 : info.questions;
    const int told = m_db.value("SELECT SUM(question_count) FROM exam_parts WHERE plan_id = ? AND kind = 'objective'", {plan}).toInt();
    const int minutes = planRow["exam_minutes"].toInt();
    state.mocks.on = !state.topics.isEmpty();
    state.mocks.questions = std::max(questions, told) > 0 ? std::max(questions, told) : 60;
    if (minutes > 0 && std::max(questions, told) > 0)
        state.mocks.minutesEach = minutes / double(state.mocks.questions);
    state.mocks.every = planRow["notice_out"].toBool() ? 7 : 14;
    state.mocks.last = day(m_db.value("SELECT MAX(taken_on) FROM mock_exams WHERE plan_id = ?", {plan}));
    // The essay that has waited longer is next; two minutes a line (T58).
    const Row essay = nextEssayPart(plan);
    state.essays.on = !essay.isEmpty() && !state.topics.isEmpty();
    state.essays.focuses = std::clamp(int(std::lround(EssayRule::read(essay["essay_rule"].toString()).lines * 2. / state.config.focusMin)), 1, 4);
    state.essays.last = day(m_db.value("SELECT MAX(planned_on) FROM tasks WHERE plan_id = ? AND kind = 'essay' AND status = 'done'", {plan}));
    // What belongs to a topic with a review due is met in that review.
    for (const Row &row : m_db.rows("SELECT topic_id, due_on FROM (SELECT topic_id, due_on FROM flashcards UNION ALL SELECT topic_id, due_on FROM mistakes WHERE due_on IS NOT NULL) d WHERE "
                                    + relevant("d.topic_id", settings.keepGoal))) {
        const Day due = day(row["due_on"]);
        const int index = out.topicIndex.value(row["topic_id"].toInt(), -1);
        if (index < 0 || state.topics[index].dueOn == NoDay || state.topics[index].dueOn > due + 2)
            state.practice << due;
    }
    if (settings.keepGoal)
        for (const Row &row : m_db.rows("SELECT m.topic_id, m.stability, m.difficulty, m.last_reviewed_on, m.due_on FROM topic_memory m WHERE m.stability IS NOT NULL AND m.due_on IS NOT NULL "
                                        "AND m.reinforce_min = 0 AND m.topic_id IN (SELECT t.topic_id FROM syllabus_item_topics t JOIN syllabus_items i ON i.id = t.item_id "
                                        "JOIN plan_subjects ps ON ps.id = i.plan_subject_id JOIN plans p ON p.id = ps.plan_id "
                                        "WHERE p.is_goal = 1 AND p.id <> ? AND p.archived_at IS NULL AND i.removed_at IS NULL) ORDER BY m.topic_id", {plan}))
            if (!out.topicIndex.contains(row["topic_id"].toInt()))
                state.kept << Kept{row["topic_id"].toInt(), {row["stability"].toDouble(), row["difficulty"].toDouble()}, day(row["last_reviewed_on"]), day(row["due_on"])};
    state.base.weekly = rounded(state.config, state.config.baseMinutes);
    if (state.config.baseMinutes <= 0)
        state.base.weekly = 0;
    state.base.lessons = m_db.value("SELECT COUNT(*) FROM lessons l JOIN base_tracks b ON b.id = l.track_id JOIN topics t ON t.id = l.topic_id "
                                    "WHERE b.is_enabled = 1 AND t.theory_done_on IS NULL").toInt();

    for (const Row &row : m_db.rows("SELECT day_on, minutes FROM day_overrides"))
        state.dayMinutes[day(row["day_on"])] = row["minutes"].toInt();

    const Row cycle = m_db.row("SELECT * FROM cycles WHERE plan_id = ? ORDER BY number DESC LIMIT 1", {plan});
    if (!cycle.isEmpty()) {
        state.cycle = cycle["number"].toInt();
        state.lastPhase = Phase(std::max(0, int(phases.indexOf(cycle["phase"].toString()))));
        for (const Row &row : m_db.rows("SELECT topic_id, depth FROM cycle_topics WHERE cycle_id = ?", {cycle["id"]}))
            if (out.topicIndex.contains(row["topic_id"].toInt()))
                state.depth[out.topicIndex[row["topic_id"].toInt()]] =
                    row["depth"] == "out" ? Depth::Out : Depth::Essential;
    }
    for (const Row &row : m_db.rows(
             "SELECT t.id, t.subject_id, t.focus_count - t.done_count AS left_count, c.number, "
             "(SELECT planned_on FROM tasks WHERE turn_id = t.id AND is_pinned = 1 AND status = 'planned') AS pinned_on "
             "FROM cycle_turns t JOIN cycles c ON c.id = t.cycle_id "
             "WHERE c.plan_id = ? AND t.status = 'waiting' ORDER BY t.position", {plan}))
        if (out.subjectIndex.contains(row["subject_id"].toInt()) && row["left_count"].toInt() > 0)
            state.queue << Turn{row["id"].toInt(), out.subjectIndex[row["subject_id"].toInt()], row["left_count"].toInt(),
                                row["number"].toInt(), day(row["pinned_on"])};
    return out;
}

Row Store::nextEssayPart(int plan) const {
    return m_db.row("SELECT e.id, e.name, e.essay_rule FROM exam_parts e WHERE e.plan_id = ? AND e.kind = 'essay' ORDER BY COALESCE((SELECT MAX(w.finished_at) "
                    "FROM essays w JOIN essay_prompts p ON p.id = w.prompt_id WHERE p.exam_part_id = e.id), 0), e.position LIMIT 1", {plan});
}

QString Store::relevant(const QString &topic, bool keepGoal) {
    const QString in = "EXISTS(SELECT 1 FROM syllabus_item_topics rt JOIN syllabus_items ri ON ri.id = rt.item_id JOIN plan_subjects rs ON rs.id = ri.plan_subject_id "
                       "JOIN plans rp ON rp.id = rs.plan_id WHERE rt.topic_id = " + topic;
    return "(NOT " + in + ") OR " + in + " AND (rp.is_active = 1" + (keepGoal ? " OR rp.is_goal = 1 AND rp.archived_at IS NULL" : "") + ")))";
}

void Store::rebuild(int topic) {
    const Row info = m_db.row(
        "SELECT t.size, t.initial_level, t.level_set_at, t.theory_done_on, t.theory_ask_min, t.theory_ask_at, s.initial_level AS subject_level, "
        "s.level_set_at AS subject_set_at FROM topics t JOIN subjects s ON s.id = t.subject_id WHERE t.id = ?", {topic});
    const bool own = !info["initial_level"].isNull();
    const int level = (own ? info["initial_level"] : info["subject_level"]).toInt();
    const qint64 levelSet = (own ? info["level_set_at"] : info["subject_set_at"]).toLongLong();

    State state;
    state.config = Settings::load(m_db).study;
    Topic t;
    setGoals(t, level, info["size"].toString(), state.config);
    t.a = t.n * startingMastery(level);
    t.theoryDone = !info["theory_done_on"].isNull();
    state.topics << t;

    const Rows sessions = m_db.rows(
        "SELECT s.id, s.kind, s.study_on, s.started_at, s.focus_secs, s.is_extra, q.correct_count, q.wrong_count, q.blank_count, "
        "q.option_count, r.id AS review_id, r.user_rating, r.question_rating, r.rating, r.stability, r.difficulty "
        "FROM sessions s LEFT JOIN question_results q ON q.session_id = s.id LEFT JOIN reviews r ON r.session_id = s.id "
        "WHERE s.topic_id = ? ORDER BY s.study_on, s.started_at, s.id", {topic});
    // A mock tells of a subject, so its answers are shared by the topics it
    // asked about; a topic the user marked as weak comes back sooner (T46).
    const Rows mocks = m_db.rows(
        "SELECT m.taken_on, x.is_weak, q.correct_count, q.wrong_count, q.blank_count, q.option_count, "
        "CASE WHEN q.topic_id IS NULL THEN (SELECT COUNT(*) FROM mock_exam_topics o JOIN topics p ON p.id = o.topic_id WHERE o.mock_exam_id = m.id AND p.subject_id = t.subject_id) ELSE 1 END AS shares, "
        "(SELECT COUNT(*) FROM mock_exam_topics w WHERE w.mock_exam_id = m.id AND w.is_weak = 1 AND w.id <= x.id) AS place "
        "FROM mock_exam_topics x JOIN mock_exams m ON m.id = x.mock_exam_id JOIN topics t ON t.id = x.topic_id "
        "LEFT JOIN question_results q ON q.mock_exam_id = m.id AND q.subject_id = t.subject_id AND (q.topic_id IS NULL OR q.topic_id = x.topic_id) "
        "WHERE x.topic_id = ? AND m.taken_on IS NOT NULL ORDER BY m.taken_on, m.id", {topic});
    if (sessions.isEmpty() && mocks.isEmpty()) {
        m_db.run("DELETE FROM topic_memory WHERE topic_id = ?", {topic});
        return;
    }
    Topic &now = state.topics[0];
    int taken = 0;
    const Day levelDay = levelSet ? Day(QDateTime::fromSecsSinceEpoch(levelSet).date().toJulianDay()) : NoDay;
    auto mocksBefore = [&](Day until) {
        for (; taken < mocks.size() && day(mocks[taken]["taken_on"]) < until; ++taken) {
            const Row &m = mocks[taken];
            const Day on = day(m["taken_on"]);
            const int n = m["correct_count"].toInt() + m["wrong_count"].toInt() + m["blank_count"].toInt();
            if (n > 0 && on >= levelDay)
                answer(now, n / std::max(1., m["shares"].toDouble()),
                       netScore(m["correct_count"].toInt(), m["wrong_count"].toInt(), m["blank_count"].toInt(), m["option_count"].toInt()));
            if (m["is_weak"].toBool() && now.memory && now.reinforceMin <= 0 && now.dueOn != NoDay)
                now.dueOn = std::min(now.dueOn, on + m["place"].toInt());
        }
    };
    // Theory asked for again: from that moment it is gone over like a
    // reinforcement, and the reviews wait until it is done.
    const int askMin = info["theory_ask_min"].toInt();
    const qint64 askAt = info["theory_ask_at"].toLongLong();
    bool askPending = askMin > 0;
    // The exams ahead of the topic's subject: no review lands past half the
    // time left to the next one, so the last weeks still go over everything.
    QList<Day> exams;
    for (const Row &row : m_db.rows("SELECT DISTINCT p.exam_on FROM plans p JOIN plan_subjects ps ON ps.plan_id = p.id JOIN topics x ON x.subject_id = ps.subject_id "
                                    "WHERE x.id = ? AND p.exam_on IS NOT NULL ORDER BY p.exam_on", {topic}))
        exams << day(row["exam_on"]);
    auto capped = [&](Day on, double stability, int interval) {
        for (Day exam : std::as_const(exams))
            if (exam > on)
                return examGap(on, exam, stability, interval);
        return interval;
    };
    auto ask = [&] {
        if (!askPending)
            return;
        askPending = false;
        now.reinforceMin = std::max(0, now.reinforceMin) + askMin;
        if (now.memory)
            now.dueOn = NoDay;
    };
    for (const Row &s : sessions) {
        const Day on = day(s["study_on"]);
        mocksBefore(on);
        if (askPending && s["started_at"].toLongLong() >= askAt)
            ask();
        const int minutes = int(std::lround(s["focus_secs"].toInt() / 60.0));
        const int n = s["correct_count"].toInt() + s["wrong_count"].toInt() + s["blank_count"].toInt();
        const double score = n ? netScore(s["correct_count"].toInt(), s["wrong_count"].toInt(), s["blank_count"].toInt(),
                                          s["option_count"].toInt())
                               : 0;
        now.contactOn = on;
        // Reinforcement is theory again, after three failures (T12).
        if (s["kind"] == "theory") {
            if (now.reinforceMin > 0) {
                now.reinforceMin = std::max(0, now.reinforceMin - minutes);
                if (now.reinforceMin == 0) {
                    now.failStreak = 0;
                    now.reinforcedOn = on;
                    now.dueOn = on + 1;
                }
            } else {
                now.theoryMin += minutes;
            }
        }
        // A new level starts the measure over; what was answered before it no
        // longer speaks (T13).
        if (n > 0 && s["started_at"].toLongLong() >= levelSet)
            answer(now, n, score);
        // Questions on a topic's first pass are its practice, the ones done
        // away from the app too; with no time given, 3 minutes each.
        if (s["kind"] == "questions" && !now.memory)
            now.practiceMin += s["is_extra"].toBool() && minutes == 0 ? n * ExtraMinutesEach : minutes;
        if (s["review_id"].isNull())
            continue;
        const int own = s["user_rating"].toInt(), rating = combinedRating(own, n, score);
        now.memory = review(now.memory, now.reviewedOn == NoDay ? 0 : on - now.reviewedOn, rating);
        now.reviewedOn = on;
        now.dueOn = on + capped(on, now.memory->stability, interval(now.memory->stability, state.config.recallPercent));
        if (hardReview(now, on, rating, n, score)) {
            now.reinforceMin = 50;
            now.dueOn = NoDay;
        }
        if (rating != s["rating"].toInt() || qAbs(now.memory->stability - s["stability"].toDouble()) > 1e-9
            || qAbs(now.memory->difficulty - s["difficulty"].toDouble()) > 1e-9)
            m_db.update("reviews", s["review_id"].toInt(),
                        {{"rating", rating}, {"question_rating", n >= 5 ? ratingFromScore(score) : QVariant()},
                         {"stability", now.memory->stability}, {"difficulty", now.memory->difficulty}});
    }

    ask();
    mocksBefore(std::numeric_limits<Day>::max());

    auto date = [](Day d) { return d == NoDay ? QVariant() : QVariant(iso(d)); };
    const Row values{{"mastery_a", now.a}, {"mastery_n", now.n}, {"real_question_count", now.realQuestions},
                     {"last_contact_on", date(now.contactOn)}, {"theory_budget_min", now.theoryGoal},
                     {"theory_done_min", now.theoryMin}, {"practice_budget_min", now.practiceGoal},
                     {"practice_done_min", now.practiceMin},
                     {"stability", now.memory ? now.memory->stability : QVariant()},
                     {"difficulty", now.memory ? now.memory->difficulty : QVariant()},
                     {"last_reviewed_on", date(now.reviewedOn)}, {"due_on", now.memory ? date(now.dueOn) : QVariant()},
                     {"fail_streak", now.failStreak}, {"reinforce_min", now.reinforceMin},
                     {"reinforced_on", date(now.reinforcedOn)}};
    if (m_db.value("SELECT 1 FROM topic_memory WHERE topic_id = ?", {topic}).isNull()) {
        Row all = values;
        all["topic_id"] = topic;
        m_db.insert("topic_memory", all);
    } else {
        m_db.update("topic_memory", topic, values);
    }
}

void Store::rebuildSubject(int subject) {
    for (const Row &row : m_db.rows("SELECT id FROM topics WHERE subject_id = ? AND initial_level IS NULL", {subject}))
        rebuild(row["id"].toInt());
}

void Store::saveCycle(int plan, State &state, const QList<Turn> &turns, Day day, const QString &reason) {
    const int cycle = m_db.insert("cycles", {{"plan_id", plan}, {"number", state.cycle}, {"started_on", iso(day)},
                                             {"phase", phases[int(phase(state, day))]}, {"reason_code", reason}});
    int position = m_db.value("SELECT COALESCE(MAX(t.position), 0) FROM cycle_turns t JOIN cycles c ON c.id = t.cycle_id "
                              "WHERE c.plan_id = ?", {plan}).toInt();
    for (const Turn &turn : turns) {
        const int id = m_db.insert("cycle_turns", {{"cycle_id", cycle}, {"position", ++position},
                                                   {"subject_id", state.subjects[turn.subject].id},
                                                   {"focus_count", turn.focuses}});
        for (Turn &queued : state.queue)
            if (queued.id == turn.id)
                queued.id = id;
    }
    for (auto it = state.depth.begin(); it != state.depth.end(); ++it)
        if (it.value() != Depth::Complete)
            m_db.insert("cycle_topics", {{"cycle_id", cycle}, {"topic_id", state.topics[it.key()].id},
                                         {"depth", it.value() == Depth::Out ? "out" : "essential"}});
}

void Store::refill(int plan, State &state, Day day, const QString &reason) {
    bool added = false;
    const bool first = state.cycle == 0, newPhase = phase(state, day) != state.lastPhase;
    const QList<int> dropped = planner::refill(state, day, &added);
    for (int turn : dropped)
        m_db.update("cycle_turns", turn, {{"status", "dropped"}});
    if (!added)
        return;
    QList<Turn> fresh;
    for (const Turn &turn : std::as_const(state.queue))
        if (turn.id < 0)
            fresh << turn;
    saveCycle(plan, state, fresh, day, first ? "first" : newPhase ? "phase_changed" : reason);
}

void Store::restartCycle(int plan, Loaded &loaded, Day day, const QString &reason, const QSet<int> &keep) {
    State &state = loaded.state;
    for (int i = state.queue.size() - 1; i >= 0; --i) {
        const Turn &turn = state.queue[i];
        if (keep.contains(turn.id) || turn.pinnedOn != NoDay)
            continue;
        m_db.update("cycle_turns", turn.id, {{"status", "dropped"}});
        state.queue.removeAt(i);
    }
    // Turns of subjects that left the plan aren't in the state's queue.
    m_db.run("UPDATE cycle_turns SET status = 'dropped' WHERE status = 'waiting' AND cycle_id IN "
             "(SELECT id FROM cycles WHERE plan_id = ?) AND subject_id NOT IN "
             "(SELECT subject_id FROM plan_subjects WHERE plan_id = ?)", {plan, plan});
    // Only the cycle in progress ends early; those before it ran their course.
    m_db.run("UPDATE cycles SET closed_on = ? WHERE id = (SELECT MAX(id) FROM cycles WHERE plan_id = ?) AND closed_on IS NULL", {iso(day), plan});
    const bool first = state.cycle == 0;
    // Within a lap, what it already had stays counted: the lap keeps its
    // size and the new priorities share what is left. Dates and the final
    // stretch change the whole plan, so those start a whole cycle.
    QHash<int, int> had;
    if (!first && reason != "exam_changed" && reason != "phase_changed" && reason != "plan_changed") {
        const int lapStart = m_db.value("SELECT COALESCE(MAX(number), 0) FROM cycles WHERE plan_id = ? AND reason_code NOT LIKE '%\\_changed' ESCAPE '\\'", {plan}).toInt();
        for (const Row &row : m_db.rows("SELECT t.subject_id, SUM(CASE WHEN t.status = 'waiting' THEN t.focus_count ELSE t.done_count END) AS n "
                                        "FROM cycle_turns t JOIN cycles c ON c.id = t.cycle_id WHERE c.plan_id = ? AND c.number >= ? "
                                        "AND (t.status = 'waiting' OR t.done_count > 0) GROUP BY t.subject_id", {plan, lapStart}))
            if (const int x = loaded.subjectIndex.value(row["subject_id"].toInt(), -1); x >= 0)
                had[x] = row["n"].toInt();
    }
    const QList<Turn> turns = newCycle(state, day, had);
    state.lastPhase = phase(state, day);
    if (!turns.isEmpty())
        saveCycle(plan, state, turns, day, first ? "first" : reason);
}
