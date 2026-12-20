#include <QRandomGenerator>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QtTest>

#include "backend.h"
#include "reminders.h"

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

using namespace planner;

class DaysTests : public QObject {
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
    int ints(const QString &s) const { return count(s); }
    QString text(const QString &q) const { return app->database()->value(q).toString(); }
    void dump(const char *what) const {
        qInfo() << "==" << what << "open" << app->today()["date"].toString() << app->today()["kind"].toString() << app->today()["message"].toString() << "planned" << app->today()["planned"].toInt() << "left" << app->today()["left"].toInt() << "streak" << app->progress()["streakDays"].toInt() << "notice" << app->notice()["text"].toString();
        for (const QVariantMap &r : app->todayRows()->rows()) qInfo() << "   " << r["row"].toString() << r["kind"].toString() << r["title"].toString() << r["focuses"].toInt() << (r["done"].toBool() ? "done" : "");
    }
    void go(const QDateTime &t) { clock->jumpTo(t); app->dayMayHaveTurned(); }
    void doAll() { int g = 0; for (auto r = firstOpen(); !r.isEmpty() && g++ < 60; r = firstOpen()) QVERIFY(logIt(r["task"].toInt())); }
    void one(const QString &text, const QString &exam = {}) { QVERIFY(app->createPlan("P", 5, {}, exam) > 0); app->setVisiting(true); QVERIFY(app->paste(text, {})); app->setVisiting(false); }
    // What must hold after anything the user does.
    void sane() const {
        QCOMPARE(app->database()->value("PRAGMA integrity_check").toString(), QString("ok"));
        QCOMPARE(app->database()->rows("PRAGMA foreign_key_check").size(), 0);
        QCOMPARE(count("SELECT COUNT(*) FROM plans WHERE is_active = 1") <= 1, true);
        QCOMPARE(count("SELECT COUNT(*) FROM cycle_turns WHERE done_count > focus_count OR done_count < 0"), 0);
        QVERIFY2(app->notice()["code"] != "error", qPrintable(app->notice()["text"].toString()));
    }

private slots:
    void init() {
        dir = std::make_unique<QTemporaryDir>();
        clock = std::make_unique<FixedClock>(Monday);
        start();
    }
    void cleanup() { app.reset(); }


