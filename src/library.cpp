#include "library.h"

#include "settings.h"

#include <cmath>
#include <QCryptographicHash>
#include <QDesktopServices>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QRandomGenerator>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QThread>
#include <QTimer>
#include <QUrl>
#include <algorithm>

namespace {

// pdftotext at once: half the cores, so the app and the desktop stay quick.
const int Parallel = std::clamp(QThread::idealThreadCount() / 2, 2, 6);
constexpr int MostCharacters = 90000;  // of materials in one question
constexpr int MostFolders = 40;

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

// The first words of a file with no contents, past the greetings.
QString excerptOf(const QStringList &pages) {
    static const QRegularExpression boiler(R"(t\.me/|www\.|https?://|^@\w|dicas e agenda|agora em [aá]udio|apresentação do material|queridos alunos|^\s*\d+\s*$|\d+\s*/\s*\d+\s*$)",
                                           QRegularExpression::CaseInsensitiveOption);
    QStringList words;
    int size = 0;
    for (int p = 0; p < std::min<qsizetype>(3, pages.size()) && size < 360; ++p)
        for (const QString &line : pages[p].split('\n')) {
            const QString clean = line.simplified();
            if (clean.size() < 4 || boiler.match(clean).hasMatch())
                continue;
            words << clean;
            size += clean.size();
            if (size >= 360)
                break;
        }
    return words.join(" · ").left(400);
}

int rankOf(const QString &kind) {
    static const QStringList order{"book", "summary", "map", "slides", "other", "questions"};
    return std::max<qsizetype>(0, order.indexOf(kind));
}

QList<int> subjectsIn(const QString &json) {
    QList<int> out;
    for (const QJsonValue &v : QJsonDocument::fromJson(json.toUtf8()).array())
        out << v.toInt();
    return out;
}

} // namespace

Library::Library(Backend *backend, Agent *agent, Clock *clock, QObject *parent)
    : QObject(parent), m_backend(backend), m_agent(agent), m_clock(clock), m_opener(&Library::openWithViewer) {
    connect(m_agent, &Agent::answered, this, &Library::answered);
    connect(m_agent, &Agent::failed, this, &Library::failed);
    connect(m_backend, &Backend::changed, this, &Library::refresh);
    // The folder tells when a file comes or goes; a copy or a download makes
    // many changes in a row, so the reading waits for them to settle.
    m_settle.setSingleShot(true);
    connect(&m_watcher, &QFileSystemWatcher::directoryChanged, this, [this] { m_settle.start(m_settleMs); });
    connect(&m_settle, &QTimer::timeout, this, &Library::settled);
    m_tick.setInterval(1000);
    connect(&m_tick, &QTimer::timeout, this, [this] { emit progressed(); if (m_busy != "reading" && m_busy != "linking") m_tick.stop(); });
    refresh();
    watch();
    // What changed while the app was closed.
    QTimer::singleShot(3000, this, &Library::settled);
}

// Only once the user has read the folder: before, the app doesn't touch it.
// What goes to Claude on its own is only for a plan linked before; a plan
// never linked is offered it (`offer` in the view).
bool Library::following() const {
    return db() && checkedAt() > 0;
}

bool Library::linked() const {
    const int plan = m_backend->planId();
    return db() && plan && db()->value("SELECT 1 FROM app_state WHERE key = ?", {QString("materials_linked:%1").arg(plan)}).toInt();
}

qint64 Library::checkedAt() const {
    return db()->value("SELECT value FROM app_state WHERE key = 'materials_checked'").toLongLong();
}

void Library::settled() {
    if (!following())
        return;
    if (!m_busy.isEmpty()) {
        if (m_busy != "paused")
            m_settle.start(m_settleMs);  // after the reading under way
        return;
    }
    begin(true);
}

// How long is left, from how fast it went so far: the reading by files, the
// linking by subjects. Between two steps the time left counts down.
void Library::progress() {
    const bool working = m_busy == "reading" || m_busy == "linking";
    if (!working) {
        m_tick.stop();
        m_leftMs = -1;
        m_phaseOf.clear();  // a pause starts the pace again
    } else {
        if (!m_tick.isActive())
            m_tick.start();
        if (m_busy != m_phaseOf) {
            m_phaseOf = m_busy;
            m_phase.restart();
            m_counted = {-1, -1};
        }
        if (m_counted != qMakePair(m_done, m_total)) {
            m_counted = {m_done, m_total};
            const qint64 spent = m_phase.elapsed();
            const int rest = m_total - m_done;
            if (m_total <= 0 || rest <= 0)
                m_leftMs = m_busy == "linking" && m_total <= 0 ? -1 : 0;
            else if (m_done > 0)
                m_leftMs = spent / m_done * rest;
            else
                m_leftMs = m_busy == "linking" ? qint64(rest) * GuessPerSubjectMs : -1;
            m_leftFrom = spent;
        }
    }
    emit progressed();
}

int Library::left() const {
    if (m_leftMs < 0 || !(m_busy == "reading" || m_busy == "linking"))
        return -1;
    return int(std::max<qint64>(0, m_leftMs - (m_phase.elapsed() - m_leftFrom)) / 1000);
}

void Library::watch() {
    if (const QStringList old = m_watcher.directories(); !old.isEmpty())
        m_watcher.removePaths(old);
    const QString root = folder();
    if (!QDir(root).exists())
        return;
    QStringList all{root};
    QDirIterator it(root, QDir::Dirs | QDir::NoDotAndDotDot, QDirIterator::Subdirectories | QDirIterator::FollowSymlinks);
    while (it.hasNext())
        all << it.next();
    m_watcher.addPaths(all);
}

Library::~Library() {
    if (m_checkProcess)
        m_checkProcess->kill();
    for (Job *job : std::as_const(m_running))
        if (job->process)
            job->process->kill();
    qDeleteAll(m_running);
    qDeleteAll(m_queue);
}

QString Library::standardFolder() {
    return QDir::homePath() + "/Documents/Concursos/Multimateriais";
}

QString Library::folder() const {
    const QString chosen = m_backend->settings().value("materials").toString();
    return chosen.isEmpty() ? standardFolder() : chosen;
}

QString Library::absolute(const QString &relative) const {
    return QDir(folder()).filePath(relative);
}

bool Library::setFolder(const QString &path) {
    if (m_busy == "reading" || m_busy == "linking")
        pause();
    // The standard folder is kept as no choice, so that it follows the home.
    QString clean = path.trimmed();
    if (clean.startsWith("~/"))
        clean = QDir::homePath() + clean.mid(1);
    if (QDir::cleanPath(clean) == standardFolder())
        clean.clear();
    if (clean == m_backend->settings().value("materials").toString())
        return true;
    if (!m_backend->set("materials", clean))
        return false;
    m_problem.clear();
    watch();
    refresh();
    return true;
}

QString Library::problem() const {
    const QString where = QDir::toNativeSeparators(folder());
    if (m_problem == "missing" || (m_problem.isEmpty() && !QDir(folder()).exists()))
        return tr("The folder %1 isn't there. Choose another, or create it.").arg(where);
    if (m_problem == "empty")
        return tr("The folder %1 is empty. Put in it a folder for each course, with its PDFs.").arg(where);
    if (m_problem == "nopdf")
        return tr("There is no PDF in %1. Only PDFs are linked, for now.").arg(where);
    if (m_problem == "unrelated")
        return tr("Nothing in %1 has to do with the syllabus of this plan. Check the folder, or the plan.").arg(where);
    if (m_problem == "tool")
        return tr("Reading PDFs needs pdftotext, of the poppler package, which isn't installed.");
    if (m_problem == "nosyllabus")
        return tr("The PDFs are read. To link them, the plan needs its syllabus first.");
    return m_problem;  // the agent's own trouble, already said for the user
}

bool Library::attempt(const QString &label, const std::function<void()> &change, const QString &message) {
    if (!db())
        return false;
    return m_backend->perform(label, change, message);
}

// Done, or stopped by what the folder is; the agent's trouble only pauses:
// start() goes on where it stopped.
void Library::stop(const QString &problem) {
    static const QStringList final{"", "missing", "empty", "nopdf", "unrelated", "tool", "nosyllabus"};
    m_problem = problem;
    m_busy = final.contains(problem) ? QString() : QString("paused");
    m_current.clear();
    refresh();
    progress();
}

void Library::pause() {
    if (m_busy.isEmpty())
        return;
    if (m_busy == "checking")
        return settleChecks();
    for (Job *job : std::as_const(m_running))
        if (job->process)
            job->process->kill();
    qDeleteAll(m_queue);
    m_queue.clear();
    if (m_busy == "linking")
        m_agent->cancel();
    m_busy = "paused";
    m_current.clear();
    emit changed();
    progress();
}

// --- reading the folder

void Library::start() {
    begin(false);
}

void Library::notNow() {
    const int plan = m_backend->planId();
    if (!db() || !plan)
        return;
    db()->run("INSERT INTO app_state(key, value) VALUES(?, 'true') ON CONFLICT(key) DO NOTHING", {QString("materials_not_now:%1").arg(plan)});
    refresh();
}

