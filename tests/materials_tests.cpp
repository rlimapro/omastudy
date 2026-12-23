#include "library.h"
#include "outline.h"

#include <QDirIterator>
#include <QElapsedTimer>
#include <QJsonArray>
#include <QPainter>
#include <QPdfWriter>
#include <QProcess>
#include <QRegularExpression>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>
#include <QTimer>

namespace {

QStringList pages(const QString &file, bool layout, int last = 0) {
    QProcess p;
    QStringList args;
    if (layout)
        args << "-layout";
    if (last)
        args << "-l" << QString::number(last);
    p.start("pdftotext", args << file << "-");
    p.waitForFinished(120000);
    QStringList out = QString::fromUtf8(p.readAllStandardOutput()).split('\f');
    if (!out.isEmpty() && out.last().trimmed().isEmpty())
        out.removeLast();
    return out;
}

// A PDF with these pages of text, one line under the other.
void writePdf(const QString &path, const QList<QStringList> &pages) {
    QDir().mkpath(QFileInfo(path).path());
    QPdfWriter writer(path);
    writer.setResolution(72);
    QPainter painter(&writer);
    QFont font("DejaVu Sans");
    font.setPixelSize(11);
    painter.setFont(font);
    for (int p = 0; p < pages.size(); ++p) {
        if (p)
            writer.newPage();
        int y = 40;
        for (const QString &line : pages[p]) {
            painter.drawText(40, y, line);
            y += 16;
        }
    }
}

QStringList body(const QString &title, int lines = 30) {
    QStringList out{title};
    for (int i = 0; i < lines; ++i)
        out << QString("Texto de estudo sobre %1, linha %2, com palavras bastantes para ler.").arg(title.toLower()).arg(i);
    return out;
}

// Answers what it is asked by what the test says, at once.
class Canned : public Agent {
public:
    std::function<QJsonObject(const Request &)> answer;
    QList<Request> asked;
    QString trouble;
    void ask(const Request &request) override {
        asked << request;
        QTimer::singleShot(0, this, [this, request] {
            if (!trouble.isEmpty())
                return emit failed(trouble, 0, {});
            emit answered(answer(request));
        });
    }
    void cancel() override {}
};

// The numbers of the lines that start with a mark and say something.
QList<int> numbered(const QString &prompt, const QString &mark, const QString &wanted) {
    QList<int> out;
    for (const QString &line : prompt.split('\n'))
        if (line.startsWith(mark) && line.contains(wanted, Qt::CaseInsensitive))
            out << line.mid(mark.size()).section(':', 0, 0).toInt();
    return out;
}

} // namespace

class MaterialsTests : public QObject {
    Q_OBJECT

    std::unique_ptr<QTemporaryDir> dir, root;
    std::unique_ptr<FixedClock> clock;
    std::unique_ptr<Backend> app;
    std::unique_ptr<Canned> agent;
    std::unique_ptr<Library> library;
    QList<QPair<QString, int>> opened;

    Database *db() const { return app->database(); }
    int count(const QString &sql) const { return db()->value(sql).toInt(); }
    int topic(const QString &name) const { return db()->value("SELECT id FROM topics WHERE name = ?", {name}).toInt(); }
    bool finish() {
        library->start();
        return QTest::qWaitFor([&] { return library->busy().isEmpty() || library->busy() == "paused"; }, 20000);
    }
    // Two courses: the main one teaches DNS and TCP; the other has a review of
    // DNS, and a folder of law, out of this syllabus.
    void lay() {
        const QString r = root->path();
        writePdf(r + "/BACEN/Redes/Aula 01_Apostila.pdf",
                 {{"Aula 01 - Protocolos", "Sumário", "1. DNS ........................ 2", "2. TCP e UDP .................. 3", "3. Questões comentadas ......... 4"},
                  body("DNS"), body("TCP e UDP"), body("Questões comentadas")});
        writePdf(r + "/BACEN/Redes/Aula 01_Apostila_Grifada.pdf",
                 {{"Aula 01 - Protocolos", "Sumário", "1. DNS ........................ 2", "2. TCP e UDP .................. 3"}, body("DNS"), body("TCP e UDP")});
        writePdf(r + "/DATAPREV/Passo-Estrategico/Redes/Passo Estratégico - DNS.pdf", {body("Passo Estratégico - DNS em revisão"), body("DNS resumo")});
        writePdf(r + "/DATAPREV/Direito Civil/Aula 00.pdf", {body("Contratos"), body("Obrigações")});
        writePdf(r + "/BACEN/Discursivas/1. Estrutura do texto dissertativo.pdf", {body("Estrutura do texto dissertativo"), body("Coesão")});
        writePdf(r + "/BACEN/Discursivas/2. Rodada de Temas de TI.pdf", {body("Rodada de temas"), body("Tema de nuvem")});
        QFile video(r + "/BACEN/Redes/aula.mp4");
        QVERIFY(video.open(QIODevice::WriteOnly));
    }
    // Folders by what their line says; links by the topic and the part.
    QJsonObject answer(const Agent::Request &request) {
        const QString p = request.prompt;
        if (p.contains("TAREFA: material_folders")) {
            QJsonArray folders;
            for (const QString &line : p.split('\n'))
                if (line.startsWith("P")) {
                    const int n = line.mid(1).section(':', 0, 0).toInt();
                    const bool out = line.contains("Direito Civil") || line.contains("Discursivas");
                    const QJsonArray both = p.contains("\nD2:") && line.contains("Redes") ? QJsonArray{1, 2} : QJsonArray{1};
                    folders << QJsonObject{{"numero", n}, {"disciplinas", out ? QJsonArray{} : both}, {"discursiva", line.contains("Discursivas")}};
                }
            return {{"pastas", folders}};
        }
        QJsonArray topics;
        for (const char *name : {"DNS", "TCP", "Kubernetes"}) {
            QJsonArray picks;
            for (const int m : numbered(p, "M", name))
                picks << QJsonObject{{"numero", m}, {"parcial", false}};
            for (const int a : numbered(p, "A", name))
                topics << QJsonObject{{"numero", a}, {"materiais", picks}, {"duvida", QString(name) == "TCP"}};
        }
        return {{"assuntos", topics}};
    }

private slots:
    void init() {
        dir = std::make_unique<QTemporaryDir>();
        root = std::make_unique<QTemporaryDir>();
        clock = std::make_unique<FixedClock>(QDateTime(QDate(2026, 12, 21), QTime(19, 0)));
        app = std::make_unique<Backend>(dir->path(), clock.get());
        app->open();
        QVERIFY(app->createPlan("BACEN", 2, {}, {}) > 0);
        app->setVisiting(true);
        QVERIFY(app->paste("# Redes\nDNS\nTCP\nIPv6\n", {}));
        app->setVisiting(false);
        agent = std::make_unique<Canned>();
        agent->answer = [this](const Agent::Request &r) { return answer(r); };
        library = std::make_unique<Library>(app.get(), agent.get(), clock.get());
        opened.clear();
        library->setOpener([this](const QString &file, int page) { opened << qMakePair(file, page); return true; });
        library->setSettle(100);
        QVERIFY(library->setFolder(root->path()));
    }
    void cleanup() {
        library.reset();
        agent.reset();
        app.reset();
    }

