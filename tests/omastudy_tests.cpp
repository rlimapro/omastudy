#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocalServer>
#include <QLocalSocket>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickItem>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QRegularExpression>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QtTest>

#include "backend.h"
#include "demo.h"
#include "essays.h"
#include "importer.h"
#include "library.h"
#include "notebook.h"
#include "pdfpage.h"
#include "languagechoice.h"
#include "reminders.h"
#include "roles.h"
#include "theme.h"
#include "translator.h"

namespace {

bool write(const QString &path, const QByteArray &contents) {
    QFile file(path);
    return file.open(QIODevice::WriteOnly) && file.write(contents) == contents.size();
}

int lines(const QString &path) {
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll().count('\n') : 0;
}

// The window's item with this objectName. What a Repeater, ListView or Loader
// makes isn't a QObject child of the window, so findChild never finds it; walk
// the items instead. Popups aren't items: find those with findChild.
QQuickItem *item(QQuickItem *from, const QString &name) {
    for (auto *child : from->childItems()) {
        if (child->objectName() == name)
            return child;
        if (auto *found = item(child, name))
            return found;
    }
    return nullptr;
}

// A hyprctl that answers with response.json beside it and counts its calls.
QString fakeHyprctl(const QString &directory) {
    const QString command = directory + "/hyprctl";
    write(command, "#!/bin/bash\necho >> '" + directory.toUtf8() + "/calls'\ncat '" + directory.toUtf8()
                       + "/response.json'\n");
    QFile::setPermissions(command, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
    return command;
}

QJsonObject readCatalog(const QString &path) {
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? QJsonDocument::fromJson(file.readAll()).object() : QJsonObject();
}

// The placeholders in a text, sorted: %1 to %99, and the count (%n, %Ln).
QStringList placeholders(const QString &text) {
    static const QRegularExpression placeholder("%L?(?:[1-9][0-9]?|n)");
    QStringList found;
    for (auto it = placeholder.globalMatch(text); it.hasNext();)
        found << it.next().captured();
    found.sort();
    return found;
}

// Every text the sources hand to qsTr() or tr(), and whether a call passes it
// a count. It walks the code a token at a time, so a string never hides a
// comment or the other way round, C++'s adjacent literals join, and QML's
// single quotes count. A text that isn't a literal can't be in a catalog.
QMap<QString, bool> translatables(const QString &folder, QStringList *problems) {
    QMap<QString, bool> found;
    for (const QFileInfo &info : QDir(folder).entryInfoList({"*.qml", "*.js", "*.cpp", "*.h"}, QDir::Files)) {
        QFile file(info.filePath());
        if (!file.open(QIODevice::ReadOnly))
            continue;
        const QString code = QString::fromUtf8(file.readAll());
        qsizetype i = 0;
        auto literal = [&](QString *text) {
            const QChar quote = code[i++];
            for (; i < code.size() && code[i] != quote; ++i) {
                if (code[i] == '\\' && i + 1 < code.size()) {
                    const QChar escaped = code[++i];
                    const int digits = escaped == 'u' ? 4 : escaped == 'x' ? 2 : 0;
                    bool hex = false;
                    const ushort unit = code.mid(i + 1, digits).toUShort(&hex, 16);
                    if (digits && hex) {
                        *text += QChar(unit);
                        i += digits;
                    } else {
                        *text += escaped == 'n' ? QChar('\n') : escaped == 't' ? QChar('\t') : escaped;
                    }
                } else {
                    *text += code[i];
                }
            }
            ++i;
        };
        auto skipSpace = [&] {
            while (i < code.size() && code[i].isSpace())
                ++i;
        };
        while (i < code.size()) {
            const QChar c = code[i];
            if (code.mid(i, 2) == "//") {
                i = code.indexOf('\n', i);
                if (i < 0)
                    break;
            } else if (code.mid(i, 2) == "/*") {
                i = code.indexOf("*/", i + 2);
                if (i < 0)
                    break;
                i += 2;
            } else if (c == '"' || c == '\'') {
                QString skipped;
                literal(&skipped);
            } else if (c.isLetter() || c == '_') {
                const qsizetype start = i;
                while (i < code.size() && (code[i].isLetterOrNumber() || code[i] == '_'))
                    ++i;
                const QString word = code.mid(start, i - start);
                skipSpace();
                if ((word != "qsTr" && word != "tr") || i >= code.size() || code[i] != '(')
                    continue;
                ++i;
                skipSpace();
                if (i >= code.size() || (code[i] != '"' && code[i] != '\'')) {
                    *problems << info.fileName() + ": not a literal: " + code.mid(start, 40);
                    continue;
                }
                QString text;
                do {
                    literal(&text);
                    skipSpace();
                } while (i < code.size() && code[i] == '"');
                // The arguments after the text, to the call's closing parenthesis.
                int depth = 0, commas = 0;
                while (i < code.size()) {
                    const QChar d = code[i];
                    if (d == '"' || d == '\'') {
                        QString skipped;
                        literal(&skipped);
                        continue;
                    }
                    if (d == '(' || d == '[' || d == '{')
                        ++depth;
                    else if ((d == ')' || d == ']' || d == '}') && depth-- == 0)
                        break;
                    else if (d == ',' && depth == 0)
                        ++commas;
                    ++i;
                }
                found[text] = found.value(text) || commas >= 2;
            } else {
                ++i;
            }
        }
    }
    return found;
}

} // namespace

class OmastudyTests : public QObject {
    Q_OBJECT

private slots:
    void initTestCase() { QQuickStyle::setStyle("Material"); }

