#include "backend.h"
#include "demo.h"
#include "notebook.h"

#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

// One exam is the goal, another comes up on the way: BACEN and TJ-CE.
class GoalTests : public QObject {
    Q_OBJECT

    std::unique_ptr<QTemporaryDir> dir;
    FixedClock clock{QDateTime(QDate(2027, 1, 4), QTime(19, 0))};
    std::unique_ptr<Backend> app;
    int bacen = 0, tj = 0;

    QVariant value(const QString &sql) const { return app->database()->value(sql); }
    int count(const QString &sql) const { return value(sql).toInt(); }
    int plan(const QString &name, int options, const QString &syllabus, const QString &exam = {}) {
        const int id = app->createPlan(name, options, {}, exam);
        app->setVisiting(true);
        app->paste(syllabus, {});
        app->setVisiting(false);
        return id;
    }
    void study() {
        for (int round = 0; round < 40; ++round) {
            QVariantMap next;
            for (const QVariantMap &row : app->todayRows()->rows())
                if (row["row"] == "task" && !row["done"].toBool() && row["kind"] != "mock" && row["kind"] != "mock_fix" && row["kind"] != "practice" && row["kind"] != "essay") {
                    next = row;
                    break;
                }
            if (next.isEmpty())
                return;
            QVariantMap form = app->logForm(next["task"].toInt());
            if (form["kind"] != "theory") {
                form["correct"] = 8;
                form["wrong"] = 2;
            }
            if (app->ratingFor(form)["needed"].toBool())
                form["rating"] = 3;
            QVERIFY(app->save(form));
        }
    }
    void days(int n, bool studying = true) {
        for (int i = 0; i < n; ++i) {
            clock.advance(24 * 3600);
            app->dayMayHaveTurned();
            if (studying)
                study();
        }
    }
    // A plan this small is reviewed far ahead; this brings it all closer.
    void dueSoon() { app->database()->run("UPDATE topic_memory SET due_on = ? WHERE stability IS NOT NULL", {app->studyDay().addDays(1).toString(Qt::ISODate)}); }
    QStringList keptToday() const {
        QStringList out;
        for (const Row &row : app->database()->rows("SELECT t.name FROM tasks k JOIN topics t ON t.id = k.topic_id WHERE k.reason_code = 'kept' AND k.planned_on = '" + app->studyDay().toString(Qt::ISODate) + "'"))
            out << row["name"].toString();
        return out;
    }

private slots:
    void init() {
        clock.jumpTo(QDateTime(QDate(2027, 1, 4), QTime(19, 0)));
        dir = std::make_unique<QTemporaryDir>();
        app = std::make_unique<Backend>(dir->path(), &clock);
        app->open();
        bacen = plan("BACEN", 2, "# Português\nCrase\nVerbo\nPronome\n# Economia\nInflação\nMoeda\nCâmbio\nJuros\n# Redes\nDNS\nTCP\nHTTP\nTLS\n");
        study();
        days(25);
    }
    void cleanup() { app.reset(); }

    void theOtherExamTakesTheFocusAndTheGoalIsKept() {
        QCOMPARE(count("SELECT is_goal FROM plans"), 1);
        QVERIFY(app->comeback().isEmpty());
        const int known = count("SELECT COUNT(*) FROM topic_memory WHERE stability IS NOT NULL");
        QVERIFY(known >= 8);
        tj = plan("TJ-CE", 5, "# Português\nCrase\nVerbo\nSintaxe\n# Direito\nLicitações\nAtos\nPoderes\nServidores\nControle\n", clock.today().addDays(80).toString(Qt::ISODate));
        QCOMPARE(app->plan()["id"].toInt(), tj);
        QCOMPARE(count("SELECT is_goal FROM plans WHERE name = 'BACEN'"), 1);
        QCOMPARE(app->comeback()["goalName"].toString(), QString("BACEN"));
        QVERIFY(!app->comeback()["due"].toBool());

        // What both ask starts where it was.
        const QVariantMap beside = app->comparePlans(bacen, tj);
        QCOMPARE(beside["shared"].toInt(), 2);
        QCOMPARE(beside["studied"].toInt(), 2);
        QCOMPARE(beside["fresh"].toInt(), 6);
        QCOMPARE(beside["left"].toInt(), 9);

        dueSoon();
        QSet<QString> seen;
        for (int i = 0; i < 20; ++i) {
            days(1, false);
            const QStringList kept = keptToday();
            for (const QString &name : kept) {
                QVERIFY2(!QStringList({"Crase", "Verbo", "Licitações"}).contains(name), qPrintable(name));
                seen << name;
            }
            QVERIFY(app->studyDay().dayOfWeek() == 7 || kept.size() <= 3);
            study();
        }
        QVERIFY2(seen.size() >= 6, qPrintable(QStringList(seen.values()).join(", ")));
        // Its questions are right or wrong, as its own exam has them.
        QCOMPARE(count("SELECT DISTINCT q.option_count FROM question_results q JOIN topics t ON t.id = q.topic_id JOIN sessions s ON s.id = q.session_id JOIN tasks k ON k.id = s.task_id WHERE k.reason_code = 'kept'"), 2);
        QCOMPARE(app->database()->rows("PRAGMA foreign_key_check").size(), 0);
    }

