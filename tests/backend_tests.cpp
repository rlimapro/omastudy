#include <QRandomGenerator>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QtTest>

#include "backend.h"
#include "barstatus.h"

#include <QJsonDocument>
#include <QJsonObject>
#include <QSignalSpy>

namespace {

const char *const Syllabus = R"(# Português
Interpretação de textos
Concordância
Regência
Crase

# Engenharia de Software
1. Requisitos
2. Testes
3. Padrões de projeto

# Banco de Dados
- SQL
- Normalização

# Redes
TCP/IP
DNS

# RLM
Lógica proposicional
Conjuntos

# Economia
Microeconomia
Macroeconomia
)";

const QDateTime Monday(QDate(2026, 12, 21), QTime(19, 0));

} // namespace

class BackendTests : public QObject {
    Q_OBJECT

    std::unique_ptr<QTemporaryDir> dir;
    std::unique_ptr<FixedClock> clock;
    std::unique_ptr<Backend> app;

    void start() {
        app = std::make_unique<Backend>(dir->path(), clock.get());
        app->open();
        QCOMPARE(app->failure(), QString());
    }
    void withPlan(const QString &exam = {}) {
        QVERIFY(app->createPlan("BACEN", 5, {}, exam) > 0);
        app->setVisiting(true);
        QVERIFY(app->paste(Syllabus, {}));
        app->setVisiting(false);
    }
    QVariantMap firstOpen(const QString &kind = {}) const {
        for (const QVariantMap &row : app->todayRows()->rows())
            if (row["row"] == "task" && !row["done"].toBool() && (kind.isEmpty() || row["kind"] == kind))
                return row;
        return {};
    }
    bool logIt(int task, int right = 7, int wrong = 3, int rating = 3) {
        // A mock exam has a form of its own.
        if (app->database()->value("SELECT kind FROM tasks WHERE id = ? AND status = 'planned'", {task}) == "mock") {
            QVariantMap exam = app->mockForm(task);
            QVariantList results;
            for (const QVariant &value : exam["subjects"].toList()) {
                QVariantMap one = value.toMap();
                one["correct"] = one["count"];
                results << one;
            }
            exam["results"] = results;
            return app->saveMock(exam);
        }
        QVariantMap form = app->logForm(task);
        if (form["kind"] != "theory") {
            form["correct"] = right;
            form["wrong"] = wrong;
        }
        form["rating"] = rating;
        return app->save(form);
    }
    int count(const QString &sql) const { return app->database()->value(sql).toInt(); }
    // What must hold after anything the user does.
    void sane() const {
        QCOMPARE(app->database()->value("PRAGMA integrity_check").toString(), QString("ok"));
        QCOMPARE(app->database()->rows("PRAGMA foreign_key_check").size(), 0);
        QCOMPARE(count("SELECT COUNT(*) FROM plans WHERE is_active = 1") <= 1, true);
        QCOMPARE(count("SELECT COUNT(*) FROM cycle_turns WHERE done_count > focus_count OR done_count < 0"), 0);
        QCOMPARE(count("SELECT COUNT(*) FROM (SELECT turn_id FROM tasks WHERE status = 'planned' AND turn_id IS NOT NULL GROUP BY turn_id HAVING COUNT(*) > 1)"), 0);
        QVERIFY2(app->notice()["code"] != "error", qPrintable(app->notice()["text"].toString()));
    }

private slots:
    // Topics typed in one box: a full stop ends one, a dot inside a name
    // does not, nor an abbreviation.
    void topicsAreSplitAtFullStops() {
        QCOMPARE(Store::splitTopics("OWASP Top 10. OAuth 2.0 e OpenID Connect. JWT, SSO e SAML 2.0.\nNode.js e o art. 5º da lei. ISO/IEC 27001:2022. . OWASP Top 10."),
                 QStringList({"OWASP Top 10", "OAuth 2.0 e OpenID Connect", "JWT, SSO e SAML 2.0", "Node.js e o art. 5º da lei", "ISO/IEC 27001:2022"}));
        QCOMPARE(Store::splitTopics("Gestão de riscos. ameaça e vulnerabilidade."), QStringList({"Gestão de riscos. ameaça e vulnerabilidade"}));
        QVERIFY(Store::splitTopics("  .  ").isEmpty());
    }

    // A bet weighs as a subject of the notice; a likely one by its chance,
    // and without taking anything from the others.
    void guessesWeighByTheirKind() {
        withPlan();
        QVERIFY(logIt(firstOpen()["task"].toInt()));  // so a change rebuilds the cycle
        auto weight = [&](const QString &name) {
            for (const QVariantMap &row : app->subjectRows()->rows())
                if (row["name"] == name)
                    return row["weight"].toString();
            return QString();
        };
        QVERIFY(!app->guessPreview("Redes", "Roteamento.")["valid"].toBool());
        QVERIFY(!app->guessPreview("Segurança", "")["valid"].toBool());
        QCOMPARE(app->guessPreview("Segurança", "OWASP Top 10. OAuth 2.0.")["count"].toInt(), 2);
        const int cycles = app->database()->value("SELECT COUNT(*) FROM cycles").toInt();
        const int lap = app->cycle()["number"].toInt();
        app->setVisiting(true);  // on the syllabus; leaving it rebuilds the cycle
        QVERIFY(app->addGuess("Segurança", "OWASP Top 10. OAuth 2.0. JWT. SAML 2.0.", "medium", 2));
        app->setVisiting(false);
        // Six of the notice at one each, and this at a half: 1/6.5 and .5/6.5.
        QCOMPARE(weight("Segurança"), QString("8%"));
        QCOMPARE(weight("Redes"), QString("15%"));
        QCOMPARE(app->database()->value("SELECT initial_level FROM subjects WHERE name = 'Segurança'").toInt(), 2);
        QCOMPARE(app->database()->value("SELECT reason_code FROM cycles ORDER BY id DESC LIMIT 1").toString(), QString("syllabus_changed"));
        QCOMPARE(app->cycle()["number"].toInt(), lap);
        // Once a cycle at most.
        const int ps = app->database()->value("SELECT id FROM plan_subjects WHERE label = 'Segurança'").toInt();
        const int subject = app->database()->value("SELECT subject_id FROM plan_subjects WHERE id = ?", {ps}).toInt();
        QVERIFY(app->database()->value("SELECT COUNT(*) FROM cycle_turns WHERE subject_id = ? AND cycle_id = (SELECT MAX(id) FROM cycles)", {subject}).toInt() <= 1);
        // Apart in the syllabus seen, out of the estimate.
        const QVariantMap seen = app->progress()["syllabus"].toMap();
        QCOMPARE(seen["likely"].toInt(), 4);
        QCOMPARE(seen["total"].toInt() + seen["likely"].toInt(), app->database()->value("SELECT COUNT(*) FROM syllabus_item_topics x JOIN syllabus_items i ON i.id = x.item_id JOIN plan_subjects p ON p.id = i.plan_subject_id WHERE p.plan_id = ?", {app->plan()["id"]}).toInt());
        app->setVisiting(true);
        QVERIFY(app->setGuess(ps, "bet"));
        app->setVisiting(false);
        QCOMPARE(weight("Segurança"), QString("14%"));
        QCOMPARE(weight("Redes"), QString("14%"));
        QCOMPARE(app->progress()["syllabus"].toMap()["likely"].toInt(), 0);
        QCOMPARE(app->database()->value("SELECT reason_code FROM cycles ORDER BY id DESC LIMIT 1").toString(), QString("guess_changed"));
        QVERIFY(app->database()->value("SELECT COUNT(*) FROM cycles").toInt() > cycles);
        QVERIFY(app->setGuess(ps, ""));
        QVERIFY(app->database()->value("SELECT guess FROM plan_subjects WHERE id = ?", {ps}).isNull());
        app->undo();
        QCOMPARE(app->database()->value("SELECT guess FROM plan_subjects WHERE id = ?", {ps}).toString(), QString("bet"));
    }

    void init() {
        dir = std::make_unique<QTemporaryDir>();
        clock = std::make_unique<FixedClock>(Monday);
        start();
    }
    void cleanup() { app.reset(); }

    void theBarFileFollowsTheTimer() {
        withPlan();
        const QString path = dir->filePath("run/omastudy-bar.json");
        BarStatus bar(app.get(), path);
        auto read = [&] {
            QFile file(path);
            return file.open(QIODevice::ReadOnly) ? QJsonDocument::fromJson(file.readAll()).object() : QJsonObject();
        };
        QTRY_VERIFY(read()["open"].toBool());
        QVERIFY(read()["planned"].toInt() > 0);
        QVERIFY(!read()["next"].toObject()["title"].toString().isEmpty());
        QVERIFY(!read().contains("session"));
        QVERIFY(app->startTask(app->todayRows()->at(0)["task"].toInt()));
        QTRY_VERIFY(read().contains("session"));
        QCOMPARE(read()["session"].toObject()["title"].toString(), app->todayRows()->at(0)["title"].toString());
        QVERIFY(read()["session"].toObject()["down"].toBool());
        app->timer()->pause();
        QTRY_VERIFY(read()["session"].toObject()["paused"].toBool());
        bar.write(false);
        QVERIFY(!read()["open"].toBool());
    }

