#include "agent.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QLocale>
#include <QStandardPaths>
#include <QtMath>
#include <csignal>
#include <sys/prctl.h>
#include <unistd.h>

namespace {

constexpr int Fresh = 600, Recent = 1800;  // seconds the meter's word is good for
constexpr double Calm = .7;

QString program(const QString &name = "claude") {
    // The one on the PATH: Omarchy puts there the account in use.
    const QString found = QStandardPaths::findExecutable(name);
    return !found.isEmpty() ? found : QStandardPaths::findExecutable(name, {QDir::homePath() + "/.local/bin", "/usr/bin"});
}

QProcessEnvironment cleanEnvironment() {
    QProcessEnvironment clean = QProcessEnvironment::systemEnvironment();
    // A forgotten API key would be charged for.
    for (const QString &name : clean.keys())
        if ((name.startsWith("CLAUDE") || name.startsWith("ANTHROPIC") || name.startsWith("OPENAI") || name.startsWith("CODEX"))
            && name != "CLAUDE_CONFIG_DIR" && name != "CODEX_HOME")
            clean.remove(name);
    clean.insert("CLAUDE_CODE_DISABLE_NONESSENTIAL_TRAFFIC", "1");
    clean.insert("CLAUDE_CODE_DISABLE_AUTO_MEMORY", "1");
    // Otherwise an @path in a document would be read from the disk.
    clean.insert("CLAUDE_CODE_DISABLE_FILE_MENTIONS", "1");
    return clean;
}

} // namespace

Agent::~Agent() { stop(); }

// In a session of its own, so that stopping it stops what it started, and
// gone if the app dies.
QProcess *Agent::process(const QString &program, const QStringList &arguments) {
    auto *process = new QProcess(this);
    process->setProgram(program);
    process->setArguments(arguments);
    process->setProcessEnvironment(cleanEnvironment());
    process->setWorkingDirectory(m_folder->path());
    process->setChildProcessModifier([] {
        ::setsid();
        ::prctl(PR_SET_PDEATHSIG, SIGTERM);
    });
    return process;
}

void Agent::ask(const Request &request) {
    stop();
    m_request = request;
    m_resumeAt = 0;
    m_codexTried = m_claudeTried = false;
    if (codexReady())
        measure();
    else
        start(Claude);
}

bool Agent::codexReady() const {
    if (!codexAllowed || m_codexTried || program("codex").isEmpty())
        return false;
    const auto used = usage("codex", QDateTime::currentSecsSinceEpoch());
    return !used || used->used <= Nearly;
}

std::optional<Agent::Usage> Agent::usage(const QString &agent, qint64 now) {
    const QString state = qEnvironmentVariable("XDG_STATE_HOME", QDir::homePath() + "/.local/state");
    QFile file(state + "/omarchy/agents/usage/" + agent + ".json");
    if (!file.open(QIODevice::ReadOnly))
        return {};
    const QJsonObject record = QJsonDocument::fromJson(file.readAll()).object();
    // Seconds, milliseconds or a date: the record has had them all.
    auto time = [](const QJsonValue &value) { return value.isDouble() ? value.toInteger() / (value.toDouble() > 1e11 ? 1000 : 1) : QDateTime::fromString(value.toString(), Qt::ISODate).toSecsSinceEpoch(); };
    const qint64 taken = time(record["limitsFetchedAt"].isNull() || record["limitsFetchedAt"].isUndefined() ? record["updatedAt"] : record["limitsFetchedAt"]);
    if (taken <= 0)
        return {};
    std::optional<Usage> out;
    for (const QJsonValue &value : record["limits"].toArray()) {
        const QJsonObject one = value.toObject();
        // A window that has turned since then starts from nothing. One for a
        // single model isn't the whole plan.
        const QString label = one["label"].toString(), reset = one["resetsAt"].toString();
        if (!one["percent"].isDouble() || (agent == "claude" && !label.startsWith("Session") && !label.startsWith("Weekly (")))
            continue;
        const qint64 turns = reset.isEmpty() ? 0 : time(reset);
        const double used = turns > 0 && turns <= now ? 0 : one["percent"].toDouble();
        out = Usage{qMax(out ? out->used : 0., used), qMax<qint64>(0, now - taken)};
    }
    return out;
}

