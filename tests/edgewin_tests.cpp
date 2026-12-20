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
#include "pdfpage.h"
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
    ScriptedAgent writer{QFINDTESTDATA("data/import")};
    Fetcher fetcher;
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
        library = std::make_unique<Library>(&backend, &writer, &picker, &fetcher, dir.path() + "/data");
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
    QString openPanels() { QStringList o; for (auto n : {"logPanel","taskPanel","swapPanel","hoursPanel","plansPanel","newPlanPanel","itemPanel","pastePanel","searchPanel","confirmPanel","importPlanPanel","pagePanel","shortcutsPanel"}) if (open(n)) o << n; return o.join(','); }
    void closeAll() { for (int i = 0; i < 4 && !openPanels().isEmpty(); ++i) { key(Qt::Key_Escape); QTest::qWait(30); } }
    void draft() { importer->openText(text()); importer->agree(); QTRY_COMPARE(importer->step(), QString("role")); importer->pickRole("Analista de Sistemas"); QTRY_COMPARE(importer->step(), QString("draft")); for (int a = importer->nextPending(-1); a >= 0; a = importer->nextPending(-1)) importer->settle(importer->rows()->at(a), true); }
    void plan(const QString &name = "A", const QString &syl = "# Port\nCrase\nVerbo\n# Eng\nTestes\nGit\n# Redes\nDNS\nTCP\n") { backend.createPlan(name, 5, {}, {}); backend.setVisiting(true); if (!syl.isEmpty()) backend.paste(syl, {}); backend.setVisiting(false); }
};
#define CLEAN(w) QVERIFY2((w).warnings.isEmpty(), qPrintable((w).warnings.join('\n')))
class EdgeWin : public QObject {
    Q_OBJECT
private slots:
    void initTestCase() { qmlRegisterType<PdfPage>("Omastudy", 1, 0, "PdfPage"); QQuickStyle::setStyle("Material"); }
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
    void aPdfIsReadAndMarked() {
        Win w([](Win &w) { w.plan(); });
        const int topic = w.backend.database()->value("SELECT id FROM topics LIMIT 1").toInt();
        w.library->open(topic);
        w.library->addFile(qEnvironmentVariable("PDF", QFINDTESTDATA("data/import/sample.pdf")));
        QTRY_COMPARE(w.library->current()["sources"].toList().size(), 1);
        QMetaObject::invokeMethod(w.window, "openMaterial", Q_ARG(QVariant, topic));
        QMetaObject::invokeMethod(w.window, "readPdf", Q_ARG(QVariant, w.library->current()["sources"].toList()[0].toMap()["source"]));
        QTRY_COMPARE(w.screen(), QString("reader"));
        QTest::qWait(100);
        w.type("d");  // nothing selected: it says so, and no more
        QCOMPARE(w.library->marks()->count(), 0);
        auto *list = w.window->findChild<QQuickItem *>("pageList");
        QVERIFY(list);
        const QPoint from = list->mapToScene(QPointF(200, 40)).toPoint(), to = list->mapToScene(QPointF(520, 110)).toPoint();
        QTest::mousePress(w.window, Qt::LeftButton, {}, from);
        QTest::mouseMove(w.window, (from + to) / 2);
        QTest::mouseMove(w.window, to);
        QTest::mouseRelease(w.window, Qt::LeftButton, {}, to);
        w.type("d");
        QCOMPARE(w.library->marks()->count(), 1);
        w.type("m");
        w.shot("leitor");
        w.key(Qt::Key_Right);
        w.key(Qt::Key_Plus, Qt::ControlModifier);
        QTest::qWait(50);
        w.key(Qt::Key_Escape);
        QCOMPARE(w.screen(), QString("material"));
        CLEAN(w);
    }
    void toastUnderPanel() { Win w([](Win &w) { w.plan(); w.draft(); w.backend.startTask(w.backend.todayRows()->at(0)["task"].toInt()); }); w.type("i"); w.key(Qt::Key_Return, Qt::ControlModifier); QTRY_VERIFY(w.open("importPlanPanel")); w.key(Qt::Key_Tab); w.key(Qt::Key_Return); QTest::qWait(60); qInfo() << w.openPanels() << w.said(); w.shot("criar-com-sessao"); CLEAN(w); }
};
QTEST_MAIN(EdgeWin)
#include "edgewin_tests.moc"
