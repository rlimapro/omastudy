#pragma once

#include "agent.h"
#include "backend.h"
#include "filepicker.h"
#include "proposal.h"
#include "rowsmodel.h"

#include <QElapsedTimer>

// From a PDF to a plan: its text, who holds the exam and for which roles, the
// role the user picks, what it asks, and the user's check of all that. One at
// a time, kept in the database at each step, so leaving loses nothing.
class Importer : public QObject {
    Q_OBJECT
    // idle, extracting, consent, identifying, role, reading, failed, draft
    Q_PROPERTY(QString step READ step NOTIFY changed)
    Q_PROPERTY(QVariantMap view READ view NOTIFY changed)
    Q_PROPERTY(QVariantList roles READ roles NOTIFY changed)
    Q_PROPERTY(RowsModel *rows READ rows CONSTANT)
    Q_PROPERTY(int seconds READ seconds NOTIFY ticked)
    Q_PROPERTY(bool busy READ busy NOTIFY changed)
    Q_PROPERTY(bool canUndo READ canUndo NOTIFY changed)

public:
    Importer(Backend *backend, Agent *agent, FilePicker *picker, const QString &folder, Clock *clock, QObject *parent = nullptr);

    QString step() const { return m_step; }
    QVariantMap view() const { return m_view; }
    QVariantList roles() const { return m_roles; }
    RowsModel *rows() { return &m_rows; }
    int seconds() const { return m_busySince.isValid() ? int(m_busySince.elapsed() / 1000) : 0; }
    bool busy() const { return m_step == "extracting" || m_step == "identifying" || m_step == "reading"; }
    bool canUndo() const { return !m_before.isEmpty(); }
    const Proposal &proposal() const { return m_proposal; }

    Q_INVOKABLE void choose();
    Q_INVOKABLE void openFile(const QString &path);
    Q_INVOKABLE bool openText(const QString &text);
    Q_INVOKABLE void agree();  // to send the text
    Q_INVOKABLE void pickRole(const QString &name);
    Q_INVOKABLE void otherRole();
    Q_INVOKABLE void retry();
    Q_INVOKABLE void cancel();   // the agent's work; the document stays
    Q_INVOKABLE void discard();  // everything

    Q_INVOKABLE void editSubject(int subject, const QString &name, int questions);
    Q_INVOKABLE void editTopic(int subject, const QString &topic, const QString &name, const QString &size);
    Q_INVOKABLE void addTopic(int subject, const QString &name, const QString &size);
    Q_INVOKABLE void remove(const QVariantMap &row);
    Q_INVOKABLE void settle(const QVariantMap &row, bool keep);
    Q_INVOKABLE void undo();
    Q_INVOKABLE int nextPending(int after) const;
    Q_INVOKABLE void showPage(int page);  // answers with pageReady
    Q_INVOKABLE bool create(const QVariantMap &values);

    void refresh();  // texts, after a change of language

signals:
    void changed();
    void ticked();
    void created();
    void pageReady(const QUrl &image, int page);
    void toast(const QString &text);
    void notify(const QString &title, const QString &body, bool sound);

private:
    void load();
    void setStep(const QString &step, const QString &error = {});
    void extracted(const QString &name, const QByteArray &bytes, const QString &raw, const QString &layout, int pages);
    void identify();
    void readSyllabus();
    void answered(const QJsonObject &answer);
    void failed(const QString &code, qint64 resumeAt);
    void change(const std::function<void()> &edit);
    bool save(const Row &values);
    void keep(const QString &column, const QJsonObject &value);
    void build();
    QString errorText() const;

    Backend *m_backend;
    Agent *m_agent;
    FilePicker *m_picker;
    QString m_folder;
    Clock *m_clock;

    int m_id = 0, m_document = 0;
    QString m_step = "idle", m_error, m_name, m_role, m_note;
    qint64 m_resumeAt = 0;
    DocumentText m_text;
    QJsonObject m_overview;
    Proposal m_proposal;
    QList<Proposal> m_before;
    QVariantMap m_view;
    QVariantList m_roles;
    RowsModel m_rows;
    QElapsedTimer m_busySince;
    QTimer m_tick;
    int m_generation = 0;
    bool m_hasPages = false;
    QTemporaryDir m_images;
};
