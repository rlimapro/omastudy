#include <QFile>
#include <QtTest>

#include "planner.h"

using namespace planner;

namespace {

constexpr Day Base = 2461400 - 2461400 % 7;

struct Row {
    int questions, topics, level;
};
// The BACEN 2024 syllabus as the simulation divides it.
const QList<Row> bacen{{25, 14, 1}, {10, 8, 1}, {5, 11, 1},  {10, 8, 0}, {14, 10, 2},
                       {7, 10, 2},  {24, 14, 4}, {17, 11, 3}, {4, 4, 3},  {4, 4, 3}};

State makeState(const QList<Row> &rows, Day exam = NoDay) {
    State state;
    state.start = Base;
    state.exam = exam;
    double total = 0;
    for (const Row &row : rows)
        total += row.questions;
    for (const Row &row : rows) {
        Subject subject{int(state.subjects.size()) + 1, row.level, {}};
        for (int i = 0; i < row.topics; ++i) {
            Topic t;
            t.id = state.topics.size();
            t.subject = state.subjects.size();
            t.order = i;
            t.weight = row.questions / total / row.topics;
            t.a = t.n * startingMastery(row.level);
            setGoals(t, row.level, "normal");
            subject.topics << state.topics.size();
            state.topics << t;
        }
        state.subjects << subject;
    }
    return state;
}

QString describe(const State &state, const QList<Task> &tasks) {
    QStringList out;
    for (const Task &task : tasks)
        out << QString("%1:%2:%3")
                   .arg(task.kind == Activity::Theory ? "t" : task.kind == Activity::Review ? "r" : "q")
                   .arg(state.topics[task.topic].id)
                   .arg(task.focuses);
    return out.join(' ');
}

} // namespace

class PlannerTests : public QObject {
    Q_OBJECT

private slots:
    // The published py-fsrs vector: ratings 3,3,3,3,1 ... on given days.
    void fsrsFirstIntervals() {
        QCOMPARE(interval(review({}, 0, 3).stability), 2);
        QCOMPARE(interval(review({}, 0, 4).stability), 8);
        Memory m = review({}, 0, 3);
        for (int days : {2, 10})
            m = review(m, days, 3);
        QVERIFY(m.stability > 20);
        QVERIFY(review(m, 30, 1).stability < m.stability);
        QCOMPARE(interval(5000), 60);
        QVERIFY(interval(10, 95) < interval(10) && interval(10) < interval(10, 80));
    }

    void focusesLeaveRoomForBreaks() {
        Config c;
        QCOMPARE(focuses(c, 270), 8);
        QCOMPARE(focuses(c, 300), 9);
        QCOMPARE(focuses(c, 120), 4);
        QCOMPARE(focuses(c, 24), 0);
        QVERIFY(clockMinutes(c, 8) <= 270);
    }

    void scoresBecomeRatings() {
        QCOMPARE(netScore(8, 2, 0, 2), .6);
        QCOMPARE(netScore(8, 2, 0, 5), .75);
        QCOMPARE(netScore(0, 10, 0, 2), 0.);
        QCOMPARE(combinedRating(4, 4, 0), 4);   // too few questions to count
        QCOMPARE(combinedRating(4, 7, 0), 3);   // at most one step down
        QCOMPARE(combinedRating(4, 14, 0), 1);
        QCOMPARE(combinedRating(1, 14, 1), 1);  // the more careful one wins
    }

    // Day by day, the same tasks in the same order as the simulation, and the
    // same memory at the end.
    void matchesTheSimulation() {
        QFile file(QFINDTESTDATA("data/golden.txt"));
        QVERIFY(file.open(QIODevice::ReadOnly));
        State state;
        int compared = 0;
        while (!file.atEnd()) {
            const QStringList f = QString::fromUtf8(file.readLine()).trimmed().split(' ');
            if (f[0] == "case") {
                state = makeState(bacen, f[3].toInt());
                state.config.fillShortDays = false;
            } else if (f[0] == "day") {
                const int d = f[1].toInt();
                const Day day = Base + d;
                bool added;
                refill(state, day, &added);
                const QList<Task> tasks = buildDay(state, day);
                QCOMPARE(describe(state, tasks), f.mid(2).join(' '));
                ++compared;
                if (d % 9 == 4)
                    continue;
                for (int i = 0; i < tasks.size(); ++i) {
                    const Task &task = tasks[i];
                    const int id = state.topics[task.topic].id;
                    const int n = task.kind == Activity::Theory ? 0 : task.kind == Activity::Review ? 7 : 14 * task.focuses;
                    const int wrong = n ? (id * 7 + d * 3 + i) % (n / 2 + 1) : 0;
                    record(state, day, task, task.focuses * 25, n, netScore(n - wrong, wrong, 0, 2), 1 + (id + d) % 4);
                }
            } else {
                const Topic &t = state.topics[f[1].toInt()];
                QVERIFY(qAbs(t.mastery() - f[2].toDouble()) < 1e-6);
                QVERIFY(qAbs((t.memory ? t.memory->stability : 0) - f[3].toDouble()) < 1e-6);
                QCOMPARE(t.dueOn, f[4].toInt());
                QCOMPARE(t.theoryMin, f[5].toInt());
                QCOMPARE(t.reinforceMin, f[7].toInt());
            }
        }
        QVERIFY(compared > 240);
    }

