#include "library.h"

#include "documenttext.h"

#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QLocale>
#include <QMarginsF>
#include <QPdfWriter>
#include <QProcess>
#include <QRandomGenerator>
#include <QRegularExpression>
#include <QSaveFile>
#include <QStandardPaths>
#include <QTextBlock>
#include <QTextCursor>
#include <QTextDocument>
#include <QTextDocumentFragment>
#include <QTextTable>
#include <algorithm>

using namespace planner;

namespace {

constexpr int MostSource = 120000, MostBatch = 10;
constexpr qint64 MostBytes = 50 * 1024 * 1024;
const QColor Highlight("#ffd54a");

QString resource(const QString &name) {
    QFile file(":/ai/" + name);
    return file.open(QIODevice::ReadOnly) ? QString::fromUtf8(file.readAll()) : QString();
}
QString text(const QJsonObject &object) { return QString::fromUtf8(QJsonDocument(object).toJson(QJsonDocument::Compact)); }
QJsonObject object(const QVariant &json) { return QJsonDocument::fromJson(json.toString().toUtf8()).object(); }

QString fenced(const QString &name, const QString &content) {
    const QString code = QString::number(QRandomGenerator::system()->generate64(), 16);
    return name + ":\n<<<DOCUMENTO " + code + ">>>\n" + content + "\n<<<FIM DOCUMENTO " + code + ">>>\n";
}

// Markdown of the agent's, with nothing in it that isn't text.
QString harmless(QString markdown) {
    static const QRegularExpression tag(R"(<[a-zA-Z/!][^>]*>)"), picture(R"(!\[([^\]]*)\]\([^)]*\))"), link(R"(\[([^\]]+)\]\([^)]*\))");
    return markdown.remove(tag).replace(picture, "\\1").replace(link, "\\1").trimmed();
}

// A block as a document, to be shown, exported or searched the same way.
void fill(QTextDocument &document, const QJsonObject &block) {
    const QString kind = block["tipo"].toString(), body = block["texto"].toString();
    if (kind == "codigo" || kind == "formula") {
        QTextCharFormat format;
        format.setFontFamilies({"monospace"});
        QTextCursor(&document).insertText(body, format);
    } else {
        document.setMarkdown(body, QTextDocument::MarkdownFeatures(QTextDocument::MarkdownDialectGitHub) | QTextDocument::MarkdownNoHTML);
    }
}

void paint(QTextDocument &document, const QStringList &quotes) {
    for (const QString &quote : quotes) {
        // A selection crosses paragraphs; each piece is found on its own.
        for (const QString &piece : quote.split(QRegularExpression("[\\n\\x{2029}\\t]+"), Qt::SkipEmptyParts)) {
            QTextCursor found = document.find(piece.trimmed(), 0, QTextDocument::FindCaseSensitively);
            if (found.isNull())
                continue;
            QTextCharFormat format;
            format.setBackground(Highlight);
            format.setForeground(Qt::black);
            found.mergeCharFormat(format);
        }
    }
}

// Only the body: the page says how big and in what color.
QString htmlOf(QTextDocument &document) {
    static const QRegularExpression sizes(R"((?:font-size|font-family|margin-(?:top|bottom|left|right)|-qt-block-indent|text-indent):[^;"]*;?)");
    QString html = document.toHtml();
    const int from = html.indexOf("<body"), start = html.indexOf('>', from) + 1, end = html.lastIndexOf("</body>");
    html = from >= 0 ? html.mid(start, end - start) : html;
    QString out;
    int at = 0;
    for (auto it = sizes.globalMatch(html); it.hasNext();) {
        const auto match = it.next();
        const bool mono = match.captured().contains("monospace");
        out += html.mid(at, match.capturedStart() - at) + (mono ? match.captured() : QString());
        at = match.capturedEnd();
    }
    out += html.mid(at);
    return out.replace("<table", "<table cellpadding=\"4\"").trimmed();
}

const QStringList Sections{"objetivos", "explicacao", "exemplos", "pegadinhas", "resumo"};

} // namespace

Library::Library(Backend *backend, Agent *agent, FilePicker *picker, Fetcher *fetcher, const QString &folder, QObject *parent)
    : QObject(parent), m_backend(backend), m_agent(agent), m_picker(picker), m_fetcher(fetcher), m_folder(folder) {
    connect(m_agent, &Agent::answered, this, &Library::answered);
    connect(m_agent, &Agent::failed, this, [this](const QString &code, qint64 resumeAt, const QString &) {
        if (m_busy.isEmpty())
            return;
        m_batch.clear();  // what stopped one would stop the others
        const QString error = Agent::trouble(code, resumeAt);
        emit notify(tr("Claude couldn't finish"), error, false);
        idle(error);
    });
    connect(m_picker, &FilePicker::selected, this, &Library::addFile);
    connect(m_picker, &FilePicker::failed, this, &Library::toast);
    connect(m_fetcher, &Fetcher::failed, this, [this](const QString &message) {
        if (m_busy == "download")
            idle(message);
    });
    connect(m_fetcher, &Fetcher::fetched, this, [this](const QUrl &url, const QByteArray &body, const QString &contentType) {
        if (m_busy != "download")
            return;
        if (body.startsWith("%PDF")) {
            const QString temporary = QDir::tempPath() + "/omastudy-" + QString::number(QRandomGenerator::global()->generate()) + ".pdf";
            QFile file(temporary);
            if (file.open(QIODevice::WriteOnly)) {
                file.write(body);
                file.close();
                m_where = {{"url", url.toString()}, {"temporary", temporary}};
                addFile(temporary);
                return;
            }
        }
        const QString page = Fetcher::textOf(body, contentType);
        if (page.size() < 400)
            return idle(tr("That page came almost empty. Open it yourself and attach its text or its PDF."));
        if (const int document = store(m_wantedTitle, {}, url.toString(), page, 1))
            link(document, "official", m_wantedTitle);
        idle();
    });
    connect(m_backend, &Backend::changed, this, &Library::build);
    connect(m_backend, &Backend::restored, this, [this] {
        cancel();
        stopReading();
        m_topic = 0;
        build();
    });
    m_tick.setInterval(1000);
    connect(&m_tick, &QTimer::timeout, this, &Library::ticked);
    build();
}

