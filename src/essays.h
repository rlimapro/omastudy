#pragma once

#include "agent.h"
#include "backend.h"
#include "essayrule.h"
#include "rowsmodel.h"

#include <QElapsedTimer>

// Essays: the prompts, what was written for each, and Claude's marking of it.
// Claude gives points by aspect and quotes mistakes; the app checks that each
// quote is in the text and works out the mark by the exam's rule (I40 to I42).
class Essays : public QObject {
    Q_OBJECT
    // "", "suggesting" or "grading"
    Q_PROPERTY(QString busy READ busy NOTIFY changed)
    Q_PROPERTY(int seconds READ seconds NOTIFY ticked)
    Q_PROPERTY(QString error READ error NOTIFY changed)
    Q_PROPERTY(RowsModel *rows READ rows CONSTANT)
    Q_PROPERTY(QVariantList parts READ parts NOTIFY changed)
    Q_PROPERTY(QVariantMap current READ current NOTIFY changed)

public:
    Essays(Backend *backend, Agent *agent, Clock *clock, QObject *parent = nullptr);

    QString busy() const { return m_busy; }
    int seconds() const { return m_since.isValid() ? int(m_since.elapsed() / 1000) : 0; }
    QString error() const { return m_error; }
    RowsModel *rows() { return &m_rows; }
    QVariantList parts() const { return m_parts; }
    QVariantMap current() const { return m_current; }

    Q_INVOKABLE void suggest(int part);
    Q_INVOKABLE int keep(const QVariantMap &suggestion);  // the prompt it became
    Q_INVOKABLE void drop();                              // the other suggestions
    Q_INVOKABLE int addPrompt(int part, const QString &title, const QString &statement, const QString &support, const QString &key);
    Q_INVOKABLE bool removePrompt(int prompt);

    // Opens the last version of a prompt, or starts its first one.
    Q_INVOKABLE bool open(int prompt, int task);
    Q_INVOKABLE int draftOf(int task) const;  // the prompt being written for a task
    Q_INVOKABLE void show(int version);
    Q_INVOKABLE bool rewrite();               // a new version, from the last one's text
    Q_INVOKABLE void write(const QString &body);
    Q_INVOKABLE void setLines(int lines);     // 0 goes back to the estimate
    Q_INVOKABLE bool finish();                // saves, logs the time and asks for the marking
    Q_INVOKABLE void grade();
    Q_INVOKABLE void refuse(int mistake, bool refused);
    Q_INVOKABLE void cancel();

    void refresh();

signals:
    void changed();
    void ticked();
    void toast(const QString &text);
    void notify(const QString &title, const QString &body, bool sound);

private:
    void ask(const QString &what, const Agent::Request &request);
    void answered(const QJsonObject &answer);
    void marked(const QJsonObject &answer);
    void idle(const QString &error = {});
    void build();
    void flush();
    bool attempt(const std::function<void()> &change);
    Database *db() const { return m_backend->database(); }
    static QJsonObject check(const QJsonObject &answer, const QString &body, const QJsonArray &rubric, double points);
    static double score(const QJsonObject &feedback, const EssayRule &rule, int lines);

    Backend *m_backend;
    Agent *m_agent;
    Clock *m_clock;
    QString m_busy, m_error;
    int m_part = 0, m_asked = 0;  // what the agent is working on
    QJsonArray m_suggestions;
    int m_prompt = 0, m_essay = 0, m_task = 0;
    QString m_body;
    bool m_dirty = false;
    int m_secs = 0;               // of writing without the timer
    QElapsedTimer m_since, m_lastKey;
    QTimer m_tick, m_save;
    RowsModel m_rows;
    QVariantList m_parts;
    QVariantMap m_current;

    friend class EssaysTests;
};