    // What goes to Claude about a link: the words counted, the opening of
    // the part and the passages around the words, under their pages.
    void evidenceShowsWhereTheTopicIs() {
        QStringList pages{"Autenticação e Seus Mecanismos. Kerberos usa tickets.", QString("Texto longo. ").repeated(120) + "O SAML troca asserções em XML. Com SAML, o SSO federa identidades."};
        const outline::Evidence saml = outline::evidenceOf(pages, 80, "Single Sign-On (SSO) e SAML");
        QVERIFY2(saml.counts.contains("saml 2"), qPrintable(saml.counts.join(", ")));
        QVERIFY(saml.counts.contains("sso 1"));
        QVERIFY(saml.text.startsWith("[início, p. 80] Autenticação"));
        QVERIFY2(saml.text.contains("[p. 81] …") && saml.text.contains("O SAML troca"), qPrintable(saml.text));
        // A longer word may end it; a short one is never the start of another.
        QCOMPARE(outline::evidenceOf({"Os contêineres e o contêiner isolam processos."}, 1, "Contêiner").hits, 2);
        QCOMPARE(outline::evidenceOf({"A adm pública e o administrador."}, 1, "AD").hits, 0);
        // Another ending of a long word counts: the topic says "funções", the page "função".
        const outline::Evidence plural = outline::evidenceOf({"A função de distribuição acumulada F(x) de uma variável aleatória."}, 1, "Variáveis aleatórias e funções de distribuição");
        QVERIFY2(plural.counts.contains("funcoes 1") && plural.counts.contains("variaveis 1") && plural.counts.contains("aleatorias 1"), qPrintable(plural.counts.join(", ")));
        // Nothing found: a longer opening is what there is to judge by.
        const outline::Evidence none = outline::evidenceOf({QString("Contratos e obrigações. ").repeated(200)}, 5, "GraphQL");
        QCOMPARE(none.hits, 0);
        QVERIFY(none.text.size() > 2000 && none.text.size() < 2600);
    }

    // The links left to check go to Claude with what their pages say; each
    // verdict is kept, and Ctrl+Z puts them all back.
    void claudeChecksTheDoubtfulLinks() {
        lay();
        QVERIFY(finish());
        const int tcp = topic("TCP"), dns = topic("DNS");
        QVERIFY(count(QString("SELECT COUNT(*) FROM material_links WHERE doubt = 1 AND removed_at IS NULL AND topic_id = %1").arg(tcp)) > 0);
        db()->run("INSERT INTO material_links(topic_id, path, section, page_start, page_end, role, partial, doubt, origin) "
                  "VALUES(?, 'DATAPREV/Direito Civil/Aula 00.pdf', 'Contratos', 1, 1, 'study', 0, 1, 'agent')", {dns});
        const int wrong = db()->value("SELECT MAX(id) FROM material_links").toInt();
        library->refresh();
        QCOMPARE(library->view()["doubts"].toList().size(), 2);
        const int doubtful = count("SELECT COUNT(*) FROM material_links WHERE doubt = 1 AND removed_at IS NULL");
        agent->asked.clear();
        agent->answer = [](const Agent::Request &r) {
            QJsonArray out;
            int n = 0;
            for (const QString &line : r.prompt.split('\n'))
                if (line.startsWith("material: "))
                    out << QJsonObject{{"numero", ++n}, {"veredito", line.contains("Direito Civil") ? "nao_ensina" : "parcial"}};
            return QJsonObject{{"ligacoes", out}};
        };
        QSignalSpy toasts(library.get(), &Library::toast);
        library->check();
        QCOMPARE(library->busy(), QString("checking"));
        QVERIFY(QTest::qWaitFor([&] { return library->busy().isEmpty(); }, 20000));
        QCOMPARE(agent->asked.size(), 1);
        const QString prompt = agent->asked[0].prompt;
        QVERIFY(prompt.contains("TAREFA: material_check"));
        QVERIFY2(prompt.contains("palavras: tcp") && prompt.contains("[início, p. "), qPrintable(prompt.left(1500)));
        QVERIFY(prompt.contains("Texto de estudo sobre tcp e udp"));
        QCOMPARE(count("SELECT COUNT(*) FROM material_links WHERE doubt = 1 AND removed_at IS NULL"), 0);
        QVERIFY(!db()->value("SELECT removed_at FROM material_links WHERE id = ?", {wrong}).isNull());
        QCOMPARE(count(QString("SELECT COUNT(*) FROM material_links WHERE topic_id = %1 AND removed_at IS NULL AND partial = 1").arg(tcp)), doubtful - 1);
        QCOMPARE(library->view()["doubts"].toList().size(), 0);
        QVERIFY(!toasts.isEmpty() && toasts.last().at(0).toString().contains("1 taken off"));
        app->undo();
        library->refresh();
        QCOMPARE(count("SELECT COUNT(*) FROM material_links WHERE doubt = 1 AND removed_at IS NULL"), doubtful);
        QVERIFY(db()->value("SELECT removed_at FROM material_links WHERE id = ?", {wrong}).isNull());
    }

    // Claude out of reach: nothing changes, and the page says why.
    void aCheckClaudeCantAnswerChangesNothing() {
        lay();
        QVERIFY(finish());
        const int doubtful = count("SELECT COUNT(*) FROM material_links WHERE doubt = 1 AND removed_at IS NULL");
        QVERIFY(doubtful > 0);
        agent->trouble = "limit";
        library->check();
        QVERIFY(QTest::qWaitFor([&] { return library->busy().isEmpty(); }, 20000));
        QVERIFY(!library->problem().isEmpty());
        QCOMPARE(count("SELECT COUNT(*) FROM material_links WHERE doubt = 1 AND removed_at IS NULL"), doubtful);
        // And with nothing to check, it only says so.
        agent->trouble.clear();
        db()->run("UPDATE material_links SET doubt = 0");
        QSignalSpy toasts(library.get(), &Library::toast);
        library->check();
        QVERIFY(library->busy().isEmpty());
        QCOMPARE(toasts.size(), 1);
    }