bool Library::attempt(const std::function<void()> &change) {
    if (!db())
        return false;
    try {
        db()->begin();
        change();
        db()->commit();
        return true;
    } catch (const DatabaseError &error) {
        db()->rollback();
        emit toast(tr("Nothing was changed: %1").arg(QString::fromUtf8(error.what())));
        return false;
    }
}

void Library::ask(const QString &what, const Agent::Request &request) {
    m_busy = what;
    m_error.clear();
    m_since.start();
    m_tick.start();
    emit changed();
    m_agent->ask(request);
}

void Library::idle(const QString &error) {
    m_busy.clear();
    m_error = error;
    m_since.invalidate();
    m_tick.stop();
    build();
}

void Library::cancel() {
    m_batch.clear();
    if (m_busy.isEmpty())
        return;
    m_agent->cancel();
    m_fetcher->cancel();
    idle();
}

void Library::open(int topic) {
    if (topic != m_topic && m_busy.isEmpty()) {
        m_offers.clear();
        m_error.clear();
    }
    m_topic = topic;
    build();
}

bool Library::has(int topic) const { return db() && !db()->value("SELECT 1 FROM materials WHERE topic_id = ?", {topic}).isNull(); }

bool Library::needsLaw(const QString &name) {
    static const QRegularExpression law(R"(\b(?:lei|decreto|resolu[çc][ãa]o|s[úu]mula|constitui[çc][ãa]o|c[óo]digo (?:de [ée]tica|de conduta|civil|penal|tribut)|emenda|portaria|estatuto|regimento|medida provis[óo]ria|LGPD|LAI)\b)",
                                        QRegularExpression::CaseInsensitiveOption);
    return law.match(name).hasMatch();
}

// --- sources

int Library::store(const QString &name, const QByteArray &bytes, const QString &url, const QString &raw, int pages) {
    const QString hash = QCryptographicHash::hash(bytes.isEmpty() ? raw.toUtf8() : bytes, QCryptographicHash::Sha256).toHex();
    int id = db() ? db()->value("SELECT id FROM documents WHERE sha256 = ?", {hash}).toInt() : 0;
    if (id || !db())
        return id;
    QVariant stored;
    if (!bytes.isEmpty()) {
        const QString file = "documents/" + hash + ".pdf";
        QDir(m_folder).mkpath("documents");
        QSaveFile copy(m_folder + '/' + file);
        copy.setDirectWriteFallback(false);
        if (!copy.open(QIODevice::WriteOnly) || copy.write(bytes) != bytes.size() || !copy.commit()) {
            emit toast(tr("The file couldn't be read or copied."));
            return 0;
        }
        stored = file;
    }
    attempt([&] {
        id = db()->insert("documents", {{"sha256", hash}, {"original_name", name}, {"stored_path", stored}, {"source_url", url.isEmpty() ? QVariant() : url},
                                        {"page_count", qMax(1, pages)}, {"text_raw", raw.isEmpty() ? QString("") : raw}, {"added_at", m_backend->clock()->secs()}});
    });
    return id;
}

void Library::link(int document, const QString &kind, const QString &title) {
    if (!document || !m_topic || !db()->value("SELECT 1 FROM sources WHERE topic_id = ? AND document_id = ?", {m_topic, document}).isNull())
        return;
    if (attempt([&] { db()->insert("sources", {{"topic_id", m_topic}, {"document_id", document}, {"kind", kind}, {"title", title.simplified().isEmpty() ? tr("Text") : title.simplified()}}); }))
        emit toast(tr("Added to the sources of this topic."));
}

void Library::attach() { m_picker->openPdf(); }

void Library::addFile(const QString &path) {
    const bool downloaded = m_busy == "download" && path == m_where["temporary"].toString();
    const QString url = downloaded ? m_where["url"].toString() : QString();
    const QString title = downloaded ? m_wantedTitle : QFileInfo(path).completeBaseName();
    auto done = [this, downloaded, path](const QString &error) {
        if (downloaded) {
            QFile::remove(path);
            idle(error);
        } else if (!error.isEmpty()) {
            emit toast(error);
        }
    };
    QFile file(path);
    if (!m_topic || !file.open(QIODevice::ReadOnly) || file.size() > MostBytes)
        return done(tr("The file couldn't be read or copied."));
    const QByteArray bytes = file.readAll();
    if (!bytes.left(1024).contains("%PDF"))
        return done(tr("This file isn't a PDF."));
    const int topic = m_topic;
    auto *process = new QProcess(this);
    connect(process, &QProcess::errorOccurred, this, [=, this](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart) {
            process->deleteLater();
            done(tr("Reading a PDF needs poppler, which isn't installed."));
        }
    });
    connect(process, &QProcess::finished, this, [=, this](int code) {
        process->deleteLater();
        const QString raw = QString::fromUtf8(process->readAllStandardOutput());
        if (code)
            return done(tr("This PDF can't be opened: it is damaged or has a password."));
        const DocumentText text(raw, {});
        if (const int document = store(QFileInfo(path).fileName(), bytes, url, raw, text.pageCount())) {
            const int before = m_topic;
            m_topic = topic;  // the one it was asked for
            link(document, downloaded ? "official" : "own", title);
            m_topic = before;
        }
        // It can still be read by the user, only not by Claude.
        if (!text.trouble().isEmpty())
            emit toast(tr("This PDF has no text to select or to send: it can only be looked at."));
        done({});
        build();
    });
    QTimer::singleShot(60000, process, [process] { process->kill(); });
    process->start("pdftotext", {"-enc", "UTF-8", path, "-"});
}

