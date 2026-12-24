#pragma once

#include "agent.h"
#include "backend.h"

#include <QFileSystemWatcher>
#include <QProcess>
#include <QTimer>
#include <functional>

class FilePicker;

// The user's materials: a folder of their own for each subject of the plan, or
// one for the whole plan, chosen in the desktop's dialog. The PDFs in them are
// linked to topics by the user; Claude, when asked, only says how well they
// cover each topic, and remembers which files it has seen, so that a file
// added later is the only one it reads. The rules are in
// docs/omastudy-painel/materiais.md.
class Shelf : public QObject {
    Q_OBJECT
    // "", "reading" (the PDFs' contents, before Claude) or "checking"
    Q_PROPERTY(QString busy READ busy NOTIFY progressed)
    Q_PROPERTY(int done READ done NOTIFY progressed)
    Q_PROPERTY(int total READ total NOTIFY progressed)
    Q_PROPERTY(QString problem READ problem NOTIFY changed)
    Q_PROPERTY(QVariantMap view READ view NOTIFY changed)

public:
    Shelf(Backend *backend, QList<Agent *> agents, FilePicker *picker, Clock *clock, QObject *parent = nullptr);
    ~Shelf() override;

    QString busy() const { return m_busy; }
    int done() const { return m_done; }
    int total() const { return m_total; }
    QString problem() const { return m_problem; }
    QVariantMap view() const { return m_view; }

    // Folders, by plan subject; 0 is the whole plan.
    Q_INVOKABLE void chooseFolder(int subject);
    Q_INVOKABLE bool setFolder(int subject, const QString &path);
    Q_INVOKABLE bool clearFolder(int subject);
    Q_INVOKABLE bool openFolder(int subject);
    Q_INVOKABLE void rescan();

    // Claude reads what it hasn't seen yet and says what it covers.
    Q_INVOKABLE void check();
    Q_INVOKABLE void cancel();

    // A topic's PDFs, the user's first; and every PDF that may be linked to it.
    Q_INVOKABLE QVariantList filesOf(int topic) const;
    Q_INVOKABLE QVariantList candidates(int topic, const QString &filter = {}) const;
    Q_INVOKABLE QString coverageOf(int topic) const;
    // The topics of a plan subject, with what covers them.
    Q_INVOKABLE QVariantList topicsOf(int subject) const;
    Q_INVOKABLE bool link(int topic, const QString &path, int page = 0);
    Q_INVOKABLE bool unlink(int id);
    Q_INVOKABLE bool open(int id);
    Q_INVOKABLE bool openPath(const QString &path, int page = 0);
    // The PDF for a task of today, best first; 0 when there is none.
    Q_INVOKABLE int linkFor(int task) const;
    Q_INVOKABLE bool openFor(int task);

    void refresh();
    using Opener = std::function<bool(const QString &file, int page)>;
    void setOpener(Opener opener) { m_opener = std::move(opener); }
    // How long one question to Claude takes, for the estimate; seconds.
    static constexpr int SecondsPerBatch = 90;
    static constexpr int MostCharacters = 60000;  // of outlines in one question

signals:
    void changed();
    void progressed();
    void toast(const QString &text);
    void notify(const QString &title, const QString &body, bool sound);

private:
    struct Scope {
        int subject = 0;  // 0: the plan's folder, for every subject
        QString folder;
    };
    struct Batch {
        int subject = 0;
        QList<int> files, topics;
        QString prompt;
    };
    Database *db() const { return m_backend->database(); }
    int plan() const { return m_backend->planId(); }
    QList<Scope> scopes() const;
    int subjectOfFile(const QString &path, const QList<Scope> &all) const;
    QList<int> subjectsOfTopic(int topic) const;
    QList<int> topicIds(int subject) const;
    QList<int> scopeTopics(int subject) const;  // a subject's, or every topic of the plan for 0
    // The topics a file still has to be checked against: all, when it is new
    // or changed; the syllabus' new ones, when it was checked before.
    QList<int> missingFor(const Row &file, int subject, QHash<int, QList<int>> &cache) const;
    void watch();
    void readNext();
    void readOne(int file, const QString &path);
    void store(int file, const QString &path, const QStringList &laid, const QStringList &plain);
    void makeBatches();
    void askNext();
    void answered(Agent *agent, const QJsonObject &answer);
    void failed(Agent *agent, const QString &detail);
    void finish(const QString &problem = {});
    static bool openWithViewer(const QString &file, int page);

    Backend *m_backend;
    QList<Agent *> m_agents;
    FilePicker *m_picker;
    Clock *m_clock;
    Opener m_opener;
    QString m_busy, m_problem;
    int m_done = 0, m_total = 0;
    int m_pickingFor = -1;
    QVariantMap m_view;
    QFileSystemWatcher m_watcher;
    QTimer m_settle;
    QList<int> m_toRead;
    QHash<int, QList<int>> m_fresh;  // file: the topics to ask about
    QList<QProcess *> m_reading;
    QList<Batch> m_batches;
    QHash<Agent *, Batch> m_asked;
    int m_lastPlan = -1;
    int m_found = 0;  // topics newly covered in this check
};