    void aFolderOfNoUseIsSaid() {
        QVERIFY(finish());
        QCOMPARE(library->property("problem").toString().contains("empty"), true);
        QFile mp4(root->path() + "/aula.mp4");
        QVERIFY(mp4.open(QIODevice::WriteOnly));
        mp4.close();
        QVERIFY(finish());
        QVERIFY(library->problem().contains("PDF"));
        QVERIFY(library->setFolder(root->path() + "/nowhere"));
        QVERIFY(library->problem().contains("isn't there"));
        QVERIFY(finish());
        QVERIFY(library->problem().contains("isn't there"));
        // Only what has nothing to do with the syllabus.
        QVERIFY(library->setFolder(root->path()));
        writePdf(root->path() + "/DATAPREV/Direito Civil/Aula 00.pdf", {body("Contratos")});
        QVERIFY(finish());
        QVERIFY2(library->problem().contains("Nothing in"), qPrintable(library->problem()));
        QCOMPARE(count("SELECT COUNT(*) FROM material_links"), 0);
        // The agent's trouble pauses, and says so.
        agent->trouble = "limit";
        db()->run("DELETE FROM material_folders");
        QVERIFY(finish());
        QCOMPARE(library->busy(), QString("paused"));
        QVERIFY(!library->problem().isEmpty());
    }

    void theFolderIsReadAndLinked() {
        lay();
        QSignalSpy undo(app.get(), &Backend::changed);
        QVERIFY(finish());
        QCOMPARE(library->problem(), QString());
        // Files: the mp4 is left out, the marked copy goes with its book.
        QCOMPARE(count("SELECT COUNT(*) FROM material_files"), 6);
        QCOMPARE(db()->value("SELECT copy_of FROM material_files WHERE path LIKE '%Grifada%'").toString(), QString("BACEN/Redes/Aula 01_Apostila.pdf"));
        QCOMPARE(count("SELECT review FROM material_files WHERE path LIKE '%Passo%'"), 1);
        const Rows sections = db()->rows("SELECT s.title, s.page_start, s.kind FROM material_sections s JOIN material_files f ON f.id = s.file_id WHERE f.path = 'BACEN/Redes/Aula 01_Apostila.pdf' ORDER BY position");
        QCOMPARE(sections.size(), 3);
        QCOMPARE(sections[0]["title"].toString(), QString("DNS"));
        QCOMPARE(sections[0]["page_start"].toInt(), 2);
        QCOMPARE(sections[1]["page_start"].toInt(), 3);
        QCOMPARE(sections[2]["kind"].toString(), QString("questions"));
        // Questions aren't sent to be linked; the folder of law isn't either.
        const QString asked = agent->asked.last().prompt;
        QVERIFY(!asked.contains("Questões comentadas"));
        QVERIFY(!asked.contains("Contratos"));
        QCOMPARE(db()->value("SELECT subjects FROM material_folders WHERE folder = 'DATAPREV/Direito Civil'").toString(), QString("[]"));

        // DNS: the book to study, first; the other course's review after, marked.
        const QVariantList dns = library->linksOf(topic("DNS"));
        QCOMPARE(dns.size(), 2);
        QCOMPARE(dns[0].toMap()["section"].toString(), QString("DNS"));
        QCOMPARE(dns[0].toMap()["role"].toString(), QString("study"));
        QCOMPARE(dns[0].toMap()["complement"].toBool(), false);
        QCOMPARE(dns[0].toMap()["copies"].toString(), QString("grifada"));
        QCOMPARE(dns[1].toMap()["role"].toString(), QString("review"));
        QCOMPARE(dns[1].toMap()["complement"].toBool(), true);
        QCOMPARE(dns[1].toMap()["package"].toString(), QString("DATAPREV"));
        QCOMPARE(library->linksOf(topic("TCP")).constFirst().toMap()["doubt"].toBool(), true);

        const QVariantMap view = library->view();
        QCOMPARE(view["linked"].toInt(), 2);
        QCOMPARE(view["topics"].toInt(), 3);
        QCOMPARE(view["complemented"].toInt(), 1);
        QCOMPARE(view["gaps"].toList().size(), 1);
        QCOMPARE(view["gaps"].toList()[0].toMap()["name"].toString(), QString("IPv6"));
        QCOMPARE(view["doubts"].toList().size(), 1);
        QCOMPARE(view["main"].toString(), QString("BACEN"));
        QCOMPARE(view["unrelated"].toStringList(), QStringList{"DATAPREV/Direito Civil"});
        // The essays' material is the plan's, in its order, and opens whole.
        QCOMPARE(view["essays"].toInt(), 2);
        const QVariantList essay = library->essayFiles();
        QCOMPARE(essay.size(), 2);
        QCOMPARE(essay[0].toMap()["file_title"].toString(), QString("1. Estrutura do texto dissertativo"));
        QVERIFY(library->openFile(essay[1].toMap()["file"].toInt()));
        QVERIFY(opened.last().first.endsWith("Rodada de Temas de TI.pdf"));
        QCOMPARE(opened.last().second, 0);
        QVERIFY(!asked.contains("Estrutura do texto"));

        // Opened at the page; the main course is the user's to choose.
        QVERIFY(library->open(dns[0].toMap()["link"].toInt()));
        QCOMPARE(opened.last().second, 2);
        QVERIFY(opened.last().first.endsWith("BACEN/Redes/Aula 01_Apostila.pdf"));
        QVERIFY(library->setMain("DATAPREV"));
        QCOMPARE(library->linksOf(topic("DNS")).constFirst().toMap()["package"].toString(), QString("DATAPREV"));
        QCOMPARE(library->linksOf(topic("DNS")).constFirst().toMap()["complement"].toBool(), false);
    }

