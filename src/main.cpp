// omastudy — turns an exam syllabus into a plan for each day.

#include <QCommandLineParser>
#include <QDir>
#include <QDBusConnection>
#include <QFont>
#include <QGuiApplication>
#include <QStyleHints>
#include <QIcon>
#include <QKeySequence>
#include <QProcess>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTimer>
#include <QUrl>
#include <cstdio>

#include "backend.h"
#include "demo.h"
#include "languagechoice.h"
#include "notifier.h"
#include "essays.h"
#include "importer.h"
#include "mockreader.h"
#include "notebook.h"
#include "portalfilepicker.h"
#include "shelf.h"
#include "reminders.h"
#include "roles.h"
#include "singleinstance.h"
#include "barstatus.h"
#include "sleepwatch.h"
#include "theme.h"
#include "translator.h"

namespace {

QString dataFolder() {
    const QString chosen = qEnvironmentVariable("OMASTUDY_DATA_DIR");
    return !chosen.isEmpty() ? chosen : QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + "/omastudy";
}

// `omastudy remind`, from the timer. With the app open, the app says it;
// otherwise a copy of the database answers, so nothing of the day is written
// by a process nobody is looking at.
int remind(QGuiApplication &app, bool force) {
    if (SingleInstance::call("Remind"))
        return 0;
    const QString path = dataFolder() + "/omastudy.db";
    if (!QFile::exists(path))
        return 0;
    QTemporaryDir copy;
    SystemClock clock;
    try {
        Database source(path);
        source.open();
        source.copyTo(copy.filePath("omastudy.db"));
    } catch (const DatabaseError &error) {
        std::fprintf(stderr, "omastudy: %s\n", error.what());
        return 1;
    }
    Backend backend(copy.path(), &clock);
    backend.open();
    Reminders reminders = Reminders::standard();
    const Reminders::Kind kind = force ? Reminders::Evening : reminders.due(backend.currentSettings(), clock.now());
    const QString text = kind == Reminders::None ? QString() : backend.reminderText();
    if (text.isEmpty())
        return 0;
    if (!force)
        reminders.given(kind, clock.now());

    Notifier notifier;
    QObject::connect(&notifier, &Notifier::clicked, &app, [](const QString &token) {
        if (!token.isEmpty())
            qputenv("XDG_ACTIVATION_TOKEN", token.toUtf8());
        QProcess::startDetached(QCoreApplication::applicationFilePath(), {});
        QCoreApplication::quit();
    });
    QObject::connect(&notifier, &Notifier::closed, &app, &QCoreApplication::quit);
    QObject::connect(&notifier, &Notifier::failed, &app, [] { QCoreApplication::exit(1); });
    notifier.send(backend.reminderTitle(), text, backend.currentSettings().sound);
    // Long enough for a click, never for good.
    QTimer::singleShot(10 * 60 * 1000, &app, &QCoreApplication::quit);
    return app.exec();
}

} // namespace