// Files read before a heading's part spanned what is under it: once, their
// parts and the links made to them are set right, without reading again.
void Library::spanStoredHeadings() {
    if (db()->value("SELECT 1 FROM app_state WHERE key = 'materials_spans'").toInt())
        return;
    db()->begin();
    QHash<int, QList<QPair<int, outline::Section>>> files;
    for (const Row &row : db()->rows("SELECT id, file_id, title, page_start, page_end, kind FROM material_sections WHERE page_start IS NOT NULL ORDER BY file_id, position"))
        files[row["file_id"].toInt()] << qMakePair(row["id"].toInt(), outline::Section{row["title"].toString(), row["page_start"].toInt(), row["page_end"].toInt(), row["kind"].toString()});
    for (auto it = files.cbegin(); it != files.cend(); ++it) {
        QList<outline::Section> parts;
        for (const auto &part : it.value())
            parts << part.second;
        outline::spanHeadings(parts);
        for (qsizetype i = 0; i < parts.size(); ++i) {
            const outline::Section &was = it.value()[i].second;
            if (parts[i].pageEnd == was.pageEnd)
                continue;
            db()->run("UPDATE material_sections SET page_end = ? WHERE id = ?", {parts[i].pageEnd, it.value()[i].first});
            db()->run("UPDATE material_links SET page_end = ? WHERE section = ? AND page_start = ? AND page_end = ? AND path = (SELECT path FROM material_files WHERE id = ?)",
                      {parts[i].pageEnd, was.title, was.page, was.pageEnd, it.key()});
            db()->run("UPDATE material_files SET indexed = 0 WHERE id = ?", {it.key()});  // its terms, again, by the new parts
        }
    }
    db()->run("INSERT INTO app_state(key, value) VALUES('materials_spans', '1') ON CONFLICT(key) DO NOTHING");
    db()->commit();
}

void Library::begin(bool automatic) {
    if (!db() || m_busy == "reading" || m_busy == "linking" || m_busy == "checking")
        return;
    m_automatic = automatic;
    m_problem.clear();
    m_skipped.clear();
    m_askedThisRun = false;
    watch();
    const QDir root(folder());
    if (!root.exists())
        return stop("missing");
    if (root.isEmpty(QDir::AllEntries | QDir::NoDotAndDotDot | QDir::Hidden))
        return stop("empty");
    if (QStandardPaths::findExecutable("pdftotext").isEmpty())
        return stop("tool");
    spanStoredHeadings();
    QHash<QString, QPair<qint64, qint64>> known;
    QHash<QString, int> unindexed;  // read before this app knew of terms
    for (const Row &row : db()->rows("SELECT id, path, size, modified, indexed, trouble FROM material_files")) {
        known[row["path"].toString()] = {row["size"].toLongLong(), row["modified"].toLongLong()};
        if (!row["indexed"].toInt() && row["trouble"].isNull())
            unindexed[row["path"].toString()] = row["id"].toInt();
    }
    m_spread.clear();
    m_spreadFiles = 0;
    m_seen.clear();
    QStringList found;
    QDirIterator it(root.path(), QDir::Files, QDirIterator::Subdirectories | QDirIterator::FollowSymlinks);
    while (it.hasNext()) {
        const QString path = it.next();
        if (path.endsWith(".pdf", Qt::CaseInsensitive))
            found << path;
    }
    found.sort();
    if (found.isEmpty())
        return stop("nopdf");
    for (const QString &path : std::as_const(found)) {
        const QFileInfo info(path);
        const QString relative = root.relativeFilePath(path);
        m_seen << relative;
        const auto was = known.constFind(relative);
        if (was != known.constEnd() && was->first == info.size() && was->second == info.lastModified().toSecsSinceEpoch()) {
            if (const int id = unindexed.value(relative)) {
                Job *job = new Job;
                job->path = path;
                job->relative = relative;
                job->indexOnly = id;
                job->laidOut = true;  // the plain text is all it needs
                m_queue << job;
            }
            continue;
        }
        Job *job = new Job;
        job->path = path;
        job->relative = relative;
        job->size = info.size();
        job->modified = info.lastModified().toSecsSinceEpoch();
        m_queue << job;
    }
    m_busy = "reading";
    m_done = 0;
    m_total = m_queue.size();
    emit changed();
    progress();
    readNext();
}

void Library::readNext() {
    while (m_busy == "reading" && m_running.size() < Parallel && !m_queue.isEmpty()) {
        Job *job = m_queue.takeFirst();
        m_running << job;
        m_current = job->relative;
        progress();
        runText(job);
    }
    if (m_busy == "reading" && m_running.isEmpty() && m_queue.isEmpty())
        finishReading();
}

// The first pages laid out, for the contents; then the whole text, plain,
// to find where each part starts.
void Library::runText(Job *job) {
    job->process = new QProcess(this);
    QStringList arguments;
    if (!job->laidOut)
        arguments << "-layout" << "-l" << "6";
    arguments << job->path << "-";
    connect(job->process, &QProcess::finished, this, [this, job](int code, QProcess::ExitStatus status) {
        QProcess *process = job->process;
        job->process = nullptr;
        process->deleteLater();
        if (!m_running.contains(job))
            return;
        const QStringList pages = status == QProcess::NormalExit && code == 0 ? pagesOf(process->readAllStandardOutput()) : QStringList();
        if (!job->laidOut) {
            job->layout = pages;
            job->laidOut = true;
            if (!pages.isEmpty())
                return runText(job);
        } else {
            job->plain = pages;
        }
        store(job);
        m_running.removeOne(job);
        delete job;
        ++m_done;
        progress();
        readNext();
    });
    connect(job->process, &QProcess::errorOccurred, this, [job](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart && job->process)
            emit job->process->finished(-1, QProcess::CrashExit);
    });
    job->process->start("pdftotext", arguments);
}

void Library::store(Job *job) {
    if (job->indexOnly) {
        // Its sections and its time stay: only what is in them is added.
        try {
            db()->begin();
            index(job->indexOnly, job->plain);
            db()->commit();
        } catch (const DatabaseError &) {
            db()->rollback();
        }
        return;
    }
    const QString name = QFileInfo(job->path).fileName();
    const QString relative = job->relative;
    const QString package = relative.section('/', 0, 0);
    const QString folderOf = relative.contains('/') ? relative.section('/', 0, -2) : QString();
    int letters = 0;
    for (const QString &page : std::as_const(job->plain))
        for (const QChar c : page)
            letters += c.isLetter();
    QString trouble;
    if (job->plain.isEmpty())
        trouble = "unreadable";
    else if (letters < 80 * job->plain.size() && letters < 2000)
        trouble = "scanned";
    const QList<outline::Section> sections = trouble.isEmpty() ? outline::read(job->layout, job->plain) : QList<outline::Section>();
    const QString first = job->plain.value(0);
    // A lesson named by its number alone is named by its chapter.
    QString title = outline::titleOf(name, first);
    if (const QString chapter = outline::chapterOf(job->layout); outline::bareName(name) && !chapter.isEmpty())
        title = QFileInfo(name).completeBaseName().section('_', 0, 0) + " · " + chapter;
    const QString foldedHead = outline::folded(relative + first);
    const bool review = foldedHead.contains("passoestrategico");
    QString joined = outline::folded(job->plain.join(' '));
    const QString digest = joined.size() > 200 ? QString::fromLatin1(QCryptographicHash::hash(joined.toUtf8(), QCryptographicHash::Sha1).toHex()) : QString();
    try {
        db()->begin();
        db()->run("DELETE FROM material_files WHERE path = ?", {relative});
        const int file = db()->insert("material_files", {{"path", relative}, {"package", package}, {"folder", folderOf},
                                                         {"title", title}, {"kind", outline::kindOf(name)},
                                                         {"review", review ? 1 : 0}, {"pages", job->plain.size()}, {"size", job->size},
                                                         {"modified", job->modified}, {"digest", digest.isEmpty() ? QVariant() : QVariant(digest)},
                                                         {"excerpt", sections.isEmpty() && trouble.isEmpty() ? QVariant(excerptOf(job->plain)) : QVariant()},
                                                         {"trouble", trouble.isEmpty() ? QVariant() : QVariant(trouble)}, {"read_at", m_clock->secs()}});
        for (int i = 0; i < sections.size(); ++i)
            db()->insert("material_sections", {{"file_id", file}, {"position", i + 1}, {"title", sections[i].title.left(200)},
                                               {"page_start", sections[i].page ? QVariant(sections[i].page) : QVariant()},
                                               {"page_end", sections[i].pageEnd ? QVariant(sections[i].pageEnd) : QVariant()},
                                               {"kind", sections[i].kind}});
        if (trouble.isEmpty())
            index(file, job->plain);
        db()->commit();
    } catch (const DatabaseError &) {
        db()->rollback();
    }
}

