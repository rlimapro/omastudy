#include "demo.h"
#include "notebook.h"

#include <QElapsedTimer>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

class NotebookTests : public QObject {
    Q_OBJECT

    std::unique_ptr<QTemporaryDir> dir;
    std::unique_ptr<FixedClock> clock;
    std::unique_ptr<Backend> app;
    std::unique_ptr<ScriptedAgent> agent;
    std::unique_ptr<Notebook> notes;
    const QDate monday{2026, 12, 21};

    QVariant value(const QString &sql) const { return app->database()->value(sql); }
    int count(const QString &sql) const { return value(sql).toInt(); }
    int topic(const QString &name = "Crase") const { return count("SELECT id FROM topics WHERE name = '" + name + "'"); }
    QString day(int after) const { return monday.addDays(after).toString(Qt::ISODate); }
    void go(int after) {
        clock->jumpTo(QDateTime(monday.addDays(after), QTime(19, 0)));
        app->dayMayHaveTurned();
    }

private slots:
    void init() {
        dir = std::make_unique<QTemporaryDir>();
        clock = std::make_unique<FixedClock>(QDateTime(monday, QTime(19, 0)));
        app = std::make_unique<Backend>(dir->path(), clock.get());
        app->open();
        QVERIFY(app->createPlan("BACEN", 2, {}, {}) > 0);
        app->setVisiting(true);
        QVERIFY(app->paste("# Port\nCrase\nVerbo\n# Software\nTestes\nGit\n# Redes\nDNS\nTCP\n", {}));
        app->setVisiting(false);
        agent = std::make_unique<ScriptedAgent>(QFINDTESTDATA("data/import"));
        notes = std::make_unique<Notebook>(app.get(), agent.get(), clock.get());
    }
    void cleanup() {
        notes.reset();
        agent.reset();
        app.reset();
    }

    void questionsAreReadAsPasted() {
        const auto found = Notebook::parse("\n# 12345\r\nEnunciado\nA) um\nB) dois\nResposta: B\nMarquei: A\nMotivo: Confundi os dois\nRaciocínio: achei que\nera A\n\n#\nOutra?\nGabarito: Certo\n# \n");
        QCOMPARE(found.size(), 2);
        QCOMPARE(found[0].text, QString("12345\nEnunciado\nA) um\nB) dois"));
        QCOMPARE(found[0].answer, QString("B"));
        QCOMPARE(found[0].chosen, QString("A"));
        QCOMPARE(found[0].reason, QString("confused"));
        QCOMPARE(found[0].reasoning, QString("achei que\nera A"));
        QCOMPARE(found[1].text, QString("Outra?"));
        QCOMPARE(found[1].answer, QString("Certo"));
        QCOMPARE(Notebook::parse("Uma só, sem marca").size(), 1);
        QCOMPARE(Notebook::parse(" \n\n").size(), 0);
        QCOMPARE(Notebook::parse("Link: https://tec/1").size(), 1);
    }

    void theMarksTellTheRightChoice() {
        const auto found = Notebook::parse("# Qual está certa?\n* item de lista do enunciado\nx = 2\nA) um\n*b) dois\nx (C) três\n\n# HAVING filtra grupos.\n* certo\nX Errado\n\n# Sem marca\nA) um\nB) dois");
        QCOMPARE(found.size(), 3);
        QCOMPARE(found[0].answer, QString("B"));
        QCOMPARE(found[0].chosen, QString("C"));
        QCOMPARE(found[0].text, QString("Qual está certa?\n* item de lista do enunciado\nx = 2\nA) um\nb) dois\n(C) três"));
        QCOMPARE(found[1].text, QString("HAVING filtra grupos."));
        QCOMPARE(found[1].answer, QString("Certo"));
        QCOMPARE(found[1].chosen, QString("Errado"));
        QVERIFY(found[2].answer.isEmpty());
        const QVariantMap read = notes->understood("# a\n* A) x\n# b\nA) y");
        QCOMPARE(read["count"].toInt(), 2);
        QCOMPARE(read["missing"].toInt(), 1);
        QVERIFY(read["text"].toString().contains("A, –"));
        // In the review the letter comes with what it says.
        QCOMPARE(notes->addMistakes(topic(), "# Qual?\nA) um\n* B) dois\nx A) um", {}, 0), 1);
        go(2);
        QVERIFY(notes->begin(topic()));
        QCOMPARE(notes->step()["back"].toString(), QString("B) dois"));
        QVERIFY(!notes->step()["front"].toString().contains('*'));  // which would give it away
    }