    void themeFallsBack() {
        QTemporaryDir dir;
        Theme theme(dir.path());
        QCOMPARE(theme.accent(), QColor("#FFD60A"));
        QCOMPARE(theme.accentForeground(), QColor("black"));
        QVERIFY(!theme.light());
        QCOMPARE(theme.radius(), 0);
    }

    void themeReadsThePalette() {
        QTemporaryDir dir;
        QVERIFY(QDir(dir.path()).mkpath("theme"));
        QVERIFY(write(dir.path() + "/theme/colors.toml", "mode = \"light\"\n"
                                                         "theme_type = \"dark\"\n"
                                                         "accent = \"#112233\"\n"
                                                         "bg = #fafafa # paper\n"
                                                         "foreground = '#202020'\n"
                                                         "color1 = \"#aa0000\"\n"));

        Theme theme(dir.path());
        QCOMPARE(theme.accent(), QColor("#112233"));
        QCOMPARE(theme.accentForeground(), QColor("white"));
        QCOMPARE(theme.background(), QColor("#fafafa"));
        QCOMPARE(theme.foreground(), QColor("#202020"));
        QCOMPARE(theme.colors().value("red").value<QColor>(), QColor("#aa0000"));
        QVERIFY(theme.light());
    }

    void themeAsksHyprlandAgainOnlyWhenItReloads() {
        // The fake Hyprland lives outside the theme directory, whose changes
        // the Theme also follows.
        QTemporaryDir dir, hypr;
        const QString command = fakeHyprctl(hypr.path());
        QVERIFY(write(hypr.filePath("response.json"), "{\"int\":4}"));
        QLocalServer events;
        QVERIFY(events.listen(hypr.filePath("events.sock")));

        // Once on start, and once more when the event socket connects.
        Theme theme(dir.path(), nullptr, command, events.fullServerName());
        QTRY_VERIFY(events.hasPendingConnections());
        QLocalSocket *hyprland = events.nextPendingConnection();
        QTRY_COMPARE(lines(hypr.filePath("calls")), 2);
        QTRY_COMPARE(theme.radius(), 4);

        QVERIFY(write(hypr.filePath("response.json"), "{\"int\":10}"));
        QTest::qWait(300);
        QCOMPARE(lines(hypr.filePath("calls")), 2);
        // Events arrive in pieces; only a whole configreloaded line counts.
        hyprland->write("activewindow>>kitty,~\nconfigrel");
        hyprland->flush();
        QTest::qWait(100);
        QCOMPARE(lines(hypr.filePath("calls")), 2);
        hyprland->write("oaded>>\n");
        QTRY_COMPARE(theme.radius(), 10);
        QCOMPARE(lines(hypr.filePath("calls")), 3);
    }

    void themeReachesHyprlandOnceItListens() {
        QTemporaryDir dir, hypr;
        const QString command = fakeHyprctl(hypr.path());
        QVERIFY(write(hypr.filePath("response.json"), "{\"int\":4}"));
        Theme theme(dir.path(), nullptr, command, hypr.filePath("events.sock"));
        QTRY_COMPARE(theme.radius(), 4);

        QVERIFY(write(hypr.filePath("response.json"), "{\"int\":8}"));
        QLocalServer events;
        QVERIFY(events.listen(hypr.filePath("events.sock")));
        QTRY_VERIFY_WITH_TIMEOUT(events.hasPendingConnections(), 5000);
        QTRY_COMPARE(theme.radius(), 8);
    }

    void translatorFallsBackToEnglish() {
        QTemporaryDir dir;
        Translator translator(dir.path() + "/language", dir.path());
        QCOMPARE(translator.language(), QString("en"));
        QVERIFY(translator.translate("Main", "Save").isNull());
    }

