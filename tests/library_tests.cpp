#include "demo.h"
#include "library.h"
#include "notebook.h"
#include "pdfpage.h"

#include <QPainter>
#include <QPdfWriter>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

namespace {
struct NoPicker : FilePicker {
    void openPdf() override {}
};
const QString Source = "A crase é a fusão da preposição a com o artigo feminino a. Não ocorre crase antes de verbo.";
} // namespace

class LibraryTests : public QObject {
    Q_OBJECT

    std::unique_ptr<QTemporaryDir> dir;
    std::unique_ptr<FixedClock> clock;
    std::unique_ptr<Backend> app;
    std::unique_ptr<ScriptedAgent> agent;
    std::unique_ptr<Library> shelf;
    NoPicker picker;
    Fetcher fetcher;

    QVariant value(const QString &sql) const { return app->database()->value(sql); }
    int count(const QString &sql) const { return value(sql).toInt(); }
    int topic(const QString &name) const { return count("SELECT id FROM topics WHERE name = '" + name + "'"); }
    QVariantMap block(const QString &id) const { return shelf->blocks()->at(shelf->blocks()->indexOf("block" + id)); }
    QString pdf(const QString &name, const QStringList &pages) {
        const QString path = dir->filePath(name);
        QPdfWriter writer(path);
        QPainter painter(&writer);
        for (int i = 0; i < pages.size(); ++i) {
            if (i)
                writer.newPage();
            painter.drawText(QRect(400, 400, 8000, 2000), Qt::TextWordWrap, pages[i]);
        }
        return path;
    }

private slots:
    void init() {
        dir = std::make_unique<QTemporaryDir>();
        clock = std::make_unique<FixedClock>(QDateTime(QDate(2026, 12, 21), QTime(19, 0)));
        app = std::make_unique<Backend>(dir->path(), clock.get());
        app->open();
        QVERIFY(app->createPlan("BACEN", 2, {}, {}) > 0);
        app->setVisiting(true);
        QVERIFY(app->paste("# Port\nCrase\nVerbo\n# Direito\nLei nº 8.112/1990\n# Redes\nDNS\nTCP\n", {}));
        app->setVisiting(false);
        agent = std::make_unique<ScriptedAgent>(QFINDTESTDATA("data/import"));
        shelf = std::make_unique<Library>(app.get(), agent.get(), &picker, &fetcher, dir->path());
    }
    void cleanup() {
        shelf.reset();
        agent.reset();
        app.reset();
    }

    void onlyOfficialSitesAreFetched() {
        for (const char *good : {"https://www.planalto.gov.br/ccivil_03/leis/l8112cons.htm", "https://planalto.gov.br/", "https://docs.python.org/3/", "https://kubernetes.io/docs/"})
            QVERIFY2(Fetcher::allowed(QUrl(good)), good);
        for (const char *bad : {"http://www.planalto.gov.br/", "https://planalto.gov.br.evil.com/", "https://evilgov.br/", "https://user@planalto.gov.br/", "https://planalto.gov.br:8443/", "file:///etc/passwd"})
            QVERIFY2(!Fetcher::allowed(QUrl(bad)), bad);
        QSignalSpy failed(&fetcher, &Fetcher::failed);
        fetcher.get(QUrl("https://example.com/"));
        QCOMPARE(failed.size(), 1);
    }

    void aPageBecomesItsTextInForce() {
        const QByteArray html = "<html><head><meta charset=iso-8859-1><script>x()</script></head><body><p>Art. 1\xba Vale.</p><p><strike>Art. 2 Revogado.</strike></p><p>Art. 3 Posi\xe7\xe3o.</p></body></html>";
        const QString text = Fetcher::textOf(html, "text/html");
        QVERIFY2(text.contains("Art. 1º Vale.") && text.contains("Posição"), qPrintable(text));
        QVERIFY(!text.contains("Revogado") && !text.contains("x()"));
        QCOMPARE(Fetcher::textOf("<p>Cargo p\xfa" "blico \x96 posse</p>", "text/html"), QString("Cargo público – posse"));  // no charset at all
        QCOMPARE(Fetcher::textOf("<p>Cargo público</p>", "text/html"), QString("Cargo público"));
    }

    void aLawNeedsItsText() {
        QVERIFY(Library::needsLaw("Lei nº 8.112/1990: provimento"));
        QVERIFY(Library::needsLaw("Código de Ética do Servidor Público"));
        QVERIFY(!Library::needsLaw("Leitura de gráficos"));
        QVERIFY(!Library::needsLaw("Código limpo e refatoração"));
        const int law = topic("Lei nº 8.112/1990");
        shelf->open(law);
        shelf->generate(law, true);
        QVERIFY(agent->asked.isEmpty());
        QVERIFY(!shelf->error().isEmpty());
        for (const QVariant &one : shelf->nextTopics())
            QVERIFY(one.toMap()["topic"].toInt() != law);
        shelf->findSources();
        QVERIFY(agent->asked.last().search);
        QTRY_COMPARE(shelf->busy(), QString());
        QCOMPARE(shelf->offers().size(), 2);  // https only
        QVERIFY(shelf->offers()[0].toMap()["allowed"].toBool());
        QVERIFY(!shelf->offers()[1].toMap()["allowed"].toBool());
        QVERIFY(shelf->addText("Lei", "Art. 1 Esta Lei institui o regime jurídico dos servidores."));
        shelf->generate(law, true);
        QVERIFY(!agent->asked.last().search);  // who writes never has the internet
        QVERIFY(agent->asked.last().prompt.contains("regime jurídico dos servidores"));
        QTRY_COMPARE(shelf->busy(), QString());
    }