    // The real folder and the real Claude, on a copy of a database: by hand,
    // OMASTUDY_REAL_LINKING=<folder with omastudy.db> and OMASTUDY_REAL_MATERIALS=<root>.
    // It spends the plan, once. OUT=<file> gets every link, topic by topic.
    // By hand, on a copy of the real data: the terms are made, and the topics
    // with nothing are looked for again, by a Claude that finds nothing, so
    // that only the terms link. What would go to Claude is written to OUT.
    void theRealTerms() {
        const QString data = qEnvironmentVariable("OMASTUDY_REAL_TERMS"), materials = qEnvironmentVariable("OMASTUDY_REAL_MATERIALS");
        if (data.isEmpty() || materials.isEmpty())
            QSKIP("By hand only");
        SystemClock real;
        Backend backend(data, &real);
        backend.open();
        Canned nothing;
        nothing.answer = [](const Agent::Request &r) {
            QJsonArray topics;
            for (const QString &line : r.prompt.split('\n'))
                if (line.startsWith('A') && line.contains(':'))
                    topics << QJsonObject{{"numero", line.mid(1).section(':', 0, 0).toInt()}, {"materiais", QJsonArray{}}, {"duvida", false}};
            return QJsonObject{{"assuntos", topics}};
        };
        const int gaps = backend.database()->value("SELECT COUNT(*) FROM material_checks c WHERE NOT EXISTS (SELECT 1 FROM material_links l WHERE l.topic_id = c.topic_id AND l.removed_at IS NULL)").toInt();
        QElapsedTimer took;
        took.start();
        Library library(&backend, &nothing, &real);
        QVERIFY(library.setFolder(materials));
        QVERIFY(QTest::qWaitFor([&] { return !library.busy().isEmpty(); }, 5000));
        QVERIFY(QTest::qWaitFor([&] { return library.busy().isEmpty(); }, 600000));
        qInfo() << "took" << took.elapsed() / 1000 << "s; gaps before" << gaps << "; asks" << nothing.asked.size()
                << "; terms" << backend.database()->value("SELECT COUNT(*) FROM material_terms").toInt();
        QFile out(qEnvironmentVariable("OUT"));
        if (out.open(QIODevice::WriteOnly))
            for (const Agent::Request &r : std::as_const(nothing.asked))
                out.write(r.prompt.toUtf8() + "\n\n=====\n\n");
        for (const Row &row : backend.database()->rows("SELECT t.name, l.path, l.section, l.page_start FROM material_links l JOIN topics t ON t.id = l.topic_id WHERE l.doubt = 1 AND l.partial = 1 AND l.removed_at IS NULL ORDER BY t.name"))
            qInfo().noquote() << row["name"].toString() << "->" << row["path"].toString() << "·" << row["section"].toString() << "p." << row["page_start"].toInt();
    }
    // The real Claude checks the links left to check, on a copy of a real
    // database: what each became, with what was sent about it, to judge by
    // hand. OMASTUDY_REAL_CHECK=<folder with omastudy.db>, OUT=<file>.
    // What the rules say of real names: one per line in OMASTUDY_REAL_NAMES,
    // "file|name" or "section|title"; written to OUT as kind<TAB>line.
    void theRealNames() {
        const QString in = qEnvironmentVariable("OMASTUDY_REAL_NAMES");
        if (in.isEmpty())
            QSKIP("By hand only");
        QFile file(in), out(qEnvironmentVariable("OUT"));
        QVERIFY(file.open(QIODevice::ReadOnly | QIODevice::Text) && out.open(QIODevice::WriteOnly | QIODevice::Text));
        QTextStream text(&out);
        for (const QString &line : QString::fromUtf8(file.readAll()).split('\n', Qt::SkipEmptyParts)) {
            const QString what = line.section('|', 0, 0), name = line.section('|', 1);
            text << (what == "file" ? outline::kindOf(name) + "/" + outline::variantOf(name) : outline::kindOfSection(name)) << '\t' << line << '\n';
        }
    }

    void theRealCheck() {
        const QString data = qEnvironmentVariable("OMASTUDY_REAL_CHECK"), materials = qEnvironmentVariable("OMASTUDY_REAL_MATERIALS");
        if (data.isEmpty() || materials.isEmpty())
            QSKIP("By hand only");
        SystemClock real;
        Backend backend(data, &real);
        backend.open();
        struct Kept : Agent {
            QStringList prompts;
            void ask(const Request &request) override { prompts << request.prompt; Agent::ask(request); }
        } claude;
        Library library(&backend, &claude, &real);
        QVERIFY(library.setFolder(materials));
        QElapsedTimer took;
        took.start();
        if (!qEnvironmentVariableIsSet("NO_START")) {
            library.start();
            QVERIFY(QTest::qWaitFor([&] { return library.busy().isEmpty() || library.busy() == "paused"; }, 3600 * 1000));
            qInfo().noquote() << "read and linked in" << took.elapsed() / 1000 << "s; problem:" << library.problem();
        }
        Database *db = backend.database();
        // What there was before the check, to check again from it (NO_START).
        if (qEnvironmentVariableIsSet("SNAPSHOT"))
            db->run("VACUUM INTO ?", {qEnvironmentVariable("SNAPSHOT")});
        const Rows before = db->rows("SELECT l.id, t.name, l.path, l.section, l.page_start, l.page_end, l.partial FROM material_links l JOIN topics t ON t.id = l.topic_id "
                                     "WHERE l.doubt = 1 AND l.removed_at IS NULL ORDER BY t.name");
        qInfo() << "to check:" << before.size();
        claude.prompts.clear();
        took.restart();
        library.check();
        QVERIFY(QTest::qWaitFor([&] { return library.busy().isEmpty(); }, 3600 * 1000));
        qInfo().noquote() << "checked in" << took.elapsed() / 1000 << "s;" << claude.prompts.size() << "questions; problem:" << library.problem();
        QMap<QString, int> tally;
        QFile file(qEnvironmentVariable("OUT", data + "/check.txt"));
        QVERIFY(file.open(QIODevice::WriteOnly | QIODevice::Text));
        QTextStream text(&file);
        const QString sent = claude.prompts.join('\n');
        for (const Row &b : before) {
            const Row a = db->row("SELECT removed_at, doubt, partial FROM material_links WHERE id = ?", {b["id"]});
            const QString became = !a["removed_at"].isNull() ? "nao_ensina" : a["doubt"].toInt() ? "incerto" : a["partial"].toInt() && !b["partial"].toInt() ? "parcial" : "ensina";
            ++tally[became];
            text << "\n### " << became << " · " << b["name"].toString() << " · " << b["path"].toString() << " · " << b["section"].toString()
                 << " · p." << b["page_start"].toString() << "-" << b["page_end"].toString() << "\n";
        }
        text << "\n\n=== SENT ===\n" << sent;
        for (auto it = tally.cbegin(); it != tally.cend(); ++it)
            qInfo().noquote() << it.key() << it.value();
    }

