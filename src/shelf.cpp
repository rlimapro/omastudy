#include "shelf.h"

#include "filepicker.h"
#include "outline.h"

#include <QDesktopServices>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QRandomGenerator>
#include <QStandardPaths>
#include <QThread>
#include <QUrl>
#include <algorithm>
#include <cmath>

namespace {

const int Parallel = std::clamp(QThread::idealThreadCount() / 2, 2, 6);  // pdftotext at once
constexpr int MostHeadings = 40;                                          // of one file, for Claude

QString resource(const QString &name) {
    QFile file(":/ai/" + name);
    return file.open(QIODevice::ReadOnly) ? QString::fromUtf8(file.readAll()) : QString();
}

QString fenced(const QString &name, const QString &content) {
    const QString code = QString::number(QRandomGenerator::system()->generate64(), 16);
    return name + ":\n<<<DOCUMENTO " + code + ">>>\n" + content + "\n<<<FIM DOCUMENTO " + code + ">>>\n";
}

QStringList pagesOf(const QByteArray &text) {
    QStringList pages = QString::fromUtf8(text).split('\f');
    if (!pages.isEmpty() && pages.last().trimmed().isEmpty())
        pages.removeLast();
    return pages;
}

bool under(const QString &path, const QString &folder) {
    const QString base = QDir::cleanPath(folder);
    return path == base || path.startsWith(base.endsWith('/') ? base : base + '/');
}

int rankOf(const QString &coverage) { return coverage == "good" ? 2 : coverage == "partial" ? 1 : 0; }

} // namespace

Shelf::Shelf(Backend *backend, QList<Agent *> agents, FilePicker *picker, Clock *clock, QObject *parent)
    : QObject(parent), m_backend(backend), m_agents(std::move(agents)), m_picker(picker), m_clock(clock), m_opener(&Shelf::openWithViewer) {
    for (Agent *agent : std::as_const(m_agents)) {
        connect(agent, &Agent::answered, this, [this, agent](const QJsonObject &answer) { answered(agent, answer); });
        connect(agent, &Agent::failed, this, [this, agent](const QString &, qint64, const QString &detail) { failed(agent, detail); });
    }
    if (m_picker)
        connect(m_picker, &FilePicker::folderSelected, this, [this](const QString &path) {
            if (m_pickingFor >= 0)
                setFolder(std::exchange(m_pickingFor, -1), path);
        });
    m_settle.setSingleShot(true);
    m_settle.setInterval(1500);
    connect(&m_settle, &QTimer::timeout, this, &Shelf::rescan);
    connect(&m_watcher, &QFileSystemWatcher::directoryChanged, this, [this] { m_settle.start(); });
    connect(m_backend, &Backend::changed, this, [this] {
        // A new plan, an undo: the folders may be others.
        if (m_lastPlan != plan()) {
            m_lastPlan = plan();
            rescan();
        } else {
            refresh();
        }
    });
    rescan();
}

Shelf::~Shelf() { cancel(); }

QList<Shelf::Scope> Shelf::scopes() const {
    QList<Scope> out;
    if (!db() || !plan())
        return out;
    for (const Row &row : db()->rows("SELECT COALESCE(plan_subject_id, 0) AS subject, path FROM shelf_folders WHERE plan_id = ? ORDER BY plan_subject_id IS NULL, plan_subject_id", {plan()}))
        out << Scope{row["subject"].toInt(), row["path"].toString()};
    return out;
}

// A file in a subject's folder is that subject's, even inside the plan's folder.
int Shelf::subjectOfFile(const QString &path, const QList<Scope> &all) const {
    int best = -1, length = -1;
    for (const Scope &scope : all)
        if (under(path, scope.folder) && (scope.subject && (best <= 0 || scope.folder.size() > length))) {
            best = scope.subject;
            length = scope.folder.size();
        }
    if (best > 0)
        return best;
    for (const Scope &scope : all)
        if (!scope.subject && under(path, scope.folder))
            return 0;
    return -1;
}

