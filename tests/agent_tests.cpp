#include "agent.h"

#include <QDateTime>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

// Claude, Codex and Omarchy's meter are scripts here: nobody's plan is used.
class AgentTests : public QObject {
    Q_OBJECT

    std::unique_ptr<QTemporaryDir> dir;
    QByteArray path, state;

    void script(const QString &name, const QString &body) {
        QFile file(dir->path() + "/bin/" + name);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write(("#!/bin/bash\necho \"" + name + " $*\" >> \"" + dir->path() + "/calls\"\n" + body + "\n").toUtf8());
        file.setPermissions(QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
    }
    void claude(const QString &body) {
        script("claude", "if [[ $1 == auth ]]; then echo '{\"loggedIn\":true,\"authMethod\":\"claude.ai\"}'; exit 0; fi\ncat >/dev/null\n" + body);
    }
    void codex(const QString &body, const QString &login = "Logged in using ChatGPT") {
        script("codex", "if [[ $1 == login ]]; then echo '" + login + "' >&2; exit 0; fi\ncat > \"" + dir->path() + "/sent\"\nwhile [[ $# -gt 0 ]]; do [[ $1 == -o ]] && out=$2; shift; done\n" + body);
    }
    void meter(const QString &agent, double session, double weekly, qint64 age = 60, qint64 resetsIn = 3600) {
        const qint64 now = QDateTime::currentSecsSinceEpoch();
        const QString turns = QDateTime::fromSecsSinceEpoch(now + resetsIn).toUTC().toString(Qt::ISODate);
        QFile file(dir->path() + "/state/omarchy/agents/usage/" + agent + ".json");
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write(QJsonDocument(QJsonObject{{"limitsFetchedAt", (now - age) * 1000}, {"limits", QJsonArray{QJsonObject{{"label", "Session (5-hour)"}, {"percent", session}, {"resetsAt", turns}},
                                                                                                          QJsonObject{{"label", "Weekly (7-day)"}, {"percent", weekly}, {"resetsAt", turns}},
                                                                                                          QJsonObject{{"label", "One model"}, {"percent", agent == "claude" ? 1. : 0.}, {"resetsAt", turns}}}}}).toJson());
    }
    QString calls() const {
        QFile file(dir->path() + "/calls");
        QStringList out;
        if (file.open(QIODevice::ReadOnly))
            for (const QString &line : QString::fromUtf8(file.readAll()).split('\n', Qt::SkipEmptyParts))
                if (const QString name = line.section(' ', 0, 0), first = line.section(' ', 1, 1); first != "auth" && first != "login")
                    out << (name.startsWith("omarchy") ? "meter" : name);
        return out.join(' ');
    }
    static QString said(const char *who) {
        return QString("echo '{\"type\":\"result\",\"is_error\":false,\"structured_output\":{\"who\":\"%1\"}}'").arg(who);
    }
    static QString wrote(const char *who) {
        return QString("echo '{\"type\":\"item.completed\",\"item\":{\"type\":\"agent_message\"}}'\necho '{\"who\":\"%1\"}' > \"$out\"\necho '{\"type\":\"turn.completed\"}'").arg(who);
    }
    const QString Spent = "echo '{\"type\":\"rate_limit_event\",\"rate_limit_info\":{\"status\":\"rejected\",\"resetsAt\":1900000000}}'\necho '{\"type\":\"result\",\"is_error\":true,\"result\":\"hit your limit\"}'\nexit 1";

    // Who answered, or "!" and why nobody did.
    QString ask(bool search = false, int *notes = nullptr) {
        QFile::remove(dir->path() + "/calls");
        Agent agent;
        QString out;
        QSignalSpy said(&agent, &Agent::note);
        connect(&agent, &Agent::answered, this, [&](const QJsonObject &answer) { out = answer["who"].toString(); });
        connect(&agent, &Agent::failed, this, [&](const QString &code, qint64 at, const QString &) { out = "!" + code + (at ? "@" + QString::number(at) : QString()); });
        agent.ask({"sonnet", "low", "SISTEMA", "PEDIDO", "{\"type\":\"object\"}", 1, search});
        [&] { QTRY_VERIFY_WITH_TIMEOUT(!out.isEmpty(), 15000); }();
        if (notes)
            *notes = said.size();
        return out;
    }

private slots:
    void initTestCase() {
        path = qgetenv("PATH");
        state = qgetenv("XDG_STATE_HOME");
    }
    void init() {
        dir = std::make_unique<QTemporaryDir>();
        QDir().mkpath(dir->path() + "/bin");
        QDir().mkpath(dir->path() + "/state/omarchy/agents/usage");
        qputenv("PATH", (dir->path() + "/bin:/usr/bin:/bin").toUtf8());
        qputenv("XDG_STATE_HOME", (dir->path() + "/state").toUtf8());
        claude(said("claude"));
        codex(wrote("codex"));
        script("omarchy-agent-usage-update", "exit 1");
        meter("codex", .1, .1);
        Agent::codexAllowed = true;
    }
    void cleanup() {
        qputenv("PATH", path);
        state.isNull() ? qunsetenv("XDG_STATE_HOME") : qputenv("XDG_STATE_HOME", state);
    }

    void claudeAnswersUntilItsPlanIsNearlyUsedUp() {
        int notes = 0;
        meter("claude", .5, .9);
        QCOMPARE(ask(false, &notes), QString("claude"));  // 90% isn't over 90%
        QCOMPARE(calls(), QString("claude"));             // the meter is fresh
        QCOMPARE(notes, 0);
        meter("claude", .93, .2);
        QCOMPARE(ask(false, &notes), QString("codex"));
        QCOMPARE(calls(), QString("codex"));
        QCOMPARE(notes, 1);
        meter("claude", .1, .97);  // the week counts as much
        QCOMPARE(ask(), QString("codex"));
        meter("claude", .97, .97, 60, -10);  // but not once it has turned
        QCOMPARE(ask(), QString("claude"));
        Agent::codexAllowed = false;
        meter("claude", .97, .2);
        QCOMPARE(ask(), QString("claude"));
    }

    void theMeterIsReadAgainWhenOld() {
        meter("claude", .5, .1, 1200);
        QCOMPARE(ask(), QString("claude"));
        QCOMPARE(calls(), QString("claude"));  // far from the limit, half an hour is fine
        meter("claude", .8, .1, 1200);
        QCOMPARE(ask(), QString("claude"));
        QCOMPARE(calls(), QString("meter claude"));
        // What the new reading says is what counts.
        const QString record = dir->path() + "/state/omarchy/agents/usage/claude.json";
        meter("claude", .95, .1, 5);
        QFile::rename(record, dir->path() + "/next.json");
        meter("claude", .8, .1, 1200);
        script("omarchy-agent-usage-update", "cp '" + dir->path() + "/next.json' '" + record + "'");
        QCOMPARE(ask(), QString("codex"));
        // With a meter that says nothing, Claude it is.
        QFile::remove(record);
        script("omarchy-agent-usage-update", "exit 1");  // removed, the desktop's own would answer
        QCOMPARE(ask(), QString("claude"));
    }

    void eachStandsInForTheOther() {
        int notes = 0;
        meter("claude", .5, .1);
        claude(Spent);
        QCOMPARE(ask(false, &notes), QString("codex"));  // it ran out on the way
        QCOMPARE(calls(), QString("claude codex"));
        QCOMPARE(notes, 1);
        codex("exit 1");
        QCOMPARE(ask(), QString("!limit@1900000000"));
        QCOMPARE(calls(), QString("claude codex"));  // no going round in circles
        claude(said("claude"));
        meter("claude", .95, .1);
        QCOMPARE(ask(), QString("claude"));  // Codex failed, and there is a little left
        QCOMPARE(calls(), QString("codex claude"));
        claude(Spent);
        QCOMPARE(ask(), QString("!limit@1900000000"));
        QCOMPARE(calls(), QString("codex claude"));
        // Another kind of trouble is Claude's own.
        meter("claude", .5, .1);
        claude("echo '{\"type\":\"result\",\"is_error\":true,\"result\":\"overloaded\"}'; exit 1");
        codex(wrote("codex"));
        QCOMPARE(ask(), QString("!network"));
        QCOMPARE(calls(), QString("claude"));
    }

    void codexHasNoHands() {
        meter("claude", .95, .1);
        codex("echo '{\"type\":\"item.started\",\"item\":{\"type\":\"command_execution\"}}'\n" + wrote("codex"));
        QCOMPARE(ask(), QString("claude"));
        codex("echo '{\"type\":\"item.started\",\"item\":{\"type\":\"web_search\"}}'\n" + wrote("codex"));
        QCOMPARE(ask(), QString("claude"));
        QCOMPARE(ask(true), QString("codex"));  // only when it was asked to search
        QFile sent(dir->path() + "/sent"), called(dir->path() + "/calls");
        QVERIFY(sent.open(QIODevice::ReadOnly) && called.open(QIODevice::ReadOnly));
        QCOMPARE(sent.readAll(), QByteArray("SISTEMA\n\nPEDIDO"));
        const QByteArray flags = called.readAll();
        for (const char *flag : {"--ephemeral", "--ignore-user-config", "-s read-only", "--disable shell_tool", "--disable unified_exec", "web_search=\"live\""})
            QVERIFY2(flags.contains(flag), flag);
    }

    void onlyThePlanWillDo() {
        meter("claude", .95, .1);
        codex(wrote("codex"), "Logged in using an API key");
        QCOMPARE(ask(), QString("claude"));
        QVERIFY(!calls().contains("codex"));
        codex(wrote("codex"));
        meter("codex", .95, .1);  // as full as the other
        QCOMPARE(ask(), QString("claude"));
        QCOMPARE(calls(), QString("claude"));
        QFile::remove(dir->path() + "/bin/codex");
        QCOMPARE(calls(), QString("claude"));
    }

    void cancellingIsTheEndOfIt() {
        meter("claude", .95, .1);
        codex("sleep 20");
        Agent agent;
        QSignalSpy answered(&agent, &Agent::answered), failed(&agent, &Agent::failed);
        agent.ask({"sonnet", "low", "", "", "{}", 1, false});
        QTRY_VERIFY(calls().contains("codex"));
        agent.cancel();
        QTest::qWait(400);
        QCOMPARE(answered.size() + failed.size(), 0);
        QCOMPARE(calls(), QString("codex"));
    }

    // The real Codex, by hand: OMASTUDY_REAL=1. A little of its plan.
    void theRealCodex() {
        if (!qEnvironmentVariableIsSet("OMASTUDY_REAL"))
            return;
        qputenv("PATH", path);
        meter("claude", .95, .1);
        auto resource = [](const QString &name) {
            QFile file(QFINDTESTDATA("../src/ai") + "/" + name);
            return file.open(QIODevice::ReadOnly) ? QString::fromUtf8(file.readAll()) : QString();
        };
        for (const auto &[model, task, text, search] : std::initializer_list<std::tuple<QString, QString, QString, bool>>{
                 {"opus", "syllabus", "CARGO: Analista de Sistemas", false}, {"sonnet", "overview", "ÁREA PREFERIDA: desenvolvimento de software", false}}) {
            QFile document(QFINDTESTDATA("data/import/edital.txt"));
            QVERIFY(document.open(QIODevice::ReadOnly));
            Agent agent;
            QJsonObject answer;
            QString trouble;
            QStringList notes;
            connect(&agent, &Agent::note, this, [&](const QString &note) { notes << note; });
            connect(&agent, &Agent::answered, this, [&](const QJsonObject &one) { answer = one; });
            connect(&agent, &Agent::failed, this, [&](const QString &code, qint64, const QString &detail) { trouble = code + ' ' + detail; });
            QElapsedTimer time;
            time.start();
            agent.ask({model, "medium", resource("system.txt"), "TAREFA: " + task + ", versão 1\n" + text + '\n' + resource(task + ".txt") + "<<<DOCUMENTO a1>>>\n[[PÁGINA 1]]\n" + QString::fromUtf8(document.readAll()).replace('\f', "\n[[PÁGINA 2]]\n") + "\n<<<FIM DOCUMENTO a1>>>\n",
                       resource(task + ".json"), 5, search});
            QTRY_VERIFY_WITH_TIMEOUT(!answer.isEmpty() || !trouble.isEmpty(), 290000);
            qInfo().noquote() << task << time.elapsed() / 1000 << "s" << trouble << notes << QJsonDocument(answer).toJson(QJsonDocument::Compact).left(1200);
        }
    }
};

QTEST_GUILESS_MAIN(AgentTests)
#include "agent_tests.moc"