    void theSettingChangesTheCycleUnderWay() {
        tj = plan("TJ-CE", 5, "# Direito\nLicitações\nAtos\nPoderes\nServidores\nControle\nBens\n");
        dueSoon();
        days(2, false);
        const int cycle = count("SELECT MAX(id) FROM cycles");
        QVERIFY(!keptToday().isEmpty());
        const QStringList today = keptToday();
        QSignalSpy said(app.get(), &Backend::toast);
        QVERIFY(app->set("keepGoal", false));
        QVERIFY(said.last()[0].toString().contains("tomorrow"));
        QCOMPARE(keptToday(), today);  // nothing brusque
        days(1, false);
        QVERIFY(keptToday().isEmpty());
        QVERIFY(app->set("keepGoal", true));
        QVERIFY(keptToday().isEmpty());
        QVERIFY(app->replanToday());
        QVERIFY(!keptToday().isEmpty());
        QCOMPARE(count("SELECT MAX(id) FROM cycles"), cycle);  // still the same one
    }

    // Each of them, from the next day on, with no new cycle.
    void everyPlanningSettingReachesTheNextDays() {
        // Enough of a syllabus for every limit to matter.
        QString long_;
        for (int s = 0; s < 8; ++s) {
            long_ += QString("# Disciplina %1\n").arg(s);
            for (int t = 0; t < 8; ++t)
                long_ += QString("Assunto %1.%2\n").arg(s).arg(t);
        }
        plan("Longo", 5, long_);
        study();
        days(20);
        const int cycle = count("SELECT MAX(id) FROM cycles");
        auto ahead = [&] {
            QStringList out;
            app->setTrailFar(true);
            for (const QVariantMap &day : app->trailRows()->rows())
                out << day["text"].toString() + day["count"].toString();
            return out.join('|');
        };
        for (const auto &[key, changed] : std::initializer_list<std::pair<QString, QVariant>>{{"subjectsPerDay", 2}, {"reviewPercent", 20}, {"minutes1", 60}}) {
            const QString before = ahead();
            const QVariant standard = app->settings()[key];
            QVERIFY(app->set(key, changed));
            QVERIFY2(ahead() != before, qPrintable(key));
            QCOMPARE(count("SELECT MAX(id) FROM cycles"), cycle);
            QVERIFY(app->set(key, standard));
            QCOMPARE(ahead(), before);
        }
    }

    void afterTheExamTheFocusComesBack() {
        const QDate exam = clock.today().addDays(6);
        tj = plan("TJ-CE", 5, "# Português\nCrase\n# Direito\nLicitações\nAtos\n", exam.toString(Qt::ISODate));
        days(6);
        QVERIFY(!app->comeback()["due"].toBool());  // the day itself is no time to ask
        days(1, false);
        QVERIFY(app->comeback()["due"].toBool() && app->comeback()["ask"].toBool());
        QCOMPARE(app->today()["kind"].toString(), QString("back"));
        app->comeBackLater();
        QVERIFY(!app->comeback()["ask"].toBool());
        QVERIFY(app->comeback()["due"].toBool());
        days(1, false);
        QVERIFY(app->comeback()["ask"].toBool());
        QVERIFY(app->comeBack());
        QCOMPARE(app->plan()["name"].toString(), QString("BACEN"));
        QVERIFY(app->comeback().isEmpty());
        QVERIFY(!value("SELECT archived_at FROM plans WHERE name = 'TJ-CE'").isNull());
        QVERIFY(app->todayRows()->count() > 0);
        QCOMPARE(count("SELECT COUNT(*) FROM tasks k JOIN topics t ON t.id = k.topic_id WHERE k.status = 'planned' AND t.name IN ('Licitações','Atos')"), 0);
        app->undo();
        QCOMPARE(app->plan()["name"].toString(), QString("TJ-CE"));
    }

    void theCardsOfAnOldExamWait() {
        ScriptedAgent agent{QFINDTESTDATA("data/import")};
        Notebook notebook(app.get(), &agent, &clock);
        tj = plan("TJ-CE", 5, "# Direito\nLicitações\nAtos\n", clock.today().addDays(3).toString(Qt::ISODate));
        app->database()->run("INSERT INTO flashcards(topic_id, front, back, origin, due_on, created_at) SELECT id, 'a', 'b', 'user', '2027-01-20', 1 FROM topics WHERE name = 'Atos'");
        QVERIFY(notebook.has(0));
        days(4, false);
        QVERIFY(app->comeBack());
        QVERIFY(!notebook.has(0));
    }

    void thereIsAlwaysOneGoal() {
        tj = plan("TJ-CE", 5, "# Direito\nAtos\n");
        QVERIFY(app->setGoal(tj));
        QCOMPARE(count("SELECT COUNT(*) FROM plans WHERE is_goal = 1"), 1);
        QVERIFY(app->comeback().isEmpty());
        QVERIFY(app->activatePlan(bacen));
        QCOMPARE(app->comeback()["goalName"].toString(), QString("TJ-CE"));
        QVERIFY(app->archivePlan(tj, true));
        QCOMPARE(count("SELECT id FROM plans WHERE is_goal = 1"), bacen);
        QVERIFY(app->removePlan(tj));
        QCOMPARE(count("SELECT id FROM plans WHERE is_goal = 1"), bacen);
    }
};

QTEST_GUILESS_MAIN(GoalTests)
#include "goal_tests.moc"