QList<int> Shelf::subjectsOfTopic(int topic) const {
    QList<int> out;
    for (const Row &row : db()->rows("SELECT DISTINCT ps.id FROM syllabus_item_topics st JOIN syllabus_items si ON si.id = st.item_id "
                                     "JOIN plan_subjects ps ON ps.id = si.plan_subject_id WHERE st.topic_id = ? AND ps.plan_id = ? AND si.removed_at IS NULL",
                                     {topic, plan()}))
        out << row["id"].toInt();
    return out;
}

QList<int> Shelf::topicIds(int subject) const {
    QList<int> out;
    for (const Row &row : db()->rows("SELECT st.topic_id, MIN(si.position) AS position FROM syllabus_items si JOIN syllabus_item_topics st ON st.item_id = si.id "
                                     "WHERE si.plan_subject_id = ? AND si.removed_at IS NULL GROUP BY st.topic_id ORDER BY position",
                                     {subject}))
        out << row["topic_id"].toInt();
    return out;
}

QList<int> Shelf::scopeTopics(int subject) const {
    if (subject)
        return topicIds(subject);
    QList<int> out;
    for (const Row &row : db()->rows("SELECT id FROM plan_subjects WHERE plan_id = ? ORDER BY position", {plan()}))
        for (int topic : topicIds(row["id"].toInt()))
            if (!out.contains(topic))
                out << topic;
    return out;
}

QList<int> Shelf::missingFor(const Row &file, int subject, QHash<int, QList<int>> &cache) const {
    if (!cache.contains(subject))
        cache.insert(subject, scopeTopics(subject));
    const QList<int> &all = cache[subject];
    const bool changed = file["checked_at"].isNull() || file["checked_size"] != file["size"] || file["checked_modified"] != file["modified"];
    if (changed)
        return all;
    QSet<int> seen;
    for (const QJsonValue &v : QJsonDocument::fromJson(file["checked_topics"].toString().toUtf8()).array())
        seen << v.toInt();
    QList<int> out;
    for (int topic : all)
        if (!seen.contains(topic))
            out << topic;
    return out;
}

void Shelf::chooseFolder(int subject) {
    if (!m_picker)
        return;
    m_pickingFor = subject;
    const QString name = subject ? db()->value("SELECT label FROM plan_subjects WHERE id = ?", {subject}).toString() : QString();
    m_picker->openFolder(subject ? tr("Folder for %1").arg(name) : tr("Folder for the whole plan"));
}

bool Shelf::setFolder(int subject, const QString &path) {
    const QString clean = QDir::cleanPath(QDir::fromNativeSeparators(path.trimmed()));
    if (!db() || !plan() || clean.isEmpty())
        return false;
    if (!QFileInfo(clean).isDir()) {
        emit toast(tr("%1 isn't a folder.").arg(clean));
        return false;
    }
    const bool ok = m_backend->perform(tr("materials folder"), [&] {
        db()->run("DELETE FROM shelf_folders WHERE plan_id = ? AND COALESCE(plan_subject_id, 0) = ?", {plan(), subject});
        db()->insert("shelf_folders", {{"plan_id", plan()}, {"plan_subject_id", subject ? QVariant(subject) : QVariant()}, {"path", clean}});
    });
    if (ok)
        rescan();
    return ok;
}

bool Shelf::clearFolder(int subject) {
    if (!db() || !plan())
        return false;
    const bool ok = m_backend->perform(tr("materials folder"), [&] {
        db()->run("DELETE FROM shelf_folders WHERE plan_id = ? AND COALESCE(plan_subject_id, 0) = ?", {plan(), subject});
    }, tr("Folder removed. Ctrl+Z brings it back."));
    if (ok)
        rescan();
    return ok;
}

bool Shelf::openFolder(int subject) {
    for (const Scope &scope : scopes())
        if (scope.subject == subject)
            return QDesktopServices::openUrl(QUrl::fromLocalFile(scope.folder));
    return false;
}

