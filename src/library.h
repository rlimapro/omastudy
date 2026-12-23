#pragma once

#include "agent.h"
#include "backend.h"
#include "outline.h"

#include <QElapsedTimer>
#include <QFileSystemWatcher>
#include <QTimer>
#include <QProcess>
#include <QSet>
#include <functional>

// The user's course materials: a folder with one subfolder for each course,
// read once, slowly and in the background, and linked topic by topic to the
// PDFs where each is taught. A topic may take PDFs of several courses; those
// that aren't of the plan's main course are marked as a complement. The rules
// are in docs/omastudy-painel/materiais.md.
class Library : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString folder READ folder NOTIFY changed)
    // "", "reading", "linking", "checking" or "paused"
    Q_PROPERTY(QString busy READ busy NOTIFY changed)
    Q_PROPERTY(int done READ done NOTIFY progressed)
    Q_PROPERTY(int total READ total NOTIFY progressed)
    Q_PROPERTY(QString current READ current NOTIFY progressed)
    // Seconds still to go, by the pace so far; -1 while it can't be told.
    Q_PROPERTY(int left READ left NOTIFY progressed)
    // What keeps the folder from being of use, said for the user, or "".
    Q_PROPERTY(QString problem READ problem NOTIFY changed)
    Q_PROPERTY(QVariantMap view READ view NOTIFY changed)

public:
    Library(Backend *backend, Agent *agent, Clock *clock, QObject *parent = nullptr);
    ~Library() override;

    static QString standardFolder();
    QString folder() const;
    QString busy() const { return m_busy; }
    int done() const { return m_done; }
    int total() const { return m_total; }
    QString current() const { return m_current; }
    int left() const;
    QString problem() const;
    QVariantMap view() const { return m_view; }

    Q_INVOKABLE bool setFolder(const QString &path);
    // Reads what is new in the folder, then asks for the links still missing.
    Q_INVOKABLE void start();
    Q_INVOKABLE void pause();
    // The plan's first linking is offered, never started alone: "not now"
    // keeps it from being offered again, and Space in Materials still links.
    Q_INVOKABLE void notNow();
    Q_INVOKABLE bool setMain(const QString &package);
    // The links left to check are judged by Claude from the pages they point
    // to: right, partial, wrong (taken off) or still unsure. Space pauses it,
    // and Ctrl+Z undoes what it changed.
    Q_INVOKABLE void check();

    // Where to study a topic, best first.
    Q_INVOKABLE QVariantList linksOf(int topic) const;
    Q_INVOKABLE QVariantList essayFiles() const;               // for the essays, the plan's own
    Q_INVOKABLE bool openFile(int file);
    Q_INVOKABLE QVariantList find(const QString &text) const;  // sections and files, to link by hand
    Q_INVOKABLE bool link(int topic, int section, int file, const QString &role);
    Q_INVOKABLE bool unlink(int link);
    Q_INVOKABLE bool setRole(int link, const QString &role);
    Q_INVOKABLE bool confirm(int link);
    Q_INVOKABLE bool open(int link);
    // The best material for a task of today: to learn, or to review.
    Q_INVOKABLE bool openFor(int task);
    Q_INVOKABLE int linkFor(int task) const;

    void refresh();
    // How a PDF is opened at a page; the tests put their own.
    using Opener = std::function<bool(const QString &file, int page)>;
    void setOpener(Opener opener) { m_opener = std::move(opener); }
    void setSettle(int ms) { m_settleMs = ms; }  // the tests don't wait half a minute

signals:
    void changed();
    void progressed();
    void toast(const QString &text);
    void notify(const QString &title, const QString &body, bool sound);

private:
    struct Job {
        QString path, relative;
        qint64 size = 0, modified = 0;
        QStringList layout, plain;
        QProcess *process = nullptr;
        bool laidOut = false;
        int indexOnly = 0;  // a file read before, only for its terms: not new to anyone
    };
    bool following() const;
    bool linked() const;          // the plan's topics were looked for once
    qint64 checkedAt() const;     // the last time the folder was read
    void begin(bool automatic);
    void progress();
    void settled();
    void watch();
    void readNext();
    void runText(Job *job);
    void store(Job *job);
    void finishReading();
    void index(int file, const QStringList &plain);
    void spanStoredHeadings();
    QString termsOfPart(int section, int file, int pages, const QString &package, const QString &title);
    void lookInTerms(int topic, int subject);
    void linkNext();
    void askFolders(const QStringList &folders);
    void askSubject(int subject, const QList<int> &topics, const QList<int> &sections, qint64 since);
    void answered(const QJsonObject &answer);
    void failed(const QString &code, qint64 resumeAt, const QString &detail);
    void gatherNext();
    void askChecks();
    void judged(const QJsonObject &answer);
    void settleChecks(const QString &problem = {});
    void stop(const QString &problem = {});
    QString mainPackage() const;
    QString absolute(const QString &relative) const;
    bool attempt(const QString &label, const std::function<void()> &change, const QString &message = {});
    Database *db() const { return m_backend->database(); }
    static bool openWithViewer(const QString &file, int page);

    Backend *m_backend;
    Agent *m_agent;
    Clock *m_clock;
    QString m_busy, m_current, m_problem;
    int m_done = 0, m_total = 0;
    QList<Job *> m_queue, m_running;
    QSet<QString> m_seen;
    // What the agent was asked, to read its answer.
    QString m_asked;
    QList<int> m_sentIds;        // folders by number, or topics by number
    QStringList m_sentFolders;
    QList<int> m_sentSections, m_left;
    int m_subject = 0;
    QSet<int> m_skipped;         // subjects with nothing to ask, this round
    QVariantMap m_view;
    QFileSystemWatcher m_watcher;
    QTimer m_settle;
    int m_settleMs = 30000;
    bool m_askedThisRun = false;
    bool m_automatic = false;     // started by the folder or the syllabus, not the user
    QTimer m_tick;
    QElapsedTimer m_phase;
    QString m_phaseOf;
    QPair<int, int> m_counted{-1, -1};
    qint64 m_leftMs = -1, m_leftFrom = 0;
    // Before the first subject is done, a subject takes about this.
    static constexpr qint64 GuessPerSubjectMs = 20000;
    // Times a topic's words are said in a part for the part to be sure, unchecked.
    static constexpr int SureCount = 6;
    QString m_autoTried;  // the plan and its topics not looked for, last started for
    bool m_indexTried = false;    // the files without terms were started for, this session
    QHash<QString, int> m_spread; // in how many files each term is, for a run
    int m_spreadFiles = 0;
    Opener m_opener;
    // Checking: the links to read, what was read of each, what was sent, and
    // what Claude said of each so far.
    struct Gathered { int link; QString text; };
    QList<int> m_toGather;
    QList<Gathered> m_gathered;
    QList<int> m_checkSent;
    QHash<int, QString> m_verdicts;
    QProcess *m_checkProcess = nullptr;
    static constexpr int MostCheckPages = 60;  // of one link, read to judge it

    friend class MaterialsTests;
};