    // The task logged during its break: the rest still counts down in the bar.
    void theBarCountsABreakThatOutlivesItsTask() {
        withPlan();
        const QString path = dir->filePath("run/omastudy-bar.json");
        BarStatus bar(app.get(), path);
        auto session = [&] {
            bar.write();
            QFile file(path);
            return file.open(QIODevice::ReadOnly) ? QJsonDocument::fromJson(file.readAll()).object()["session"].toObject() : QJsonObject();
        };
        QVERIFY(app->startTask(firstOpen()["task"].toInt()));
        StudyTimer *timer = app->timer();
        clock->advance(25 * 60);
        timer->poll();
        QCOMPARE(session()["phase"].toString(), QString("break"));
        QVERIFY(session()["running"].toBool());
        timer->stop();
        QVERIFY(timer->resting());
        QVERIFY(session()["running"].toBool());
        const int left = session()["secs"].toInt();
        clock->advance(60);
        timer->poll();
        QCOMPARE(session()["secs"].toInt(), left - 60);
        clock->advance(10 * 60);
        timer->poll();
        QVERIFY(session().isEmpty());
    }

    void aPastedSyllabusBecomesToday() {
        QVERIFY(!app->hasPlan());
        withPlan();
        sane();
        QVERIFY(app->hasPlan());
        QCOMPARE(app->subjectRows()->count(), 6);
        QCOMPARE(app->cycle()["number"].toInt(), 1);
        QVERIFY(app->todayRows()->count() > 0);
        const int planned = app->today()["planned"].toInt();
        QCOMPARE(planned, 8);  // 4h30 on a Monday, breaks included
        QCOMPARE(app->topicRows()->count(), 4);
        // Pasting again changes nothing: the names are already there.
        app->paste(Syllabus, {});
        QCOMPARE(app->topicRows()->count(), 4);
        QCOMPARE(count("SELECT COUNT(*) FROM topics"), 15);
    }