    void aMistakeComesBackUntilItIsSettled() {
        QCOMPARE(notes->addMistakes(0, "x", {}, 0), 0);
        QCOMPARE(notes->addMistakes(topic(), "Enunciado", {{"reasoning", "porque sim"}}, 0), 1);
        QCOMPARE(value("SELECT due_on FROM mistakes").toString(), day(2));
        QCOMPARE(value("SELECT reasoning FROM mistakes").toString(), QString("porque sim"));
        int at = 2;
        auto attempt = [&](int rating) {
            go(at);
            QVERIFY(notes->begin(topic()));
            QCOMPARE(notes->step()["kind"].toString(), QString("mistake"));
            notes->answer(rating);  // not before it is shown
            QCOMPARE(count(QString("SELECT COUNT(*) FROM mistake_attempts WHERE answered_on = '%1'").arg(day(at))), 0);
            notes->reveal();
            notes->answer(rating);
            QVERIFY(notes->step()["over"].toBool());
        };
        attempt(3);
        QCOMPARE(value("SELECT due_on FROM mistakes").toString(), day(9));
        at = 9;
        attempt(1);  // back to the start
        QCOMPARE(value("SELECT due_on FROM mistakes").toString(), day(11));
        for (const auto &[on, next] : std::initializer_list<std::pair<int, int>>{{11, 18}, {18, 39}}) {
            at = on;
            attempt(3);
            QCOMPARE(value("SELECT due_on FROM mistakes").toString(), day(next));
        }
        at = 39;
        attempt(3);
        QVERIFY(value("SELECT due_on FROM mistakes").isNull());
        QVERIFY(!notes->has(topic()));
        QCOMPARE(notes->topics()->count(), 1);  // kept, as settled
        // None of it counts as new questions.
        QCOMPARE(count("SELECT COUNT(*) FROM question_results"), 0);
    }

    void aReviewGoesThroughEverything() {
        QVERIFY(!notes->begin(topic()));
        QVERIFY(notes->addCard(topic(), "Frente?", "Verso"));
        QCOMPARE(notes->addMistakes(topic(), "# Um\n# Dois", {}, 0), 2);
        QVERIFY(notes->saveSummary(topic(), "Resumo"));
        QVERIFY(notes->begin(topic()));
        QStringList seen;
        while (!notes->step()["over"].toBool()) {
            seen << notes->step()["kind"].toString();
            if (seen.last() == "summary") {
                notes->next();
                continue;
            }
            notes->reveal();
            notes->answer(3);
        }
        QCOMPARE(seen, QStringList({"card", "mistake", "mistake", "summary"}));
        QCOMPARE(value("SELECT last_reviewed_on FROM flashcards").toString(), day(0));
        QVERIFY(value("SELECT due_on FROM flashcards").toString() > day(0));
        // Again the same day, only the summary is left.
        QVERIFY(notes->begin(topic()));
        QCOMPARE(notes->step()["kind"].toString(), QString("summary"));
    }

    void whatIsAskedOfClaude() {
        notes->addMistakes(topic(), "# Enunciado secreto\nResposta: B\nRaciocínio: errei a regra", {}, 0);
        notes->open(topic());
        notes->generate(topic(), "summary", false);
        QVERIFY(!agent->asked.last().prompt.contains("secreto"));  // left out when the user says so
        QTRY_COMPARE(notes->busy(), QString());
        QCOMPARE(notes->current()["fresh"].toInt(), 1);
        notes->generate(topic(), "summary", true);
        QVERIFY(agent->asked.last().prompt.contains("secreto"));
        QVERIFY(agent->asked.last().prompt.contains("errei a regra"));
        QTRY_COMPARE(notes->busy(), QString());
        QCOMPARE(notes->current()["fresh"].toInt(), 0);
        QCOMPARE(count("SELECT COUNT(*) FROM summaries"), 1);
        const QString body = value("SELECT body FROM summaries").toString();
        QVERIFY(body.contains("Confunde A com B.") && body.contains("Dois"));
        notes->generate(topic(), "flashcards", true);
        QTRY_COMPARE(notes->busy(), QString());
        QCOMPARE(count("SELECT COUNT(*) FROM flashcards"), 2);  // not the empty one
        // Never more than ten, nor those of another topic.
        QString many;
        for (int i = 0; i < 15; ++i)
            many += QString("# Questao %1\n").arg(i);
        notes->addMistakes(topic("Verbo"), many, {}, 0);
        notes->open(topic("Verbo"));
        QCOMPARE(notes->current()["sending"].toInt(), 10);
        notes->generate(topic("Verbo"), "flashcards", true);
        QCOMPARE(agent->asked.last().prompt.count("ERRO "), 10);
        QVERIFY(!agent->asked.last().prompt.contains("secreto"));
        notes->cancel();
        agent->trouble = "limit";
        notes->generate(topic("Verbo"), "flashcards", true);
        QTRY_VERIFY(!notes->error().isEmpty());
    }

