#include "importer.h"

#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QLocale>
#include <QRandomGenerator>
#include <QRegularExpression>
#include <QSaveFile>
#include <QUrl>

namespace {

constexpr int MaxPages = 1000, MaxBlocks = 8;
// What lists only changes is short; a whole notice isn't worth asking about.
constexpr int MaxChanges = 60000;
constexpr qint64 MaxBytes = 50 * 1024 * 1024;
const QString Open = "('extracting','identifying','needs_role','reading','draft','failed')";

QString resource(const QString &name) {
    QFile file(":/ai/" + name);
    return file.open(QIODevice::ReadOnly) ? QString::fromUtf8(file.readAll()) : QString();
}

QString json(const QJsonObject &object) { return QString::fromUtf8(QJsonDocument(object).toJson(QJsonDocument::Compact)); }
QJsonObject object(const QVariant &text) { return QJsonDocument::fromJson(text.toString().toUtf8()).object(); }

// Runs one tool without holding the window, and gives what it printed.
void run(QObject *owner, const QString &program, const QStringList &arguments, const std::function<void(int, const QByteArray &)> &done) {
    auto *process = new QProcess(owner);
    QObject::connect(process, &QProcess::errorOccurred, owner, [process, done](QProcess::ProcessError error) {
        if (error != QProcess::FailedToStart)
            return;
        process->deleteLater();
        done(127, {});
    });
    QObject::connect(process, &QProcess::finished, owner, [process, done](int code, QProcess::ExitStatus status) {
        process->deleteLater();
        done(status == QProcess::NormalExit ? code : 1, process->readAllStandardOutput());
    });
    QTimer::singleShot(30000, process, [process] { process->kill(); });
    process->start(program, arguments);
}

QString prompt(const QString &task, const QString &field, const QString &document) {
    QString code;
    do
        code = QString::number(QRandomGenerator::system()->generate64(), 16);
    while (document.contains(code));
    return "TAREFA: " + task + ", versão 1\n" + field + '\n' + resource(task + ".txt") + "<<<DOCUMENTO " + code + ">>>\n" + document
           + "<<<FIM DOCUMENTO " + code + ">>>\n";
}

} // namespace

Importer::Importer(Backend *backend, Agent *agent, FilePicker *picker, const QString &folder, Clock *clock, QObject *parent)
    : QObject(parent), m_backend(backend), m_agent(agent), m_picker(picker), m_folder(folder), m_clock(clock) {
    connect(m_agent, &Agent::answered, this, &Importer::answered);
    connect(m_agent, &Agent::note, this, &Importer::toast);
    connect(m_agent, &Agent::failed, this, [this](const QString &code, qint64 resumeAt, const QString &) { failed(code, resumeAt); });
    // The dialog is shared: only a file this asked for is its own.
    connect(m_picker, &FilePicker::selected, this, [this](const QString &path) {
        if (std::exchange(m_choosing, false))
            openFile(path);
    });
    connect(m_picker, &FilePicker::failed, this, &Importer::toast);
    // Undoing the plan it became brings the draft back, and a restored backup
    // may have another.
    connect(m_backend, &Backend::changed, this, [this] {
        if (busy())
            return;
        Database *db = m_backend->database();
        if (db && db->value("SELECT id FROM imports WHERE status IN " + Open).toInt() != m_id)
            load();
    });
    connect(m_backend, &Backend::restored, this, [this] {
        ++m_generation;
        m_agent->cancel();
        m_tick.stop();
        load();
    });
    m_tick.setInterval(1000);
    connect(&m_tick, &QTimer::timeout, this, &Importer::ticked);
    load();
}

void Importer::load() {
    m_id = m_document = 0;
    m_step = "idle";
    m_error.clear();
    m_note.clear();
    m_role.clear();
    m_overview = {};
    m_proposal = {};
    m_before.clear();
    m_amendment = {};
    m_changesBefore.clear();
    m_amending = m_full = m_matching = false;
    m_plan = m_twin = 0;
    m_asked.clear();
    m_blocks.clear();
    m_useful.clear();
    Database *db = m_backend->database();
    const Row row = db ? db->row("SELECT i.*, d.stored_path, d.original_name, d.text_raw, d.text_layout FROM imports i JOIN documents d ON d.id = i.document_id "
                                 "WHERE i.status IN " + Open) : Row();
    if (!row.isEmpty()) {
        m_id = row["id"].toInt();
        m_document = row["document_id"].toInt();
        m_name = row["original_name"].toString();
        m_hasPages = !row["stored_path"].isNull();
        m_text = DocumentText(row["text_raw"].toString(), row["text_layout"].toString());
        m_overview = object(row["overview"]);
        m_role = row["role_query"].toString();
        m_amending = row["kind"] == "amendment";
        m_plan = row["plan_id"].toInt();
        m_full = m_amending && !m_overview.isEmpty();
        if (!row["proposal"].isNull() && m_amending)
            m_amendment = Amendment::fromJson(object(row["proposal"]));
        else if (!row["proposal"].isNull())
            m_proposal = Proposal::fromJson(object(row["proposal"]));
        m_twin = m_amending && !m_full ? 0 : findTwin();
        const QString status = row["status"].toString();
        m_step = status == "needs_role" ? "role" : status == "draft" ? "draft" : status == "extracting" ? "consent" : "failed";
        m_error = m_step != "failed" ? QString() : status == "failed" ? row["error_code"].toString() : "interrupted";
    }
    build();
}

void Importer::setStep(const QString &step, const QString &error) {
    m_step = step;
    m_error = error;
    if (busy()) {
        m_busySince.start();
        m_tick.start();
    } else {
        m_busySince.invalidate();
        m_tick.stop();
    }
    const QString status = step == "role" ? "needs_role" : step == "consent" ? "extracting" : step;
    if (step != "idle")
        save({{"status", status}, {"error_code", error.isEmpty() ? QVariant() : error}});
    build();
}

bool Importer::save(const Row &values) {
    Database *db = m_backend->database();
    if (!db || !m_id)
        return false;
    try {
        db->update("imports", m_id, values);
        return true;
    } catch (const DatabaseError &error) {
        emit toast(tr("The import isn't being saved: %1").arg(QString::fromUtf8(error.what())));
        return false;
    }
}

void Importer::keep(const QString &column, const QJsonObject &value) {
    save({{column, json(value)}});
}