void Shelf::watch() {
    if (!m_watcher.directories().isEmpty())
        m_watcher.removePaths(m_watcher.directories());
    QStringList dirs;
    for (const Scope &scope : scopes()) {
        dirs << scope.folder;
        QDirIterator it(scope.folder, QDir::Dirs | QDir::NoDotAndDotDot, QDirIterator::Subdirectories);
        while (it.hasNext() && dirs.size() < 400)
            dirs << it.next();
    }
    dirs.removeDuplicates();
    if (!dirs.isEmpty())
        m_watcher.addPaths(dirs);
}

// What the folders hold now: new files come in unread, changed ones lose what
// was read of them, and gone ones leave. Only names and sizes: quick.
void Shelf::rescan() {
    if (!db() || !plan()) {
        refresh();
        return;
    }
    const QList<Scope> all = scopes();
    QHash<QString, QPair<qint64, qint64>> found;
    for (const Scope &scope : all) {
        QDirIterator it(scope.folder, {"*.pdf", "*.PDF"}, QDir::Files | QDir::Readable, QDirIterator::Subdirectories);
        while (it.hasNext()) {
            const QFileInfo info(it.next());
            if (!info.fileName().startsWith('.'))
                found.insert(QDir::cleanPath(info.absoluteFilePath()), {info.size(), info.lastModified().toSecsSinceEpoch()});
        }
    }
    try {
        db()->begin();
        QHash<QString, Row> known;
        for (const Row &row : db()->rows("SELECT id, path, size, modified FROM shelf_files WHERE plan_id = ?", {plan()}))
            known.insert(row["path"].toString(), row);
        for (auto it = known.cbegin(); it != known.cend(); ++it)
            if (!found.contains(it.key()))
                db()->run("DELETE FROM shelf_files WHERE id = ?", {it.value()["id"]});
        for (auto it = found.cbegin(); it != found.cend(); ++it) {
            const Row was = known.value(it.key());
            if (was.isEmpty())
                db()->insert("shelf_files", {{"plan_id", plan()}, {"path", it.key()}, {"size", it.value().first}, {"modified", it.value().second}});
            else if (was["size"].toLongLong() != it.value().first || was["modified"].toLongLong() != it.value().second)
                db()->update("shelf_files", was["id"].toInt(), {{"size", it.value().first}, {"modified", it.value().second}, {"outline", QVariant()}});
        }
        db()->commit();
    } catch (const std::exception &) {
        db()->rollback();
    }
    watch();
    refresh();
}

// The files Claude hasn't seen as they are now.
void Shelf::check() {
    if (!m_busy.isEmpty() || !db() || !plan())
        return;
    m_problem.clear();
    if (m_agents.isEmpty())
        return finish("noagent");
    if (QStandardPaths::findExecutable("pdftotext").isEmpty())
        return finish("tool");
    rescan();
    const QList<Scope> all = scopes();
    QHash<int, QList<int>> cache;
    m_fresh.clear();
    m_toRead.clear();
    for (const Row &row : db()->rows("SELECT * FROM shelf_files WHERE plan_id = ? ORDER BY path", {plan()})) {
        const int subject = subjectOfFile(row["path"].toString(), all);
        if (subject < 0)
            continue;
        const QList<int> missing = missingFor(row, subject, cache);
        if (missing.isEmpty())
            continue;
        m_fresh.insert(row["id"].toInt(), missing);
        if (row["outline"].isNull())
            m_toRead << row["id"].toInt();
    }
    if (m_fresh.isEmpty())
        return finish("nothing");
    m_found = 0;
    m_busy = "reading";
    m_done = 0;
    m_total = m_toRead.size();
    m_batches.clear();
    emit progressed();
    refresh();
    readNext();
}

void Shelf::readNext() {
    while (m_reading.size() < Parallel && !m_toRead.isEmpty()) {
        const int file = m_toRead.takeFirst();
        readOne(file, db()->value("SELECT path FROM shelf_files WHERE id = ?", {file}).toString());
    }
    if (m_reading.isEmpty() && m_toRead.isEmpty() && m_busy == "reading")
        makeBatches();
}