    void practiceJoinsTheDay() {
        notes->addMistakes(topic(), "# 1\n# 2\n# 3\n# 4\n# 5", {}, 0);
        go(1);
        QCOMPARE(count("SELECT COUNT(*) FROM tasks WHERE kind = 'practice'"), 0);
        go(2);
        const int task = count("SELECT id FROM tasks WHERE kind = 'practice' AND status = 'planned'");
        QVERIFY(task);
        QCOMPARE(app->today()["planned"].toInt(), 8);
        QVERIFY(notes->begin(0));
        QVERIFY(app->startTask(task));
        for (int i = 0; i < 5; ++i) {
            notes->reveal();
            notes->answer(3);
        }
        QVERIFY(notes->step()["over"].toBool());
        clock->advance(12 * 60);
        QVariantMap form = app->logForm(task);
        QCOMPARE(form["kind"].toString(), QString("practice"));
        QVERIFY(app->save(form));
        QCOMPARE(count("SELECT focus_secs FROM sessions WHERE kind = 'practice'"), 720);
        QVERIFY(app->replanToday());
        QCOMPARE(count("SELECT COUNT(*) FROM tasks WHERE kind = 'practice' AND status = 'planned'"), 0);
        // A lone one waits two days for company, and then comes anyway.
        notes->addMistakes(topic("DNS"), "Só uma", {}, 0);
        go(4);
        QCOMPARE(count("SELECT COUNT(*) FROM tasks WHERE kind = 'practice' AND status = 'planned'"), 0);
        go(6);  // a Sunday: light days practise too
        QCOMPARE(count("SELECT COUNT(*) FROM tasks WHERE kind = 'practice' AND status = 'planned'"), 1);
        QCOMPARE(app->database()->rows("PRAGMA foreign_key_check").size(), 0);
    }

    void theOrderToLearnIsTheUsers() {
        auto names = [&](const QString &subject) {
            QStringList out;
            for (const int id : app->topicOrder(count("SELECT id FROM plan_subjects WHERE label = '" + subject + "'")))
                out << value("SELECT name FROM topics WHERE id = " + QString::number(id)).toString();
            return out.join(',');
        };
        QVERIFY(app->paste("# Port\nPontuação\nReescrita\n", {}));
        app->selectSubject(count("SELECT id FROM plan_subjects WHERE label = 'Port'"));
        QCOMPARE(names("Port"), QString("Crase,Verbo,Pontuação,Reescrita"));
        QVERIFY(!app->syllabus()["ordered"].toBool());

        // By hand, and it can be undone.
        QVERIFY(app->moveTopic(topic("Reescrita"), -3));
        QCOMPARE(names("Port"), QString("Reescrita,Crase,Verbo,Pontuação"));
        QVERIFY(app->syllabus()["ordered"].toBool());
        QCOMPARE(app->topicRows()->at(0)["place"].toInt(), 1);
        QVERIFY(!app->moveTopic(topic("Reescrita"), -1));
        app->undo();
        QCOMPARE(names("Port"), QString("Crase,Verbo,Pontuação,Reescrita"));

        // Suggested: numbers left out go last, and invented ones nowhere.
        QTemporaryDir answers;
        QFile file(answers.filePath("order.json"));
        QVERIFY(file.open(QIODevice::WriteOnly));
        const int port = count("SELECT id FROM plan_subjects WHERE label = 'Port'"), net = count("SELECT id FROM plan_subjects WHERE label = 'Redes'");
        file.write(QString(R"({"disciplinas":[{"numero":%1,"ordem":[2,2,99,3],"motivo":"Base antes."},{"numero":%2,"ordem":[2,1],"motivo":""},{"numero":777,"ordem":[1],"motivo":""}]})").arg(port).arg(net).toUtf8());
        file.close();
        agent->answerFrom(answers.path());
        notes->suggestOrder(0);
        QCOMPARE(notes->busy(), QString("order"));
        QTRY_VERIFY(notes->busy().isEmpty());
        QCOMPARE(notes->orders().size(), 2);
        QCOMPARE(names("Port"), QString("Crase,Verbo,Pontuação,Reescrita"));  // only offered
        // It waits, even if the app closes.
        notes = std::make_unique<Notebook>(app.get(), agent.get(), clock.get());
        QCOMPARE(notes->orders().size(), 2);
        notes->toggleOrder(1);
        app->removeTopic(topic("Pontuação"));  // the syllabus changed meanwhile
        notes->acceptOrders();
        QCOMPARE(names("Port"), QString("Verbo,Crase,Reescrita"));
        QCOMPARE(names("Redes"), QString("DNS,TCP"));  // left out by the user
        QVERIFY(notes->orders().isEmpty());
        // Whoever comes later is learned last.
        QVERIFY(app->paste("# Port\nRegência\n", {}));
        QCOMPARE(names("Port"), QString("Verbo,Crase,Reescrita,Regência"));
        QCOMPARE(app->database()->rows("PRAGMA foreign_key_check").size(), 0);
    }