bool Library::addText(const QString &title, const QString &text) {
    if (text.trimmed().size() < 20 || !m_topic)
        return false;
    const int document = store(title.simplified().isEmpty() ? tr("Pasted text") : title.simplified(), {}, {}, text.trimmed(), 1);
    if (document)
        link(document, "own", title.simplified().isEmpty() ? tr("Pasted text") : title);
    build();
    return document > 0;
}

void Library::findSources() {
    if (!m_busy.isEmpty() || !db() || !m_topic)
        return;
    const Row row = db()->row("SELECT t.name, s.name AS subject FROM topics t JOIN subjects s ON s.id = t.subject_id WHERE t.id = ?", {m_topic});
    m_offers.clear();
    m_asked = m_topic;
    Agent::Request request{"sonnet", "low", resource("material_system.txt"),
                           "TAREFA: sources, versão 1\n" + fenced("ASSUNTO", row["subject"].toString() + ": " + row["name"].toString()) + resource("sources.txt"), resource("sources.json"), 5};
    request.search = true;
    ask("sources", request);
}

void Library::download(const QString &url, const QString &title) {
    if (!m_busy.isEmpty())
        return;
    m_busy = "download";
    m_asked = m_topic;
    m_wantedTitle = title;
    m_error.clear();
    m_since.start();
    m_tick.start();
    emit changed();
    m_fetcher->get(QUrl(url));
}

bool Library::removeSource(int source) {
    const bool ok = attempt([&] { db()->run("DELETE FROM sources WHERE id = ?", {source}); });
    build();
    return ok;
}

QList<Library::Source> Library::sourcesOf(int topic) const {
    QList<Source> list;
    if (db())
        for (const Row &row : db()->rows("SELECT s.id, s.document_id, s.title, d.text_raw FROM sources s JOIN documents d ON d.id = s.document_id WHERE s.topic_id = ? ORDER BY s.kind DESC, s.id", {topic}))
            list << Source{row["id"].toInt(), row["document_id"].toInt(), QString("f%1").arg(list.size() + 1), row["title"].toString(), row["text_raw"].toString()};
    return list;
}

// All of it when it fits; otherwise the passages that speak of the topic, in
// their order, each with its neighbours (I25).
QString Library::sourceText(int topic, const QString &wanted, int most) const {
    const QList<Source> sources = sourcesOf(topic);
    qsizetype total = 0;
    for (const Source &one : sources)
        total += one.text.size();
    QSet<QString> words;
    static const QRegularExpression word(R"([\p{L}\d]{4,})");
    for (auto it = word.globalMatch(Store::key(wanted)); it.hasNext();)
        words << it.next().captured().left(7);
    QString out;
    for (const Source &one : sources) {
        QString body = one.text;
        const int share = total > most ? int(double(most) * one.text.size() / total) : int(one.text.size());
        if (total > most) {
            QStringList parts;
            for (int at = 0; at < body.size(); at += 1500)
                parts << body.mid(at, 1500);
            QList<QPair<int, int>> order;
            for (int i = 0; i < parts.size(); ++i) {
                const QString key = Store::key(parts[i]);
                int score = 0;
                for (const QString &one : std::as_const(words))
                    score += qMin<int>(5, key.count(one));
                order << QPair<int, int>{-score, i};
            }
            std::sort(order.begin(), order.end());
            QSet<int> taken;
            int size = 0;
            for (const auto &[score, i] : std::as_const(order))
                for (int near : {i, i - 1, i + 1})
                    if (near >= 0 && near < parts.size() && !taken.contains(near) && size + 1500 <= share && (score < 0 || near == i)) {
                        taken << near;
                        size += 1500;
                    }
            body.clear();
            int last = -1;
            for (int i = 0; i < parts.size(); ++i)
                if (taken.contains(i)) {
                    body += (last >= 0 && last != i - 1 ? "\n[...]\n" : "") + parts[i];
                    last = i;
                }
        }
        out += fenced("FONTE " + one.code + " (" + one.title + ")", body.trimmed());
    }
    return out;
}

// --- the material

// What the agent says of a block counts for nothing: its quotes are looked for.
QJsonObject Library::checked(QJsonObject block, const QList<Source> &sources) const {
    static const QRegularExpression fact(R"(\b(?:art(?:igo)?s?\.?\s*\d|lei\s+n|lei\s+\d|\d{1,2}/\d{1,2}/\d{2,4}|(?:19|20)\d{2}\b|\d+(?:[.,]\d+)?\s*%|vers[ãa]o\s+\d))", QRegularExpression::CaseInsensitiveOption);
    const QString kind = block["tipo"].toString();
    QString body = block["texto"].toString();
    body = kind == "codigo" || kind == "formula" ? body.trimmed() : harmless(body);
    static const QRegularExpression fence(R"(^```\w*\n|\n?```$)");
    if (kind == "codigo")
        body.remove(fence);
    block["texto"] = body;
    const bool claim = kind != "titulo" && (block["natureza"] == "afirmacao" || fact.match(body).hasMatch());
    QJsonArray quotes;
    bool missing = false;
    for (const QJsonValue &value : block["citacoes"].toArray()) {
        QJsonObject quote = value.toObject();
        const QString said = quote["trecho"].toString().simplified();
        if (said.size() < 20 || said.size() > 400)
            continue;
        bool found = false;
        for (const Source &source : sources)
            if (source.code == quote["fonte_id"].toString()) {
                const auto place = DocumentText(source.text, {}).find(said);
                found = place.found();
                quote["titulo"] = source.title;
                quote["pagina"] = found ? place.pageStart : 0;
                quote["documento"] = source.document;
            }
        missing = missing || !found;
        if (found)
            quotes << quote;
    }
    block["citacoes"] = quotes;
    block["marca"] = !claim ? "" : !quotes.isEmpty() && !missing ? "fonte" : "nao_verificado";
    return block;
}