// The meter is Omarchy's, which knows how to ask; here it is only told to look
// again when what it last wrote is old and wasn't far from the limit.
void Agent::measure() {
    const auto known = usage("claude", QDateTime::currentSecsSinceEpoch());
    const QString meter = program("omarchy-agent-usage-update");
    if (meter.isEmpty() || (known && (known->age < Fresh || (known->age < Recent && known->used < Calm))))
        return choose();
    m_folder = std::make_unique<QTemporaryDir>();
    m_process = process(meter, {"--limits-only", "claude"});
    auto done = [this, meter = m_process] {
        if (m_process != meter)
            return;
        m_process = nullptr;
        meter->deleteLater();
        m_timeout.stop();
        choose();
    };
    connect(m_process, &QProcess::errorOccurred, this, [done](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart)
            done();
    });
    connect(m_process, &QProcess::finished, this, done);
    m_timeout.disconnect();
    m_timeout.setSingleShot(true);
    connect(&m_timeout, &QTimer::timeout, this, [this] {
        stop();
        choose();
    });
    m_timeout.start(20000);
    m_process->start();
}

void Agent::choose() {
    const auto known = usage("claude", QDateTime::currentSecsSinceEpoch());
    if (!known || known->used <= Nearly)
        return start(Claude);
    emit note(tr("Claude's plan is at %1%: Codex answers this one.").arg(qFloor(known->used * 100)));
    start(Codex);
}

// Codex only stands in: what goes wrong with it goes back to Claude, and
// Claude's own limit goes to Codex. Each has one try.
bool Agent::passOn(const QString &code) {
    if (m_who == Codex && !m_claudeTried) {
        start(Claude);
        return true;
    }
    if (m_who == Claude && code == "limit" && codexReady()) {
        emit note(tr("Claude's plan reached its limit: Codex answers this one."));
        start(Codex);
        return true;
    }
    return false;
}

void Agent::start(Who who) {
    stop();
    m_who = who;
    (who == Codex ? m_codexTried : m_claudeTried) = true;
    m_buffer.clear();
    m_errors.clear();
    m_result = {};
    m_trouble.clear();
    m_turnDone = false;
    if (program(who == Codex ? "codex" : "claude").isEmpty())
        return fail("missing");
    const QString runtime = QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation);
    m_folder = std::make_unique<QTemporaryDir>((runtime.isEmpty() ? QDir::tempPath() : runtime) + "/omastudy-XXXXXX");
    if (!m_folder->isValid())
        return fail("network", m_folder->errorString());
    m_timeout.setSingleShot(true);
    m_timeout.disconnect();
    connect(&m_timeout, &QTimer::timeout, this, [this] { fail("timeout"); });
    m_timeout.start(m_request.minutes * 60 * 1000);
    checkLogin();
}

// Only these two fields are read: the answer also has the user's address.
void Agent::checkLogin() {
    m_process = m_who == Codex ? process(program("codex"), {"login", "status"}) : process(program(), {"auth", "status"});
    connect(m_process, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart)
            fail("missing");
    });
    connect(m_process, &QProcess::finished, this, [this](int code) {
        const QByteArray said = m_process->readAllStandardOutput() + m_process->readAllStandardError();
        const QJsonObject status = QJsonDocument::fromJson(said).object();
        m_process->deleteLater();
        m_process = nullptr;
        if (code == 127)
            fail("missing");
        else if (m_who == Codex)
            // An API key would be charged for; only the user's plan will do.
            code == 0 && said.contains("using ChatGPT") ? runCodex() : fail("login");
        else if (!status["loggedIn"].toBool())
            fail("login");
        else if (status["authMethod"].toString() != "claude.ai")
            fail("api_key");
        else
            run();
    });
    m_process->start();
}

QStringList Agent::copyImages() {
    QStringList copied;
    for (int i = 0; i < m_request.images.size(); ++i) {
        const QString to = m_folder->filePath(QString("page-%1.png").arg(i + 1, 3, 10, QChar('0')));
        if (QFile::exists(to) || QFile::copy(m_request.images[i], to))
            copied << to;
    }
    return copied;
}

