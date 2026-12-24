// A month of use, as a real candidate would live it: most days studied, a
// weekend light, days missed, a vacation, a mock exam, the final notice out in
// the middle with topics in and out, folders of PDFs chosen and filled as the
// month goes. What must hold is checked; what the screens would say each day
// is written to $OUT, to judge whether the numbers help.

#include "backend.h"
#include "filepicker.h"
#include "shelf.h"

#include <QFile>
#include <QJsonArray>
#include <QPainter>
#include <QPdfWriter>
#include <QRandomGenerator>
#include <QTemporaryDir>
#include <QTimer>
#include <QtTest>

namespace {

const char *const Syllabus = R"(# Língua Portuguesa
Compreensão e interpretação de textos
Concordância verbal e nominal
Regência verbal e nominal
Emprego do sinal indicativo de crase

# Raciocínio Lógico e Quantitativo
Lógica sentencial
Tabelas-verdade
Princípios de contagem e probabilidade

# Engenharia de Software
Práticas ágeis
Scrum
Testes de software
Análise por pontos de função

# Bancos de Dados
Modelagem de dados
Normalização
Linguagem SQL
Transações

# Arquitetura de Software
Microsserviço
APIs
Padrões de design de software
)";

void writePdf(const QString &path, const QStringList &titles) {
    QDir().mkpath(QFileInfo(path).path());
    QPdfWriter writer(path);
    writer.setResolution(72);
    QPainter painter(&writer);
    QFont font("DejaVu Sans");
    font.setPixelSize(11);
    painter.setFont(font);
    int y = 40;
    painter.drawText(40, y, "Sumário");
    for (int i = 0; i < titles.size(); ++i)
        painter.drawText(40, y += 16, QString("%1. %2 ........ %3").arg(i + 1).arg(titles[i]).arg(i + 2));
    for (const QString &title : titles) {
        writer.newPage();
        int line = 40;
        painter.drawText(40, line, title);
        for (int i = 0; i < 25; ++i)
            painter.drawText(40, line += 16, QString("Texto sobre %1, linha %2.").arg(title.toLower()).arg(i));
    }
}

// Claude, as the test sees it: a file teaches what its headings name.
class Reader : public Agent {
public:
    int asked = 0;
    void ask(const Request &request) override {
        ++asked;
        QTimer::singleShot(0, this, [this, request] {
            QMap<QString, int> topics;
            for (const QString &line : request.prompt.split('\n'))
                if (QRegularExpression("^A\\d+\\. ").match(line).hasMatch())
                    topics.insert(line.mid(line.indexOf(". ") + 2).section(" (disciplina", 0, 0), line.mid(1).section('.', 0, 0).toInt());
            QJsonArray files;
            int file = 0;
            QJsonArray picks;
            auto close = [&] {
                if (file)
                    files << QJsonObject{{"numero", file}, {"assuntos", picks}};
                picks = {};
            };
            for (const QString &line : request.prompt.split('\n')) {
                if (QRegularExpression("^F\\d+\\. ").match(line).hasMatch()) {
                    close();
                    file = line.mid(1).section('.', 0, 0).toInt();
                    continue;
                }
                if (!file)
                    continue;
                for (auto it = topics.cbegin(); it != topics.cend(); ++it)
                    if (line.contains(it.key(), Qt::CaseInsensitive))
                        picks << QJsonObject{{"numero", it.value()}, {"cobertura", line.contains("visão geral") ? "parcial" : "bem"}, {"pagina", 2}};
            }
            close();
            emit answered(QJsonObject{{"arquivos", files}});
        });
    }
    void cancel() override {}
};

struct NoPicker : FilePicker {
    void openPdf() override {}
    void openFolder(const QString &) override {}
};

const QDateTime First(QDate(2027, 1, 4), QTime(8, 0));  // a Monday

} // namespace

class MonthTests : public QObject {
    Q_OBJECT

    QTemporaryDir dir, pdfs;
    FixedClock clock{First};
    std::unique_ptr<Backend> app;
    Reader reader;
    NoPicker picker;
    std::unique_ptr<Shelf> shelf;
    QStringList report;
    QRandomGenerator dice{20270104};