    void translatorFollowsTheLanguageFile() {
        QTemporaryDir dir;
        QVERIFY(write(dir.path() + "/language", "pt-BR\n"));
        QVERIFY(write(dir.path() + "/pt.json", R"({"Save": "Guardar", "Open": "Abrir"})"));
        QVERIFY(write(dir.path() + "/pt-BR.json", R"({"Save": "Salvar"})"));

        Translator translator(dir.path() + "/language", dir.path());
        QCOMPARE(translator.language(), QString("pt-BR"));
        QCOMPARE(translator.translate("Main", "Save"), QString("Salvar"));
        QCOMPARE(translator.translate("Main", "Open"), QString("Abrir"));
        QVERIFY(translator.translate("Main", "Quit").isNull());
    }

    void translatorSeesAFirstPick() {
        // Before the first pick there is no ~/.config/omarchy to watch.
        QTemporaryDir dir;
        QVERIFY(write(dir.path() + "/da.json", R"({"Save": "Gem"})"));
        Translator translator(dir.path() + "/omarchy/language", dir.path());
        QVERIFY(QDir(dir.path()).mkpath("omarchy"));
        QVERIFY(write(dir.path() + "/omarchy/language", "da\n"));
        QTRY_COMPARE(translator.translate("Main", "Save"), QString("Gem"));
    }

    void translatorPicksPluralForms() {
        QTemporaryDir dir;
        QVERIFY(write(dir.path() + "/language", "ru\n"));
        QVERIFY(write(dir.path() + "/en.json", R"({"%n clips": {"one": "%n clip", "other": "%n clips"},
                                                   "%n files": {"one": "%n file", "other": "%n files"}})"));
        QVERIFY(write(dir.path() + "/ru.json", R"({"%n clips": {"one": "%n клип", "few": "%n клипа", "many": "%n клипов", "other": "%n клипа"}})"));

        Translator translator(dir.path() + "/language", dir.path());
        QCOMPARE(translator.translate("Main", "%n clips", nullptr, 21), QString("%n клип"));
        QCOMPARE(translator.translate("Main", "%n clips", nullptr, 22), QString("%n клипа"));
        QCOMPARE(translator.translate("Main", "%n clips", nullptr, 25), QString("%n клипов"));
        // An untranslated counted string falls back to English, with English rules.
        QCOMPARE(translator.translate("Main", "%n files", nullptr, 21), QString("%n files"));
    }

    void englishCatalogListsEveryString() {
        // en.json is what translators work from: every text the sources
        // translate is in it, as itself or, when counted, as its English
        // plural forms, and nothing else is.
        const QString sources = QFileInfo(QFINDTESTDATA("../src/Main.qml")).absolutePath();
        QStringList problems;
        const QMap<QString, bool> used = translatables(sources, &problems);
        const QJsonObject english = readCatalog(sources + "/i18n/en.json");
        for (auto it = used.begin(); it != used.end(); ++it) {
            const QJsonValue value = english.value(it.key());
            if (value.isUndefined())
                problems << "missing from en.json: " + it.key();
            else if (it.value() && (value.toObject().keys() != QStringList{"one", "other"}
                                    || value.toObject().value("other").toString() != it.key()))
                problems << "counted, so needs its one and other forms: " + it.key();
            else if (!it.value() && value.toString() != it.key())
                problems << "should be itself: " + it.key();
        }
        for (const QString &key : english.keys())
            if (!used.contains(key))
                problems << "in en.json but no source translates it: " + key;
        QVERIFY2(problems.isEmpty(), qPrintable(problems.join('\n')));
    }

    void catalogsMatchTheEnglishOne() {
        // A catalog may lack a string (it shows in English meanwhile), but what
        // it has translates something in en.json, with the same placeholders,
        // and a counted string has every form its language uses.
        const QString folder = QFileInfo(QFINDTESTDATA("../src/i18n/en.json")).absolutePath();
        const QJsonObject english = readCatalog(folder + "/en.json");
        QStringList problems;
        for (const QFileInfo &file : QDir(folder).entryInfoList({"*.json"}, QDir::Files)) {
            const QString code = file.completeBaseName();
            const QJsonObject catalog = readCatalog(file.filePath());
            if (catalog.isEmpty())
                problems << code + ": not a JSON object, or empty";
            // Some languages reach a form only at a million ("many" in French).
            QSet<QString> categories{"other", Translator::pluralCategory(code, 1000000)};
            for (long long n = 0; n <= 1000; ++n)
                categories << Translator::pluralCategory(code, n);
            for (auto it = catalog.begin(); it != catalog.end(); ++it) {
                const QString where = code + ": " + it.key() + ": ";
                const QJsonValue source = english.value(it.key());
                if (source.isUndefined()) {
                    problems << where + "not in en.json";
                } else if (source.isString()) {
                    if (!it.value().isString() || it.value().toString().isEmpty())
                        problems << where + "needs a translation";
                    else if (placeholders(it.value().toString()) != placeholders(it.key()))
                        problems << where + "has other placeholders than the English";
                } else {
                    const QJsonObject forms = it.value().toObject();
                    const QStringList wanted = placeholders(source.toObject().value("other").toString());
                    for (const QString &category : categories)
                        if (forms.value(category).toString().isEmpty())
                            problems << where + "needs its " + category + " form";
                    // A form other than "other" may say its number in words.
                    for (auto form = forms.begin(); form != forms.end(); ++form) {
                        const QStringList has = placeholders(form.value().toString());
                        QStringList needed = wanted;
                        if (form.key() != "other")
                            needed.removeIf([&](const QString &p) { return p.endsWith('n') && !has.contains(p); });
                        if (has != needed)
                            problems << where + form.key() + " has other placeholders than the English";
                    }
                }
            }
        }
        QVERIFY2(problems.isEmpty(), qPrintable(problems.join('\n')));
    }