    // Points seen only keep what was seen and when: the topic's questions,
    // right answers and reviews are the same with or without them.
    void pointsOnlyRememberWhatWasSeen() {
        withPlan();
        const int task = firstOpen()["task"].toInt();
        QVariantMap form = app->logForm(task);
        const int topic = form["topic"].toInt();
        form["correct"] = 7;
        form["wrong"] = 3;
        form["rating"] = 3;
        form["points"] = QVariantList{"Hífen", " hifen ", "Parônimos", "  "};  // the same twice, and a blank one
        QVERIFY(app->save(form));
        QCOMPARE(count("SELECT COUNT(*) FROM topic_points"), 2);
        QCOMPARE(count("SELECT COUNT(*) FROM session_points"), 2);
        QCOMPARE(app->pointsOf(topic).first().toMap()["name"].toString(), QString("Hífen"));
        QCOMPARE(app->pointsOf(topic).first().toMap()["seen"].toInt(), 1);
        const int session = count("SELECT MAX(id) FROM sessions");
        if (form["kind"] != "theory")
            QCOMPARE(count("SELECT correct_count FROM question_results WHERE session_id = " + QString::number(session)), 7);

        // Edited, the session keeps only what is left ticked; the point stays.
        QVariantMap again = app->logFormForSession(session);
        QCOMPARE(again["points"].toList().size(), 2);
        again["points"] = QVariantList{"Parônimos"};
        QVERIFY(app->save(again));
        QCOMPARE(count("SELECT COUNT(*) FROM session_points"), 1);
        QCOMPARE(count("SELECT COUNT(*) FROM topic_points"), 2);

        // Logged for an earlier day, a point is older than when it was written.
        QVariantMap before = app->logFormForTopic(topic);
        before["kind"] = "theory";
        before["minutes"] = 25;
        before["date"] = Monday.date().addDays(-2).toString(Qt::ISODate);
        before["points"] = QVariantList{"Parônimos"};
        QVERIFY(app->save(before));
        QCOMPARE(app->database()->value("SELECT created_on FROM topic_points WHERE name = 'Parônimos'").toString(), Monday.date().addDays(-2).toString(Qt::ISODate));

        // Added by hand, renamed onto another's name: one point, both histories.
        QVERIFY(app->addPoint(topic, "Dupla grafia"));
        QVERIFY(!app->addPoint(topic, "   "));
        const int dupla = count("SELECT id FROM topic_points WHERE name = 'Dupla grafia'");
        QVERIFY(app->renamePoint(dupla, "dupla  GRAFIA"));
        QCOMPARE(app->database()->value("SELECT name FROM topic_points WHERE id = " + QString::number(dupla)).toString(), QString("dupla GRAFIA"));
        const int hifen = count("SELECT id FROM topic_points WHERE name = 'Hífen'");
        QVERIFY(app->renamePoint(hifen, "parônimos"));
        QCOMPARE(count("SELECT COUNT(*) FROM topic_points"), 2);
        QCOMPARE(app->pointsOf(topic).first().toMap()["seen"].toInt(), 2);
        app->undo();
        QCOMPARE(count("SELECT COUNT(*) FROM topic_points"), 3);

        // Gone with its session, or by itself; undo brings it back.
        QVERIFY(app->removePoint(dupla));
        QCOMPARE(count("SELECT COUNT(*) FROM topic_points"), 2);
        app->undo();
        QCOMPARE(count("SELECT COUNT(*) FROM topic_points"), 3);
        app->removeSession(session);
        QCOMPARE(count("SELECT COUNT(*) FROM session_points WHERE session_id = " + QString::number(session)), 0);
        sane();
    }
    // A topic's notebooks elsewhere only inform: the wrong ones waiting, how
    // far through, and the word for next time.
    void notebooksOnAnotherSite() {
        withPlan();
        const int task = firstOpen()["task"].toInt();
        const int topic = app->logForm(task)["topic"].toInt();
        QVERIFY(app->setTopicBank(topic, " https://example.test/c/1 ", "", 100));
        QCOMPARE(app->topicBank(topic)["link"].toString(), QString("https://example.test/c/1"));
        QCOMPARE(app->topicBank(topic)["total"].toInt(), 100);
        QVariantMap form = app->logFormForTopic(topic);
        form["kind"] = "questions";
        form["minutes"] = 25;
        form["correct"] = 22;
        form["wrong"] = 8;
        form["rating"] = 3;
        form["newErrors"] = "8";
        form["note"] = "  Revisar crase  ";
        QVERIFY(app->save(form));
        QVariantMap bank = app->topicBank(topic);
        QCOMPARE(bank["errors"].toInt(), 8);
        QCOMPARE(bank["done"].toInt(), 30);
        QCOMPARE(bank["note"].toString(), QString("Revisar crase"));
        QVERIFY(bank["perFocus"].toInt() > 0);

        // 8 redone from the notebook, 3 wrong again, and 30 new apart.
        QVariantMap again = app->logFormForTopic(topic);
        again["kind"] = "questions";
        again["minutes"] = 25;
        again["correct"] = 25;
        again["wrong"] = 5;
        again["rating"] = 3;
        again["redone"] = 8;
        again["redoneWrong"] = 3;
        again["newErrors"] = 6;
        QVERIFY(app->save(again));
        bank = app->topicBank(topic);
        QCOMPARE(bank["errors"].toInt(), 9);
        QCOMPARE(bank["done"].toInt(), 60);
        QCOMPARE(bank["note"].toString(), QString("Revisar crase"));  // kept with the topic until changed
        const int session = count("SELECT MAX(id) FROM sessions");
        QCOMPARE(app->logFormForSession(session)["redoneWrong"].toInt(), 3);
        QCOMPARE(app->database()->value("SELECT correct_count || '/' || wrong_count FROM question_results ORDER BY id DESC LIMIT 1").toString(), QString("30/8"));
        // Edited, the form gives back the new ones alone.
        QCOMPARE(app->logFormForSession(session)["correct"].toInt(), 25);
        QCOMPARE(app->logFormForSession(session)["wrong"].toInt(), 5);
        QVERIFY(app->save(app->logFormForSession(session)));
        QCOMPARE(app->database()->value("SELECT correct_count || '/' || wrong_count FROM question_results ORDER BY id DESC LIMIT 1").toString(), QString("30/8"));

        // Only the notebook, no new questions: the redone are the questions.
        QVariantMap only = app->logFormForTopic(topic);
        only["kind"] = "questions";
        only["minutes"] = 25;
        only["rating"] = 3;
        only["redone"] = 6;
        only["redoneWrong"] = 1;
        QVERIFY(app->save(only));
        QCOMPARE(app->database()->value("SELECT correct_count || '/' || wrong_count FROM question_results ORDER BY id DESC LIMIT 1").toString(), QString("5/1"));
        QCOMPARE(app->topicBank(topic)["done"].toInt(), 60);  // none new from the bank
        const QVariantMap redoneOnly = app->topicQuestionHistory(topic)["rows"].toList().first().toMap();
        QCOMPARE(redoneOnly["redone"].toInt(), 6);
        QCOMPARE(redoneOnly["newDone"].toInt(), 0);
        QVERIFY(!app->reviewedOn(topic, clock->today().toString(Qt::ISODate)));  // questions, not a review
        app->database()->run("UPDATE sessions SET kind = 'review' WHERE id = (SELECT MAX(id) FROM sessions)");
        QVERIFY(app->reviewedOn(topic, clock->today().toString(Qt::ISODate)));

        // The total is only for the progress; changing it keeps what was done.
        QVERIFY(app->setTopicBank(topic, "", "", 40));
        QVERIFY(app->topicBank(topic)["over"].toBool());
        QVERIFY(app->setTopicBank(topic, "", "", 0));
        QCOMPARE(app->topicBank(topic)["progress"].toString(), QString());
        app->undo();
        QCOMPARE(app->topicBank(topic)["total"].toInt(), 40);
        sane();
    }
    // Achievements come from the history: the first focus earns one, with
    // its day, and the rest wait with their progress.
    void achievementsFollowTheHistory() {
        withPlan();
        auto find = [&](const QString &code) {
            for (const QVariant &v : app->progress()["achievements"].toList())
                if (v.toMap()["code"] == code)
                    return v.toMap();
            return QVariantMap();
        };
        QVERIFY(!find("first")["earned"].toBool());
        QVERIFY(find("marathon")["hidden"].toBool());
        QVERIFY(logIt(firstOpen()["task"].toInt()));
        QVERIFY(find("first")["earned"].toBool());
        QVERIFY(!find("first")["date"].toString().isEmpty());
        QCOMPARE(find("streak7")["progress"].toString(), QString("1 of 7"));
        QVERIFY(app->progress()["achieved"].toString().startsWith("1 of"));
    }
    // Theory ten minutes short of its goal, not marked over: the next day
    // plans its last focus and, after it, the questions. The log comes with
    // "theory finished" ticked; unticked, the questions go back to theory.
    void theoryNearItsGoalPlansQuestionsAfterIt() {
        withPlan();
        const int topic = app->logForm(firstOpen("theory")["task"].toInt())["topic"].toInt();
        QVariantMap form = app->logFormForTopic(topic);
        form["kind"] = "theory";
        form["minutes"] = 30;
        form["theoryDone"] = false;
        QVERIFY(app->save(form));
        const int goal = count("SELECT theory_budget_min FROM topic_memory WHERE topic_id = " + QString::number(topic));
        form["minutes"] = goal - 40;
        QVERIFY(app->save(form));
        auto kinds = [&] {
            QStringList out;
            for (const Row &row : app->database()->rows("SELECT kind FROM tasks WHERE topic_id = ? AND planned_on = ? AND status = 'planned' ORDER BY position",
                                                         {topic, clock->today().toString(Qt::ISODate)}))
                out << row["kind"].toString();
            return out;
        };
        for (int day = 1; day <= 20 && kinds().isEmpty(); ++day) {
            for (int guard = 0; guard < 20 && !firstOpen().isEmpty(); ++guard)
                if (!logIt(firstOpen()["task"].toInt()))
                    break;
            clock->advance(24 * 3600);
            app->dayMayHaveTurned();
        }
        QCOMPARE(kinds(), QStringList({"theory", "questions"}));
        const int theory = count("SELECT id FROM tasks WHERE status = 'planned' AND kind = 'theory' AND topic_id = " + QString::number(topic));
        QVariantMap last = app->logForm(theory);
        QVERIFY(last["goalReached"].toBool());  // the goal is reached: the window asks
        last["theoryDone"] = false;            // not over after all
        QVERIFY(app->save(last));
        QCOMPARE(kinds(), QStringList({"theory"}));
    }
    void theoryAskedForAgain() {
        withPlan();
        const int topic = app->logForm(firstOpen("theory")["task"].toInt())["topic"].toInt();
        QVERIFY(!app->topicBank(topic)["canAsk"].toBool());  // still in its theory
        QVariantMap form = app->logFormForTopic(topic);
        form["kind"] = "theory";
        form["minutes"] = 30;
        form["theoryDone"] = true;
        QVERIFY(app->save(form));
        QVERIFY(app->topicBank(topic)["canAsk"].toBool());
        QVERIFY(app->askTheory(topic, 2, " dupla grafia "));
        QCOMPARE(app->topicBank(topic)["asked"].toInt(), 50);
        QCOMPARE(app->topicBank(topic)["note"].toString(), QString("dupla grafia"));
        QCOMPARE(app->topicView(topic)["status"].toString(), QString("theory asked"));
        QVERIFY(app->setTopicNote(topic, "plural dos compostos"));
        QCOMPARE(app->topicBank(topic)["note"].toString(), QString("plural dos compostos"));
        // Doing it, after asking, clears the request.
        clock->advance(2 * 3600);
        QVariantMap more = app->logFormForTopic(topic);
        more["kind"] = "theory";
        more["minutes"] = 50;
        QVERIFY(app->save(more));
        QCOMPARE(app->topicBank(topic)["asked"].toInt(), 0);
        QVERIFY(app->askTheory(topic, 1, ""));
        QVERIFY(app->askTheory(topic, 0, ""));  // called off
        QCOMPARE(app->topicBank(topic)["asked"].toInt(), 0);
    }
    // Settings reach the plan: subjects a day, focuses of a hard subject and
    // a day's hours, against a twin left alone. OMASTUDY_CHECK_DB runs it
    // on a copy of that database instead of a fresh plan.
    void settingsReachThePlan() {
        const QString given = qEnvironmentVariable("OMASTUDY_CHECK_DB");
        QTemporaryDir twinDir;
        QDateTime at = Monday;
        if (!given.isEmpty()) {
            app.reset();
            for (const QString &folder : {dir->path(), twinDir.path()})
                QVERIFY((QFile::remove(folder + "/omastudy.db"), QFile::copy(given, folder + "/omastudy.db")));
            at = QDateTime(QDate::currentDate().addDays(1), QTime(10, 0));
            clock->jumpTo(at);
            start();
        } else {
            withPlan();
            app.reset();
            QVERIFY(QFile::copy(dir->path() + "/omastudy.db", twinDir.path() + "/omastudy.db"));
            start();
        }
        FixedClock twinClock(at);
        Backend twin(twinDir.path(), &twinClock);
        twin.open();

        struct Day { int focuses = 0, subjects = 0, mostWeak = 0, mostOther = 0; QStringList list; };
        auto look = [](Backend &b, const QDate &date) {
            Day d;
            const QString on = date.toString(Qt::ISODate);
            const Settings &s = b.currentSettings();
            d.focuses = b.database()->value("SELECT COALESCE(SUM(planned_focus_count), 0) FROM tasks WHERE planned_on = ? AND kind <> 'review'", {on}).toInt()
                        + planner::reviewFocuses(s.study, b.database()->value("SELECT COUNT(*) FROM tasks WHERE planned_on = ? AND kind = 'review'", {on}).toInt());
            for (const Row &r : b.database()->rows("SELECT sj.name, sj.id, sj.initial_level AS level, SUM(k.planned_focus_count) AS n FROM tasks k "
                                                    "JOIN topics t ON t.id = k.topic_id JOIN subjects sj ON sj.id = t.subject_id "
                                                                                                        "WHERE k.planned_on = ? AND k.kind IN ('theory','questions') GROUP BY sj.id", {on})) {
                ++d.subjects;
                const bool weak = b.subjectIsWeak(r["id"].toInt());
                (weak ? d.mostWeak : d.mostOther) = std::max(weak ? d.mostWeak : d.mostOther, r["n"].toInt());
                d.list << QString("%1%2=%3").arg(r["name"].toString().left(14), weak ? "*" : "").arg(r["n"].toInt());
            }
            const int reviews = b.database()->value("SELECT COUNT(*) FROM tasks WHERE planned_on = ? AND kind = 'review'", {on}).toInt();
            d.list << QString("rev=%1").arg(reviews);
            return d;
        };
        auto turn = [&](int days) {
            at = at.addDays(days);
            clock->jumpTo(at);
            twinClock.jumpTo(at);
            app->dayMayHaveTurned();
            twin.dayMayHaveTurned();
        };
        auto show = [&](const char *what, const QDate &date) {
            const Day a = look(*app, date), b = look(twin, date);
            qInfo("%s %s (%s)\n  changed: %d focuses, %d subjects, hard max %d, other max %d | %s\n  twin:    %d focuses, %d subjects, hard max %d, other max %d | %s",
                  what, qPrintable(date.toString(Qt::ISODate)), qPrintable(app->dayName(date.dayOfWeek() - 1)),
                  a.focuses, a.subjects, a.mostWeak, a.mostOther, qPrintable(a.list.join(' ')),
                  b.focuses, b.subjects, b.mostWeak, b.mostOther, qPrintable(b.list.join(' ')));
            return std::make_pair(a, b);
        };
        // Within the limits, or one subject more before a hard subject
        // takes more than its focuses.
        auto holds = [&](const Day &d, int subjects, int weak) {
            if (d.subjects > subjects + 1)
                return false;
            return d.mostWeak <= weak || d.subjects == subjects + 1;
        };
        const QDate today = at.date();
        show("before", today);

        // Fewer subjects a day, one focus for a hard subject, more time
        // tomorrow and less the day after.
        const QDate one = today.addDays(1), two = today.addDays(2);
        const int w1 = one.dayOfWeek() - 1, w2 = two.dayOfWeek() - 1;
        const int m1 = app->currentSettings().study.weekMinutes[w1], m2 = app->currentSettings().study.weekMinutes[w2];
        QVERIFY(app->set("subjectsPerDay", 2));
        QVERIFY(app->set("weakFocuses", 1));
        QVERIFY(app->set("minutes" + QString::number(w1), m1 + 120));
        QVERIFY(app->set("minutes" + QString::number(w2), std::max(0, m2 - 90)));
        show("today, right after the change", today);

        turn(1);
        auto [a1, b1] = show("next day, more time", one);
        QVERIFY(a1.focuses > b1.focuses);
        QVERIFY(holds(a1, 2, 1));
        turn(1);
        auto [a2, b2] = show("day after, less time", two);
        QVERIFY(m2 < 90 || a2.focuses < b2.focuses);
        QVERIFY(holds(a2, 2, 1));

        // And back up: more subjects, more focuses for a hard one.
        QVERIFY(app->set("subjectsPerDay", 4));
        QVERIFY(app->set("weakFocuses", 3));
        turn(1);
        auto [a3, b3] = show("after raising them", today.addDays(3));
        QVERIFY(holds(a3, 4, 3));
        Q_UNUSED(b3);
    }

