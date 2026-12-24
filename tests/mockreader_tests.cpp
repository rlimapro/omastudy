#include "demo.h"
#include "filepicker.h"
#include "mockreader.h"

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

QTEST_GUILESS_MAIN(MockReaderTests)
#include "mockreader_tests.moc"