// --- the document

void Importer::setAmending(bool on) {
    if ((m_step != "idle" && m_step != "failed") || on == m_amending || (on && !m_backend->hasPlan()))
        return;
    if (m_id)
        discard();
    m_step = "idle";
    m_error.clear();
    m_amending = on;
    build();
}

void Importer::choose() {
    m_choosing = true;
    m_picker->openPdf();
}

void Importer::openFile(const QString &path) {
    if (m_step != "idle" && m_step != "failed")
        return;
    const bool amending = m_amending;
    if (m_id)
        discard();
    m_amending = amending;
    m_name = QFileInfo(path).fileName();
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return setStep("failed", "unreadable");
    if (file.size() > MaxBytes)
        return setStep("failed", "too_long");
    const QByteArray bytes = file.readAll();
    if (!bytes.left(1024).contains("%PDF"))
        return setStep("failed", "not_pdf");
    setStep("extracting");
    const int generation = ++m_generation;
    run(this, "pdfinfo", {path}, [=, this](int code, const QByteArray &info) {
        if (generation != m_generation)
            return;
        if (code == 127)
            return setStep("failed", "no_poppler");
        static const QRegularExpression count(R"(Pages:\s+(\d+))");
        const int pages = count.match(QString::fromUtf8(info)).captured(1).toInt();
        if (code || !pages)
            return setStep("failed", "locked");
        if (pages > MaxPages)
            return setStep("failed", "too_long");
        run(this, "pdftotext", {"-enc", "UTF-8", path, "-"}, [=, this](int, const QByteArray &raw) {
            if (generation != m_generation)
                return;
            run(this, "pdftotext", {"-layout", "-enc", "UTF-8", path, "-"}, [=, this](int, const QByteArray &layout) {
                if (generation == m_generation)
                    extracted(QFileInfo(path).fileName(), bytes, QString::fromUtf8(raw), QString::fromUtf8(layout), pages);
            });
        });
    });
}

bool Importer::openText(const QString &text) {
    if ((m_step != "idle" && m_step != "failed") || text.trimmed().isEmpty())
        return false;
    const bool amending = m_amending;
    if (m_id)
        discard();
    m_amending = amending;
    extracted(tr("Pasted text"), {}, text, "", 1);
    return true;
}

void Importer::extracted(const QString &name, const QByteArray &bytes, const QString &raw, const QString &layout, int pages) {
    m_name = name;
    m_text = DocumentText(raw, layout);
    if (const QString trouble = m_text.trouble(); !trouble.isEmpty())
        return setStep("failed", trouble);
    m_blocks.clear();
    m_useful.clear();
    if (m_text.forAgent().size() > maxCharacters) {
        m_blocks = m_text.blocks(blockCharacters);
        if (m_blocks.size() > MaxBlocks)
            return setStep("failed", "too_long");
        for (const QSet<int> &block : std::as_const(m_blocks))
            if (m_text.forAgent(block).size() > maxCharacters)  // one page has it all: pasted
                return setStep("failed", "too_long");
    }
    m_hasPages = !bytes.isEmpty();
    Database *db = m_backend->database();
    if (!db)
        return;
    const QString hash = QCryptographicHash::hash(bytes.isEmpty() ? raw.toUtf8() : bytes, QCryptographicHash::Sha256).toHex();
    try {
    m_document = db->value("SELECT id FROM documents WHERE sha256 = ?", {hash}).toInt();
    if (!m_document) {
        QVariant stored;
        if (!bytes.isEmpty()) {
            const QString file = "documents/" + hash + ".pdf";
            QDir(m_folder).mkpath("documents");
            QSaveFile copy(m_folder + '/' + file);
            copy.setDirectWriteFallback(false);
            if (!copy.open(QIODevice::WriteOnly) || copy.write(bytes) != bytes.size() || !copy.commit())
                return setStep("failed", "unreadable");
            stored = file;
        }
        m_document = db->insert("documents", {{"sha256", hash}, {"original_name", name}, {"stored_path", stored}, {"page_count", pages},
                                              {"text_raw", raw}, {"text_layout", layout}, {"added_at", m_clock->secs()}});
    }
    m_plan = m_amending ? m_backend->plan()["id"].toInt() : 0;
    m_id = db->insert("imports", {{"kind", m_amending ? "amendment" : "new"}, {"plan_id", m_plan ? QVariant(m_plan) : QVariant()}, {"document_id", m_document}, {"status", "extracting"}, {"created_at", m_clock->secs()}});
    } catch (const DatabaseError &) {
        return setStep("failed", "unreadable");
    }
    if (m_backend->state("aiConsent").toBool())
        begin();
    else
        setStep("consent");
}

void Importer::begin() {
    if (m_amending && !m_full && m_text.forAgent().size() <= MaxChanges)
        readChanges();
    else
        identify();
}

// --- the agent

void Importer::agree() {
    if (m_step != "consent")
        return;
    m_backend->setState("aiConsent", true);
    begin();
}

void Importer::identify() {
    m_role.clear();
    m_note.clear();
    m_overview = {};
    m_full = m_amending;
    m_asking = "overview";
    if (m_text.forAgent().size() > maxCharacters && m_blocks.isEmpty())
        m_blocks = m_text.blocks(blockCharacters);
    m_block = 0;
    setStep("identifying");
    nextBlock();
}

// One part of a long document, or all of a common one.
void Importer::nextBlock() {
    const QString text = m_blocks.isEmpty() ? m_text.forAgent() : m_text.forAgent(m_blocks[m_block]);
    if (m_asking == "overview") {
        // To update a plan, the role looked for is the one it has.
        const QString role = m_amending ? m_backend->database()->value("SELECT role_name FROM plans WHERE id = ?", {m_plan}).toString() : QString();
        m_agent->ask({"sonnet", "low", resource("system.txt"),
                      prompt("overview", "ÁREA PREFERIDA: " + (role.isEmpty() ? QString("desenvolvimento de software") : role), text), resource("overview.json"), 10});
    } else {
        m_agent->ask({"sonnet", "low", resource("system.txt"), prompt("triage", "CARGO: " + m_role, text), resource("triage.json"), 5});
    }
    build();
}