    void theRealLinking() {
        const QString data = qEnvironmentVariable("OMASTUDY_REAL_LINKING"), materials = qEnvironmentVariable("OMASTUDY_REAL_MATERIALS");
        if (data.isEmpty() || materials.isEmpty())
            QSKIP("By hand only");
        SystemClock real;
        Backend backend(data, &real);
        backend.open();
        if (qEnvironmentVariableIsSet("PLAN"))
            QVERIFY(backend.activatePlan(qEnvironmentVariableIntValue("PLAN")));
        // The real Claude, counted: how many questions, and how long.
        struct Counted : Agent {
            int asks = 0;
            qint64 characters = 0;
            void ask(const Request &request) override { ++asks; characters += request.prompt.size() + request.system.size(); Agent::ask(request); }
        } claude;
        Library library(&backend, &claude, &real);
        QVERIFY(library.setFolder(materials));
        QElapsedTimer took;
        took.start();
        QString last;
        connect(&library, &Library::progressed, this, [&] {
            const QString now = QString("%1 %2/%3 %4").arg(library.busy()).arg(library.done()).arg(library.total()).arg(library.current());
            if (now.section(' ', 0, 1) != last.section(' ', 0, 1))
                qInfo().noquote() << QString::number(took.elapsed() / 1000) + "s" << now;
            last = now;
        });
        library.start();
        QVERIFY(QTest::qWaitFor([&] { return library.busy().isEmpty() || library.busy() == "paused"; }, 6 * 3600 * 1000));
        qInfo().noquote() << "took" << took.elapsed() / 1000 << "s; problem:" << library.problem() << "; asked" << claude.asks << "times," << claude.characters << "characters";
        const QVariantMap view = library.view();
        for (const char *key : {"files", "copies", "sections", "topics", "linked", "complemented", "main"})
            qInfo().noquote() << key << view[key].toString();
        for (const QVariant &s : view["subjects"].toList())
            qInfo().noquote() << s.toMap()["name"].toString() << s.toMap()["linked"].toInt() << "/" << s.toMap()["topics"].toInt() << "compl." << s.toMap()["complemented"].toInt();
        if (const QString out = qEnvironmentVariable("OUT"); !out.isEmpty()) {
            QFile file(out);
            QVERIFY(file.open(QIODevice::WriteOnly | QIODevice::Text));
            QTextStream text(&file);
            Database *db = backend.database();
            for (const Row &f : db->rows("SELECT folder, subjects FROM material_folders ORDER BY folder"))
                text << "PASTA " << f["folder"].toString() << " -> " << f["subjects"].toString() << "\n";
            for (const Row &t : db->rows("SELECT DISTINCT t.id, t.name, ps.label FROM topics t JOIN syllabus_item_topics st ON st.topic_id = t.id JOIN syllabus_items si ON si.id = st.item_id "
                                         "JOIN plan_subjects ps ON ps.id = si.plan_subject_id WHERE ps.plan_id = ? AND si.removed_at IS NULL ORDER BY ps.position, si.position", {backend.planId()})) {
                text << "\n## " << t["label"].toString() << " · " << t["name"].toString() << "\n";
                for (const QVariant &l : library.linksOf(t["id"].toInt())) {
                    const QVariantMap m = l.toMap();
                    text << "  - [" << m["roleName"].toString() << (m["complement"].toBool() ? ", complemento " + m["package"].toString() : QString())
                         << (m["partial"].toBool() ? ", parcial" : "") << (m["doubt"].toBool() ? ", DÚVIDA" : "") << "] " << m["path"].toString() << " · "
                         << m["section"].toString() << " · " << m["pages"].toString() << "\n";
                }
            }
        }
    }

    void theFolderIsFollowed() {
        lay();
        // Before the first reading, a new file waits for the user.
        writePdf(root->path() + "/BACEN/Redes/Aula 03_Apostila.pdf", {body("Rascunho")});
        QTest::qWait(400);
        QCOMPARE(count("SELECT COUNT(*) FROM material_files"), 0);
        QVERIFY(finish());
        const int asks = agent->asked.size();
        const int dns = library->linksOf(topic("DNS")).size();
        // A new file, in a new folder too: read and linked without a word.
        clock->advance(60);
        writePdf(root->path() + "/BACEN/Nuvem/Aula 02_Apostila.pdf", {{"Aula 02", "Sumário", "1. DNS reverso .............. 2"}, body("DNS reverso")});
        QTRY_VERIFY_WITH_TIMEOUT(library->linksOf(topic("DNS")).size() > dns, 20000);
        QTRY_VERIFY_WITH_TIMEOUT(library->busy().isEmpty(), 20000);
        QVERIFY(agent->asked.size() > asks);
        // A file taken away leaves the index; nothing new goes to Claude.
        const int after = agent->asked.size();
        QVERIFY(QFile::remove(root->path() + "/BACEN/Redes/Aula 03_Apostila.pdf"));
        QTRY_VERIFY_WITH_TIMEOUT(count("SELECT COUNT(*) FROM material_files WHERE path LIKE '%Aula 03%'") == 0, 20000);
        QTRY_VERIFY_WITH_TIMEOUT(library->busy().isEmpty(), 20000);
        QCOMPARE(agent->asked.size(), after);
    }

