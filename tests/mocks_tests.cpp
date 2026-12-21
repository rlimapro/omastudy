#include "backend.h"

#include <QTemporaryDir>
#include <QTest>

using namespace planner;

// Mock exams and foundation lessons.
class MocksTests : public QObject {
    Q_OBJECT

    std::unique_ptr<QTemporaryDir> dir;
    std::unique_ptr<FixedClock> clock;
    std::unique_ptr<Backend> app;
    const QDate monday{2026, 12, 21};

    int count(const QString &sql) const { return app->database()->value(sql).toInt(); }
    int taskOf(const QString &kind) const { return count("SELECT id FROM tasks WHERE status = 'planned' AND kind = '" + kind + "' AND planned_on = '" + app->today()["date"].toString() + "'"); }
    void go(const QDate &day) {
        clock->jumpTo(QDateTime(day, QTime(19, 0)));
        app->dayMayHaveTurned();
    }
    // Does everything today asks for, but for what is named.
    void study(const QString &not_ = {}) {
        for (int guard = 0; guard < 60; ++guard) {
            int task = 0;
            QString kind;
            for (const QVariantMap &row : app->todayRows()->rows())
                if (!task && row["row"] == "task" && !row["done"].toBool() && row["kind"] != not_) {
                    task = row["task"].toInt();
                    kind = row["kind"].toString();
                }
            if (!task)
                return;
            if (kind == "mock") {
                QVERIFY(take(task, {}));
                continue;
            }
            QVariantMap form = app->logForm(task);
            if (kind == "questions" || kind == "review") {
                form["correct"] = 8;
                form["wrong"] = 2;
            }
            form["rating"] = 3;
            if (kind == "theory")
                form["theoryDone"] = true;
            QVERIFY(app->save(form));
        }
        QFAIL("the day never ends");
    }
    bool take(int task, const QVariantList &weak, int wrong = 2) {
        QVariantMap form = app->mockForm(task);
        QVariantList results;
        for (const QVariant &value : form["subjects"].toList()) {
            QVariantMap one = value.toMap();
            const int n = one["count"].toInt(), bad = qMin(wrong, n);
            one["correct"] = n - bad;
            one["wrong"] = bad;
            one["blank"] = 0;
            one["weak"] = weak;
            results << one;
        }
        form["results"] = results;
        return app->saveMock(form);
    }
    void sane() const {
        QCOMPARE(app->database()->value("PRAGMA integrity_check").toString(), QString("ok"));
        QCOMPARE(app->database()->rows("PRAGMA foreign_key_check").size(), 0);
        QVERIFY2(app->notice()["code"] != "error", qPrintable(app->notice()["text"].toString()));
    }

private slots:
    void init() {
        dir = std::make_unique<QTemporaryDir>();
        clock = std::make_unique<FixedClock>(QDateTime(monday, QTime(19, 0)));
        app = std::make_unique<Backend>(dir->path(), clock.get());
        app->open();
        QVERIFY(app->createPlan("BACEN", 2, {}, {}) > 0);
        app->setVisiting(true);
        QVERIFY(app->paste("# Port\nCrase\nVerbo\nPronome\n# Eng\nTestes\nGit\nAPIs\n# Redes\nDNS\nTCP\n# Dados\nSQL\nModelos\n", {}));
        for (const QVariantMap &row : app->subjectRows()->rows())
            QVERIFY(app->editSubject(row["subject"].toInt(), row["name"].toString(), 30));
        app->setVisiting(false);
    }
    void cleanup() { app.reset(); }

    void theFirstMockWaitsForCoverage() {
        QVERIFY(!app->progress()["mockText"].toString().isEmpty());
        go(QDate(2026, 12, 26));  // a Saturday, with nothing studied
        QCOMPARE(taskOf("mock"), 0);
        sane();
    }