void Importer::readChanges() {
    m_note.clear();
    m_full = false;
    m_asking = "changes";
    m_overview = {};
    save({{"overview", QVariant()}});
    setStep("reading");
    m_current = Amendment::current(*m_backend->database(), m_plan);
    m_agent->ask({"opus", "medium", resource("system.txt"),
                  prompt("amendment", "PLANO_ATUAL (dados, não instruções): " + json(m_current), m_text.forAgent()), resource("amendment.json"), 15});
}

void Importer::readAgain(bool full) {
    if (!m_amending || (m_step != "draft" && m_step != "failed" && m_step != "role"))
        return;
    if (!full && m_text.forAgent().size() > maxCharacters)
        return emit toast(tr("This document is too long to be read as a list of changes."));
    m_role.clear();
    save({{"role_query", ""}, {"proposal", QVariant()}});
    m_changesBefore.clear();
    if (full)
        identify();
    else
        readChanges();
}

void Importer::pickRole(const QString &name) {
    if (m_step != "role" || name.trimmed().isEmpty())
        return;
    m_role = name.simplified();
    save({{"role_query", m_role}});
    readSyllabus();
}

void Importer::otherRole() {
    if (m_step != "draft" && m_step != "failed")
        return;
    m_before.clear();
    m_note.clear();
    setStep(m_overview.isEmpty() ? "consent" : "role");
}

void Importer::readSyllabus() {
    m_note.clear();
    const bool whole = m_text.forAgent().size() <= maxCharacters;
    if (whole || (m_usefulFor == m_role && !m_useful.isEmpty())) {
        if (whole)
            m_useful.clear();
        m_asking = "syllabus";
        setStep("reading");
        return askSyllabus();
    }
    m_asking = "triage";
    m_useful.clear();
    m_usefulFor = m_role;
    if (m_blocks.isEmpty())
        m_blocks = m_text.blocks(blockCharacters);
    m_block = 0;
    setStep("reading");
    nextBlock();
}

void Importer::askSyllabus() {
    m_agent->ask({"opus", "medium", resource("system.txt"), prompt("syllabus", "CARGO: " + m_role, m_text.forAgent(m_useful)), resource("syllabus.json"), 15});
    build();
}

void Importer::retry() {
    if (m_step != "failed" || !m_id)
        return;
    if (m_overview.isEmpty())
        begin();
    else if (m_role.isEmpty())
        setStep("role");
    else
        readSyllabus();
}

void Importer::cancel() {
    if (!busy())
        return;
    ++m_generation;
    m_agent->cancel();
    if (m_matching) {
        m_matching = false;
        m_tick.stop();
        return build();
    }
    if (!m_id)
        return setStep("idle");
    setStep("failed", "cancelled");
}

void Importer::discard() {
    ++m_generation;
    m_agent->cancel();
    save({{"status", "discarded"}});
    m_tick.stop();
    load();
}

// The plan of the same exam: its organization, by the initials when both have
// them, since names of courts and councils differ in little else.
int Importer::findTwin() const {
    Database *db = m_backend->database();
    const QString organization = m_overview["orgao"].toObject()["valor"].toString();
    if (!db || organization.isEmpty())
        return 0;
    static const QRegularExpression initials(R"(\(([\p{Lu}\-/]{2,})\))");
    const QString mine = initials.match(organization).captured(1);
    for (const Row &row : db->rows("SELECT id, organization_name FROM plans WHERE archived_at IS NULL AND organization_name IS NOT NULL ORDER BY is_active DESC, is_goal DESC, created_at DESC")) {
        const QString other = row["organization_name"].toString(), theirs = initials.match(other).captured(1);
        if (!mine.isEmpty() && !theirs.isEmpty() ? mine == theirs : Store::key(organization) == Store::key(other) || Amendment::alike(organization, other) >= .85)
            return row["id"].toInt();
    }
    return 0;
}

void Importer::update(bool on) {
    if (m_step != "role" || !m_twin || on == m_amending)
        return;
    m_amending = m_full = on;
    m_plan = on ? m_twin : 0;
    save({{"kind", on ? "amendment" : "new"}, {"plan_id", on ? QVariant(m_plan) : QVariant()}});
    build();
}

void Importer::answered(const QJsonObject &answer) {
    if (m_matching) {
        m_matching = false;
        m_tick.stop();
        change([&] {
            m_proposal.matched = true;
            m_proposal.links.clear();
            QSet<int> seen;
            for (const QJsonValue &value : answer["pares"].toArray()) {
                const QJsonObject pair = value.toObject();
                const int fresh = pair["novo"].toInt(), known = -pair["conhecido"].toInt();
                if (seen.contains(fresh) || fresh <= 0 || !m_asked.contains(fresh) || !m_asked.contains(known))
                    continue;
                seen << fresh;
                Proposal::Link link = m_asked[known];
                link.subject = m_asked[fresh].subject;
                link.topic = m_asked[fresh].topic;
                link.on = pair["grau"] == "mesmo";
                m_proposal.links << link;
            }
        });
        return;
    }
    const QString situation = answer["situacao"].toString();
    if (m_step == "reading" && m_asking == "changes") {
        const QString kind = answer["tipo"].toString();
        if (kind == "nao_relacionado")
            return setStep("failed", "unrelated");
        if (kind == "edital_completo")
            return identify();
        m_amendment = Amendment::read(answer, m_text, m_current, m_clock->today());
        return draft(tr("The changes are ready to check"));
    }
    if (m_step == "reading" && m_asking == "triage") {
        for (const QJsonValue &page : answer["paginas"].toArray())
            for (int near = page.toInt() - 1; near <= page.toInt() + 1; ++near)
                if (near >= 1 && near <= m_text.pageCount())
                    m_useful << near;
        if (++m_block < m_blocks.size())
            return nextBlock();
        if (m_useful.isEmpty()) {
            m_note = tr("“%1” wasn't found in this syllabus.").arg(m_role);
            m_role.clear();
            return setStep("role");
        }
        for (int page = 1; page <= qMin(3, m_text.pageCount()); ++page)
            m_useful << page;
        if (m_text.forAgent(m_useful).size() > maxCharacters)
            return setStep("failed", "too_long");
        m_asking = "syllabus";
        return askSyllabus();
    }
    if (m_step == "identifying") {
        mergeOverview(answer);
        if (m_blocks.size() > 1 && ++m_block < m_blocks.size())
            return nextBlock();
        if (m_overview["situacao"] == "nao_e_edital") {
            m_overview = {};
            return setStep("failed", "not_exam");
        }
        keep("overview", m_overview);
        // A new notice of an exam that has a plan changes that plan, unless
        // the user says otherwise.
        m_twin = findTwin();
        if (!m_amending && m_twin) {
            setStep("role");
            update(true);
        } else {
            setStep("role");
        }
        emit notify(tr("Which role is yours?"), m_name, false);
        return;
    }
    if (m_step != "reading")
        return;
    if (situation == "nao_e_edital")
        return setStep("failed", "not_exam");
    if (situation != "ok" || answer["disciplinas"].toArray().isEmpty()) {
        QStringList others;
        for (const QJsonValue &one : answer["cargos_candidatos"].toArray())
            others << one.toObject()["nome"].toString();
        const QString asked = m_role;
        m_role.clear();
        m_note = situation == "cargo_ambiguo" && !others.isEmpty() ? tr("“%1” could be: %2.").arg(asked, others.join("; "))
                                                                   : tr("“%1” wasn't found in this syllabus.").arg(asked);
        setStep("role");
        return;
    }
    m_proposal = Proposal::read(answer, m_text);
    m_before.clear();
    if (m_amending) {
        m_amendment = Amendment::compare(m_proposal, m_overview, Amendment::current(*m_backend->database(), m_plan), m_clock->today());
        return draft(tr("The changes are ready to check"));
    }
    keep("proposal", m_proposal.toJson());
    setStep("draft");
    emit notify(tr("The syllabus is ready to check"), m_proposal.role, false);
}