    void themeFollowsTheTextSize() {
        QTemporaryDir dir;
        QVERIFY(QDir(dir.path()).mkpath("theme"));
        QVERIFY(write(dir.path() + "/theme/shell.toml", "[bar]\nbase-size = 40\n[font]\nbase-size = 14 # px\n"));
        Theme theme(dir.path());
        QCOMPARE(theme.textSize(), 14);
        QVERIFY(write(dir.path() + "/shell.toml", "[font]\nbase-size = 18\n"));
        QTRY_COMPARE(theme.textSize(), 18);
    }

    // Every theme Omarchy ships: text, controls and kinds can be told apart.
    void rolesCanBeReadOnEveryTheme() {
        const QDir themes(QFINDTESTDATA("data/themes"));
        const QStringList files = themes.entryList({"*.toml"});
        QVERIFY(files.size() > 20);
        for (const QString &file : files) {
            QTemporaryDir dir;
            QVERIFY(QDir(dir.path()).mkpath("theme"));
            QVERIFY(QFile::copy(themes.filePath(file), dir.path() + "/theme/colors.toml"));
            Theme theme(dir.path());
            Roles r(&theme);
            const QList<QColor> grounds{r.background(), r.surface(), r.card(), r.current()};
            for (const QColor &ground : grounds) {
                QVERIFY2(Roles::contrast(r.text(), ground) >= 7, qPrintable(file));
                for (const QColor &color : {r.textMuted(), r.accent(), r.success(), r.danger(), r.warning(), r.kindTheory(),
                                            r.kindQuestions(), r.kindReview(), r.kindMock()})
                    QVERIFY2(Roles::contrast(color, ground) >= 4.5, qPrintable(file + " " + color.name()));
                QVERIFY2(Roles::contrast(r.control(), ground) >= 3, qPrintable(file));
            }
            QVERIFY2(Roles::contrast(r.onAccent(), r.accent()) >= 4.5, qPrintable(file));
            QVERIFY2(Roles::contrast(r.track(), r.accent()) >= 3, qPrintable(file));
        }
    }

    void languageFollowsTheSystemOrStaysPut() {
        QTemporaryDir dir;
        const QString own = dir.path() + "/state/language", system = dir.path() + "/omarchy";
        QVERIFY(write(system, "en\n"));
        LanguageChoice choice(own, system);
        QCOMPARE(choice.choice(), QString("system"));
        Translator translator(own);
        QVERIFY(choice.choose("pt-BR"));
        QTRY_COMPARE(translator.language(), QString("pt-BR"));
        QCOMPARE(Translator::readLanguage(system), QString("en"));  // never written through the link
        QVERIFY(choice.choose("system"));
        QTRY_COMPARE(translator.language(), QString("en"));
        QVERIFY(!choice.choose("xx"));
    }

    void remindersWriteATimerOnce() {
        QTemporaryDir dir;
        QStringList ran;
        Reminders reminders(dir.path() + "/user", dir.path() + "/reminded", "/usr/bin/omastudy",
                            [&](const QStringList &arguments) { ran << arguments.join(' '); });
        Settings settings;
        settings.study.weekKind[4] = planner::DayKind::Off;
        settings.weekStart[5] = QTime(8, 30);
        QVERIFY(reminders.sync(settings, false));
        QVERIFY(ran.isEmpty());
        QVERIFY(reminders.sync(settings, true));
        QCOMPARE(ran.size(), 3);
        const QString text = Reminders::timerText(settings);
        QVERIFY2(text.contains("OnCalendar=Mon,Tue,Wed,Thu,Sun *-*-* 19:00:00"), qPrintable(text));
        QVERIFY(text.contains("OnCalendar=Sat *-*-* 08:30:00"));
        QVERIFY(text.contains("OnCalendar=Mon,Tue,Wed,Thu,Sat,Sun *-*-* 21:00:00"));
        QVERIFY(reminders.sync(settings, true));
        QCOMPARE(ran.size(), 3);
        settings.notifyStudy = settings.notifyEvening = false;
        QVERIFY(reminders.sync(settings, true));
        QVERIFY(QDir(dir.path() + "/user").entryList(QDir::Files).isEmpty());

        settings.notifyStudy = settings.notifyEvening = true;
        const QDate monday(2026, 12, 21);
        QCOMPARE(reminders.due(settings, QDateTime(monday, QTime(19, 0))), Reminders::Study);
        reminders.given(Reminders::Study, QDateTime(monday, QTime(19, 0)));
        QCOMPARE(reminders.due(settings, QDateTime(monday, QTime(19, 5))), Reminders::None);
        QCOMPARE(reminders.due(settings, QDateTime(monday, QTime(21, 0))), Reminders::Evening);
        QCOMPARE(reminders.due(settings, QDateTime(monday, QTime(23, 30))), Reminders::None);
        QCOMPARE(reminders.due(settings, QDateTime(monday.addDays(4), QTime(19, 0))), Reminders::None);
    }

