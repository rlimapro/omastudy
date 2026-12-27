#include "demo.h"
#include "filepicker.h"
#include "mockreader.h"

#include <QPainter>
#include <QPdfWriter>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

// A picker that answers with the file it was given.
struct GivenPicker : FilePicker {
    QString file;
    int asked = 0;
    void openPdf() override { ++asked; emit selected(file); }
    void openFolder(const QString &) override {}
};

class MockReaderTests : public QObject {
    Q_OBJECT

    static QVariantList subjects() {
        QVariantList topics;
        for (int t = 1; t <= 3; ++t)
            topics << QVariantMap{{"topic", 100 + t}, {"name", QString("Assunto %1").arg(t)}};
        return {QVariantMap{{"subject", 7}, {"name", "Português"}, {"count", 10}, {"topics", topics}},
                QVariantMap{{"subject", 8}, {"name", "Informática"}, {"count", 5}, {"topics", QVariantList()}}};
    }

private slots:
    // The result's numbers go to their subjects; a subject the plan doesn't
    // have, and a topic out of the list, are left out.
    void aResultFillsTheForm() {
        QTemporaryDir dir;
        QFile text(dir.filePath("result.txt"));
        QVERIFY(text.open(QIODevice::WriteOnly));
        text.write("Língua Portuguesa: 7 acertos, 2 erros, 1 em branco");
        text.close();
        ScriptedAgent agent(QFINDTESTDATA("data/import"));
        GivenPicker picker;
        picker.file = text.fileName();
        MockReader reader(&agent, &picker);
        QSignalSpy read(&reader, &MockReader::read);
        reader.choose(subjects());
        QTRY_COMPARE(read.count(), 1);
        const QVariantMap answers = read.first()[0].toMap();
        QCOMPARE(answers.size(), 1);
        const QVariantMap portuguese = answers["7"].toMap();
        QCOMPARE(portuguese["correct"].toInt(), 7);
        QCOMPARE(portuguese["wrong"].toInt(), 2);
        QCOMPARE(portuguese["blank"].toInt(), 1);
        QCOMPARE(portuguese["weak"].toList(), QVariantList{102});
        QCOMPARE(read.first()[1].toInt(), 180);
        QVERIFY(!reader.busy());
        QVERIFY(agent.asked.first().prompt.contains("D1.2 Assunto 2"));
        QVERIFY(agent.asked.first().prompt.contains("Língua Portuguesa: 7 acertos"));
    }

    // The key, typed in any of the usual ways.
    void keysAreRead() {
        QCOMPARE(MockReader::parseKey("1-C 2-a 3) e, 5.B", 5), (QStringList{"C", "A", "E", "", "B"}));
        QCOMPARE(MockReader::parseKey("CAEB", 5), (QStringList{"C", "A", "E", "B", ""}));
        QCOMPARE(MockReader::parseKey("C E C", 3), (QStringList{"C", "E", "C"}));
        QCOMPARE(MockReader::parseKey("", 2), (QStringList{"", ""}));
        QCOMPARE(MockReader::parseKey("9-C", 2), (QStringList{"", ""}));
    }