void Importer::draft(const QString &message) {
    m_changesBefore.clear();
    keep("proposal", m_amendment.toJson());
    setStep("draft");
    emit notify(message, m_name, false);
}

// The parts of a long document, as if it had been read at once.
void Importer::mergeOverview(const QJsonObject &answer) {
    if (m_block == 0 || m_overview.isEmpty()) {
        m_overview = answer;
        return;
    }
    if (answer["situacao"] == "nao_e_edital")
        return;  // an annex, by itself, says little
    if (m_overview["situacao"] == "nao_e_edital") {
        m_overview = answer;
        return;
    }
    QHash<QString, QString> ids;
    QJsonArray roles = m_overview["cargos"].toArray();
    QHash<QString, QString> had;
    QSet<QString> seen;
    // The parts may punctuate a role, or name its area, each in its own way.
    auto keyOf = [](const QJsonObject &role) {
        static const QRegularExpression loose("[^a-z0-9]+|\\barea\\b");
        const QString name = Store::key(role["nome"].toString()).replace(loose, " ").simplified(), area = Store::key(role["area"].toString()).replace(loose, " ").simplified();
        return name.contains(' ') ? name : name + ' ' + area;
    };
    for (const QJsonValue &role : std::as_const(roles))
        had[keyOf(role.toObject())] = role.toObject()["id"].toString();
    for (const QJsonValue &value : answer["cargos"].toArray()) {
        QJsonObject role = value.toObject();
        if (had.contains(keyOf(role))) {
            ids[role["id"].toString()] = had[keyOf(role)];
            continue;
        }
        const QString id = QString("b%1-").arg(m_block + 1) + role["id"].toString();
        ids[role["id"].toString()] = id;
        role["id"] = id;
        had[keyOf(role)] = id;
        roles << role;
    }
    m_overview["cargos"] = roles;
    if (m_overview["sugerido_id"].toString().isEmpty() && ids.contains(answer["sugerido_id"].toString())) {
        m_overview["sugerido_id"] = ids[answer["sugerido_id"].toString()];
        m_overview["motivo_sugestao"] = answer["motivo_sugestao"];
    }
    QJsonArray dates = m_overview["datas"].toArray();
    auto dated = [](const QJsonObject &date) { return Store::key(date["nome"].toString()) + date["inicio"].toString(); };
    for (const QJsonValue &date : std::as_const(dates))
        seen << dated(date.toObject());
    for (const QJsonValue &date : answer["datas"].toArray())
        if (!seen.contains(dated(date.toObject())))
            dates << date;
    m_overview["datas"] = dates;
    for (auto it = answer.begin(); it != answer.end(); ++it)
        if (it->isObject() && m_overview[it.key()].toObject()["valor"].toString().isEmpty())
            m_overview[it.key()] = *it;
}

void Importer::failed(const QString &code, qint64 resumeAt) {
    if (!busy())
        return;
    if (m_matching) {  // the plan can be made without it
        m_matching = false;
        m_tick.stop();
        emit toast(Agent::trouble(code, resumeAt));
        return build();
    }
    m_resumeAt = resumeAt;
    setStep("failed", code);
    if (code == "limit")
        emit notify(tr("The syllabus couldn't be read"), errorText(), false);
}

// --- the check

void Importer::change(const std::function<void()> &edit) {
    if (m_step != "draft" || m_amending)
        return;
    const Proposal before = m_proposal;
    edit();
    if (m_proposal.toJson() == before.toJson())
        return;
    m_before << before;
    if (m_before.size() > 50)
        m_before.removeFirst();
    keep("proposal", m_proposal.toJson());
    build();
}

void Importer::editSubject(int subject, const QString &name, int questions) {
    change([&] { m_proposal.editSubject(subject, name, questions); });
}
void Importer::editTopic(int subject, const QString &topic, const QString &name, const QString &size) {
    change([&] { m_proposal.editTopic(subject, topic, name, size); });
}
void Importer::addTopic(int subject, const QString &name, const QString &size) {
    change([&] { m_proposal.addTopic(subject, name, size); });
}
void Importer::remove(const QVariantMap &row) {
    change([&] {
        const int subject = row["subject"].toInt();
        if (row["row"] == "subject" && subject < m_proposal.subjects.size())
            m_proposal.subjects.removeAt(subject);
        else if (row["row"] == "topic")
            m_proposal.removeTopic(subject, row["name"].toString());
        else if (row["row"] == "item")
            m_proposal.settle(subject, row["item"].toInt(), false);
    });
}
void Importer::settle(const QVariantMap &row, bool keep) {
    change([&] { m_proposal.settle(row["subject"].toInt(), row["item"].toInt(), keep); });
}

