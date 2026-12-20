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

constexpr int MaxCharacters = 400000, MaxPages = 1000;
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
    connect(m_agent, &Agent::failed, this, [this](const QString &code, qint64 resumeAt, const QString &) { failed(code, resumeAt); });
    connect(m_picker, &FilePicker::selected, this, &Importer::openFile);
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
        if (!row["proposal"].isNull())
            m_proposal = Proposal::fromJson(object(row["proposal"]));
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

void Importer::choose() { m_picker->openPdf(); }

void Importer::openFile(const QString &path) {
    if (m_step != "idle" && m_step != "failed")
        return;
    if (m_id)
        discard();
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
    if (m_id)
        discard();
    extracted(tr("Pasted text"), {}, text, "", 1);
    return true;
}

void Importer::extracted(const QString &name, const QByteArray &bytes, const QString &raw, const QString &layout, int pages) {
    m_name = name;
    m_text = DocumentText(raw, layout);
    if (const QString trouble = m_text.trouble(); !trouble.isEmpty())
        return setStep("failed", trouble);
    if (m_text.forAgent().size() > MaxCharacters)
        return setStep("failed", "too_long");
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
    m_id = db->insert("imports", {{"kind", "new"}, {"document_id", m_document}, {"status", "extracting"}, {"created_at", m_clock->secs()}});
    } catch (const DatabaseError &) {
        return setStep("failed", "unreadable");
    }
    if (m_backend->state("aiConsent").toBool())
        identify();
    else
        setStep("consent");
}

// --- the agent

void Importer::agree() {
    if (m_step != "consent")
        return;
    m_backend->setState("aiConsent", true);
    identify();
}

void Importer::identify() {
    m_role.clear();
    m_note.clear();
    setStep("identifying");
    m_agent->ask({"sonnet", "low", resource("system.txt"),
                  prompt("overview", "ÁREA PREFERIDA: desenvolvimento de software", m_text.forAgent()), resource("overview.json"), 5});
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
    setStep("reading");
    m_agent->ask({"opus", "medium", resource("system.txt"), prompt("syllabus", "CARGO: " + m_role, m_text.forAgent()), resource("syllabus.json"), 15});
}

