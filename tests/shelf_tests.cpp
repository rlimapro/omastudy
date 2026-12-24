#include "shelf.h"
#include "filepicker.h"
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

class Picker : public FilePicker {
public:
    QString folder;
    void openPdf() override {}
    void openFolder(const QString &) override { QTimer::singleShot(0, this, [this] { emit folderSelected(folder); }); }
};

class ShelfTests : public QObject {
    Q_OBJECT

    std::unique_ptr<QTemporaryDir> dir, root;
    std::unique_ptr<FixedClock> clock;
    std::unique_ptr<Backend> app;
    std::unique_ptr<Canned> one, two;
    std::unique_ptr<Picker> picker;
    std::unique_ptr<Shelf> shelf;
    QList<QPair<QString, int>> opened;

    Database *db() const { return app->database(); }
    int count(const QString &sql) const { return db()->value(sql).toInt(); }
    int topic(const QString &name) const { return db()->value("SELECT id FROM topics WHERE name = ?", {name}).toInt(); }
    int subject(const QString &label) const { return db()->value("SELECT id FROM plan_subjects WHERE label = ?", {label}).toInt(); }
    bool check() {
        shelf->check();
        return QTest::qWaitFor([&] { return shelf->busy().isEmpty(); }, 30000);
    }
    // Each file teaches the topics its name or headings say.
    QJsonObject answer(const Agent::Request &request) {
        const QString p = request.prompt;
        QMap<QString, int> topics;
        for (const QString &line : p.split('\n'))
            if (line.startsWith("A"))
                topics.insert(line.mid(line.indexOf(". ") + 2).section(" (disciplina", 0, 0), line.mid(1).section('.', 0, 0).toInt());
        QJsonArray files;
        int file = 0;
        QJsonArray picks;
        auto close = [&] {
            if (file)
                files << QJsonObject{{"numero", file}, {"assuntos", picks}};
            picks = {};
        };
        for (const QString &line : p.split('\n')) {
            if (line.startsWith("F")) {
                close();
                file = line.mid(1).section('.', 0, 0).toInt();
            }
            if (!file)
                continue;
            for (auto it = topics.cbegin(); it != topics.cend(); ++it)
                if (line.contains(it.key(), Qt::CaseInsensitive)) {
                    bool there = false;
                    for (const QJsonValue &v : std::as_const(picks))
                        there |= v["numero"].toInt() == it.value();
                    if (!there)
                        picks << QJsonObject{{"numero", it.value()}, {"cobertura", line.startsWith("F") ? "bem" : "parcial"}, {"pagina", 2}};
                }
        }
        close();
        return {{"arquivos", files}};
    }

private slots:
    void init() {
        dir = std::make_unique<QTemporaryDir>();
        root = std::make_unique<QTemporaryDir>();
        clock = std::make_unique<FixedClock>(QDateTime(QDate(2026, 12, 21), QTime(19, 0)));
        app = std::make_unique<Backend>(dir->path(), clock.get());
        app->open();
        QVERIFY(app->createPlan("BNB", 2, {}, {}) > 0);
        app->setVisiting(true);
        QVERIFY(app->paste("# Redes\nDNS\nTCP\nIPv6\n# Banco de Dados\nNormalização\nSQL\n", {}));
        app->setVisiting(false);
        one = std::make_unique<Canned>();
        two = std::make_unique<Canned>();
        for (Canned *agent : {one.get(), two.get()})
            agent->answer = [this](const Agent::Request &r) { return answer(r); };
        picker = std::make_unique<Picker>();
        shelf = std::make_unique<Shelf>(app.get(), QList<Agent *>{one.get(), two.get()}, picker.get(), clock.get());
        opened.clear();
        shelf->setOpener([this](const QString &file, int page) { opened << qMakePair(file, page); return true; });
    }
    void cleanup() {
        shelf.reset();
        one.reset();
        two.reset();
        app.reset();
    }

    // A folder for a subject comes from the desktop's dialog, and its PDFs are
    // listed at once, without reading them.
    void aFolderIsChosenForASubject() {
        const QString r = root->path();
        writePdf(r + "/Redes/Aula 01 - DNS.pdf", {body("DNS")});
        writePdf(r + "/Redes/sub/Aula 02 - TCP.pdf", {body("TCP")});
        picker->folder = r + "/Redes";
        shelf->chooseFolder(subject("Redes"));
        QVERIFY(QTest::qWaitFor([&] { return shelf->view()["files"].toInt() == 2; }, 5000));
        const QVariantMap redes = shelf->view()["subjects"].toList().first().toMap();
        QCOMPARE(redes["folder"].toString(), r + "/Redes");
        QCOMPARE(redes["unchecked"].toInt(), 2);
        QCOMPARE(shelf->coverageOf(topic("DNS")), QString("unknown"));
        // The other subject has no folder.
        QCOMPARE(shelf->coverageOf(topic("SQL")), QString("nofolder"));
        // Undo takes the folder back.
        app->undo();
        QTRY_COMPARE(shelf->view()["files"].toInt(), 0);
    }