// The terms of each part a topic may be linked to (M21): the most used of
// them, and the headings; which of them say something is told when asking,
// by how few files have them.
void Library::index(int file, const QStringList &plain) {
    db()->run("DELETE FROM material_terms WHERE file_id = ?", {file});
    const QSet<QString> repeated = outline::repeatedLines(plain);
    Rows parts = db()->rows("SELECT id, page_start, page_end, kind FROM material_sections WHERE file_id = ? AND page_start IS NOT NULL ORDER BY position", {file});
    if (!db()->value("SELECT 1 FROM material_sections WHERE file_id = ?", {file}).toInt())
        parts = {Row{{"id", QVariant()}, {"page_start", 1}, {"page_end", int(plain.size())}, {"kind", "theory"}}};
    int last = 0;
    for (qsizetype i = 0; i < parts.size(); ++i) {
        const Row &part = parts[i];
        const int from = part["page_start"].toInt(), to = std::max(from, part["page_end"].toInt());
        // A heading over the parts under it: their terms are theirs.
        if (i + 1 < parts.size() && parts[i + 1]["page_start"].toInt() == from && to > from)
            continue;
        // A part out of the contents' order (the cover's title, read as a
        // part) would hold the whole book.
        if (from < last || part["kind"] == "questions") {
            last = std::max(last, from);
            continue;
        }
        last = from;
        int words = 0, headings = 0;
        for (const outline::Term &term : outline::termsOf(plain, from, std::min(to, from + 200), repeated)) {
            if (term.heading ? ++headings > 20 : (term.count < 2 || ++words > 30))
                continue;
            db()->insert("material_terms", {{"file_id", file}, {"section_id", part["id"]}, {"term", term.text.left(80)}, {"key", term.key.left(80)},
                                            {"page", term.page}, {"count", term.count}, {"heading", term.heading ? 1 : 0}});
        }
    }
    db()->run("UPDATE material_files SET indexed = 1 WHERE id = ?", {file});
}

void Library::finishReading() {
    db()->run("INSERT INTO app_state(key, value) VALUES('materials_checked', ?) ON CONFLICT(key) DO UPDATE SET value = excluded.value", {m_clock->secs()});
    try {
        db()->begin();
        // What left the folder leaves the index; its links stay, marked missing.
        for (const Row &row : db()->rows("SELECT id, path FROM material_files"))
            if (!m_seen.contains(row["path"].toString()))
                db()->run("DELETE FROM material_files WHERE id = ?", {row["id"]});
        // Copies of a lesson: the marked and the short book are the same
        // lesson as the book, and a file twice is one file.
        db()->run("UPDATE material_files SET copy_of = NULL");
        const Rows files = db()->rows("SELECT id, path, folder, digest FROM material_files ORDER BY path");
        QHash<QString, QString> byDigest;
        QSet<QString> paths;
        for (const Row &row : files)
            paths << row["path"].toString();
        for (const Row &row : files) {
            const QString path = row["path"].toString();
            const QString name = path.section('/', -1);
            QString copyOf;
            if (!outline::variantOf(name).isEmpty()) {
                const QString base = (row["folder"].toString().isEmpty() ? QString() : row["folder"].toString() + '/') + outline::baseOf(name);
                if (paths.contains(base))
                    copyOf = base;
            }
            const QString digest = row["digest"].toString();
            if (copyOf.isEmpty() && !digest.isEmpty()) {
                if (byDigest.contains(digest))
                    copyOf = byDigest[digest];
                else
                    byDigest[digest] = path;
            }
            if (!copyOf.isEmpty())
                db()->run("UPDATE material_files SET copy_of = ? WHERE id = ?", {copyOf, row["id"]});
        }
        db()->commit();
    } catch (const DatabaseError &) {
        db()->rollback();
    }
    m_busy = "linking";
    m_current.clear();
    m_done = 0;
    m_total = 0;
    progress();
    linkNext();
}

// --- linking, by the agent

void Library::linkNext() {
    const int plan = m_backend->planId();
    if (m_busy != "linking")
        return;
    // Read on its own, for a plan never linked: only the reading, since
    // nothing goes to Claude without being asked. Without a plan, the PDFs
    // wait, read, for the one to come.
    if (!plan || (m_automatic && !linked()))
        return stop();
    if (db()->value("SELECT COUNT(*) FROM plan_subjects WHERE plan_id = ?", {plan}).toInt() == 0)
        return m_automatic ? stop() : stop("nosyllabus");
    // A syllabus with other subjects, after an update, asks again which
    // folders go with which: a new subject would have none.
    QStringList ids;
    for (const Row &row : db()->rows("SELECT id FROM plan_subjects WHERE plan_id = ? ORDER BY id", {plan}))
        ids << row["id"].toString();
    const QString key = QString("materials_subjects:%1").arg(plan);
    const QString known = QJsonDocument::fromJson(db()->value("SELECT value FROM app_state WHERE key = ?", {key}).toString().toUtf8()).object()["ids"].toString();
    if (known != ids.join(',')) {
        if (!known.isEmpty())
            db()->run("DELETE FROM material_folders WHERE plan_id = ?", {plan});
        db()->run("INSERT INTO app_state(key, value) VALUES(?, ?) ON CONFLICT(key) DO UPDATE SET value = excluded.value",
                  {key, QString::fromUtf8(QJsonDocument(QJsonObject{{"ids", ids.join(',')}}).toJson(QJsonDocument::Compact))});
    }
    // First, which folders have to do with which subjects.
    QStringList missing;
    for (const Row &row : db()->rows("SELECT DISTINCT folder FROM material_files WHERE copy_of IS NULL AND trouble IS NULL AND folder NOT IN "
                                     "(SELECT folder FROM material_folders WHERE plan_id = ?) ORDER BY folder", {plan}))
        missing << row["folder"].toString();
    if (!missing.isEmpty())
        return askFolders(missing.mid(0, MostFolders));
    QHash<int, QStringList> foldersOf;
    bool any = false;
    for (const Row &row : db()->rows("SELECT folder, subjects, essay FROM material_folders WHERE plan_id = ?", {plan})) {
        any = any || row["essay"].toInt();
        for (const int subject : subjectsIn(row["subjects"].toString())) {
            foldersOf[subject] << row["folder"].toString();
            any = true;
        }
    }
    if (!any)
        return stop("unrelated");

    // A plan linked before the parts had their terms: only the topics left
    // with nothing are looked for again, once, now that more can be seen.
    const QString retry = QString("materials_terms:%1").arg(plan);
    // A plan linked first, with the terms, has nothing to look for again.
    if (db()->value("SELECT 1 FROM app_state WHERE key = ?", {retry}).isNull()) {
        const bool terms = db()->value("SELECT 1 FROM material_terms LIMIT 1").toInt();
        if (terms && linked())
            db()->run("DELETE FROM material_checks WHERE topic_id IN (SELECT st.topic_id FROM syllabus_item_topics st JOIN syllabus_items si ON si.id = st.item_id "
                      "JOIN plan_subjects ps ON ps.id = si.plan_subject_id WHERE ps.plan_id = ? AND si.removed_at IS NULL) "
                      "AND NOT EXISTS (SELECT 1 FROM material_links l WHERE l.topic_id = material_checks.topic_id AND l.removed_at IS NULL)", {plan});
        if (terms || !linked())
            db()->run("INSERT INTO app_state(key, value) VALUES(?, 'true') ON CONFLICT(key) DO NOTHING", {retry});
    }

    // Then, subject by subject, the topics not yet looked for, and those
    // that have new files to look in.
    const Rows subjects = db()->rows("SELECT id FROM plan_subjects WHERE plan_id = ? ORDER BY position, id", {plan});
    m_total = subjects.size();
    for (const Row &subjectRow : subjects) {
        const int subject = subjectRow["id"].toInt();
        if (m_skipped.contains(subject))
            continue;
        const Rows topics = db()->rows("SELECT DISTINCT t.id, c.asked_at FROM syllabus_items si JOIN syllabus_item_topics st ON st.item_id = si.id "
                                       "JOIN topics t ON t.id = st.topic_id LEFT JOIN material_checks c ON c.topic_id = t.id "
                                       "WHERE si.plan_subject_id = ? AND si.removed_at IS NULL AND t.archived_at IS NULL ORDER BY si.position, t.id", {subject});
        QList<int> fresh, known;
        qint64 since = std::numeric_limits<qint64>::max();
        for (const Row &t : topics) {
            if (t["asked_at"].isNull())
                fresh << t["id"].toInt();
            else {
                known << t["id"].toInt();
                since = std::min(since, t["asked_at"].toLongLong());
            }
        }
        const QStringList folders = foldersOf.value(subject);
        auto candidates = [&](qint64 after) {
            QList<int> out;
            if (folders.isEmpty())
                return out;
            QStringList marks;
            QVariantList values;
            for (const QString &f : folders) {
                marks << "?";
                values << f;
            }
            values << after;
            // A part of a book, or a whole file that has no contents.
            for (const Row &row : db()->rows(QString("SELECT f.id AS file, s.id AS section FROM material_files f LEFT JOIN material_sections s ON s.file_id = f.id AND s.kind <> 'questions' "
                                                     "WHERE f.folder IN (%1) AND f.copy_of IS NULL AND f.trouble IS NULL AND f.kind <> 'questions' AND f.read_at > ? "
                                                     "AND (s.id IS NOT NULL OR NOT EXISTS (SELECT 1 FROM material_sections x WHERE x.file_id = f.id)) ORDER BY f.path, s.position")
                                                 .arg(marks.join(',')), values))
                out << (row["section"].isNull() ? -row["file"].toInt() : row["section"].toInt());
            return out;
        };
        QList<int> asking = fresh;
        QList<int> sections = fresh.isEmpty() ? QList<int>() : candidates(-1);
        qint64 after = -1;
        if (fresh.isEmpty() || sections.isEmpty()) {
            asking = fresh + known;
            after = fresh.isEmpty() ? since : -1;
            sections = known.isEmpty() && !fresh.isEmpty() ? sections : candidates(after);
        }
        if (asking.isEmpty() || sections.isEmpty()) {
            // Nothing to look in: looked for, all the same. Those looked for
            // before keep their time, which says what is new to them.
            m_skipped << subject;
            for (const int topic : std::as_const(fresh))
                db()->run("INSERT INTO material_checks(topic_id, asked_at) VALUES(?, ?) ON CONFLICT(topic_id) DO UPDATE SET asked_at = excluded.asked_at",
                          {topic, m_clock->secs()});
            ++m_done;
            progress();
            continue;
        }
        return askSubject(subject, asking, sections, after);
    }
    db()->run("INSERT INTO app_state(key, value) VALUES(?, 'true') ON CONFLICT(key) DO NOTHING", {QString("materials_linked:%1").arg(plan)});
    m_busy.clear();
    m_current.clear();
    refresh();
    if (m_askedThisRun)
        emit notify(tr("Materials linked"), tr("Each topic now shows where to study it. Check the gaps in Materials."), false);
}

