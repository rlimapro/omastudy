#pragma once

#include "agent.h"
#include "backend.h"
#include "rowsmodel.h"

#include <QElapsedTimer>

// The notebook: the questions the user got wrong, with the reasoning of the
// time, and the cards and summaries of each topic, which start from them.
class Notebook : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString busy READ busy NOTIFY changed)  // "", "flashcards", "summary" or "order"
    Q_PROPERTY(int busyTopic READ busyTopic NOTIFY changed)
    Q_PROPERTY(int seconds READ seconds NOTIFY ticked)
    Q_PROPERTY(QString error READ error NOTIFY changed)
    Q_PROPERTY(RowsModel *topics READ topics CONSTANT)
    Q_PROPERTY(RowsModel *rows READ rows CONSTANT)
    Q_PROPERTY(QVariantMap current READ current NOTIFY changed)  // the topic open
    // An order to learn each subject in, waiting for the user's yes:
    // [{ subject, name, why, on, topics: [names] }]
    Q_PROPERTY(QVariantList orders READ orders NOTIFY changed)
    Q_PROPERTY(QVariantMap step READ step NOTIFY changed)        // of the guided review

public:
    Notebook(Backend *backend, Agent *agent, Clock *clock, QObject *parent = nullptr);

    QString busy() const { return m_busy; }
    int busyTopic() const { return m_asked; }
    int seconds() const { return m_since.isValid() ? int(m_since.elapsed() / 1000) : 0; }
    QString error() const { return m_error; }
    RowsModel *topics() { return &m_topics; }
    RowsModel *rows() { return &m_rows; }
    QVariantMap current() const { return m_current; }
    QVariantMap step() const { return m_step; }
    QVariantList orders() const { return m_orders; }

    struct Question {
        QString text, answer, chosen, reasoning, reference, reason;
    };
    // "#" starts a question, "*" comes before the right choice and "x" before
    // the one the user marked. Lines such as "Motivo: ..." fill in the rest.
    static QList<Question> parse(const QString &text);

    Q_INVOKABLE void open(int topic);
    Q_INVOKABLE int preview(const QString &text) const { return parse(text).size(); }
    Q_INVOKABLE QVariantMap understood(const QString &text) const;  // { count, text, missing }
    // One question may bring answer, chosen, reasoning and reason beside it.
    Q_INVOKABLE int addMistakes(int topic, const QString &text, const QVariantMap &more, int mock);
    Q_INVOKABLE bool editMistake(int id, const QVariantMap &values);
    Q_INVOKABLE int addCard(int topic, const QString &front, const QString &back);
    Q_INVOKABLE bool editCard(int id, const QString &front, const QString &back);
    Q_INVOKABLE bool saveSummary(int topic, const QString &body);
    Q_INVOKABLE bool remove(const QVariantMap &row);
    Q_INVOKABLE QVariantList mockTopics(int mock) const;

    Q_INVOKABLE void generate(int topic, const QString &what, bool withMistakes);
    Q_INVOKABLE void cancel();

    Q_INVOKABLE void suggestOrder(int planSubject);  // 0: every subject of the plan
    Q_INVOKABLE void toggleOrder(int index);
    Q_INVOKABLE void acceptOrders();
    Q_INVOKABLE void dropOrders();

    // The guided review: cards, questions got wrong, summary. Topic 0 is the
    // day's practice, with what is due from everywhere.
    Q_INVOKABLE bool has(int topic) const;
    Q_INVOKABLE bool begin(int topic);
    Q_INVOKABLE void reveal();
    Q_INVOKABLE void answer(int rating);  // 1 to 4 for a card; 1 or 3 for a question
    Q_INVOKABLE void next();

    void refresh() { build(); }

signals:
    void changed();
    void ticked();
    void toast(const QString &text);
    void notify(const QString &title, const QString &body, bool sound);

private:
    void answered(const QJsonObject &answer);
    void idle(const QString &error = {});
    void build();
    void buildStep();
    bool attempt(const std::function<void()> &change);
    void settle(int mistake);  // when it comes back, from its attempts
    QString today() const { return m_backend->studyDay().toString(Qt::ISODate); }
    Database *db() const { return m_backend->database(); }

    Backend *m_backend;
    Agent *m_agent;
    Clock *m_clock;
    QString m_busy, m_error;
    int m_asked = 0, m_topic = 0;
    QList<int> m_sent;
    struct Item {
        QString kind;  // card, mistake or summary
        int id;
    };
    QList<Item> m_items;
    int m_at = 0, m_guided = -1;
    bool m_shown = false, m_touched = false;
    QElapsedTimer m_since;
    QTimer m_tick;
    RowsModel m_topics, m_rows;
    QVariantMap m_current, m_step;
    QVariantList m_orders;
    QHash<int, QList<int>> m_sentTopics;  // by plan subject, in the order sent
    void keepOrders(const QVariantList &orders);
};