    // Claude sees each file once; a file added later is the only one asked
    // about, and what it covers adds to what was found.
    void onlyNewFilesAreChecked() {
        const QString r = root->path();
        writePdf(r + "/Redes/Aula 01 - DNS.pdf", {{"Aula 01", "Sumário", "1. DNS ........ 2"}, body("DNS")});
        writePdf(r + "/Banco/Aula 01 - Normalização.pdf", {{"Aula 01", "Sumário", "1. Normalização ........ 2"}, body("Normalização")});
        QVERIFY(shelf->setFolder(subject("Redes"), r + "/Redes"));
        QVERIFY(shelf->setFolder(subject("Banco de Dados"), r + "/Banco"));
        QVERIFY(check());
        QCOMPARE(one->asked.size() + two->asked.size(), 2);  // one question for each subject, at once
        QCOMPARE(shelf->coverageOf(topic("DNS")), QString("good"));
        QCOMPARE(shelf->coverageOf(topic("Normalização")), QString("good"));
        QCOMPARE(shelf->coverageOf(topic("TCP")), QString("none"));
        // A question of Redes holds only Redes' topics.
        for (const Agent::Request &r : one->asked + two->asked)
            QVERIFY(!(r.prompt.contains("DNS") && r.prompt.contains("Normalização")));
        // Nothing new: nothing asked.
        const int before = one->asked.size() + two->asked.size();
        QVERIFY(check());
        QCOMPARE(one->asked.size() + two->asked.size(), before);
        // A new file: only it goes.
        writePdf(r + "/Redes/Aula 02 - TCP.pdf", {{"Aula 02", "Sumário", "1. TCP ........ 2"}, body("TCP")});
        shelf->rescan();
        QCOMPARE(shelf->coverageOf(topic("TCP")), QString("unknown"));
        QVERIFY(check());
        QCOMPARE(one->asked.size() + two->asked.size(), before + 1);
        bool alone = false;
        for (const Agent::Request &q : one->asked + two->asked)
            alone |= q.prompt.contains("TCP.pdf") && !q.prompt.contains("DNS.pdf");
        QVERIFY(alone);
        QCOMPARE(shelf->coverageOf(topic("TCP")), QString("good"));
        QCOMPARE(shelf->coverageOf(topic("DNS")), QString("good"));  // still there
        QCOMPARE(shelf->view()["unchecked"].toInt(), 0);
    }

    // The plan's own folder goes against every topic; a subject's folder inside
    // it keeps its files.
    void theWholePlanHasOneFolder() {
        const QString r = root->path();
        writePdf(r + "/Mix/SQL e Normalização.pdf", {{"SQL e Normalização", "Sumário", "1. SQL ........ 2"}, body("SQL")});
        writePdf(r + "/Mix/Redes/IPv6.pdf", {{"IPv6", "Sumário", "1. IPv6 ........ 2"}, body("IPv6")});
        QVERIFY(shelf->setFolder(0, r + "/Mix"));
        QVERIFY(shelf->setFolder(subject("Redes"), r + "/Mix/Redes"));
        QVERIFY(check());
        QCOMPARE(shelf->coverageOf(topic("SQL")), QString("good"));
        QCOMPARE(shelf->coverageOf(topic("IPv6")), QString("good"));
        QCOMPARE(shelf->view()["generalFiles"].toInt(), 1);
        bool together = false;
        for (const Agent::Request &q : one->asked + two->asked)
            together |= q.prompt.contains("disciplina: Redes") && q.prompt.contains("disciplina: Banco de Dados");
        QVERIFY(together);
    }