void Agent::run() {
    QFile system(m_folder->filePath("system.txt"));
    if (!system.open(QIODevice::WriteOnly) || system.write(m_request.system.toUtf8()) < 0)
        return fail("network", system.errorString());
    system.close();
    // With pictures it may read files, those of its own folder only.
    const QStringList images = copyImages();
    QString tools = m_request.search ? "WebSearch" : "", allowed = tools;
    QString prompt = m_request.prompt;
    if (!images.isEmpty()) {
        tools = "Read";
        allowed = "Read(/" + m_folder->path() + "/**)";
        prompt += "\nIMAGENS DAS PÁGINAS (leia cada uma com a ferramenta Read):\n" + images.join('\n') + "\n";
    }
    m_process = process(program(), {"-p", "--output-format", "stream-json", "--verbose", "--model", m_request.model, "--effort", m_request.effort,
                         "--safe-mode", "--restricted", "--setting-sources", "", "--strict-mcp-config", "--disable-slash-commands",
                         "--no-chrome", "--tools", tools, "--permission-mode", "dontAsk", "--permission-prompts", "none",
                         "--allowedTools", allowed, "--no-session-persistence", "--system-prompt-file", system.fileName(), "--json-schema", m_request.schema});
    connect(m_process, &QProcess::readyReadStandardOutput, this, &Agent::read);
    connect(m_process, &QProcess::readyReadStandardError, this, [this] { m_errors += m_process->readAllStandardError(); });
    connect(m_process, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart)
            fail("missing");
    });
    connect(m_process, &QProcess::finished, this, &Agent::finish);
    m_process->start();
    m_process->write(prompt.toUtf8());
    m_process->closeWriteChannel();
}

// The flags leave it nothing but its voice: no shell, no files, no memory, no
// settings of the user's (ia.md, I5).
void Agent::runCodex() {
    QFile schema(m_folder->filePath("schema.json"));
    if (!schema.open(QIODevice::WriteOnly) || schema.write(m_request.schema.toUtf8()) < 0)
        return fail("network", schema.errorString());
    schema.close();
    const bool light = m_request.model != "opus";
    QStringList arguments{"exec", "--json", "--ephemeral", "--ignore-user-config", "--ignore-rules", "--skip-git-repo-check", "-s", "read-only", "-C", m_folder->path(),
                          "-c", "model_reasoning_effort=\"medium\"", "-c", m_request.search ? "web_search=\"live\"" : "web_search=\"disabled\"",
                          "-c", "project_doc_max_bytes=0", "-c", "approval_policy=\"never\""};
    for (const char *feature : {"shell_tool", "unified_exec", "apps", "plugins", "remote_plugin", "hooks", "multi_agent", "browser_use", "browser_use_external",
                                "in_app_browser", "computer_use", "image_generation", "view_image", "memories", "goals", "tool_suggest", "sleep_tool"})
        arguments << "--disable" << feature;
    // For the heavier work, whatever model the plan has as its standard.
    if (light)
        arguments << "-m" << "gpt-6-luna";
    for (const QString &image : copyImages())
        arguments << "-i" << image;
    arguments << "--output-schema" << schema.fileName() << "-o" << m_folder->filePath("answer.json") << "-";
    m_process = process(program("codex"), arguments);
    connect(m_process, &QProcess::readyReadStandardOutput, this, &Agent::read);
    connect(m_process, &QProcess::readyReadStandardError, this, [this] { m_errors += m_process->readAllStandardError(); });
    connect(m_process, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart)
            fail("missing");
    });
    connect(m_process, &QProcess::finished, this, &Agent::finish);
    m_process->start();
    m_process->write((m_request.system + "\n\n" + m_request.prompt).toUtf8());
    m_process->closeWriteChannel();
}

void Agent::codexLine(const QJsonObject &event) {
    const QString type = event["type"].toString();
    if (type.startsWith("item.")) {
        // As with Claude, whoever reads an untrusted document can't act.
        const QString item = event["item"].toObject()["type"].toString();
        if (item != "agent_message" && item != "reasoning" && item != "error" && !(m_request.search && item == "web_search"))
            fail("outdated", "tools");
    } else if (type == "turn.completed") {
        m_turnDone = true;
    }
}

void Agent::read() {
    m_buffer += m_process->readAllStandardOutput();
    for (int end = m_buffer.indexOf('\n'); end >= 0 && m_process; end = m_buffer.indexOf('\n')) {
        const QByteArray one = m_buffer.left(end);
        m_buffer.remove(0, end + 1);
        line(one);
    }
}

void Agent::line(const QByteArray &text) {
    const QJsonObject event = QJsonDocument::fromJson(text).object();
    if (m_who == Codex)
        return codexLine(event);
    const QString type = event["type"].toString();
    if (type == "system" && event["subtype"] == "init") {
        // The document is untrusted, so whoever reads it can't have hands.
        bool clean = event["mcp_servers"].toArray().isEmpty();
        for (const QJsonValue &tool : event["tools"].toArray())
            clean = clean && (tool.toString() == "StructuredOutput" || (m_request.search && tool.toString() == "WebSearch"));
        if (!clean)
            fail("outdated", "tools");
    } else if (type == "rate_limit_event") {
        const QJsonObject info = event["rate_limit_info"].toObject();
        if (const QString status = info["status"].toString(); !status.isEmpty() && !status.startsWith("allowed")) {
            m_trouble = "limit";
            m_resumeAt = info["resetsAt"].toInteger();
        }
    } else if (type == "result") {
        m_result = event;
    }
}