    // Before any plan the folder is read and followed; nothing goes to Claude
    // until there is a plan and the user links it.
    void thePdfsWaitForAPlan() {
        QTemporaryDir other;
        Backend bare(other.path(), clock.get());
        bare.open();
        Canned quiet;
        quiet.answer = [this](const Agent::Request &r) { return answer(r); };
        Library shelf(&bare, &quiet, clock.get());
        shelf.setSettle(100);
        QVERIFY(shelf.setFolder(root->path()));
        lay();
        auto files = [&] { return bare.database()->value("SELECT COUNT(*) FROM material_files").toInt(); };
        QCOMPARE(shelf.view()["checked"].toLongLong(), 0);
        // How long is left, once some files are read.
        int seen = -1;
        connect(&shelf, &Library::progressed, this, [&] { if (shelf.busy() == "reading" && shelf.done() > 0) seen = std::max(seen, shelf.left()); });
        shelf.start();
        QVERIFY(QTest::qWaitFor([&] { return shelf.busy().isEmpty(); }, 20000));
        QVERIFY2(shelf.problem().isEmpty(), qPrintable(shelf.problem()));
        QVERIFY(files() > 0);
        QCOMPARE(quiet.asked.size(), 0);
        QCOMPARE(shelf.view()["checked"].toLongLong(), clock->secs());
        QVERIFY(seen >= 0);
        QCOMPARE(shelf.left(), -1);
        // Followed with no plan: a new PDF is read on its own.
        clock->advance(60);
        const int before = files();
        writePdf(root->path() + "/BACEN/Redes/Aula 04_Apostila.pdf", {body("IPv6")});
        QTRY_VERIFY_WITH_TIMEOUT(files() == before + 1, 20000);
        QTRY_VERIFY_WITH_TIMEOUT(shelf.busy().isEmpty(), 20000);
        QCOMPARE(shelf.view()["checked"].toLongLong(), clock->secs());
        QCOMPARE(quiet.asked.size(), 0);
        // A plan with no syllabus yet: nothing to link, and nothing said.
        QVERIFY(bare.createPlan("BACEN", 2, {}, {}) > 0);
        clock->advance(60);
        writePdf(root->path() + "/BACEN/Redes/Aula 05_Apostila.pdf", {body("TCP")});
        QTRY_VERIFY_WITH_TIMEOUT(files() == before + 2, 20000);
        QTRY_VERIFY_WITH_TIMEOUT(shelf.busy().isEmpty(), 20000);
        QCOMPARE(quiet.asked.size(), 0);
        QVERIFY(shelf.problem().isEmpty());
        QVERIFY(!shelf.view()["offer"].toBool());
        // Its syllabus comes: linking is offered, never started alone.
        bare.setVisiting(true);
        QVERIFY(bare.paste("# Redes\nDNS\nTCP\n", {}));
        bare.setVisiting(false);
        QTRY_VERIFY(shelf.view()["offer"].toBool());
        QTest::qWait(200);
        QCOMPARE(quiet.asked.size(), 0);
        QVERIFY(!shelf.view()["looked"].toBool());
        // Not now: not offered again, and a new PDF is only read.
        shelf.notNow();
        QVERIFY(!shelf.view()["offer"].toBool());
        clock->advance(60);
        writePdf(root->path() + "/BACEN/Redes/Aula 06_Apostila.pdf", {body("DNS")});
        QTRY_VERIFY_WITH_TIMEOUT(files() == before + 3, 20000);
        QTRY_VERIFY_WITH_TIMEOUT(shelf.busy().isEmpty(), 20000);
        QCOMPARE(quiet.asked.size(), 0);
        QVERIFY(!shelf.view()["offer"].toBool());
        // Whenever the user likes.
        shelf.start();
        QVERIFY(QTest::qWaitFor([&] { return shelf.busy().isEmpty(); }, 20000));
        QVERIFY(quiet.asked.size() > 0);
        QVERIFY(shelf.view()["looked"].toBool());
        QVERIFY(!shelf.view()["offer"].toBool());
        QVERIFY(!shelf.linksOf(bare.database()->value("SELECT id FROM topics WHERE name = 'DNS'").toInt()).isEmpty());
    }
    void anUpdatedSyllabusIsLookedForAtOnce() {
        lay();
        QVERIFY(finish());
        const int asks = agent->asked.size();
        writePdf(root->path() + "/BACEN/Redes/Aula 02_Apostila.pdf", {{"Aula 02", "Sumário", "1. Kubernetes ................ 2"}, body("Kubernetes")});
        // The update brings a subject: the folders are asked again, and only
        // its topic goes to be linked, without a word from the user.
        app->setVisiting(true);
        QVERIFY(app->paste("# Nuvem\nKubernetes\n", {}));
        app->setVisiting(false);
        QTRY_VERIFY_WITH_TIMEOUT(library->busy().isEmpty() && agent->asked.size() > asks, 20000);
        QTRY_VERIFY_WITH_TIMEOUT(library->busy().isEmpty(), 20000);
        QVERIFY(agent->asked[asks].prompt.contains("TAREFA: material_folders"));
        const QVariantList kube = library->linksOf(topic("Kubernetes"));
        QCOMPARE(kube.size(), 1);
        QCOMPARE(kube[0].toMap()["section"].toString(), QString("Kubernetes"));
        // The old topics keep their links and weren't asked again.
        QCOMPARE(library->linksOf(topic("DNS")).size(), 2);
        for (int i = asks + 1; i < agent->asked.size(); ++i)
            QVERIFY(!agent->asked[i].prompt.contains("A1: DNS"));
    }

    // What a part teaches beyond its title: its terms and the headings of
    // its subparts, with their pages; the course's headers are not one.
    void termsSayWhatIsInside() {
        const QString header = "Prof. Fulano · Segurança · Aula 09";
        const QStringList plain{header + "\nAutenticação e Seus Mecanismos\n\nTexto que abre o capítulo.",
                                header + "\nKerberos usa tickets. O Kerberos é antigo.\n\nSAML - Security Assertion Markup Language\n\nO SAML troca asserções. SAML usa XML.\nSendo muito fácil\nde entender, o SAML é federado.",
                                header + "\nOAuth 2.0 delega acesso. OAuth não autentica.\n\nTIPOS DE TOKENS\n\nAnalista de TI (TCE GO)\n"};
        const QSet<QString> repeated = outline::repeatedLines(plain);
        QVERIFY(repeated.contains(header));
        const QList<outline::Term> terms = outline::termsOf(plain, 1, 3, repeated);
        QHash<QString, outline::Term> by;
        for (const outline::Term &t : terms)
            by[t.key] = t;
        QCOMPARE(by["saml"].page, 2);
        QCOMPARE(by["saml"].count, 4);
        QCOMPARE(by["saml"].text, QString("SAML"));
        QCOMPARE(by["oauth"].page, 3);
        QVERIFY(by.contains("#saml - security assertion markup language"));
        QVERIFY(by.contains("#tipos de tokens"));
        QVERIFY(!by.contains("#sendo muito fácil"));      // a sentence broken at its line
        QVERIFY(!by.contains("#analista de ti (tce go)"));  // the head of a question
        for (const outline::Term &t : terms)
            QVERIFY2(!t.text.contains("Fulano"), qPrintable(t.text));
        QCOMPARE(outline::keysOf("Single Sign-On (SSO) e SAML"), (QStringList{"sso", "saml", "single sign-on e saml"}));
        QCOMPARE(outline::keysOf("OAuth2 e OpenID Connect"), (QStringList{"oauth2", "openid", "oauth2 e openid connect"}));
        QCOMPARE(outline::keysOf("Infraestrutura como código (IaC)"), (QStringList{"iac", "infraestrutura como código"}));
        QCOMPARE(outline::keysOf("GraphQL"), QStringList{"graphql"});
    }

    // A plan linked before parts had terms: the files get them without being
    // new to anyone, and only the topics left with nothing are asked again,
    // with what is inside each part; what Claude still misses, the terms find.
    void aHeadingSpansWhatIsUnderIt() {
        using outline::Section;
        QList<Section> parts{{"Código de Ética", 3, 3, "theory"}, {"1.1 Código de Ética - Teoria", 3, 10, "theory"}, {"Conceitos Iniciais", 11, 11, "theory"},
                             {"Teoria", 11, 14, "theory"}, {"Siglas", 15, 15, "theory"}, {"Questões Comentadas", 16, 30, "questions"}};
        outline::spanHeadings(parts);
        QCOMPARE(parts[0].pageEnd, 15);  // the chapter: its theory, not the questions
        QCOMPARE(parts[2].pageEnd, 14);  // a heading in the middle: the part under it
        QCOMPARE(parts[4].pageEnd, 15);  // a short part alone stays short
        QCOMPARE(parts[5].pageEnd, 30);
    }