// Its own table of contents, or else its first lines and the headings in it.
// Two runs of pdftotext, one after the other: the first pages laid out, for
// the contents, then the whole text, for where each title really is.
void Shelf::readOne(int file, const QString &path) {
    auto *layout = new QProcess(this);
    m_reading << layout;
    connect(layout, &QProcess::finished, this, [this, layout, file, path] {
        m_reading.removeOne(layout);
        layout->deleteLater();
        if (m_busy != "reading")
            return;
        const QStringList laid = pagesOf(layout->readAllStandardOutput());
        auto *plain = new QProcess(this);
        m_reading << plain;
        connect(plain, &QProcess::finished, this, [this, plain, laid, file, path](int code) {
            m_reading.removeOne(plain);
            plain->deleteLater();
            if (m_busy != "reading")
                return;
            store(file, path, laid, code == 0 ? pagesOf(plain->readAllStandardOutput()) : QStringList());
        });
        plain->start("pdftotext", {"-enc", "UTF-8", path, "-"});
    });
    layout->start("pdftotext", {"-layout", "-enc", "UTF-8", "-l", "12", path, "-"});
}

void Shelf::store(int file, const QString &path, const QStringList &laid, const QStringList &plain) {
    QStringList lines;
    for (const outline::Section &part : outline::read(laid, plain)) {
        if (part.kind != "theory" || lines.size() >= MostHeadings)
            continue;
        lines << (part.page > 0 ? QString("%1 (p. %2)").arg(part.title.left(140)).arg(part.page) : part.title.left(140));
    }
    if (lines.size() < 2 && !plain.isEmpty()) {
        const QString chapter = outline::chapterOf(laid);
        if (!chapter.isEmpty())
            lines.prepend(chapter);
        for (const outline::Term &term : outline::termsOf(plain, 1, plain.size(), outline::repeatedLines(plain)))
            if (term.heading && lines.size() < MostHeadings / 2)
                lines << QString("%1 (p. %2)").arg(term.text.left(120)).arg(term.page);
        if (lines.size() < 2)
            lines << outline::titleOf(path.section('/', -1), plain.value(0)).left(300);
    }
    db()->run("UPDATE shelf_files SET outline = ?, pages = ? WHERE id = ?", {lines.join('\n'), plain.size(), file});
    ++m_done;
    emit progressed();
    readNext();
}

// One question for each subject's new files; a large subject in several,
// and the plan's own folder against every topic.
void Shelf::makeBatches() {
    const QList<Scope> all = scopes();
    // Files that miss the same topics go together: usually all of a subject.
    QMap<QPair<int, QString>, QList<int>> groups;
    QMap<QPair<int, QString>, QList<int>> wanted;
    const QList<int> ids = m_fresh.keys();
    for (int file : ids) {
        const int subject = subjectOfFile(db()->value("SELECT path FROM shelf_files WHERE id = ?", {file}).toString(), all);
        if (subject < 0)
            continue;
        QStringList key;
        for (int t : m_fresh[file])
            key << QString::number(t);
        const QPair<int, QString> group{subject, key.join(',')};
        groups[group] << file;
        wanted[group] = m_fresh[file];
    }
    for (auto it = groups.cbegin(); it != groups.cend(); ++it) {
        QStringList topicLines;
        QList<int> topics;
        for (int topic : wanted[it.key()]) {
            const QString label = db()->value("SELECT ps.label FROM syllabus_item_topics st JOIN syllabus_items si ON si.id = st.item_id JOIN plan_subjects ps ON ps.id = si.plan_subject_id "
                                              "WHERE st.topic_id = ? AND ps.plan_id = ? AND si.removed_at IS NULL ORDER BY ps.position LIMIT 1", {topic, plan()}).toString();
            topics << topic;
            topicLines << QString("A%1. %2 (disciplina: %3)").arg(topics.size()).arg(db()->value("SELECT name FROM topics WHERE id = ?", {topic}).toString(), label);
        }
        if (topics.isEmpty())
            continue;
        Batch batch{it.key().first, {}, topics, {}};
        QStringList fileLines;
        int size = 0;
        auto close = [&] {
            if (batch.files.isEmpty())
                return;
            batch.prompt = "TAREFA: coverage, versão 1\n" + resource("coverage.txt") + fenced("ASSUNTOS", topicLines.join('\n')) + fenced("ARQUIVOS", fileLines.join('\n'));
            m_batches << batch;
            batch.files.clear();
            fileLines.clear();
            size = 0;
        };
        for (int file : it.value()) {
            const Row row = db()->row("SELECT path, outline FROM shelf_files WHERE id = ?", {file});
            QString name = row["path"].toString();
            for (const Scope &scope : all)
                if (under(name, scope.folder)) {
                    name = name.mid(scope.folder.size() + 1);
                    break;
                }
            QStringList parts = row["outline"].toString().split('\n', Qt::SkipEmptyParts);
            for (QString &part : parts)
                part.prepend("   - ");
            const QString text = QString("F%1. %2\n%3").arg(batch.files.size() + 1).arg(name, parts.join('\n'));
            if (size + text.size() > MostCharacters)
                close();
            fileLines << QString("F%1. %2\n%3").arg(batch.files.size() + 1).arg(name, parts.join('\n'));
            batch.files << file;
            size += text.size();
        }
        close();
    }
    if (m_batches.isEmpty())
        return finish("unrelated");
    m_busy = "checking";
    m_done = 0;
    m_total = m_batches.size();
    emit progressed();
    refresh();
    askNext();
}