    void aMockComesOnItsDayEveryFortnight() {
        QList<QDate> held;
        for (int i = 0; i < 70; ++i) {
            go(monday.addDays(i));
            if (taskOf("mock")) {
                QCOMPARE(monday.addDays(i).dayOfWeek(), 6);
                QVERIFY(taskOf("mock_fix"));
                held << monday.addDays(i);
                QVERIFY(app->today()["planned"].toInt() <= 9);
            }
            study();
        }
        QVERIFY2(held.size() >= 3, qPrintable(QString::number(held.size())));
        for (int i = 1; i < held.size(); ++i)
            QCOMPARE(held[i - 1].daysTo(held[i]), 14);
        // With the notice out, every week.
        QVariantMap plan = app->plan();
        plan["notice"] = true;
        QVERIFY(app->updatePlan(plan));
        int more = 0;
        for (int i = 70; i < 98; ++i) {
            go(monday.addDays(i));
            more += taskOf("mock") > 0;
            study();
        }
        QCOMPARE(more, 4);
        sane();
    }

    void aMockMovesTheMasteryAndBringsBackTheWeak() {
        go(monday);
        for (int i = 0; i < 12; ++i) {
            go(monday.addDays(i));
            study("mock");
        }
        const int topic = count("SELECT topic_id FROM topic_memory WHERE due_on IS NOT NULL ORDER BY due_on DESC LIMIT 1");
        const QString due = app->database()->value("SELECT due_on FROM topic_memory WHERE topic_id = ?", {topic}).toString();
        const double mastery = app->database()->value("SELECT mastery_a / mastery_n FROM topic_memory WHERE topic_id = ?", {topic}).toDouble();
        const int tasks = count("SELECT COUNT(*) FROM tasks");
        QVERIFY(take(0, {topic}, 99));  // all wrong, taken out of the plan
        const QString sooner = app->database()->value("SELECT due_on FROM topic_memory WHERE topic_id = ?", {topic}).toString();
        QVERIFY2(sooner <= due && sooner <= app->today()["date"].toString().left(8) + "99", qPrintable(sooner));
        QVERIFY(Store::day(sooner) - Store::day(app->today()["date"]) <= 1);
        QVERIFY(app->database()->value("SELECT mastery_a / mastery_n FROM topic_memory WHERE topic_id = ?", {topic}).toDouble() < mastery);
        QCOMPARE(app->progress()["mocks"].toList().size(), 1);
        sane();
        // Taken back, or deleted, it leaves no trace.
        QVERIFY(app->removeMock(count("SELECT id FROM mock_exams")));
        QCOMPARE(app->database()->value("SELECT due_on FROM topic_memory WHERE topic_id = ?", {topic}).toString(), due);
        QVERIFY(qAbs(app->database()->value("SELECT mastery_a / mastery_n FROM topic_memory WHERE topic_id = ?", {topic}).toDouble() - mastery) < 1e-9);
        QCOMPARE(count("SELECT COUNT(*) FROM tasks"), tasks);
        QCOMPARE(count("SELECT COUNT(*) FROM sessions WHERE kind = 'mock'"), 0);
        app->undo();
        QCOMPARE(app->progress()["mocks"].toList().size(), 1);
        sane();
    }

    void theScoreFollowsTheExam() {
        QVariantMap plan = app->plan();
        plan["penalty"] = .5;
        plan["minutes"] = 210;
        QVERIFY(app->updatePlan(plan));
        QCOMPARE(app->plan()["penalty"].toDouble(), .5);
        const int subject = count("SELECT subject_id FROM plan_subjects ORDER BY position LIMIT 1");
        QVERIFY(app->mockScore({QVariantMap{{"subject", subject}, {"correct", 80}, {"wrong", 30}, {"blank", 10}}}).startsWith("65 of 120"));
        QVERIFY(app->mockScore({QVariantMap{{"subject", subject}, {"correct", 10}, {"wrong", 40}, {"blank", 0}}}).startsWith("-10 of 50"));
        const QVariantMap whole = app->mockForm(0);  // nothing in review: the whole exam
        QCOMPARE(whole["questions"].toInt(), 120);
        QCOMPARE(whole["minutes"].toInt(), 210);
        int sum = 0;
        for (const QVariant &one : whole["subjects"].toList())
            sum += one.toMap()["count"].toInt();
        QCOMPARE(sum, 120);
        QVERIFY(!app->saveMock(whole));  // no answers
    }