    // What the user links stays theirs; what they take off Claude never brings
    // back; and a PDF opens at the page that teaches.
    void theUserLinksByHand() {
        const QString r = root->path();
        writePdf(r + "/Redes/Aula 01 - DNS.pdf", {{"Aula 01", "Sumário", "1. DNS ........ 2"}, body("DNS")});
        writePdf(r + "/Redes/Livro.pdf", {body("Livro de redes")});
        QVERIFY(shelf->setFolder(subject("Redes"), r + "/Redes"));
        QVERIFY(check());
        const QVariantList dns = shelf->filesOf(topic("DNS"));
        QCOMPARE(dns.size(), 1);
        QVERIFY(shelf->open(dns.first().toMap()["id"].toInt()));
        QCOMPARE(opened.last().second, 2);
        // Taken off, then checked again after the file changes: it stays off.
        QVERIFY(shelf->unlink(dns.first().toMap()["id"].toInt()));
        QCOMPARE(shelf->coverageOf(topic("DNS")), QString("none"));
        // By hand: the book, for TCP.
        const QVariantList candidates = shelf->candidates(topic("TCP"));
        QCOMPARE(candidates.size(), 2);
        QVERIFY(shelf->link(topic("TCP"), r + "/Redes/Livro.pdf"));
        QCOMPARE(shelf->coverageOf(topic("TCP")), QString("linked"));
        QCOMPARE(shelf->candidates(topic("TCP")).size(), 1);
        QVERIFY(shelf->candidates(topic("TCP"), "livro").isEmpty());
        QCOMPARE(shelf->candidates(topic("TCP"), "aula").size(), 1);
        writePdf(r + "/Redes/Aula 01 - DNS.pdf", {{"Aula 01", "Sumário", "1. DNS ........ 2"}, body("DNS"), body("DNS de novo")});
        shelf->rescan();
        QVERIFY(check());
        QCOMPARE(shelf->coverageOf(topic("DNS")), QString("none"));
        QCOMPARE(shelf->coverageOf(topic("TCP")), QString("linked"));
    }

    // Claude's trouble keeps what was answered, and the rest waits.
    void aCheckThatFailsKeepsWhatItHas() {
        const QString r = root->path();
        writePdf(r + "/Redes/Aula 01 - DNS.pdf", {{"Aula 01", "Sumário", "1. DNS ........ 2"}, body("DNS")});
        QVERIFY(shelf->setFolder(subject("Redes"), r + "/Redes"));
        one->trouble = two->trouble = "limit";
        QVERIFY(check());
        QVERIFY(!shelf->problem().isEmpty());
        QCOMPARE(shelf->view()["unchecked"].toInt(), 1);
        one->trouble = two->trouble = QString();
        QVERIFY(check());
        QCOMPARE(shelf->coverageOf(topic("DNS")), QString("good"));
    }

    // The final notice brings a topic: the files already seen are asked only
    // about it, not read for everything again.
    void aNewTopicIsCheckedAlone() {
        const QString r = root->path();
        writePdf(r + "/Redes/Aula 01 - DNS.pdf", {{"Aula 01", "Sumário", "1. DNS ........ 2", "2. HTTP ........ 3"}, body("DNS"), body("HTTP")});
        QVERIFY(shelf->setFolder(subject("Redes"), r + "/Redes"));
        QVERIFY(check());
        const int before = one->asked.size() + two->asked.size();
        app->setVisiting(true);
        QVERIFY(app->addItem(subject("Redes"), "HTTP", "normal", false));
        app->setVisiting(false);
        shelf->refresh();
        QCOMPARE(shelf->view()["unchecked"].toInt(), 1);
        QCOMPARE(shelf->coverageOf(topic("HTTP")), QString("unknown"));
        QCOMPARE(shelf->coverageOf(topic("DNS")), QString("good"));
        QVERIFY(check());
        QCOMPARE(one->asked.size() + two->asked.size(), before + 1);
        const QString last = (one->asked + two->asked).last().prompt;
        QStringList asked;
        for (const QString &line : last.split('\n'))
            if (QRegularExpression("^A\\d+\\. ").match(line).hasMatch())
                asked << line;
        QCOMPARE(asked.size(), 1);
        QVERIFY2(asked.first().contains("HTTP"), qPrintable(asked.join('\n')));
        QCOMPARE(shelf->coverageOf(topic("HTTP")), QString("partial"));
        QCOMPARE(shelf->coverageOf(topic("DNS")), QString("good"));  // kept
        QCOMPARE(shelf->view()["unchecked"].toInt(), 0);
    }

    // A hundred PDFs in eight subjects: the estimate stays well under ten minutes.
    void aHundredPdfsAreQuick() {
        QVERIFY(Shelf::SecondsPerBatch * 8 / 3 < 600);
    }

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
};

QTEST_MAIN(ShelfTests)
#include "shelf_tests.moc"
