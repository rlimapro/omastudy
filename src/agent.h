#pragma once

#include <QJsonObject>
#include <QObject>
#include <QProcess>
#include <QTemporaryDir>
#include <QTimer>
#include <memory>

// One question to the user's own Claude Code, with no tools, no memory and no
// settings: text in, an object that fits the schema out. The rules are in
// docs/omastudy-painel/ia.md (I4 to I9).
class Agent : public QObject {
    Q_OBJECT

public:
    struct Request {
        QString model, effort, system, prompt, schema;
        int minutes = 5;
        bool search = false;  // may look things up, and nothing else
    };
    explicit Agent(QObject *parent = nullptr) : QObject(parent) {}
    ~Agent() override;

    virtual void ask(const Request &request);
    virtual void cancel();
    // What a failure means, and what to do about it.
    static QString trouble(const QString &code, qint64 resumeAt = 0);

signals:
    void answered(const QJsonObject &answer);
    // missing, login, api_key, limit, outdated, model, network, timeout, answer.
    // resumeAt is when a limit ends, in seconds since the epoch, or 0.
    void failed(const QString &code, qint64 resumeAt, const QString &detail);

private:
    void checkLogin();
    void run();
    void read();
    void line(const QByteArray &line);
    void finish(int exitCode);
    void fail(const QString &code, const QString &detail = {});
    void stop();
    QProcess *process(const QStringList &arguments);

    Request m_request;
    std::unique_ptr<QTemporaryDir> m_folder;
    QProcess *m_process = nullptr;
    QTimer m_timeout;
    QByteArray m_buffer, m_errors;
    QJsonObject m_result;
    QString m_trouble;
    qint64 m_resumeAt = 0;
};