    // The pace of new topics comes from the days studied, not four weeks
    // when there have been fewer, and only after a week of them.
    void thePaceFollowsTheDaysStudied() {
        withPlan();
        QVERIFY(logIt(firstOpen("theory")["task"].toInt()));
        auto pace = [&] { return app->progress()["syllabus"].toMap()["pace"].toString(); };
        QVERIFY(pace().startsWith("After a week of study"));
        clock->jumpTo(Monday.addDays(6));
        app->dayMayHaveTurned();
        // One topic begun in seven days: one a week, not a quarter.
        QVERIFY2(pace().startsWith("At 1 new topics a week"), qPrintable(pace()));
    }

    // Not a check: with OMASTUDY_PROJECT_DB, does every task of every day on
    // a copy of that database, at OMASTUDY_PROJECT_SUBJECTS subjects a day,
    // and says when the last topic is first seen.
    void projectTheSyllabus() {
        const QString given = qEnvironmentVariable("OMASTUDY_PROJECT_DB");
        if (given.isEmpty())
            QSKIP("OMASTUDY_PROJECT_DB not set");
        app.reset();
        QFile::remove(dir->path() + "/omastudy.db");
        QVERIFY(QFile::copy(given, dir->path() + "/omastudy.db"));
        QDateTime at(QDate::currentDate(), QTime(10, 0));
        clock->jumpTo(at);
        start();
        const int subjects = qEnvironmentVariableIntValue("OMASTUDY_PROJECT_SUBJECTS");
        if (subjects > 0 && subjects != app->currentSettings().study.subjectsPerDay)
            QVERIFY(app->set("subjectsPerDay", subjects));
        // A profile, as name or close:months.
        if (const QString profile = qEnvironmentVariable("OMASTUDY_PROJECT_PROFILE"); !profile.isEmpty())
            QVERIFY(app->setProfile(profile.section(':', 0, 0), profile.section(':', 1).toInt()));
        // Any setting, as key=value,key=value (minutes0..6 for Monday..Sunday).
        for (const QString &pair : qEnvironmentVariable("OMASTUDY_PROJECT_SET").split(',', Qt::SkipEmptyParts)) {
            const QString key = pair.section('=', 0, 0).trimmed(), value = pair.section('=', 1).trimmed();
            if (app->settings().value(key).toString() != value)
                QVERIFY2(app->set(key, value), qPrintable("can't set " + pair));
        }
        {
            QStringList now;
            for (const QString &key : {"focus", "subjectsPerDay", "weakFocuses", "reviewPercent", "hardTheory", "practice", "recallPercent", "baseMinutes"})
                now << key + "=" + app->settings().value(key).toString();
            QStringList week;
            for (int d = 0; d < 7; ++d)
                week << app->settings().value("minutes" + QString::number(d)).toString() + ":" + app->settings().value("kind" + QString::number(d)).toString();
            qInfo("settings: %s | week %s", qPrintable(now.join(' ')), qPrintable(week.join(' ')));
            QStringList ruler;
            for (const QVariant &one : app->cycle()["segments"].toList())
                ruler << one.toMap()["state"].toString() + ":" + one.toMap()["done"].toString() + "/" + one.toMap()["focuses"].toString();
            if (const int topic = qEnvironmentVariableIntValue("OMASTUDY_PROJECT_TOPIC"))
                for (const QVariant &one : app->topicQuestionHistory(topic)["totals"].toList())
                    qInfo("questions: %s %s %s %s", qPrintable(one.toMap()["name"].toString()), qPrintable(one.toMap()["done"].toString()),
                          qPrintable(one.toMap()["right"].toString()), qPrintable(one.toMap()["wrong"].toString()));
            qInfo("cycle: %s, %s | %s", qPrintable(app->cycle()["title"].toString()), qPrintable(app->cycle()["count"].toString()), qPrintable(ruler.join(' ')));
        }
        const QString unseen = "SELECT COUNT(*) FROM topics t JOIN plan_subjects ps ON ps.subject_id = t.subject_id "
                               "WHERE t.id NOT IN (SELECT topic_id FROM sessions WHERE topic_id IS NOT NULL)";
        int focuses = 0;
        const Row cost = app->database()->row("SELECT AVG(theory_budget_min) AS t, AVG(practice_budget_min) AS p, COUNT(*) AS n FROM topic_memory");
        qInfo("cost of a topic: theory %.0f min, practice %.0f min (%d topics)", cost["t"].toDouble(), cost["p"].toDouble(), cost["n"].toInt());
        const QString from = at.date().toString(Qt::ISODate);
        const QString out = qEnvironmentVariable("OMASTUDY_PROJECT_OUT");
        auto keep = qScopeGuard([&] { if (!out.isEmpty()) { QFile::remove(out); QFile::copy(dir->path() + "/omastudy.db", out); } });
        Q_UNUSED(from);
        for (int day = 0; day < 1000; ++day) {
            for (int guard = 0; guard < 40; ++guard) {
                const QVariantMap row = firstOpen();
                if (row.isEmpty())
                    break;
                const int task = row["task"].toInt();
                const bool mock = app->database()->value("SELECT kind FROM tasks WHERE id = ?", {task}) == "mock";
                focuses += row["focuses"].toInt();
                if (!logIt(task, 7, 3, 3) && !mock)
                    app->database()->run("UPDATE tasks SET status = 'skipped', closed_at = 1 WHERE id = ?", {task});
            }
            const int left = app->database()->value(unseen).toInt();
            if (day % 28 == 27 || left == 0) {
                QStringList kinds;
                const QString since = at.date().addDays(-27).toString(Qt::ISODate);
                for (const Row &r : app->database()->rows("SELECT kind, reason_code AS why, SUM(MAX(planned_focus_count, kind = 'review')) AS n FROM tasks WHERE planned_on >= ? AND status = 'done' GROUP BY kind, why ORDER BY n DESC", {since}))
                    kinds << QString("%1/%2 %3").arg(r["kind"].toString(), r["why"].toString()).arg(r["n"].toInt());
                qInfo("%s: %d never seen | done in 4 weeks: %s", qPrintable(at.date().toString(Qt::ISODate)), left, qPrintable(kinds.join(", ")));
            }
            if (left == 0 || day + 1 == (qEnvironmentVariableIsSet("OMASTUDY_PROJECT_DAYS") ? qEnvironmentVariableIntValue("OMASTUDY_PROJECT_DAYS") : 730))
                break;
            at = at.addDays(1);
            clock->jumpTo(at);
            app->dayMayHaveTurned();
        }
        // The summary: how long, how deep, and how well kept.
        Database *db = app->database();
        const QString today = at.date().toString(Qt::ISODate);
        const Row deep = db->row("SELECT AVG(th) AS th, AVG(q) AS q FROM (SELECT topic_id, SUM(CASE WHEN kind IN ('theory','lesson') THEN focus_secs END) / 60.0 AS th, "
                                 "SUM(CASE WHEN kind = 'questions' THEN focus_secs END) / 60.0 AS q FROM sessions WHERE topic_id IS NOT NULL GROUP BY topic_id)");
        QStringList kinds;
        for (const Row &r : db->rows("SELECT kind, reason_code AS why, SUM(MAX(planned_focus_count, kind = 'review')) AS n FROM tasks WHERE status = 'done' AND planned_on >= ? GROUP BY kind, why ORDER BY n DESC", {QDate::currentDate().toString(Qt::ISODate)}))
            kinds << QString("%1/%2 %3").arg(r["kind"].toString(), r["why"].toString()).arg(r["n"].toInt());
        double sumR = 0, minR = 1;
        int seen = 0, weakR = 0, overdue = 0;
        for (const Row &r : db->rows("SELECT stability, last_reviewed_on, due_on FROM topic_memory WHERE stability IS NOT NULL")) {
            const int days = QDate::fromString(r["last_reviewed_on"].toString(), Qt::ISODate).daysTo(at.date());
            const double rr = planner::retrievability(days, r["stability"].toDouble());
            sumR += rr; minR = std::min(minR, rr); ++seen; weakR += rr < .8;
            overdue += !r["due_on"].isNull() && r["due_on"].toString() < at.date().addDays(-2).toString(Qt::ISODate);
        }
        const Row stab = db->row("SELECT AVG(stability) AS s FROM topic_memory WHERE stability IS NOT NULL");
        const int reviewsDone = db->value("SELECT COUNT(*) FROM sessions WHERE kind = 'review' AND study_on >= ?", {QDate::currentDate().toString(Qt::ISODate)}).toInt();
        qInfo("RESULT end %s after %lld days | never seen %d | per topic: theory %.0f min, questions %.0f min | in review %d topics, "
              "mean recall now %.3f, min %.3f, under .8: %d, overdue >2d: %d, mean stability %.1f d | reviews done %d | focuses done %d | by kind: %s",
              qPrintable(today), QDate::currentDate().daysTo(at.date()), db->value(unseen).toInt(), deep["th"].toDouble(), deep["q"].toDouble(), seen,
              seen ? sumR / seen : 0., minR, weakR, overdue, stab["s"].toDouble(), reviewsDone, focuses, qPrintable(kinds.join(", ")));
    }

