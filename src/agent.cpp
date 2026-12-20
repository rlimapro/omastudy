#include "agent.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QLocale>
#include <QStandardPaths>
#include <csignal>
#include <sys/prctl.h>
#include <unistd.h>

namespace {

QString program() {
    // The one on the PATH: Omarchy puts there the account in use.
    const QString found = QStandardPaths::findExecutable("claude");
    return !found.isEmpty() ? found : QStandardPaths::findExecutable("claude", {QDir::homePath() + "/.local/bin", "/usr/bin"});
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
QProcess *Agent::process(const QStringList &arguments) {
    auto *process = new QProcess(this);
    process->setProgram(program());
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
    m_buffer.clear();
    m_errors.clear();
    m_result = {};
    m_trouble.clear();
    m_resumeAt = 0;
    if (program().isEmpty())
        return fail("missing");
    const QString runtime = QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation);
    m_folder = std::make_unique<QTemporaryDir>((runtime.isEmpty() ? QDir::tempPath() : runtime) + "/omastudy-XXXXXX");
    if (!m_folder->isValid())
        return fail("network", m_folder->errorString());
    m_timeout.setSingleShot(true);
    m_timeout.disconnect();
    connect(&m_timeout, &QTimer::timeout, this, [this] { fail("timeout"); });
    m_timeout.start(request.minutes * 60 * 1000);
    checkLogin();
}

// Only these two fields are read: the answer also has the user's address.
void Agent::checkLogin() {
    m_process = process({"auth", "status"});
    connect(m_process, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart)
            fail("missing");
    });
    connect(m_process, &QProcess::finished, this, [this](int code) {
        const QJsonObject status = QJsonDocument::fromJson(m_process->readAllStandardOutput()).object();
        m_process->deleteLater();
        m_process = nullptr;
        if (code == 127)
            fail("missing");
        else if (!status["loggedIn"].toBool())
            fail("login");
        else if (status["authMethod"].toString() != "claude.ai")
            fail("api_key");
        else
            run();
    });
    m_process->start();
}

void Agent::run() {
    QFile system(m_folder->filePath("system.txt"));
    if (!system.open(QIODevice::WriteOnly) || system.write(m_request.system.toUtf8()) < 0)
        return fail("network", system.errorString());
    system.close();
    m_process = process({"-p", "--output-format", "stream-json", "--verbose", "--model", m_request.model, "--effort", m_request.effort,
                         "--safe-mode", "--restricted", "--setting-sources", "", "--strict-mcp-config", "--disable-slash-commands",
                         "--no-chrome", "--tools", m_request.search ? "WebSearch" : "", "--permission-mode", "dontAsk", "--permission-prompts", "none",
                         "--allowedTools", m_request.search ? "WebSearch" : "", "--no-session-persistence", "--system-prompt-file", system.fileName(), "--json-schema", m_request.schema});
    connect(m_process, &QProcess::readyReadStandardOutput, this, &Agent::read);
    connect(m_process, &QProcess::readyReadStandardError, this, [this] { m_errors += m_process->readAllStandardError(); });
    connect(m_process, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart)
            fail("missing");
    });
    connect(m_process, &QProcess::finished, this, &Agent::finish);
    m_process->start();
    m_process->write(m_request.prompt.toUtf8());
    m_process->closeWriteChannel();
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
    const qint64 resumeAt = code == "limit" ? m_resumeAt : 0;
    stop();
    emit failed(code, resumeAt, detail);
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
