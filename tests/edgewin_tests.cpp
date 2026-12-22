#include <QtTest>
#include <QClipboard>
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickItem>
#include <QQuickStyle>
#include <QQuickWindow>
#include "backend.h"
#include "demo.h"
#include "essays.h"
#include "importer.h"
#include "library.h"
#include "notebook.h"
#include "languagechoice.h"
#include "roles.h"
#include "theme.h"
#include "translator.h"
#include "backups.h"
struct NoPicker : FilePicker { int asked = 0; void openPdf() override { ++asked; } };
QString text() { QFile f(QFINDTESTDATA("data/import/edital.txt")); if (!f.open(QIODevice::ReadOnly)) return {}; return QString::fromUtf8(f.readAll()); }
QQuickItem *item(QQuickItem *from, const QString &name) { for (auto *c : from->childItems()) { if (c->objectName() == name) return c; if (auto *f = item(c, name)) return f; } return nullptr; }
struct Win {
    QTemporaryDir dir;
    LanguageChoice language{dir.path() + "/state/language", dir.path() + "/language"};
    Translator translator{language.file()};
    Theme theme{dir.path()};
    Roles roles{&theme};
    FixedClock clock{QDateTime(QDate(2027, 2, 1), QTime(19, 0))};
    Backend backend{dir.path() + "/data", &clock};
    ScriptedAgent agent{QFINDTESTDATA("data/import")};
    NoPicker picker;
    std::unique_ptr<Importer> importer;
    ScriptedAgent examiner{QFINDTESTDATA("data/import")};
    std::unique_ptr<Essays> essays;
    ScriptedAgent helper{QFINDTESTDATA("data/import")};
    std::unique_ptr<Notebook> notebook;
    ScriptedAgent librarian{QFINDTESTDATA("data/import")};
    std::unique_ptr<Library> library;
    QQmlApplicationEngine engine;
    QStringList warnings;
    QQuickWindow *window = nullptr;
    Win(std::function<void(Win &)> prepare = {}) {
        QCoreApplication::installTranslator(&translator);
        backend.open();
        importer = std::make_unique<Importer>(&backend, &agent, &picker, dir.path() + "/data", &clock);
        essays = std::make_unique<Essays>(&backend, &examiner, &clock);
        notebook = std::make_unique<Notebook>(&backend, &helper, &clock);
        library = std::make_unique<Library>(&backend, &librarian, &clock);
        if (prepare) prepare(*this);
        QObject::connect(&engine, &QQmlEngine::warnings, &engine, [&](const QList<QQmlError> &e) { for (auto &x : e) warnings << x.toString(); });
        QObject::connect(&translator, &Translator::changed, &engine, &QQmlEngine::retranslate);
        QObject::connect(&translator, &Translator::changed, &backend, &Backend::refresh);
        for (const auto &[n, o] : std::initializer_list<std::pair<const char *, QObject *>>{{"translator", &translator}, {"theme", &theme}, {"roles", &roles}, {"language", &language}, {"backend", &backend}, {"importer", importer.get()}, {"essays", essays.get()}, {"notebook", notebook.get()}, {"library", library.get()}}) engine.rootContext()->setContextProperty(n, o);
        engine.rootContext()->setContextProperty("soundAvailable", true);
        engine.load(QUrl("qrc:/Main.qml"));
        window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        (void)QTest::qWaitForWindowExposed(window); window->requestActivate(); (void)QTest::qWaitForWindowActive(window);
    }
    ~Win() { QCoreApplication::removeTranslator(&translator); QLocale::setDefault(QLocale::c()); }
    QString screen() { return window->property("screen_").toString(); }
    void type(const QString &t) { for (QChar c : t) QTest::keyClick(window, c.toLatin1()); }
    void key(int c, Qt::KeyboardModifiers m = Qt::NoModifier) { QTest::keyClick(window, Qt::Key(c), m); }
    QObject *panel(const char *n) { return window->findChild<QObject *>(n); }
    bool open(const char *n) { return panel(n)->property("visible").toBool(); }
    QObject *it(const char *n) { if (auto *o = window->findChild<QObject *>(n)) return o; return item(window->contentItem(), n); }
    QString said() { return window->property("notice").toString(); }
    void shot(const QString &n) { QTest::qWait(250); window->grabWindow().save(qEnvironmentVariable("SHOTS") + "/" + n + ".png"); }
    QString openPanels() { QStringList o; for (auto n : {"logPanel","taskPanel","swapPanel","hoursPanel","plansPanel","newPlanPanel","itemPanel","pastePanel","searchPanel","confirmPanel","importPlanPanel","pagePanel","shortcutsPanel","materialsPanel"}) if (open(n)) o << n; return o.join(','); }
    void closeAll() { for (int i = 0; i < 4 && !openPanels().isEmpty(); ++i) { key(Qt::Key_Escape); QTest::qWait(30); } }
    void draft() { importer->openText(text()); importer->agree(); QTRY_COMPARE(importer->step(), QString("role")); importer->pickRole("Analista de Sistemas"); QTRY_COMPARE(importer->step(), QString("draft")); for (int a = importer->nextPending(-1); a >= 0; a = importer->nextPending(-1)) importer->settle(importer->rows()->at(a), true); }
    void plan(const QString &name = "A", const QString &syl = "# Port\nCrase\nVerbo\n# Eng\nTestes\nGit\n# Redes\nDNS\nTCP\n") { backend.createPlan(name, 5, {}, {}); backend.setVisiting(true); if (!syl.isEmpty()) backend.paste(syl, {}); backend.setVisiting(false); }
};
#define CLEAN(w) QVERIFY2((w).warnings.isEmpty(), qPrintable((w).warnings.join('\n')))
class EdgeWin : public QObject {
    Q_OBJECT
private slots:
    void initTestCase() { QQuickStyle::setStyle("Material"); }
    void rolesListEmpty() {
        Win w([](Win &w) { w.plan(); });
        QTemporaryDir f; { QFile o(f.filePath("overview.json")); QVERIFY(o.open(QIODevice::WriteOnly)); o.write("{\"situacao\":\"ok\",\"cargos\":[]}"); }
        ScriptedAgent a(f.path()); Importer imp(&w.backend, &a, &w.picker, w.dir.path() + "/data", &w.clock); w.engine.rootContext()->setContextProperty("importer", &imp);
        w.type("i"); QVERIFY(imp.openText(text())); imp.agree(); QTRY_COMPARE(imp.step(), QString("role"));
        w.key(Qt::Key_Down); w.key(Qt::Key_O); w.key(Qt::Key_Return); QTest::qWait(50); qInfo() << w.warnings << imp.step(); CLEAN(w);
        imp.discard();
        w.engine.rootContext()->setContextProperty("importer", w.importer.get());
    }
    void reeditSubjectInSyllabus() {
        Win w([](Win &w) { w.plan(); }); w.type("3");
        w.type("e"); QTRY_VERIFY(w.open("itemPanel")); w.key(Qt::Key_Tab); w.type("30"); w.key(Qt::Key_Return); QTRY_VERIFY(!w.open("itemPanel"));
        QCOMPARE(w.backend.subjectRows()->at(0)["questions"].toInt(), 30);
        w.type("e"); QTRY_VERIFY(w.open("itemPanel")); w.key(Qt::Key_Return); QTRY_VERIFY(!w.open("itemPanel"));
        QCOMPARE(w.backend.subjectRows()->at(0)["questions"].toInt(), 30); CLEAN(w);
    }
    void reeditSubjectInDraft() {
        Win w([](Win &w) { w.plan(); w.draft(); }); w.type("i"); QCOMPARE(w.it("importList")->property("currentIndex").toInt(), 0);
        w.type("e"); QTRY_VERIFY(w.open("itemPanel")); w.key(Qt::Key_Tab); w.type("77"); w.key(Qt::Key_Return); QTRY_VERIFY(!w.open("itemPanel"));
        QCOMPARE(w.importer->rows()->at(0)["questions"].toInt(), 77);
        w.type("e"); QTRY_VERIFY(w.open("itemPanel")); w.key(Qt::Key_Return); QTRY_VERIFY(!w.open("itemPanel"));
        QCOMPARE(w.importer->rows()->at(0)["questions"].toInt(), 77); CLEAN(w);
    }
    void renameTopicTwiceInDraft() {
        Win w([](Win &w) { w.plan(); w.draft(); }); w.type("i"); w.key(Qt::Key_Down); const auto was = w.importer->rows()->at(1)["name"]; qInfo() << was;
        w.type("e"); QTRY_VERIFY(w.open("itemPanel")); w.type("Novo nome"); w.key(Qt::Key_Return); QTRY_VERIFY(!w.open("itemPanel"));
        const int at = w.it("importList")->property("currentIndex").toInt(); qInfo() << "cursor" << at << w.importer->rows()->at(at)["name"]; QCOMPARE(w.importer->rows()->at(at)["name"].toString(), QString("Novo nome"));
        w.type("e"); QTRY_VERIFY(w.open("itemPanel")); qInfo() << "field" << w.it("itemName")->property("text"); w.type("Outro nome"); w.key(Qt::Key_Return); QTRY_VERIFY(!w.open("itemPanel"));
        QCOMPARE(w.importer->rows()->at(1)["name"].toString(), QString("Outro nome")); CLEAN(w);
    }
    void settleAndDeleteFollowTheCursor() {
        Win w([](Win &w) { w.plan(); w.draft(); }); w.type("i"); w.key(Qt::Key_Down); const int n = w.importer->rows()->count(); const auto a = w.importer->rows()->at(1)["name"], b = w.importer->rows()->at(2)["name"], c = w.importer->rows()->at(3)["name"]; qInfo() << a << b << c;
        w.key(Qt::Key_Delete); qInfo() << "cursor after Del" << w.it("importList")->property("currentIndex"); w.key(Qt::Key_Delete); qInfo() << w.importer->rows()->count() << n << w.importer->rows()->at(1)["name"]; QCOMPARE(w.importer->rows()->at(1)["name"], c);
        for (int i = 0; i < 60; ++i) w.key(Qt::Key_Delete);
        qInfo() << "left" << w.importer->rows()->count(); w.type("ueno"); w.closeAll(); w.key(Qt::Key_Return); w.key(Qt::Key_Z, Qt::ControlModifier); qInfo() << w.importer->rows()->count() << w.it("importList")->property("currentIndex"); CLEAN(w);
    }
    void deletingTheLastRow() {
        Win w([](Win &w) { w.plan(); w.draft(); }); w.type("i"); for (int i = 0; i < 60; ++i) w.key(Qt::Key_Down); const int n = w.importer->rows()->count(); QCOMPARE(w.it("importList")->property("currentIndex").toInt(), n - 1);
        w.key(Qt::Key_Delete); qInfo() << n << w.importer->rows()->count() << w.it("importList")->property("currentIndex"); w.key(Qt::Key_Delete); QCOMPARE(w.importer->rows()->count(), n - 2); CLEAN(w);
    }
    void importWithoutAPlanAndItsKeys() {
        Win w; w.backend.setState("welcome", 3); QMetaObject::invokeMethod(w.window, "push", Q_ARG(QVariant, "import")); QCOMPARE(w.screen(), QString("import"));
        w.type("p"); qInfo() << w.openPanels(); w.key(Qt::Key_Down); w.key(Qt::Key_Up); w.key(Qt::Key_Return); QTest::qWait(50); w.closeAll();
        w.type(" "); w.key(Qt::Key_Z, Qt::ControlModifier); w.key(Qt::Key_Z, Qt::ControlModifier | Qt::ShiftModifier); w.type("?"); w.closeAll(); w.type("ueno"); w.closeAll();
        w.type(","); QTest::qWait(30); qInfo() << "after ," << w.screen() << w.window->property("stack"); 
        QCOMPARE(w.screen(), QString("settings")); w.key(Qt::Key_Escape); CLEAN(w); QCOMPARE(w.screen(), QString("import"));
    }
    void fromWelcomeToAnImportedPlan() {
        Win w; w.backend.setState("welcome", 3); QMetaObject::invokeMethod(w.window, "push", Q_ARG(QVariant, "import")); w.draft(); w.key(Qt::Key_Return, Qt::ControlModifier); QTRY_VERIFY(w.open("importPlanPanel")); w.key(Qt::Key_Return); QTRY_VERIFY(!w.open("importPlanPanel")); QCOMPARE(w.screen(), QString("syllabus")); w.key(Qt::Key_Return, Qt::ControlModifier); QCOMPARE(w.screen(), QString("today")); QVERIFY(w.backend.todayRows()->count() > 0);
        w.key(Qt::Key_Z, Qt::ControlModifier); qInfo() << "after undo" << w.screen() << w.importer->step(); CLEAN(w);
    }
    void deleteActivePlanWithAnother() {
        Win w([](Win &w) { w.plan("A"); w.plan("B"); }); const int b = w.backend.plan()["id"].toInt(); w.backend.removePlan(b); QTest::qWait(50); qInfo() << w.screen() << w.backend.plans(); w.type("p"); qInfo() << "P:" << w.openPanels(); w.shot("sem-ativo"); QVERIFY(w.screen() != "welcome");
    }
    void everyKeyOnAnEmptyPlan() {
        for (const char *syl : {"", "# Vazia\n# Outra"}) {
            Win w([syl](Win &w) { w.plan("A", syl); });
            const QList<int> keys{Qt::Key_Space, Qt::Key_Return, Qt::Key_Up, Qt::Key_Down, Qt::Key_Left, Qt::Key_Right, Qt::Key_Delete, Qt::Key_Home, Qt::Key_D, Qt::Key_R, Qt::Key_A, Qt::Key_X, Qt::Key_T, Qt::Key_F, Qt::Key_H, Qt::Key_M, Qt::Key_N, Qt::Key_E, Qt::Key_U, Qt::Key_O, Qt::Key_C, Qt::Key_P, Qt::Key_Comma, Qt::Key_I, Qt::Key_Slash, Qt::Key_Question, Qt::Key_Plus, Qt::Key_Minus, Qt::Key_F1};
            for (const char *tab : {"1", "2", "3", "4", "5"}) for (int k : keys) { w.type(tab); w.key(k); QTest::qWait(5); if (!w.openPanels().isEmpty()) { w.key(Qt::Key_Down); w.key(Qt::Key_Up); } w.closeAll(); for (int i = 0; i < 3; ++i) w.key(Qt::Key_Escape); }
            for (const char *tab : {"1", "2", "3", "4", "5"}) for (auto [k, m] : std::initializer_list<std::pair<int, Qt::KeyboardModifiers>>{{Qt::Key_Left, Qt::ShiftModifier}, {Qt::Key_Right, Qt::ShiftModifier}, {Qt::Key_N, Qt::ShiftModifier}, {Qt::Key_R, Qt::ControlModifier}, {Qt::Key_V, Qt::ControlModifier}, {Qt::Key_Return, Qt::ControlModifier}, {Qt::Key_Z, Qt::ControlModifier}, {Qt::Key_Z, Qt::ControlModifier | Qt::ShiftModifier}}) { w.type(tab); w.key(k, m); QTest::qWait(5); w.closeAll(); }
            CLEAN(w);
        }
    }
    void topicPageWhoseTopicIsGone() {
        Win w([](Win &w) { w.plan(); }); w.type("3"); w.key(Qt::Key_Right); w.type("n"); QTRY_VERIFY(w.open("itemPanel")); w.type("Efemero"); w.key(Qt::Key_Return); w.closeAll(); for (int i = 0; i < 5; ++i) w.key(Qt::Key_Down);
        w.key(Qt::Key_Return); QCOMPARE(w.screen(), QString("topic")); w.key(Qt::Key_Z, Qt::ControlModifier); QTest::qWait(30); QVERIFY(w.screen() != "topic"); qInfo() << w.screen() << w.said(); w.type("+-"); w.key(Qt::Key_Return); w.type("r"); QTest::qWait(60); qInfo() << "R" << w.openPanels(); if (w.open("logPanel")) w.shot("assunto-sumiu-r"); w.closeAll(); w.type("e"); QTest::qWait(60); qInfo() << "E" << w.openPanels(); w.closeAll(); qInfo() << w.warnings; CLEAN(w);
    }
    void emptySettingField() {
        Win w([](Win &w) { w.plan(); }); w.type(","); QCOMPARE(w.screen(), QString("settings")); QQuickItem *f = nullptr; for (int i = 0; i < 60; ++i) { w.key(Qt::Key_Tab); auto *a = w.window->activeFocusItem(); if (a && a->inherits("QQuickTextField") && a->property("text").toString() == "25") { f = a; break; } } QVERIFY(f);
        w.key(Qt::Key_Backspace); w.key(Qt::Key_Backspace); w.key(Qt::Key_Tab); QTest::qWait(20); qInfo() << "text" << f->property("text") << w.backend.settings()["focus"]; QCOMPARE(f->property("text").toString(), QString("25"));
    }
    void dayTurnsWithPanelsOpen() {
        for (const char *k : {"d", "r", "t", "h", "p", "?"}) { Win w([](Win &w) { w.plan(); }); w.type(k); QTest::qWait(40); const QString o = w.openPanels(); w.clock.advance(86400); w.backend.dayMayHaveTurned(); QTest::qWait(30); w.key(Qt::Key_Return); QTest::qWait(50); qInfo() << o << w.screen() << w.openPanels() << w.said() << w.backend.notice()["text"]; w.closeAll(); CLEAN(w); }
    }
    void languageWithPanelOpen() { Win w([](Win &w) { w.plan(); w.draft(); }); for (const char *k : {"p", "h", "d"}) { w.type(k); QTest::qWait(40); w.language.choose("pt-BR"); QTest::qWait(60); w.language.choose("en"); QTest::qWait(60); w.closeAll(); } w.type("i"); w.language.choose("pt-BR"); QTest::qWait(80); w.key(Qt::Key_Return, Qt::ControlModifier); QTest::qWait(60); w.language.choose("en"); QTest::qWait(60); CLEAN(w); }
    void restoreWithDraft() { Win w([](Win &w) { w.plan(); w.draft(); Backups b(w.backend.backups().isEmpty() ? w.dir.path() + "/data/backups" : w.dir.path() + "/data/backups"); b.makeDaily(*w.backend.database(), QDate(2027, 1, 1)); }); w.type("i"); w.key(Qt::Key_Delete); QVERIFY(w.backend.restoreBackup("omastudy-2027-01-01.db")); qInfo() << w.importer->rows()->count() << w.screen(); CLEAN(w); }
    void setupKeepsEveryCount() { Win w([](Win &w) { w.plan(); }); w.type("3"); w.type("c"); QCOMPARE(w.screen(), QString("setup")); QList<QQuickItem *> fs; for (int i = 0; i < 40 && fs.size() < 3; ++i) { w.key(Qt::Key_Tab); auto *a = w.window->activeFocusItem(); if (a && a->inherits("QQuickTextField") && a->property("text").toString().isEmpty() && a->width() < 100 && !a->objectName().startsWith("exam")) { w.type(QString::number(10 + fs.size())); fs << a; } } QCOMPARE(fs.size(), 3); w.key(Qt::Key_Return, Qt::ControlModifier); QTest::qWait(30); for (auto &r : w.backend.subjectRows()->rows()) qInfo() << r["name"] << r["questions"]; QCOMPARE(w.backend.subjectRows()->at(2)["questions"].toInt(), 12); CLEAN(w); }
    void small480() {
        const QString longName = QString("Conhecimentos específicos extraordinariamente longos de Administração Pública e Governança ").repeated(4);
        Win w([&](Win &w) { w.plan(longName, "# " + longName + "\n" + longName + "\nSupercalifragilisticoexpialidoso" + QString(200, 'x') + "\n# B\n" + longName + " dois\n"); w.draft(); }); w.window->resize(480, 480); QTest::qWait(60); QDir().mkpath(qEnvironmentVariable("SHOTS"));
        for (const char *t : {"1", "2", "3", "4", "i", ",", "c"}) { if (*t == 'c') w.type("3"); w.type(t); w.shot(QString("480-") + (*t == ',' ? "conf" : t)); if (*t == 'i' || *t == ',' || *t == 'c') w.key(Qt::Key_Escape); }
        w.type("1"); for (const char *t : {"d", "r", "t", "h", "p", "?"}) { w.type(t); QTest::qWait(60); w.shot(QString("480-painel-") + (*t == '?' ? "ajuda" : t)); w.closeAll(); }
        w.type("3"); w.type("e"); QTest::qWait(60); w.shot("480-painel-e"); w.closeAll(); w.key(Qt::Key_Right); w.key(Qt::Key_Return); w.shot("480-assunto"); w.key(Qt::Key_Escape); w.type("/"); QTest::qWait(60); w.shot("480-busca"); w.closeAll(); CLEAN(w);
    }
    void searchNothing() { Win w([](Win &w) { w.plan(); }); w.type("3/"); QTRY_VERIFY(w.open("searchPanel")); w.type("zzz"); w.key(Qt::Key_Down); w.key(Qt::Key_Up); w.key(Qt::Key_Return); QTest::qWait(30); QVERIFY(w.open("searchPanel")); w.closeAll(); CLEAN(w); }
    void removeEverythingInSyllabus() { Win w([](Win &w) { w.plan(); }); w.type("3"); w.key(Qt::Key_Right); for (int i = 0; i < 12; ++i) w.key(Qt::Key_Delete); qInfo() << w.backend.subjectRows()->count() << w.screen(); w.type("+e"); QTest::qWait(30); w.closeAll(); w.type("1"); qInfo() << w.backend.today()["kind"]; w.type("3"); w.key(Qt::Key_Z, Qt::ControlModifier); qInfo() << w.backend.subjectRows()->count() << w.backend.notice(); CLEAN(w); }
    void oneRoleAmongDozens() {
        Win w([](Win &w) {
            w.plan();
            QJsonArray roles;
            for (int i = 1; i <= 90; ++i)
                roles << QJsonObject{{"id", QString("c%1").arg(i)}, {"nome", i == 70 ? QString("Técnico – Tecnologia da Informação") : QString("Cargo %1").arg(i)}, {"area", i == 70 ? "TI" : "Outra"}, {"pagina", i}};
            QDir().mkpath(w.dir.path() + "/answers");
            QFile file(w.dir.path() + "/answers/overview.json");
            if (!file.open(QIODevice::WriteOnly) || file.write(QJsonDocument(QJsonObject{{"situacao", "ok"}, {"cargos", roles}}).toJson()) < 0)
                qFatal("no answer");
            w.agent.answerFrom(w.dir.path() + "/answers");
        });
        w.type("i");
        QVERIFY(w.importer->openText(text()));
        w.importer->agree();
        QTRY_COMPARE(w.importer->step(), QString("role"));
        QTest::qWait(50);
        auto *page = w.it("importPage");
        for (int i = 0; i < 40; ++i)
            w.key(Qt::Key_Down);
        QTest::qWait(50);
        w.shot("roles");
        QCOMPARE(page->property("role").toInt(), 39);
        auto *field = qobject_cast<QQuickItem *>(w.it("roleName"));
        field->forceActiveFocus();
        w.type("tecnologia");
        QTest::qWait(50);
        w.shot("roles-found");
        QCOMPARE(page->property("found").toList().size(), 1);
        w.key(Qt::Key_Return);
        QVERIFY(w.agent.asked.last().prompt.contains("CARGO: Técnico – Tecnologia da Informação"));
        CLEAN(w);
    }
    void planSettingsHoldPointsAndEssays() {
        Win w([](Win &w) { w.plan("A", "# Port\nCrase\n# Bancos\nSQL\n# Redes\nDNS\n"); });
        w.type("3");
        w.type("c");
        QTest::qWait(80);
        const int first = w.backend.subjectRows()->at(0)["subject"].toInt(), second = w.backend.subjectRows()->at(1)["subject"].toInt();
        w.it(qPrintable("questions" + QString::number(first)))->setProperty("text", "20");
        w.it(qPrintable("questions" + QString::number(second)))->setProperty("text", "10");
        w.it(qPrintable("points" + QString::number(second)))->setProperty("text", "2,5");
        QMetaObject::invokeMethod(w.it("addEssay"), "clicked");
        QTest::qWait(80);
        w.shot("plan-points");
        w.key(Qt::Key_Return, Qt::ControlModifier);
        QTest::qWait(80);
        QCOMPARE(w.backend.database()->value("SELECT points_right FROM plan_subjects WHERE id = ?", {second}).toDouble(), 2.5);
        QCOMPARE(w.backend.database()->value("SELECT COUNT(*) FROM exam_parts WHERE kind = 'essay'").toInt(), 1);
        CLEAN(w);
    }
    void questionsAreAttachedByTheirMarks() {
        Win w([](Win &w) { w.plan("A", "# Port\nCrase\nVerbo\n"); });
        const int topic = w.backend.database()->value("SELECT id FROM topics WHERE name = 'Crase'").toInt();
        QMetaObject::invokeMethod(w.window, "attach", Q_ARG(QVariant, topic), Q_ARG(QVariant, 0));
        QTRY_VERIFY(w.open("notePanel"));
        w.shot("attach-empty");
        w.it("noteText")->setProperty("text", "# Qual?\nA) um\n* B) dois\n\n# HAVING filtra grupos.\n* Certo\nx Errado\n\n# Sem gabarito\nA) um");
        w.shot("attach-typed");
        w.key(Qt::Key_Return, Qt::ControlModifier);
        QTRY_VERIFY(!w.open("notePanel"));
        QCOMPARE(w.backend.database()->value("SELECT group_concat(COALESCE(answer, '-')) FROM (SELECT answer FROM mistakes ORDER BY id)").toString(), QString("B,Certo,-"));
        CLEAN(w);
    }
    void topicsAreReordered() {
        Win w([](Win &w) {
            w.plan("A", "# Port\nCrase\nVerbo\nClasses\n");
            w.backend.setState("essayConsent", true);
            QDir().mkpath(w.dir.path() + "/answers");
            QFile file(w.dir.path() + "/answers/order.json");
            const QString subject = w.backend.database()->value("SELECT id FROM plan_subjects LIMIT 1").toString();
            if (!file.open(QIODevice::WriteOnly) || file.write(QString("{\"disciplinas\":[{\"numero\":%1,\"ordem\":[3,2,1],\"motivo\":\"Classes de palavras são a base; a crase vem no fim.\"}]}").arg(subject).toUtf8()) < 0)
                qFatal("no answer");
            w.helper.answerFrom(w.dir.path() + "/answers");
        });
        w.type("3");
        w.key(Qt::Key_Right);
        w.key(Qt::Key_Down, Qt::ShiftModifier);
        QCOMPARE(w.backend.topicRows()->at(1)["name"].toString(), QString("Crase"));
        QCOMPARE(w.it("topicList")->property("currentIndex").toInt(), 1);  // the cursor goes along
        w.shot("order-hand");
        w.type("o");
        QTRY_VERIFY(!w.notebook->orders().isEmpty());
        QTest::qWait(50);
        w.shot("order-ready");
        w.type("o");
        QTRY_VERIFY(w.open("orderPanel"));
        w.shot("order-panel");
        w.key(Qt::Key_Return);
        QTRY_VERIFY(!w.open("orderPanel"));
        QCOMPARE(w.backend.topicRows()->at(0)["name"].toString(), QString("Classes"));
        w.shot("order-done");
        CLEAN(w);
    }
    void theGoalComesBack() {
        Win w([](Win &w) {
            w.plan("BACEN");
            w.backend.createPlan("TJ-CE", 5, {}, w.clock.today().addDays(1).toString(Qt::ISODate));
            w.backend.setVisiting(true);
            w.backend.paste("# Português\nCrase\n# Direito\nAtos\nLicitações\n", {});
            w.backend.setVisiting(false);
        });
        QVERIFY(!w.open("comebackPanel"));
        w.type("p");
        QTRY_VERIFY(w.open("plansPanel"));
        w.shot("plans");
        w.key(Qt::Key_Down);
        w.type("c");
        QTRY_COMPARE(w.screen(), QString("compare"));
        QTest::qWait(250);
        w.key(Qt::Key_Down);
        w.shot("compare");
        w.key(Qt::Key_Escape);
        QCOMPARE(w.screen(), QString("today"));
        w.clock.advance(2 * 24 * 3600);
        w.backend.dayMayHaveTurned();
        QTRY_VERIFY(w.open("comebackPanel"));
        w.shot("comeback");
        w.key(Qt::Key_Escape);
        QTRY_VERIFY(!w.open("comebackPanel"));
        QCOMPARE(w.backend.plan()["name"].toString(), QString("TJ-CE"));
        w.shot("comeback-today");
        w.key(Qt::Key_Space);  // what Today offers in its place
        QTRY_COMPARE(w.backend.plan()["name"].toString(), QString("BACEN"));
        w.clock.advance(-2 * 24 * 3600);
        CLEAN(w);
    }
    void aDraftIsComparedBeforeThePlan() {
        Win w([](Win &w) {
            w.plan("BACEN", "# Língua Portuguesa\nCrase\nVerbo\n# Banco de Dados\nNormalização\nSQL\n");
            w.draft();
            QDir().mkpath(w.dir.path() + "/answers");
            QFile file(w.dir.path() + "/answers/equivalences.json");
            if (!file.open(QIODevice::WriteOnly) || file.write("{\"pares\":[{\"novo\":1,\"conhecido\":1,\"grau\":\"mesmo\"},{\"novo\":2,\"conhecido\":2,\"grau\":\"parecido\"}]}") < 0)
                qFatal("no answer");
            w.agent.answerFrom(w.dir.path() + "/answers");
        });
        w.type("i");
        w.key(Qt::Key_Return, Qt::ControlModifier);
        QTest::qWait(50);
        QVERIFY(w.it("importPage")->property("comparing").toBool());
        w.shot("beside");
        w.importer->match();
        QTRY_VERIFY(!w.importer->matching());
        QTest::qWait(50);
        w.shot("beside-matched");
        QVERIFY(w.importer->proposal().links[0].on);
        w.key(Qt::Key_Return);
        QVERIFY(!w.importer->proposal().links[0].on);
        w.key(Qt::Key_Return);
        QVERIFY(w.importer->proposal().links[0].on);
        w.key(Qt::Key_Return, Qt::ControlModifier);
        QTRY_VERIFY(w.open("importPlanPanel"));
        w.shot("import-focus");
        w.key(Qt::Key_Escape);
        QTRY_VERIFY(!w.open("importPlanPanel"));
        w.key(Qt::Key_Escape);
        QVERIFY(!w.it("importPage")->property("comparing").toBool());
        QCOMPARE(w.screen(), QString("import"));
        CLEAN(w);
    }
    void thePlanIsAmendedFromTheKeyboard() {
        Win w([](Win &w) {
            w.plan();
            Database *db = w.backend.database();
            const QString subject = "s" + db->value("SELECT id FROM plan_subjects LIMIT 1").toString(), item = "i" + db->value("SELECT id FROM syllabus_items LIMIT 1").toString();
            const QByteArray answer = QString(R"({"tipo":"somente_alteracoes","avisos":["As vagas para pessoas com deficiência passam a 4."],"alteracoes":[
                {"operacao":"alterar","alvo":"plano","alvo_id":"plano","campo":"data_prova","valor_novo":"2027-06-20","trecho":"a prova passa para 20/6/2027","pagina":1},
                {"operacao":"alterar","alvo":"item","alvo_id":"%2","campo":"texto","valor_novo":"Git, GitHub e GitLab.","trecho":"Git, GitHub e GitLab.","pagina":1,"assuntos":[{"nome":"Plataformas Git","tamanho":"curto"}]},
                {"operacao":"incluir","alvo":"item","disciplina_id":"%1","valor_novo":"Contêineres com Docker.","trecho":"Contêineres com Docker","pagina":1,"assuntos":[{"nome":"Docker","tamanho":"normal"}]},
                {"operacao":"alterar","alvo":"disciplina","alvo_id":"%1","campo":"questoes","valor_novo":"30","trecho":"não está aqui","pagina":1}]})").arg(subject, item).toUtf8();
            QDir().mkpath(w.dir.path() + "/answers");
            QFile file(w.dir.path() + "/answers/amendment.json");
            if (!file.open(QIODevice::WriteOnly) || file.write(answer) < 0)
                qFatal("no answer");
            w.backend.setState("aiConsent", true);
            w.agent.answerFrom(w.dir.path() + "/answers");
        });
        w.type("i");
        QTest::qWait(30);
        w.shot("import-idle");
        QVERIFY(w.importer->property("amending").toBool() == false);
        w.importer->setAmending(true);
        QTest::qWait(30);
        w.shot("amend-idle");
        QVERIFY(w.importer->openText(QString("EDITAL Nº 2. Torna pública a retificação: a prova passa para 20/6/2027. Leia-se Git, GitHub e GitLab. Inclui-se Contêineres com Docker. ").repeated(3)));
        QTRY_COMPARE(w.importer->step(), QString("draft"));
        QTest::qWait(50);
        const int chosen = w.importer->view()["chosen"].toInt();
        QCOMPARE(chosen, 3);
        w.key(Qt::Key_Return);
        QCOMPARE(w.importer->view()["chosen"].toInt(), 2);
        w.key(Qt::Key_Z, Qt::ControlModifier);
        QCOMPARE(w.importer->view()["chosen"].toInt(), 3);
        w.key(Qt::Key_Down);
        w.key(Qt::Key_Down);
        w.shot("amend");
        w.window->resize(560, 760);
        QVERIFY(w.language.choose("pt-BR"));
        QTest::qWait(100);
        w.shot("amend-narrow");
        w.window->resize(1080, 675);
        w.key(Qt::Key_Return, Qt::ControlModifier);
        QTest::qWait(300);
        w.shot("amend-confirm");
        auto *yes = w.window->findChild<QObject *>("confirm");
        QVERIFY(yes);
        QMetaObject::invokeMethod(yes, "clicked");
        QTRY_COMPARE(w.screen(), QString("syllabus"));
        QCOMPARE(w.backend.database()->value("SELECT exam_on FROM plans WHERE is_active = 1").toString(), QString("2027-06-20"));
        CLEAN(w);
    }
    // The plan may wait: its screens say how to make it, and the materials
    // can be read meanwhile, from the menu.
    // The routine asks hours a day, never an hour to start.
    // Narrowed and widened again, the menu gets its names back.
    void theMenuNamesComeBack() {
        Win w([](Win &w) { w.plan(); });
        std::function<void(QQuickItem *, QList<QQuickItem *> &)> walk = [&](QQuickItem *i, QList<QQuickItem *> &all) { all << i; for (QQuickItem *c : i->childItems()) walk(c, all); };
        // The name is drawn, and right of its number.
        auto names = [&] {
            QList<QQuickItem *> all; walk(w.window->contentItem(), all);
            int shown = 0;
            for (QQuickItem *text : all)
                if (text->property("text").toString() == "Schedule" && text->isVisible() && text->width() > 20 && text->x() > 12) ++shown;
            return shown;
        };
        QTRY_COMPARE(names(), 1);
        w.window->resize(700, 675);
        QTRY_COMPARE(names(), 0);
        if (!qEnvironmentVariable("SHOTS").isEmpty()) w.shot("menu-estreito");
        w.window->resize(1120, 700);
        if (!qEnvironmentVariable("SHOTS").isEmpty()) w.shot("menu-de-volta");
        QTRY_COMPARE(names(), 1);
        CLEAN(w);
    }
    void theRoutineHasNoStartingHour() {
        Win w([](Win &w) { w.backend.setState("welcome", 2); });
        QCOMPARE(w.screen(), QString("welcome"));
        QTRY_VERIFY(w.window->property("shown").toString() == "welcome");
        if (!qEnvironmentVariable("SHOTS").isEmpty()) w.shot("rotina");
        for (QQuickItem *field : w.window->contentItem()->findChildren<QQuickItem *>())
            QVERIFY(!field->isVisible() || field->property("text").toString() != "19:00");
        CLEAN(w);
    }
    void startingWithoutAPlan() {
        Win w([](Win &w) { w.backend.setState("welcome", 3); });
        QCOMPARE(w.screen(), QString("welcome"));
        QVERIFY(w.it("skip")->property("visible").toBool());
        QMetaObject::invokeMethod(w.window, "skipWelcome");
        QCOMPARE(w.screen(), QString("today"));
        QCOMPARE(w.window->property("shown").toString(), QString("noplan"));
        if (!qEnvironmentVariable("SHOTS").isEmpty()) w.shot("sem-plano");
        for (const char *n : {"2", "3", "4", "5", "1"}) {
            w.type(n);
            QCOMPARE(w.window->property("shown").toString(), QString("noplan"));
            QVERIFY(w.it("importNotice")->property("visible").toBool());
        }
        // Keys of the plan's screens do nothing here.
        w.type("dartxh"); QTest::qWait(30); QCOMPARE(w.openPanels(), QString());
        // Materials, with its folder to change in place.
        w.type("6"); QCOMPARE(w.screen(), QString("materials"));
        QCOMPARE(w.it("materialsFolder")->property("text").toString(), w.library->folder());
        if (!qEnvironmentVariable("SHOTS").isEmpty()) w.shot("sem-plano-materiais");
        const QString other = w.dir.path() + "/outra";
        w.type("e"); QTRY_VERIFY(w.it("materialsFolder")->property("activeFocus").toBool());
        w.type(other); w.key(Qt::Key_Return);
        QCOMPARE(w.library->folder(), other);
        w.key(Qt::Key_Escape);
        QVERIFY(!w.it("materialsFolder")->property("activeFocus").toBool());
        // The loading bar, as it is while the PDFs are read.
        QObject *loading = w.it("materialsLoading");
        loading->setProperty("total", 40); loading->setProperty("done", 12); loading->setProperty("secondsLeft", 95); loading->setProperty("running", true);
        qobject_cast<QQuickItem *>(loading)->parentItem()->setVisible(true);
        QVERIFY(loading->property("visible").toBool());
        QCOMPARE(loading->property("remaining").toInt(), 95);
        if (!qEnvironmentVariable("SHOTS").isEmpty()) w.shot("carregando");
        loading->setProperty("running", false);
        qobject_cast<QQuickItem *>(loading)->parentItem()->setVisible(false);
        w.type("7"); QCOMPARE(w.screen(), QString("settings"));
        w.key(Qt::Key_Escape); QCOMPARE(w.screen(), QString("materials"));
        w.key(Qt::Key_Escape); QCOMPARE(w.screen(), QString("today"));
        // Enter imports the notice; or back to the welcome, to write the plan.
        w.key(Qt::Key_Return); QCOMPARE(w.screen(), QString("import"));
        w.key(Qt::Key_Escape); QCOMPARE(w.screen(), QString("today"));
        QMetaObject::invokeMethod(w.window, "makePlan");
        QCOMPARE(w.screen(), QString("welcome"));
        QVERIFY(w.it("skip")->property("visible").toBool());
        // A plan made from there opens the app as always.
        w.plan();
        QVERIFY(w.screen() != "welcome");
        QVERIFY(w.window->property("shown").toString() != "noplan");
        CLEAN(w);
    }
    // Before the notice: no exam date to give, and the way to the new notice
    // in the menu, over the plan or only its date.
    void theNoticeComesOut() {
        Win w([](Win &w) { w.backend.setState("welcome", 3); });
        QObject *date = w.it("examField");
        QVERIFY(!qobject_cast<QQuickItem *>(date)->parentItem()->isVisible());
        QMetaObject::invokeMethod(w.window, "skipWelcome");
        w.plan();
        QTRY_VERIFY(w.screen() != "welcome");
        QVERIFY(!w.backend.plan()["notice"].toBool());
        QTRY_VERIFY(w.it("noticeLink")->property("visible").toBool());
        if (!qEnvironmentVariable("SHOTS").isEmpty()) w.shot("edital-saiu-menu");
        QMetaObject::invokeMethod(w.window, "askNotice"); QTRY_VERIFY(w.open("noticePanel"));
        if (!qEnvironmentVariable("SHOTS").isEmpty()) w.shot("edital-saiu");
        w.key(Qt::Key_Return); QTRY_VERIFY(!w.open("noticePanel"));
        QCOMPARE(w.screen(), QString("import"));
        QVERIFY(w.importer->amending());
        w.key(Qt::Key_Escape);
        // Only its date: the plan's settings, with the notice out and the date to fill.
        QMetaObject::invokeMethod(w.window, "askNotice"); QTRY_VERIFY(w.open("noticePanel"));
        QMetaObject::invokeMethod(w.it("onlyOut"), "clicked");
        QTRY_COMPARE(w.screen(), QString("setup"));
        QObject *setupDate = nullptr;
        auto shownDate = [&] { for (QObject *o : w.window->findChildren<QObject *>("examField")) if (qobject_cast<QQuickItem *>(o)->isVisible()) setupDate = o; return setupDate != nullptr; };
        QTRY_VERIFY(shownDate());
        QTRY_VERIFY(setupDate->property("activeFocus").toBool());
        if (!qEnvironmentVariable("SHOTS").isEmpty()) w.shot("edital-saiu-data");
        w.type("2027-10-10"); w.key(Qt::Key_Return, Qt::ControlModifier);
        QTRY_VERIFY(w.backend.plan()["notice"].toBool());
        QCOMPARE(w.backend.plan()["exam"].toString(), QString("2027-10-10"));
        QTRY_VERIFY(!w.it("noticeLink")->property("visible").toBool());
        CLEAN(w);
    }
    // PDFs read before the plan: linking them is asked once, and "not now"
    // leaves it for whenever the user likes.
    void linkingIsOfferedOnce() {
        Win w([&](Win &w) {
            w.plan();
            QDir(w.dir.path()).mkpath("pdfs/BACEN/Redes");
            QVERIFY(w.library->setFolder(w.dir.path() + "/pdfs"));
            Database *db = w.backend.database();
            db->insert("material_files", {{"path", "BACEN/Redes/a.pdf"}, {"package", "BACEN"}, {"folder", "BACEN/Redes"}, {"title", "Aula 1"}, {"kind", "book"}, {"pages", 9}, {"size", 0}, {"modified", 0}, {"read_at", 1}});
            db->run("INSERT INTO app_state(key, value) VALUES('materials_checked', '1')");
            w.library->refresh();
        });
        QTRY_VERIFY(w.open("linkOfferPanel"));
        if (!qEnvironmentVariable("SHOTS").isEmpty()) w.shot("ligar-pdfs");
        w.key(Qt::Key_Escape); QTRY_VERIFY(!w.open("linkOfferPanel"));
        QVERIFY(!w.library->view()["offer"].toBool());
        QTest::qWait(100);
        QVERIFY(!w.open("linkOfferPanel"));
        QVERIFY(w.library->busy().isEmpty());
        // M on a focus says why there is nothing, and links from there.
        w.type("m"); QTRY_VERIFY(w.open("materialsPanel"));
        QTRY_VERIFY(w.it("linkNow")->property("visible").toBool());
        if (!qEnvironmentVariable("SHOTS").isEmpty()) w.shot("ligar-pdfs-assunto");
        w.key(Qt::Key_Escape); QTRY_VERIFY(!w.open("materialsPanel"));
        // In Materials, Space says it links, not that it reads again.
        w.type("6"); QTRY_COMPARE(w.screen(), QString("materials"));
        QTRY_COMPARE(w.it("materialsRun")->property("text").toString(), QString("Link to the topics"));
        if (!qEnvironmentVariable("SHOTS").isEmpty()) w.shot("materiais-ligar-assuntos");
        CLEAN(w);
    }
    void materialsFromTheKeyboard() {
        QList<int> pages;
        Win w([&](Win &w) {
            w.plan();
            QDir(w.dir.path()).mkpath("pdfs/BACEN/Redes");
            QFile pdf(w.dir.path() + "/pdfs/BACEN/Redes/a.pdf"); QVERIFY(pdf.open(QIODevice::WriteOnly)); pdf.close();
            QVERIFY(w.library->setFolder(w.dir.path() + "/pdfs"));
            w.library->setOpener([&](const QString &, int page) { pages << page; return true; });
            Database *db = w.backend.database();
            const int file = db->insert("material_files", {{"path", "BACEN/Redes/a.pdf"}, {"package", "BACEN"}, {"folder", "BACEN/Redes"}, {"title", "Aula 1 - Protocolos"}, {"kind", "book"}, {"pages", 9}, {"size", 0}, {"modified", 0}, {"read_at", 1}});
            db->insert("material_sections", {{"file_id", file}, {"position", 1}, {"title", "DNS e seus registros"}, {"page_start", 2}, {"page_end", 5}, {"kind", "theory"}});
            const int dns = db->value("SELECT id FROM topics WHERE name = 'DNS'").toInt(), tcp = db->value("SELECT id FROM topics WHERE name = 'TCP'").toInt();
            db->run("INSERT INTO material_links(topic_id, path, section, page_start, page_end, role, doubt, origin) VALUES(?, 'BACEN/Redes/a.pdf', 'DNS e seus registros', 2, 5, 'study', 1, 'agent')", {dns});
            for (const int t : {dns, tcp}) db->run("INSERT INTO material_checks(topic_id, asked_at) VALUES(?, 1)", {t});
            QDir(w.dir.path()).mkpath("pdfs/BACEN/Discursivas");
            QFile essay(w.dir.path() + "/pdfs/BACEN/Discursivas/b.pdf"); QVERIFY(essay.open(QIODevice::WriteOnly)); essay.close();
            db->insert("material_files", {{"path", "BACEN/Discursivas/b.pdf"}, {"package", "BACEN"}, {"folder", "BACEN/Discursivas"}, {"title", "Rodada de temas"}, {"kind", "book"}, {"pages", 30}, {"size", 0}, {"modified", 0}, {"read_at", 1}});
            db->run("INSERT INTO material_folders(plan_id, folder, subjects, essay, asked_at) VALUES(?, 'BACEN/Discursivas', '[]', 1, 1)", {w.backend.planId()});
            w.library->refresh();
        });
        w.type("3m"); QCOMPARE(w.screen(), QString("materials"));
        if (!qEnvironmentVariable("SHOTS").isEmpty()) w.shot("materiais");
        // Short enough to scroll: the bar stays out of the text.
        {
            const QSize was = w.window->size();
            w.window->resize(1120, 330);
            auto *column = w.window->findChild<QQuickItem *>("materialsColumn");
            QVERIFY(column);
            auto *scroll = column->parentItem()->parentItem();  // the Flickable, through its content
            QQuickItem *bar = nullptr;
            QTRY_VERIFY((bar = [&]() -> QQuickItem * {
                for (QQuickItem *child : scroll->childItems())
                    if (child->inherits("QQuickScrollBar") && child->isVisible())
                        return child;
                return nullptr;
            }()));
            QVERIFY2(column->width() <= bar->x(), qPrintable(QString("%1 > %2").arg(column->width()).arg(bar->x())));
            if (!qEnvironmentVariable("SHOTS").isEmpty())
                w.shot("materiais-rolagem");
            w.window->resize(was);
            QTest::qWait(50);
        }
        // Gaps first: TCP has nothing; Enter shows it, N links one by hand.
        w.key(Qt::Key_Return); QTRY_VERIFY(w.open("materialsPanel"));
        QCOMPARE(w.panel("materialsPanel")->property("links").toList().size(), 0);
        w.type("n"); QVERIFY(w.panel("materialsPanel")->property("adding").toBool());
        w.type("registros"); QTRY_COMPARE(w.panel("materialsPanel")->property("found").toList().size(), 1);
        if (!qEnvironmentVariable("SHOTS").isEmpty()) w.shot("materiais-ligar");
        w.key(Qt::Key_Return); QTRY_VERIFY(!w.panel("materialsPanel")->property("adding").toBool());
        QCOMPARE(w.panel("materialsPanel")->property("links").toList().size(), 1);
        w.key(Qt::Key_Return); QCOMPARE(pages, QList<int>{2});
        w.type("e"); QTRY_COMPARE(w.panel("materialsPanel")->property("links").toList()[0].toMap()["role"].toString(), QString("review"));
        w.key(Qt::Key_Delete); QTRY_COMPARE(w.panel("materialsPanel")->property("links").toList().size(), 0);
        w.key(Qt::Key_Escape); QTRY_VERIFY(!w.open("materialsPanel"));
        QCOMPARE(w.screen(), QString("materials"));
        // The doubt on DNS, then confirmed.
        w.key(Qt::Key_Down); w.key(Qt::Key_Return); QTRY_VERIFY(w.open("materialsPanel"));
        if (!qEnvironmentVariable("SHOTS").isEmpty()) w.shot("materiais-assunto");
        w.type("c"); QTRY_COMPARE(w.panel("materialsPanel")->property("links").toList()[0].toMap()["doubt"].toBool(), false);
        w.key(Qt::Key_Escape); QTRY_VERIFY(!w.open("materialsPanel"));
        w.key(Qt::Key_Escape); QCOMPARE(w.screen(), QString("syllabus"));
        // From the topic and from Today.
        w.type("1m"); QTest::qWait(30);
        QVERIFY(w.open("materialsPanel") || !w.said().isEmpty());
        w.closeAll();
        // The essays' material, from Essays.
        w.type("4d"); QCOMPARE(w.screen(), QString("essays"));
        w.type("l"); QTRY_VERIFY(w.open("materialsPanel"));
        QCOMPARE(w.panel("materialsPanel")->property("links").toList().size(), 1);
        if (!qEnvironmentVariable("SHOTS").isEmpty()) w.shot("materiais-discursiva");
        w.type("n"); QVERIFY(!w.panel("materialsPanel")->property("adding").toBool());
        w.key(Qt::Key_Return); QCOMPARE(pages.last(), 0);
        w.closeAll(); CLEAN(w);
    }
    void toastUnderPanel() { Win w([](Win &w) { w.plan(); w.draft(); w.backend.startTask(w.backend.todayRows()->at(0)["task"].toInt()); }); w.type("i"); w.key(Qt::Key_Return, Qt::ControlModifier); w.key(Qt::Key_Return, Qt::ControlModifier); QTRY_VERIFY(w.open("importPlanPanel")); w.key(Qt::Key_Tab); w.key(Qt::Key_Return); QTest::qWait(60); qInfo() << w.openPanels() << w.said(); w.shot("criar-com-sessao"); CLEAN(w); }
};
QTEST_MAIN(EdgeWin)
#include "edgewin_tests.moc"