void Library::askFolders(const QStringList &folders) {
    m_askedThisRun = true;
    const int plan = m_backend->planId();
    QStringList subjects, lines;
    m_sentIds.clear();
    for (const Row &row : db()->rows("SELECT ps.id, ps.label FROM plan_subjects ps WHERE ps.plan_id = ? ORDER BY ps.position, ps.id", {plan})) {
        QStringList names;
        for (const Row &t : db()->rows("SELECT DISTINCT t.name FROM syllabus_items si JOIN syllabus_item_topics st ON st.item_id = si.id JOIN topics t ON t.id = st.topic_id "
                                       "WHERE si.plan_subject_id = ? AND si.removed_at IS NULL ORDER BY si.position LIMIT 80", {row["id"]}))
            names << t["name"].toString();
        m_sentIds << row["id"].toInt();
        subjects << QString("D%1: %2 — %3").arg(m_sentIds.size()).arg(row["label"].toString(), names.join("; ").left(2500));
    }
    m_sentFolders = folders;
    for (int i = 0; i < folders.size(); ++i) {
        QStringList titles;
        for (const Row &row : db()->rows("SELECT f.title, (SELECT group_concat(title, '; ') FROM (SELECT title FROM material_sections s WHERE s.file_id = f.id AND s.kind = 'theory' ORDER BY position LIMIT 6)) AS parts, f.excerpt "
                                         "FROM material_files f WHERE f.folder = ? AND f.copy_of IS NULL "
                                         "ORDER BY EXISTS (SELECT 1 FROM material_sections s WHERE s.file_id = f.id) DESC, f.kind = 'book' DESC, f.path LIMIT 40", {folders[i]}))
            titles << row["title"].toString() + (row["parts"].toString().isEmpty() ? (row["excerpt"].toString().isEmpty() ? QString() : " (" + row["excerpt"].toString().left(120) + ")")
                                                                                : " (" + row["parts"].toString() + ")");
        lines << QString("P%1: %2 — %3").arg(i + 1).arg(folders[i], titles.join(" | ").left(900));
    }
    m_asked = "folders";
    m_current = tr("Which folders have to do with which subjects");
    progress();
    m_agent->ask({"sonnet", "medium", resource("system.txt"),
                  "TAREFA: material_folders, versão 1\n" + resource("material_folders.txt") + fenced("DISCIPLINAS", subjects.join('\n')) + fenced("PASTAS", lines.join('\n')),
                  resource("material_folders.json"), 10});
}

void Library::askSubject(int subject, const QList<int> &topics, const QList<int> &sections, qint64 since) {
    m_askedThisRun = true;
    Q_UNUSED(since)
    m_subject = subject;
    m_sentIds = topics;
    m_sentSections.clear();
    QStringList topicLines, materialLines;
    for (int i = 0; i < topics.size(); ++i) {
        QStringList items;
        for (const Row &row : db()->rows("SELECT si.number_label, si.text FROM syllabus_items si JOIN syllabus_item_topics st ON st.item_id = si.id "
                                         "WHERE st.topic_id = ? AND si.plan_subject_id = ? AND si.removed_at IS NULL LIMIT 2", {topics[i], subject}))
            items << (row["number_label"].toString() + ' ' + row["text"].toString()).trimmed();
        const QString name = db()->value("SELECT name FROM topics WHERE id = ?", {topics[i]}).toString();
        items.removeAll(name);
        topicLines << QString("A%1: %2%3").arg(i + 1).arg(name, items.isEmpty() ? QString() : " (no edital: " + items.join("; ").left(300) + ")");
    }
    // The parts under their file, which is said once: the course, the folder
    // and the name of a file repeated on each part were 60% of the question.
    int size = 0, used = 0, files = 0;
    QString lastFile;
    for (const int id : sections) {
        ++used;
        const Row row = id > 0 ? db()->row("SELECT f.id AS file_id, f.package, f.folder, f.title AS file, f.pages, s.title, s.page_start, s.page_end FROM material_sections s "
                                           "JOIN material_files f ON f.id = s.file_id WHERE s.id = ?", {id})
                               : db()->row("SELECT id AS file_id, package, folder, title AS file, pages, excerpt AS title, NULL AS page_start, NULL AS page_end FROM material_files WHERE id = ?", {-id});
        if (row.isEmpty())
            continue;
        QStringList lines;
        const QString file = row["file_id"].toString();
        if (file != lastFile)
            lines << QString("ARQUIVO %1: %2 · %3 · %4").arg(++files).arg(row["package"].toString(), row["folder"].toString().section('/', 1), row["file"].toString());
        const int pages = row["page_start"].isNull() ? row["pages"].toInt() : row["page_end"].toInt() - row["page_start"].toInt() + 1;
        const QString inside = termsOfPart(id > 0 ? id : 0, row["file_id"].toInt(), pages, row["package"].toString(), id > 0 ? row["title"].toString() : row["file"].toString());
        lines << QString("M%1: %2%3%4").arg(m_sentSections.size() + 1)
                     .arg(row["page_start"].isNull() ? QString() : QString("p. %1-%2 · ").arg(row["page_start"].toInt()).arg(row["page_end"].toInt()),
                          id > 0 ? row["title"].toString() : "(arquivo inteiro, sem sumário) " + row["title"].toString().left(inside.isEmpty() ? 240 : 100),
                          inside.isEmpty() ? QString() : " — dentro: " + inside);
        const int cost = lines.join('\n').size();
        if (size + cost > MostCharacters && !m_sentSections.isEmpty()) {
            --used;
            break;
        }
        size += cost;
        lastFile = file;
        m_sentSections << id;
        materialLines << lines;
    }
    m_left = sections.mid(used);  // asked next, for the same topics
    m_asked = "subject";
    m_current = db()->value("SELECT label FROM plan_subjects WHERE id = ?", {subject}).toString();
    progress();
    m_agent->ask({"sonnet", "medium", resource("system.txt"),
                  "TAREFA: materials, versão 2\n" + resource("materials.txt") + fenced("DISCIPLINA", m_current) + fenced("ASSUNTOS", topicLines.join('\n'))
                      + fenced("MATERIAIS", materialLines.join('\n')),
                  resource("materials.json"), 15});
}