    // C1: free timer crossing 04:00
    void freeTimerHoldsTheDay() {
        withPlan(); app->set("pomodoro", false);
        const int task = firstOpen()["task"].toInt();
        clock->jumpTo(QDateTime(QDate(2026,12,22), QTime(3,50))); app->dayMayHaveTurned();
        app->startTask(task); clock->advance(15*60); app->dayMayHaveTurned();   // the 04:00 timer
        QVERIFY(app->save(app->logForm(task)));
        clock->advance(8*3600); app->timer()->poll();
        dump("12:05 of the 22nd");
        QCOMPARE(app->today()["date"].toString(), QString("2026-12-22"));
    }
    void pauseAfterFourHoldsTheDay() {
        withPlan(); const int task = firstOpen()["task"].toInt();
        clock->jumpTo(QDateTime(QDate(2026,12,22), QTime(3,50))); app->dayMayHaveTurned();
        app->startTask(task); clock->advance(15*60); app->dayMayHaveTurned();
        app->timer()->pause(); app->dayMayHaveTurned();  // 30 s later
        QCOMPARE(app->today()["date"].toString(), QString("2026-12-22"));
    }
    void nextFocusAfterHeldDay() {  // logged early after 04:00, then next task
        withPlan(); int task = firstOpen()["task"].toInt();
        clock->jumpTo(QDateTime(QDate(2026,12,22), QTime(3,50))); app->dayMayHaveTurned();
        app->startTask(task); clock->advance(15*60); app->dayMayHaveTurned();
        QVERIFY(app->save(app->logForm(task)));
        task = firstOpen()["task"].toInt();
        QVERIFY(app->startTask(task)); clock->advance(25*60); app->timer()->poll();
        dump("after second focus"); qInfo() << "status" << text(QString("SELECT status FROM tasks WHERE id=%1").arg(task)) << app->timer()->active();
        const QVariantMap f = app->logForm(task); qInfo() << f;
        app->save(f);
        qInfo() << "status" << text(QString("SELECT status FROM tasks WHERE id=%1").arg(task)) << "date" << text("SELECT study_on FROM sessions ORDER BY id DESC") << "turn" << text(QString("SELECT status||done_count FROM cycle_turns WHERE id=(SELECT turn_id FROM tasks WHERE id=%1)").arg(task));
        QCOMPARE(text(QString("SELECT status FROM tasks WHERE id=%1").arg(task)), QString("done"));
    }
    // Z: form open over the turn
    void formOpenOverTheTurn() {
        withPlan(); const int task = firstOpen()["task"].toInt();
        clock->jumpTo(QDateTime(QDate(2026,12,22), QTime(3,30))); app->dayMayHaveTurned();
        app->startTask(task); clock->advance(20*60);
        const QVariantMap form = app->logForm(task); app->setLogging(true); app->timer()->pause();
        clock->advance(15*60); app->dayMayHaveTurned();
        qInfo() << "save" << app->save(form) << "sessions" << count("SELECT COUNT(*) FROM sessions") << "secs" << count("SELECT SUM(focus_secs) FROM sessions") << text(QString("SELECT status FROM tasks WHERE id=%1").arg(task));
        QCOMPARE(count("SELECT SUM(focus_secs) FROM sessions"), 1200);
        app->setLogging(false);
        QCOMPARE(app->today()["date"].toString(), QString("2026-12-22"));
        QCOMPARE(text(QString("SELECT status FROM tasks WHERE id=%1").arg(task)), QString("done"));
    }
    // B: clock back
    void clockGoesBack() {
        withPlan(); const int before = app->today()["planned"].toInt();
        go(Monday.addDays(1)); go(Monday); dump("back");
        QCOMPARE(app->today()["planned"].toInt(), before);
    }
    void clockBackAcrossTurn() {
        withPlan(); logIt(firstOpen()["task"].toInt());
        go(QDateTime(QDate(2026,12,22), QTime(4,10))); go(QDateTime(QDate(2026,12,22), QTime(3,10))); dump("back one hour");
        go(QDateTime(QDate(2026,12,22), QTime(4,0))); dump("again"); sane();
        QCOMPARE(app->today()["planned"].toInt(), 8);
    }
    // G
    void removingTheoryKeepsItDone() {
        withPlan(); const int t = app->topicRows()->at(0)["topic"].toInt();
        QVariantMap f = app->logFormForTopic(t); f["minutes"] = 100; f["theoryDone"] = true; QVERIFY(app->save(f));
        QVERIFY(app->removeSession(count("SELECT id FROM sessions")));
        qInfo() << app->topicView(t)["status"] << app->topicView(t)["ahead"] << app->logFormForTopic(t)["kind"];
        QCOMPARE(app->topicView(t)["status"].toString(), QString("not seen"));
    }
    // H
    void manualReviewLeavesTheTask() {
        withPlan(); doAll(); int guard=0;
        while (count("SELECT COUNT(*) FROM tasks WHERE kind='review' AND status='planned'") == 0 && guard++ < 20) { doAll(); go(clock->now().addDays(1)); }
        const int topic = count("SELECT topic_id FROM tasks WHERE kind='review' AND status='planned'");
        QVariantMap f = app->logFormForTopic(topic); QCOMPARE(f["kind"].toString(), QString("review")); f["rating"]=3; QVERIFY(app->save(f));
        dump("after manual review");
        QCOMPARE(count(QString("SELECT COUNT(*) FROM tasks WHERE kind='review' AND status='planned' AND topic_id=%1").arg(topic)), 0);
    }
    void manualTheoryLeavesTheTask() {
        withPlan(); const int task = firstOpen()["task"].toInt(), topic = firstOpen()["topic"].toInt();
        QVariantMap f = app->logFormForTopic(topic); f["minutes"]=25; const int p=app->today()["planned"].toInt(); QVERIFY(app->save(f));
        qInfo() << "planned" << p << "->" << app->today()["planned"].toInt() << text(QString("SELECT status FROM tasks WHERE id=%1").arg(task)) << "turns done" << count("SELECT COUNT(*) FROM cycle_turns WHERE status='done'");
    }
    // L
    void hoursToZeroAndBack() {
        withPlan(); int guard=0;
        while (count("SELECT COUNT(*) FROM tasks WHERE kind='review' AND status='planned'") == 0 && guard++ < 20) { doAll(); go(clock->now().addDays(1)); }
        const QString d = app->today()["date"].toString(); dump("before"); const int r = count("SELECT COUNT(*) FROM tasks WHERE kind='review' AND status='planned'");
        app->setDayMinutes(d, 0); app->setDayMinutes(d, -1); dump("after");
        QCOMPARE(count("SELECT COUNT(*) FROM tasks WHERE kind='review' AND status='planned'"), r);
    }
    void lightDayHours() {
        withPlan(); int g=0;
        while (g++ < 40 && !(clock->today().dayOfWeek()==7 && count("SELECT COUNT(*) FROM tasks WHERE kind='review' AND status='planned'")>0)) { if (clock->today().dayOfWeek()!=6) doAll(); go(clock->now().addDays(1)); }
        dump("sunday"); qInfo() << "reminder evening" << app->reminderText(true);
        const QString d = app->today()["date"].toString(); app->setDayMinutes(d, 0); app->setDayMinutes(d, 120); dump("sunday again");
        QVERIFY(app->today()["planned"].toInt() > 0);
    }
    // M
    void eveHours() {
        withPlan("2027-01-20"); 
        for (QDate d = Monday.date(); d < QDate(2027,1,19); d = d.addDays(1)) { doAll(); go(QDateTime(d.addDays(1), QTime(19,0))); }
        dump("eve"); app->setDayMinutes("2027-01-19", 270); dump("eve after H 4h30");
        int content = count("SELECT COUNT(*) FROM tasks WHERE planned_on='2027-01-19' AND kind<>'review' AND status='planned'");
        go(QDateTime(QDate(2027,1,20), QTime(9,0))); dump("exam day"); app->setDayMinutes("2027-01-20", 120); dump("exam day after H"); qInfo() << "studyMore on exam day" << app->studyMore(); dump("exam");
        go(QDateTime(QDate(2027,1,21), QTime(9,0))); dump("day after exam");
        QVariantMap v{{"name","x"},{"options",5},{"start","2026-12-21"},{"exam",""}}; QVERIFY(app->updatePlan(v)); dump("date removed"); sane();
        QCOMPARE(content, 0);
    }
    // DD
    void replanKeepsPinned() {
        withPlan(); int turn=0;
        for (const QVariantMap &row : app->queueRows()->rows()) if (row["row"]=="turn" && !row["today"].toBool() && !row["day"].toString().isEmpty()) turn=row["turn"].toInt();
        QVERIFY(app->pin(turn,0)); const QDate day=QDate::fromString(text("SELECT planned_on FROM tasks WHERE is_pinned=1"),Qt::ISODate);
        go(QDateTime(day,QTime(8,0))); dump("pinned day"); QCOMPARE(count("SELECT COUNT(*) FROM tasks WHERE is_pinned=1"),1);
        QVERIFY(app->replanToday()); dump("replanned"); qInfo() << "in today" << count(QString("SELECT COUNT(*) FROM tasks WHERE status='planned' AND turn_id=%1").arg(turn));
        QCOMPARE(count("SELECT COUNT(*) FROM tasks WHERE is_pinned=1"),1);
    }
    // HH
    void restoredWaitingNeedsTwoSpaces() {
        withPlan(); const int task=firstOpen()["task"].toInt(); app->startTask(task);
        clock->advance(25*60); app->timer()->poll(); clock->advance(5*60); app->timer()->poll(); clock->advance(900); app->timer()->poll();
        QCOMPARE(app->timer()->phaseName(), QString("waiting")); app->shutdown(); app.reset(); start();
        qInfo() << app->timer()->phaseName() << app->timer()->paused(); app->space(0);
        qInfo() << app->timer()->phaseName() << app->timer()->paused();
        QCOMPARE(app->timer()->phaseName(), QString("focus"));
    }
    // CC
    void reminderHiddenByEvening() {
        QTemporaryDir d; Settings s; s.weekStart[0]=QTime(22,0); s.evening=QTime(21,0); s.notifyStudy=s.notifyEvening=true;
        Reminders r(d.path(), d.filePath("state"), "x", [](const QStringList&){});
        withPlan(); clock->jumpTo(QDateTime(Monday.date(),QTime(21,0)));
        qInfo() << "21:00" << r.due(s, clock->now()) << app->reminderText(true);
        clock->jumpTo(QDateTime(Monday.date(),QTime(22,0)));
        const auto k = r.due(s, clock->now()); qInfo() << "22:00" << k << app->reminderText(k==Reminders::Evening) << "vs" << app->reminderText(false);
        QCOMPARE(k, Reminders::Evening);
        QCOMPARE(r.due(s, clock->now(), false), Reminders::Study);  // what main asks when the evening has nothing to say
    }
    void reminderAfterMidnightStart() {
        Settings s; for (auto &t : s.weekStart) t=QTime(19,0); s.weekStart[0]=QTime(1,0); s.notifyStudy=true; s.notifyEvening=false;
        qInfo().noquote() << Reminders::timerText(s);
        QVERIFY(Reminders::timerText(s).contains("OnCalendar=Tue *-*-* 01:00:00"));
    }
    // Q
    void essayOnlyPrerequisiteBlocks() {
        one("# A\na1\na2\n# B\nb1\n"); const int a1=count("SELECT id FROM topics WHERE name='a1'"), b1=count("SELECT id FROM topics WHERE name='b1'");
        app->setVisiting(true); QVERIFY(app->editTopic(a1,"a1","normal",{b1})); app->setVisiting(false);
        app->database()->run("UPDATE plan_subjects SET scope='essay' WHERE label='B'"); app->refresh();
        bool opened=false; for (int i=0;i<40;++i){ doAll(); go(clock->now().addDays(1)); }
        opened = count(QString("SELECT COUNT(*) FROM sessions WHERE topic_id=%1").arg(a1))>0; 
        QVERIFY(opened);
    }
    // days not studied
    void notStudying() {
        for (int days : {2, 4, 22, 150}) {
            cleanup(); init(); withPlan(); doAll(); go(Monday.addDays(1)); doAll(); qInfo() << "streak before" << app->progress()["streakDays"];
            QStringList order; for (auto &r : app->queueRows()->rows()) if (r["row"]=="turn") order << r["turn"].toString();
            go(Monday.addDays(1+days)); dump(qPrintable(QString("back after %1 missed").arg(days-1))); sane();
            QStringList after; for (auto &r : app->queueRows()->rows()) if (r["row"]=="turn") after << r["turn"].toString();
            QStringList a=order, b=after.mid(0,order.size()); a.sort(); b.sort(); qInfo() << "queue kept" << (a==b) << "cycle" << app->cycle()["number"] << "due" << count("SELECT COUNT(*) FROM topic_memory WHERE due_on<=(SELECT json_extract(value,'$') FROM app_state WHERE key='openedOn')");
        }
    }
    void partialDayAndNight() {
        withPlan(); const int first=firstOpen()["task"].toInt(); logIt(first);
        const QString left=text("SELECT group_concat(turn_id) FROM tasks WHERE status='planned'");
        go(Monday.addDays(1).addSecs(4*3600)); dump("next night"); qInfo() << left << text("SELECT group_concat(turn_id) FROM tasks WHERE status='planned'"); sane();
    }
    void pauseAtTheTurn() {
        for (int mode : {0,1,2}) { cleanup(); init(); withPlan(); const int task=firstOpen()["task"].toInt(); go(QDateTime(QDate(2026,12,22),QTime(3,20))); app->startTask(task);
            if (mode==0) { clock->advance(600); app->timer()->pause(); } else { clock->advance(1500); app->timer()->poll(); if (mode==2) { clock->advance(301); app->timer()->poll(); } }
            const QString ph=app->timer()->phaseName(); go(QDateTime(QDate(2026,12,22),QTime(4,0,1)));
            qInfo() << mode << ph << app->timer()->active() << app->today()["date"] << text("SELECT study_on||' '||focus_secs FROM sessions") << app->notice()["text"]; sane(); }
    }
    // streak: short & off
    void hoursBelowDone() {
        withPlan(); logIt(firstOpen()["task"].toInt()); app->setDayMinutes("2026-12-21", 0); dump("H 0 after one"); sane(); go(Monday.addDays(1)); qInfo() << app->progress()["streakDays"];
    }
    // exam near
    void examDates() {
        for (int n : {0,1,2,3,5,10,20,30,60,3000}) { cleanup(); init(); QElapsedTimer t; t.start(); withPlan(Monday.date().addDays(n).toString(Qt::ISODate)); dump(qPrintable(QString("exam in %1").arg(n))); qInfo() << "  fit" << app->plan()["examFit"].toString() << app->plan()["examTitle"].toString() << app->plan()["examFinal"].toString() << app->plan()["coverage"].toString() << t.elapsed() << "ms"; sane();
            for (int i=0;i<qMin(n+2,12);++i) { doAll(); go(Monday.addDays(i+1)); qInfo() << "    d" << i+1 << app->today()["kind"].toString() << app->today()["planned"].toInt() << app->plan()["examTitle"].toString(); } }
    }
    void examAddedMidway() {
        withPlan(); for (int i=1;i<=3;++i){ doAll(); go(Monday.addDays(i)); }
        app->database()->run("UPDATE plans SET start_on='2026-06-01'"); app->refresh();
        QVariantMap v{{"name","x"},{"options",5},{"start","2026-06-01"},{"exam","2027-01-12"}}; QVERIFY(app->updatePlan(v)); dump("exam in 19 days, started in June"); qInfo()<<app->plan();
        for (int i=4;i<=24;++i){ doAll(); go(Monday.addDays(i)); qInfo() << i << app->today()["kind"].toString() << app->today()["planned"].toInt() << app->today()["message"].toString() << count("SELECT COUNT(*) FROM topic_memory"); }
        v["exam"]=""; QVERIFY(app->updatePlan(v)); dump("removed"); sane();
    }
    void examAddedForTomorrowKeepsTheory() {
        withPlan(); QVariantMap v{{"name","x"},{"options",5},{"start","2026-12-21"},{"exam","2026-12-22"}}; QVERIFY(app->updatePlan(v)); dump("exam tomorrow"); 
        v["exam"]="2026-12-21"; QVERIFY(app->updatePlan(v)); dump("exam today"); v["exam"]=""; QVERIFY(app->updatePlan(v)); dump("none"); sane();
    }
    void startInTheFuture() {
        withPlan(); logIt(firstOpen()["task"].toInt());
        QVariantMap v{{"name","x"},{"options",5},{"start","2026-12-25"},{"exam",""}}; QVERIFY(app->updatePlan(v)); dump("start moved to 25th"); qInfo()<<"more"<<app->studyMore(); app->setDayMinutes("2026-12-21",600); dump("H");
        go(Monday.addDays(1)); dump("22"); app->setDayMinutes("2026-12-22",600); dump("22 H"); qInfo()<<"more"<<app->studyMore(); go(Monday.addDays(4)); dump("25"); sane();
    }
    void startFutureStreak() {
        withPlan(); doAll(); go(Monday.addDays(1)); doAll(); go(Monday.addDays(2));
        QVariantMap v{{"name","x"},{"options",5},{"start","2026-12-28"},{"exam",""}}; QVERIFY(app->updatePlan(v)); dump("moved"); go(Monday.addDays(3)); dump("next day");
        QCOMPARE(app->progress()["streakDays"].toInt(), 2);
    }
    void smallPlans() {
        for (const char *s : {"# A\na1\n", "# A\na1\na2\na3\na4\na5\na6\na7\na8\na9\n"}) for (int level : {0,3,5}) { cleanup(); init(); QVERIFY(app->createPlan("P",5,{},{})>0); app->setVisiting(true); app->paste(s,{}); const int sub=app->subjectRows()->at(0)["subject"].toInt(); for(int i=0;i<level;++i) app->changeSubjectLevel(sub,1); app->setVisiting(false); dump(qPrintable(QString("%1 level %2").arg(QString(s).size()).arg(level)));
            int more=0; doAll(); while (more<30 && app->studyMore()) { ++more; doAll(); } qInfo() << "study more" << more << app->today()["message"].toString(); sane();
            for (int i=1;i<10;++i) { go(Monday.addDays(i)); qInfo() << "  d" << i << app->today()["planned"].toInt() << app->today()["message"].toString(); doAll(); sane(); } }
    }
    void studyMoreWithoutDoing() {
        one("# A\na1\na2\na3\na4\na5\na6\na7\na8\na9\n"); int n=0; while(n<40 && app->studyMore()) ++n; qInfo() << "added" << n; dump("all"); sane();
        doAll(); qInfo() << "then" << app->studyMore();
    }
    void postponeEverything() {
        withPlan(); while(!firstOpen().isEmpty()) QVERIFY(app->postpone(firstOpen()["task"].toInt())); dump("postponed"); qInfo()<<"replan"<<app->replanToday(); dump("replanned"); int n=0; while(n<60&&app->studyMore()) ++n; qInfo()<<"more"<<n; sane(); go(Monday.addDays(1)); dump("tomorrow"); sane();
    }
    void skipEverything() {
        withPlan(); int n=0; while(!firstOpen().isEmpty()) { app->skip(firstOpen()["task"].toInt()); if (firstOpen().isEmpty() && n++<10) app->studyMore(); } dump("skipped"); qInfo()<<app->cycle()["number"]<<"sessions"<<count("SELECT COUNT(*) FROM sessions"); sane(); go(Monday.addDays(1)); dump("tomorrow"); qInfo()<<"streak";
    }
    void extremes() {
        const QList<QList<QPair<QString,QVariant>>> sets{{{"subjectsPerDay",6},{"weakFocuses",1},{"reviewPercent",20},{"hardTheory",25},{"practice",25},{"recallPercent",95}},{{"subjectsPerDay",2},{"weakFocuses",4},{"reviewPercent",60},{"hardTheory",300},{"practice",150},{"recallPercent",80}},{{"focus",15}},{{"focus",60}},{{"focus",60},{"minutes0",45},{"minutes1",45},{"minutes2",45}},{{"minutes0",960},{"minutes1",960}}};
        for (const auto &set : sets) { cleanup(); init(); for (auto &p : set) QVERIFY2(app->set(p.first,p.second), qPrintable(p.first)); withPlan(); dump(qPrintable(set[0].first+set[0].second.toString()));
            for (int i=1;i<40;++i){ doAll(); go(Monday.addDays(i)); sane(); if(i%10==0) { dump("d"); } } }
    }
    void registerMany() {
        withPlan(); const int t=app->topicRows()->at(0)["topic"].toInt(); QVariantMap f=app->logFormForTopic(t); for (int m : {0,1,960,961,999}) { f["minutes"]=m; qInfo()<<m<<app->save(f); }
        QVariantMap q=app->logFormForTopic(t); q["kind"]="questions"; q["correct"]=999; q["wrong"]=999; q["blank"]=999; q["rating"]=3; qInfo()<<"many"<<app->save(q)<<app->save(q)<<app->topicView(t); sane();
        q["date"]="2026-12-30"; qInfo()<<"future"<<app->save(q); q["date"]="2026-11-01"; q["rating"]=2; qInfo()<<"old"<<app->save(q); sane(); while(count("SELECT COUNT(*) FROM sessions")) QVERIFY(app->removeSession(count("SELECT id FROM sessions"))); sane(); qInfo()<<app->topicView(t);
    }
    void undoWithSession() {
        withPlan(); const int a=firstOpen()["task"].toInt(); logIt(a); const int b=firstOpen()["task"].toInt(); app->startTask(b); clock->advance(600); app->undo(); qInfo()<<app->timer()->active()<<app->timer()->focusSecs(); app->undo(); app->undo(); qInfo()<<app->timer()->active()<<app->hasPlan(); sane();
    }
    void keysStayUnique() {
        withPlan(); const int s=app->subjectRows()->at(0)["subject"].toInt(); app->setVisiting(true); app->changeSubjectLevel(s,1);app->changeSubjectLevel(s,1); app->setVisiting(false); app->setTrailFar(true);
        for(int i=1;i<40;++i){ if(i%5) doAll(); go(Monday.addDays(i)); for(int k=1;k<8;++k){ app->openTrailDay(clock->today().addDays(k).toString(Qt::ISODate)); QSet<QString> seen; for(auto&r:app->trailRows()->rows()){ QVERIFY2(!seen.contains(r["key"].toString()), qPrintable(QString::number(i)+r["key"].toString())); seen<<r["key"].toString(); } } }
    }
    void careful30MinDays() {
        for(int i=0;i<7;++i) app->set("minutes"+QString::number(i),30);
        withPlan(); for(int i=1;i<=90;++i){ doAll(); go(Monday.addDays(i)); if(i%15==0) qInfo()<<i<<"seen"<<count("SELECT COUNT(*) FROM topic_memory")<<"in review"<<count("SELECT COUNT(*) FROM topic_memory WHERE stability IS NOT NULL"); }
    }
    void speed() {
        QString big; for(int s=0;s<12;++s){ big+=QString("# S%1\n").arg(s); for(int t=0;t<12;++t) big+=QString("topic %1 %2\n").arg(s).arg(t);} one(big,"2028-06-01"); QElapsedTimer t; t.start(); app->refresh(); qInfo()<<"reload ms with exam 500+ days"<<t.elapsed(); 
        QVariantMap v{{"name","x"},{"options",5},{"start","2026-12-21"},{"exam",""}}; app->updatePlan(v); t.restart(); app->refresh(); qInfo()<<"no date"<<t.elapsed();
    }

