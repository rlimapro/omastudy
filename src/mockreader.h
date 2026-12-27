#pragma once

#include <QObject>
#include <QTemporaryDir>
#include <QVariantList>
#include <QVariantMap>

#include <functional>
#include <memory>

class Agent;
class FilePicker;
class QProcess;

// A mock exam taken elsewhere, from the PDF of its result: pdftotext reads it
// here, and Claude says how many each subject got right, wrong and blank, and
// which topics went worst, so the mock exam's form comes filled in.
class MockReader : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool busy READ busy NOTIFY changed)
    Q_PROPERTY(QString problem READ problem NOTIFY changed)

public:
    MockReader(Agent *agent, FilePicker *picker, QObject *parent = nullptr);
    ~MockReader() override;
    bool busy() const { return m_busy; }
    QString problem() const { return m_problem; }
    // The subjects of the form at hand: [{ subject, name, count, topics: [{ topic, name }] }].
    Q_INVOKABLE void choose(const QVariantList &subjects);
    Q_INVOKABLE void readFile(const QString &path, const QVariantList &subjects);
    Q_INVOKABLE void cancel();
    // The exam itself, as the user solved it: Claude tells each question's
    // subject and topic, the answer marked and the key when the PDF has one.
    // options: { questions, key (typed, optional), marking: text, highlight,
    // handwriting or unknown, how (the user's own words on the marking) }.
    Q_INVOKABLE void chooseExam(const QVariantList &subjects, const QVariantMap &options);
    Q_INVOKABLE void readExam(const QString &path, const QVariantList &subjects, const QVariantMap &options);
    // "1-C 2-A", "1) c; 2) a", "CAEBD" or "C E C": one answer for each question,
    // empty where none was given.
    Q_INVOKABLE static QStringList parseKey(const QString &text, int count);
    QString examPrompt(const QString &text, const QString &notes) const;
    // The highlights and notes of a PDF, from qpdf's JSON and the words of
    // pdftotext -bbox-layout: one line each, with the words they cover.
    static QString annotations(const QByteArray &qpdfJson, const QByteArray &bboxHtml);
    static constexpr int MostPages = 40;
    // The prompt for a text, as Claude gets it; for tests.
    QString prompt(const QString &text) const;
    static constexpr int MostCharacters = 40000;

signals:
    void changed();
    // { subject: { correct, wrong, blank, weak: [topic] } }, the minutes when
    // the result gives them, and a word on what it found.
    void read(const QVariantMap &answers, int minutes, const QString &note);
    // [{ number, subject, subjectName, outside, topic, topicName, marked, key }],
    // where the key came from (pdf, typed, both or none), and Claude's word.
    void examRead(const QVariantList &questions, const QString &keyFrom, bool marksFound, const QString &note);

private:
    void ask(const QString &text);
    void answered(const QJsonObject &answer);
    void answeredExam(const QJsonObject &answer);
    void run(const QString &program, const QStringList &arguments, std::function<void(int, const QByteArray &)> then);
    void examText(const QString &path);
    void fail(const QString &problem);

    Agent *m_agent;
    FilePicker *m_picker;
    QProcess *m_process = nullptr;
    QVariantList m_subjects;
    QVariantMap m_options;
    bool m_exam = false;
    std::unique_ptr<QTemporaryDir> m_pages;
    bool m_asked = false, m_busy = false;
    QString m_problem;
};