// A topic Claude found nothing for: its own words (SAML, OAuth2, "by
// design") looked up in the terms of its subject's folders, on this
// computer. What is found is linked to be checked, at the page.
void Library::lookInTerms(int topic, int subject) {
    const int plan = m_backend->planId();
    // Words (saml, oauth2) and phrases (by design): a phrase is only looked
    // for in headings, and a word is never found inside a longer one.
    QStringList keys;
    QSet<QString> phrases;
    const QString name = db()->value("SELECT name FROM topics WHERE id = ?", {topic}).toString();
    // The whole name, as the notice says it; a heading that says a part of it
    // ("Engenharia Reversa", in "Técnicas de engenharia reversa para criação
    // e atualização de modelos de dados") is about it too.
    const QString whole = outline::folded(QString(name).remove(QRegularExpression(R"(\([^)]*\))")));
    for (const QString &key : outline::keysOf(name)) {
        const QString folded = outline::folded(key);
        if (folded.isEmpty() || keys.contains(folded))
            continue;
        keys << folded;
        if (key.contains(' '))
            phrases << folded;
    }
    if (keys.isEmpty())
        return;
    QStringList marks;
    QVariantList values;
    for (const Row &row : db()->rows("SELECT folder, subjects FROM material_folders WHERE plan_id = ?", {plan}))
        if (subjectsIn(row["subjects"].toString()).contains(subject)) {
            marks << "?";
            values << row["folder"];
        }
    if (marks.isEmpty())
        return;
    struct Place { QString path, title, package; int start = 0, end = 0, count = 0; bool summary = false, headed = false; QSet<QString> found; };
    QHash<QString, Place> places;  // by file and part
    const QString main = mainPackage();
    for (const Row &row : db()->rows(QString("SELECT t.key, t.page, t.count, t.section_id, f.path, f.package, f.kind AS file_kind, f.review, f.title AS file, f.pages, s.title, s.page_end, s.kind FROM material_terms t "
                                             "JOIN material_files f ON f.id = t.file_id LEFT JOIN material_sections s ON s.id = t.section_id "
                                             "WHERE f.folder IN (%1) AND f.copy_of IS NULL AND f.kind <> 'questions'").arg(marks.join(',')), values)) {
        const QString term = outline::folded(row["key"].toString());
        const bool heading = row["key"].toString().startsWith('#');
        QStringList words;  // of a heading, each alone: "iac" isn't in "comunicação"
        if (heading)
            for (const QString &word : row["key"].toString().mid(1).split(QRegularExpression("[^\\w]+"), Qt::SkipEmptyParts))
                words << outline::folded(word);
        const auto same = [](const QString &term, const QString &key) {
            return term == key || (key.size() >= 4 && term.startsWith(key)) || (term.size() >= 4 && key.startsWith(term));
        };
        // The heading's own words, after the chapter's ("Governança de Dados -
        // Modelagem e Design"), at least two that say something.
        bool inName = false;
        if (heading) {
            static const QStringList vague{"conceitos", "basicos", "basicas", "introducao", "teoria", "resumo", "questoes", "comentadas", "apresentacao",
                                           "aspectos", "gerais", "nocoes", "fundamentos", "principais", "parte", "mapa", "mental", "exemplos", "outros", "tipos"};
            const QString own = row["key"].toString().mid(1).section(" - ", -1);
            int telling = 0;
            for (const QString &word : own.split(QRegularExpression("[^\\w]+"), Qt::SkipEmptyParts))
                if (const QString one = outline::folded(word); one.size() >= 4 && !vague.contains(one))
                    ++telling;
            const QString said = outline::folded(own);
            inName = telling >= 2 && said.size() >= 10 && whole.contains(said);
        }
        for (const QString &key : std::as_const(keys)) {
            const bool hit = (inName && key == whole)
                          || (phrases.contains(key) ? heading && term.contains(key)
                              : heading             ? std::any_of(words.cbegin(), words.cend(), [&](const QString &word) { return same(word, key); })
                                                    : same(term, key));
            if (!hit)
                continue;
            Place &place = places[row["path"].toString() + '|' + row["section_id"].toString()];
            if (place.path.isEmpty()) {
                place.path = row["path"].toString();
                place.title = row["title"].isNull() ? row["file"].toString() : row["title"].toString();
                place.package = row["package"].toString();
                place.end = row["section_id"].isNull() ? row["pages"].toInt() : row["page_end"].toInt();
                place.summary = row["kind"] == "summary" || row["file_kind"] == "summary" || row["file_kind"] == "map" || row["review"].toInt();
            }
            place.start = place.start ? std::min(place.start, row["page"].toInt()) : row["page"].toInt();
            if (heading)
                place.headed = true;
            else
                place.count += row["count"].toInt();
            place.found << key;
        }
    }
    QList<Place> best = places.values();
    // The most of its words, in a part that teaches rather than sums up,
    // where they are most said: a word said once may be in passing.
    std::stable_sort(best.begin(), best.end(), [&](const Place &a, const Place &b) {
        if (a.found.size() != b.found.size())
            return a.found.size() > b.found.size();
        if (a.summary != b.summary)
            return !a.summary;
        if (a.count != b.count)
            return a.count > b.count;
        return (a.package == main) > (b.package == main);
    });
    // The main course first, when it is about as good as the best.
    if (!best.isEmpty())
        for (int i = 1; i < best.size(); ++i)
            if (best[i].package == main && best[i].found.size() == best.first().found.size() && best[i].summary == best.first().summary
                && best[i].count * 4 >= best.first().count && best.first().package != main) {
                best.move(i, 0);
                break;
            }
    const int most = best.isEmpty() ? 0 : std::max_element(best.cbegin(), best.cend(), [](const Place &a, const Place &b) { return a.count < b.count; })->count;
    QSet<QString> courses;
    for (const Place &place : std::as_const(best)) {
        if (place.found.size() < best.first().found.size() || place.summary != best.first().summary || courses.size() == 3)
            break;
        if (place.count * 4 < most)
            continue;
        if (courses.contains(place.package))
            continue;
        courses << place.package;
        // How sure: a subheading with the topic's name, or its words said
        // again and again, is the part teaching it; a few mentions may be in
        // passing, and are left to check. Partial when some of its words
        // were not found.
        const bool sure = !place.summary && (place.headed || place.count >= Library::SureCount);
        const int words = int(keys.size() - phrases.size());
        const bool partial = words > 0 && int(QSet<QString>(place.found).subtract(phrases).size()) < words;
        db()->run("INSERT OR IGNORE INTO material_links(topic_id, path, section, page_start, page_end, role, partial, doubt, origin) VALUES(?, ?, ?, ?, ?, ?, ?, ?, 'agent')",
                  {topic, place.path, place.title, place.start, place.end > 0 ? QVariant(place.end) : QVariant(), place.summary ? "review" : "study", partial ? 1 : 0, sure ? 0 : 1});
    }
}

// What a part holds, for the question: its rarest terms first, since a term
// in every file ("REST", the course's name) says nothing of the part.
QString Library::termsOfPart(int section, int file, int pages, const QString &package, const QString &title) {
    if (m_spread.isEmpty()) {
        for (const Row &row : db()->rows("SELECT key, COUNT(DISTINCT file_id) AS files FROM material_terms GROUP BY key"))
            m_spread[row["key"].toString()] = row["files"].toInt();
        m_spreadFiles = db()->value("SELECT COUNT(DISTINCT file_id) FROM material_terms").toInt();
    }
    const Rows rows = section ? db()->rows("SELECT term, key, page, count, heading FROM material_terms WHERE section_id = ?", {section})
                              : db()->rows("SELECT term, key, page, count, heading FROM material_terms WHERE file_id = ? AND section_id IS NULL", {file});
    const int all = std::max(1, m_spreadFiles);
    const bool many = m_spreadFiles >= 20;  // too few files to tell what is common
    const QString course = outline::folded(package);
    QList<QPair<double, Row>> words, heads;
    for (const Row &row : rows) {
        const int spread = m_spread.value(row["key"].toString(), 1);
        const double rare = many ? std::log(double(all) / (1 + spread)) : 1;
        if (row["heading"].toInt()) {
            const QString said = outline::folded(row["term"].toString());
            if (title.size() > 3 && (said == outline::folded(title) || outline::folded(title).startsWith(said)))
                continue;  // the part's own title, again
            if (!many || spread < all * 0.05)
                heads << qMakePair(rare, row);
        } else if ((!many || spread < all * 0.15) && outline::folded(row["key"].toString()) != course) {
            words << qMakePair((1 + std::log(row["count"].toDouble())) * rare, row);
        }
    }
    auto best = [](QList<QPair<double, Row>> &list, int most) {
        std::stable_sort(list.begin(), list.end(), [](const auto &a, const auto &b) { return a.first > b.first; });
        return list.mid(0, most);
    };
    QStringList out;
    QSet<QString> said;
    for (const auto &pick : best(words, std::min(15, 6 + pages / 8)) + best(heads, std::min(10, 3 + pages / 10))) {
        const QString text = pick.second["term"].toString();
        if (!said.contains(text.toLower())) {
            said << text.toLower();
            out << QString("%1 p.%2").arg(text).arg(pick.second["page"].toInt());
        }
    }
    return out.join("; ");
}

void Library::answered(const QJsonObject &answer) {
    if (m_busy == "checking" && db())
        return judged(answer);
    if (m_busy != "linking" || !db())
        return;
    const int plan = m_backend->planId();
    if (m_asked == "folders") {
        QHash<int, QList<int>> said;
        QSet<int> essay;
        for (const QJsonValue &value : answer["pastas"].toArray()) {
            const QJsonObject one = value.toObject();
            QList<int> subjects;
            for (const QJsonValue &d : one["disciplinas"].toArray())
                if (const int id = m_sentIds.value(d.toInt() - 1))
                    subjects << id;
            said[one["numero"].toInt()] = subjects;
            if (one["discursiva"].toBool())
                essay << one["numero"].toInt();
        }
        try {
            for (int i = 0; i < m_sentFolders.size(); ++i) {
                QJsonArray subjects;
                for (const int id : said.value(i + 1))
                    subjects << id;
                db()->run("INSERT INTO material_folders(plan_id, folder, subjects, essay, asked_at) VALUES(?, ?, ?, ?, ?) "
                          "ON CONFLICT(plan_id, folder) DO UPDATE SET subjects = excluded.subjects, essay = excluded.essay, asked_at = excluded.asked_at",
                          {plan, m_sentFolders[i], QString::fromUtf8(QJsonDocument(subjects).toJson(QJsonDocument::Compact)), essay.contains(i + 1) ? 1 : 0, m_clock->secs()});
            }
        } catch (const DatabaseError &) {
        }
        return linkNext();
    }
    // The links: only what was sent, each once; a part made for reviewing,
    // or a summary, is for the reviews.
    const QList<int> topics = m_sentIds;
    const QList<int> sections = m_sentSections;
    attempt(tr("materials"), [&] {
        for (const QJsonValue &value : answer["assuntos"].toArray()) {
            const QJsonObject one = value.toObject();
            const int topic = topics.value(one["numero"].toInt() - 1);
            if (!topic)
                continue;
            const bool doubt = one["duvida"].toBool();
            for (const QJsonValue &m : one["materiais"].toArray()) {
                const QJsonObject pick = m.toObject();
                const int id = sections.value(pick["numero"].toInt() - 1);
                if (!id)
                    continue;
                const Row row = id > 0 ? db()->row("SELECT f.path, f.review, f.kind AS file_kind, s.title, s.page_start, s.page_end, s.kind FROM material_sections s "
                                                   "JOIN material_files f ON f.id = s.file_id WHERE s.id = ?", {id})
                                       : db()->row("SELECT path, review, kind AS file_kind, NULL AS title, NULL AS page_start, NULL AS page_end, 'theory' AS kind FROM material_files WHERE id = ?", {-id});
                if (row.isEmpty())
                    continue;
                const bool review = row["review"].toInt() || row["kind"] == "summary" || row["file_kind"] == "summary" || row["file_kind"] == "map";
                // Where in the part the topic starts, when a term inside it told.
                QVariant start = row["page_start"];
                const int page = pick["pagina"].toInt();
                if (page > 0 && (start.isNull() || (page >= start.toInt() && (row["page_end"].isNull() || page <= row["page_end"].toInt()))))
                    start = page;
                db()->run("INSERT OR IGNORE INTO material_links(topic_id, path, section, page_start, page_end, role, partial, doubt, origin) VALUES(?, ?, ?, ?, ?, ?, ?, ?, 'agent')",
                          {topic, row["path"], row["title"], start, row["page_end"], review ? "review" : "study", pick["parcial"].toBool() ? 1 : 0, doubt ? 1 : 0});
            }
        }
    });
    if (m_left.isEmpty()) try {
        for (const int topic : topics) {
            db()->run("INSERT INTO material_checks(topic_id, asked_at) VALUES(?, ?) ON CONFLICT(topic_id) DO UPDATE SET asked_at = excluded.asked_at", {topic, m_clock->secs()});
            if (!db()->value("SELECT 1 FROM material_links WHERE topic_id = ? AND removed_at IS NULL", {topic}).toInt())
                lookInTerms(topic, m_subject);
        }
    } catch (const DatabaseError &) {
    }
    if (!m_left.isEmpty())
        return askSubject(m_subject, topics, m_left, 0);
    m_skipped << m_subject;
    ++m_done;
    progress();
    linkNext();
}