void Shelf::askNext() {
    for (Agent *agent : std::as_const(m_agents)) {
        if (m_batches.isEmpty())
            break;
        if (m_asked.contains(agent))
            continue;
        const Batch batch = m_batches.takeFirst();
        m_asked.insert(agent, batch);
        agent->ask({"sonnet", "low", resource("system.txt"), batch.prompt, resource("coverage.json"), 10});
    }
    if (m_asked.isEmpty() && m_batches.isEmpty() && m_busy == "checking")
        finish();
}

void Shelf::answered(Agent *agent, const QJsonObject &answer) {
    if (!m_asked.contains(agent))
        return;
    const Batch batch = m_asked.take(agent);
    const qint64 now = m_clock->secs();
    m_backend->perform(tr("materials checked"), [&] {
        QStringList paths;
        for (int file : batch.files)
            paths << db()->value("SELECT path FROM shelf_files WHERE id = ?", {file}).toString();
        // What Claude said of these files and topics before goes: they were read again.
        for (const QString &path : std::as_const(paths))
            for (int topic : batch.topics)
                db()->run("DELETE FROM topic_files WHERE path = ? AND topic_id = ? AND origin = 'ai' AND removed_at IS NULL", {path, topic});
        for (const QJsonValue &one : answer["arquivos"].toArray()) {
            const int index = one["numero"].toInt() - 1;
            if (index < 0 || index >= paths.size())
                continue;
            for (const QJsonValue &topic : one["assuntos"].toArray()) {
                const int t = topic["numero"].toInt() - 1;
                if (t < 0 || t >= batch.topics.size())
                    continue;
                const int id = batch.topics[t];
                // Taken off by the user once: never back by itself.
                if (!db()->value("SELECT 1 FROM topic_files WHERE topic_id = ? AND path = ? AND removed_at IS NOT NULL", {id, paths[index]}).isNull())
                    continue;
                if (!db()->value("SELECT 1 FROM topic_files WHERE topic_id = ? AND path = ? AND origin = 'ai'", {id, paths[index]}).isNull())
                    continue;
                if (coverageOf(id) == "none" || coverageOf(id) == "unknown")
                    ++m_found;
                const int page = topic["pagina"].toInt();
                db()->insert("topic_files", {{"topic_id", id}, {"path", paths[index]}, {"page", page > 0 ? QVariant(page) : QVariant()},
                                             {"coverage", topic["cobertura"].toString() == "bem" ? "good" : "partial"}, {"origin", "ai"}, {"created_at", now}});
            }
        }
        for (int file : batch.files) {
            const Row row = db()->row("SELECT * FROM shelf_files WHERE id = ?", {file});
            const bool changed = row["checked_at"].isNull() || row["checked_size"] != row["size"] || row["checked_modified"] != row["modified"];
            QSet<int> seen;
            if (!changed)
                for (const QJsonValue &v : QJsonDocument::fromJson(row["checked_topics"].toString().toUtf8()).array())
                    seen << v.toInt();
            for (int topic : batch.topics)
                seen << topic;
            QJsonArray list;
            for (int topic : std::as_const(seen))
                list << topic;
            db()->run("UPDATE shelf_files SET checked_size = size, checked_modified = modified, checked_at = ?, checked_topics = ? WHERE id = ?",
                      {now, QString::fromUtf8(QJsonDocument(list).toJson(QJsonDocument::Compact)), file});
        }
    });
    ++m_done;
    emit progressed();
    askNext();
}

