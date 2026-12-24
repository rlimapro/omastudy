#pragma once

#include <QObject>
#include <QVariantList>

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
    // The prompt for a text, as Claude gets it; for tests.
    QString prompt(const QString &text) const;
    static constexpr int MostCharacters = 40000;

signals:
    void changed();
    // { subject: { correct, wrong, blank, weak: [topic] } }, the minutes when
    // the result gives them, and a word on what it found.
    void read(const QVariantMap &answers, int minutes, const QString &note);

private:
    void ask(const QString &text);
    void answered(const QJsonObject &answer);
    void fail(const QString &problem);

    Agent *m_agent;
    FilePicker *m_picker;
    QProcess *m_process = nullptr;
    QVariantList m_subjects;
    bool m_asked = false, m_busy = false;
    QString m_problem;
};