void Library::failed(const QString &code, qint64 resumeAt, const QString &detail) {
    Q_UNUSED(detail)
    if (m_busy == "checking")
        return settleChecks(Agent::trouble(code, resumeAt));
    if (m_busy != "linking")
        return;
    stop(Agent::trouble(code, resumeAt));
}

// --- checking the doubtful links (M22)

void Library::check() {
    const int plan = m_backend->planId();
    if (!db() || !plan || !m_busy.isEmpty())
        return;
    m_toGather.clear();
    for (const Row &row : db()->rows("SELECT DISTINCT l.id FROM material_links l JOIN syllabus_item_topics st ON st.topic_id = l.topic_id "
                                     "JOIN syllabus_items si ON si.id = st.item_id JOIN plan_subjects ps ON ps.id = si.plan_subject_id "
                                     "WHERE ps.plan_id = ? AND si.removed_at IS NULL AND l.removed_at IS NULL AND l.doubt = 1 ORDER BY l.topic_id, l.id", {plan}))
        m_toGather << row["id"].toInt();
    if (m_toGather.isEmpty())
        return emit toast(tr("No link is left to check."));
    if (QStandardPaths::findExecutable("pdftotext").isEmpty()) {
        m_problem = "tool";
        return refresh();
    }
    m_gathered.clear();
    m_verdicts.clear();
    m_checkSent.clear();
    m_problem.clear();
    m_busy = "checking";
    m_done = 0;
    m_total = m_toGather.size();
    m_current = tr("Reading the linked pages");
    emit changed();
    progress();
    gatherNext();
}

// The pages of each link, read on this computer, cut down to what they say
// of the topic: only that goes to Claude.
void Library::gatherNext() {
    if (m_busy != "checking")
        return;
    if (m_toGather.isEmpty()) {
        m_done = 0;
        return askChecks();
    }
    const int link = m_toGather.takeFirst();
    const Row row = db()->row("SELECT l.path, l.page_start, l.page_end, t.name FROM material_links l JOIN topics t ON t.id = l.topic_id WHERE l.id = ?", {link});
    const QString file = absolute(row["path"].toString());
    if (row.isEmpty() || !QFileInfo::exists(file)) {
        ++m_done;
        progress();
        return gatherNext();  // nothing to read: it stays to check
    }
    const int first = row["page_start"].isNull() ? 1 : std::max(1, row["page_start"].toInt());
    const int last = row["page_end"].isNull() ? first + MostCheckPages - 1 : std::min(row["page_end"].toInt(), first + MostCheckPages - 1);
    m_checkProcess = new QProcess(this);
    QProcess *process = m_checkProcess;
    connect(process, &QProcess::finished, this, [this, process, link, first, name = row["name"].toString()](int code, QProcess::ExitStatus status) {
        process->deleteLater();
        if (m_checkProcess != process)
            return;
        m_checkProcess = nullptr;
        const QStringList pages = status == QProcess::NormalExit && code == 0 ? pagesOf(process->readAllStandardOutput()) : QStringList();
        if (!pages.isEmpty()) {
            const outline::Evidence evidence = outline::evidenceOf(pages, first, name);
            m_gathered << Gathered{link, QString("palavras: %1\n%2").arg(evidence.counts.join(", "), evidence.text)};
        }
        ++m_done;
        progress();
        gatherNext();
    });
    connect(process, &QProcess::errorOccurred, this, [process](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart)
            emit process->finished(-1, QProcess::CrashExit);
    });
    process->start("pdftotext", {"-f", QString::number(first), "-l", QString::number(last), file, "-"});
}

// As many links as fit in one question; the rest go in the next.
void Library::askChecks() {
    if (m_gathered.isEmpty())
        return settleChecks();
    QStringList lines;
    int size = 0;
    m_checkSent.clear();
    while (!m_gathered.isEmpty()) {
        const Gathered &next = m_gathered.first();
        const Row row = db()->row("SELECT l.topic_id, l.path, l.section, l.page_start, l.page_end, t.name, f.package, f.folder, f.title AS file FROM material_links l "
                                  "JOIN topics t ON t.id = l.topic_id LEFT JOIN material_files f ON f.path = l.path WHERE l.id = ?", {next.link});
        QStringList items;
        for (const Row &item : db()->rows("SELECT si.number_label, si.text FROM syllabus_items si JOIN syllabus_item_topics st ON st.item_id = si.id "
                                          "WHERE st.topic_id = ? AND si.removed_at IS NULL LIMIT 2", {row["topic_id"]}))
            items << (item["number_label"].toString() + ' ' + item["text"].toString()).trimmed();
        items.removeAll(row["name"].toString());
        const QString pages = row["page_start"].isNull() ? QString("arquivo inteiro") : QString("p. %1-%2").arg(row["page_start"].toInt()).arg(row["page_end"].toInt());
        const QString one = QString("L%1: assunto: %2%3\nmaterial: %4 · %5 · %6 · %7 · %8\n%9\n")
                                .arg(m_checkSent.size() + 1)
                                .arg(row["name"].toString(), items.isEmpty() ? QString() : " (no edital: " + items.join("; ").left(300) + ")",
                                     row["package"].toString(), row["folder"].toString().section('/', 1), row["file"].toString(), row["section"].toString(), pages, next.text);
        if (size + one.size() > MostCharacters && !m_checkSent.isEmpty())
            break;
        size += one.size();
        lines << one;
        m_checkSent << next.link;
        m_gathered.removeFirst();
    }
    m_asked = "check";
    m_current = tr("Checking with Claude");
    progress();
    m_agent->ask({"sonnet", "medium", resource("system.txt"),
                  "TAREFA: material_check, versão 1\n" + resource("material_check.txt") + fenced("LIGACOES", lines.join('\n')),
                  resource("material_check.json"), 10});
}

void Library::judged(const QJsonObject &answer) {
    static const QStringList known{"ensina", "parcial", "nao_ensina"};
    for (const QJsonValue &value : answer["ligacoes"].toArray()) {
        const QJsonObject one = value.toObject();
        const int link = m_checkSent.value(one["numero"].toInt() - 1);
        const QString verdict = one["veredito"].toString();
        if (link && known.contains(verdict))
            m_verdicts[link] = verdict;
    }
    m_done += m_checkSent.size();
    m_checkSent.clear();
    progress();
    if (!m_gathered.isEmpty())
        return askChecks();
    settleChecks();
}

// What Claude said is kept, all of it as one change: Ctrl+Z puts the links
// back as they were. A pause or a failure keeps what was said before it.
void Library::settleChecks(const QString &problem) {
    if (m_checkProcess) {
        QProcess *process = m_checkProcess;
        m_checkProcess = nullptr;
        process->kill();
    }
    if (!m_checkSent.isEmpty())
        m_agent->cancel();
    const int asked = m_total;
    int right = 0, partial = 0, wrong = 0;
    if (!m_verdicts.isEmpty())
        attempt(tr("check by Claude"), [&] {
            for (auto it = m_verdicts.cbegin(); it != m_verdicts.cend(); ++it) {
                if (it.value() == "nao_ensina") {
                    db()->update("material_links", it.key(), {{"removed_at", m_clock->secs()}});
                    ++wrong;
                } else {
                    db()->update("material_links", it.key(), it.value() == "parcial" ? QVariantMap{{"doubt", 0}, {"partial", 1}} : QVariantMap{{"doubt", 0}});
                    ++(it.value() == "parcial" ? partial : right);
                }
            }
        });
    m_toGather.clear();
    m_gathered.clear();
    m_checkSent.clear();
    m_verdicts.clear();
    m_busy.clear();
    m_current.clear();
    m_problem = problem;
    refresh();
    progress();
    const int still = asked - right - partial - wrong;
    if (right + partial + wrong)
        emit toast(tr("Claude checked the links: %1 right, %2 partial, %3 taken off, %4 still to check. Ctrl+Z undoes it.")
                       .arg(right).arg(partial).arg(wrong).arg(still));
    else if (problem.isEmpty())
        emit toast(tr("Claude couldn't tell any of them: they are still to check."));
}