void Shelf::failed(Agent *agent, const QString &detail) {
    if (!m_asked.contains(agent))
        return;
    m_asked.remove(agent);
    // What was answered stays; the rest waits for the next check.
    m_batches.clear();
    for (Agent *other : m_asked.keys())
        other->cancel();
    m_asked.clear();
    finish(detail.isEmpty() ? tr("Claude didn't answer. Try again in a while.") : detail);
}

void Shelf::cancel() {
    for (QProcess *process : std::as_const(m_reading)) {
        process->disconnect(this);
        process->kill();
        process->deleteLater();
    }
    m_reading.clear();
    m_toRead.clear();
    m_batches.clear();
    for (Agent *agent : m_asked.keys())
        agent->cancel();
    m_asked.clear();
    if (!m_busy.isEmpty())
        finish("stopped");
}

void Shelf::finish(const QString &problem) {
    const bool wasChecking = m_busy == "checking";
    m_busy.clear();
    m_done = m_total = 0;
    if (problem == "nothing")
        emit toast(tr("Every PDF was already checked. Add one to the folders and check again."));
    else if (problem == "stopped")
        emit toast(tr("Check stopped. What was checked is kept."));
    else
        m_problem = problem == "noagent" ? tr("Checking needs Claude Code, which isn't here.")
                    : problem == "tool"  ? tr("Reading PDFs needs pdftotext, of the poppler package, which isn't installed.")
                    : problem == "unrelated" ? tr("The plan has no topics to check the folders against yet.")
                                             : problem;
    if (wasChecking && problem.isEmpty()) {
        const QString text = m_found ? tr("%Ln topics found in your PDFs.", "", m_found) : tr("Your new PDFs don't cover any topic left.");
        emit notify(tr("Materials checked"), text, false);
        emit toast(text);
    }
    emit progressed();
    refresh();
}

QString Shelf::coverageOf(int topic) const {
    if (!db() || !plan())
        return "nofolder";
    const QList<Scope> all = scopes();
    int best = -1;
    bool mine = false;
    for (const Row &row : db()->rows("SELECT tf.coverage, tf.origin FROM topic_files tf JOIN shelf_files f ON f.path = tf.path AND f.plan_id = ? "
                                     "WHERE tf.topic_id = ? AND tf.removed_at IS NULL",
                                     {plan(), topic})) {
        if (row["origin"] == "user")
            mine = true;
        else
            best = std::max(best, rankOf(row["coverage"].toString()));
    }
    if (best == 2)
        return "good";
    if (mine)
        return "linked";
    if (best == 1)
        return "partial";
    // Nothing yet: none, once every file it could be in was seen.
    const QList<int> subjects = subjectsOfTopic(topic);
    int files = 0, unchecked = 0;
    QHash<int, QList<int>> cache;
    for (const Row &row : db()->rows("SELECT * FROM shelf_files WHERE plan_id = ?", {plan()})) {
        const int s = subjectOfFile(row["path"].toString(), all);
        if (s == 0 || subjects.contains(s)) {
            ++files;
            unchecked += missingFor(row, s, cache).contains(topic);
        }
    }
    if (!files)
        return "nofolder";
    return unchecked ? "unknown" : "none";
}

