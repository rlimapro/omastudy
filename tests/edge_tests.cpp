#include "agent.h"
#include "backups.h"
#include "importer.h"
#include <QElapsedTimer>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QSignalSpy>
#include <QSqlQuery>
#include <QTemporaryDir>
#include <QTest>
#include <QProcess>

namespace {
QString data(const char *name) {
    QFile file(QFINDTESTDATA("data/import") + '/' + name);
    return file.open(QIODevice::ReadOnly) ? QString::fromUtf8(file.readAll()) : QString();
}
struct NoPicker : FilePicker { void openPdf() override {}
    void openFolder(const QString &) override {} };
struct Fake : Agent {
    QJsonObject overview, syllabus;
    QList<Request> asked;
    bool hold = false;
    int turn = 0;
    void cancel() override { ++turn; }
    void ask(const Request &r) override {
        asked << r;
        const int t = ++turn;
        if (hold) return;
        QTimer::singleShot(0, this, [=, this] { if (t == turn) emit answered(r.prompt.startsWith("TAREFA: overview") ? overview : syllabus); });
    }
};
QJsonObject val(const QString &v) { return {{"valor", v}, {"pagina", 1}, {"trecho", ""}}; }
QJsonObject topic(const QString &n) { return {{"nome", n}, {"tamanho", "normal"}}; }
QJsonObject item(const QString &quote, const QStringList &topics) {
    QJsonArray a; for (auto &t : topics) a << topic(t);
    return {{"numero", ""}, {"trecho", quote}, {"pagina", 1}, {"assuntos", a}};
}
QJsonObject subj(const QString &name, const QString &part, const QString &in, const QString &q, const QJsonArray &items) {
    return {{"nome", name}, {"prova_id", part}, {"cobrada_em", in}, {"questoes", val(q)}, {"trecho", name}, {"pagina", 1}, {"itens", items}};
}
QJsonObject part(const QString &id, const QString &kind, const QString &q) {
    return {{"id", id}, {"nome", id}, {"tipo", kind}, {"formato", val("certo_errado")}, {"questoes", val(q)}, {"pontos_por_acerto", val("1")}};
}
QJsonObject answer(const QJsonArray &parts, const QJsonArray &subjects) {
    return {{"situacao", "ok"}, {"cargo", val("Analista")}, {"provas", parts}, {"disciplinas", subjects}};
}
}

class EdgeTests : public QObject {
    Q_OBJECT
    std::unique_ptr<QTemporaryDir> dir;
    FixedClock clock{QDateTime(QDate(2027, 2, 1), QTime(19, 0))};
    std::unique_ptr<Backend> app;
    std::unique_ptr<Fake> agent;
    std::unique_ptr<Importer> importer;
    NoPicker picker;
    void start() {
        importer.reset();
        app = std::make_unique<Backend>(dir->path(), &clock);
        app->open();
        agent = std::make_unique<Fake>();
        agent->overview = QJsonDocument::fromJson(data("overview.json").toUtf8()).object();
        agent->syllabus = QJsonDocument::fromJson(data("syllabus.json").toUtf8()).object();
        importer = std::make_unique<Importer>(app.get(), agent.get(), &picker, dir->path(), &clock);
    }
    void toRole(const QString &text = data("edital.txt")) {
        QVERIFY(importer->openText(text));
        importer->agree();
        QTRY_COMPARE(importer->step(), QString("role"));
    }
    void toDraft(const QString &text = data("edital.txt")) {
        toRole(text);
        importer->update(false);  // another plan, not the same one again
        importer->pickRole("Analista de Sistemas");
        QTRY_COMPARE(importer->step(), QString("draft"));
    }
    void settleAll() { for (int at = importer->nextPending(-1); at >= 0; at = importer->nextPending(-1)) importer->settle(importer->rows()->at(at), true); }
    QVariantMap form(const QString &name = "Plano", const QString &exam = {}) { return {{"name", name}, {"options", 5}, {"start", app->today()["date"].toString().isEmpty() ? "2027-02-01" : "2027-02-01"}, {"exam", exam}, {"notice", false}}; }
    int count(const QString &sql) { return app->database()->value(sql).toInt(); }
    void withPlan(const QString &name = "A") { QVERIFY(app->createPlan(name, 5, {}, {}) > 0); app->setVisiting(true); QVERIFY(app->paste("# Port\nCrase\nVerbo\n# Eng\nTestes\nGit\n# Redes\nDNS\nTCP\n", {})); app->setVisiting(false); }
private slots:
    void init() { dir = std::make_unique<QTemporaryDir>(); start(); }
    void cleanup() { importer.reset(); agent.reset(); app.reset(); }

