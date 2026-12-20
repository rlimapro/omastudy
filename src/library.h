#pragma once

#include "agent.h"
#include "backend.h"
#include "fetcher.h"
#include "filepicker.h"
#include "rowsmodel.h"

#include <QElapsedTimer>
#include <QJsonArray>
#include <QPdfDocument>

// The study material of each topic: its sources, the text Claude writes from
// them, and what the user marks. A block is "sourced" only when the app found
// its quotes, word for word, in the copy of the source (I22 to I27).
class Library : public QObject {
    Q_OBJECT
    // "", "sources", "download", "material", "explain" or "block"
    Q_PROPERTY(QString busy READ busy NOTIFY changed)
    Q_PROPERTY(int busyTopic READ busyTopic NOTIFY changed)
    Q_PROPERTY(int waiting READ waiting NOTIFY changed)  // topics left in the batch
    Q_PROPERTY(int seconds READ seconds NOTIFY ticked)
    Q_PROPERTY(QString error READ error NOTIFY changed)
    Q_PROPERTY(QVariantMap current READ current NOTIFY changed)
    Q_PROPERTY(RowsModel *blocks READ blocks CONSTANT)
    Q_PROPERTY(RowsModel *marks READ marks CONSTANT)
    Q_PROPERTY(QVariantList offers READ offers NOTIFY changed)  // pages Claude suggests
    Q_PROPERTY(QVariantMap reading READ reading NOTIFY changed) // the PDF open
    Q_PROPERTY(QObject *pdf READ pdf CONSTANT)

public:
    Library(Backend *backend, Agent *agent, FilePicker *picker, Fetcher *fetcher, const QString &folder, QObject *parent = nullptr);

    QString busy() const { return m_busy; }
    int busyTopic() const { return m_asked; }
    int waiting() const { return m_batch.size(); }
    int seconds() const { return m_since.isValid() ? int(m_since.elapsed() / 1000) : 0; }
    QString error() const { return m_error; }
    QVariantMap current() const { return m_current; }
    RowsModel *blocks() { return &m_blocks; }
    RowsModel *marks() { return &m_marks; }
    QVariantList offers() const { return m_offers; }
    QVariantMap reading() const { return m_reading; }
    QObject *pdf() { return &m_pdf; }

    Q_INVOKABLE void open(int topic);
    Q_INVOKABLE bool has(int topic) const;

    // --- sources
    Q_INVOKABLE void attach();  // a PDF, through the file dialog
    Q_INVOKABLE void addFile(const QString &path);
    Q_INVOKABLE bool addText(const QString &title, const QString &text);
    Q_INVOKABLE void findSources();
    Q_INVOKABLE void download(const QString &url, const QString &title);
    Q_INVOKABLE bool removeSource(int source);

    // --- the material
    Q_INVOKABLE void generate(int topic, bool withMistakes);
    Q_INVOKABLE QVariantList nextTopics() const;  // up to ten in the queue without one
    Q_INVOKABLE void generateNext();
    Q_INVOKABLE void cancel();
    Q_INVOKABLE void report(const QString &block, const QString &problem);
    Q_INVOKABLE bool editBlock(const QString &block, const QString &text);
    Q_INVOKABLE int questionsToCards();
    Q_INVOKABLE void keepPlace(const QString &block);
    Q_INVOKABLE QString exportPdf();  // its path
    Q_INVOKABLE bool removeMaterial(int topic);

    // --- what is marked, in the material or in the PDF open
    Q_INVOKABLE int mark(const QString &kind, const QVariantMap &where, const QString &body);
    Q_INVOKABLE bool editMark(int id, const QString &body);
    Q_INVOKABLE bool removeMark(int id);
    Q_INVOKABLE void ask(const QVariantMap &where, const QString &question);

    // --- a PDF of the user's own
    Q_INVOKABLE bool read(int source);
    Q_INVOKABLE void stopReading();
    Q_INVOKABLE QVariantList marksOf(int page) const;
    Q_INVOKABLE void keepPage(int page);
    Q_INVOKABLE QString filePath() const;

    // Text of the material for cards and summaries, up to a size.
    static QString plainMaterial(const Database &db, int topic, int most);
    static bool needsLaw(const QString &name);

    void refresh() { build(); }

signals:
    void changed();
    void ticked();
    void toast(const QString &text);
    void notify(const QString &title, const QString &body, bool sound);

private:
    struct Source {
        int id, document;
        QString code, title, text;
    };
    QList<Source> sourcesOf(int topic) const;
    QString sourceText(int topic, const QString &wanted, int most) const;
    int store(const QString &name, const QByteArray &bytes, const QString &url, const QString &raw, int pages);
    void link(int document, const QString &kind, const QString &title);
    QJsonObject checked(QJsonObject block, const QList<Source> &sources) const;
    void ask(const QString &what, const Agent::Request &request);
    void answered(const QJsonObject &answer);
    void nextInBatch();
    void idle(const QString &error = {});
    void build();
    bool attempt(const std::function<void()> &change);
    Database *db() const { return m_backend->database(); }

    Backend *m_backend;
    Agent *m_agent;
    FilePicker *m_picker;
    Fetcher *m_fetcher;
    QString m_folder;
    QString m_busy, m_error, m_wantedTitle;
    int m_topic = 0, m_asked = 0;
    QList<int> m_batch;
    QVariantMap m_where;  // what is being asked about
    QString m_question;
    QVariantList m_offers;
    int m_document = 0;
    QPdfDocument m_pdf;
    QElapsedTimer m_since;
    QTimer m_tick;
    RowsModel m_blocks, m_marks;
    QVariantMap m_current, m_reading;
};