QVariantList Shelf::filesOf(int topic) const {
    QVariantList out;
    if (!db())
        return out;
    for (const Row &row : db()->rows("SELECT tf.*, f.id AS file FROM topic_files tf LEFT JOIN shelf_files f ON f.path = tf.path AND f.plan_id = ? "
                                     "WHERE tf.topic_id = ? AND tf.removed_at IS NULL ORDER BY tf.origin = 'ai', tf.coverage = 'partial', tf.path",
                                     {plan(), topic})) {
        const QString path = row["path"].toString();
        const bool missing = row["file"].isNull() || !QFileInfo::exists(path);
        if (missing && row["origin"] == "ai")
            continue;
        out << QVariantMap{{"id", row["id"]}, {"path", path}, {"name", QFileInfo(path).completeBaseName()}, {"folder", path.section('/', -2, -2)},
                           {"page", row["page"].toInt()}, {"coverage", row["coverage"].isNull() ? QString("linked") : row["coverage"].toString()},
                           {"mine", row["origin"] == "user"}, {"missing", missing}};
    }
    return out;
}

QVariantList Shelf::candidates(int topic, const QString &filter) const {
    QVariantList out;
    if (!db() || !plan())
        return out;
    const QList<Scope> all = scopes();
    const QList<int> subjects = topic ? subjectsOfTopic(topic) : QList<int>();
    QSet<QString> taken;
    for (const QVariant &one : filesOf(topic))
        taken << one.toMap()["path"].toString();
    const QString wanted = outline::folded(filter);
    QVariantList mineFirst, rest;
    for (const Row &row : db()->rows("SELECT path, pages FROM shelf_files WHERE plan_id = ? ORDER BY path", {plan()})) {
        const QString path = row["path"].toString();
        const int s = subjectOfFile(path, all);
        if (s < 0 || taken.contains(path))
            continue;
        if (!wanted.isEmpty() && !outline::folded(path.section('/', -2)).contains(wanted))
            continue;
        const QVariantMap map{{"path", path}, {"name", QFileInfo(path).completeBaseName()}, {"folder", path.section('/', -2, -2)}, {"pages", row["pages"]}};
        (s == 0 || subjects.contains(s) ? mineFirst : rest) << map;
    }
    return mineFirst + rest;
}

QVariantList Shelf::topicsOf(int subject) const {
    QVariantList out;
    if (!db())
        return out;
    for (int topic : topicIds(subject)) {
        const QVariantList files = filesOf(topic);
        out << QVariantMap{{"topic", topic}, {"name", db()->value("SELECT name FROM topics WHERE id = ?", {topic})}, {"coverage", coverageOf(topic)}, {"files", files.size()}};
    }
    return out;
}

bool Shelf::link(int topic, const QString &path, int page) {
    if (!db() || path.isEmpty())
        return false;
    return m_backend->perform(tr("material"), [&] {
        const QVariant was = db()->value("SELECT id FROM topic_files WHERE topic_id = ? AND path = ?", {topic, path});
        if (!was.isNull())
            db()->update("topic_files", was.toInt(), {{"removed_at", QVariant()}, {"origin", "user"}, {"coverage", QVariant()}, {"page", page > 0 ? QVariant(page) : QVariant()}});
        else
            db()->insert("topic_files", {{"topic_id", topic}, {"path", path}, {"page", page > 0 ? QVariant(page) : QVariant()}, {"origin", "user"}, {"created_at", m_clock->secs()}});
    }, tr("PDF linked to the topic."));
}

bool Shelf::unlink(int id) {
    return db() && m_backend->perform(tr("material"), [&] { db()->update("topic_files", id, {{"removed_at", m_clock->secs()}}); }, tr("PDF taken off the topic."));
}

bool Shelf::openWithViewer(const QString &file, int page) {
    // The page goes to the viewers that take one; any other opens the file.
    static const QString viewer = [] {
        QProcess query;
        query.start("xdg-mime", {"query", "default", "application/pdf"});
        query.waitForFinished(2000);
        return QString::fromUtf8(query.readAllStandardOutput()).trimmed().toLower();
    }();
    struct Known {
        const char *desktop, *program, *flag;
    };
    static const Known known[] = {{"papers", "papers", "-i"}, {"evince", "evince", "-i"}, {"atril", "atril", "-i"}, {"xreader", "xreader", "-i"},
                                  {"okular", "okular", "-p"}, {"zathura", "zathura", "-P"}};
    if (page > 0)
        for (const Known &k : known)
            if (viewer.contains(k.desktop) && !QStandardPaths::findExecutable(k.program).isEmpty())
                return QProcess::startDetached(k.program, {k.flag, QString::number(page), file});
    return QDesktopServices::openUrl(QUrl::fromLocalFile(file));
}

