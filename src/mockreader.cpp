#include "mockreader.h"

#include "agent.h"
#include "filepicker.h"

#include <QFile>
#include <QJsonArray>
#include <QJsonObject>
#include <QProcess>
#include <QRandomGenerator>
#include <QStandardPaths>

namespace {

QString resource(const QString &name) {
    QFile file(":/ai/" + name);
    return file.open(QIODevice::ReadOnly) ? QString::fromUtf8(file.readAll()) : QString();
}

QString fenced(const QString &name, const QString &content) {
    const QString code = QString::number(QRandomGenerator::system()->generate64(), 16);
    return name + ":\n<<<DOCUMENTO " + code + ">>>\n" + content + "\n<<<FIM DOCUMENTO " + code + ">>>\n";
}

}  // namespace

MockReader::MockReader(Agent *agent, FilePicker *picker, QObject *parent) : QObject(parent), m_agent(agent), m_picker(picker) {
    connect(m_picker, &FilePicker::selected, this, [this](const QString &path) {
        if (std::exchange(m_asked, false))
            readFile(path, m_subjects);
    });
    connect(m_agent, &Agent::answered, this, [this](const QJsonObject &answer) {
        if (m_busy)
            answered(answer);
    });
    connect(m_agent, &Agent::failed, this, [this](const QString &code, qint64 resumeAt, const QString &) {
        if (m_busy)
            fail(Agent::trouble(code, resumeAt));
    });
}

MockReader::~MockReader() {
    if (m_process)
        m_process->kill();
}

void MockReader::choose(const QVariantList &subjects) {
    if (m_busy)
        return;
    m_subjects = subjects;
    m_asked = true;
    m_picker->openPdf();
}

void MockReader::readFile(const QString &path, const QVariantList &subjects) {
    if (m_busy)
        return;
    m_subjects = subjects;
    m_problem.clear();
    m_busy = true;
    emit changed();
    if (path.endsWith(".txt", Qt::CaseInsensitive)) {
        QFile file(path);
        if (!file.open(QIODevice::ReadOnly))
            return fail(tr("The file couldn't be opened."));
        return ask(QString::fromUtf8(file.readAll()));
    }
    if (QStandardPaths::findExecutable("pdftotext").isEmpty())
        return fail(tr("Reading PDFs needs pdftotext, of the poppler package, which isn't installed."));
    m_process = new QProcess(this);
    connect(m_process, &QProcess::finished, this, [this](int code) {
        const QString text = QString::fromUtf8(m_process->readAllStandardOutput());
        m_process->deleteLater();
        m_process = nullptr;
        if (!m_busy)
            return;
        if (code != 0 || text.trimmed().isEmpty())
            return fail(tr("This PDF has no text, only pictures of the pages."));
        ask(text);
    });
    m_process->start("pdftotext", {"-layout", "-enc", "UTF-8", path, "-"});
}

QString MockReader::prompt(const QString &text) const {
    QStringList lines;
    int s = 0;
    for (const QVariant &value : m_subjects) {
        const QVariantMap subject = value.toMap();
        lines << QString("D%1. %2 (%3 questões)").arg(++s).arg(subject["name"].toString()).arg(subject["count"].toInt());
        int t = 0;
        for (const QVariant &topic : subject["topics"].toList())
            lines << QString("   D%1.%2 %3").arg(s).arg(++t).arg(topic.toMap()["name"].toString());
    }
    return "TAREFA: mock, versão 1\n" + resource("mock.txt") + fenced("DISCIPLINAS", lines.join('\n')) + fenced("RESULTADO", text.left(MostCharacters));
}

void MockReader::ask(const QString &text) {
    m_agent->ask({"sonnet", "low", resource("system.txt"), prompt(text), resource("mock.json"), 5});
}

void MockReader::answered(const QJsonObject &answer) {
    QVariantMap answers;
    int found = 0;
    for (const QJsonValue &value : answer["disciplinas"].toArray()) {
        const QJsonObject one = value.toObject();
        const int s = one["numero"].toInt() - 1;
        if (s < 0 || s >= m_subjects.size())
            continue;
        const QVariantMap subject = m_subjects[s].toMap();
        const QVariantList topics = subject["topics"].toList();
        QVariantList weak;
        for (const QJsonValue &number : one["fracos"].toArray()) {
            const int t = number.toInt() - 1;
            if (t >= 0 && t < topics.size() && weak.size() < 3 && !weak.contains(topics[t].toMap()["topic"]))
                weak << topics[t].toMap()["topic"];
        }
        const int correct = qMax(0, one["certas"].toInt()), wrong = qMax(0, one["erradas"].toInt()), blank = qMax(0, one["brancas"].toInt());
        if (correct + wrong + blank == 0)
            continue;
        ++found;
        answers[subject["subject"].toString()] = QVariantMap{{"correct", correct}, {"wrong", wrong}, {"blank", blank}, {"weak", weak}};
    }
    m_busy = false;
    if (!found) {
        m_problem = tr("No subject of the plan was found in this result.");
        emit changed();
        return;
    }
    emit changed();
    emit read(answers, qMax(0, answer["minutos"].toInt()), answer["observacao"].toString());
}

void MockReader::fail(const QString &problem) {
    m_busy = false;
    m_problem = problem;
    emit changed();
}

void MockReader::cancel() {
    if (!m_busy)
        return;
    if (m_process)
        m_process->kill();
    m_agent->cancel();
    m_busy = false;
    emit changed();
}