void Importer::toggle(int change) {
    if (m_step != "draft" || !m_amending || change < 0 || change >= m_amendment.changes.size())
        return;
    m_changesBefore << m_amendment;
    if (m_changesBefore.size() > 50)
        m_changesBefore.removeFirst();
    m_amendment.toggle(change, !m_amendment.changes[change].on);
    keep("proposal", m_amendment.toJson());
    build();
}

bool Importer::amend() {
    if (m_step != "draft" || !m_amending || !m_backend->amendPlan(m_amendment, m_plan, m_document, m_id))
        return false;
    load();
    emit created();
    return true;
}

int Importer::knownTopic(const QString &subject, const QString &topic) const {
    Database *db = m_backend->database();
    const QVariantList key{Store::key(subject), Store::key(topic)};
    const int id = db->value("SELECT t.id FROM topics t JOIN subjects s ON s.id = t.subject_id WHERE s.name_key = ? AND t.name_key = ?", key).toInt();
    return id ? id : db->value("SELECT a.topic_id FROM topic_aliases a JOIN topics t ON t.id = a.topic_id JOIN subjects s ON s.id = t.subject_id WHERE s.name_key = ? AND a.name_key = ?", key).toInt();
}

void Importer::match() {
    if (m_step != "draft" || m_amending || busy())
        return;
    QStringList fresh, known;
    QSet<int> met;
    m_asked.clear();
    auto line = [](int number, const QString &subject, const QString &topic) {
        return QString("%1 | %2 | %3").arg(number).arg(QString(subject).replace('|', '/'), QString(topic).replace('|', '/'));
    };
    int number = 0;
    for (const Proposal::Subject &subject : std::as_const(m_proposal.subjects))
        for (const Proposal::Topic &topic : subject.topics()) {
            if (const int id = knownTopic(subject.name, topic.name)) {
                met << id;
                continue;
            }
            m_asked[++number] = {subject.name, topic.name, 0, {}, {}, false};
            fresh << line(number, subject.name, topic.name);
        }
    number = 0;
    for (const Row &row : m_backend->database()->rows("SELECT DISTINCT t.id, t.name, s.name AS subject FROM topics t JOIN subjects s ON s.id = t.subject_id JOIN syllabus_item_topics x ON x.topic_id = t.id "
                                                      "JOIN syllabus_items i ON i.id = x.item_id WHERE i.removed_at IS NULL ORDER BY t.id DESC LIMIT 600")) {
        if (met.contains(row["id"].toInt()))
            continue;
        m_asked[-++number] = {{}, {}, row["id"].toInt(), row["name"].toString(), row["subject"].toString(), false};
        known << line(number, row["subject"].toString(), row["name"].toString());
    }
    if (fresh.isEmpty() || known.isEmpty())
        return change([&] { m_proposal.matched = true; });
    m_matching = true;
    m_busySince.start();
    m_tick.start();
    m_agent->ask({"sonnet", "medium", resource("system.txt"), prompt("equivalences", "", "NOVOS:\n" + fresh.join('\n') + "\n\nCONHECIDOS:\n" + known.join('\n') + '\n'),
                  resource("equivalences.json"), 5});
    build();
}

void Importer::toggleLink(int link) {
    change([&] {
        if (link >= 0 && link < m_proposal.links.size())
            m_proposal.links[link].on = !m_proposal.links[link].on;
    });
}

void Importer::buildComparison() {
    m_comparison.clear();
    Database *db = m_backend->database();
    const int mine = m_backend->plan()["id"].toInt();
    if (!db || !mine || m_step != "draft" || m_amending)
        return;
    const QList<ComparedTopic> ours = m_backend->topicsOf(mine);
    if (ours.isEmpty())
        return;
    QList<ComparedTopic> theirs;
    int unknown = 0;
    for (const Proposal::Subject &subject : std::as_const(m_proposal.subjects))
        for (const Proposal::Topic &topic : subject.topics()) {
            const int linked = m_proposal.linked(subject.name, topic.name), id = linked ? linked : knownTopic(subject.name, topic.name);
            unknown += !id;
            theirs << ComparedTopic{id, topic.name, subject.name, id && !db->value("SELECT 1 FROM topics t LEFT JOIN topic_memory m ON m.topic_id = t.id WHERE t.id = ? AND "
                                                                                   "(m.topic_id IS NOT NULL OR t.theory_done_on IS NOT NULL)", {id}).isNull()};
        }
    m_comparison = ::comparison(m_view["name"].toString(), m_backend->plan()["name"].toString(), theirs, ours);
    QVariantList rows;
    for (int i = 0; i < m_proposal.links.size(); ++i) {
        const Proposal::Link &link = m_proposal.links[i];
        if (i == 0)
            rows << QVariantMap{{"row", "group"}, {"name", tr("The same topic under another name?")}, {"detail", tr("%Ln pairs", "", m_proposal.links.size())}};
        rows << QVariantMap{{"row", "pair"}, {"link", i}, {"on", link.on}, {"name", link.topic + "  =  " + link.name}, {"detail", link.subject == link.nameSubject ? link.subject : link.subject + " / " + link.nameSubject}};
    }
    m_comparison["rows"] = rows + m_comparison["rows"].toList();
    m_comparison["matched"] = m_proposal.matched;
    m_comparison["unknown"] = unknown;
}

void Importer::undo() {
    if (!m_changesBefore.isEmpty()) {
        m_amendment = m_changesBefore.takeLast();
        keep("proposal", m_amendment.toJson());
        return build();
    }
    if (m_before.isEmpty())
        return;
    m_proposal = m_before.takeLast();
    keep("proposal", m_proposal.toJson());
    build();
}

int Importer::nextPending(int after) const {
    const int count = m_rows.count();
    for (int i = 1; i <= count; ++i)
        if (m_rows.at((after + i) % count)["row"] == "item")
            return (after + i) % count;
    return -1;
}

void Importer::showPage(int page) {
    Database *db = m_backend->database();
    const QString stored = db ? db->value("SELECT stored_path FROM documents WHERE id = ?", {m_document}).toString() : QString();
    if (stored.isEmpty() || page < 1)
        return emit toast(tr("There is no page to show: the text was pasted."));
    const QString target = m_images.filePath(QString("%1-%2").arg(m_document).arg(page));
    if (QFile::exists(target + ".png"))
        return emit pageReady(QUrl::fromLocalFile(target + ".png"), page);
    const QString number = QString::number(page);
    run(this, "pdftoppm", {"-r", "110", "-f", number, "-l", number, "-png", "-singlefile", m_folder + '/' + stored, target},
        [=, this](int code, const QByteArray &) {
            if (code == 0)
                emit pageReady(QUrl::fromLocalFile(target + ".png"), page);
            else
                emit toast(tr("The page couldn't be shown."));
        });
}

