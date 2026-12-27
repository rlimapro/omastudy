#include "mockreader.h"

#include "agent.h"
#include "filepicker.h"

#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QRegularExpression>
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
            m_exam ? readExam(path, m_subjects, m_options) : readFile(path, m_subjects);
    });
    connect(m_agent, &Agent::answered, this, [this](const QJsonObject &answer) {
        if (m_busy)
            m_exam ? answeredExam(answer) : answered(answer);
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
    m_exam = false;
    m_asked = true;
    m_picker->openPdf();
}

void MockReader::chooseExam(const QVariantList &subjects, const QVariantMap &options) {
    if (m_busy)
        return;
    m_subjects = subjects;
    m_options = options;
    m_exam = true;
    m_asked = true;
    m_picker->openPdf();
}

void MockReader::run(const QString &program, const QStringList &arguments, std::function<void(int, const QByteArray &)> then) {
    if (QStandardPaths::findExecutable(program).isEmpty())
        return fail(tr("Reading this PDF needs %1, which isn't installed.").arg(program));
    m_process = new QProcess(this);
    connect(m_process, &QProcess::finished, this, [this, then](int code) {
        const QByteArray out = m_process->readAllStandardOutput();
        m_process->deleteLater();
        m_process = nullptr;
        if (m_busy)
            then(code, out);
    });
    m_process->start(program, arguments);
}

void MockReader::readExam(const QString &path, const QVariantList &subjects, const QVariantMap &options) {
    if (m_busy)
        return;
    m_subjects = subjects;
    m_options = options;
    m_exam = true;
    m_problem.clear();
    m_busy = true;
    emit changed();
    examText(path);
}

// Text first; then, by how the answers were marked, the PDF's highlights and
// notes or pictures of its pages.
void MockReader::examText(const QString &path) {
    const QString marking = m_options["marking"].toString();
    run("pdftotext", {"-layout", "-enc", "UTF-8", path, "-"}, [=, this](int, const QByteArray &raw) {
        const QString text = QString::fromUtf8(raw);
        auto ask = [=, this](const QString &notes, const QStringList &images) {
            if (text.trimmed().isEmpty() && images.isEmpty())
                return fail(tr("This PDF has no text, only pictures of the pages: choose \"By hand\" so Claude looks at them."));
            Agent::Request request{"sonnet", images.isEmpty() ? "medium" : "high", resource("system.txt"), examPrompt(text, notes), resource("mock_exam.json"),
                                   images.isEmpty() ? 8 : 15};
            request.images = images;
            m_agent->ask(request);
        };
        if (marking == "handwriting" || text.trimmed().isEmpty()) {
            m_pages = std::make_unique<QTemporaryDir>();
            run("pdftoppm", {"-r", "80", "-png", "-l", QString::number(MostPages), path, m_pages->filePath("page")}, [=, this](int code, const QByteArray &) {
                QStringList images;
                for (const QString &name : QDir(m_pages->path()).entryList({"*.png"}, QDir::Files, QDir::Name))
                    images << m_pages->filePath(name);
                if (code != 0 || images.isEmpty())
                    return fail(tr("The pages of this PDF couldn't be turned into pictures."));
                ask({}, images);
            });
            return;
        }
        if (marking == "highlight" || marking == "unknown") {
            run("qpdf", {"--json=2", "--json-key=pages", "--json-key=qpdf", path}, [=, this](int, const QByteArray &json) {
                run("pdftotext", {"-bbox-layout", "-enc", "UTF-8", path, "-"}, [=, this](int, const QByteArray &html) {
                    ask(annotations(json, html), {});
                });
            });
            return;
        }
        ask({}, {});
    });
}

QString MockReader::examPrompt(const QString &text, const QString &notes) const {
    QStringList lines;
    int s = 0;
    for (const QVariant &value : m_subjects) {
        const QVariantMap subject = value.toMap();
        lines << QString("D%1. %2").arg(++s).arg(subject["name"].toString());
        int t = 0;
        for (const QVariant &topic : subject["topics"].toList())
            lines << QString("   D%1.%2 %3").arg(s).arg(++t).arg(topic.toMap()["name"].toString());
    }
    static const QHash<QString, QString> ways{{"text", "por escrito, no próprio PDF (ao lado da questão ou numa lista)"},
                                              {"highlight", "com grifo ou anotação feita num leitor de PDF"},
                                              {"handwriting", "à mão, desenhando ou escrevendo sobre a página"},
                                              {"unknown", "não informado"}};
    QString how = "Jeito: " + ways.value(m_options["marking"].toString(), ways["unknown"]);
    if (!m_options["how"].toString().trimmed().isEmpty())
        how += "\nNas palavras dela: " + m_options["how"].toString().trimmed().left(600);
    QString out = "TAREFA: mock_exam, versão 1\n" + resource("mock_exam.txt") + "QUESTÕES: " + QString::number(m_options["questions"].toInt()) + "\n"
                  + fenced("COMO MARQUEI", how) + fenced("DISCIPLINAS", lines.join('\n'));
    if (!notes.isEmpty())
        out += fenced("ANOTAÇÕES", notes.left(MostCharacters / 2));
    return out + fenced("PROVA", text.left(MostCharacters * 2));
}

QStringList MockReader::parseKey(const QString &text, int count) {
    QStringList key(qMax(0, count));
    const QString upper = text.toUpper();
    // Numbered: "12-C", "12) c", "12. E", "12 C".
    static const QRegularExpression numbered("(\\d{1,3})\\s*[-–).:=]?\\s*([A-E])(?![A-Z])");
    int found = 0;
    for (auto it = numbered.globalMatch(upper); it.hasNext();) {
        const auto m = it.next();
        const int n = m.captured(1).toInt();
        ++found;  // numbered, even out of range: never read as letters in order
        if (n >= 1 && n <= count)
            key[n - 1] = m.captured(2);
    }
    if (found > 0)
        return key;
    // Only letters, in order: "CAEBD" or "C E C A".
    int i = 0;
    for (const QChar c : upper)
        if (c >= 'A' && c <= 'E' && i < count)
            key[i++] = QString(c);
    return key;
}

QString MockReader::annotations(const QByteArray &qpdfJson, const QByteArray &bboxHtml) {
    const QJsonObject root = QJsonDocument::fromJson(qpdfJson).object();
    QJsonObject objects;
    for (const QJsonValue &part : root["qpdf"].toArray()) {
        const QJsonObject one = part.toObject();
        for (auto it = one.begin(); it != one.end(); ++it)
            objects[it.key()] = it.value();
    }
    auto object = [&](const QJsonValue &ref) {
        return ref.isString() ? objects["obj:" + ref.toString()].toObject()["value"].toObject() : ref.toObject();
    };
    auto plain = [](const QJsonValue &v) {
        QString s = v.toString();
        if (s.startsWith("u:"))
            return s.mid(2);
        if (s.startsWith("b:"))
            return QString::fromLatin1(QByteArray::fromHex(s.mid(2).toLatin1()));
        return s;
    };
    // Words of each page, top-left origin, as pdftotext gives them.
    struct Word { double x0, y0, x1, y1; QString text; };
    QList<QList<Word>> pages;
    static const QRegularExpression page("<page width=\"([\\d.]+)\" height=\"([\\d.]+)\">"),
        word("<word xMin=\"([\\d.]+)\" yMin=\"([\\d.]+)\" xMax=\"([\\d.]+)\" yMax=\"([\\d.]+)\">([^<]*)</word>");
    const QString html = QString::fromUtf8(bboxHtml);
    QList<qsizetype> starts;
    for (auto it = page.globalMatch(html); it.hasNext();)
        starts << it.next().capturedStart();
    starts << html.size();
    for (int p = 0; p + 1 < starts.size(); ++p) {
        QList<Word> words;
        for (auto it = word.globalMatchView(QStringView(html).mid(starts[p], starts[p + 1] - starts[p])); it.hasNext();) {
            const auto m = it.next();
            words << Word{m.captured(1).toDouble(), m.captured(2).toDouble(), m.captured(3).toDouble(), m.captured(4).toDouble(), m.captured(5)};
        }
        pages << words;
    }
    QStringList lines;
    const QJsonArray list = root["pages"].toArray();
    for (int p = 0; p < list.size(); ++p) {
        const QJsonObject pageObject = object(list[p].toObject()["object"]);
        const QJsonArray box = pageObject["/MediaBox"].toArray();
        const double height = box.size() == 4 ? box[3].toDouble() - box[1].toDouble() : 842;
        const QJsonValue annots = pageObject["/Annots"];
        const QJsonArray refs = annots.isString() ? objects["obj:" + annots.toString()].toObject()["value"].toArray() : annots.toArray();
        for (const QJsonValue &ref : refs) {
            const QJsonObject a = object(ref);
            const QString kind = a["/Subtype"].toString().mid(1);
            if (kind == "Link" || kind == "Widget" || kind == "Popup")
                continue;
            const QJsonArray rect = a["/Rect"].toArray();
            if (rect.size() != 4)
                continue;
            const bool over = kind == "Highlight" || kind == "Underline" || kind == "StrikeOut" || kind == "Squiggly";
            const double pad = over ? 1 : 12;
            const double x0 = rect[0].toDouble() - pad, x1 = rect[2].toDouble() + pad;
            const double top = height - rect[3].toDouble() - pad, bottom = height - rect[1].toDouble() + pad;
            QStringList covered;
            if (p < pages.size())
                for (const Word &w : pages[p]) {
                    const double cx = (w.x0 + w.x1) / 2, cy = (w.y0 + w.y1) / 2;
                    if (cx >= x0 && cx <= x1 && cy >= top && cy <= bottom)
                        covered << w.text;
                }
            QString line = QString("p.%1 [%2]").arg(p + 1).arg(kind);
            if (!covered.isEmpty())
                line += (over ? " texto marcado: \"" : " perto de: \"") + covered.join(' ').left(200) + "\"";
            if (const QString note = plain(a["/Contents"]).trimmed(); !note.isEmpty())
                line += " nota: \"" + note.left(200) + "\"";
            lines << line;
        }
    }
    return lines.join('\n');
}

void MockReader::answeredExam(const QJsonObject &answer) {
    const int count = qMax(0, m_options["questions"].toInt());
    const QStringList typed = parseKey(m_options["key"].toString(), count);
    const bool keyInPdf = answer["gabarito_no_pdf"].toBool();
    // The board each question names (a TEC notebook mixes them), or the one
    // typed for the whole exam.
    const QString board = m_options["board"].toString().simplified().left(40);
    QMap<int, QVariantMap> byNumber;
    bool fromPdf = false, fromTyped = false;
    for (const QJsonValue &value : answer["questoes"].toArray()) {
        const QJsonObject q = value.toObject();
        const int number = q["numero"].toInt();
        if (number < 1 || number > qMax(count, 300) || byNumber.contains(number))
            continue;
        QVariantMap row{{"number", number}, {"subject", 0}, {"subjectName", QString()}, {"outside", q["fora"].toString().left(60)},
                        {"topic", 0}, {"topicName", QString()}};
        const int s = q["disciplina"].toInt() - 1;
        if (s >= 0 && s < m_subjects.size()) {
            const QVariantMap subject = m_subjects[s].toMap();
            row["subject"] = subject["subject"];
            row["subjectName"] = subject["name"];
            row["outside"] = QString();
            const QVariantList topics = subject["topics"].toList();
            const int t = q["assunto"].toInt() - 1;
            if (t >= 0 && t < topics.size()) {
                row["topic"] = topics[t].toMap()["topic"];
                row["topicName"] = topics[t].toMap()["name"];
            }
        }
        auto letter = [](const QString &text) {
            const QString t = text.trimmed().toUpper();
            return t.size() == 1 && t[0] >= 'A' && t[0] <= 'E' ? t : QString();
        };
        row["marked"] = letter(q["marcada"].toString());
        QString key = keyInPdf ? letter(q["gabarito"].toString()) : QString();
        if (!key.isEmpty())
            fromPdf = true;
        else if (number <= typed.size() && !typed[number - 1].isEmpty()) {
            key = typed[number - 1];
            fromTyped = true;
        }
        row["key"] = key;
        const QString named = q["banca"].toString().simplified().left(40);
        row["board"] = named.isEmpty() ? board : named;
        byNumber[number] = row;
    }
    // Every question has a row, the ones Claude missed too, to fill by hand.
    for (int n = 1; n <= count; ++n)
        if (!byNumber.contains(n))
            byNumber[n] = QVariantMap{{"number", n}, {"subject", 0}, {"subjectName", QString()}, {"outside", QString()}, {"topic", 0}, {"topicName", QString()},
                                      {"marked", QString()}, {"key", n <= typed.size() ? typed[n - 1] : QString()}, {"board", board}};
    m_busy = false;
    m_pages.reset();
    emit changed();
    emit examRead(QVariantList(byNumber.begin(), byNumber.end()), fromPdf && fromTyped ? "both" : fromPdf ? "pdf" : fromTyped ? "typed" : "none",
                  answer["marcas_encontradas"].toBool(), answer["observacao"].toString());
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