    // The last task of the day ends its break saying so, and nothing nudges
    // for a next focus that isn't planned.
    void theLastTaskEndsTheDay() {
        withPlan();
        const QVariantMap row = firstOpen();
        QVERIFY(app->startTask(row["task"].toInt()));
        app->database()->run("UPDATE tasks SET status = 'missed', closed_at = 1 WHERE planned_on = ? AND id <> ?", {clock->today().toString(Qt::ISODate), row["task"]});
        QSignalSpy told(app.get(), &Backend::notify);
        emit app->timer()->breakEnded(2, true);
        QCOMPARE(told.size(), 1);
        QVERIFY(told.first()[1].toString().startsWith("Nothing else planned today"));
        emit app->timer()->nudge(false);
        QCOMPARE(told.size(), 1);
        emit app->timer()->nudge(true);  // a pause is still told
        QCOMPARE(told.size(), 2);
    }

    // Each review has its own 15 minutes; as many as fit in a focus go before
    // a break, and logging one leaves the next task free to choose.
    void reviewsRunOnTheirOwn() {
        withPlan();
        QVERIFY(app->set("focus", 30));
        Database *db = app->database();
        const QString today = clock->today().toString(Qt::ISODate);
        QVariantList open;
        for (const Row &r : db->rows("SELECT id FROM tasks WHERE planned_on = ? AND status = 'planned' ORDER BY position", {today}))
            open << r["id"];
        QVERIFY(open.size() >= 4);
        db->run("UPDATE tasks SET kind = 'review', planned_focus_count = 0, turn_id = NULL WHERE id IN (?, ?)", {open[0], open[1]});
        const int first = open[0].toInt(), second = open[1].toInt(), other = open[3].toInt();
        auto logIt = [&](int task) {
            QVariantMap form = app->logForm(task);
            form["rating"] = 3;
            return app->save(form);
        };
        StudyTimer *timer = app->timer();
        QVERIFY(app->startTask(first));
        QCOMPARE(timer->state().phaseLength, 15 * 60);
        QSignalSpy shared(timer, &StudyTimer::reviewEnded);
        clock->advance(15 * 60);
        timer->poll();
        QCOMPARE(shared.size(), 1);
        QCOMPARE(timer->phaseName(), QString("waiting"));  // no break after half a focus
        QVERIFY(logIt(first));
        QVERIFY(!timer->active());
        // Something else first, then the other review.
        QVERIFY(app->startTask(other));
        QCOMPARE(timer->state().phaseLength, 30 * 60);
        timer->stop();
        QVERIFY(app->startTask(second));
        clock->advance(15 * 60);
        timer->poll();
        QCOMPARE(timer->phaseName(), QString("break"));  // the two make a whole focus
    }

    void fiveMoreMinutesForThisFocusOnly() {
        withPlan();
        const QVariantMap row = firstOpen();
        QVERIFY(app->startTask(row["task"].toInt()));
        StudyTimer *timer = app->timer();
        QVERIFY(timer->extendable());
        QVERIFY(timer->extend(5));
        QVERIFY(timer->extend(5));
        QCOMPARE(timer->addedMin(), 10);
        QVERIFY(timer->extend(-5));
        QCOMPARE(timer->addedMin(), 5);
        QVERIFY(timer->extend(-10));  // never below the usual length
        QCOMPARE(timer->addedMin(), 0);
        QVERIFY(!timer->extend(-5));
        QVERIFY(timer->extend(5));
        clock->advance(25 * 60);
        timer->poll();
        QCOMPARE(timer->phaseName(), QString("focus"));  // the five minutes still run
        clock->advance(5 * 60);
        timer->poll();
        QCOMPARE(timer->phaseName(), QString("break"));
        // Right after it ends, the same focus may go on a little longer.
        QVERIFY(timer->extend(5));
        QCOMPARE(timer->phaseName(), QString("focus"));
        QCOMPARE(timer->addedMin(), 10);
        clock->advance(5 * 60);
        timer->poll();
        QCOMPARE(timer->phaseName(), QString("break"));
        QCOMPARE(app->logForm(row["task"].toInt())["minutes"].toInt(), 35);
        // The next focus is the usual length again.
        clock->advance(10 * 60);
        timer->poll();
        timer->toggle();
        QCOMPARE(timer->phaseName(), QString("focus"));
        QCOMPARE(timer->addedMin(), 0);
    }
    // An exam read question by question: each topic keeps its own answers,
    // what has no topic stays with the subject, and questions of subjects
    // outside the plan are only counted.
    void aMockByTopic() {
        withPlan();
        const QVariantList all = app->mockSubjectsAll();
        QVERIFY(!all.isEmpty());
        const QVariantMap subject = all.first().toMap();
        const int topic = subject["topics"].toList().first().toMap()["topic"].toInt();
        QVariantMap exam = app->mockForm(0);
        QVariantMap one = subject;
        one["correct"] = 4;
        one["wrong"] = 2;
        one["blank"] = 1;
        one["byTopic"] = QVariantList{QVariantMap{{"topic", topic}, {"correct", 3}, {"wrong", 2}, {"blank", 0}, {"board", "FGV"}}, QVariantMap{{"topic", 999999}, {"correct", 1}}};
        exam["results"] = QVariantList{one};
        exam["outside"] = 3;
        exam["minutes"] = 60;
        QVERIFY(app->saveMock(exam));
        Database *db = app->database();
        const int mock = db->value("SELECT MAX(id) FROM mock_exams").toInt();
        QCOMPARE(db->value("SELECT outside_count FROM mock_exams WHERE id = ?", {mock}).toInt(), 3);
        QCOMPARE(db->value("SELECT question_count FROM mock_exams WHERE id = ?", {mock}).toInt(), 7);
        const Row mine = db->row("SELECT correct_count AS c, wrong_count AS w FROM question_results WHERE mock_exam_id = ? AND topic_id = ?", {mock, topic});
        QCOMPARE(mine["c"].toInt(), 3);
        QCOMPARE(mine["w"].toInt(), 2);
        const Row rest = db->row("SELECT correct_count AS c, blank_count AS b FROM question_results WHERE mock_exam_id = ? AND topic_id IS NULL", {mock});
        QCOMPARE(rest["c"].toInt(), 1);
        QCOMPARE(rest["b"].toInt(), 1);
        QCOMPARE(db->value("SELECT COUNT(*) FROM question_results WHERE mock_exam_id = ?", {mock}).toInt(), 2);
        QCOMPARE(db->value("SELECT board FROM question_results WHERE mock_exam_id = ? AND topic_id = ?", {mock, topic}).toString(), QString("FGV"));
        const QVariantList boards = app->progress()["boards"].toList();
        QCOMPARE(boards.size(), 1);
        QCOMPARE(boards.first().toMap()["name"].toString(), QString("FGV"));
    }

    void extraQuestionsAreTheTopicsPractice() {
        withPlan();
        const int task = firstOpen()["task"].toInt();
        const int topic = app->logForm(task)["topic"].toInt();
        const int tasks = count("SELECT COUNT(*) FROM tasks"), open = count("SELECT COUNT(*) FROM tasks WHERE status = 'planned'");
        const QString turns = app->database()->value("SELECT group_concat(id || ':' || done_count || status) FROM cycle_turns").toString();
        QVariantMap form = app->logFormForExtra(topic);
        QVERIFY(form["extra"].toBool());
        QCOMPARE(form["kind"].toString(), QString("questions"));
        QVERIFY(!app->save(form));  // no questions, nothing to log
        form["correct"] = 14;
        form["wrong"] = 6;
        form["newErrors"] = 6;
        QVERIFY(!app->ratingFor(form)["needed"].toBool());  // the theory isn't over
        QVERIFY(app->save(form));  // no time: it is optional
        QCOMPARE(count("SELECT COUNT(*) FROM tasks"), tasks);
        QCOMPARE(count("SELECT COUNT(*) FROM tasks WHERE status = 'planned'"), open);
        QCOMPARE(app->database()->value("SELECT group_concat(id || ':' || done_count || status) FROM cycle_turns").toString(), turns);
        QCOMPARE(count("SELECT COUNT(*) FROM sessions WHERE is_extra = 1 AND task_id IS NULL"), 1);
        QCOMPARE(count("SELECT COUNT(*) FROM reviews"), 0);
        QCOMPARE(app->topicBank(topic)["errors"].toInt(), 6);
        QCOMPARE(app->studiedToday().size(), 1);

        // On a topic's first pass they are its practice: 3 minutes a question
        // with no time given (20 above), the time given otherwise; and they
        // count in the hours apart from the plan's.
        QCOMPARE(count("SELECT COALESCE(practice_done_min, 0) FROM topic_memory WHERE topic_id = " + QString::number(topic)), 60);
        QVariantMap more = app->logFormForExtra(topic);
        more["correct"] = 10;
        more["minutes"] = 40;
        QVERIFY(app->save(more));
        QCOMPARE(count("SELECT COALESCE(practice_done_min, 0) FROM topic_memory WHERE topic_id = " + QString::number(topic)), 100);
        const QVariantList weeks = app->progress()["weeks"].toList();
        QCOMPARE(weeks.last().toMap()["extra"].toInt(), 40);
        QCOMPARE(weeks.last().toMap()["done"].toInt(), 0);
        const int session = count("SELECT MAX(id) FROM sessions");
        QVERIFY(app->logFormForSession(session)["extra"].toBool());
        QCOMPARE(app->logFormForSession(session)["minutes"].toInt(), 40);
    }
    void loggingFinishesTheTaskAndItsTurn() {
        withPlan();
        const QVariantMap row = firstOpen();
        QVERIFY(app->startTask(row["task"].toInt()));
        QVERIFY(!app->startTask(row["task"].toInt()));
        clock->advance(25 * 60);
        app->timer()->poll();
        QCOMPARE(app->timer()->phaseName(), QString("break"));
        clock->advance(10 * 60);
        app->timer()->poll();
        QCOMPARE(app->timer()->phaseName(), QString("waiting"));
        const QVariantMap form = app->logForm(row["task"].toInt());
        QCOMPARE(form["minutes"].toInt(), 25);
        QVERIFY(app->save(form));
        QVERIFY(!app->timer()->active());
        QCOMPARE(count("SELECT focus_secs FROM sessions"), 1500);
        QCOMPARE(count("SELECT COUNT(*) FROM cycle_turns WHERE status = 'done'"), 1);
        QCOMPARE(app->today()["doneMinutes"].toInt(), 25);
        sane();
        app->undo();
        QCOMPARE(count("SELECT COUNT(*) FROM sessions"), 0);
        QCOMPARE(count("SELECT COUNT(*) FROM cycle_turns WHERE status = 'done'"), 0);
        app->redo();
        QCOMPARE(count("SELECT COUNT(*) FROM sessions"), 1);
        QVERIFY(app->removeSession(count("SELECT id FROM sessions")));
        QCOMPARE(count("SELECT COUNT(*) FROM cycle_turns WHERE status = 'done'"), 0);
        QCOMPARE(firstOpen()["task"], row["task"]);
        sane();
    }