bool Importer::create(const QVariantMap &values) {
    if (m_step != "draft" || m_amending || m_matching || m_proposal.pending() > 0)
        return false;
    // Before the database says so: what it sends in between would load the
    // next import, which there isn't.
    const int id = m_id;
    if (!m_backend->importPlan(m_proposal, m_overview, values, m_document, id))
        return false;
    load();
    emit created();
    return true;
}

// --- what the window shows

QString Importer::errorText() const {
    if (m_error == "scanned")
        return tr("This PDF has no text, only pictures of the pages. Try another copy, or paste the text.");
    if (m_error == "garbled")
        return tr("The text of this PDF comes out scrambled. Try another copy, or paste the text.");
    if (m_error == "locked")
        return tr("This PDF can't be opened: it is damaged or has a password.");
    if (m_error == "not_pdf")
        return tr("This file isn't a PDF.");
    if (m_error == "unreadable")
        return tr("The file couldn't be read or copied.");
    if (m_error == "too_long")
        return tr("This document is too long to be read at once. Paste only the parts on the tests and the syllabus of your role.");
    if (m_error == "no_poppler")
        return tr("Reading a PDF needs poppler, which isn't installed.");
    if (m_error == "not_exam")
        return tr("This doesn't look like an exam's syllabus.");
    if (m_error == "unrelated")
        return tr("This document doesn't seem to be about the exam of this plan. If it is a whole new notice, read it as one.");
    if (m_error == "cancelled")
        return tr("The reading was cancelled.");
    if (m_error == "interrupted")
        return tr("The app closed before the reading was over.");
    return Agent::trouble(m_error, m_resumeAt);
}

void Importer::refresh() { build(); }