bool Shelf::openPath(const QString &path, int page) {
    if (!QFileInfo::exists(path)) {
        emit toast(tr("%1 isn't there any more.").arg(QFileInfo(path).fileName()));
        return false;
    }
    if (!m_opener(path, page)) {
        emit toast(tr("The PDF didn't open. Is there a PDF viewer?"));
        return false;
    }
    return true;
}

bool Shelf::open(int id) {
    if (!db())
        return false;
    const Row row = db()->row("SELECT path, page FROM topic_files WHERE id = ?", {id});
    return !row.isEmpty() && openPath(row["path"].toString(), row["page"].toInt());
}

int Shelf::linkFor(int task) const {
    if (!db())
        return 0;
    const QVariant topic = db()->value("SELECT topic_id FROM tasks WHERE id = ?", {task});
    if (topic.isNull())
        return 0;
    for (const QVariant &one : filesOf(topic.toInt()))
        if (!one.toMap()["missing"].toBool())
            return one.toMap()["id"].toInt();
    return 0;
}

bool Shelf::openFor(int task) {
    if (const int id = linkFor(task))
        return open(id);
    emit toast(tr("This topic has no PDF yet. Link one in Materials."));
    return false;
}

// What Materials shows: each subject's folder, its files and what they cover.
void Shelf::refresh() {
    QVariantMap view;
    if (!db() || !plan()) {
        m_view = view;
        emit changed();
        return;
    }
    const QList<Scope> all = scopes();
    QHash<int, int> files, unchecked;
    int total = 0, fresh = 0;
    QHash<int, QList<int>> cache;
    for (const Row &row : db()->rows("SELECT * FROM shelf_files WHERE plan_id = ?", {plan()})) {
        const int s = subjectOfFile(row["path"].toString(), all);
        if (s < 0)
            continue;
        const int stale = !missingFor(row, s, cache).isEmpty();
        ++files[s];
        ++total;
        unchecked[s] += stale;
        fresh += stale;
    }
    QString general;
    for (const Scope &scope : all)
        if (!scope.subject)
            general = scope.folder;
    QVariantList subjects;
    int good = 0, partial = 0, none = 0, linked = 0, topics = 0;
    for (const Row &row : db()->rows("SELECT id, label FROM plan_subjects WHERE plan_id = ? ORDER BY position", {plan()})) {
        const int id = row["id"].toInt();
        QString folder;
        for (const Scope &scope : all)
            if (scope.subject == id)
                folder = scope.folder;
        int g = 0, p = 0, n = 0, l = 0, count = 0;
        for (int topic : topicIds(id)) {
            const QString c = coverageOf(topic);
            ++count;
            g += c == "good";
            p += c == "partial";
            l += c == "linked";
            n += c == "none";
        }
        good += g;
        partial += p;
        none += n;
        linked += l;
        topics += count;
        subjects << QVariantMap{{"id", id}, {"label", row["label"]}, {"folder", folder}, {"files", files.value(id) + (general.isEmpty() ? 0 : files.value(0))},
                                {"own", files.value(id)}, {"unchecked", unchecked.value(id)}, {"topics", count}, {"good", g}, {"partial", p}, {"none", n}, {"linked", l}};
    }
    view = {{"general", general}, {"generalFiles", files.value(0)}, {"subjects", subjects}, {"files", total}, {"unchecked", fresh},
            {"good", good}, {"partial", partial}, {"none", none}, {"linked", linked}, {"topics", topics}, {"any", !all.isEmpty()},
            // The estimate, before asking: what is left to read, and the questions.
            {"minutes", std::max(1, int(std::ceil(double(std::max(1, fresh)) / 25.0 / std::max<qsizetype>(1, m_agents.size())) * SecondsPerBatch / 60 + fresh / 60))}};
    m_view = view;
    emit changed();
}