    void theAppDecidesWhatHasASource() {
        const int crase = topic("Crase");
        shelf->open(crase);
        QVERIFY(shelf->addText("Gramática", Source));
        shelf->generate(crase, true);
        QTRY_VERIFY(shelf->current()["has"].toBool());
        QCOMPARE(shelf->blocks()->count(), 6);
        QCOMPARE(shelf->blocks()->at(0)["block"].toString(), QString("b1"));  // in the order of the sections
        QCOMPARE(block("b2")["state"].toString(), QString("fonte"));
        QCOMPARE(block("b3")["state"].toString(), QString("nao_verificado"));  // the quote was invented
        QCOMPARE(block("b4")["state"].toString(), QString("nao_verificado"));  // a year makes it a fact
        QCOMPARE(block("b9")["state"].toString(), QString());
        QVERIFY(!block("b2")["html"].toString().contains("<img"));
        QVERIFY(!block("b2")["text"].toString().contains("http"));
        QCOMPARE(shelf->current()["checked"].toString(), QString("1 of 3 passages with a source"));
        // Only what has a source, or claims nothing, feeds the cards.
        const QString plain = Library::plainMaterial(*app->database(), crase, 9999);
        QVERIFY(plain.contains("fusão") && !plain.contains("Nunca antes"));
        QCOMPARE(shelf->questionsToCards(), 1);
        QCOMPARE(shelf->questionsToCards(), 0);
    }

    void marksAndCorrections() {
        const int crase = topic("Crase");
        shelf->open(crase);
        shelf->addText("Gramática", Source);
        shelf->generate(crase, false);
        QTRY_VERIFY(shelf->current()["has"].toBool());
        const int id = shelf->mark("highlight", {{"block", "b3"}, {"quote", "antes de verbo"}}, {});
        QVERIFY(id);
        QVERIFY(block("b3")["html"].toString().contains("#ffd54a"));
        QVERIFY(!shelf->mark("highlight", {{"block", "b3"}, {"quote", " "}}, {}));
        QVERIFY(shelf->editMark(id, "lembrar"));
        QCOMPARE(shelf->marks()->at(0)["kind"].toString(), QString("note"));
        shelf->ask(QVariantMap{{"block", "b3"}, {"quote", "verbo"}}, "Por quê?");
        QTRY_COMPARE(shelf->busy(), QString());
        QCOMPARE(shelf->marks()->count(), 2);
        QVERIFY(shelf->marks()->at(1)["body"].toString().startsWith("Por quê?"));
        QVERIFY(shelf->marks()->at(1)["body"].toString().contains("Not verified"));
        shelf->report("b3", "falta algo");
        QTRY_COMPARE(shelf->busy(), QString());
        QCOMPARE(block("b3")["text"].toString(), QString("Não há crase antes de verbo."));
        QCOMPARE(block("b3")["state"].toString(), QString("fonte"));
        QVERIFY(shelf->editBlock("b4", "Corrigido <b>por mim</b>"));
        QCOMPARE(block("b4")["state"].toString(), QString("revisado"));
        QCOMPARE(block("b4")["text"].toString(), QString("Corrigido por mim"));
        // Written again, the marks stay, even those whose passage is gone.
        shelf->mark("note", {{"block", "sumiu"}, {"quote", "x"}}, "nota");
        shelf->generate(crase, false);
        QTRY_COMPARE(shelf->busy(), QString());
        QCOMPARE(shelf->marks()->count(), 4);
        QVERIFY(!shelf->marks()->at(3)["place"].toString().isEmpty());
        const QString path = shelf->exportPdf();
        QPdfDocument made;
        QCOMPARE(made.load(path), QPdfDocument::Error::None);
        QVERIFY(made.getAllText(0).text().contains("antes de verbo"));
        QVERIFY(shelf->removeMaterial(crase));
        QVERIFY(!shelf->has(crase));
        QCOMPARE(app->database()->rows("PRAGMA foreign_key_check").size(), 0);
    }

    void theNextOnesInARow() {
        const int expected = shelf->nextTopics().size();
        QCOMPARE(expected, 4);  // those of the queue, and not the law
        shelf->generateNext();
        QCOMPARE(shelf->waiting(), 3);
        QTRY_COMPARE(count("SELECT COUNT(*) FROM materials"), 4);
        QCOMPARE(shelf->nextTopics().size(), 0);
        shelf->removeMaterial(topic("DNS"));
        shelf->removeMaterial(topic("TCP"));
        agent->trouble = "limit";
        const int asked = agent->asked.size();
        shelf->generateNext();
        QTRY_VERIFY(!shelf->error().isEmpty());
        QCOMPARE(agent->asked.size(), asked + 1);  // it stops there
        QCOMPARE(shelf->waiting(), 0);
    }