int main(int argc, char *argv[]) {
    const QByteArray first = argc > 1 ? argv[1] : "";
    const bool windowless = first == "remind" || first == "--help" || first == "-h" || first == "--version" || first == "-v";
    // QGuiApplication aborts without a display, before it reads the arguments.
    if (windowless)
        qputenv("QT_QPA_PLATFORM", "offscreen");
    QGuiApplication app(argc, argv);
    // Qt moves 24 px a line and 3 lines a notch, which feels heavy next to a
    // browser; 5 lines is about what a web page moves.
    if (QGuiApplication::styleHints()->wheelScrollLines() < 5)
        QGuiApplication::styleHints()->setWheelScrollLines(5);
    app.setApplicationName("omastudy");
    app.setApplicationVersion("0.1.0");

    // Matches the window to omastudy.desktop, so the compositor (Wayland app_id)
    // and the launcher pick up the installed icon. The compiled-in copy covers
    // a run from build/, and needs qt6-svg's icon engine.
    app.setFont(QFont("monospace"));
    app.setDesktopFileName("omastudy");
    app.setWindowIcon(QIcon::fromTheme("omastudy", QIcon(":/omastudy.svg")));

    // `omarchy agent look app` draws the window offscreen; it presses keys, so
    // it gets made-up data and a clock that stands still.
    const bool look = qEnvironmentVariableIsSet("OMARCHY_LOOK_SCREENSHOT");

    LanguageChoice language(look ? QDir::tempPath() + "/omastudy-look-language-" + QString::number(app.applicationPid()) : QString());
    // Installed before anything is translated, and every qsTr() binding is
    // re-evaluated when the language changes.
    Translator translator(look ? QString() : language.file());
    app.installTranslator(&translator);

    QCommandLineParser parser;
    parser.setApplicationDescription("Turns an exam syllabus into a plan for each day.");
    parser.addHelpOption();
    parser.addVersionOption();
    parser.addPositionalArgument("command", "remind: notify if it is time to study, and leave.", "[remind]");
    QCommandLineOption now("now", "With remind: say it whatever the time is.");
    parser.addOption(now);
    parser.process(app);
    if (parser.positionalArguments().value(0) == "remind")
        return remind(app, parser.isSet(now));

    SingleInstance instance;
    if (!look && !instance.acquire()) {
        SingleInstance::call("Activate", {qEnvironmentVariable("XDG_ACTIVATION_TOKEN")});
        return 0;
    }

    QQuickStyle::setStyle("Material");
    Theme theme;
    Roles roles(&theme);

    QTemporaryDir demoFolder;
    FixedClock still(QDateTime(QDate(2026, 12, 23), QTime(20, 10)));
    SystemClock system;
    Clock *clock = look ? static_cast<Clock *>(&still) : &system;
    Backend backend(look ? demoFolder.path() : dataFolder(), clock);
    backend.open();
    if (look)
        fillDemo(backend, still, qgetenv("OMASTUDY_DEMO").constData());
    QObject::connect(&translator, &Translator::changed, &backend, &Backend::refresh);

    const QString scripted = look ? qEnvironmentVariable("OMASTUDY_IMPORT") : QString();
    auto allowCodex = [&backend] { Agent::codexAllowed = backend.currentSettings().codex; };
    allowCodex();
    QObject::connect(&backend, &Backend::settingsSaved, &backend, allowCodex);
    Agent claude;
    ScriptedAgent script(scripted);
    PortalFilePicker picker;
    Importer importer(&backend, look ? &script : &claude, &picker, look ? demoFolder.path() : dataFolder(), clock);
    if (!scripted.isEmpty())
        fillDemoImport(importer, scripted, !qEnvironmentVariableIsSet("OMASTUDY_IMPORT_ROLE"));
    QObject::connect(&translator, &Translator::changed, &importer, &Importer::refresh);

    Agent examiner;
    ScriptedAgent scriptedExaminer(scripted);
    Essays essays(&backend, look ? static_cast<Agent *>(&scriptedExaminer) : &examiner, clock);
    if (look)
        fillDemoEssays(essays, backend);
    QObject::connect(&translator, &Translator::changed, &essays, &Essays::refresh);

    Agent helper;
    ScriptedAgent scriptedHelper(scripted);
    Notebook notebook(&backend, look ? static_cast<Agent *>(&scriptedHelper) : &helper, clock);
    if (look)
        fillDemoNotebook(notebook, backend);
    QObject::connect(&translator, &Translator::changed, &notebook, &Notebook::refresh);

    // Three questions at once: a check of a hundred PDFs takes minutes, not an hour.
    Agent readers[3];
    ScriptedAgent scriptedReader(scripted);
    QList<Agent *> shelfAgents = look ? QList<Agent *>{&scriptedReader} : QList<Agent *>{&readers[0], &readers[1], &readers[2]};
    Shelf shelf(&backend, shelfAgents, &picker, clock);
    QObject::connect(&translator, &Translator::changed, &shelf, &Shelf::refresh);

    Agent mockAgent;
    ScriptedAgent scriptedMock(scripted);
    MockReader mockReader(look ? static_cast<Agent *>(&scriptedMock) : &mockAgent, &picker);

    QQmlApplicationEngine engine;
    QObject::connect(&translator, &Translator::changed, &engine, &QQmlEngine::retranslate);
    engine.rootContext()->setContextProperty("translator", &translator);
    engine.rootContext()->setContextProperty("theme", &theme);
    engine.rootContext()->setContextProperty("roles", &roles);
    engine.rootContext()->setContextProperty("language", &language);
    engine.rootContext()->setContextProperty("backend", &backend);
    engine.rootContext()->setContextProperty("importer", &importer);
    engine.rootContext()->setContextProperty("mockReader", &mockReader);
    engine.rootContext()->setContextProperty("essays", &essays);
    engine.rootContext()->setContextProperty("notebook", &notebook);
    engine.rootContext()->setContextProperty("shelf", &shelf);
    engine.rootContext()->setContextProperty("soundAvailable", !Notifier::soundFile().isEmpty());
    engine.load(QUrl("qrc:/Main.qml"));
    if (engine.rootObjects().isEmpty())
        return 1;
    auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst());
    QObject::connect(&app, &QCoreApplication::aboutToQuit, &backend, &Backend::shutdown);
    BarStatus bar(&backend, look ? QString() : BarStatus::standardPath());
    QObject::connect(&app, &QCoreApplication::aboutToQuit, &bar, [&bar] { bar.write(false); });
    QObject::connect(&instance, &SingleInstance::toggled, &backend, [&backend] {
        if (backend.timer()->active())
            backend.timer()->toggle();
    });

    Notifier notifier;
    SleepWatch sleep;
    if (!look) {
        auto raise = [window](const QString &token) {
            if (!token.isEmpty())
                qputenv("XDG_ACTIVATION_TOKEN", token.toUtf8());
            window->show();
            window->raise();
            window->requestActivate();
        };
        QObject::connect(&instance, &SingleInstance::activated, window, raise);
        QObject::connect(&notifier, &Notifier::clicked, window, raise);
        QObject::connect(&backend, &Backend::notify, &notifier, &Notifier::send);
        QObject::connect(&notebook, &Notebook::notify, &notifier, [window, &notifier](const QString &title, const QString &body, bool sound) {
            if (!window->isActive())
                notifier.send(title, body, sound);
        });
        QObject::connect(&essays, &Essays::notify, &notifier, [window, &notifier](const QString &title, const QString &body, bool sound) {
            if (!window->isActive())
                notifier.send(title, body, sound);
        });
        QObject::connect(&shelf, &Shelf::notify, &notifier, [window, &notifier](const QString &title, const QString &body, bool sound) {
            if (!window->isActive())
                notifier.send(title, body, sound);
        });
        QObject::connect(&importer, &Importer::notify, &notifier, [window, &notifier](const QString &title, const QString &body, bool sound) {
            if (!window->isActive())
                notifier.send(title, body, sound);
        });
        QObject::connect(&sleep, &SleepWatch::sleeping, &backend, [&] { backend.timer()->pause(); });
        QObject::connect(&sleep, &SleepWatch::woke, &backend, &Backend::dayMayHaveTurned);
        QObject::connect(&instance, &SingleInstance::reminded, &backend, [&] {
            Reminders reminders = Reminders::standard();
            const Reminders::Kind kind = reminders.due(backend.currentSettings(), clock->now());
            const QString text = kind == Reminders::None ? QString() : backend.reminderText();
            if (text.isEmpty())
                return;
            reminders.given(kind, clock->now());
            notifier.send(backend.reminderTitle(), text, backend.currentSettings().sound);
        });
        // The timer belongs to the real data, not to a folder under test.
        if (!qEnvironmentVariableIsSet("OMASTUDY_DATA_DIR")) {
            auto sync = [&backend] {
                if (backend.database() && !Reminders::standard().sync(backend.currentSettings(), backend.hasPlan()))
                    qWarning("Can't write the reminder's timer");
            };
            static bool planned = backend.hasPlan();
            QObject::connect(&backend, &Backend::settingsSaved, &backend, sync);
            QObject::connect(&backend, &Backend::changed, &backend, [&backend, sync] {
                if (planned != backend.hasPlan()) {
                    planned = backend.hasPlan();
                    sync();
                }
            });
            QTimer::singleShot(1000, &backend, sync);
        }
    }

    // `omarchy agent look app` runs the app offscreen with these set, to see
    // the window without a display: size it to OMARCHY_LOOK_SIZE when given,
    // press the keys in OMARCHY_LOOK_KEYS through the window's Shortcuts,
    // save it once it has settled, and quit.
    if (const QString shot = qEnvironmentVariable("OMARCHY_LOOK_SCREENSHOT"); !shot.isEmpty()) {
        const QStringList size = qEnvironmentVariable("OMARCHY_LOOK_SIZE").split('x');
        if (window && size.size() == 2)
            window->resize(size[0].toInt(), size[1].toInt());
        const QStringList keys = qEnvironmentVariable("OMARCHY_LOOK_KEYS").split(' ', Qt::SkipEmptyParts);
        for (int i = 0; i < keys.size(); ++i) {
            QTimer::singleShot(800 + i * 300, &app, [&engine, key = QKeySequence(keys[i])] {
                for (QObject *shortcut : engine.rootObjects().constFirst()->findChildren<QObject *>()) {
                    if (shortcut->inherits("QQuickShortcut")
                        && shortcut->property("enabled").toBool()
                        && QKeySequence(shortcut->property("sequence").toString()) == key) {
                        QMetaObject::invokeMethod(shortcut, "activated");
                        break;
                    }
                }
            });
        }
        const int delay = qEnvironmentVariableIsSet("OMARCHY_LOOK_DELAY_MS") ? qEnvironmentVariableIntValue("OMARCHY_LOOK_DELAY_MS") : 1500;
        QTimer::singleShot(800 + keys.size() * 300 + delay, &app, [window, shot, language = language.file()] {
            if (window)
                window->grabWindow().save(shot);
            QFile::remove(language);
            QCoreApplication::quit();
        });
    }

    return app.exec();
}