void Library::generate(int topic, bool withMistakes) {
    if (!m_busy.isEmpty() || !db())
        return;
    const Row row = db()->row("SELECT t.name, s.name AS subject FROM topics t JOIN subjects s ON s.id = t.subject_id WHERE t.id = ?", {topic});
    if (row.isEmpty())
        return;
    QStringList items, mistakes;
    for (const Row &item : db()->rows("SELECT DISTINCT i.text FROM syllabus_items i JOIN syllabus_item_topics t ON t.item_id = i.id WHERE t.topic_id = ? AND i.removed_at IS NULL LIMIT 10", {topic}))
        items << item["text"].toString();
    const QString name = row["name"].toString();
    if (needsLaw(name + " " + items.join(' ')) && sourcesOf(topic).isEmpty()) {
        m_batch.clear();
        m_asked = topic;
        return idle(tr("This topic is about a law, so it needs its text as a source first: a law from memory may be wrong or out of date."));
    }
    if (withMistakes)
        for (const Row &one : db()->rows("SELECT question, answer, reasoning FROM mistakes WHERE topic_id = ? AND question IS NOT NULL ORDER BY due_on IS NULL, created_at DESC LIMIT 5", {topic}))
            mistakes << one["question"].toString().left(1500) + "\nResposta certa: " + (one["answer"].isNull() ? "não informada" : one["answer"].toString())
                            + (one["reasoning"].isNull() ? QString() : "\nRaciocínio do estudante: " + one["reasoning"].toString().left(600));
    m_asked = topic;
    const QString sources = sourceText(topic, name + ' ' + items.join(' '), MostSource);
    ask("material", {"sonnet", "medium", resource("material_system.txt"),
                     "TAREFA: material, versão 1\n" + fenced("ASSUNTO", row["subject"].toString() + ": " + name) + fenced("EDITAL", items.isEmpty() ? name : items.join('\n'))
                         + fenced("ERROS DO ESTUDANTE", mistakes.isEmpty() ? "nenhum" : mistakes.join("\n\n")) + (sources.isEmpty() ? "FONTES: nenhuma\n" : sources) + resource("material.txt"),
                     resource("material.json"), 15});
}

QVariantList Library::nextTopics() const {
    QVariantList list;
    if (!db())
        return list;
    const Store::Loaded &loaded = m_backend->loaded();
    QSet<int> seen;
    for (const auto &turn : loaded.state.queue)
        for (int t : loaded.state.subjects[turn.subject].topics) {
            const planner::Topic &topic = loaded.state.topics[t];
            // The one each subject is on, or comes to next.
            if (topic.memory || topic.theoryDone || topic.theoryGoal == 0 || topic.weight <= 0 || loaded.state.depth.value(t, Depth::Complete) == Depth::Out || has(topic.id))
                continue;
            if (seen.contains(topic.id) || list.size() == MostBatch)
                continue;
            if (needsLaw(loaded.topics[t].name) && db()->value("SELECT 1 FROM sources WHERE topic_id = ?", {topic.id}).isNull())
                continue;
            seen << topic.id;
            list << QVariantMap{{"topic", topic.id}, {"name", loaded.topics[t].name}};
            break;
        }
    return list;
}

void Library::generateNext() {
    if (!m_busy.isEmpty())
        return;
    m_batch.clear();
    for (const QVariant &one : nextTopics())
        m_batch << one.toMap()["topic"].toInt();
    nextInBatch();
}

void Library::nextInBatch() {
    while (!m_batch.isEmpty() && m_busy.isEmpty()) {
        const int topic = m_batch.takeFirst();
        generate(topic, true);
    }
}