    void topicsWithNothingAreLookedForAgain() {
        lay();
        writePdf(root->path() + "/BACEN/Redes/Aula 09_Apostila.pdf",
                 {{"Aula 09 - Segurança", "Sumário", "1. Autenticação e Seus Mecanismos ........ 2"},
                  body("Autenticação e Seus Mecanismos"),
                  QStringList{"Kerberos usa tickets e o Kerberos é antigo.", "", "SAML - Security Assertion Markup Language", "", "O SAML troca asserções. SAML usa XML e o SAML federa."} + body("Federação"),
                  body("Infraestrutura como Código", 12),
                  body("Engenharia Reversa", 12)});
        app->setVisiting(true);
        QVERIFY(app->paste("# Redes\nSingle Sign-On (SSO) e SAML\nInfraestrutura como código (IaC)\nTécnicas de engenharia reversa para criação e atualização de modelos de dados\n", {}));
        app->setVisiting(false);
        QVERIFY(finish());
        // As it was before: no terms, and the topic with nothing looked for.
        const int saml = topic("Single Sign-On (SSO) e SAML");
        QVERIFY(saml);
        const int iac = topic("Infraestrutura como código (IaC)");
        QVERIFY(iac);
        db()->run("DELETE FROM material_links WHERE topic_id IN (?, ?)", {saml, iac});
        db()->run("DELETE FROM material_terms");
        db()->run("UPDATE material_files SET indexed = 0");
        db()->run("DELETE FROM app_state WHERE key LIKE 'materials_terms:%'");
        QVERIFY(count("SELECT COUNT(*) FROM material_checks WHERE topic_id = " + QString::number(saml)));
        const qint64 read = db()->value("SELECT MAX(read_at) FROM material_files").toLongLong();
        const int dns = library->linksOf(topic("DNS")).size();
        QVERIFY(dns > 0);
        const int asks = agent->asked.size();
        clock->advance(3600);
        Library again(app.get(), agent.get(), clock.get());
        again.setSettle(100);
        QVERIFY(again.setFolder(root->path()));
        QTRY_VERIFY_WITH_TIMEOUT(count("SELECT COUNT(*) FROM material_terms") > 0, 20000);
        QTRY_VERIFY_WITH_TIMEOUT(again.busy().isEmpty() && agent->asked.size() > asks, 20000);
        QTRY_VERIFY_WITH_TIMEOUT(again.busy().isEmpty(), 20000);
        QCOMPARE(db()->value("SELECT MAX(read_at) FROM material_files").toLongLong(), read);
        QCOMPARE(count("SELECT COUNT(*) FROM material_files WHERE indexed = 0 AND trouble IS NULL"), 0);
        // Only the topics with nothing went, with the terms of each part.
        QString sent;
        for (int i = asks; i < agent->asked.size(); ++i)
            sent += agent->asked[i].prompt;
        QVERIFY(sent.contains("Single Sign-On (SSO) e SAML"));
        QVERIFY(!sent.contains(": DNS\n") && !sent.contains("A1: DNS"));
        QVERIFY2(sent.contains("— dentro:") && sent.contains("SAML p.3"), qPrintable(sent.mid(sent.indexOf("ASSUNTOS"))));
        QCOMPARE(library->linksOf(topic("DNS")).size(), dns);
        // The canned Claude finds nothing for it: the terms do, to check, at the page.
        const QVariantList links = again.linksOf(saml);
        QCOMPARE(links.size(), 1);
        QCOMPARE(links[0].toMap()["section"].toString(), QString("Autenticação e Seus Mecanismos"));
        QCOMPARE(links[0].toMap()["doubt"].toBool(), true);
        QCOMPARE(db()->value("SELECT page_start FROM material_links WHERE topic_id = ?", {saml}).toInt(), 3);
        // A subheading with the topic's name is sure: nothing to check.
        const QVariantList iacLinks = again.linksOf(iac);
        QCOMPARE(iacLinks.size(), 1);
        QCOMPARE(iacLinks[0].toMap()["doubt"].toBool(), false);
        // The notice's long name holds the heading: "Engenharia Reversa" is it.
        const int reverse = topic("Técnicas de engenharia reversa para criação e atualização de modelos de dados");
        QVERIFY(reverse);
        QCOMPARE(again.linksOf(reverse).size(), 1);
        QCOMPARE(db()->value("SELECT page_start FROM material_links WHERE topic_id = ?", {reverse}).toInt(), 5);
        // Once: the next run asks nothing again.
        const int after = agent->asked.size();
        again.start();
        QVERIFY(QTest::qWaitFor([&] { return again.busy().isEmpty(); }, 20000));
        QCOMPARE(agent->asked.size(), after);
    }

    void theUserSetsTheLinksRight() {
        lay();
        QVERIFY(finish());
        const int dns = topic("DNS"), ipv6 = topic("IPv6");
        const int book = library->linksOf(dns).constFirst().toMap()["link"].toInt();
        // Removed, and undone.
        QVERIFY(library->unlink(book));
        QCOMPARE(library->linksOf(dns).size(), 1);
        app->undo();
        QCOMPARE(library->linksOf(dns).size(), 2);
        QVERIFY(library->unlink(book));
        // Linked by hand, found by part of a name without its accents.
        const QVariantList found = library->find("estrategico");
        QVERIFY(!found.isEmpty());
        QVERIFY(library->link(ipv6, found[0].toMap()["section"].toInt(), found[0].toMap()["file"].toInt(), "study"));
        QCOMPARE(library->linksOf(ipv6).size(), 1);
        QCOMPARE(library->linksOf(ipv6)[0].toMap()["mine"].toBool(), true);
        QVERIFY(library->setRole(library->linksOf(ipv6)[0].toMap()["link"].toInt(), "review"));
        QCOMPARE(library->linksOf(ipv6)[0].toMap()["role"].toString(), QString("review"));
        const int tcp = library->linksOf(topic("TCP"))[0].toMap()["link"].toInt();
        QVERIFY(library->confirm(tcp));
        QCOMPARE(library->linksOf(topic("TCP"))[0].toMap()["doubt"].toBool(), false);

        // Read again: nothing new is read or asked, and the removed stays out.
        const int asks = agent->asked.size();
        const qint64 read = db()->value("SELECT MAX(read_at) FROM material_files").toLongLong();
        clock->advance(3600);
        QVERIFY(finish());
        QCOMPARE(agent->asked.size(), asks);
        QCOMPARE(db()->value("SELECT MAX(read_at) FROM material_files").toLongLong(), read);
        QCOMPARE(library->linksOf(dns).size(), 1);
        // A new file: only it is read, and the topics are asked about it.
        writePdf(root->path() + "/BACEN/Redes/Aula 02_Apostila.pdf", {{"Aula 02", "Sumário", "1. DNS reverso .............. 2"}, body("DNS reverso")});
        QVERIFY(finish());
        QCOMPARE(agent->asked.size(), asks + 1);
        QCOMPARE(count("SELECT COUNT(*) FROM material_files WHERE read_at > " + QString::number(read)), 1);
        const QString prompt = agent->asked.last().prompt;
        QVERIFY(prompt.contains("DNS reverso"));
        QVERIFY(!prompt.contains("TCP e UDP"));
        QCOMPARE(library->linksOf(dns).size(), 2);
        // The removed book didn't come back with the new reading.
        for (const QVariant &one : library->linksOf(dns))
            QVERIFY(one.toMap()["section"].toString() != "DNS" || one.toMap()["path"].toString().contains("Aula 02"));
        // A file that leaves the folder is marked, and doesn't open.
        QVERIFY(QFile::remove(root->path() + "/DATAPREV/Passo-Estrategico/Redes/Passo Estratégico - DNS.pdf"));
        QVERIFY(finish());
        const QVariantMap gone = library->linksOf(ipv6)[0].toMap();
        QCOMPARE(gone["missing"].toBool(), true);
        QSignalSpy toast(library.get(), &Library::toast);
        QVERIFY(!library->open(gone["link"].toInt()));
        QCOMPARE(toast.size(), 1);
    }