    // A highlight tells the words under it; a note, its text and what is near.
    void annotationsTellTheirWords() {
        const QByteArray json = R"({"pages":[{"object":"3 0 R"}],"qpdf":[{},{
            "obj:3 0 R":{"value":{"/MediaBox":[0,0,600,800],"/Annots":["7 0 R","8 0 R","9 0 R"]}},
            "obj:7 0 R":{"value":{"/Subtype":"/Highlight","/Rect":[100,690,140,700]}},
            "obj:8 0 R":{"value":{"/Subtype":"/Text","/Rect":[300,590,310,600],"/Contents":"u:minha: B"}},
            "obj:9 0 R":{"value":{"/Subtype":"/Link","/Rect":[0,0,10,10]}}}]})";
        const QByteArray html = R"(<page width="600.000000" height="800.000000">
            <word xMin="102.0" yMin="101.0" xMax="110.0" yMax="109.0">C)</word>
            <word xMin="112.0" yMin="101.0" xMax="138.0" yMax="109.0">Errado</word>
            <word xMin="300.0" yMin="300.0" xMax="320.0" yMax="309.0">longe</word>
            <word xMin="295.0" yMin="203.0" xMax="305.0" yMax="210.0">B)</word></page>)";
        const QStringList lines = MockReader::annotations(json, html).split('\n');
        QCOMPARE(lines.size(), 2);
        QCOMPARE(lines[0], QString("p.1 [Highlight] texto marcado: \"C) Errado\""));
        QVERIFY(lines[1].startsWith("p.1 [Text] perto de: \"B)\""));
        QVERIFY(lines[1].endsWith("nota: \"minha: B\""));
    }

    // The exam, question by question: each to its subject and topic, the key
    // typed filling what the PDF lacks, the questions it missed still listed,
    // and nothing taken that isn't in the plan or a letter.
    void anExamFillsItsQuestions() {
        QTemporaryDir dir;
        const QString pdf = dir.filePath("prova.pdf");
        {
            QPdfWriter writer(pdf);
            QPainter painter(&writer);
            painter.drawText(QPointF(200, 400), "1) Questão de crase. R: C");
        }
        ScriptedAgent agent(QFINDTESTDATA("data/import"));
        GivenPicker picker;
        picker.file = pdf;
        MockReader reader(&agent, &picker);
        QSignalSpy read(&reader, &MockReader::examRead);
        reader.chooseExam(subjects(), {{"questions", 4}, {"key", "1-C 2-B 3-D"}, {"board", "Cebraspe"}, {"marking", "text"}, {"how", "escrevi R: e a letra"}});
        QTRY_COMPARE(read.count(), 1);
        const QVariantList rows = read.first()[0].toList();
        QCOMPARE(rows.size(), 5);  // one more than told, to be seen
        const QVariantMap one = rows[0].toMap(), two = rows[1].toMap(), three = rows[2].toMap(), four = rows[3].toMap(), nine = rows[4].toMap();
        QCOMPARE(nine["number"].toInt(), 9);
        QCOMPARE(nine["subject"].toInt(), 0);
        QCOMPARE(nine["marked"].toString(), QString());
        QCOMPARE(one["subject"].toInt(), 7);
        QCOMPARE(one["topic"].toInt(), 102);
        QCOMPARE(one["marked"].toString(), QString("C"));
        QCOMPARE(one["key"].toString(), QString("C"));
        QCOMPARE(one["board"].toString(), QString("FGV"));       // read from the question
        QCOMPARE(three["board"].toString(), QString("Cebraspe")); // the typed one fills it
        QCOMPARE(four["board"].toString(), QString("Cebraspe"));
        QCOMPARE(two["subject"].toInt(), 0);
        QCOMPARE(two["outside"].toString(), QString("Direito Penal"));
        QCOMPARE(three["subject"].toInt(), 8);  // the first word on a question is kept
        QCOMPARE(three["key"].toString(), QString("D"));
        QCOMPARE(four["number"].toInt(), 4);
        QCOMPARE(four["marked"].toString(), QString());
        QCOMPARE(read.first()[1].toString(), QString("typed"));
        QVERIFY(read.first()[2].toBool());
        const QString prompt = agent.asked.first().prompt;
        QVERIFY(prompt.contains("TAREFA: mock_exam"));
        QVERIFY(prompt.contains("QUESTÕES: 4"));
        QVERIFY(prompt.contains("escrevi R: e a letra"));
        QVERIFY(prompt.contains("Questão de crase"));
        QVERIFY(agent.asked.first().images.isEmpty());
    }

    // By hand: pictures of the pages go along, and it may read only them.
    void byHandSendsPages() {
        QTemporaryDir dir;
        const QString pdf = dir.filePath("prova.pdf");
        {
            QPdfWriter writer(pdf);
            QPainter painter(&writer);
            painter.drawText(QPointF(200, 400), "1) Questão");
            writer.newPage();
            painter.drawText(QPointF(200, 400), "2) Questão");
        }
        ScriptedAgent agent(QFINDTESTDATA("data/import"));
        GivenPicker picker;
        MockReader reader(&agent, &picker);
        QSignalSpy read(&reader, &MockReader::examRead);
        reader.readExam(pdf, subjects(), {{"questions", 2}, {"marking", "handwriting"}});
        QTRY_COMPARE(read.count(), 1);
        QCOMPARE(agent.asked.first().images.size(), 2);
    }

    // A file chosen for something else is not read.
    void onlyItsOwnFile() {
        ScriptedAgent agent(QFINDTESTDATA("data/import"));
        GivenPicker picker;
        MockReader reader(&agent, &picker);
        emit picker.selected("/nowhere.pdf");
        QVERIFY(!reader.busy());
        QVERIFY(agent.asked.isEmpty());
    }

    // A failure says so, and leaves it ready for another try.
    void aFailureIsSaid() {
        QTemporaryDir dir;
        QFile text(dir.filePath("result.txt"));
        QVERIFY(text.open(QIODevice::WriteOnly));
        text.write("nada");
        text.close();
        ScriptedAgent agent(QFINDTESTDATA("data/import"));
        agent.trouble = "network";
        GivenPicker picker;
        MockReader reader(&agent, &picker);
        reader.readFile(text.fileName(), subjects());
        QTRY_VERIFY(!reader.busy());
        QVERIFY(!reader.problem().isEmpty());
    }
};

QTEST_MAIN(MockReaderTests)
#include "mockreader_tests.moc"