    // Several turns on one topic in a day: the box decides what the rest are.
    void theRestOfTheDayFollowsTheTheory() {
        withPlan();
        auto again = [&] {
            for (const Row &row : app->database()->rows("SELECT topic_id, COUNT(*) AS n FROM tasks WHERE status = 'planned' AND kind = 'theory' GROUP BY topic_id ORDER BY n DESC"))
                return row["n"].toInt() > 1 ? row["topic_id"].toInt() : 0;
            return 0;
        };
        const int topic = again();
        QVERIFY(topic > 0);
        const QString of = QString(" FROM tasks WHERE status = 'planned' AND topic_id = %1").arg(topic);
        const int before = count("SELECT COUNT(*)" + of);
        QVariantMap form = app->logForm(count("SELECT MIN(id)" + of));
        form["theoryDone"] = false;
        QVERIFY(app->save(form));
        QCOMPARE(count("SELECT COUNT(*)" + of + " AND kind = 'theory'"), before - 1);
        app->undo();
        form["theoryDone"] = true;
        QVERIFY(app->save(form));
        QCOMPARE(count("SELECT COUNT(*)" + of + " AND kind = 'questions'"), before - 1);
        // Taking it back brings the theory back.
        form = app->logFormForSession(count("SELECT id FROM sessions"));
        form["theoryDone"] = false;
        QVERIFY(app->save(form));
        QCOMPARE(count("SELECT COUNT(*)" + of + " AND kind = 'theory'"), before - 1);
        sane();
    }

    void aCrashBringsTheSessionBackPaused() {
        withPlan();
        const int task = firstOpen()["task"].toInt();
        app->startTask(task);
        clock->advance(600);
        app->timer()->pause();
        app.reset();
        start();
        QVERIFY(app->timer()->active());
        QVERIFY(app->timer()->paused());
        QCOMPARE(app->timer()->taskId(), task);
        QCOMPARE(app->timer()->focusSecs(), 600);
        QCOMPARE(app->sessionTask()["task"].toInt(), task);
    }

    void postponeSkipAndSwap() {
        withPlan();
        QVariantMap row = firstOpen();
        const int turn = count(QString("SELECT turn_id FROM tasks WHERE id = %1").arg(row["task"].toInt()));
        QVERIFY(app->postpone(row["task"].toInt()));
        QCOMPARE(count("SELECT id FROM cycle_turns WHERE status = 'waiting' ORDER BY position LIMIT 1"), turn);
        sane();
        row = firstOpen();
        QVERIFY(app->skip(row["task"].toInt()));
        QCOMPARE(count("SELECT COUNT(*) FROM cycle_turns WHERE status = 'skipped'"), 1);
        sane();
        QVERIFY(app->studyMore());
        row = firstOpen();
        const QVariantList options = app->swapOptions(row["task"].toInt());
        if (!options.isEmpty())
            QVERIFY(app->swap(row["task"].toInt(), options[0].toMap()["turn"].toInt()));
        sane();
        while (app->canUndo())
            app->undo();
        QCOMPARE(count("SELECT COUNT(*) FROM plans"), 0);
        QCOMPARE(count("SELECT COUNT(*) FROM tasks"), 0);
    }

    void hoursOfTodayCutAndBringTasks() {
        withPlan();
        QVERIFY(app->setDayMinutes("2026-12-21", 60));
        QCOMPARE(app->today()["planned"].toInt(), 2);
        sane();
        QVERIFY(app->setDayMinutes("2026-12-21", 300));
        QCOMPARE(app->today()["planned"].toInt(), 9);
        QVERIFY(app->setDayMinutes("2026-12-21", -1));
        QCOMPARE(app->today()["planned"].toInt(), 8);
        QVERIFY(app->setDayMinutes("2026-12-22", 0));
        QCOMPARE(app->dayRows()->at(1)["count"].toString(), QString("day off, adjusted"));
        sane();
    }

    void pinnedTurnsKeepTheirDay() {
        withPlan();
        int turn = 0;
        for (const QVariantMap &row : app->queueRows()->rows())
            if (row["row"] == "turn" && !row["today"].toBool() && !row["day"].toString().isEmpty())
                turn = row["turn"].toInt();
        QVERIFY(turn);
        QVERIFY(app->pin(turn, 0));
        QVERIFY(app->pin(turn, 1));
        const int row = app->queueRows()->indexOf("turn" + QString::number(turn));
        QVERIFY(app->queueRows()->at(row)["pinned"].toBool());
        QCOMPARE(count("SELECT COUNT(*) FROM tasks WHERE is_pinned = 1"), 1);
        const QDate day = QDate::fromString(app->database()->value("SELECT planned_on FROM tasks WHERE is_pinned = 1").toString(), Qt::ISODate);
        sane();
        clock->jumpTo(QDateTime(day, QTime(8, 0)));
        app->dayMayHaveTurned();
        QCOMPARE(count(QString("SELECT COUNT(*) FROM tasks WHERE is_pinned = 1 AND turn_id = %1 AND planned_on = '%2'").arg(turn).arg(day.toString(Qt::ISODate))), 1);
        QVERIFY(app->todayRows()->at(0)["pinned"].toBool());
        sane();
    }

    void theTrailIsShortUntilAsked() {
        withPlan();
        QCOMPARE(app->trailRows()->count(), 3);
        app->setTrailFar(true);
        QCOMPARE(app->trailRows()->count(), 7);
        app->setTrailFar(false);
        app->openTrailDay(app->trailRows()->at(0)["date"].toString());
        QVERIFY(app->trailRows()->count() > 4);
        int turn = 0;
        for (const QVariantMap &row : app->trailRows()->rows())
            turn = turn ? turn : qMax(0, row["turn"].toInt());
        // Moved past the days on show, it stays in sight.
        for (int i = 0; i < 4; ++i)
            QVERIFY(app->pin(turn, 1));
        QVERIFY(app->trailFar());
        const QVariantMap moved = app->trailRows()->at(app->trailRows()->indexOf("turn" + QString::number(turn)));
        QCOMPARE(moved["date"].toString(), Monday.date().addDays(5).toString(Qt::ISODate));
        sane();
    }

    // Profiles are presets: a switch sets the values, starts a new cycle and
    // plans the rest of today again, keeping what is done and every review.
    // An achievement shows once, when earned; those of before the first ask don't.
    // The questions of a topic, newest first, each with the totals up to it.
    void aTopicKeepsItsQuestions() {
        withPlan();
        Database *db = app->database();
        // Two loggings of the same topic, whatever tasks they were.
        int topic = 0, logged = 0;
        for (int round = 0; round < 40 && logged < 2; ++round) {
            const int task = firstOpen()["task"].toInt();
            if (!task)
                break;
            const int here = db->value("SELECT topic_id FROM tasks WHERE id = ?", {task}).toInt();
            const bool mine = !topic || here == topic;
            if (!logIt(task, mine ? (logged ? 10 : 20) : 1, mine ? 5 : 1))
                break;
            if (mine && db->value("SELECT COUNT(*) FROM question_results WHERE topic_id = ?", {here}).toInt() > logged) {
                topic = here;
                ++logged;
            }
            clock->jumpTo(clock->now().addDays(1));
            app->dayMayHaveTurned();
        }
        QVERIFY(topic);
        QCOMPARE(logged, 2);
        const QVariantMap history = app->topicQuestionHistory(topic);
        QCOMPARE(history["done"].toInt(), 40);
        QCOMPARE(history["right"].toInt(), 30);
        const QVariantList rows = history["rows"].toList();
        QCOMPARE(rows.size(), 2);
        QCOMPARE(rows[0].toMap()["newRight"].toInt(), 10);  // the newest first
        QCOMPARE(rows[1].toMap()["newDone"].toInt(), 25);
        const QVariantList totals = history["totals"].toList();
        QCOMPARE(totals.size(), 3);  // new, the notebook's, all
        QCOMPARE(totals[0].toMap()["done"].toInt(), 40);
        QCOMPARE(totals[1].toMap()["done"].toInt(), 0);
        QCOMPARE(totals[2].toMap()["done"].toInt(), 40);
        // Redone ones, with the wrong again: apart from the new ones.
        Database *data = app->database();
        const int last = data->value("SELECT session_id FROM question_results WHERE topic_id = ? ORDER BY id DESC LIMIT 1", {topic}).toInt();
        data->run("UPDATE sessions SET redone = 4, redone_wrong = 1 WHERE id = ?", {last});
        const QVariantList split = app->topicQuestionHistory(topic)["totals"].toList();
        QCOMPARE(split[0].toMap()["done"].toInt(), 36);
        QCOMPARE(split[0].toMap()["right"].toInt(), 27);
        QCOMPARE(split[1].toMap()["done"].toInt(), 4);
        QCOMPARE(split[1].toMap()["wrong"].toInt(), 1);
        QCOMPARE(split[2].toMap()["done"].toInt(), 40);
        data->run("UPDATE sessions SET redone_wrong = NULL WHERE id = ?", {last});
        QVERIFY(app->topicQuestionHistory(topic)["totals"].toList()[0].toMap()["right"].isNull());  // unknown split
    }