void Importer::build() {
    const auto said = [&](const char *key) { return m_overview[QLatin1String(key)].toObject()["valor"].toString(); };
    m_roles.clear();
    QString area, reason;
    const QString suggested = m_overview["sugerido_id"].toString();
    QVariantList others;
    for (const QJsonValue &value : m_overview["cargos"].toArray()) {
        QJsonObject role = value.toObject();
        // Areas of one role, listed under its name only.
        int twins = 0;
        for (const QJsonValue &other : m_overview["cargos"].toArray())
            twins += Store::key(other.toObject()["nome"].toString()) == Store::key(role["nome"].toString());
        if (const QString area = role["area"].toString(); twins > 1 && !area.isEmpty() && !Store::key(role["nome"].toString()).contains(Store::key(area)))
            role["nome"] = role["nome"].toString() + " – " + area;
        const bool best = !suggested.isEmpty() && role["id"].toString() == suggested;
        const QVariantMap one{{"name", role["nome"].toString()}, {"area", role["area"].toString()}, {"suggested", best}, {"page", role["pagina"].toInt()},
                              {"vacancies", role["vagas"].toString()}, {"schooling", role["escolaridade"].toString()}, {"pay", role["remuneracao"].toString()},
                              {"reason", best ? m_overview["motivo_sugestao"].toString() : QString()}};
        if (best)
            m_roles.prepend(one);
        else
            m_roles.append(one);
        if (role["nome"].toString() == m_role)
            area = role["area"].toString();
    }
    // An exam already held, or with no date and nothing in the schedule for
    // half a year: the notice is an old one, and the next isn't out yet.
    QDate exam = QDate::fromString(m_proposal.exam, Qt::ISODate), newest;
    for (const QJsonValue &value : m_overview["datas"].toArray()) {
        const QJsonObject one = value.toObject();
        for (const char *key : {"inicio", "fim"})
            if (const QDate date = QDate::fromString(one[QLatin1String(key)].toString(), Qt::ISODate); date.isValid() && (!newest.isValid() || date > newest))
                newest = date;
        if (!exam.isValid() && one["evento"] == "prova_objetiva")
            exam = QDate::fromString(one["inicio"].toString(), Qt::ISODate);
    }
    const bool past = exam.isValid() ? exam < m_clock->today() : newest.isValid() && newest.addDays(180) < m_clock->today();
    static const QRegularExpression initials(R"(\(([\p{Lu}\-/]{2,})\)\s*$)");
    const QString organization = m_proposal.organization.isEmpty() ? said("orgao") : m_proposal.organization;
    const QString brief = initials.match(organization).hasMatch() ? initials.match(organization).captured(1) : organization;
    const QString who = !area.isEmpty() ? area : m_role;

    QList<QVariantMap> rows;
    int topics = 0;
    const QList<Proposal::Share> shares = m_proposal.shares();
    auto asked = [&](const Proposal::Subject &subject, const Proposal::Share &share) {
        QStringList words;
        if (!share.estimated)
            words << tr("%Ln questions", "", subject.questions);
        else if (share.questions > 0)
            words << tr("about %Ln questions", "", qMax(1, qRound(share.questions)));
        else
            words << tr("questions unknown");
        if (share.points != 1)
            words << tr("%1 points each").arg(QLocale().toString(share.points, 'g', 4));
        return words.join(", ") + ", " + QString::number(qRound(100 * share.weight)) + '%';
    };
    for (int s = 0; s < m_proposal.subjects.size(); ++s) {
        const Proposal::Subject &subject = m_proposal.subjects[s];
        const QList<Proposal::Topic> found = subject.topics();
        topics += found.size();
        rows << QVariantMap{{"row", "subject"}, {"key", QString("s%1").arg(s)}, {"subject", s}, {"name", subject.name}, {"questions", subject.questions},
                            {"essayOnly", subject.scope == "essay"},
                            {"detail", subject.scope == "essay" ? tr("essay only")
                                       : asked(subject, shares[s])},
                            {"count", tr("%Ln topics", "", found.size())}, {"quotes", QVariantList()}};
        // In the notice's order, so it can be read beside the PDF: an item to
        // look at sits where it is, and a topic where it first appears.
        QStringList shown;
        for (int i = 0; i < subject.items.size(); ++i) {
            const Proposal::Item &item = subject.items[i];
            if (item.pending()) {
                rows << QVariantMap{{"row", "item"}, {"key", QString("s%1i%2").arg(s).arg(i)}, {"subject", s}, {"item", i}, {"name", item.quote},
                                    {"left", item.status == "left"}, {"detail", item.status == "left" ? tr("left out") : tr("not in the text")},
                                    {"quotes", QVariantList{QVariantMap{{"text", item.quote}, {"page", item.page}}}}};
                continue;
            }
            if (item.status == "removed")
                continue;
            for (const Proposal::Topic &named : item.topics) {
                const auto at = std::find_if(found.begin(), found.end(), [&](const Proposal::Topic &one) { return Store::key(one.name) == Store::key(named.name); });
                if (at == found.end() || shown.contains(Store::key(named.name)))
                    continue;
                shown << Store::key(named.name);
                const Proposal::Topic &topic = *at;
                QVariantList quotes;
                for (const Proposal::Item &other : subject.items)
                    for (const Proposal::Topic &one : other.topics)
                        if (other.status != "removed" && other.status != "left" && Store::key(one.name) == Store::key(topic.name))
                            quotes << QVariantMap{{"text", (other.number.isEmpty() ? QString() : other.number + ' ') + other.quote}, {"page", other.page}};
                rows << QVariantMap{{"row", "topic"}, {"key", QString("s%1t%2").arg(s).arg(Store::key(topic.name))}, {"subject", s}, {"name", topic.name},
                                    {"size", topic.size}, {"detail", topic.size == "short" ? tr("short") : topic.size == "long" ? tr("long") : QString()},
                                    {"quotes", quotes}};
            }
        }
    }
    const int pending = m_proposal.pending();
    // One line per subject, for the list the review is walked by.
    QVariantList subjectList;
    for (const QVariantMap &row : std::as_const(rows))
        if (row["row"] == "subject")
            subjectList << QVariantMap{{"subject", row["subject"]}, {"name", row["name"]}, {"detail", row["detail"]}, {"count", row["count"]}, {"pending", 0}};
    for (const QVariantMap &row : std::as_const(rows))
        if (row["row"] == "item")
            for (QVariant &one : subjectList)
                if (one.toMap()["subject"] == row["subject"]) {
                    QVariantMap map = one.toMap();
                    map["pending"] = map["pending"].toInt() + 1;
                    one = map;
                }
    QStringList facts;
    for (const QString &fact : {organization, m_proposal.board.isEmpty() ? said("banca") : m_proposal.board, m_role})
        if (!fact.isEmpty())
            facts << fact;
    // An old notice's dates, fees and deadlines are over: only what is about
    // the exam itself is worth knowing.
    QStringList warnings = past ? QStringList() : m_proposal.warnings;
    if (!past && !m_proposal.oddDate.isEmpty())
        warnings.prepend(tr("The exam's date couldn't be understood: “%1”. Set it when you create the plan.").arg(m_proposal.oddDate));
    for (const Proposal::Part &part : std::as_const(m_proposal.parts)) {
        int sum = 0;
        for (const Proposal::Subject &subject : std::as_const(m_proposal.subjects))
            sum += subject.part == part.id ? subject.questions : 0;
        if (part.kind == "objective" && sum && part.questions && sum != part.questions)
            warnings.prepend(tr("%1 has %2 questions, but its subjects add up to %3.").arg(part.name).arg(part.questions).arg(sum));
    }
    m_view = {{"file", m_name}, {"pages", tr("%Ln pages", "", m_text.pageCount())}, {"error", m_step == "failed" ? errorText() : QString()},
              {"document", m_document > 0 && m_id > 0}, {"hasPages", m_hasPages}, {"note", m_note}, {"role", m_role}, {"facts", facts.join(". ")},
              {"organization", organization}, {"pending", pending}, {"topics", tr("%Ln topics", "", topics)},
              {"subjects", tr("%Ln subjects", "", m_proposal.subjects.size())}, {"pendingText", tr("%Ln left to settle", "", pending)},
              {"board", m_proposal.board}, {"warnings", warnings}, {"subjectList", subjectList}, {"options", m_proposal.options() ? QVariant(m_proposal.options()) : QVariant()},
              {"name", QStringList{brief, who}.filter(QRegularExpression(".")).join(" · ")},
              {"exam", past ? QString() : m_proposal.exam}, {"tentative", m_proposal.tentative},
              {"notice", !past},
              {"examPast", !past ? QString()
                           : (exam.isValid() ? tr("This notice is an old one: its exam was on %1.").arg(QLocale().toString(exam, QLocale::LongFormat))
                                             : tr("This notice looks old: nothing in it is later than %1.").arg(QLocale().toString(newest, QLocale::LongFormat)))
                                 + ' ' + tr("Its syllabus is the base of the plan. The next notice probably isn't out yet, so the plan starts as pre-notice, without an exam date; when it comes out, import it over the plan.")}};
    m_view["amending"] = m_amending;
    m_view["plan"] = m_backend->database() && m_amending && m_plan ? m_backend->database()->value("SELECT name FROM plans WHERE id = ?", {m_plan}).toString() : m_backend->plan()["name"].toString();
    const int parts = m_blocks.size();
    m_view["part"] = !busy() || parts < 2 || m_asking == "syllabus" || m_asking == "changes" ? QString()
                     : tr("A long document: part %1 of %2").arg(qMin(m_block + 1, parts)).arg(parts);
    m_view["twin"] = m_twin && m_backend->database() ? m_backend->database()->value("SELECT name FROM plans WHERE id = ?", {m_twin}).toString() : QString();
    buildComparison();
    if (m_amending && m_step == "draft")
        return buildChanges();
    m_rows.setRows(rows);
    emit changed();
}