void Library::answered(const QJsonObject &answer) {
    const QString what = m_busy;
    const QString name = db() ? db()->value("SELECT name FROM topics WHERE id = ?", {m_asked}).toString() : QString();
    if (what.isEmpty())
        return;
    if (what == "sources") {
        for (const QJsonValue &value : answer["fontes"].toArray()) {
            const QJsonObject one = value.toObject();
            const QUrl url(one["url"].toString());
            if (url.isValid() && url.scheme() == "https" && m_offers.size() < 5)
                m_offers << QVariantMap{{"url", url.toString()}, {"title", one["titulo"].toString().simplified()}, {"who", one["orgao"].toString().simplified()},
                                        {"why", one["motivo"].toString().simplified()}, {"allowed", Fetcher::allowed(url)}};
        }
        return idle(m_offers.isEmpty() ? tr("No official page was found. Attach a PDF or a text of your own.") : QString());
    }
    if (what == "explain") {
        const QString reply = answer["resposta"].toString().trimmed();
        if (!reply.isEmpty())
            mark("answer", m_where, (m_question.isEmpty() ? QString() : m_question + "\n\n") + reply + (answer["sem_fonte"].toBool() ? "\n\n" + tr("Not verified: it goes beyond the sources.") : QString()));
        idle(reply.isEmpty() ? Agent::trouble("answer") : QString());
        return;
    }
    const QList<Source> sources = sourcesOf(m_asked);
    if (what == "block") {
        const QString id = m_where["block"].toString();
        const QJsonArray given = answer["bloco"].toArray();
        const bool fixed = answer["situacao"] == "corrigido" && !given.isEmpty() && !given[0].toObject()["texto"].toString().trimmed().isEmpty();
        if (fixed) {
            QJsonObject content = object(db()->value("SELECT content FROM materials WHERE topic_id = ?", {m_asked}));
            QJsonArray blocks = content["blocos"].toArray();
            for (int i = 0; i < blocks.size(); ++i)
                if (blocks[i].toObject()["id"].toString() == id) {
                    QJsonObject one = given[0].toObject();
                    one["id"] = id;
                    one["secao"] = blocks[i].toObject()["secao"];
                    blocks[i] = checked(one, sources);
                }
            content["blocos"] = blocks;
            attempt([&] { db()->run("UPDATE materials SET content = ? WHERE topic_id = ?", {text(content), m_asked}); });
        }
        m_where["quote"] = QString();
        mark("answer", m_where, (fixed ? tr("Corrected.") : answer["situacao"] == "mantido" ? tr("Checked, and kept as it was.") : tr("The sources aren't enough to tell.")) + " "
                                    + answer["explicacao"].toString().simplified());
        return idle();
    }
    // The material.
    QJsonArray blocks;
    QSet<QString> ids;
    for (const QString &section : Sections)
        for (const QJsonValue &value : answer["blocos"].toArray()) {
            QJsonObject one = value.toObject();
            if (one["secao"].toString() != section || one["texto"].toString().trimmed().isEmpty())
                continue;
            // The section is already named above it.
            if (one["tipo"] == "titulo" && Sections.contains(Store::key(one["texto"].toString())))
                continue;
            QString id = one["id"].toString();
            if (id.isEmpty() || ids.contains(id))
                id = QString("x%1").arg(blocks.size());
            ids << id;
            one["id"] = id;
            blocks << checked(one, sources);
        }
    if (answer["situacao"] != "ok" || blocks.size() < 3) {
        idle(answer["situacao"] == "fonte_insuficiente" ? tr("The sources of “%1” don't cover it. Attach others.").arg(name) : Agent::trouble("answer"));
        return nextInBatch();
    }
    QJsonArray questions;
    for (const QJsonValue &value : answer["perguntas"].toArray())
        if (!value.toObject()["pergunta"].toString().trimmed().isEmpty() && !value.toObject()["resposta"].toString().trimmed().isEmpty() && questions.size() < 10)
            questions << QJsonObject{{"pergunta", harmless(value.toObject()["pergunta"].toString())}, {"resposta", harmless(value.toObject()["resposta"].toString())}};
    const QJsonObject content{{"titulo", answer["titulo"].toString().simplified()}, {"blocos", blocks}, {"perguntas", questions}, {"lacunas", answer["lacunas"]}};
    const bool ok = attempt([&] {
        db()->run("INSERT INTO materials(topic_id, content, created_at) VALUES(?, ?, ?) ON CONFLICT(topic_id) DO UPDATE SET content = excluded.content, last_block = '', created_at = excluded.created_at",
                  {m_asked, text(content), m_backend->clock()->secs()});
    });
    idle();
    if (ok && m_batch.isEmpty())
        emit notify(tr("Material ready"), name, false);
    nextInBatch();
}

void Library::report(const QString &block, const QString &problem) {
    if (!m_busy.isEmpty() || !db())
        return;
    const QJsonObject content = object(db()->value("SELECT content FROM materials WHERE topic_id = ?", {m_topic}));
    for (const QJsonValue &value : content["blocos"].toArray())
        if (value.toObject()["id"].toString() == block) {
            m_asked = m_topic;
            m_where = {{"block", block}, {"quote", ""}};
            const QString body = value.toObject()["texto"].toString();
            const QString sources = sourceText(m_topic, body, 60000);
            ask("block", {"sonnet", "medium", resource("material_system.txt"),
                          "TAREFA: block, versão 1\n" + fenced("BLOCO", text(value.toObject())) + fenced("PROBLEMA RELATADO", problem.trimmed().isEmpty() ? "não explicado" : problem)
                              + (sources.isEmpty() ? "FONTES: nenhuma\n" : sources) + resource("block.txt"),
                          resource("block.json"), 5});
            return;
        }
}

bool Library::editBlock(const QString &block, const QString &body) {
    if (body.trimmed().isEmpty() || !db())
        return false;
    QJsonObject content = object(db()->value("SELECT content FROM materials WHERE topic_id = ?", {m_topic}));
    QJsonArray blocks = content["blocos"].toArray();
    bool found = false;
    for (int i = 0; i < blocks.size(); ++i)
        if (QJsonObject one = blocks[i].toObject(); one["id"].toString() == block) {
            one["texto"] = one["tipo"] == "codigo" || one["tipo"] == "formula" ? body.trimmed() : harmless(body);
            one["marca"] = "revisado";
            blocks[i] = one;
            found = true;
        }
    content["blocos"] = blocks;
    const bool ok = found && attempt([&] { db()->run("UPDATE materials SET content = ? WHERE topic_id = ?", {text(content), m_topic}); });
    build();
    return ok;
}

