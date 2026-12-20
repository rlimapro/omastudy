#include "demo.h"
#include "importer.h"

#include <QFile>
#include <QJsonDocument>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

namespace {

QString data(const char *name) {
    QFile file(QFINDTESTDATA("data/import") + '/' + name);
    return file.open(QIODevice::ReadOnly) ? QString::fromUtf8(file.readAll()) : QString();
}

struct NoPicker : FilePicker {
    void openPdf() override {}
};

} // namespace

class ImporterTests : public QObject {
    Q_OBJECT

    std::unique_ptr<QTemporaryDir> dir;
    FixedClock clock{QDateTime(QDate(2027, 2, 1), QTime(19, 0))};
    std::unique_ptr<Backend> app;
    std::unique_ptr<ScriptedAgent> agent;
    std::unique_ptr<Importer> importer;
    NoPicker picker;

    void start() {
        importer.reset();
        app = std::make_unique<Backend>(dir->path(), &clock);
        app->open();
        agent = std::make_unique<ScriptedAgent>(QFINDTESTDATA("data/import"));
        importer = std::make_unique<Importer>(app.get(), agent.get(), &picker, dir->path(), &clock);
    }
    void toDraft() {
        QVERIFY(importer->openText(data("edital.txt")));
        importer->agree();
        QTRY_COMPARE(importer->step(), QString("role"));
        importer->pickRole("Analista de Sistemas");
        QTRY_COMPARE(importer->step(), QString("draft"));
    }
    int count(const QString &sql) { return app->database()->value(sql).toInt(); }

private slots:
    void init() {
        dir = std::make_unique<QTemporaryDir>();
        start();
    }
    void cleanup() {
        importer.reset();
        agent.reset();
        app.reset();
    }

    void quotesAreFoundAsTheyArePrinted() {
        const DocumentText text(data("edital.txt"), {});
        QCOMPARE(text.pageCount(), 2);
        QCOMPARE(text.trouble(), QString());
        // Broken by a hyphen and a line; in capitals; with other dashes.
        QCOMPARE(text.find("Emprego do sinal indicativo de crase.").pageStart, 1);
        QCOMPARE(text.find("Contabilidade (25)").pageStart, 2);
        QVERIFY(text.find("EDITAL Nº 1 – IEX").found());
        // One word more, one "not", one digit: not the same text.
        QVERIFY(!text.find("Licitações e contratos administrativos.").found());
        QVERIFY(!text.find("40 itens de certo e errado").found());
        QVERIFY(!text.find("0,60 ponto negativo").found());
        // The number at the foot of the page isn't part of a sentence.
        QCOMPARE(text.find("verbal e nominal. DIREITO").pageEnd, 2);
        QVERIFY(text.forAgent().contains("[[PÁGINA 2]]"));
        QCOMPARE(DocumentText("1\f2\f3", {}).trouble(), QString("scanned"));
    }

    void amountsAreReadFromWords() {
        QCOMPARE(*Proposal::amount("0,50 ponto negativo"), .5);
        QCOMPARE(*Proposal::amount("cinco alternativas"), 5.);
        QVERIFY(!Proposal::amount("conforme o quadro"));
        QCOMPARE(Proposal::minutesIn("3 horas e 30 minutos"), 210);
        QCOMPARE(Proposal::minutesIn("3h30"), 210);
        QCOMPARE(Proposal::minutesIn("4 horas"), 240);
    }

    void nothingIsSentBeforeTheUserAgrees() {
        QVERIFY(importer->openText(data("edital.txt")));
        QCOMPARE(importer->step(), QString("consent"));
        QVERIFY(agent->asked.isEmpty());
        importer->agree();
        QTRY_COMPARE(importer->step(), QString("role"));
        QCOMPARE(agent->asked.size(), 1);
        // The role that fits comes first, and waits for a yes.
        QCOMPARE(importer->roles().size(), 2);
        QCOMPARE(importer->roles().first().toMap()["name"].toString(), QString("Analista de Sistemas"));
        QVERIFY(importer->roles().first().toMap()["suggested"].toBool());
        QTest::qWait(20);
        QCOMPARE(agent->asked.size(), 1);
        importer->pickRole("Contador");
        QVERIFY(agent->asked.last().prompt.contains("CARGO: Contador"));
    }

    void theDraftTellsWhatIsWrong() {
        toDraft();
        // A quote that isn't in the document, what is there in its place, and
        // "3 Padrões de projeto", left out.
        QCOMPARE(importer->view()["pending"].toInt(), 3);
        QVERIFY(!importer->create({{"name", "IEX"}, {"options", 2}, {"start", "2027-02-01"}, {"exam", ""}}));
        QCOMPARE(importer->view()["options"].toInt(), 2);
        QCOMPARE(importer->view()["name"].toString(), QString("IEX · Tecnologia da Informação"));
        const QVariantMap missing = importer->rows()->at(importer->nextPending(-1));
        QCOMPARE(missing["name"].toString(), QString("Licitações e contratos administrativos."));
        const QVariantMap left = importer->rows()->at(importer->nextPending(importer->nextPending(importer->nextPending(-1))));
        QVERIFY2(left["name"].toString().contains("Padrões de projeto"), qPrintable(left["name"].toString()));
        QVERIFY(left["left"].toBool());
        importer->settle(left, true);
        importer->settle(missing, false);
        importer->settle(importer->rows()->at(importer->nextPending(-1)), true);
        QCOMPARE(importer->view()["pending"].toInt(), 0);
        importer->undo();
        QCOMPARE(importer->view()["pending"].toInt(), 1);
    }