    int count(const QString &sql, const QVariantList &values = {}) const { return app->database()->value(sql, values).toInt(); }
    int subject(const QString &label) const { return count("SELECT id FROM plan_subjects WHERE label = ?", {label}); }
    int topic(const QString &name) const { return count("SELECT id FROM topics WHERE name = ?", {name}); }
    QVariantMap firstOpen() const {
        for (const QVariantMap &row : app->todayRows()->rows())
            if (row["row"] == "task" && !row["done"].toBool())
                return row;
        return {};
    }
    // How well the candidate does, by subject: logic is hard for them.
    int accuracy(int task) const {
        const QString name = app->database()->value("SELECT s.name FROM tasks k JOIN topics t ON t.id = k.topic_id JOIN subjects s ON s.id = t.subject_id WHERE k.id = ?", {task}).toString();
        return name.contains("Raciocínio") ? 50 : name.contains("Portuguesa") ? 80 : name.contains("Bancos") ? 75 : 65;
    }
    bool logIt(int task) {
        if (app->database()->value("SELECT kind FROM tasks WHERE id = ?", {task}) == "mock") {
            QVariantMap exam = app->mockForm(task);
            QVariantList results;
            for (const QVariant &value : exam["subjects"].toList()) {
                QVariantMap one = value.toMap();
                one["correct"] = one["count"].toInt() * 6 / 10;
                results << one;
            }
            exam["results"] = results;
            return app->saveMock(exam);
        }
        QVariantMap form = app->logForm(task);
        if (form["kind"] != "theory") {
            const int n = 10, right = n * (accuracy(task) + int(dice.bounded(21)) - 10) / 100;
            form["correct"] = qBound(0, right, n);
            form["wrong"] = n - qBound(0, right, n);
        }
        form["rating"] = 2 + int(dice.bounded(3));
        return app->save(form);
    }
    // A day of study: all of it, or only so many tasks.
    void study(int most = 99) {
        int done = 0;
        for (QVariantMap row = firstOpen(); !row.isEmpty() && done < most && done < 60; row = firstOpen(), ++done)
            QVERIFY(logIt(row["task"].toInt()));
    }
    void go(int day, int hour = 8) {
        clock.jumpTo(QDateTime(First.date().addDays(day), QTime(hour, 0)));
        app->dayMayHaveTurned();
    }
    bool check() {
        shelf->check();
        return QTest::qWaitFor([&] { return shelf->busy().isEmpty(); }, 30000);
    }
    void sane() const {
        QCOMPARE(app->database()->value("PRAGMA integrity_check").toString(), QString("ok"));
        QCOMPARE(app->database()->rows("PRAGMA foreign_key_check").size(), 0);
        QVERIFY2(app->notice()["code"] != "error", qPrintable(app->notice()["text"].toString()));
    }
    // What the screens say at the end of the day.
    void note(int day, const QString &event) {
        const QVariantMap p = app->progress(), t = app->today(), plan = app->plan(), c = app->cycle(), m = shelf->view();
        QStringList week;
        for (const QVariant &d : p["week"].toList())
            week << d.toMap()["status"].toString().left(3);
        int done = 0, all = 0;
        for (const QVariantMap &row : app->todayRows()->rows())
            if (row["row"] == "task") {
                ++all;
                done += row["done"].toBool();
            }
        QStringList right;
        for (const QVariant &r : p["right"].toList())
            right << r.toMap()["name"].toString().left(12) + " " + r.toMap()["text"].toString() + (r.toMap().contains("trendText") ? " (" + r.toMap()["trendText"].toString() + ")" : QString());
        QStringList weak;
        for (const QVariant &w : p["weak"].toList())
            weak << w.toMap()["name"].toString() + " (" + w.toMap()["mastery"].toString() + ")";
        report << QString("D%1 %2 %3 | %4").arg(day, 2).arg(clock.now().date().toString("ddd dd/MM"), t["kind"].toString(), event);
        report << QString("    hoje: %1/%2 tarefas · %3").arg(done).arg(all).arg(t["message"].toString().left(110));
        report << QString("    ofensiva %1 (melhor %2) · gelo %3 · hoje %4/%5 min · semana [%6] · próxima meta %7")
                      .arg(p["streakDays"].toInt()).arg(p["bestDays"].toInt()).arg(p["freezes"].toInt()).arg(p["todayMinutes"].toInt()).arg(p["streakGoal"].toInt())
                      .arg(week.join(' ')).arg(p["nextMilestone"].toInt());
        report << QString("    total %1 de foco · %2 questões · %3 · %4 · plano: %5 %6")
                      .arg(p["hours"].toString(), p["questions"].toString(), c["title"].toString() + " " + QString::number(c["done"].toInt()) + "/" + QString::number(c["total"].toInt()),
                           app->syllabus()["text"].toString(), plan["when"].toString(), plan["examTitle"].toString());
        report << QString("    materiais: %1 PDFs, %2 a verificar · bem %3, seus %4, parcial %5, sem %6 de %7 assuntos · Claude chamado %8 vezes")
                      .arg(m["files"].toInt()).arg(m["unchecked"].toInt()).arg(m["good"].toInt()).arg(m["linked"].toInt()).arg(m["partial"].toInt()).arg(m["none"].toInt())
                      .arg(m["topics"].toInt()).arg(reader.asked);
        if (!right.isEmpty())
            report << "    acertos: " + right.join(" · ");
        if (!weak.isEmpty())
            report << "    reforçar: " + weak.join(" · ");
        if (const QVariantMap e = p["estimate"].toMap(); !e.isEmpty())
            report << QString("    nota estimada: %1 de %2 · %3").arg(e["points"].toString(), e["most"].toString(), e["text"].toString());
        if (!app->notice()["text"].toString().isEmpty())
            report << "    aviso: " + app->notice()["text"].toString();
    }

private slots:
    void aMonthOfUse() {
        app = std::make_unique<Backend>(dir.path(), &clock);
        app->open();
        shelf = std::make_unique<Shelf>(app.get(), QList<Agent *>{&reader}, &picker, &clock);
        const QString r = pdfs.path();

        // Day 0: a plan before the notice, from the last one.
        QVERIFY(app->createPlan("BNB · Analista de Sistemas", 5, {}, {}) > 0);
        app->setVisiting(true);
        QVERIFY(app->paste(Syllabus, {}));
        app->setVisiting(false);
        study();
        note(0, "plano criado antes do edital; estudou tudo");

        // Day 1: folders for three subjects; Claude checks them.
        writePdf(r + "/Portugues/01 Concordância.pdf", {"Concordância verbal e nominal"});
        writePdf(r + "/Portugues/02 Regência e crase.pdf", {"Regência verbal e nominal", "Emprego do sinal indicativo de crase"});
        writePdf(r + "/Banco/01 Modelagem.pdf", {"Modelagem de dados", "Normalização"});
        writePdf(r + "/Banco/02 SQL.pdf", {"Linguagem SQL"});
        writePdf(r + "/ES/Scrum.pdf", {"Práticas ágeis", "Scrum", "Testes de software, visão geral"});
        go(1);
        QVERIFY(shelf->setFolder(subject("Língua Portuguesa"), r + "/Portugues"));
        QVERIFY(shelf->setFolder(subject("Bancos de Dados"), r + "/Banco"));
        QVERIFY(shelf->setFolder(subject("Engenharia de Software"), r + "/ES"));
        QVERIFY(check());
        const int firstCheck = reader.asked;
        QCOMPARE(firstCheck, 3);
        QCOMPARE(shelf->coverageOf(topic("Normalização")), QString("good"));
        QCOMPARE(shelf->coverageOf(topic("Testes de software")), QString("partial"));
        QCOMPARE(shelf->coverageOf(topic("Transações")), QString("none"));
        study();
        note(1, "pastas de 3 disciplinas escolhidas e verificadas");

        // Days 2 to 8: a week in a row, a light Saturday.
        for (int d = 2; d <= 8; ++d) {
            go(d);
            study(d == 5 ? 2 : 99);
            sane();
            note(d, d == 5 ? "sábado: só duas tarefas" : "dia normal");
        }
        QVERIFY(app->progress()["streakDays"].toInt() >= 7);
        QVERIFY(app->progress()["freezes"].toInt() >= 1);

        // Day 9: missed. The freeze holds the streak.
        go(9);
        note(9, "não estudou");
        go(10);
        const int streak = app->progress()["streakDays"].toInt();
        QVERIFY2(streak >= 8 || app->progress()["freezes"].toInt() == 0, qPrintable(QString::number(streak)));
        study();
        // A mock exam taken elsewhere.
        QVariantMap exam = app->mockForm(0);
        QVariantList results;
        for (const QVariant &value : exam["subjects"].toList()) {
            QVariantMap one = value.toMap();
            one["count"] = 10;
            one["correct"] = 6;
            results << one;
        }
        exam["results"] = results;
        exam["count"] = results.size() * 10;
        const bool mock = app->saveMock(exam);
        note(10, mock ? "voltou (gelo gasto); simulado de fora lançado" : "voltou (gelo gasto); simulado de fora NÃO foi aceito");

        // Days 11 to 13: postponing and skipping.
        for (int d = 11; d <= 13; ++d) {
            go(d);
            const QVariantMap row = firstOpen();
            if (d == 11 && !row.isEmpty())
                app->postpone(row["task"].toInt());
            if (d == 12 && !row.isEmpty())
                app->skip(row["task"].toInt());
            study();
            sane();
            note(d, d == 11 ? "adiou uma tarefa" : d == 12 ? "pulou uma tarefa" : "dia normal");
        }

        // Day 14: the final notice is out. A date, a topic in, a topic out.
        go(14);
        QVariantMap values{{"name", app->plan()["name"]}, {"start", app->plan()["start"]}, {"exam", First.date().addDays(70).toString(Qt::ISODate)},
                           {"options", 2}, {"notice", true}, {"penalty", 1}};
        app->setVisiting(true);
        QVERIFY(app->updatePlan(values));
        // Cebraspe: right or wrong, a wrong one takes a right one away.
        for (const auto &[label, questions] : std::initializer_list<std::pair<const char *, int>>{
                 {"Língua Portuguesa", 15}, {"Raciocínio Lógico e Quantitativo", 10}, {"Engenharia de Software", 15}, {"Bancos de Dados", 15}, {"Arquitetura de Software", 15}})
            QVERIFY(app->editSubject(subject(label), label, questions));
        QVERIFY(app->addItem(subject("Bancos de Dados"), "Bancos de dados NoSQL", "normal", false));
        QVERIFY(app->addItem(subject("Língua Portuguesa"), "Colocação dos pronomes átonos", "normal", false));
        QVERIFY(app->removeTopic(topic("Análise por pontos de função")));
        app->setVisiting(false);
        shelf->refresh();
        // The files already seen are asked only about the new topics.
        QCOMPARE(shelf->coverageOf(topic("Bancos de dados NoSQL")), QString("unknown"));
        QCOMPARE(shelf->coverageOf(topic("Normalização")), QString("good"));
        QVERIFY(shelf->view()["unchecked"].toInt() > 0);
        QVERIFY(check());
        const int afterNotice = reader.asked;
        QCOMPARE(afterNotice - firstCheck, 2);  // Português and Bancos, the subjects with new topics
        QCOMPARE(shelf->coverageOf(topic("Bancos de dados NoSQL")), QString("none"));
        study();
        sane();
        note(14, "EDITAL SAIU: prova em 70 dias, +2 assuntos, -1; materiais reverificados só nos assuntos novos");

        // Days 15 to 17: a PDF for the new topic, and a folder for Arquitetura.
        for (int d = 15; d <= 17; ++d) {
            go(d);
            if (d == 15) {
                writePdf(r + "/Banco/03 NoSQL.pdf", {"Bancos de dados NoSQL"});
                QDir().mkpath(r + "/Arq");
                writePdf(r + "/Arq/Microsserviços e APIs.pdf", {"Microsserviço", "APIs"});
                QVERIFY(shelf->setFolder(subject("Arquitetura de Software"), r + "/Arq"));
                shelf->rescan();
                QVERIFY(check());
                QCOMPARE(reader.asked - afterNotice, 2);  // only the two new files
                QCOMPARE(shelf->coverageOf(topic("Bancos de dados NoSQL")), QString("good"));
                // A topic with no PDF: linked by hand.
                QVERIFY(shelf->link(topic("Padrões de design de software"), r + "/Arq/Microsserviços e APIs.pdf", 1));
            }
            study();
            sane();
            note(d, d == 15 ? "PDF de NoSQL e pasta de Arquitetura; só os 2 PDFs novos foram ao Claude; ligou um PDF à mão" : "dia normal");
        }

        // Days 18 to 20: a planned vacation.
        for (int d = 18; d <= 20; ++d)
            QVERIFY(app->setDayMinutes(First.date().addDays(d).toString(Qt::ISODate), 0));
        for (int d = 18; d <= 20; ++d) {
            go(d);
            note(d, "férias planejadas (folga)");
        }
        go(21);
        QVERIFY2(app->progress()["streakDays"].toInt() > 0, "a vacation planned as days off doesn't break the streak");
        study();
        note(21, "voltou das férias");

        // Days 22 and 23: two days missed, then back.
        go(22);
        note(22, "não estudou");
        go(23);
        note(23, "não estudou de novo");
        go(24);
        study();
        sane();
        note(24, "voltou depois de dois dias perdidos");

        // Days 25 to 30: steady, logic made harder.
        for (int d = 25; d <= 30; ++d) {
            go(d);
            if (d == 25)
                app->changeSubjectLevel(subject("Raciocínio Lógico e Quantitativo"), -1);
            study(d == 27 ? 1 : 99);
            sane();
            note(d, d == 25 ? "marcou Raciocínio Lógico como mais difícil" : d == 27 ? "sábado: uma tarefa" : "dia normal");
        }
        go(30, 22);
        note(30, "fim do mês");

        if (const QString out = qEnvironmentVariable("OUT"); !out.isEmpty()) {
            QFile file(out);
            QVERIFY(file.open(QIODevice::WriteOnly | QIODevice::Truncate));
            file.write(report.join('\n').toUtf8() + '\n');
        }
        shelf.reset();
        app.reset();
    }
};

QTEST_MAIN(MonthTests)
#include "month_tests.moc"