int Library::questionsToCards() {
    if (!db())
        return 0;
    int made = 0;
    const QJsonObject content = object(db()->value("SELECT content FROM materials WHERE topic_id = ?", {m_topic}));
    attempt([&] {
        for (const QJsonValue &value : content["perguntas"].toArray()) {
            const QString front = value.toObject()["pergunta"].toString(), back = value.toObject()["resposta"].toString();
            if (!db()->value("SELECT 1 FROM flashcards WHERE topic_id = ? AND front = ?", {m_topic, front}).isNull())
                continue;
            db()->insert("flashcards", {{"topic_id", m_topic}, {"origin", "agent"}, {"front", front}, {"back", back},
                                        {"due_on", m_backend->studyDay().addDays(1).toString(Qt::ISODate)}, {"created_at", m_backend->clock()->secs()}});
            ++made;
        }
    });
    m_backend->refresh();
    emit toast(made ? tr("%Ln cards added to the notebook.", "", made) : tr("These questions are already in the notebook."));
    return made;
}

void Library::keepPlace(const QString &block) {
    if (db() && m_topic)
        attempt([&] { db()->run("UPDATE materials SET last_block = ? WHERE topic_id = ?", {block.isEmpty() ? QString("") : block, m_topic}); });
}

bool Library::removeMaterial(int topic) {
    const bool ok = attempt([&] {
        db()->run("DELETE FROM materials WHERE topic_id = ?", {topic});
        db()->run("DELETE FROM annotations WHERE topic_id = ?", {topic});
    });
    build();
    return ok;
}

QString Library::plainMaterial(const Database &db, int topic, int most) {
    QString out;
    for (const QJsonValue &value : object(db.value("SELECT content FROM materials WHERE topic_id = ?", {topic}))["blocos"].toArray()) {
        const QJsonObject one = value.toObject();
        // What has no source isn't worth building on.
        if (one["marca"] != "nao_verificado")
            out += one["texto"].toString() + "\n\n";
        if (out.size() > most)
            break;
    }
    return out.left(most).trimmed();
}

// --- marks

int Library::mark(const QString &kind, const QVariantMap &where, const QString &body) {
    if (!db() || (kind == "highlight" && where["quote"].toString().trimmed().isEmpty()))
        return 0;
    const bool inPdf = where.contains("page");
    if (inPdf ? !where["document"].toInt() && !m_document : !m_topic && !m_asked)
        return 0;
    int id = 0;
    attempt([&] {
        Row row{{"kind", kind}, {"quote", where["quote"].toString().isEmpty() ? QString("") : where["quote"]}, {"body", body.isEmpty() ? QString("") : body}, {"created_at", m_backend->clock()->secs()}};
        if (inPdf)
            row.insert({{"document_id", where["document"].toInt() ? where["document"].toInt() : m_document}, {"page", where["page"]}, {"start_index", where["start"]}, {"end_index", where["end"]}});
        else
            row.insert({{"topic_id", m_busy.isEmpty() ? m_topic : m_asked}, {"block_id", where["block"]}});
        id = db()->insert("annotations", row);
    });
    build();
    return id;
}

bool Library::editMark(int id, const QString &body) {
    const bool ok = attempt([&] { db()->update("annotations", id, {{"body", body.trimmed().isEmpty() ? QString("") : body.trimmed()}, {"kind", "note"}}); });
    build();
    return ok;
}

bool Library::removeMark(int id) {
    const bool ok = attempt([&] { db()->run("DELETE FROM annotations WHERE id = ?", {id}); });
    build();
    return ok;
}

void Library::ask(const QVariantMap &where, const QString &question) {
    if (!m_busy.isEmpty() || !db())
        return;
    m_where = where;
    m_question = question.trimmed();
    QString context, sources;
    const QString quote = where["quote"].toString();
    if (where.contains("page")) {
        m_where["document"] = m_document;
        const QStringList pages = db()->value("SELECT text_raw FROM documents WHERE id = ?", {m_document}).toString().split('\f');
        context = pages.value(where["page"].toInt()).left(6000);
    } else {
        for (const QJsonValue &value : object(db()->value("SELECT content FROM materials WHERE topic_id = ?", {m_topic}))["blocos"].toArray())
            if (const QJsonObject one = value.toObject(); one["id"] == where["block"].toString()) {
                context = one["texto"].toString();
                for (const QJsonValue &cited : one["citacoes"].toArray())
                    sources += cited.toObject()["titulo"].toString() + ": " + cited.toObject()["trecho"].toString() + '\n';
            }
    }
    m_asked = m_topic;
    const QString name = db()->value("SELECT name FROM topics WHERE id = ?", {m_topic}).toString();
    ask("explain", {"sonnet", "low", resource("material_system.txt"),
                    "TAREFA: explain, versão 1\n" + fenced("ASSUNTO", name) + fenced("TRECHO", quote.isEmpty() ? context : quote) + fenced("CONTEXTO", context)
                        + fenced("FONTES", sources.isEmpty() ? "nenhuma" : sources) + fenced("PERGUNTA", m_question.isEmpty() ? "nenhuma" : m_question) + resource("explain.txt"),
                    resource("explain.json"), 3});
}

// --- a PDF of the user's own

bool Library::read(int source) {
    const Row row = db() ? db()->row("SELECT s.title, d.* FROM sources s JOIN documents d ON d.id = s.document_id WHERE s.id = ?", {source}) : Row();
    if (row["stored_path"].isNull()) {
        if (!row.isEmpty())
            emit toast(tr("This source is a text, with no pages to open."));
        return false;
    }
    if (m_pdf.load(m_folder + '/' + row["stored_path"].toString()) != QPdfDocument::Error::None) {
        emit toast(tr("This PDF can't be opened: it is damaged or has a password."));
        return false;
    }
    m_document = row["id"].toInt();
    m_error.clear();
    build();
    return true;
}