    // A cycle rebuilt for a changed setting keeps its lap number.
    void aRebuildIsNotALap() {
        withPlan();
        QCOMPARE(app->cycle()["title"].toString(), QString("Cycle 1"));
        QVERIFY(logIt(firstOpen()["task"].toInt()));
        const int done = app->cycle()["done"].toInt();
        QVERIFY(done > 0);
        QVERIFY(app->setProfile("long"));
        QVERIFY(app->setProfile("balanced"));
        QVERIFY(app->database()->value("SELECT MAX(number) FROM cycles").toInt() >= 2);
        QCOMPARE(app->cycle()["title"].toString(), QString("Cycle 1"));
        QCOMPARE(app->cycle()["number"].toInt(), 1);
        QCOMPARE(app->cycle()["done"].toInt(), done);  // what was done stays in the lap
    }

    // Levels changed again and again within a lap: it keeps its size, the
    // new priorities sharing what is left, and no subject goes below none.
    void aLapKeepsItsSizeThroughChanges() {
        withPlan();
        const int size = app->cycle()["total"].toInt();
        QVERIFY(logIt(firstOpen()["task"].toInt()));
        QVERIFY(logIt(firstOpen()["task"].toInt()));
        const int done = app->cycle()["done"].toInt();
        QVERIFY(done >= 2);
        const int subject = app->database()->value("SELECT id FROM plan_subjects ORDER BY position LIMIT 1").toInt();
        for (int i = 0; i < 4; ++i) {
            app->setVisiting(true);
            QVERIFY(app->changeSubjectLevel(subject, i % 2 ? -1 : 1));
            app->setVisiting(false);
        }
        QVERIFY(app->database()->value("SELECT COUNT(*) FROM cycles WHERE reason_code = 'level_changed'").toInt() >= 1);
        QCOMPARE(app->cycle()["number"].toInt(), 1);
        QCOMPARE(app->cycle()["done"].toInt(), done);
        QVERIFY2(app->cycle()["total"].toInt() <= size + 2, qPrintable(QString("%1 > %2").arg(app->cycle()["total"].toInt()).arg(size)));
        QCOMPARE(app->database()->value("SELECT COUNT(*) FROM cycle_turns WHERE focus_count < 1").toInt(), 0);
    }

    void anAchievementShowsOnce() {
        withPlan();
        QVERIFY(app->newAchievements().isEmpty());
        QVERIFY(logIt(firstOpen()["task"].toInt()));
        const QVariantList fresh = app->newAchievements();
        QVERIFY(!fresh.isEmpty());
        QVERIFY(fresh.first().toMap()["earned"].toBool());
        QVERIFY(app->newAchievements().isEmpty());
    }

    void aProfileIsAPreset() {
        withPlan();
        Database *db = app->database();
        QVERIFY(logIt(firstOpen()["task"].toInt()));
        const QString memory = db->value("SELECT group_concat(topic_id || ':' || COALESCE(due_on, '') || ':' || COALESCE(stability, ''), ' ') FROM topic_memory").toString();
        const int done = count("SELECT COUNT(*) FROM tasks WHERE status = 'done'");
        const int cycles = count("SELECT COUNT(*) FROM cycles");
        QVERIFY(app->setProfile("long"));
        QCOMPARE(app->settings()["hardTheory"].toInt(), 100);
        QCOMPARE(app->settings()["subjectsPerDay"].toInt(), 3);
        QCOMPARE(app->settings()["reviewPercent"].toInt(), 40);
        QCOMPARE(app->settings()["profileNow"].toString(), QString("long"));
        QCOMPARE(count("SELECT COUNT(*) FROM cycles"), cycles + 1);
        QCOMPARE(count("SELECT COUNT(*) FROM tasks WHERE status = 'done'"), done);
        QCOMPARE(db->value("SELECT group_concat(topic_id || ':' || COALESCE(due_on, '') || ':' || COALESCE(stability, ''), ' ') FROM topic_memory").toString(), memory);
        QVERIFY(!firstOpen().isEmpty());  // today still has a plan
        QVERIFY(app->plan()["horizon"].isNull());

        // A value changed by hand makes it custom; picking a preset keeps it.
        QVERIFY(app->set("hardTheory", 120));
        QCOMPARE(app->settings()["profileNow"].toString(), QString("custom"));
        QVERIFY(app->setProfile("balanced"));
        QCOMPARE(app->settings()["hardTheory"].toInt(), 85);
        QCOMPARE(app->settings()["subjectsPerDay"].toInt(), 5);
        QVERIFY(app->setProfile("custom"));
        QCOMPARE(app->settings()["hardTheory"].toInt(), 120);
        QCOMPARE(app->settings()["subjectsPerDay"].toInt(), 3);
        QCOMPARE(app->settings()["profileNow"].toString(), QString("custom"));
        QVERIFY(!app->setProfile("nonsense"));

        // The task on the clock survives a switch.
        const int running = firstOpen()["task"].toInt();
        QVERIFY(app->startTask(running));
        QVERIFY(app->setProfile("close", 3));
        QCOMPARE(app->database()->value("SELECT status FROM tasks WHERE id = ?", {running}).toString(), QString("planned"));
        QCOMPARE(app->timer()->taskId(), running);
    }

    // Close in months: never under a month nor over 36, from the plan's start
    // when later; an exam date takes over and gives it back when removed.
    void aHorizonHasBounds() {
        withPlan();
        const QDate today = clock->today();
        auto horizon = [&] { return app->plan()["horizon"].toMap(); };
        QVERIFY(app->setProfile("close", 0));
        QCOMPARE(horizon()["date"].toString(), today.addMonths(1).toString(Qt::ISODate));
        QVERIFY(app->setProfile("close", -5));
        QCOMPARE(horizon()["date"].toString(), today.addMonths(1).toString(Qt::ISODate));
        QVERIFY(app->setProfile("close", 500));
        QCOMPARE(horizon()["date"].toString(), today.addMonths(36).toString(Qt::ISODate));
        QCOMPARE(horizon()["state"].toString(), QString("fits"));
        QVERIFY(app->setProfile("close", 1));
        auto inForce = [&] { const QString st = horizon()["state"].toString(); return st == "fits" || st == "short"; };
        QVERIFY(inForce());
        QCOMPARE(app->settings()["profileNow"].toString(), QString("close"));

        // No exam features: no phase, no notice snapshot.
        Database *db = app->database();
        QVERIFY(db->value("SELECT exam_on FROM plans WHERE id = ?", {app->plan()["id"]}).isNull());
        QVERIFY(db->value("SELECT exam_known_on FROM plans WHERE id = ?", {app->plan()["id"]}).isNull());

        // The notice out, with no date: both stand, nothing of the exam starts.
        QVariantMap values{{"name", "BACEN"}, {"options", 5}, {"start", app->plan()["start"]}, {"exam", ""}, {"notice", true}};
        QVERIFY(app->updatePlan(values));
        QVERIFY(app->plan()["notice"].toBool());
        QVERIFY(inForce());
        QVERIFY(db->value("SELECT exam_known_on FROM plans WHERE id = ?", {app->plan()["id"]}).isNull());
        QVERIFY(db->value("SELECT notice_summary FROM plans WHERE id = ?", {app->plan()["id"]}).isNull());

        // A date: it counts; removed, the horizon is back.
        values["exam"] = today.addMonths(8).toString(Qt::ISODate);
        QVERIFY(app->updatePlan(values));
        QCOMPARE(horizon()["state"].toString(), QString("exam"));
        QVERIFY(!db->value("SELECT exam_known_on FROM plans WHERE id = ?", {app->plan()["id"]}).isNull());
        values["exam"] = "";
        QVERIFY(app->updatePlan(values));
        QVERIFY(inForce());
        QVERIFY(app->plan()["notice"].toBool());  // the notice untouched

        // Passed: as if there were none.
        clock->jumpTo(clock->now().addMonths(2));
        app->dayMayHaveTurned();
        QCOMPARE(horizon()["state"].toString(), QString("passed"));

        // Another profile drops it.
        QVERIFY(app->setProfile("balanced"));
        QVERIFY(app->plan()["horizon"].isNull());
    }