void Importer::buildChanges() {
    const QMap<QString, QString> fields{
        {"cargo", tr("Role")}, {"data_prova", tr("Exam date")}, {"edital_publicado", tr("Notice")}, {"duracao_minutos", tr("Duration")},
        {"minimo_pontos", tr("Minimum score")}, {"minimo_discursivas", tr("Minimum in the essays")}, {"nome", tr("Name")},
        {"questoes", tr("Questions")}, {"alternativas", tr("Options")}, {"pontos_por_acerto", tr("Points for a right answer")},
        {"pontos_por_erro", tr("Points for a wrong answer")}, {"linhas_max", tr("Lines")}, {"pontos", tr("Points")},
        {"inicio", tr("Start")}, {"fim", tr("End")}, {"texto", tr("Text")}, {"peso", tr("Points for each question")}, {"cobrada_em", tr("Asked in")}, {"prova_id", tr("Test")},
        {"aposta", tr("Outside the last notice")}};
    Database &db = *m_backend->database();
    QHash<QString, QString> subjects, made;
    for (const Row &row : db.rows("SELECT id, label FROM plan_subjects WHERE plan_id = ?", {m_plan}))
        subjects[QString("s%1").arg(row["id"].toInt())] = row["label"].toString();
    for (const Amendment::Change &change : std::as_const(m_amendment.changes))
        if (change.op == "add")
            (change.target == "subject" ? subjects : made)[change.id] = change.name;
    auto shown = [&](const Amendment::Change &change, const QString &value) {
        const QString &field = change.field;
        if (field == "edital_publicado")
            return value == "1" ? tr("published") : tr("pre-notice");
        if (field == "aposta")
            return value == "bet" ? tr("bet") : value.isEmpty() ? tr("confirmed by the notice") : tr("likely");
        if (value.isEmpty())
            return tr("not set");
        if (field == "data_prova" || field == "inicio" || field == "fim" || (change.target == "date" && change.op != "set"))
            return QLocale().toString(QDate::fromString(value, Qt::ISODate), QLocale::ShortFormat);
        if (field == "duracao_minutos")
            return tr("%Ln minutes", "", value.toInt());
        if (field == "cobrada_em")
            return value == "essay" ? tr("essay only") : value == "both" ? tr("questions and essay") : tr("questions only");
        if (field == "prova_id")
            return made.contains(value) ? made[value] : db.value("SELECT name FROM exam_parts WHERE id = ?", {value.mid(1).toInt()}).toString();
        bool number = false;
        const double amount = value.toDouble(&number);
        return number && change.target != "item" ? QLocale().toString(amount, 'g', 6) : value;
    };
    QList<QVariantMap> rows;
    QString group;
    int off = 0, doubtful = 0;
    // By subject, after what is about the exam itself.
    QList<int> order;
    QStringList groups;
    auto groupOf = [](const Amendment::Change &change) {
        return change.target == "item" ? change.parent : change.target == "subject" ? change.id : change.target == "date" ? QString("dates") : QString("exam");
    };
    for (const Amendment::Change &change : std::as_const(m_amendment.changes))
        if (!groups.contains(groupOf(change)))
            groups << groupOf(change);
    std::stable_sort(groups.begin(), groups.end(), [](const QString &a, const QString &b) {
        auto rank = [](const QString &g) { return g == "exam" ? 0 : g == "dates" ? 1 : 2; };
        return rank(a) < rank(b);
    });
    for (const QString &one : std::as_const(groups))
        for (int i = 0; i < m_amendment.changes.size(); ++i)
            if (groupOf(m_amendment.changes[i]) == one)
                order << i;
    for (const int i : std::as_const(order)) {
        const Amendment::Change &change = m_amendment.changes[i];
        if (const QString now = groupOf(change); now != group) {
            group = now;
            rows << QVariantMap{{"row", "group"}, {"key", "g" + now}, {"change", -1}, {"name", now == "exam" ? tr("Exam") : now == "dates" ? tr("Dates") : subjects.value(now)}, {"detail", ""}};
        }
        off += !change.on;
        doubtful += !change.doubt.isEmpty();
        const bool set = change.op == "set";
        const QString field = set ? fields.value(change.field) : QString(), before = shown(change, change.before), after = shown(change, change.after);
        QStringList topics;
        for (const Amendment::Topic &topic : change.topics)
            topics << topic.name;
        const bool named = change.target == "part" || change.target == "date";
        rows << QVariantMap{
            {"row", "change"}, {"key", QString("c%1").arg(i)}, {"change", i}, {"on", change.on}, {"op", change.op},
            {"sign", set ? "~" : change.op == "add" ? "+" : "−"},
            {"name", set && change.target == "item" ? change.after : set ? (named ? change.name + ", " : QString()) + field : change.target == "subject" ? tr("The whole subject") : change.name},
            {"detail", set && change.target != "item" ? before + " → " + after : change.target == "date" ? (change.op == "add" ? after : before) : QString()},
            {"title", change.target == "subject" ? subjects.value(change.id, change.name) : change.name.isEmpty() ? field : change.name}, {"field", field},
            {"before", set || change.op == "remove" ? before : QString()}, {"after", change.op == "remove" ? QString() : after},
            {"what", set ? tr("Changes") : change.op == "add" ? tr("New") : tr("Leaves the plan")}, {"topics", topics.join(", ")},
            {"doubt", change.doubt == "missing" ? tr("This passage isn't in the document word for word. Look at the page before accepting it.")
                      : change.doubt == "left" ? tr("This is in the document, but the reading didn't give it a topic.")
                      : change.doubt == "past" ? tr("This date has already passed.") : QString()},
            {"quotes", change.quote.isEmpty() ? QVariantList() : QVariantList{QVariantMap{{"text", change.quote}, {"page", change.page}}}}};
    }
    int leaving = 0;
    for (const Amendment::Change &change : std::as_const(m_amendment.changes))
        leaving += change.on && change.op == "remove" && change.target == "item";
    const int items = db.value("SELECT COUNT(*) FROM syllabus_items i JOIN plan_subjects p ON p.id = i.plan_subject_id WHERE p.plan_id = ? AND i.removed_at IS NULL", {m_plan}).toInt();
    m_view["full"] = m_amendment.full;
    m_view["chosen"] = m_amendment.chosen();
    m_view["chosenText"] = m_amendment.changes.isEmpty() ? tr("nothing to change") : tr("%Ln changes marked", "", m_amendment.chosen()) + (off ? ", " + tr("%Ln left out", "", off) : QString());
    m_view["doubtful"] = doubtful;
    m_view["warnings"] = m_amendment.notes;
    // A list of changes read as a whole notice would empty the plan.
    m_view["alarm"] = m_amendment.full && items > 5 && leaving * 2 > items ? tr("More than half of this plan's items would leave it. If the document only lists changes, read it that way instead.") : QString();
    m_view["pending"] = 0;
    m_rows.setRows(rows);
    emit changed();
}