    void whatIsLearnedFirstComesFirst() {
        State state = makeState({{10, 4, 1}});
        state.topics[3].weight *= 4;  // like a topic that four items of the notice ask for
        QCOMPARE(activity(state, Base, 0, {}, Phase::Normal).topic, 3);
        state.topics[2].learn = 1;
        state.topics[0].learn = 2;
        state.topics[3].learn = 3;
        QCOMPARE(activity(state, Base, 0, {}, Phase::Normal).topic, 2);
        state.topics[2].memory = Memory{5, 5};  // learned: on to the next
        QCOMPARE(activity(state, Base, 0, {}, Phase::Normal).topic, 0);
        state.topics[0].requires_ = {1};        // which has to wait for another
        QCOMPARE(activity(state, Base, 0, {}, Phase::Normal).topic, 3);
        state.topics[3].memory = Memory{5, 5};
        QCOMPARE(activity(state, Base, 0, {}, Phase::Normal).topic, 1);  // with no place, at the end
    }

    void theGoalIsKeptWithWhatIsLeft() {
        State state = makeState(bacen);
        state.config.weekKind[5] = DayKind::Normal;
        auto total = [&](Day day, const QList<Task> &tasks, int kept) {
            int focuses = extras(state, day).total(), reviews = kept;
            for (const Task &task : tasks) {
                focuses += task.focuses;
                reviews += task.kind == Activity::Review;
            }
            return focuses + reviewFocuses(state.config, reviews);
        };
        bool added;
        refill(state, Base, &added);
        const int alone = buildDay(state, Base).size();
        for (int i = 0; i < 40; ++i)
            state.kept << Kept{1000 + i, {double(5 + i), 5}, Base - 20, Base - 1};
        QList<int> kept;
        QList<Task> day = buildDay(state, Base, {}, &kept);
        const int per = reviewsPerFocus(state.config);
        QCOMPARE(kept.size(), per);          // one focus, whatever waits
        QCOMPARE(kept.first(), 1000);        // the one closest to being forgotten
        QCOMPARE(total(Base, day, kept.size()), capacity(state, Base));
        QVERIFY(day.size() >= alone - 1);
        // Planned again on the same day, it doesn't take another focus.
        Used used;
        used.kept = {1000, 1001, 1002};
        used.reviews = 3;
        used.focuses = 1;
        kept.clear();
        buildDay(state, Base, used, &kept);
        QVERIFY(kept.isEmpty());
        // Reviews of this exam come first, and leave no room.
        State full = state;
        for (Topic &t : full.topics) {
            t.memory = Memory{10, 5};
            t.reviewedOn = Base - 12;
            t.dueOn = Base - 2;
        }
        kept.clear();
        const int own = [&] { int n = 0; for (const Task &t : buildDay(full, Base, {}, &kept)) n += t.kind == Activity::Review; return n; }();
        QVERIFY(own > 0 && kept.size() < per);
        // A light day is all reviews; the final stretch is all for this exam.
        kept.clear();
        buildDay(state, Base + 6, {}, &kept);
        QVERIFY(kept.size() > per);
        state.start = Base - 100;
        state.exam = Base + 10;
        kept.clear();
        buildDay(state, Base, {}, &kept);
        QVERIFY(kept.isEmpty());
        // Once reviewed, it goes away for a while.
        state.exam = NoDay;
        state.start = Base;
        const Forecast ahead = forecast(state, Base, 14);
        QHash<int, int> times;
        for (const auto &one : ahead.days)
            for (int id : one.kept)
                ++times[id];
        QVERIFY(times.size() > 25);
        QVERIFY(times.value(1039) <= 1);
    }