    void theTimerKeepsThePomodoro() {
        FixedClock clock(QDateTime(QDate(2026, 12, 21), QTime(19, 0)));
        StudyTimer timer(&clock);
        timer.setRhythm({25, 5, 15, 4, true, false});
        QSignalSpy ended(&timer, &StudyTimer::focusEnded), rested(&timer, &StudyTimer::breakEnded), nudged(&timer, &StudyTimer::nudge);
        timer.start(1, 1, "theory", 2, true);
        auto pass = [&](int secs) { clock.advance(secs); timer.poll(); };
        pass(600);
        timer.pause();
        pass(1000);  // paused time doesn't count, but is noticed once
        pass(1000);
        QCOMPARE(nudged.size(), 1);
        timer.toggle();
        pass(900);
        QCOMPARE(ended.size(), 1);
        QCOMPARE(timer.phaseName(), QString("break"));
        pass(300);
        QCOMPARE(rested.size(), 1);
        QCOMPARE(timer.phaseName(), QString("waiting"));
        timer.toggle();
        pass(1500);
        QVERIFY(timer.finished());
        QCOMPARE(timer.focusSecs(), 3000);
        timer.stop();
        QVERIFY(timer.resting());
        pass(300);
        QVERIFY(!timer.resting());
        // The fourth focus of the day earns the long break.
        timer.start(2, 1, "theory", 2, true);
        pass(1500);
        pass(300);
        timer.toggle();
        pass(1500);
        QCOMPARE(timer.phaseName(), QString("long_break"));
    }