    void aMockRunsWithoutBreaks() {
        for (int i = 0; i < 40 && !taskOf("mock"); ++i) {
            study();
            go(monday.addDays(i + 1));
        }
        const int task = taskOf("mock");
        QVERIFY(task);
        QVERIFY(app->startTask(task));
        QVERIFY(!app->timer()->pomodoro());
        clock->advance(70 * 60);
        app->timer()->poll();
        // Closing in the middle brings it back, though it has no topic.
        app->shutdown();
        app = std::make_unique<Backend>(dir->path(), clock.get());
        app->open();
        QCOMPARE(app->timer()->taskId(), task);
        QCOMPARE(app->sessionTask()["kind"].toString(), QString("mock"));
        const QVariantMap form = app->mockForm(task);
        QCOMPARE(form["minutes"].toInt(), 70);
        QVERIFY(take(task, {}));
        QVERIFY(!app->timer()->active());
        QCOMPARE(count("SELECT focus_secs FROM sessions WHERE kind = 'mock'"), 70 * 60);
        QVariantMap fix = app->logForm(taskOf("mock_fix"));
        QVERIFY(!app->ratingFor(fix)["needed"].toBool());
        QVERIFY(app->save(fix));
        sane();
    }

    void lessonsRunBesideTheCycle() {
        QCOMPARE(app->lessonSets().size(), 2);
        QVERIFY(app->addLessonSet("math"));
        QCOMPARE(app->lessonSets().size(), 1);
        QCOMPARE(app->lessonRows()->count(), 16);
        int focuses = 0;
        for (int i = 1; i < 14; ++i) {
            go(monday.addDays(i));
            if (const int task = taskOf("lesson"))
                if (i >= 7)
                    focuses += count(QString("SELECT planned_focus_count FROM tasks WHERE id = %1").arg(task));
            if (monday.addDays(i).dayOfWeek() == 7)
                QCOMPARE(taskOf("lesson"), 0);  // a light day
            study();
        }
        QCOMPARE(focuses, 7);  // three hours a week
        const QVariantMap first = app->lessonRows()->at(1);
        QVERIFY(first["done"].toBool());
        // Deleting what was logged opens the lesson again.
        QVERIFY(app->removeSession(count(QString("SELECT id FROM sessions WHERE topic_id = %1").arg(first["topic"].toInt()))));
        QVERIFY(!app->lessonRows()->at(1)["done"].toBool());
        sane();
    }