    void aHardSubjectComesBackMoreOften() {
        auto turns = [](int level) {
            State state = makeState({{10, 8, 3}, {10, 8, level}, {10, 8, 3}, {10, 8, 3}});
            newCycle(state, Base);
            return std::count_if(state.queue.begin(), state.queue.end(), [](const Turn &t) { return t.subject == 1; });
        };
        QCOMPARE(turns(0), 4);
        QVERIFY(turns(0) > turns(2));
        QVERIFY(turns(2) > turns(5));
    }

    void missedDaysLeaveTheQueueAlone() {
        State state = makeState(bacen);
        bool added;
        refill(state, Base, &added);
        QVERIFY(added);
        const QString first = describe(state, buildDay(state, Base));
        refill(state, Base + 7, &added);
        QVERIFY(!added);
        QCOMPARE(describe(state, buildDay(state, Base + 7)), first);
    }

    // A light day with no review due still studies for its time; the eve of
    // the exam only reviews.
    void aLightDayStillStudies() {
        State state = makeState(bacen);
        bool added;
        refill(state, Base, &added);
        state.config.weekKind[Base % 7] = DayKind::Light;
        const QList<Task> light = buildDay(state, Base);
        QVERIFY(!light.isEmpty());
        QVERIFY(light.first().kind == Activity::Theory);
        State eve = makeState(bacen, Base + 1);
        refill(eve, Base, &added);
        for (const Task &task : buildDay(eve, Base))
            QVERIFY(task.kind == Activity::Review);
    }

    // A horizon sizes the depth like an exam would, but never leaves a topic
    // out, only tells what doesn't fit; an exam date wins; a passed one is
    // as if there were none; and nothing of an exam's phases starts.
    void aHorizonOnlySizes() {
        State state = makeState(bacen);
        state.horizon = Base + 30;
        const Fit tight = fit(state, Base);
        QVERIFY(tight.provisional);
        QCOMPARE(tight.out, 0);
        QVERIFY(tight.essential > 0);
        QVERIFY(tight.short_ > 0);
        QVERIFY(phase(state, Base + 29) == Phase::Normal);
        state.horizon = Base + 3000;
        QCOMPARE(fit(state, Base).essential, 0);
        QCOMPARE(fit(state, Base).short_, 0);
        state.horizon = Base - 1;  // passed: what is left stays essential
        QVERIFY(fit(state, Base).provisional);
        QCOMPARE(fit(state, Base).out, 0);
        QVERIFY(fit(state, Base).essential >= tight.essential);
        State exam = makeState(bacen, Base + 30);
        exam.horizon = Base + 3000;  // the exam's date counts
        const Fit real = fit(exam, Base);
        QVERIFY(!real.provisional);
        QVERIFY(real.out > 0);
    }

    void aPinnedTurnWaitsForItsDay() {
        State state = makeState(bacen);
        newCycle(state, Base);
        state.queue[0].pinnedOn = Base + 2;
        const int id = state.queue[0].id;
        for (const Task &task : buildDay(state, Base))
            QVERIFY(task.turn != id);
        const QList<Task> there = buildDay(state, Base + 2);
        QCOMPARE(there.first().turn, id);
        QVERIFY(there.first().pinned);
    }

    void aPrerequisiteHoldsANewTopic() {
        State state = makeState({{10, 2, 1}});
        state.topics[0].requires_ << 1;
        QCOMPARE(activity(state, Base, 0, {}, Phase::Normal).topic, 1);
        state.topics[1].blockedOutside = true;
        QCOMPARE(activity(state, Base, 0, {}, Phase::Normal).kind, Activity::None);
    }

    void aNearExamCutsDepthThenTopics() {
        QCOMPARE(fit(makeState(bacen), Base).out, 0);
        const Fit close = fit(makeState(bacen, Base + 90), Base);
        QVERIFY(close.essential > 0);
        const Fit closer = fit(makeState(bacen, Base + 30), Base);
        QVERIFY(closer.out > 0);
        QVERIFY(buildDay(makeState(bacen, Base + 30), Base + 30).isEmpty());
    }
};

QTEST_APPLESS_MAIN(PlannerTests)
#include "planner_tests.moc"