    // The whole of a first day, from the keyboard, on the real window.
    void aFirstDayFromTheKeyboard() {
        // A temp language and theme, so the test never depends on the desktop's.
        QTemporaryDir dir;
        LanguageChoice language(dir.path() + "/state/language", dir.path() + "/language");
        Translator translator(language.file());
        QCoreApplication::installTranslator(&translator);
        Theme theme(dir.path());
        Roles roles(&theme);
        FixedClock clock(QDateTime(QDate(2026, 12, 21), QTime(19, 0)));
        Backend backend(dir.path() + "/data", &clock);
        backend.open();
        ScriptedAgent agent(QFINDTESTDATA("data/import"));
        struct : FilePicker {
            void openPdf() override {}
        } picker;
        Importer importer(&backend, &agent, &picker, dir.path() + "/data", &clock);

        ScriptedAgent examiner(QFINDTESTDATA("data/import"));
        Essays essays(&backend, &examiner, &clock);
        ScriptedAgent helper(QFINDTESTDATA("data/import"));
        Notebook notebook(&backend, &helper, &clock);
        qmlRegisterType<PdfPage>("Omastudy", 1, 0, "PdfPage");
        ScriptedAgent writer(QFINDTESTDATA("data/import"));
        Fetcher fetcher;
        Library library(&backend, &writer, &picker, &fetcher, dir.path() + "/data");
        QQmlApplicationEngine engine;
        QStringList warnings;
        connect(&engine, &QQmlEngine::warnings, this, [&](const QList<QQmlError> &errors) {
            for (const auto &error : errors)
                warnings << error.toString();
        });
        connect(&translator, &Translator::changed, &engine, &QQmlEngine::retranslate);
        connect(&translator, &Translator::changed, &backend, &Backend::refresh);
        for (const auto &[name, object] : std::initializer_list<std::pair<const char *, QObject *>>{
                 {"translator", &translator}, {"theme", &theme}, {"roles", &roles}, {"language", &language}, {"backend", &backend}})
            engine.rootContext()->setContextProperty(name, object);
        engine.rootContext()->setContextProperty("importer", &importer);
        engine.rootContext()->setContextProperty("essays", &essays);
        engine.rootContext()->setContextProperty("notebook", &notebook);
        engine.rootContext()->setContextProperty("library", &library);
        engine.rootContext()->setContextProperty("soundAvailable", true);
        engine.load(QUrl("qrc:/Main.qml"));
        QVERIFY(!engine.rootObjects().isEmpty());
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(window);
        QVERIFY(QTest::qWaitForWindowExposed(window));
        window->requestActivate();
        QVERIFY(QTest::qWaitForWindowActive(window));
        auto screen = [&] { return window->property("screen_").toString(); };
        auto type = [&](const QString &text) {
            for (const QChar c : text)
                c == '\n' ? QTest::keyClick(window, Qt::Key_Return) : QTest::keyClick(window, c.toLatin1());
        };
        auto key = [&](int code, Qt::KeyboardModifiers with = Qt::NoModifier) { QTest::keyClick(window, Qt::Key(code), with); };
        auto panel = [&](const char *name) { return window->findChild<QObject *>(name); };
        auto isOpen = [&](const char *name) { return panel(name)->property("opened").toBool(); };

        // Language, routine, plan. The kind of questions has no default.
        QCOMPARE(screen(), QString("welcome"));
        key(Qt::Key_Return, Qt::ControlModifier);
        key(Qt::Key_Return, Qt::ControlModifier);
        type("BACEN");
        key(Qt::Key_Return, Qt::ControlModifier);
        QCOMPARE(screen(), QString("welcome"));
        key(Qt::Key_Tab);
        key(Qt::Key_Right);
        key(Qt::Key_Right);
        key(Qt::Key_Return, Qt::ControlModifier);
        QCOMPARE(screen(), QString("syllabus"));
        QCOMPARE(backend.plan()["options"].toInt(), 5);

        // The syllabus, typed into the paste box. Digits and letters there are text.
        key(Qt::Key_V, Qt::ControlModifier);
        QTRY_VERIFY(isOpen("pastePanel"));
        type("# Portuguese\n1. Crasis\nAgreement\n# Software\nTests\nPatterns\n# Data\nSQL\nModels");
        key(Qt::Key_Return, Qt::ControlModifier);
        QTRY_VERIFY(!panel("pastePanel")->property("visible").toBool());
        QCOMPARE(backend.subjectRows()->count(), 3);
        QCOMPARE(backend.topicRows()->count(), 2);
        key(Qt::Key_Down);
        for (int i = 0; i < 4; ++i)
            type("+");
        QCOMPARE(backend.subjectRows()->at(1)["level"].toInt(), 4);
        type("n");
        QTRY_VERIFY(isOpen("itemPanel"));
        type("Microservices");
        key(Qt::Key_Return);
        QCOMPARE(backend.topicRows()->count(), 3);
        key(Qt::Key_Escape);
        QTRY_VERIFY(!panel("itemPanel")->property("visible").toBool());

        // Leaving builds the cycle and today.
        type("1");
        QCOMPARE(screen(), QString("today"));
        QCOMPARE(backend.cycle()["number"].toInt(), 1);
        QVERIFY(backend.todayRows()->count() > 2);

        // Study, log, undo.
        key(Qt::Key_Space);
        QVERIFY(backend.timer()->active());
        clock.advance(25 * 60);
        backend.timer()->poll();
        // The break counts down in sight, after the last focus too.
        auto shown = [&] { return window->findChild<QObject *>("time")->property("text").toString(); };
        QVERIFY(backend.timer()->finished());
        QCOMPARE(shown(), QString("05:00"));
        clock.advance(60);
        backend.timer()->poll();
        QCOMPARE(shown(), QString("04:00"));
        if (const QString shot = qEnvironmentVariable("SHOT"); !shot.isEmpty())
            window->grabWindow().save(shot);
        key(Qt::Key_Return);
        QTRY_VERIFY(isOpen("logPanel"));
        type("1");  // not a tab while the panel is open
        QCOMPARE(screen(), QString("today"));
        key(Qt::Key_Escape);
        QTRY_VERIFY(!panel("logPanel")->property("visible").toBool());
        QVERIFY(backend.timer()->active());
        key(Qt::Key_Return);
        QTRY_VERIFY(isOpen("logPanel"));
        key(Qt::Key_Return);
        QTRY_VERIFY(!panel("logPanel")->property("visible").toBool());
        if (backend.timer()->active())  // questions, to a subject known well, may ask for recall first
            QFAIL("the session wasn't saved");
        QCOMPARE(backend.today()["done"].toInt() > 0, true);
        key(Qt::Key_Z, Qt::ControlModifier);
        QCOMPARE(backend.today()["done"].toInt(), 0);

        // Every screen and panel, with nothing for QML to complain about.
        for (const char *name : {"2", "3", "4", "1"}) {
            type(name);
            QTest::qWait(20);
        }
        for (const auto &[code, name] : std::initializer_list<std::pair<const char *, const char *>>{
                 {"d", "taskPanel"}, {"r", "logPanel"}, {"t", "swapPanel"}, {"h", "hoursPanel"}, {"p", "plansPanel"}, {"?", "shortcutsPanel"}}) {
            type(code);
            QTRY_VERIFY2(isOpen(name), name);
            key(Qt::Key_Escape);
            QTRY_VERIFY2(!panel(name)->property("visible").toBool(), name);
        }
        type(",");
        QCOMPARE(screen(), QString("settings"));
        QVERIFY(language.choose("pt-BR"));
        QTRY_COMPARE(translator.language(), QString("pt-BR"));
        QCOMPARE(backend.cycle()["title"].toString(), QString("Volta 1"));
        key(Qt::Key_Escape);
        QCOMPARE(screen(), QString("today"));
        type("3");
        key(Qt::Key_Right);
        key(Qt::Key_Return);
        QCOMPARE(screen(), QString("topic"));
        type("e");
        QTRY_VERIFY(isOpen("itemPanel"));
        key(Qt::Key_Escape);
        QTRY_VERIFY(!panel("itemPanel")->property("visible").toBool());
        key(Qt::Key_Escape);
        key(Qt::Key_Escape);
        type("c");
        QCOMPARE(screen(), QString("setup"));
        key(Qt::Key_Escape);
        // A syllabus, from the pasted text to a plan.
        type("i");
        QCOMPARE(screen(), QString("import"));
        QFile syllabus(QFINDTESTDATA("data/import/edital.txt"));
        QVERIFY(syllabus.open(QIODevice::ReadOnly));
        QVERIFY(importer.openText(QString::fromUtf8(syllabus.readAll())));
        key(Qt::Key_Return);
        QTRY_COMPARE(importer.step(), QString("role"));
        type("2");  // leaves; the import waits
        QCOMPARE(screen(), QString("trail"));
        type("i");
        key(Qt::Key_Return);
        QTRY_COMPARE(importer.step(), QString("draft"));
        key(Qt::Key_Return, Qt::ControlModifier);
        QVERIFY(!panel("importPlanPanel")->property("visible").toBool());  // three things to settle
        for (int i = 0; i < 3; ++i) {
            type("u");
            key(i ? Qt::Key_Return : Qt::Key_Delete);
        }
        QCOMPARE(importer.view()["pending"].toInt(), 0);
        type("n");
        QTRY_VERIFY(isOpen("itemPanel"));
        type("Kafka");
        key(Qt::Key_Return);
        QTRY_VERIFY(!panel("itemPanel")->property("visible").toBool());
        key(Qt::Key_Return, Qt::ControlModifier);
        QTRY_VERIFY(isOpen("importPlanPanel"));
        key(Qt::Key_Return);
        QTRY_VERIFY(!panel("importPlanPanel")->property("visible").toBool());
        QCOMPARE(screen(), QString("syllabus"));
        QCOMPARE(importer.step(), QString("idle"));
        QCOMPARE(backend.subjectRows()->count(), 3);
        type("1");
        QVERIFY(backend.todayRows()->count() > 0);
        // A mock exam and a lesson, from the keyboard.
        type("4s");
        QCOMPARE(screen(), QString("mock"));
        key(Qt::Key_Return, Qt::ControlModifier);
        QCOMPARE(screen(), QString("mock"));  // nothing typed yet
        for (int i = 0; i < 12 && (!window->activeFocusItem() || window->activeFocusItem()->objectName() != "mock-correct"); ++i)
            key(Qt::Key_Tab);
        QCOMPARE(window->activeFocusItem()->objectName(), QString("mock-correct"));
        type("9");
        key(Qt::Key_Tab);
        type("1");
        key(Qt::Key_Return, Qt::ControlModifier);
        QCOMPARE(screen(), QString("progress"));
        QCOMPARE(backend.progress()["mocks"].toList().size(), 1);
        type("3b");
        QCOMPARE(screen(), QString("lessons"));
        type("n");
        QTRY_VERIFY(isOpen("lessonPanel"));
        type("Basics");
        key(Qt::Key_Return);
        QTRY_VERIFY(!panel("lessonPanel")->property("visible").toBool());
        type("n");
        QTRY_VERIFY(isOpen("lessonPanel"));
        type("Fractions");
        key(Qt::Key_Return);
        key(Qt::Key_Escape);
        QTRY_VERIFY(!panel("lessonPanel")->property("visible").toBool());
        QCOMPARE(backend.lessonRows()->count(), 2);
        key(Qt::Key_Down);
        key(Qt::Key_Return);
        QTRY_VERIFY(isOpen("lessonPanel"));
        key(Qt::Key_Escape);
        QTRY_VERIFY(!panel("lessonPanel")->property("visible").toBool());
        key(Qt::Key_Escape);
        // An essay: a prompt, the text, the question before sending, the marks.
        type("4d");
        QCOMPARE(screen(), QString("essays"));
        type("n");
        QTRY_VERIFY(isOpen("promptPanel"));
        type("Compare them.");
        key(Qt::Key_Return, Qt::ControlModifier);
        QTRY_COMPARE(screen(), QString("essay"));
        QTRY_VERIFY(!panel("promptPanel")->property("visible").toBool());
        QTRY_COMPARE(window->activeFocusItem()->objectName(), QString("essayText"));
        type("O sistema reune 1 2 3 n");  // letters and digits are text here
        QCOMPARE(essays.current()["body"].toString(), QString("O sistema reune 1 2 3 n"));
        key(Qt::Key_Return, Qt::ControlModifier);
        QTRY_VERIFY(isOpen("confirmPanel"));
        QVERIFY(examiner.asked.isEmpty());
        window->findChild<QObject *>("confirm")->metaObject()->invokeMethod(window->findChild<QObject *>("confirm"), "clicked");
        QTRY_VERIFY(essays.current()["marked"].toBool());
        QTRY_VERIFY(!panel("confirmPanel")->property("visible").toBool());
        type("n");
        QCOMPARE(essays.current()["version"].toInt(), 2);
        key(Qt::Key_Escape);
        key(Qt::Key_Escape);
        QCOMPARE(screen(), QString("essays"));
        type("m");
        QTRY_COMPARE(essays.rows()->count(), 3);
        key(Qt::Key_Escape);
        // The notebook: a question, a card, Claude's summary, and the review of it all.
        type("5");
        QCOMPARE(screen(), QString("notebook"));
        key(Qt::Key_Return);
        QTRY_VERIFY(isOpen("searchPanel"));
        key(Qt::Key_Return);
        QTRY_COMPARE(screen(), QString("notes"));
        QTRY_VERIFY(!panel("searchPanel")->property("visible").toBool());
        type("n");
        QTRY_VERIFY(isOpen("notePanel"));
        type("Which one?\nResposta: B");
        key(Qt::Key_Return, Qt::ControlModifier);
        QTRY_VERIFY(!panel("notePanel")->property("visible").toBool());
        QCOMPARE(notebook.rows()->count(), 1);
        type("g");
        QTRY_VERIFY(isOpen("askPanel"));
        key(Qt::Key_Return);
        QTRY_COMPARE(notebook.rows()->count(), 2);
        QTRY_VERIFY(!panel("askPanel")->property("visible").toBool());
        type("v");
        QCOMPARE(screen(), QString("study"));
        type("3");  // a rating here, and not a tab; but nothing is shown yet
        QCOMPARE(screen(), QString("study"));
        key(Qt::Key_Return);
        type("3");
        QCOMPARE(notebook.step()["kind"].toString(), QString("summary"));
        key(Qt::Key_Return);
        key(Qt::Key_Return);
        QCOMPARE(screen(), QString("notes"));
        key(Qt::Key_Return);
        QTRY_VERIFY(isOpen("notePanel"));
        key(Qt::Key_Escape);
        QTRY_VERIFY(!panel("notePanel")->property("visible").toBool());
        key(Qt::Key_Escape);
        // The material: asked for once with a question, then read and marked.
        type("5");
        key(Qt::Key_Return);
        type("l");
        QCOMPARE(screen(), QString("material"));
        type("g");
        QTRY_VERIFY(isOpen("confirmPanel"));
        window->findChild<QObject *>("confirm")->metaObject()->invokeMethod(window->findChild<QObject *>("confirm"), "clicked");
        QTRY_VERIFY(library.current()["has"].toBool());
        QTRY_VERIFY(!panel("confirmPanel")->property("visible").toBool());
        key(Qt::Key_Down);
        type("d");
        QCOMPARE(library.marks()->count(), 1);
        type("a");
        QTRY_VERIFY(isOpen("writePanel"));
        type("note me");
        key(Qt::Key_Return, Qt::ControlModifier);
        QTRY_VERIFY(!panel("writePanel")->property("visible").toBool());
        QCOMPARE(library.marks()->count(), 2);
        type("m");
        type("e");
        QTRY_COMPARE(library.marks()->count(), 3);
        QTest::qWait(50);
        key(Qt::Key_Escape);
        key(Qt::Key_Escape);
        for (const QSize &size : {QSize(700, 600), QSize(500, 520), QSize(1400, 900)}) {
            window->resize(size);
            for (const char *name : {"1", "2", "3", "4", "5"}) {
                type(name);
                QTest::qWait(20);
            }
        }

        QVERIFY2(warnings.isEmpty(), qPrintable(warnings.join('\n')));
        QCoreApplication::removeTranslator(&translator);
        QLocale::setDefault(QLocale::c());
    }
};

QTEST_MAIN(OmastudyTests)
#include "omastudy_tests.moc"