void Library::stopReading() {
    m_document = 0;
    m_pdf.close();
    build();
}

QVariantList Library::marksOf(int page) const {
    QVariantList list;
    if (db() && m_document)
        for (const Row &row : db()->rows("SELECT id, start_index, end_index FROM annotations WHERE document_id = ? AND page = ? AND start_index IS NOT NULL AND end_index > start_index", {m_document, page}))
            list << QVariantMap{{"id", row["id"]}, {"start", row["start_index"]}, {"end", row["end_index"]}};
    return list;
}

void Library::keepPage(int page) {
    if (db() && m_document)
        attempt([&] { db()->update("documents", m_document, {{"last_page", page}}); });
}

QString Library::filePath() const {
    const QString stored = db() ? db()->value("SELECT stored_path FROM documents WHERE id = ?", {m_document}).toString() : QString();
    return stored.isEmpty() ? QString() : m_folder + '/' + stored;
}

// --- the material as a PDF, with its marks

QString Library::exportPdf() {
    const Row row = db() ? db()->row("SELECT m.content, t.name, s.name AS subject FROM materials m JOIN topics t ON t.id = m.topic_id JOIN subjects s ON s.id = t.subject_id WHERE m.topic_id = ?", {m_topic}) : Row();
    if (row.isEmpty())
        return {};
    const QJsonObject content = object(row["content"]);
    QHash<QString, QStringList> quotes, notes;
    for (const Row &mark : db()->rows("SELECT * FROM annotations WHERE topic_id = ? ORDER BY id", {m_topic})) {
        quotes[mark["block_id"].toString()] << mark["quote"].toString();
        if (!mark["body"].toString().isEmpty())
            notes[mark["block_id"].toString()] << mark["body"].toString();
    }
    QTextDocument page;
    page.setDefaultFont(QFont("sans-serif", 11));
    QTextCursor cursor(&page);
    QTextBlockFormat gap;
    gap.setBottomMargin(8);
    auto line = [&](const QString &text, int size, bool bold, const QColor &color) {
        QTextCharFormat format;
        format.setFontPointSize(size);
        format.setFontWeight(bold ? QFont::Bold : QFont::Normal);
        format.setForeground(color);
        cursor.insertBlock(gap);
        cursor.insertText(text, format);
    };
    line(row["name"].toString(), 20, true, Qt::black);
    line(row["subject"].toString(), 11, false, Qt::darkGray);
    for (const QJsonValue &value : content["blocos"].toArray()) {
        const QJsonObject one = value.toObject();
        if (one["tipo"] == "titulo") {
            line(one["texto"].toString(), 14, true, Qt::black);
            continue;
        }
        QTextDocument block;
        block.setDefaultFont(page.defaultFont());
        fill(block, one);
        paint(block, quotes.value(one["id"].toString()));
        cursor.insertBlock(gap, QTextCharFormat());
        cursor.insertFragment(QTextDocumentFragment(&block));
        cursor.movePosition(QTextCursor::End);
        if (one["marca"] == "nao_verificado")
            line(tr("not verified"), 8, false, QColor("#a04000"));
        for (const QJsonValue &cited : one["citacoes"].toArray())
            line("“" + cited.toObject()["trecho"].toString() + "” " + cited.toObject()["titulo"].toString(), 8, false, Qt::darkGray);
        for (const QString &note : notes.value(one["id"].toString()))
            line(tr("Note: %1").arg(note), 10, false, QColor("#1a4f9c"));
    }
    if (!content["perguntas"].toArray().isEmpty())
        line(tr("Questions to remember by"), 14, true, Qt::black);
    for (const QJsonValue &value : content["perguntas"].toArray()) {
        line(value.toObject()["pergunta"].toString(), 11, true, Qt::black);
        line(value.toObject()["resposta"].toString(), 11, false, Qt::black);
    }
    QDir(m_folder).mkpath("materials");
    static const QRegularExpression unsafe(R"([^\p{L}\d]+)");
    const QString path = m_folder + "/materials/" + QString(row["name"].toString()).replace(unsafe, "-").left(60) + QString("-%1.pdf").arg(m_topic);
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly)) {
        emit toast(tr("The file couldn't be written: %1").arg(file.errorString()));
        return {};
    }
    {
        QPdfWriter writer(&file);
        writer.setPageSize(QPageSize(QPageSize::A4));
        writer.setPageMargins(QMarginsF(20, 18, 20, 18), QPageLayout::Millimeter);
        writer.setTitle(row["name"].toString());
        writer.setCreator("Omastudy");
        page.print(&writer);
    }
    if (!file.commit()) {
        emit toast(tr("The file couldn't be written: %1").arg(file.errorString()));
        return {};
    }
    return path;
}

// --- what the window shows