    void aPdfOfOnesOwn() {
        const int dns = topic("DNS");
        shelf->open(dns);
        shelf->addFile(pdf("apostila.pdf", {"O DNS traduz nomes em enderecos IP.", "Registros A, AAAA e MX sao os mais cobrados em prova de concurso."}));
        QTRY_COMPARE(shelf->current()["sources"].toList().size(), 1);
        const int source = shelf->current()["sources"].toList()[0].toMap()["source"].toInt();
        QVERIFY(shelf->read(source));
        QCOMPARE(shelf->reading()["pages"].toInt(), 2);
        PdfPage page;
        page.setWidth(600);
        page.setDocument(shelf->pdf());
        page.setPage(1);
        QVERIFY(page.implicitHeight() > 600);
        page.select(0, 0, 600, page.implicitHeight());
        const QVariantMap found = page.selection();
        QVERIFY2(found["text"].toString().contains("Registros A"), qPrintable(found["text"].toString()));
        QVERIFY(found["text"].toString().trimmed().endsWith("concurso."));
        QVERIFY(shelf->mark("highlight", {{"page", 1}, {"quote", found["text"]}, {"start", found["start"]}, {"end", found["end"]}}, {}));
        QCOMPARE(shelf->marksOf(1).size(), 1);
        QCOMPARE(shelf->marksOf(0).size(), 0);
        shelf->ask(QVariantMap{{"page", 1}, {"quote", "MX"}, {"start", 1}, {"end", 2}}, "");
        QVERIFY(agent->asked.last().prompt.contains("mais cobrados"));
        QTRY_COMPARE(shelf->busy(), QString());
        QCOMPARE(shelf->marks()->count(), 2);
        shelf->keepPage(1);
        shelf->stopReading();
        QVERIFY(shelf->read(source));
        QCOMPARE(shelf->reading()["last"].toInt(), 1);
        shelf->stopReading();
        QVERIFY(shelf->removeSource(source));
        QCOMPARE(count("SELECT COUNT(*) FROM documents"), 1);  // the copy stays, for another topic
    }

    // By hand only: OMASTUDY_REAL=1.
    void theRealWriter() {
        if (!qEnvironmentVariableIsSet("OMASTUDY_REAL"))
            return;
        Agent claude;
        Fetcher net;
        Library real(app.get(), &claude, &picker, &net, dir->path());
        QSignalSpy failed(&net, &Fetcher::failed);
        QElapsedTimer tries;
        tries.start();
        net.get(QUrl("https://nao-existe-omastudy.gov.br/"));
        QTRY_COMPARE_WITH_TIMEOUT(failed.size(), 1, 110000);
        QVERIFY(tries.elapsed() >= 4000);  // twice more, two seconds apart
        if (qgetenv("OMASTUDY_REAL") == "net")
            return;
        const int law = topic("Lei nº 8.112/1990");
        real.open(law);
        real.findSources();
        QTRY_VERIFY_WITH_TIMEOUT(real.busy().isEmpty(), 300000);
        qInfo() << real.error();
        QVariantMap chosen;
        for (const QVariant &one : real.offers()) {
            qInfo().noquote() << one.toMap()["allowed"].toBool() << one.toMap()["url"].toString() << one.toMap()["title"].toString();
            if (chosen.isEmpty() && one.toMap()["allowed"].toBool())
                chosen = one.toMap();
        }
        QVERIFY(!chosen.isEmpty());
        real.download(chosen["url"].toString(), chosen["title"].toString());
        QTRY_VERIFY_WITH_TIMEOUT(real.busy().isEmpty(), 110000);
        qInfo() << real.error() << real.current()["sources"] << value("SELECT length(text_raw) FROM documents ORDER BY id DESC LIMIT 1");
        QVERIFY(real.error().isEmpty());
        QElapsedTimer time;
        time.start();
        real.generate(law, false);
        QTRY_VERIFY_WITH_TIMEOUT(real.busy().isEmpty(), 800000);
        qInfo() << real.error() << time.elapsed() / 1000 << "s" << real.current()["checked"].toString() << real.current()["gaps"];
        for (const QVariantMap &one : real.blocks()->rows())
            qInfo().noquote() << one["section"].toString() << "|" << one["kind"].toString() << "|" << one["state"].toString() << "|" << one["text"].toString().left(220).replace('\n', " / ") << "|" << one["cited"].toList().size() << (one["cited"].toList().isEmpty() ? QString() : one["cited"].toList()[0].toMap()["quote"].toString());
        QFile::copy(real.exportPdf(), qEnvironmentVariable("SHOTS") + "/material.pdf");
        QVERIFY(real.current()["has"].toBool());
    }
};

QTEST_MAIN(LibraryTests)
#include "library_tests.moc"