    void namesSayWhatAFileIs() {
        QCOMPARE(outline::kindOf("Aula 05_Apostila_Grifada.pdf"), QString("book"));
        QCOMPARE(outline::variantOf("Aula 05_Apostila_Grifada.pdf"), QString("grifada"));
        QCOMPARE(outline::baseOf("Aula 05_Apostila_Simplificada.pdf"), QString("Aula 05_Apostila.pdf"));
        QCOMPARE(outline::kindOf("Aula 03_007_Slide.pdf"), QString("slides"));
        QCOMPARE(outline::kindOf("6. HTTP, SMTP, POP3 e IMAP.pdf"), QString("book"));
        QCOMPARE(outline::kindOf("8. Aula 07 - JavaScript. XML-HttpRequest.pdf"), QString("book"));
        // Words that hold another: none of these is a list of questions or a summary.
        QCOMPARE(outline::kindOf("18. Manutenção de Sistemas - Questões práticas de compreensão.pdf"), QString("book"));
        QCOMPARE(outline::kindOf("5. Microsserviços - orquestração de serviços e API gateway.pdf"), QString("book"));
        QCOMPARE(outline::kindOf("8. Mecanismos de Segurança - Resumo de Mensagem, Cifragem de Dados.pdf"), QString("book"));
        QCOMPARE(outline::kindOf("Simuladores de rede.pdf"), QString("other"));
        // And these are.
        QCOMPARE(outline::kindOf("Aula 03_Questões_Comentadas.pdf"), QString("questions"));
        QCOMPARE(outline::kindOf("17. DADM - Questionário de Revisão.pdf"), QString("questions"));
        QCOMPARE(outline::kindOf("10. [PE] Simulado Passo Estratégico.pdf"), QString("questions"));
        QCOMPARE(outline::kindOf("12. Questões Comentadas - FGV.pdf"), QString("questions"));
        QCOMPARE(outline::kindOf("Aula 01_001_Resumo.pdf"), QString("summary"));
        QCOMPARE(outline::kindOfSection("Mecanismos de Segurança: Resumo de Mensagem, Cifragem"), QString("theory"));
        QCOMPARE(outline::kindOfSection("Manutenção de Sistemas: Questões práticas de compreensão"), QString("theory"));
        QCOMPARE(outline::kindOfSection("Manutenção de Software - Questões Comentadas"), QString("questions"));
        QCOMPARE(outline::kindOfSection("Projeto de Interface - Resumo"), QString("summary"));
        QCOMPARE(outline::kindOf("Aula 07_002_Mapa Mental.pdf"), QString("map"));
        QCOMPARE(outline::titleOf("6. HTTP, SMTP, POP3 e IMAP.pdf", ""), QString("6. HTTP, SMTP, POP3 e IMAP"));
        QCOMPARE(outline::titleOf("Aula 09_013_Slide.pdf", "WEBSOCKET\nProf. Raphael Lacerda\n"), QString("WEBSOCKET · Prof. Raphael Lacerda"));
        QCOMPARE(outline::titleOf("Aula 03_001_Slide.pdf", "  @canetas.pretas\nDICAS E AGENDA!\nPROCESSOS\n"), QString("PROCESSOS"));
        // Contents with the page far to the right, and no dots.
        const QString contents = "  Aula 12\n                 PADRÕES GRASP\nSumário\nConteúdo\n   Introdução                                   4\n"
                                 "   Criador                                      7\n   Controlador                                  9\n";
        QStringList plain{"capa", "sumário", "x", "Introdução\ntexto", "x", "x", "Criador\ntexto", "x", "Controlador\ntexto", "x"};
        const auto parts = outline::read({"capa", contents}, plain);
        QCOMPARE(parts.size(), 3);
        QCOMPARE(parts[1].title, QString("Criador"));
        QCOMPARE(parts[1].page, 7);
        QCOMPARE(outline::chapterOf({"capa", contents}), QString("PADRÕES GRASP"));
    }

    // The real folder, read as the app reads it: OMASTUDY_REAL_MATERIALS=<folder>.
    void theRealFolder() {
        const QString root = qEnvironmentVariable("OMASTUDY_REAL_MATERIALS");
        if (root.isEmpty())
            return;
        const QString only = qEnvironmentVariable("ONLY");
        QFile log(qEnvironmentVariable("OUT", "/tmp/materials.txt"));
        QVERIFY(log.open(QIODevice::WriteOnly));
        QTextStream out(&log);
        int files = 0, sections = 0, found = 0, none = 0;
        QDirIterator it(root, {"*.pdf"}, QDir::Files, QDirIterator::Subdirectories);
        QStringList all;
        while (it.hasNext())
            all << it.next();
        all.sort();
        for (const QString &file : all) {
            const QString name = QFileInfo(file).fileName();
            if (!only.isEmpty() && !file.contains(QRegularExpression(only)))
                continue;
            if (outline::variantOf(name).size() || outline::kindOf(name) == "slides" || outline::kindOf(name) == "map")
                continue;
            const QStringList plain = pages(file, false);
            const QList<outline::Section> got = outline::read(pages(file, true, 6), plain);
            ++files;
            none += got.isEmpty();
            out << "## " << file.mid(root.size() + 1) << " [" << plain.size() << "p] " << outline::titleOf(name, plain.value(0)) << '\n';
            for (const outline::Section &s : got) {
                ++sections;
                found += s.page > 0;
                out << "   " << s.page << '-' << s.pageEnd << ' ' << s.kind.left(1) << ' ' << s.title << '\n';
            }
        }
        qInfo() << "files" << files << "without contents" << none << "sections" << sections << "placed" << found;
    }
};

QTEST_MAIN(MaterialsTests)
#include "materials_tests.moc"