    void removeOneTopicOfAMultiTopicItem() {
        agent->syllabus = answer({part("P1", "objetiva", "50")}, {subj("Redes", "P1", "objetiva", "50", {item("Docker, Kubernetes", {"Docker", "Kubernetes"})})});
        toDraft(); settleAll();
        QVERIFY(importer->create(form()));
        QCOMPARE(app->topicRows()->count(), 2);
        app->removeTopic(app->topicRows()->at(0)["topic"].toInt());
        QCOMPARE(app->topicRows()->count(), 1);
    }
    void sameSubjectTwiceKeepsQuestions() {
        agent->syllabus = answer({part("P1", "objetiva", "50"), part("P3", "discursiva", "1")},
            {subj("Língua Portuguesa", "P1", "objetiva", "20", {item("Crase", {"Crase"})}), subj("Direito", "P1", "objetiva", "30", {item("Atos", {"Atos"})}),
             subj("Língua portuguesa", "P3", "discursiva", "", {item("Redação", {"Redação"})})});
        toDraft(); settleAll();
        QVERIFY(importer->create(form()));
        qInfo() << app->database()->rows("SELECT label, scope, question_count FROM plan_subjects");
        QCOMPARE(app->subjectRows()->count(), 2);
        QVERIFY(!app->subjectRows()->at(0)["essayOnly"].toBool());
    }
    void mergeEssayIntoObjectiveByRenaming() {
        agent->syllabus = answer({part("P1", "objetiva", "50"), part("P3", "discursiva", "1")},
            {subj("Atualidades", "P3", "discursiva", "", {item("Temas", {"Temas"})}), subj("Direito", "P1", "objetiva", "30", {item("Atos", {"Atos"})})});
        toDraft(); settleAll();
        importer->editSubject(1, "Atualidades", 30);
        qInfo() << importer->rows()->rows();
        QVERIFY(!importer->rows()->at(0)["essayOnly"].toBool());
    }
    void mergeTwoSubjectsSumsQuestions() {
        agent->syllabus = answer({part("P1", "objetiva", "50")},
            {subj("Direito Adm", "P1", "objetiva", "20", {item("Atos", {"Atos"})}), subj("Direito Const", "P1", "objetiva", "30", {item("CF", {"CF"})})});
        toDraft(); settleAll();
        importer->editSubject(1, "Direito Adm", 30);
        QCOMPARE(importer->rows()->at(0)["questions"].toInt(), 50);
    }
    void namesThatStartWithADigitOrDot() {
        agent->syllabus = answer({part("P1", "objetiva", "50")},
            {subj("TI", "P1", "objetiva", "20", {item(".NET Core", {".NET Core"}), item("5S e Kaizen", {"5S e Kaizen"}), item("802.11 (Wi-Fi)", {"802.11 (Wi-Fi)"}), item("3DES", {"3DES"}), item("Git", {"2. Git"})})});
        toDraft(); settleAll();
        QStringList names; for (auto &r : importer->rows()->rows()) if (r["row"] == "topic") names << r["name"].toString();
        // The test's notice holds other text before them, which comes up as left out.
        names.removeIf([](const QString &name) { return name.size() > 40; });
        QCOMPARE(names, (QStringList{".NET Core", "5S e Kaizen", "802.11 (Wi-Fi)", "3DES", "Git"}));
    }
    // A name is the notice's own words; a split that leaves words out, or a
    // name made up, gives way to the whole item.
    void namesAreTheNoticesWords() {
        agent->syllabus = answer({part("P1", "objetiva", "50")},
            {subj("RLM", "P1", "objetiva", "20", {item("Princípios de contagem e probabilidade.", {"Princípios de contagem", "probabilidade"}),
                                                  item("Raciocínio lógico envolvendo problemas aritméticos, geométricos e matriciais.", {"Raciocínio lógico envolvendo problemas aritméticos"}),
                                                  item("Domínio da ortografia oficial.", {"Ortografia"})})});
        toDraft(); settleAll();
        QStringList names; for (auto &r : importer->rows()->rows()) if (r["row"] == "topic") names << r["name"].toString();
        names.removeIf([](const QString &name) { return name.size() > 90; });
        QCOMPARE(names, (QStringList{"Princípios de contagem", "Probabilidade", "Raciocínio lógico envolvendo problemas aritméticos, geométricos e matriciais", "Domínio da ortografia oficial"}));
    }
    void quoteWithoutWords() {
        agent->syllabus = answer({part("P1", "objetiva", "50")}, {subj("TI", "P1", "objetiva", "20", {item("2.1.3", {}), item("Git", {"Git"})})});
        toDraft(); settleAll();
        qInfo() << importer->rows()->rows();
        QVERIFY2(importer->create(form()), qPrintable(app->notice()["text"].toString()));
    }
    void longNamesThatShareTheStart() {
        const QString a = "Lei nº 8.112 de 1990 e suas alterações posteriores regime jurídico dos servidores: provimento", b = "Lei nº 8.112 de 1990 e suas alterações posteriores regime jurídico dos servidores: penalidades";
        agent->syllabus = answer({part("P1", "objetiva", "50")}, {subj("Direito", "P1", "objetiva", "20", {item("a1", {a}), item("b1", {b})})});
        toDraft(); settleAll();
        QCOMPARE(importer->view()["topics"].toString(), QString("2 topics"));
    }
    void partQuestionsAreSplit() {
        agent->syllabus = answer({part("P1", "objetiva", "20"), part("P2", "objetiva", "80")},
            {subj("Port", "P1", "objetiva", "", {item("a1", {"a"})}), subj("RLM", "P1", "objetiva", "", {item("b1", {"b"})}), subj("TI", "P2", "objetiva", "", {item("c1", {"c"})})});
        toDraft(); settleAll();
        QVERIFY(importer->create(form()));
        for (auto &r : app->subjectRows()->rows()) qInfo() << r["name"] << r["weight"];
        QCOMPARE(app->subjectRows()->at(2)["weight"].toString(), QString("80%"));
    }
    void unknownPartId() {
        agent->syllabus = answer({part("P1", "objetiva", "50")}, {subj("TI", "ZZ", "objetiva", "-5", {item("Git", {"Git"})}), subj("", "P1", "objetiva", "3", {item("x", {"x"})}), subj(QString(3000, 'a'), "P1", "x", "99999999999", {})});
        toDraft(); settleAll();
        QVERIFY(importer->create(form()));
        app->setVisiting(false); QVERIFY(app->todayRows()->count() > 0);
    }
    void emptyDraftAndOnlyEssay() {
        agent->syllabus = answer({part("P3", "discursiva", "1")}, {subj("Atual", "P3", "discursiva", "", {item("Temas", {"Temas"})})});
        toDraft(); settleAll();
        QVERIFY(importer->create(form("x", "2027-05-01")));
        app->setVisiting(false); qInfo() << app->today() << app->todayRows()->count(); app->studyMore();
        // now remove all
        toDraft(); importer->remove(importer->rows()->at(0));
        QCOMPARE(importer->rows()->count(), 0);
        qInfo() << "empty create" << importer->create(form("y")) << app->today()["kind"];
        importer->undo();
    }
    void undoTheImportWhileAnotherIsOpen() {
        toDraft(); settleAll();
        QVERIFY(importer->create(form()));
        toRole("outro " + data("edital.txt"));
        app->undo();  // refused, in plain words, until the other one is let go
        QVERIFY(app->hasPlan());
        QVERIFY(app->notice()["code"] != "error");
        importer->discard();
        app->undo();
        QVERIFY(!app->hasPlan());
    }
    void undoThenDiscardThenRedo() {
        toDraft(); settleAll();
        QVERIFY(importer->create(form()));
        app->undo(); QCOMPARE(importer->step(), QString("draft"));
        importer->discard();
        app->redo(); QVERIFY(app->hasPlan()); QCOMPARE(importer->step(), QString("idle"));
    }
    void undoKeepsStaleProposalAfterRedo() {
        toDraft(); settleAll(); QVERIFY(importer->create(form()));
        app->undo(); QCOMPARE(importer->step(), QString("draft")); importer->editSubject(0, "Mudou", 3);
        app->redo(); QCOMPARE(importer->step(), QString("idle")); QVERIFY(app->hasPlan());
    }
    void restoreWhileReading() {
        withPlan(); toRole();
        Backups b(dir->path() + "/backups"); b.makeDaily(*app->database(), QDate(2027, 1, 1));
        const int id = count("SELECT id FROM imports WHERE status='needs_role'");
        importer->discard(); Q_UNUSED(id);
        toRole("novo " + data("edital.txt"));
        agent->hold = true; importer->pickRole("Contador"); QVERIFY(importer->busy());
        qInfo() << "restore allowed" << app->restoreBackup("omastudy-2027-01-01.db");
        qInfo() << importer->step() << app->database()->rows("SELECT id,status,document_id FROM imports");
        emit agent->answered(agent->syllabus);
        qInfo() << importer->step() << app->database()->rows("SELECT id,status,document_id, role_query, proposal IS NULL p FROM imports");
        app->selectSubject(0);
        QCOMPARE(importer->step(), QString("role"));
    }
    void restoreAnotherStateOfTheSameImport() {
        withPlan(); toRole();
        Backups b(dir->path() + "/backups"); b.makeDaily(*app->database(), QDate(2027, 1, 1));
        importer->pickRole("Analista de Sistemas"); QTRY_COMPARE(importer->step(), QString("draft"));
        QVERIFY(app->restoreBackup("omastudy-2027-01-01.db"));
        QCOMPARE(app->database()->value("SELECT status FROM imports").toString(), QString("needs_role"));
        QCOMPARE(importer->step(), QString("role"));
    }
    void removeActivePlanWithOthers() {
        withPlan("A"); withPlan("B");
        QCOMPARE(app->plans().size(), 2);
        QVERIFY(app->removePlan(app->plan()["id"].toInt()));
        QCOMPARE(app->plans().size(), 1);
        QVERIFY(app->hasPlan());
    }
    void failedImportDoesNotRestartTheCycle() {
        withPlan(); const int cycle = app->cycle()["number"].toInt();
        agent->syllabus = answer({part("P1", "objetiva", "50")}, {subj("TI", "P1", "objetiva", "20", {item("2.1.3", {}), item("Git", {"Git"})})});
        toDraft(); settleAll(); app->setVisiting(true);
        const bool made = importer->create(form()); app->setVisiting(false);
        qInfo() << made; if (!made) QCOMPARE(app->cycle()["number"].toInt(), cycle);
    }
    void otherRoleKeepsTheReview() {
        toDraft();
        importer->otherRole();  // the window asks first
        QCOMPARE(importer->step(), QString("role"));
    }
    void farExam_data() { QTest::addColumn<QString>("exam"); QTest::newRow("2060") << "2060-01-01"; QTest::newRow("2270") << "2270-01-01"; QTest::newRow("9999") << "9999-12-31"; }
    void farExam() {
        QFETCH(QString, exam); withPlan();
        QElapsedTimer t; t.start(); auto f = app->foresee("2027-02-01", exam); qInfo() << exam << f << t.restart() << "ms foresee";
        auto p = app->plan(); p["exam"] = exam; qInfo() << app->updatePlan(p) << t.restart() << "ms update"; app->refresh(); const auto ms = t.elapsed(); qInfo() << ms << "ms each change"; QVERIFY(ms < 1000);
    }
    void parseDates() {
        for (QString s : {"1/1/27", "01/01/0027", "2027-02-30", "31/02/2027", "01/02/2027 ", "2027-2-1", "20270201", "0001-01-01", "-100-01-01"}) qInfo() << s << app->parseDate(s);
        qInfo() << app->createPlan("velho", 5, "0001-01-01", {}); app->paste("# a\nb", {}); QElapsedTimer t; t.start(); app->refresh(); qInfo() << t.elapsed() << app->today()["kind"];
    }
    void pasteOdd() {
        QVERIFY(app->createPlan("A", 5, {}, {}) > 0);
        QVERIFY(!app->paste("#\n##\n\n", {})); QVERIFY(!app->paste("sem cabeçalho\n", {}));
        qInfo() << app->pastePreview("perdida\noutra\n# Port\r\nCrase\r\n\r\n- \n3. \n😀\n# port\ncrase\n\u0301\nx\n5S\n5 S\n");
        qInfo() << app->paste("perdida\noutra\n# Port\r\nCrase\r\n\r\n- \n3. \n😀\n# port\ncrase\n\u0301\nx\n5S\n5 S\n", {}) << app->notice();
        for (auto &r : app->database()->rows("SELECT s.name s, t.name FROM topics t JOIN subjects s ON s.id=t.subject_id")) qInfo() << r;
    }
    void pasteHuge() {
        QVERIFY(app->createPlan("A", 5, {}, {}) > 0); QString t; for (int i = 0; i < 4000; ++i) { if (i % 100 == 0) t += QString("# D%1\n").arg(i); t += QString("item numero %1\n").arg(i); }
        QElapsedTimer e; e.start(); app->pastePreview(t); qInfo() << "preview" << e.restart(); app->setVisiting(true); QVERIFY(app->paste(t, {})); qInfo() << "paste" << e.restart(); app->setVisiting(false); qInfo() << "leave" << e.restart(); app->refresh(); qInfo() << "refresh" << e.elapsed();
    }
    void editSubjectFromAnotherPlansLabel() {
        withPlan("A"); const int a = app->plan()["id"].toInt(); withPlan("B");
        auto r = app->subjectRows()->at(0); QVERIFY(app->editSubject(r["subject"].toInt(), "Língua Portuguesa", 10));
        QVERIFY(app->activatePlan(a)); r = app->subjectRows()->at(0); qInfo() << r["name"];
        // what "Plan settings" does when only the number of questions changed
        app->editSubject(r["subject"].toInt(), r["name"].toString(), 25);
        QCOMPARE(app->database()->value("SELECT name FROM subjects ORDER BY id LIMIT 1").toString(), QString("Língua Portuguesa"));
    }
    void reimportAfterRenameInOtherPlan() {
        withPlan("A"); auto r = app->subjectRows()->at(0); QVERIFY(app->editSubject(r["subject"].toInt(), "Língua Portuguesa", 10));
        QVERIFY(app->createPlan("B", 5, {}, {}) > 0); QVERIFY(app->paste("# Port\nCrase", {}));
        qInfo() << app->database()->rows("SELECT name FROM subjects");
    }
    void removeTopicOrSubjectOfToday() {
        withPlan(); app->setVisiting(true); int today = app->todayRows()->count(); QVERIFY(today > 0);
        QVERIFY(app->startTask(app->todayRows()->at(0)["task"].toInt())); const int t = app->todayRows()->at(0)["topic"].toInt();
        QVERIFY(!app->removeTopic(t));
        while (app->subjectRows()->count() > 1) { bool any = false; const auto rs = app->subjectRows()->rows(); for (auto &r : rs) any = app->removeSubject(r["subject"].toInt()) || any; if (!any) break; }
        app->setVisiting(false); qInfo() << app->subjectRows()->count() << app->todayRows()->count(); QCOMPARE(app->subjectRows()->count(), 1);
        app->undo(); qInfo() << app->subjectRows()->count(); QCOMPARE(app->subjectRows()->count(), 3); QCOMPARE(app->notice()["code"].toString(), QString());
    }
    void topicInTwoSubjects() {
        QVERIFY(app->createPlan("A", 5, {}, {}) > 0); app->setVisiting(true); app->paste("# X\nLeis\n# Y\nOutro", {}); const auto y = app->subjectRows()->at(1)["subject"].toInt();
        QVERIFY(!app->conflict(y, "leis").isEmpty()); QVERIFY(app->addItem(y, "Leis", "normal", true)); app->selectSubject(y); qInfo() << app->topicRows()->rows();
        const int leis = count("SELECT id FROM topics WHERE name='Leis'"); app->removeTopic(leis);
        qInfo() << "after removing it in Y:"; app->selectSubject(app->subjectRows()->at(0)["subject"].toInt()); qInfo() << app->topicRows()->count();
    }
    void lockedDatabaseAtTheTurn() {
        withPlan(); 
        { QSqlDatabase o = QSqlDatabase::addDatabase("QSQLITE", "o"); o.setDatabaseName(dir->path() + "/omastudy.db"); QVERIFY(o.open()); QSqlQuery q(o); QVERIFY(q.exec("BEGIN IMMEDIATE"));
          clock.advance(24 * 3600); app->dayMayHaveTurned(); qInfo() << app->notice()["text"]; q.exec("ROLLBACK"); }
        QSqlDatabase::removeDatabase("o");
        app->dayMayHaveTurned(); qInfo() << app->today()["kind"] << app->todayRows()->count();
        QVERIFY(app->todayRows()->count() > 0);
        clock.advance(-24 * 3600);
    }
    void damagedAndReadOnly() {
        withPlan(); Backups b(dir->path() + "/backups"); b.makeDaily(*app->database(), QDate(2027, 1, 1)); importer.reset();
        QFile::setPermissions(dir->path() + "/omastudy.db", QFile::ReadOwner); app = std::make_unique<Backend>(dir->path(), &clock); app->open(); qInfo() << "readonly:" << app->failure() << app->notice();
        app.reset(); QFile::setPermissions(dir->path() + "/omastudy.db", QFile::ReadOwner | QFile::WriteOwner);
        { QFile f(dir->path() + "/omastudy.db"); QVERIFY(f.open(QIODevice::ReadWrite)); f.resize(6000); }
        app = std::make_unique<Backend>(dir->path(), &clock); app->open(); QCOMPARE(app->failure(), QString("damaged"));
        for (auto l : app->backups()) qInfo() << l;
        QVERIFY(!app->restoreBackup("nada.db")); qInfo() << app->notice()["text"] << app->failure();
        QVERIFY(app->restoreBackup("omastudy-2027-01-01.db")); QVERIFY(app->hasPlan());
    }
    void restoreOldVersion() {
        withPlan(); Backups b(dir->path() + "/backups"); b.makeDaily(*app->database(), QDate(2027, 1, 1));
        { QSqlDatabase o = QSqlDatabase::addDatabase("QSQLITE", "v"); o.setDatabaseName(b.folder() + "/omastudy-2027-01-01.db"); QVERIFY(o.open()); QSqlQuery q(o); for (const char *t : {"session_points", "topic_points", "mistake_attempts", "mistakes", "flashcards", "summaries", "topic_files", "shelf_files", "shelf_folders"}) QVERIFY(q.exec(QString("DROP TABLE %1").arg(t))); QVERIFY(q.exec("ALTER TABLE plans DROP COLUMN material_package")); QVERIFY(q.exec("ALTER TABLE topics DROP COLUMN learn_order")); QVERIFY(q.exec("ALTER TABLE plans DROP COLUMN is_goal")); QVERIFY(q.exec("ALTER TABLE plans DROP COLUMN notice_out")); QVERIFY(q.exec("ALTER TABLE topics DROP COLUMN bank_link")); QVERIFY(q.exec("ALTER TABLE topics DROP COLUMN bank_errors_link")); QVERIFY(q.exec("ALTER TABLE topics DROP COLUMN bank_total")); QVERIFY(q.exec("ALTER TABLE topics DROP COLUMN bank_total_on")); QVERIFY(q.exec("ALTER TABLE sessions DROP COLUMN redone")); QVERIFY(q.exec("ALTER TABLE sessions DROP COLUMN redone_wrong")); QVERIFY(q.exec("ALTER TABLE sessions DROP COLUMN new_errors")); QVERIFY(q.exec("ALTER TABLE sessions DROP COLUMN is_extra")); for (const char *c : {"note", "note_on", "theory_ask_min", "theory_ask_at"}) QVERIFY(q.exec(QString("ALTER TABLE topics DROP COLUMN %1").arg(c))); QVERIFY(q.exec("ALTER TABLE plans DROP COLUMN exam_known_on")); QVERIFY(q.exec("ALTER TABLE plans DROP COLUMN notice_summary")); QVERIFY(q.exec("ALTER TABLE mock_exams DROP COLUMN outside_count")); QVERIFY(q.exec("ALTER TABLE question_results DROP COLUMN board")); QVERIFY(q.exec("ALTER TABLE topic_memory DROP COLUMN reinforced_on")); QVERIFY(q.exec("ALTER TABLE plans DROP COLUMN horizon_on")); QVERIFY(q.exec("ALTER TABLE plan_subjects DROP COLUMN guess"));  QVERIFY(q.exec("PRAGMA user_version=1")); }
        QSqlDatabase::removeDatabase("v");
        QVERIFY(app->restoreBackup("omastudy-2027-01-01.db")); QVERIFY(app->hasPlan()); QVERIFY(!app->canUndo());
        app->set("focus", 30); app->undo(); QCOMPARE(app->settings()["focus"].toInt(), 25);
    }
    void restoreSignalsTheReminders() {
        withPlan(); Backups b(dir->path() + "/backups"); b.makeDaily(*app->database(), QDate(2027, 1, 1)); app->set("evening", "20:00");
        QSignalSpy spy(app.get(), &Backend::settingsSaved); QVERIFY(app->restoreBackup("omastudy-2027-01-01.db")); QVERIFY(spy.size() > 0);
    }
    void settingsOdd() {
        withPlan(); QVERIFY(!app->set("focus", 5)); QVERIFY(!app->set("evening", "25:99")); QVERIFY(!app->set("nada", 1)); QVERIFY(!app->set("focus", "abc"));
        for (int i = 0; i < 7; ++i) { app->set("kind" + QString::number(i), "off"); } auto p = app->plan(); p["exam"] = "2027-06-01"; QVERIFY(app->updatePlan(p)); qInfo() << app->today()["kind"] << app->foresee("2027-02-01", "2027-06-01"); app->studyMore();
        for (int i = 0; i < 7; ++i) { app->set("kind" + QString::number(i), "normal"); app->set("minutes" + QString::number(i), 0); } app->replanToday(); qInfo() << app->today()["kind"];
        app->set("focus", 60); app->set("subjectsPerDay", 6); app->resetPlanning(); QCOMPARE(app->settings()["subjectsPerDay"].toInt(), Settings().toMap()["subjectsPerDay"].toInt()); QCOMPARE(app->settings()["focus"].toInt(), 60);
    }
    void undoDepthOfSettingsToast() { withPlan(); QVERIFY(app->notice().isEmpty()); }
    void pdfs() {
        auto wait = [&] { [&]{ QTRY_VERIFY_WITH_TIMEOUT(importer->step() != "extracting" && importer->step() != "idle", 20000); }(); };
        for (QString f : qEnvironmentVariable("PDFS").split(' ', Qt::SkipEmptyParts)) { importer->openFile(f); wait(); qInfo() << f.section('/', -1) << importer->step() << importer->view()["error"] << importer->view()["pages"]; if (importer->step() != "failed") importer->discard(); }
    }
    void showPageOfPastedText() { toDraft(); QSignalSpy a(importer.get(), &Importer::pageReady), b(importer.get(), &Importer::toast); importer->showPage(1); QTest::qWait(300); QVERIFY(a.size() + b.size() > 0); }
    void twiceTheSame() { toDraft(); settleAll(); QVERIFY(importer->create(form("um"))); QElapsedTimer t; t.start(); toDraft(); settleAll(); QVERIFY(importer->create(form("um"))); QCOMPARE(count("SELECT COUNT(*) FROM documents"), 1); QCOMPARE(app->plans().size(), 2); QCOMPARE(count("SELECT COUNT(DISTINCT name_key || subject_id) FROM topics"), count("SELECT COUNT(*) FROM topics")); app->removePlan(app->plan()["id"].toInt()); QCOMPARE(app->database()->rows("PRAGMA foreign_key_check").size(), 0); }
    void createWithATaskUnderWay() { withPlan(); toDraft(); settleAll(); QVERIFY(app->startTask(app->todayRows()->at(0)["task"].toInt())); QVERIFY(!importer->create(form())); QCOMPARE(importer->step(), QString("draft")); app->discardSession(); QVERIFY(importer->create(form())); }
    void everyStepReopened() { QVERIFY(importer->openText(data("edital.txt"))); start(); QCOMPARE(importer->step(), QString("consent")); agent->hold = true; importer->agree(); start(); QCOMPARE(importer->step(), QString("failed")); importer->retry(); QTRY_COMPARE(importer->step(), QString("role")); start(); QCOMPARE(importer->step(), QString("role")); agent->hold = true; importer->pickRole("Analista"); start(); QCOMPARE(importer->step(), QString("failed")); importer->retry(); QTRY_COMPARE(importer->step(), QString("draft")); }
    void pinnedOfAnotherPlan() { withPlan("A"); const int a = app->plan()["id"].toInt(); int turn = 0; for (auto &r : app->trailRows()->rows()) qDebug() << r; app->openTrailDay("2027-02-02"); for (auto &r : app->trailRows()->rows()) if (r["turn"].toInt() > 0) turn = r["turn"].toInt(); QVERIFY(turn); qInfo() << app->pin(turn, 0); withPlan("B"); clock.advance(86400); app->dayMayHaveTurned(); qInfo() << app->database()->rows("SELECT plan_id, planned_on, status, is_pinned FROM tasks WHERE is_pinned=1"); app->activatePlan(a); QVERIFY(app->notice()["code"] != "error"); clock.advance(-86400); }
    void archiveEtc() { withPlan("A"); const int a = app->plan()["id"].toInt(); QVERIFY(!app->archivePlan(a, true)); withPlan("B"); QVERIFY(app->archivePlan(a, true)); QVERIFY(app->activatePlan(a)); QCOMPARE(app->plan()["id"].toInt(), a); QVERIFY(app->notice()["code"] != "error"); }
    void removeTheOnlyPlanThenImport() { withPlan(); QVERIFY(app->removePlan(app->plan()["id"].toInt())); QVERIFY(!app->hasPlan()); toDraft(); settleAll(); QVERIFY(importer->create(form())); QVERIFY(app->hasPlan()); QVERIFY(app->notice()["code"] != "error"); }
    void oldestSafetyCopyCanBeRestored() {
        withPlan(); Backups b(dir->path() + "/backups");
        for (int i = 1; i <= 3; ++i) b.makeSpecial(*app->database(), "restore", 1700000000 + i);
        QVERIFY2(app->restoreBackup("before-restore-1700000001.db"), qPrintable(app->notice()["text"].toString()));
    }
    void deletingTheOldPlanKeepsTheNewOnesCycle() {
        withPlan("A"); const int a = app->plan()["id"].toInt();
        QVERIFY(app->createPlan("B", 5, {}, {}) > 0); app->setVisiting(true); QVERIFY(app->paste("# Nova\nUm\nDois", {}));
        QVERIFY(app->removePlan(a)); app->setVisiting(false);
        qInfo() << app->today()["kind"] << app->today()["message"] << app->cycle();
        QVERIFY(app->todayRows()->count() > 0);
    }
    void andDoesTheNextDayHeal() {
        withPlan("A"); const int a = app->plan()["id"].toInt();
        QVERIFY(app->createPlan("B", 5, {}, {}) > 0); app->setVisiting(true); QVERIFY(app->paste("# Nova\nUm\nDois", {}));
        QVERIFY(app->removePlan(a)); app->setVisiting(false); clock.advance(86400); app->dayMayHaveTurned(); qInfo() << "next day" << app->todayRows()->count(); clock.advance(-86400);
    }
    void countRefusedByALabel() {
        withPlan("A"); const int a = app->plan()["id"].toInt(); withPlan("B"); auto r = app->subjectRows()->at(0);
        QVERIFY(app->editSubject(r["subject"].toInt(), "Língua Portuguesa", 10)); QVERIFY(app->addSubject("Port")); QVERIFY(app->activatePlan(a)); r = app->subjectRows()->at(0);
        QVERIFY(app->editSubject(r["subject"].toInt(), r["name"].toString(), 25));
    }
    void foreseeOfADraft() {
        qInfo() << "no plan" << app->foresee("2027-02-01", "2027-06-01")["text"]; withPlan(); toDraft(); settleAll(); qInfo() << importer->view()["topics"] << app->foresee("2027-02-01", "2027-06-01")["text"];
    }
    void impossibleExamDate() {
        auto s = agent->syllabus; s["data_prova"] = QJsonObject{{"valor", "2027-02-30"}, {"certeza", "confirmada"}}; agent->syllabus = s; toDraft(); qInfo() << importer->view()["exam"] << importer->view()["warnings"] << importer->view()["pending"]; QVERIFY(importer->view()["warnings"].toStringList().join(" ").contains("2027-02-30"));
    }
    void diskFullAtTheTurn() {
        withPlan(); auto *db = app->database(); const int pages = db->value("PRAGMA page_count").toInt(); db->run("VACUUM"); const int p2 = db->value("PRAGMA page_count").toInt(); db->value(QString("PRAGMA max_page_count = %1").arg(p2)); Q_UNUSED(pages);
        clock.advance(86400); app->dayMayHaveTurned(); qInfo() << app->notice()["text"] << app->todayRows()->count();
        qInfo() << "addItem" << app->addSubject(QString(20000, 'z')) << app->notice()["text"];
        db->value("PRAGMA max_page_count = 1000000"); app->dayMayHaveTurned(); qInfo() << "later" << app->todayRows()->count() << app->state("openedOn"); const int n = app->todayRows()->count(); clock.advance(-86400); QVERIFY(n > 0);
    }
    void diskFullWhileImporting() {
        withPlan(); auto *db = app->database(); db->run("VACUUM"); db->value(QString("PRAGMA max_page_count = %1").arg(db->value("PRAGMA page_count").toInt())); QSignalSpy t(importer.get(), &Importer::toast);
        importer->openText(data("edital.txt") + QString("mais texto ").repeated(4000)); qInfo() << importer->step() << importer->view()["error"]; db->value("PRAGMA max_page_count = 1000000"); QVERIFY(importer->openText(data("edital.txt"))); QCOMPARE(importer->step(), QString("consent"));
    }
    void fakeClaude_data() { QTest::addColumn<QString>("script"); QTest::addColumn<QString>("code");
        const QString in = "if [ \"$1\" = auth ]; then echo '{\"loggedIn\":true,\"authMethod\":\"claude.ai\"}'; exit 0; fi; cat >/dev/null; ";
        QTest::newRow("status garbage") << "echo oi" << "login"; QTest::newRow("status crash") << "kill -9 $$" << "login"; QTest::newRow("apikey") << "echo '{\"loggedIn\":true,\"authMethod\":\"api_key\"}'" << "api_key";
        QTest::newRow("nothing") << in + "exit 0" << "network"; QTest::newRow("garbage") << in + "echo lixo; exit 1" << "network"; QTest::newRow("no structure") << in + "echo '{\"type\":\"result\",\"result\":\"oi\"}'" << "answer"; QTest::newRow("array") << in + "echo '{\"type\":\"result\",\"structured_output\":[]}'" << "answer";
        QTest::newRow("tools") << in + "echo '{\"type\":\"system\",\"subtype\":\"init\",\"tools\":[\"Bash\"]}'; sleep 5" << "outdated"; QTest::newRow("limit") << in + "echo '{\"type\":\"rate_limit_event\",\"rate_limit_info\":{\"status\":\"rejected\",\"resetsAt\":1900000000}}'; exit 1" << "limit"; QTest::newRow("no read") << "if [ \"$1\" = auth ]; then echo '{\"loggedIn\":true,\"authMethod\":\"claude.ai\"}'; exit 0; fi; exit 3" << "network"; QTest::newRow("ok") << in + "printf '{\"type\":\"result\",\"structured_output\":{\"a\":1}}'" << "ok"; QTest::newRow("hang") << in + "sleep 60" << "hang"; }
    void fakeClaude() { Agent::codexAllowed = false;  // or the real one would stand in
       
        QFETCH(QString, script); QFETCH(QString, code); QTemporaryDir bin; { QFile f(bin.filePath("claude")); QVERIFY(f.open(QIODevice::WriteOnly)); f.write("#!/bin/bash\n" + script.toUtf8() + "\n"); } QFile::setPermissions(bin.filePath("claude"), QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
        const QByteArray path = qgetenv("PATH"); qputenv("PATH", bin.path().toUtf8() + ":" + path); { Agent a; QString got; connect(&a, &Agent::failed, this, [&](const QString &c, qint64, const QString &) { got += c; }); connect(&a, &Agent::answered, this, [&](const QJsonObject &) { got += "ok"; });
        a.ask({"sonnet", "low", "s", QString("x").repeated(500000), "{}", 1}); if (code == "hang") { QTest::qWait(400); a.cancel(); QTest::qWait(100); got += "hang"; } else QTRY_VERIFY_WITH_TIMEOUT(!got.isEmpty(), 8000); QTest::qWait(100); qputenv("PATH", path); QCOMPARE(got, code); }
    }
    void aTurnThatFailsHalfway() {
        withPlan(); auto *db = app->database();
        db->run("CREATE TEMP TRIGGER full BEFORE UPDATE ON main.app_state WHEN NEW.key = 'openedOn' BEGIN SELECT RAISE(ABORT, 'disk is full'); END");
        clock.advance(86400); app->dayMayHaveTurned(); qInfo() << app->notice()["text"] << app->todayRows()->count();
        db->run("DROP TRIGGER full"); app->dayMayHaveTurned(); const int again = app->todayRows()->count(); start(); const int reopened = app->todayRows()->count(); clock.advance(-86400);
        qInfo() << again << reopened; QVERIFY(again > 0);
    }
};
QTEST_MAIN(EdgeTests)
#include "edge_tests.moc"