// --- what the screens show

QString Library::mainPackage() const {
    const int plan = m_backend->planId();
    const QString chosen = plan ? db()->value("SELECT material_package FROM plans WHERE id = ?", {plan}).toString() : QString();
    if (!chosen.isEmpty())
        return chosen;
    // The course the plan is named after, or else the one that covers most.
    const QString name = outline::folded(plan ? db()->value("SELECT name FROM plans WHERE id = ?", {plan}).toString() : QString());
    for (const Row &row : db()->rows("SELECT DISTINCT package FROM material_files"))
        if (!name.isEmpty() && name.contains(outline::folded(row["package"].toString())))
            return row["package"].toString();
    return db()->value("SELECT substr(path, 1, instr(path, '/') - 1) AS p FROM material_links WHERE removed_at IS NULL GROUP BY p ORDER BY COUNT(*) DESC LIMIT 1").toString();
}

bool Library::setMain(const QString &package) {
    const int plan = m_backend->planId();
    return plan && attempt(tr("main course"), [&] { db()->update("plans", plan, {{"material_package", package.isEmpty() ? QVariant() : QVariant(package)}}); });
}

void Library::refresh() {
    if (!db()) {
        m_view.clear();
        emit changed();
        return;
    }
    QVariantMap view;
    const int plan = m_backend->planId();
    const QString main = mainPackage();
    view["folder"] = QDir::toNativeSeparators(folder());
    view["standard"] = folder() == standardFolder();
    view["files"] = db()->value("SELECT COUNT(*) FROM material_files WHERE copy_of IS NULL").toInt();
    view["copies"] = db()->value("SELECT COUNT(*) FROM material_files WHERE copy_of IS NOT NULL").toInt();
    view["sections"] = db()->value("SELECT COUNT(*) FROM material_sections s JOIN material_files f ON f.id = s.file_id WHERE f.copy_of IS NULL").toInt();
    view["main"] = main;
    QVariantList packages;
    for (const Row &row : db()->rows("SELECT package, COUNT(*) AS files FROM material_files WHERE copy_of IS NULL GROUP BY package ORDER BY package"))
        packages << QVariantMap{{"name", row["package"]}, {"files", row["files"]}};
    view["packages"] = packages;
    QVariantList troubled;
    for (const Row &row : db()->rows("SELECT path, trouble FROM material_files WHERE trouble IS NOT NULL ORDER BY path LIMIT 20"))
        troubled << QVariantMap{{"path", row["path"]}, {"why", row["trouble"] == "scanned" ? tr("an image, without text") : tr("can't be read")}};
    view["troubled"] = troubled;
    QStringList unrelated;
    if (plan)
        for (const Row &row : db()->rows("SELECT folder FROM material_folders WHERE plan_id = ? AND subjects = '[]' AND essay = 0 ORDER BY folder", {plan}))
            unrelated << row["folder"].toString();
    view["unrelated"] = unrelated;
    view["essays"] = plan ? db()->value("SELECT COUNT(*) FROM material_files f JOIN material_folders m ON m.folder = f.folder AND m.plan_id = ? "
                                        "WHERE m.essay = 1 AND f.copy_of IS NULL AND f.trouble IS NULL", {plan}).toInt() : 0;

    // Topic by topic: with material, only from another course, or none.
    QVariantList subjects, gaps, doubts;
    int topicsAll = 0, linkedAll = 0, complementedAll = 0;
    if (plan)
        for (const Row &s : db()->rows("SELECT id, label FROM plan_subjects WHERE plan_id = ? AND scope <> 'essay' ORDER BY position, id", {plan})) {
            int topics = 0, linked = 0, complemented = 0;
            for (const Row &t : db()->rows("SELECT DISTINCT t.id, t.name, (SELECT COUNT(*) FROM material_links l WHERE l.topic_id = t.id AND l.removed_at IS NULL) AS links, "
                                           "(SELECT COUNT(*) FROM material_links l WHERE l.topic_id = t.id AND l.removed_at IS NULL AND substr(l.path, 1, length(?) + 1) = ? || '/') AS mine, "
                                           "(SELECT COUNT(*) FROM material_links l WHERE l.topic_id = t.id AND l.removed_at IS NULL AND l.doubt = 1) AS doubts, "
                                           "(SELECT 1 FROM material_checks c WHERE c.topic_id = t.id) AS asked "
                                           "FROM syllabus_items si JOIN syllabus_item_topics st ON st.item_id = si.id JOIN topics t ON t.id = st.topic_id "
                                           "WHERE si.plan_subject_id = ? AND si.removed_at IS NULL AND t.archived_at IS NULL ORDER BY si.position, t.id",
                                           {main, main, s["id"]})) {
                ++topics;
                const int links = t["links"].toInt();
                linked += links > 0;
                complemented += links > 0 && t["mine"].toInt() < links && !main.isEmpty();
                const QVariantMap row{{"topic", t["id"]}, {"name", t["name"]}, {"subject", s["label"]}};
                if (!links && !t["asked"].isNull())
                    gaps << row;
                if (t["doubts"].toInt())
                    doubts << row;
            }
            topicsAll += topics;
            linkedAll += linked;
            complementedAll += complemented;
            subjects << QVariantMap{{"subject", s["id"]}, {"name", s["label"]}, {"topics", topics}, {"linked", linked}, {"complemented", complemented}};
        }
    view["subjects"] = subjects;
    view["gaps"] = gaps;
    view["doubts"] = doubts;
    view["topics"] = topicsAll;
    view["linked"] = linkedAll;
    view["complemented"] = complementedAll;
    view["asked"] = plan ? db()->value("SELECT COUNT(*) FROM material_checks").toInt() : 0;
    view["read"] = db()->value("SELECT MAX(read_at) FROM material_files").toLongLong();
    view["checked"] = checkedAt();
    view["looked"] = linked();  // the plan was linked once

    // A plan with its syllabus, the PDFs read and never linked: the app asks.
    view["offer"] = plan && m_busy.isEmpty() && following() && !linked() && view["files"].toInt() > 0 && topicsAll > 0
                    && db()->value("SELECT 1 FROM app_state WHERE key = ?", {QString("materials_not_now:%1").arg(plan)}).isNull();
    m_view = view;
    emit changed();

    // Files read before they had terms get them, once a session: on its own,
    // since only this computer works; a plan linked before then looks again
    // for its topics with nothing (M21).
    if (m_busy.isEmpty() && following() && !m_indexTried
        && db()->value("SELECT 1 FROM material_files WHERE indexed = 0 AND trouble IS NULL LIMIT 1").toInt()) {
        m_indexTried = true;
        QTimer::singleShot(0, this, [this] { if (m_busy.isEmpty()) begin(true); });
        return;
    }

    // Topics that came with an update of the syllabus are looked for at once,
    // once linking was done for the plan; only they go to Claude.
    if (plan && m_busy.isEmpty() && linked()) {
        const int unchecked = db()->value("SELECT COUNT(DISTINCT t.id) FROM syllabus_items si JOIN plan_subjects ps ON ps.id = si.plan_subject_id "
                                          "JOIN syllabus_item_topics st ON st.item_id = si.id JOIN topics t ON t.id = st.topic_id "
                                          "WHERE ps.plan_id = ? AND si.removed_at IS NULL AND t.archived_at IS NULL "
                                          "AND NOT EXISTS (SELECT 1 FROM material_checks c WHERE c.topic_id = t.id)", {plan}).toInt();
        const QString tried = QString("%1:%2").arg(plan).arg(unchecked);
        if (unchecked > 0 && tried != m_autoTried) {
            m_autoTried = tried;
            QTimer::singleShot(0, this, [this] { if (m_busy.isEmpty()) begin(true); });
        }
    }
}