    void theDraftBecomesAPlan() {
        toDraft();
        for (int at = importer->nextPending(-1); at >= 0; at = importer->nextPending(-1))
            importer->settle(importer->rows()->at(at), true);
        importer->editTopic(2, "Git", "Controle de versão com Git", "normal");
        importer->editTopic(0, "Crase", "Concordância verbal e nominal", "long");  // two become one
        importer->addTopic(2, "Arquitetura limpa", "normal");
        QSignalSpy created(importer.get(), &Importer::created);
        app->setVisiting(true);
        QVERIFY(importer->create({{"name", "IEX"}, {"options", 2}, {"start", "2027-02-01"}, {"exam", "2027-06-13"}}));
        app->setVisiting(false);
        QCOMPARE(created.size(), 1);
        QCOMPARE(importer->step(), QString("idle"));
        QCOMPARE(app->plan()["name"].toString(), QString("IEX"));
        QCOMPARE(app->subjectRows()->count(), 3);
        QCOMPARE(count("SELECT COUNT(*) FROM topics"), 2 + 3 + 6);
        QCOMPARE(count("SELECT question_count FROM plan_subjects ORDER BY position DESC LIMIT 1"), 25);
        QCOMPARE(app->database()->value("SELECT points_wrong FROM exam_parts").toDouble(), -.5);
        QCOMPARE(count("SELECT exam_minutes FROM plans"), 240);
        QCOMPARE(count("SELECT page_start FROM syllabus_items WHERE text LIKE 'Testes%'"), 2);
        QCOMPARE(count("SELECT COUNT(*) FROM plan_dates"), 1);
        QVERIFY(app->todayRows()->count() > 0);
        QCOMPARE(app->database()->rows("PRAGMA foreign_key_check").size(), 0);
        // Taking the plan back brings the draft back, as it was.
        app->undo();
        QVERIFY(!app->hasPlan());
        QCOMPARE(importer->step(), QString("draft"));
        QCOMPARE(importer->view()["pending"].toInt(), 0);
    }

    void anOldNoticeIsTold() {
        toDraft();
        QVERIFY(importer->view()["notice"].toBool());
        QCOMPARE(importer->view()["examPast"].toString(), QString());
        clock.advance(365 * 24 * 3600);
        importer->refresh();
        QVERIFY(!importer->view()["notice"].toBool());
        QVERIFY(!importer->view()["examPast"].toString().isEmpty());
        QCOMPARE(importer->view()["exam"].toString(), QString());
        clock.advance(-365 * 24 * 3600);
    }

    void leavingLosesNothing() {
        toDraft();
        importer->settle(importer->rows()->at(importer->nextPending(-1)), true);
        start();
        QCOMPARE(importer->step(), QString("draft"));
        QCOMPARE(importer->view()["pending"].toInt(), 2);
        importer->discard();
        QCOMPARE(importer->step(), QString("idle"));
        start();
        QCOMPARE(importer->step(), QString("idle"));
    }

    void aFailureCanBeTriedAgain() {
        agent->trouble = "limit";
        QVERIFY(importer->openText(data("edital.txt")));
        importer->agree();
        QTRY_COMPARE(importer->step(), QString("failed"));
        QVERIFY(!importer->view()["error"].toString().isEmpty());
        agent->trouble.clear();
        importer->retry();
        QTRY_COMPARE(importer->step(), QString("role"));
        importer->pickRole("Analista de Sistemas");
        QVERIFY(importer->busy());
        importer->cancel();
        QCOMPARE(importer->step(), QString("failed"));
        QTest::qWait(20);
        QCOMPARE(importer->step(), QString("failed"));
        importer->retry();
        QTRY_COMPARE(importer->step(), QString("draft"));
    }

    // Asks the real Claude, so only by hand: OMASTUDY_REAL=1. It spends a
    // little of the plan's limit.
    void theRealAgentAnswers() {
        if (!qEnvironmentVariableIsSet("OMASTUDY_REAL"))
            return;
        Agent claude;
        Importer real(app.get(), &claude, &picker, dir->path(), &clock);
        QVERIFY(real.openText(data("edital.txt")));
        real.agree();
        QTRY_VERIFY_WITH_TIMEOUT(!real.busy(), 300000);
        QVERIFY2(real.step() == "role", qPrintable(real.view()["error"].toString()));
        real.pickRole("Analista de Sistemas");
        QTRY_VERIFY_WITH_TIMEOUT(!real.busy(), 600000);
        QVERIFY2(real.step() == "draft", qPrintable(real.view()["error"].toString()));
        for (const QVariantMap &row : real.rows()->rows())
            qInfo() << qPrintable(row["row"].toString() + ": " + row["name"].toString() + " (" + row["detail"].toString() + ')');
        QCOMPARE(real.view()["options"].toInt(), 2);
        QCOMPARE(real.view()["pending"].toInt(), 0);
    }

    void whatIsNotAPdfIsRefused() {
        importer->openFile(QFINDTESTDATA("data/import/edital.txt"));
        QCOMPARE(importer->step(), QString("failed"));
        QVERIFY(!importer->view()["document"].toBool());
        QVERIFY(importer->openText(data("edital.txt")));
        QCOMPARE(importer->step(), QString("consent"));
    }
};

QTEST_MAIN(ImporterTests)
#include "importer_tests.moc"