void Importer::retry() {
    if (m_step != "failed" || !m_id)
        return;
    if (m_overview.isEmpty())
        identify();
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

void Importer::answered(const QJsonObject &answer) {
    const QString situation = answer["situacao"].toString();
    if (situation == "nao_e_edital")
        return setStep("failed", "not_exam");
    if (m_step == "identifying") {
        m_overview = answer;
        keep("overview", answer);
        setStep("role");
        emit notify(tr("Which role is yours?"), m_name, false);
        return;
    }
    if (m_step != "reading")
        return;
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
    keep("proposal", m_proposal.toJson());
    setStep("draft");
    emit notify(tr("The syllabus is ready to check"), m_proposal.role, false);
}

void Importer::failed(const QString &code, qint64 resumeAt) {
    if (!busy())
        return;
    m_resumeAt = resumeAt;
    setStep("failed", code);
    if (code == "limit")
        emit notify(tr("The syllabus couldn't be read"), errorText(), false);
}

// --- the check

void Importer::change(const std::function<void()> &edit) {
    if (m_step != "draft")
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

void Importer::undo() {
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
    if (m_step != "draft" || m_proposal.pending() > 0)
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
    if (m_error == "limit") {
        const QString when = m_resumeAt ? QLocale().toString(QDateTime::fromSecsSinceEpoch(m_resumeAt), "ddd, HH:mm") : QString();
        return when.isEmpty() ? tr("Your Claude plan reached its limit. Try again later.") : tr("Your Claude plan reached its limit. Try again after %1.").arg(when);
    }
    if (m_error == "missing")
        return tr("Claude Code isn't installed. It is what reads the syllabus, with your own plan.");
    if (m_error == "login")
        return tr("Claude Code isn't signed in. Run “claude auth login” in a terminal, then try again.");
    if (m_error == "api_key")
        return tr("Claude Code is using an API key, which would be charged for. Sign in with your Claude plan: “claude auth login”.");
    if (m_error == "outdated")
        return tr("This version of Claude Code doesn't work with Omastudy. Update both and try again.");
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
    if (m_error == "cancelled")
        return tr("The reading was cancelled.");
    if (m_error == "interrupted")
        return tr("The app closed before the reading was over.");
    if (m_error == "timeout")
        return tr("Claude took too long to answer.");
    if (m_error == "network")
        return tr("Claude couldn't be reached. Check the connection and try again.");
    return tr("Claude's answer couldn't be used. Trying again usually works.");
}

void Importer::refresh() { build(); }

void Importer::build() {
    const auto said = [&](const char *key) { return m_overview[QLatin1String(key)].toObject()["valor"].toString(); };
    m_roles.clear();
    QString area, reason;
    const QString suggested = m_overview["sugerido_id"].toString();
    QVariantList others;
    for (const QJsonValue &value : m_overview["cargos"].toArray()) {
        const QJsonObject role = value.toObject();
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
    double total = 0;
    int topics = 0;
    auto weight = [&](const Proposal::Subject &subject) {
        double right = 1;
        for (const Proposal::Part &part : m_proposal.parts)
            if (part.id == subject.part)
                right = part.right;
        return subject.scope == "essay" ? 0 : subject.questions * right;
    };
    for (const Proposal::Subject &subject : std::as_const(m_proposal.subjects))
        total += weight(subject);
    for (int s = 0; s < m_proposal.subjects.size(); ++s) {
        const Proposal::Subject &subject = m_proposal.subjects[s];
        const QList<Proposal::Topic> found = subject.topics();
        topics += found.size();
        rows << QVariantMap{{"row", "subject"}, {"key", QString("s%1").arg(s)}, {"subject", s}, {"name", subject.name}, {"questions", subject.questions},
                            {"essayOnly", subject.scope == "essay"},
                            {"detail", subject.scope == "essay" ? tr("essay only")
                                       : subject.questions ? tr("%Ln questions", "", subject.questions) + ", " + QString::number(qRound(100 * weight(subject) / qMax(1., total))) + '%'
                                                           : tr("questions unknown")},
                            {"count", tr("%Ln topics", "", found.size())}, {"quotes", QVariantList()}};
        for (int i = 0; i < subject.items.size(); ++i) {
            const Proposal::Item &item = subject.items[i];
            if (item.pending())
                rows << QVariantMap{{"row", "item"}, {"key", QString("s%1i%2").arg(s).arg(i)}, {"subject", s}, {"item", i}, {"name", item.quote},
                                    {"left", item.status == "left"}, {"detail", item.status == "left" ? tr("left out") : tr("not in the text")},
                                    {"quotes", QVariantList{QVariantMap{{"text", item.quote}, {"page", item.page}}}}};
        }
        for (const Proposal::Topic &topic : found) {
            QVariantList quotes;
            for (const Proposal::Item &item : subject.items)
                for (const Proposal::Topic &one : item.topics)
                    if (item.status != "removed" && item.status != "left" && Store::key(one.name) == Store::key(topic.name))
                        quotes << QVariantMap{{"text", (item.number.isEmpty() ? QString() : item.number + ' ') + item.quote}, {"page", item.page}};
            rows << QVariantMap{{"row", "topic"}, {"key", QString("s%1t%2").arg(s).arg(Store::key(topic.name))}, {"subject", s}, {"name", topic.name},
                                {"size", topic.size}, {"detail", topic.size == "short" ? tr("short") : topic.size == "long" ? tr("long") : QString()},
                                {"quotes", quotes}};
        }
    }
    const int pending = m_proposal.pending();
    QStringList facts;
    for (const QString &fact : {organization, m_proposal.board.isEmpty() ? said("banca") : m_proposal.board, m_role})
        if (!fact.isEmpty())
            facts << fact;
    QStringList warnings = m_proposal.warnings;
    if (!m_proposal.oddDate.isEmpty())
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
              {"warnings", warnings}, {"options", m_proposal.options() ? QVariant(m_proposal.options()) : QVariant()},
              {"name", QStringList{brief, who}.filter(QRegularExpression(".")).join(" · ")},
              {"exam", past ? QString() : m_proposal.exam}, {"tentative", m_proposal.tentative},
              {"notice", !past},
              {"examPast", !past ? QString()
                           : (exam.isValid() ? tr("This notice is an old one: its exam was on %1.").arg(QLocale().toString(exam, QLocale::LongFormat))
                                             : tr("This notice looks old: nothing in it is later than %1.").arg(QLocale().toString(newest, QLocale::LongFormat)))
                                 + ' ' + tr("The next one probably isn't out, so the plan starts as pre-notice, without a date.")}};
    m_rows.setRows(rows);
    emit changed();
}