QVariantList Library::linksOf(int topic) const {
    if (!db())
        return {};
    const QString main = mainPackage();
    struct One {
        QVariantMap map;
        int rank;
    };
    QList<One> all;
    for (const Row &row : db()->rows("SELECT l.*, f.title AS file, f.kind AS kind, f.package FROM material_links l LEFT JOIN material_files f ON f.path = l.path "
                                     "WHERE l.topic_id = ? AND l.removed_at IS NULL", {topic})) {
        const QString path = row["path"].toString();
        const QString package = path.section('/', 0, 0);
        const bool missing = row["file"].isNull() || !QFileInfo::exists(absolute(path));
        const QString kind = row["kind"].toString();
        const QString kindName = kind == "book" ? tr("Book") : kind == "slides" ? tr("Slides") : kind == "summary" ? tr("Summary")
                               : kind == "map" ? tr("Mind map") : kind == "questions" ? tr("Questions") : tr("PDF");
        QStringList copies;
        for (const Row &copy : db()->rows("SELECT path FROM material_files WHERE copy_of = ? ORDER BY path", {path}))
            if (const QString variant = outline::variantOf(copy["path"].toString().section('/', -1)); !variant.isEmpty())
                copies << variant;
        QVariantMap map{{"link", row["id"]}, {"path", path}, {"file", row["file"].isNull() ? path.section('/', -1) : row["file"]},
                        {"section", row["section"]}, {"pages", row["page_start"].isNull() ? QString() : row["page_start"].toInt() == row["page_end"].toInt() || row["page_end"].isNull()
                                                                                              ? tr("p. %1").arg(row["page_start"].toInt())
                                                                                              : tr("p. %1–%2").arg(row["page_start"].toInt()).arg(row["page_end"].toInt())},
                        {"role", row["role"]}, {"roleName", row["role"] == "review" ? tr("to review") : tr("to study")},
                        {"kindName", kindName}, {"package", package},
                        {"complement", !main.isEmpty() && package != main}, {"partial", row["partial"].toBool()}, {"doubt", row["doubt"].toBool()},
                        {"mine", row["origin"] == "user"}, {"missing", missing}, {"copies", copies.join(", ")},
                        {"folder", path.section('/', 1, -2)}};
        all << One{map, (package == main ? 0 : 100) + (row["role"] == "review" ? 50 : 0) + rankOf(kind) * 5 + row["partial"].toInt() * 2 + missing * 1000};
    }
    std::stable_sort(all.begin(), all.end(), [](const One &a, const One &b) { return a.rank < b.rank; });
    QVariantList out;
    for (const One &one : all)
        out << one.map;
    return out;
}

// The material for the essays: the plan's, not a topic's. The main course
// first, then the lessons in their order.
QVariantList Library::essayFiles() const {
    QVariantList out;
    const int plan = m_backend->planId();
    if (!db() || !plan)
        return out;
    const QString main = mainPackage();
    QList<QPair<int, QVariantMap>> all;
    for (const Row &row : db()->rows("SELECT f.id, f.path, f.package, f.title, f.pages, (SELECT group_concat(title, ' · ') FROM (SELECT title FROM material_sections s "
                                     "WHERE s.file_id = f.id AND s.kind = 'theory' ORDER BY position LIMIT 4)) AS parts FROM material_files f "
                                     "JOIN material_folders m ON m.folder = f.folder AND m.plan_id = ? WHERE m.essay = 1 AND f.copy_of IS NULL AND f.trouble IS NULL ORDER BY f.path",
                                     {plan})) {
        const QString package = row["package"].toString();
        all << qMakePair(package == main || main.isEmpty() ? 0 : 1,
                         QVariantMap{{"file", row["id"]}, {"path", row["path"]}, {"file_title", row["title"]}, {"parts", row["parts"]}, {"package", package},
                                     {"pages", tr("%Ln pages", "", row["pages"].toInt())}, {"complement", !main.isEmpty() && package != main},
                                     {"missing", !QFileInfo::exists(absolute(row["path"].toString()))}});
    }
    std::stable_sort(all.begin(), all.end(), [](const auto &a, const auto &b) { return a.first < b.first; });
    for (const auto &one : all)
        out << one.second;
    return out;
}

bool Library::openFile(int file) {
    if (!db())
        return false;
    const QString path = db()->value("SELECT path FROM material_files WHERE id = ?", {file}).toString();
    if (path.isEmpty() || !QFileInfo::exists(absolute(path))) {
        emit toast(tr("%1 isn't in the folder any more. Read the folder again in Materials.").arg(path.section('/', -1)));
        return false;
    }
    if (!m_opener(absolute(path), 0)) {
        emit toast(tr("The PDF didn't open. Is there a PDF viewer?"));
        return false;
    }
    return true;
}

QVariantList Library::find(const QString &text) const {
    QVariantList out;
    const QString wanted = outline::folded(text);
    if (!db() || wanted.size() < 2)
        return out;
    // Folded in C++: SQLite doesn't know accents.
    for (const Row &row : db()->rows("SELECT f.id AS file, s.id AS section, f.package, f.folder, f.title AS file_title, s.title, s.page_start, s.page_end "
                                     "FROM material_files f LEFT JOIN material_sections s ON s.file_id = f.id AND s.kind <> 'questions' WHERE f.copy_of IS NULL ORDER BY f.path, s.position")) {
        const QString title = row["title"].toString();
        if (!outline::folded(row["file_title"].toString() + title).contains(wanted))
            continue;
        out << QVariantMap{{"file", row["file"]}, {"section", row["section"].isNull() ? 0 : row["section"].toInt()},
                           {"name", title.isEmpty() ? row["file_title"].toString() : title},
                           {"where", QStringList{row["package"].toString(), row["folder"].toString().section('/', 1), title.isEmpty() ? QString() : row["file_title"].toString()}.filter(QRegularExpression(".")).join(" · ")},
                           {"pages", row["page_start"].isNull() ? QString() : tr("p. %1").arg(row["page_start"].toInt())}};
        if (out.size() == 30)
            break;
    }
    return out;
}

bool Library::link(int topic, int section, int file, const QString &role) {
    if (!db() || (role != "study" && role != "review"))
        return false;
    const Row row = section ? db()->row("SELECT f.path, s.title, s.page_start, s.page_end FROM material_sections s JOIN material_files f ON f.id = s.file_id WHERE s.id = ?", {section})
                            : db()->row("SELECT path, NULL AS title, NULL AS page_start, NULL AS page_end FROM material_files WHERE id = ?", {file});
    if (row.isEmpty())
        return false;
    return attempt(tr("material"), [&] {
        const QVariant was = db()->value("SELECT id FROM material_links WHERE topic_id = ? AND path = ? AND COALESCE(page_start, 0) = COALESCE(?, 0) AND role = ?",
                                         {topic, row["path"], row["page_start"], role});
        if (!was.isNull())
            db()->update("material_links", was.toInt(), {{"removed_at", QVariant()}, {"doubt", 0}, {"origin", "user"}});
        else
            db()->insert("material_links", {{"topic_id", topic}, {"path", row["path"]}, {"section", row["title"]}, {"page_start", row["page_start"]},
                                            {"page_end", row["page_end"]}, {"role", role}, {"origin", "user"}});
    });
}

bool Library::unlink(int link) {
    return db() && attempt(tr("material"), [&] { db()->update("material_links", link, {{"removed_at", m_clock->secs()}}); }, tr("Material removed from the topic."));
}

bool Library::setRole(int link, const QString &role) {
    if (!db() || (role != "study" && role != "review"))
        return false;
    const Row row = db()->row("SELECT * FROM material_links WHERE id = ?", {link});
    if (row.isEmpty() || row["role"] == role)
        return false;
    return attempt(tr("material"), [&] {
        // The same place may already be there for the other use.
        const QVariant twin = db()->value("SELECT id FROM material_links WHERE topic_id = ? AND path = ? AND COALESCE(page_start, 0) = COALESCE(?, 0) AND role = ?",
                                          {row["topic_id"], row["path"], row["page_start"], role});
        if (!twin.isNull()) {
            db()->update("material_links", twin.toInt(), {{"removed_at", QVariant()}, {"origin", "user"}, {"doubt", 0}});
            db()->update("material_links", link, {{"removed_at", m_clock->secs()}});
        } else {
            db()->update("material_links", link, {{"role", role}, {"origin", "user"}, {"doubt", 0}});
        }
    });
}

bool Library::confirm(int link) {
    return db() && attempt(tr("material"), [&] { db()->update("material_links", link, {{"doubt", 0}}); });
}

bool Library::openWithViewer(const QString &file, int page) {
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

bool Library::open(int link) {
    if (!db())
        return false;
    const Row row = db()->row("SELECT path, page_start FROM material_links WHERE id = ?", {link});
    if (row.isEmpty())
        return false;
    const QString file = absolute(row["path"].toString());
    if (!QFileInfo::exists(file)) {
        emit toast(tr("%1 isn't in the folder any more. Read the folder again in Materials.").arg(row["path"].toString().section('/', -1)));
        return false;
    }
    if (!m_opener(file, row["page_start"].toInt())) {
        emit toast(tr("The PDF didn't open. Is there a PDF viewer?"));
        return false;
    }
    return true;
}

int Library::linkFor(int task) const {
    if (!db())
        return 0;
    const Row row = db()->row("SELECT topic_id, kind FROM tasks WHERE id = ?", {task});
    if (row.isEmpty() || row["topic_id"].isNull())
        return 0;
    // To learn, the book; to review, what is made for it, or else the book.
    const QString wanted = row["kind"] == "review" || row["kind"] == "questions" ? "review" : "study";
    const QVariantList links = linksOf(row["topic_id"].toInt());
    for (const QVariant &one : links)
        if (one.toMap()["role"] == wanted && !one.toMap()["missing"].toBool())
            return one.toMap()["link"].toInt();
    for (const QVariant &one : links)
        if (!one.toMap()["missing"].toBool())
            return one.toMap()["link"].toInt();
    return 0;
}

bool Library::openFor(int task) {
    if (const int link = linkFor(task))
        return open(link);
    emit toast(tr("This topic has no material yet. M shows them, and links one by hand."));
    return false;
}