    // By hand, on a folder of data: OMASTUDY_ORDER_DB. With OMASTUDY_REAL the
    // real Claude suggests; otherwise Portuguese gets the order agreed with
    // the user.
    void anOrderForRealData() {
        if (!qEnvironmentVariableIsSet("OMASTUDY_ORDER_DB"))
            return;
        SystemClock now;
        Backend mine(qEnvironmentVariable("OMASTUDY_ORDER_DB"), &now);
        mine.open();
        Database &db = *mine.database();
        if (qEnvironmentVariableIsSet("OMASTUDY_REAL")) {
            Agent claude;
            Notebook real(&mine, &claude, &now);
            QElapsedTimer time;
            time.start();
            real.suggestOrder(0);
            QTRY_VERIFY_WITH_TIMEOUT(real.busy().isEmpty(), 300000);
            qInfo() << time.elapsed() / 1000 << "s" << real.error();
            for (const QVariant &value : real.orders()) {
                qInfo().noquote() << "##" << value.toMap()["name"].toString() << "|" << value.toMap()["why"].toString();
                qInfo().noquote() << "  " << value.toMap()["topics"].toStringList().join(" > ");
            }
            return;
        }
        const QStringList agreed{"Emprego das classes de palavras", "Compreensão e interpretação de textos", "Emprego de tempos e modos verbais", "Ortografia oficial", "Orações e termos coordenados",
                                 "Orações e termos subordinados", "Tipos e gêneros textuais", "Pontuação", "Concordância verbal e nominal", "Regência verbal e nominal", "Crase", "Colocação pronominal",
                                 "Coesão textual: referenciação e conectores", "Significação das palavras", "Reescrita de frases e parágrafos"};
        const int subject = db.value("SELECT ps.id FROM plan_subjects ps JOIN plans p ON p.id = ps.plan_id WHERE p.is_active = 1 AND ps.label = 'Língua Portuguesa'").toInt();
        const QList<int> had = mine.topicOrder(subject);
        QList<int> order;
        for (const QString &name : agreed)
            for (const int id : had)
                if (db.value("SELECT name FROM topics WHERE id = ?", {id}).toString() == name)
                    order << id;
        QCOMPARE(order.size(), had.size());  // every one of them, or nothing
        QVERIFY(mine.orderTopics({order}));
        for (const int id : mine.topicOrder(subject))
            qInfo().noquote() << db.value("SELECT learn_order || '. ' || name FROM topics WHERE id = ?", {id}).toString();
        mine.shutdown();
    }

    void theRealOne() {
        if (!qEnvironmentVariableIsSet("OMASTUDY_REAL"))
            return;
        Agent claude;
        Notebook real(app.get(), &claude, clock.get());
        real.addMistakes(topic(), "# Assinale a frase em que o sinal de crase está correto.\nA) Voltei à casa cedo.\nB) Refiro-me à aluna nova.\nC) Começou à chover.\nResposta: B\nMarquei: A\n"
                                  "Raciocínio: Achei que casa sempre leva artigo.\n# Julgue: “Fui à Roma” está correto.\nMarquei: Certo\nRaciocínio: cidade é palavra feminina", {}, 0);
        for (const char *what : {"summary", "flashcards"}) {
            real.generate(topic(), what, true);
            QTRY_VERIFY_WITH_TIMEOUT(real.busy().isEmpty(), 300000);
            QVERIFY2(real.error().isEmpty(), qPrintable(real.error()));
        }
        qInfo().noquote() << value("SELECT body FROM summaries").toString();
        for (const Row &row : app->database()->rows("SELECT front, back FROM flashcards"))
            qInfo().noquote() << row["front"].toString() << "=>" << row["back"].toString();
    }
};

QTEST_MAIN(NotebookTests)
#include "notebook_tests.moc"