void Agent::finish(int exitCode) {
    if (!m_process)
        return;
    read();
    if (!m_process)
        return;
    if (!m_buffer.isEmpty())
        line(m_buffer);
    if (!m_process)
        return;
    m_errors += m_process->readAllStandardError();
    if (m_who == Codex) {
        QFile file(m_folder->filePath("answer.json"));
        const QJsonDocument answer = file.open(QIODevice::ReadOnly) ? QJsonDocument::fromJson(file.readAll()) : QJsonDocument();
        if (exitCode || !m_turnDone || !answer.isObject())
            return fail("answer", QString::fromUtf8(m_errors).simplified().left(500));
        m_timeout.stop();
        m_process->deleteLater();
        m_process = nullptr;
        m_folder.reset();
        emit answered(answer.object());
        return;
    }
    const QJsonObject result = m_result;  // const: reading a missing key must not add it
    const QJsonValue answer = result["structured_output"];
    // A failure too says "success" in its subtype; only these two tell.
    if (exitCode == 0 && !result["is_error"].toBool() && answer.isObject()) {
        m_timeout.stop();
        m_process->deleteLater();
        m_process = nullptr;
        m_folder.reset();
        emit answered(answer.toObject());
        return;
    }
    const QString said = result["api_error"].toString() + ' ' + result["error"].toString() + ' ' + result["result"].toString() + ' '
                         + QString::fromUtf8(m_errors);
    auto has = [&](const char *text) { return said.contains(QLatin1String(text), Qt::CaseInsensitive); };
    fail(exitCode == 127 ? "missing"
         : m_trouble == "limit" || has("rate_limit") || (has("hit your") && has("limit")) ? "limit"
         : has("no_credential") || has("authentication_failed") ? "login"
         : has("unknown option") ? "outdated"
         : has("model_not_found") ? "model"
         : result.isEmpty() || has("overloaded") || has("server_error") || has("connection") ? "network"
                                                                                                : "answer",
         said.simplified().left(500));
}

void Agent::fail(const QString &code, const QString &detail) {
    if (passOn(code))
        return;
    // When both were tried, what matters is why Claude couldn't.
    const QString why = m_who == Codex ? "limit" : code;
    const qint64 resumeAt = why == "limit" ? m_resumeAt : 0;
    stop();
    emit failed(why, resumeAt, detail);
}

void Agent::cancel() { stop(); }

void Agent::stop() {
    m_timeout.stop();
    if (QProcess *process = m_process) {
        m_process = nullptr;
        process->disconnect(this);
        if (const qint64 pid = process->processId(); pid > 0) {
            ::kill(-pid, SIGTERM);
            // Not waited for: the window must go on.
            process->setParent(nullptr);
            connect(process, &QProcess::finished, process, &QObject::deleteLater);
            QTimer::singleShot(8000, process, [pid] { ::kill(-pid, SIGKILL); });
        } else {
            process->deleteLater();
        }
    }
    m_folder.reset();
}

QString Agent::trouble(const QString &code, qint64 resumeAt) {
    if (code == "limit") {
        const QString when = resumeAt ? QLocale().toString(QDateTime::fromSecsSinceEpoch(resumeAt), "ddd, HH:mm") : QString();
        return when.isEmpty() ? tr("Your Claude plan reached its limit. Try again later.") : tr("Your Claude plan reached its limit. Try again after %1.").arg(when);
    }
    if (code == "missing")
        return tr("Claude Code isn't installed. It is what reads syllabuses and essays, with your own plan.");
    if (code == "login")
        return tr("Claude Code isn't signed in. Run “claude auth login” in a terminal, then try again.");
    if (code == "api_key")
        return tr("Claude Code is using an API key, which would be charged for. Sign in with your Claude plan: “claude auth login”.");
    if (code == "outdated")
        return tr("This version of Claude Code doesn't work with Omastudy. Update both and try again.");
    if (code == "timeout")
        return tr("Claude took too long to answer.");
    if (code == "network")
        return tr("Claude couldn't be reached. Check the connection and try again.");
    return tr("Claude's answer couldn't be used. Trying again usually works.");
}
