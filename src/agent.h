#pragma once

#include <QJsonObject>
#include <QObject>
#include <QProcess>
#include <QTemporaryDir>
#include <QTimer>
#include <memory>
#include <optional>

// One question to the user's own Claude Code, with no tools, no memory and no
// settings: text in, an object that fits the schema out. When Claude's plan is
// nearly used up, or runs out on the way, the user's own Codex takes the
// question instead, if there is one. The rules are in
// docs/omastudy-painel/ia.md (I4 to I9).
class Agent : public QObject {
    Q_OBJECT

public:
    struct Request {
        QString model, effort, system, prompt, schema;
        int minutes = 5;
        bool search = false;  // may look things up, and nothing else
        // Pictures to look at (pages of a PDF): copied into the question's own
        // folder, the only place it may read from.
        QStringList images = {};
    };
    explicit Agent(QObject *parent = nullptr) : QObject(parent) {}
    ~Agent() override;

    virtual void ask(const Request &request);
    virtual void cancel();
    // How much of a plan is used, from 0 to 1, by the fullest of its windows,
    // as Omarchy's own meter wrote it; nothing when there is no telling. The
    // age is in seconds.
    struct Usage {
        double used = 0;
        qint64 age = 0;
    };
    static std::optional<Usage> usage(const QString &agent, qint64 now);
    static constexpr double Nearly = .9;
    inline static bool codexAllowed = true;  // the user's setting
    // What a failure means, and what to do about it.
    static QString trouble(const QString &code, qint64 resumeAt = 0);

signals:
    void answered(const QJsonObject &answer);
    // missing, login, api_key, limit, outdated, model, network, timeout, answer.
    // resumeAt is when a limit ends, in seconds since the epoch, or 0.
    void failed(const QString &code, qint64 resumeAt, const QString &detail);
    void note(const QString &text);  // who answers, when it isn't Claude

private:
    enum Who { Claude, Codex };
    void measure();
    QStringList copyImages();
    void choose();
    void start(Who who);
    bool passOn(const QString &code);
    bool codexReady() const;
    void checkLogin();
    void run();
    void runCodex();
    void codexLine(const QJsonObject &event);
    void read();
    void line(const QByteArray &line);
    void finish(int exitCode);
    void fail(const QString &code, const QString &detail = {});
    void stop();
    QProcess *process(const QString &program, const QStringList &arguments);

    Request m_request;
    std::unique_ptr<QTemporaryDir> m_folder;
    QProcess *m_process = nullptr;
    QTimer m_timeout;
    QByteArray m_buffer, m_errors;
    QJsonObject m_result;
    QString m_trouble;
    qint64 m_resumeAt = 0;
    Who m_who = Claude;
    bool m_codexTried = false, m_claudeTried = false, m_turnDone = false;
};