    // --- round 2
    void r2clockBackReplan() {
        withPlan(); go(Monday.addDays(1)); go(Monday); app->replanToday(); dump("back, replanned"); qInfo()<<"more"<<app->studyMore()<<"hours"<<app->setDayMinutes("2026-12-21",300); dump("back, more");
        QVERIFY(app->today()["planned"].toInt()>=8);
    }
    void r2essayPrereq() {
        one("# A\na1\na2\n# B\nb1\n"); const int a1=count("SELECT id FROM topics WHERE name='a1'"), b1=count("SELECT id FROM topics WHERE name='b1'");
        app->setVisiting(true); QVERIFY(app->editTopic(a1,"a1","normal",{b1})); app->setVisiting(false);
        app->database()->run("UPDATE plan_subjects SET scope='essay' WHERE label='B'"); app->refresh(); app->replanToday();
        for (int i=0;i<40;++i){ doAll(); go(clock->now().addDays(1)); }
        qInfo()<<app->topicView(a1)["status"]<<app->topicView(a1)["ahead"]<<app->topicView(b1)["status"];
        QVERIFY(count(QString("SELECT COUNT(*) FROM sessions WHERE topic_id=%1").arg(a1))>0);
    }
    void r2highLevelFirstDay_data() { QTest::addColumn<int>("n"); for(int n:{1,2,3,4,6}) QTest::newRow(qPrintable(QString::number(n)))<<n; }
    void r2highLevelFirstDay() {
        QFETCH(int,n); QString t; for(int s=0;s<n;++s){ t+=QString("# S%1\n").arg(s); for(int k=0;k<12;++k) t+=QString("t%1 %2\n").arg(s).arg(k);} 
        QVERIFY(app->createPlan("P",5,{},{})>0); app->setVisiting(true); app->paste(t,{}); for(int s=0;s<n;++s) for(int i=0;i<5;++i) app->changeSubjectLevel(app->subjectRows()->at(s)["subject"].toInt(),1); app->setVisiting(false);
        qInfo()<<n<<"subjects, level 5: planned"<<app->today()["planned"].toInt()<<"of 8"; QCOMPARE(app->today()["planned"].toInt(),8);
    }
    void r2lightEvening() {
        withPlan(); int g=0; while(g++<40 && !(clock->today().dayOfWeek()==7 && firstOpen("review").size())) { doAll(); go(clock->now().addDays(1)); if(g<14 && clock->today().dayOfWeek()==6) { /* saturday half */ logIt(firstOpen()["task"].toInt()); logIt(firstOpen()["task"].toInt()); go(clock->now().addDays(1)); if(firstOpen("review").size()) break; } }
        dump("light"); const int st=app->progress()["streakDays"].toInt(); const QString said=app->reminderText(true); go(clock->now().addDays(1)); qInfo()<<said<<"streak"<<st<<"->"<<app->progress()["streakDays"].toInt(); QVERIFY(said.isEmpty());
    }
    void r2retroLog() {
        withPlan(); doAll(); go(Monday.addDays(2)); qInfo()<<app->progress()["streakDays"]; QVariantMap f=app->logFormForTopic(app->topicRows()->at(2)["topic"].toInt()); f["date"]="2026-12-22"; f["minutes"]=30; QVERIFY(app->save(f)); qInfo()<<app->progress()["streakDays"]<<"due now"; QCOMPARE(app->progress()["streakDays"].toInt(),2); sane();
    }
    void r2pinnedDayMissed() {
        withPlan(); int turn=0; for (const QVariantMap &row : app->queueRows()->rows()) if (row["row"]=="turn" && !row["today"].toBool() && !row["day"].toString().isEmpty()) turn=row["turn"].toInt();
        QVERIFY(app->pin(turn,0)); go(Monday.addDays(10)); qInfo()<<text(QString("SELECT status||is_pinned FROM tasks WHERE turn_id=%1").arg(turn))<<text(QString("SELECT status FROM cycle_turns WHERE id=%1").arg(turn)); sane();
    }
    void r2alwaysFails() {
        withPlan(); for(int i=1;i<=60;++i){ int g=0; for(auto r=firstOpen(); !r.isEmpty()&&g++<60; r=firstOpen()) QVERIFY(logIt(r["task"].toInt(),0,10,1)); go(Monday.addDays(i)); sane(); } dump("always wrong"); qInfo()<<count("SELECT COUNT(*) FROM topic_memory WHERE stability IS NOT NULL")<<count("SELECT COUNT(*) FROM topic_memory WHERE reinforce_min>0");
    }
    void r2eveNotOpened() {
        withPlan("2027-01-20"); for (QDate d = Monday.date(); d < QDate(2027,1,18); d = d.addDays(1)) { doAll(); go(QDateTime(d.addDays(1), QTime(19,0))); } doAll(); qInfo()<<app->progress()["streakDays"];
        go(QDateTime(QDate(2027,1,20),QTime(7,0))); dump("exam day, eve not opened"); qInfo()<<text("SELECT kind||planned_focus_count FROM study_days WHERE day_on='2027-01-19'");
        QVERIFY(app->progress()["streakDays"].toInt()>0);
    }
    void r2reopenNextDay() {
        withPlan(); app->startTask(firstOpen()["task"].toInt()); clock->advance(700); app->timer()->poll(); app->shutdown(); app.reset(); clock->jumpTo(Monday.addDays(2)); start(); dump("reopened"); qInfo()<<text("SELECT study_on||' '||focus_secs||' plan '||coalesce(plan_id,'null') FROM sessions"); sane();
    }
    void r2giveBack() {  // 1 of 2 focuses done, then a long manual log, removed
        withPlan(); const int s=count("SELECT t.subject_id FROM topics t WHERE t.name='SQL'");
        qInfo()<<text("SELECT group_concat(focus_count||'/'||done_count) FROM cycle_turns"); Q_UNUSED(s)
    }
    void r2undoAfterHeldDay() {
        withPlan(); int task=firstOpen()["task"].toInt(); clock->jumpTo(QDateTime(QDate(2026,12,22),QTime(3,50))); app->dayMayHaveTurned(); app->startTask(task); clock->advance(15*60); app->dayMayHaveTurned(); app->discardSession(); clock->advance(15*3600); dump("19:05 of the 22nd after discarding"); qInfo()<<"reminder"<<app->reminderText(false); QCOMPARE(app->today()["date"].toString(),QString("2026-12-22"));
    }
    void r2reviewHandOverWithoutTime() {
        withPlan(); int g=0; while(g++<40 && count("SELECT COUNT(*) FROM tasks WHERE kind='review' AND status='planned'")<2){ doAll(); go(clock->now().addDays(1)); }
        const int a=firstOpen("review")["task"].toInt(); app->startTask(a); clock->advance(1500); app->timer()->poll(); QVERIFY(logIt(a)); const int b=app->timer()->taskId(); clock->advance(301); app->timer()->poll(); qInfo()<<app->timer()->phaseName()<<"form minutes"<<app->logForm(b)["minutes"];
    }
    void r2visitOverTheTurn() {
        withPlan(); app->setVisiting(true); const int s=app->subjectRows()->at(0)["subject"].toInt(); app->changeSubjectLevel(s,1); go(Monday.addDays(1)); app->changeSubjectLevel(s,1); app->setVisiting(false); dump("visit"); qInfo()<<app->cycle()["number"]; sane(); while(app->canUndo()) app->undo(); sane(); dump("undone");
    }
    void r2outPrereqPlanner() {
        State s; s.start=2461400-2461400%7; s.exam=s.start+5;
        for(int x=0;x<2;++x){ Subject sub{x+1,0,{}}; for(int i=0;i<(x?8:1);++i){ Topic t; t.id=s.topics.size(); t.subject=x; t.weight=x?(i?.05:.001):.6; t.a=t.n*.1; setGoals(t,0,"normal"); sub.topics<<s.topics.size(); s.topics<<t; } s.subjects<<sub; }
        s.topics[0].requires_<<1; newCycle(s,s.start); qInfo()<<"prerequisite depth"<<int(s.depth.value(1))<<"dependent"<<int(s.depth.value(0));
        QCOMPARE(int(s.depth.value(1)),2); QVERIFY(activity(s,s.start,0,{},Phase::Normal).kind!=Activity::None);
    }
    void r2plannerFuzz() {
        QRandomGenerator dice(7); int bad[6]={};
        for(int run=0;run<4000;++run){ State s; s.start=2461400-2461400%7; const Day day=s.start+60+dice.bounded(7); Config &c=s.config; c.focusMin=15+dice.bounded(46); c.subjectsPerDay=2+dice.bounded(5); c.weakFocuses=1+dice.bounded(4); c.reviewPercent=20+dice.bounded(41); c.hardTheoryMin=25+dice.bounded(276); c.practiceMin=25+dice.bounded(126); for(int&m:c.weekMinutes) m=dice.bounded(961);
            if(dice.bounded(2)) s.exam=day+dice.bounded(40);
            const int ns=1+dice.bounded(8);
            for(int x=0;x<ns;++x){ Subject sub{x+1,int(dice.bounded(6)),{}}; const int nt=1+dice.bounded(15); for(int i=0;i<nt;++i){ Topic t; t.id=s.topics.size(); t.subject=x; t.weight=dice.bounded(8)?1.0/ns/nt:0; t.a=t.n*startingMastery(sub.level); setGoals(t,sub.level,"normal",c); if(dice.bounded(2)){ t.memory=Memory{1+dice.bounded(30)*1.,5}; t.reviewedOn=day-1-dice.bounded(50); t.contactOn=t.reviewedOn; t.dueOn=day-30+dice.bounded(40); if(dice.bounded(10)==0){t.reinforceMin=50;t.dueOn=NoDay;} } sub.topics<<s.topics.size(); s.topics<<t; } s.subjects<<sub; }
            bool added; refill(s,day,&added); const auto tasks=buildDay(s,day); int f=0,r=0; QSet<int> subs,rev; for(auto&t:tasks){ if(t.kind==Activity::Review){++r; if(rev.contains(t.topic))++bad[0]; rev<<t.topic;} else { f+=t.focuses; subs<<s.topics[t.topic].subject; if(t.focuses<1)++bad[1]; if(s.topics[t.topic].weight<=0)++bad[5]; } }
            if(f+reviewFocuses(c,r)>capacity(s,day))++bad[2];
            if(subs.size()>c.subjectsPerDay)++bad[3];
            if(phase(s,day)==Phase::Over&&!tasks.isEmpty())++bad[4];
            if(run%40==0) forecast(s,day,60); }
        qInfo()<<"dup reviews,zero focuses,over capacity,too many subjects,after exam,weight0:"<<bad[0]<<bad[1]<<bad[2]<<bad[3]<<bad[4]<<bad[5];
    }
};

QTEST_GUILESS_MAIN(DaysTests)
#include "days_tests.moc"