    // A plan that starts later counts its months from its start.
    void aHorizonFromALaterStart() {
        const QDate start = clock->today().addDays(20);
        QVERIFY(app->createPlan("Later", 5, start.toString(Qt::ISODate), {}) > 0);
        QVERIFY(app->setProfile("close", 2));
        QCOMPARE(app->plan()["horizon"].toMap()["date"].toString(), start.addMonths(2).toString(Qt::ISODate));
    }

    void aPlanKnowsItsNotice() {
        withPlan();
        QCOMPARE(app->plan()["notice"].toBool(), false);
        QVariantMap values{{"name", "BACEN"}, {"options", 5}, {"start", "2026-12-21"}, {"exam", ""}, {"notice", true}};
        QVERIFY(app->updatePlan(values));
        QCOMPARE(app->plan()["notice"].toBool(), true);
        QVERIFY(app->createPlan("Other", 2, {}, "2027-06-01", true) > 0);
        QCOMPARE(app->plan()["notice"].toBool(), true);
    }

    void comingBackAfterAWeek() {
        withPlan();
        QVERIFY(logIt(firstOpen()["task"].toInt()));
        clock->jumpTo(Monday.addDays(7));
        app->dayMayHaveTurned();
        QCOMPARE(app->notice()["code"].toString(), QString("back"));
        QCOMPARE(count("SELECT COUNT(*) FROM study_days"), 7);
        QCOMPARE(count("SELECT COUNT(*) FROM tasks WHERE status = 'planned' AND planned_on < '2026-12-28'"), 0);
        QVERIFY(app->today()["planned"].toInt() > 0);
        QCOMPARE(app->progress()["streakDays"].toInt(), 0);
        QVERIFY(!app->canUndo());
        sane();
    }

    void midnightIsStillToday() {
        withPlan();
        const int task = firstOpen()["task"].toInt();
        clock->jumpTo(QDateTime(QDate(2026, 12, 22), QTime(3, 50)));
        app->dayMayHaveTurned();
        QCOMPARE(app->today()["date"].toString(), QString("2026-12-21"));
        app->startTask(task);
        clock->advance(15 * 60);  // 04:05, the focus is still going
        app->dayMayHaveTurned();
        QCOMPARE(app->today()["date"].toString(), QString("2026-12-21") );
        clock->advance(10 * 60);
        app->timer()->poll();
        QCOMPARE(app->today()["date"].toString(), QString("2026-12-22"));
        QVERIFY(!app->timer()->active());
        QCOMPARE(count("SELECT focus_secs FROM sessions WHERE study_on = '2026-12-21'"), 1500);
        sane();
    }

    void changingALevelStartsAnotherCycle() {
        withPlan();
        const int today = app->todayRows()->count();
        app->setVisiting(true);
        const int subject = app->subjectRows()->at(0)["subject"].toInt();
        QVERIFY(app->changeSubjectLevel(subject, 1));
        QVERIFY(app->changeSubjectLevel(subject, 1));
        QCOMPARE(app->cycle()["number"].toInt(), 1);
        app->setVisiting(false);
        // Rebuilt, but the same lap.
        QCOMPARE(count("SELECT MAX(number) FROM cycles"), 2);
        QCOMPARE(app->cycle()["number"].toInt(), 1);
        QCOMPARE(app->todayRows()->count(), today);
        sane();
        app->undo();  // the whole visit at once
        QCOMPARE(app->subjectRows()->at(0)["level"].toInt(), 0);
        QCOMPARE(count("SELECT MAX(number) FROM cycles"), 1);
        sane();
    }

    void thePlanFollowsItsCalibration() {
        withPlan();
        auto subjects = [&] {
            QSet<QString> found;
            for (const Row &row : app->database()->rows("SELECT DISTINCT t.subject_id AS s FROM tasks k JOIN topics t ON t.id = k.topic_id WHERE k.kind <> 'review'"))
                found << row["s"].toString();
            return found.size();
        };
        const int before = subjects();
        QVERIFY(!app->set("subjectsPerDay", 1));
        QVERIFY(app->set("subjectsPerDay", 2));
        QVERIFY(app->set("weakFocuses", 4));
        QCOMPARE(subjects(), before);  // today is left alone until asked
        QVERIFY(app->replanToday());
        QCOMPARE(subjects(), 2);
        app->resetPlanning();
        QCOMPARE(app->settings()["subjectsPerDay"].toInt(), 4);
        QVERIFY(app->replanToday());
        QCOMPARE(subjects(), before);
        sane();
    }

    void prerequisitesCannotLoop() {
        withPlan();
        const int a = app->topicRows()->at(0)["topic"].toInt(), b = app->topicRows()->at(1)["topic"].toInt();
        QVERIFY(app->editTopic(a, "A", "normal", {b}));
        QVERIFY(!app->editTopic(b, "B", "normal", {a}));
        QVERIFY(!app->editTopic(b, "a", "normal", {}));
    }

    void restoringABackup() {
        withPlan();
        clock->jumpTo(Monday.addDays(1));
        app.reset();
        start();  // the day's copy is made on opening
        const QVariantList copies = app->backups();
        QCOMPARE(copies.size(), 1);
        QVERIFY(app->removePlan(app->plan()["id"].toInt()));
        QVERIFY(!app->hasPlan());
        QVERIFY(app->restoreBackup(copies[0].toMap()["name"].toString()));
        QVERIFY(app->hasPlan());
        sane();
    }

    void remindersKnowWhenToBeQuiet() {
        QCOMPARE(app->reminderText(), QString());
        withPlan();
        // No streak to lose yet: it says the day has had no study.
        QVERIFY(app->reminderText().contains("haven't studied today"));
        QVERIFY(app->reminderText().contains("8 focuses"));
        logIt(firstOpen()["task"].toInt());
        QCOMPARE(app->reminderText(), QString());
        clock->jumpTo(Monday.addDays(1));
        app->dayMayHaveTurned();
        QVERIFY(app->reminderText().contains("1 day"));
    }

    // Two months of a tidy student: everything done, every day.
    void aWholeCourse() {
        withPlan("2027-03-15");
        for (int day = 0; day <= 84; ++day) {
            clock->jumpTo(Monday.addDays(day));
            app->dayMayHaveTurned();
            int guard = 0;
            for (QVariantMap row = firstOpen(); !row.isEmpty(); row = firstOpen()) {
                QVERIFY2(logIt(row["task"].toInt()), qPrintable(row["title"].toString()));
                QVERIFY(++guard < 60);
            }
            if (day % 14 == 0)
                sane();
        }
        sane();
        QCOMPARE(app->today()["kind"].toString(), QString("exam"));
        QVERIFY(app->progress()["streakDays"].toInt() > 60);
        QCOMPARE(count("SELECT COUNT(*) FROM topic_memory WHERE stability IS NOT NULL"), 15);
    }

    // Anything, in any order: nothing may break, and undo goes all the way back.
    void aCarelessUser() {
        withPlan();
        QRandomGenerator dice(20261221);
        auto any = [&](const QList<QVariantMap> &rows, const QString &key) {
            return rows.isEmpty() ? 0 : rows[dice.bounded(int(rows.size()))][key].toInt();
        };
        for (int i = 0; i < 600; ++i) {
            const int task = any(app->todayRows()->rows(), "task"), turn = any(app->queueRows()->rows(), "turn"),
                      subject = any(app->subjectRows()->rows(), "subject"), topic = any(app->topicRows()->rows(), "topic");
            switch (dice.bounded(22)) {
            case 0: app->postpone(task); break;
            case 1: app->skip(task); break;
            case 2: case 3: case 4: if (task) logIt(task, dice.bounded(12), dice.bounded(6), 1 + dice.bounded(4)); break;
            case 5: { const QVariantList o = app->swapOptions(task); if (!o.isEmpty()) app->swap(task, o.last().toMap()["turn"].toInt()); break; }
            case 6: app->studyMore(); break;
            case 7: app->replanToday(); break;
            case 8: app->setDayMinutes(Store::iso(planner::Day(clock->today().addDays(dice.bounded(3)).toJulianDay())), dice.bounded(5) * 75 - 1); break;
            case 9: case 10: app->pin(turn, dice.bounded(3) - 1); break;
            case 11: app->undo(); break;
            case 12: app->redo(); break;
            case 13: app->setVisiting(true); app->changeSubjectLevel(subject, dice.bounded(2) ? 1 : -1); app->changeTopicLevel(topic, 1); app->setVisiting(false); break;
            case 14: app->startTask(task); break;
            case 15: clock->advance(dice.bounded(3000)); app->timer()->poll(); app->space(task); break;
            case 16: app->discardSession(); break;
            case 17: clock->jumpTo(clock->now().addDays(1 + dice.bounded(3))); app->dayMayHaveTurned(); break;
            case 18: app->setVisiting(true); if (app->topicRows()->count() > 1 && dice.bounded(3) == 0) app->removeTopic(topic); else app->addItem(subject, QString("Assunto %1").arg(i), "long", false); app->setVisiting(false); break;
            case 19: app->removeSession(count("SELECT id FROM sessions ORDER BY id DESC LIMIT 1")); break;
            case 20: { const QVariantMap f = app->logFormForTopic(topic); if (topic) { QVariantMap g = f; g["rating"] = 2; app->save(g); } break; }
            case 21: app->selectSubject(subject); break;
            }
            sane();
            if (QTest::currentTestFailed())
                return;
        }
        app->discardSession();
        while (app->canUndo())
            app->undo();
        sane();
    }
};

QTEST_GUILESS_MAIN(BackendTests)
#include "backend_tests.moc"