void Library::build() {
    QList<QVariantMap> blocks, marks;
    m_current.clear();
    m_reading.clear();
    if (!db()) {
        m_blocks.setRows({});
        m_marks.setRows({});
        emit changed();
        return;
    }
    const Row topic = m_topic ? db()->row("SELECT t.name, s.name AS subject FROM topics t JOIN subjects s ON s.id = t.subject_id WHERE t.id = ?", {m_topic}) : Row();
    QHash<QString, QStringList> quotes;
    auto addMark = [&](const Row &row, const QString &place) {
        const QString kind = row["kind"].toString();
        marks << QVariantMap{{"key", "mark" + row["id"].toString()}, {"id", row["id"]}, {"kind", kind}, {"quote", row["quote"].toString().simplified()}, {"body", row["body"].toString()},
                             {"block", row["block_id"].toString()}, {"page", row["page"].isNull() ? -1 : row["page"].toInt()}, {"place", place},
                             {"kindName", kind == "answer" ? tr("from Claude") : kind == "note" ? tr("note") : tr("highlight")}};
    };
    if (!topic.isEmpty()) {
        const Row material = db()->row("SELECT * FROM materials WHERE topic_id = ?", {m_topic});
        const QJsonObject content = object(material["content"]);
        QStringList order;
        for (const QJsonValue &value : content["blocos"].toArray())
            order << value.toObject()["id"].toString();
        const Rows found = db()->rows("SELECT * FROM annotations WHERE topic_id = ? ORDER BY id", {m_topic});
        for (const Row &row : found)
            quotes[row["block_id"].toString()] << row["quote"].toString();
        if (!m_document) {
            // In the order of the text; the ones whose block is gone come last, and are never lost.
            Rows sorted = found;
            std::stable_sort(sorted.begin(), sorted.end(), [&](const Row &a, const Row &b) {
                const int x = order.indexOf(a["block_id"].toString()), y = order.indexOf(b["block_id"].toString());
                return (x < 0 ? 99999 : x) < (y < 0 ? 99999 : y);
            });
            for (const Row &row : sorted)
                addMark(row, order.contains(row["block_id"].toString()) ? QString() : tr("no longer in the text"));
        }
        int claims = 0, sourced = 0;
        QString section;
        const QHash<QString, QString> names{{"objetivos", tr("What to learn")}, {"explicacao", tr("The topic")}, {"exemplos", tr("Examples")}, {"pegadinhas", tr("What trips people up")}, {"resumo", tr("In short")}};
        for (const QJsonValue &value : content["blocos"].toArray()) {
            const QJsonObject one = value.toObject();
            const QString id = one["id"].toString(), state = one["marca"].toString(), kind = one["tipo"].toString();
            claims += !state.isEmpty();
            sourced += state == "fonte" || state == "revisado";
            QTextDocument document;
            fill(document, one);
            paint(document, quotes.value(id));
            QVariantList cited;
            for (const QJsonValue &quote : one["citacoes"].toArray())
                cited << QVariantMap{{"quote", quote.toObject()["trecho"].toString()}, {"title", quote.toObject()["titulo"].toString()}, {"page", quote.toObject()["pagina"].toInt()}};
            blocks << QVariantMap{{"key", "block" + id}, {"block", id}, {"kind", kind}, {"html", htmlOf(document)}, {"text", one["texto"].toString()}, {"state", state}, {"cited", cited},
                                  {"section", one["secao"].toString() != section ? names.value(one["secao"].toString()) : QString()},
                                  {"stateName", state == "fonte" ? tr("sourced") : state == "nao_verificado" ? tr("not verified") : state == "revisado" ? tr("revised by you") : QString()}};
            section = one["secao"].toString();
        }
        QVariantList sources, questions, gaps;
        for (const Row &row : db()->rows("SELECT s.id, s.title, s.kind, d.source_url, d.stored_path, d.page_count FROM sources s JOIN documents d ON d.id = s.document_id WHERE s.topic_id = ? ORDER BY s.id", {m_topic}))
            sources << QVariantMap{{"source", row["id"]}, {"title", row["title"]}, {"url", row["source_url"].toString()}, {"pdf", !row["stored_path"].isNull()},
                                   {"detail", QStringList{row["kind"] == "official" ? tr("official") : tr("your own"), row["stored_path"].isNull() ? QString() : tr("%Ln pages", "", row["page_count"].toInt())}
                                                  .filter(QRegularExpression(".")).join(", ")}};
        for (const QJsonValue &value : content["perguntas"].toArray())
            questions << QVariantMap{{"question", value.toObject()["pergunta"].toString()}, {"answer", value.toObject()["resposta"].toString()}};
        for (const QJsonValue &value : content["lacunas"].toArray())
            gaps << value.toString();
        QStringList items;
        for (const Row &item : db()->rows("SELECT DISTINCT i.text FROM syllabus_items i JOIN syllabus_item_topics t ON t.item_id = i.id WHERE t.topic_id = ? AND i.removed_at IS NULL LIMIT 10", {m_topic}))
            items << item["text"].toString();
        m_current = {{"topic", m_topic}, {"name", topic["name"]}, {"subject", topic["subject"]}, {"has", !material.isEmpty()}, {"sources", sources}, {"questions", questions}, {"gaps", gaps},
                     {"last", material["last_block"].toString()}, {"law", needsLaw(topic["name"].toString() + ' ' + items.join(' '))},
                     {"mistakes", qMin(5, db()->value("SELECT COUNT(*) FROM mistakes WHERE topic_id = ? AND question IS NOT NULL", {m_topic}).toInt())},
                     {"checked", claims ? tr("%1 of %2 passages with a source").arg(sourced).arg(claims) : QString()}};
    }
    if (m_document) {
        const Row document = db()->row("SELECT d.*, (SELECT title FROM sources WHERE document_id = d.id LIMIT 1) AS title FROM documents d WHERE d.id = ?", {m_document});
        for (const Row &row : db()->rows("SELECT * FROM annotations WHERE document_id = ? ORDER BY page, start_index, id", {m_document}))
            addMark(row, tr("page %1").arg(row["page"].toInt() + 1));
        m_reading = {{"document", m_document}, {"title", document["title"].toString().isEmpty() ? document["original_name"] : document["title"]}, {"pages", m_pdf.pageCount()}, {"last", document["last_page"]}};
    }
    m_blocks.setRows(blocks);
    m_marks.setRows(marks);
    emit changed();
}