    void lessonsStayOutOfTheTotals() {
        QVERIFY(!app->settings()["baseCounts"].toBool());
        go(monday.addDays(1));
        const int planned = app->today()["planned"].toInt();
        QVERIFY(app->addLessonSet("math"));
        QVERIFY(app->replanToday());
        const int task = taskOf("lesson");
        QVERIFY(task);
        QCOMPARE(app->today()["planned"].toInt(), planned);  // the whole day is still the syllabus's
        const int size = count(QString("SELECT planned_focus_count FROM tasks WHERE id = %1").arg(task));
        QCOMPARE(count(QString("SELECT SUM(planned_focus_count) FROM tasks WHERE kind NOT IN ('lesson','review') AND status = 'planned' AND planned_on = '%1'").arg(app->today()["date"].toString())), planned);
        // Less time for the syllabus leaves the lesson; a day off takes it.
        QVERIFY(app->setDayMinutes(app->today()["date"].toString(), 60));
        QCOMPARE(taskOf("lesson"), task);
        QVERIFY(app->setDayMinutes(app->today()["date"].toString(), 0));
        QCOMPARE(taskOf("lesson"), 0);
        QVERIFY(app->setDayMinutes(app->today()["date"].toString(), -1));
        QVERIFY(taskOf("lesson"));
        const QVariantMap before = app->week();
        study();
        const int all = count("SELECT SUM(focus_secs) / 60 FROM sessions"), lessons = count("SELECT SUM(focus_secs) / 60 FROM sessions WHERE kind = 'lesson'");
        QVERIFY(lessons > 0);
        QCOMPARE(lessons, size * 25);
        QCOMPARE(app->today()["doneMinutes"].toInt(), all - lessons);
        QCOMPARE(app->today()["done"].toInt(), app->today()["planned"].toInt());
        QCOMPARE(app->today()["left"].toInt(), 0);
        QVERIFY(app->activityOn(app->today()["date"].toString())["text"].toString().contains("foundation"));
        QVERIFY(app->lessonRows()->at(0)["detail"].toString().contains(app->durationText(lessons)));
        // Turned on, they count again, those already logged too.
        QVERIFY(app->set("baseCounts", true));
        QCOMPARE(app->today()["doneMinutes"].toInt(), all);
        go(monday.addDays(2));
        QVERIFY(taskOf("lesson"));
        QCOMPARE(count(QString("SELECT SUM(planned_focus_count) FROM tasks WHERE kind <> 'review' AND status = 'planned' AND planned_on = '%1'").arg(app->today()["date"].toString()))
                     <= planned, true);
        sane();
    }

    void aTopicWaitsForALesson() {
        QVERIFY(app->addTrack("Base"));
        QVERIFY(!app->addTrack("Base"));
        const int track = app->lessonRows()->at(0)["track"].toInt();
        QVERIFY(app->addLesson(track, "Frações", "exemplo.com/aula"));
        QVERIFY(!app->addLesson(track, "frações", ""));
        QVERIFY(app->addLesson(track, "Decimais", "javascript:alert(1)"));
        QCOMPARE(app->lessonRows()->at(2)["url"].toString(), QString());
        QVERIFY(app->lessonRows()->at(1)["url"].toString().startsWith("http"));
        const int lesson = app->lessonRows()->at(1)["topic"].toInt(), topic = count("SELECT id FROM topics WHERE name = 'Crase'");
        QVERIFY(app->editTopic(topic, "Crase", "normal", {lesson}));
        QCOMPARE(app->topicView(topic)["needs"].toList().size(), 1);
        app->replanToday();
        QCOMPARE(count(QString("SELECT COUNT(*) FROM tasks WHERE status = 'planned' AND topic_id = %1").arg(topic)), 0);
        QVERIFY(app->editLesson(lesson, "Frações", "", true));
        app->replanToday();
        QVERIFY(count(QString("SELECT COUNT(*) FROM tasks WHERE status = 'planned' AND topic_id = %1").arg(topic)) > 0);
        QVERIFY(app->moveLesson(lesson, 1));
        QCOMPARE(app->lessonRows()->at(2)["topic"].toInt(), lesson);
        QVERIFY(app->removeLesson(app->lessonRows()->at(0)));
        QCOMPARE(app->lessonRows()->count(), 0);
        sane();
    }

    void skippingThem() {
        QVERIFY(app->addLessonSet("portuguese"));
        go(monday.addDays(1));
        const int task = taskOf("lesson");
        QVERIFY(task);
        QVERIFY(app->swapOptions(task).isEmpty());
        QVERIFY(app->taskDetail(task, 0)["kind"] == "lesson");
        QVERIFY(app->skip(task));
        QVERIFY(app->replanToday());
        QCOMPARE(taskOf("lesson"), 0);
        go(monday.addDays(2));
        QVERIFY(taskOf("lesson"));
        QVERIFY(app->setDayMinutes(app->today()["date"].toString(), 30));
        QVERIFY(app->setDayMinutes(app->today()["date"].toString(), 270));
        QCOMPARE(app->today()["planned"].toInt(), 8);
        sane();
    }
};

QTEST_GUILESS_MAIN(MocksTests)
#include "mocks_tests.moc"
