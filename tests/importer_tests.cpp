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

// Answers what the test hands it, one task at a time.
struct Canned : Agent {
    QHash<QString, QList<QJsonObject>> answers;
    QList<Request> asked;
    int turn = 0;
    void ask(const Request &request) override {
        asked << request;
        const QString task = request.prompt.section("TAREFA: ", 1).section(',', 0, 0);
        const QJsonObject answer = answers[task].isEmpty() ? QJsonObject() : answers[task].size() > 1 ? answers[task].takeFirst() : answers[task].first();
        QTimer::singleShot(0, this, [this, answer, mine = ++turn] { if (mine == turn) emit answered(answer); });
    }
    void cancel() override { ++turn; }
};

QJsonObject object(const QString &text) {
    QJsonParseError error;
    const QJsonObject out = QJsonDocument::fromJson(text.toUtf8(), &error).object();
    if (error.error)
        qFatal("%s", qPrintable(error.errorString() + " in " + text.mid(qMax(0, error.offset - 60), 100)));
    return out;
}

// One change as the agent lists it; what isn't given stays empty.
QJsonObject change(QJsonObject given) {
    for (const char *key : {"operacao", "alvo", "alvo_id", "campo", "valor_novo", "disciplina_id", "nome", "inicio", "fim", "trecho"})
        if (!given.contains(QLatin1String(key)))
            given[QLatin1String(key)] = "";
    given["pagina"] = 1;
    return given;
}

struct NoPicker : FilePicker {
    void openPdf() override {}
    void openFolder(const QString &) override {}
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
        importer->editTopic(0, "Emprego do sinal indicativo de crase", "Concordância verbal e nominal", "long");  // two become one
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

    // The Dataprev 2026 case and the ones it doesn't cover: points of a test,
    // subjects with no number, and a weight that is only a subject's.
    void pointsWeighMoreThanQuestions() {
        auto said = [](const QString &value) { return QJsonObject{{"valor", value}, {"pagina", 1}, {"trecho", ""}}; };
        auto part = [&](const QString &id, const QString &questions, const QString &right) {
            return QJsonObject{{"id", id}, {"nome", id}, {"tipo", "objetiva"}, {"questoes", said(questions)}, {"pontos_por_acerto", said(right)}};
        };
        auto subject = [&](const QString &name, const QString &part, const QString &questions, const QString &weight) {
            return QJsonObject{{"nome", name}, {"prova_id", part}, {"cobrada_em", "objetiva"}, {"questoes", said(questions)}, {"peso", said(weight)}};
        };
        const DocumentText none{QString(), QString()};
        Proposal it = Proposal::read({{"provas", QJsonArray{part("M1", "40", "1 (um) ponto"), part("M2", "30", "2,5")}},
                                      {"disciplinas", QJsonArray{subject("Português", "M1", "12", "1"), subject("Outras", "M1", "28", "1"), subject("Sistemas", "M2", "", "2,5"), subject("Bancos", "M2", "", "2,5")}}}, none);
        QList<Proposal::Share> shares = it.shares();
        QCOMPARE(it.subjects[2].points, 0.);  // as its test
        QCOMPARE(shares[2].questions, 15.);
        QVERIFY(shares[2].estimated);
        QCOMPARE(qRound(100 * shares[0].weight), 10);
        QCOMPARE(qRound(100 * (shares[2].weight + shares[3].weight)), 65);
        // Weights inside one test, which says nothing or repeats one of them.
        for (const QString &right : {QString(), QString("2")}) {
            it = Proposal::read({{"provas", QJsonArray{part("P1", "30", right)}},
                                 {"disciplinas", QJsonArray{subject("Português", "P1", "20", "1"), subject("Bancos", "P1", "10", "2")}}}, none);
            shares = Proposal::fromJson(it.toJson()).shares();
            QCOMPARE(shares[0].weight, .5);  // twenty at one point, ten at two
            QCOMPARE(shares[1].points, 2.);
        }
        QCOMPARE(it.subjects[0].points, 1.);
        // Half a point each, and a weight on top.
        it = Proposal::read({{"provas", QJsonArray{part("P1", "30", "0,5")}}, {"disciplinas", QJsonArray{subject("Bancos", "P1", "10", "3")}}}, none);
        QCOMPARE(it.shares()[0].points, 1.5);
    }

    void aWeightReachesThePlan() {
        QJsonObject answer = object(data("syllabus.json"));
        QJsonArray subjects = answer["disciplinas"].toArray();
        QJsonObject last = subjects.last().toObject();
        last["peso"] = QJsonObject{{"valor", "Peso 3"}, {"pagina", 1}, {"trecho", ""}};
        subjects[subjects.size() - 1] = last;
        answer["disciplinas"] = subjects;
        Canned canned;
        canned.answers["overview"] = {object(data("overview.json"))};
        canned.answers["syllabus"] = {answer};
        importer = std::make_unique<Importer>(app.get(), &canned, &picker, dir->path(), &clock);
        toDraft();
        const int at = importer->rows()->indexOf(QString("s%1").arg(subjects.size() - 1));
        QVERIFY2(importer->rows()->at(at)["detail"].toString().contains("3 points each"), qPrintable(importer->rows()->at(at)["detail"].toString()));
        for (int i = importer->nextPending(-1); i >= 0; i = importer->nextPending(-1))
            importer->settle(importer->rows()->at(i), true);
        QVERIFY(importer->create({{"name", "IEX"}, {"options", 2}, {"start", "2027-02-01"}, {"exam", "2027-06-13"}}));
        QCOMPARE(app->database()->value("SELECT points_right FROM plan_subjects ORDER BY position DESC LIMIT 1").toDouble(), 3.);
        const QVariantMap row = app->subjectRows()->at(app->subjectRows()->count() - 1);
        QCOMPARE(row["points"].toDouble(), 3.);
        importer.reset();  // before the agent it asks
        QCOMPARE(app->database()->rows("PRAGMA foreign_key_check").size(), 0);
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

    // A plan made from the fixture, with a little study in it.
    void plan() {
        toDraft();
        for (int at = importer->nextPending(-1); at >= 0; at = importer->nextPending(-1))
            importer->settle(importer->rows()->at(at), true);
        app->setVisiting(true);
        QVERIFY(importer->create({{"name", "IEX"}, {"options", 2}, {"start", "2027-02-01"}, {"exam", "2027-06-13"}}));
        app->setVisiting(false);
    }
    QString idOf(const QString &item) { return "i" + app->database()->value("SELECT id FROM syllabus_items WHERE text LIKE ?", {item}).toString(); }
    int rowOf(const QString &name) {
        for (int i = 0; i < importer->rows()->count(); ++i)
            if (importer->rows()->at(i)["name"].toString().contains(name))
                return i;
        return -1;
    }

    void anAmendmentChangesOnlyWhatItSays() {
        plan();
        const int subjects = count("SELECT COUNT(*) FROM plan_subjects"), items = count("SELECT COUNT(*) FROM syllabus_items");
        const int git = count("SELECT id FROM topics WHERE name = 'Git'");
        QVERIFY(git);
        Canned canned;
        importer = std::make_unique<Importer>(app.get(), &canned, &picker, dir->path(), &clock);
        importer->setAmending(true);
        const QString text = "EDITAL Nº 2 – IEX. No item 5, onde se lê: Git, leia-se: Git, GitHub e GitLab. A prova objetiva passa para 20/6/2027. "
                             "Fica incluído o item 9 Contêineres com Docker. Fica excluído o item Crase. Inclui-se a disciplina Ética no serviço público, com 5 questões: 1 Código de ética. "
                             "As vagas para pessoas com deficiência passam a 4. A remuneração continua igual à do edital anterior, sem outras mudanças.";
        const QString ti = "s" + app->database()->value("SELECT id FROM plan_subjects ORDER BY position DESC LIMIT 1").toString();
        const QJsonArray changes{
            change({{"operacao", "alterar"}, {"alvo", "plano"}, {"alvo_id", "plano"}, {"campo", "data_prova"}, {"valor_novo", "2027-06-20"}, {"trecho", "A prova objetiva passa para 20/6/2027"}}),
            change({{"operacao", "alterar"}, {"alvo", "item"}, {"alvo_id", idOf("%Git%")}, {"campo", "texto"}, {"valor_novo", "Git, GitHub e GitLab."}, {"trecho", "Git, GitHub e GitLab."},
                    {"assuntos", QJsonArray{QJsonObject{{"nome", "Git"}, {"tamanho", "normal"}}, QJsonObject{{"nome", "GitHub e GitLab"}, {"tamanho", "curto"}}}}}),
            change({{"operacao", "incluir"}, {"alvo", "item"}, {"disciplina_id", "nova1"}, {"valor_novo", "Código de ética."}, {"trecho", "1 Código de ética."}}),
            change({{"operacao", "incluir"}, {"alvo", "disciplina"}, {"alvo_id", "nova1"}, {"nome", "Ética no serviço público"}, {"valor_novo", "5"}, {"trecho", "Ética no serviço público, com 5 questões"}}),
            change({{"operacao", "incluir"}, {"alvo", "item"}, {"disciplina_id", ti}, {"valor_novo", "Contêineres com Docker."}, {"trecho", "Contêineres com Docker."}}),
            change({{"operacao", "excluir"}, {"alvo", "item"}, {"alvo_id", idOf("%crase%")}, {"trecho", "Fica excluído o item Crase"}}),
            change({{"operacao", "alterar"}, {"alvo", "disciplina"}, {"alvo_id", ti}, {"campo", "questoes"}, {"valor_novo", "30"}, {"trecho", "esta frase ninguém escreveu"}}),
            change({{"operacao", "excluir"}, {"alvo", "item"}, {"alvo_id", "i999"}, {"trecho", "sem outras mudanças"}}),
            change({{"operacao", "alterar"}, {"alvo", "plano"}, {"alvo_id", "plano"}, {"campo", "cargo"}, {"valor_novo", "Analista de Sistemas"}, {"trecho", "EDITAL"}})};
        canned.answers["amendment"] = {QJsonObject{{"tipo", "somente_alteracoes"}, {"alteracoes", changes}, {"avisos", QJsonArray{"Mudam as vagas para pessoas com deficiência."}}}};
        QVERIFY(importer->openText(text));
        QTRY_COMPARE(importer->step(), QString("draft"));
        QCOMPARE(canned.asked.size(), 1);
        QVERIFY(canned.asked[0].prompt.contains("PLANO_ATUAL") && canned.asked[0].prompt.contains(ti));
        QVERIFY(!canned.asked[0].prompt.contains("correct"));  // nothing about the results
        // What is the same already isn't a change, and what has no place is told.
        QCOMPARE(importer->amendment().changes.size(), 7);
        QCOMPARE(importer->view()["warnings"].toStringList().size(), 2);
        const QVariantMap invented = importer->rows()->at(rowOf("Questions"));
        QVERIFY(!invented["on"].toBool() && !invented["doubt"].toString().isEmpty());
        // Nothing happens before the whole is confirmed; leaving loses nothing.
        QCOMPARE(count("SELECT COUNT(*) FROM plan_subjects"), subjects);
        importer->toggle(importer->rows()->at(rowOf("The whole subject"))["change"].toInt());
        QVERIFY(!importer->rows()->at(rowOf("Código de ética"))["on"].toBool());
        QVERIFY(importer->canUndo());
        importer->undo();
        QVERIFY(importer->rows()->at(rowOf("Código de ética"))["on"].toBool());
        importer = std::make_unique<Importer>(app.get(), &canned, &picker, dir->path(), &clock);
        QCOMPARE(importer->step(), QString("draft"));
        QVERIFY(importer->amending());
        QVERIFY(importer->rows()->at(rowOf("Código de ética"))["on"].toBool());
        QVERIFY(importer->amend());
        QCOMPARE(importer->step(), QString("idle"));
        QCOMPARE(app->database()->value("SELECT exam_on FROM plans").toString(), QString("2027-06-20"));
        QCOMPARE(count("SELECT COUNT(*) FROM plan_subjects"), subjects + 1);
        QCOMPARE(count("SELECT question_count FROM plan_subjects ORDER BY position DESC LIMIT 1"), 5);
        QCOMPARE(count("SELECT COUNT(*) FROM syllabus_items WHERE removed_at IS NULL"), items + 2 - 1);
        QCOMPARE(count("SELECT COUNT(*) FROM syllabus_items WHERE removed_at IS NOT NULL"), 1);
        // The topic is the same one, with one more beside it.
        QCOMPARE(count("SELECT COUNT(*) FROM syllabus_item_topics x JOIN syllabus_items i ON i.id = x.item_id WHERE i.text LIKE 'Git,%'"), 2);
        QCOMPARE(count("SELECT COUNT(*) FROM syllabus_item_topics WHERE topic_id = " + QString::number(git)), 1);
        QCOMPARE(count("SELECT COUNT(*) FROM plan_documents WHERE kind = 'amendment'"), 1);
        QCOMPARE(app->database()->rows("PRAGMA foreign_key_check").size(), 0);
        app->undo();
        QCOMPARE(count("SELECT COUNT(*) FROM plan_subjects"), subjects);
        QCOMPARE(count("SELECT COUNT(*) FROM syllabus_items WHERE removed_at IS NULL"), items);
        QCOMPARE(importer->step(), QString("draft"));
    }

    // A bet the notice brings loses its mark, and the topics typed for it
    // may go; a likely subject it does not have is offered to leave.
    void theNoticeSettlesTheGuesses() {
        plan();
        app->database()->run("UPDATE plans SET notice_out = 0, exam_on = NULL");
        const int bet = count("SELECT id FROM plan_subjects ORDER BY position DESC LIMIT 1");
        app->database()->run("UPDATE plan_subjects SET guess = 'bet' WHERE id = ?", {bet});
        app->database()->run("INSERT INTO syllabus_items (plan_subject_id, position, text, check_status) VALUES (?, 99, 'Tópico digitado', 'manual')", {bet});
        QVERIFY(app->addGuess("Segurança da Informação", "OWASP Top 10. OAuth 2.0 e OpenID Connect.", "low", 2));
        Canned canned;
        canned.answers["amendment"] = {QJsonObject{{"tipo", "edital_completo"}}};
        canned.answers["overview"] = {object(data("overview.json"))};
        canned.answers["syllabus"] = {object(data("syllabus.json"))};
        importer = std::make_unique<Importer>(app.get(), &canned, &picker, dir->path(), &clock);
        importer->setAmending(true);
        QVERIFY(importer->openText(data("edital.txt") + "\nNova edição."));
        QTRY_COMPARE(importer->step(), QString("role"));
        importer->pickRole("Analista de Sistemas");
        QTRY_COMPARE(importer->step(), QString("draft"));
        bool confirmed = false, typed = false, gone = false;
        for (const Amendment::Change &one : importer->amendment().changes) {
            confirmed = confirmed || (one.field == "aposta" && one.id == QString("s%1").arg(bet) && one.on);
            typed = typed || (one.op == "remove" && one.target == "item" && one.name == "Tópico digitado" && !one.on);
            gone = gone || (one.op == "remove" && one.target == "subject" && one.name == "Segurança da Informação" && one.on);
        }
        QVERIFY(confirmed);
        QVERIFY(typed);
        QVERIFY(gone);
        QVERIFY(importer->amend());
        QVERIFY(app->database()->value("SELECT guess FROM plan_subjects WHERE id = ?", {bet}).isNull());
        QCOMPARE(count("SELECT COUNT(*) FROM syllabus_items WHERE text = 'Tópico digitado' AND removed_at IS NULL"), 1);
        QCOMPARE(count("SELECT COUNT(*) FROM plan_subjects WHERE label = 'Segurança da Informação'"), 0);
        QCOMPARE(app->database()->rows("PRAGMA foreign_key_check").size(), 0);
    }

    void aWholeNoticeIsComparedHere() {
        plan();
        app->database()->run("UPDATE plans SET notice_out = 0, exam_on = NULL");
        const int items = count("SELECT COUNT(*) FROM syllabus_items"), git = count("SELECT id FROM topics WHERE name = 'Git'");
        Canned canned;
        canned.answers["amendment"] = {QJsonObject{{"tipo", "edital_completo"}}};
        canned.answers["overview"] = {object(data("overview.json"))};
        QJsonObject same = object(data("syllabus.json"));
        canned.answers["syllabus"] = {same};
        importer = std::make_unique<Importer>(app.get(), &canned, &picker, dir->path(), &clock);
        importer->setAmending(true);
        QVERIFY(importer->openText(data("edital.txt") + "\nNova edição."));
        QTRY_COMPARE(importer->step(), QString("role"));
        QVERIFY(canned.asked.last().prompt.contains("ÁREA PREFERIDA: Analista de Sistemas"));
        importer->pickRole("Analista de Sistemas");
        QTRY_COMPARE(importer->step(), QString("draft"));
        // The same notice again: the date and the notice being out, and
        // nothing about what is asked.
        for (const Amendment::Change &one : importer->amendment().changes)
            QVERIFY2(one.target == "plan" || !one.on, qPrintable(one.op + ' ' + one.target + ' ' + one.field + ' ' + one.name + ": " + one.before + " > " + one.after));
        QVERIFY(rowOf("Exam date") >= 0 && rowOf("Notice") >= 0);

        // Another one: an item reworded, one gone, one new, a subject renamed.
        QString other = data("syllabus.json"), text = data("edital.txt");
        importer->discard();
        QJsonArray subjects = same["disciplinas"].toArray();
        QJsonObject last = subjects.last().toObject();
        QJsonArray list = last["itens"].toArray();
        const QString gone = list[0].toObject()["trecho"].toString();
        list.removeAt(0);
        list << QJsonObject{{"numero", "9"}, {"trecho", "Inteligência artificial generativa."}, {"pagina", 2}, {"assuntos", QJsonArray{QJsonObject{{"nome", "IA generativa"}, {"tamanho", "longo"}}}}};
        last["itens"] = list;
        subjects[subjects.size() - 1] = last;
        same["disciplinas"] = subjects;
        canned.answers["syllabus"] = {same};
        importer->setAmending(true);
        text.replace(gone, "Inteligência artificial generativa.");
        QVERIFY(importer->openText(text));
        QTRY_COMPARE(importer->step(), QString("role"));
        importer->pickRole("Analista de Sistemas");
        QTRY_COMPARE(importer->step(), QString("draft"));
        QCOMPARE(importer->rows()->at(rowOf("Inteligência"))["op"].toString(), QString("add"));
        QCOMPARE(importer->rows()->at(rowOf(gone))["op"].toString(), QString("remove"));
        QVERIFY(importer->amend());
        QCOMPARE(count("SELECT notice_out FROM plans"), 1);
        QCOMPARE(count("SELECT COUNT(*) FROM syllabus_items WHERE removed_at IS NULL"), items);
        QCOMPARE(count("SELECT id FROM topics WHERE name = 'Git'"), git);
    }

    void theSameExamIsRecognized() {
        plan();
        Canned canned;
        QJsonObject overview = object(data("overview.json"));
        canned.answers["overview"] = {overview};
        canned.answers["syllabus"] = {object(data("syllabus.json"))};
        importer = std::make_unique<Importer>(app.get(), &canned, &picker, dir->path(), &clock);
        QVERIFY(!importer->amending());
        QVERIFY(importer->openText(data("edital.txt") + "\nEdição seguinte."));
        QTRY_COMPARE(importer->step(), QString("role"));
        // It offers to update, and the user may still want another plan.
        QCOMPARE(importer->view()["twin"].toString(), QString("IEX"));
        QVERIFY(importer->amending());
        importer->update(false);
        QVERIFY(!importer->amending());
        importer = std::make_unique<Importer>(app.get(), &canned, &picker, dir->path(), &clock);
        QVERIFY(importer->view()["twin"].toString() == "IEX" || importer->step() != "role");
        importer->update(true);
        importer->pickRole("Analista de Sistemas");
        QTRY_COMPARE(importer->step(), QString("draft"));
        QVERIFY(importer->amending());
        importer->discard();
        // Another court of justice is another exam, however alike the names.
        app->database()->run("UPDATE plans SET organization_name = 'Tribunal de Justiça do Estado do Ceará (TJCE)'");
        overview["orgao"] = QJsonObject{{"valor", "Tribunal de Justiça do Estado do Amazonas (TJAM)"}, {"trecho", ""}, {"pagina", 1}};
        canned.answers["overview"] = {overview};
        QVERIFY(importer->openText(data("edital.txt") + "\nTJAM."));
        QTRY_COMPARE(importer->step(), QString("role"));
        QVERIFY(importer->view()["twin"].toString().isEmpty() && !importer->amending());
    }

    void anotherExamStartsFromWhatIsKnown() {
        app->createPlan("BACEN", 2, {}, {});
        app->setVisiting(true);
        app->paste("# Português\nUso da crase\nPontuação\n# Engenharia de Software\nGit\nScrum\n", {});
        app->setVisiting(false);
        app->database()->run("UPDATE subjects SET initial_level = 4 WHERE name = 'Português'");
        app->database()->run("UPDATE topics SET theory_done_on = '2027-01-10' WHERE name IN ('Uso da crase', 'Git')");
        const int mine = count("SELECT id FROM plans"), crase = count("SELECT id FROM topics WHERE name = 'Uso da crase'"), git = count("SELECT id FROM topics WHERE name = 'Git'");
        Canned canned;
        canned.answers["overview"] = {object(data("overview.json"))};
        canned.answers["syllabus"] = {object(data("syllabus.json"))};
        importer = std::make_unique<Importer>(app.get(), &canned, &picker, dir->path(), &clock);
        QVERIFY(importer->openText(data("edital.txt")));
        importer->agree();
        QTRY_COMPARE(importer->step(), QString("role"));
        importer->pickRole("Analista de Sistemas");
        QTRY_COMPARE(importer->step(), QString("draft"));
        for (int at = importer->nextPending(-1); at >= 0; at = importer->nextPending(-1))
            importer->settle(importer->rows()->at(at), true);
        const int sharedBefore = importer->comparison()["shared"].toInt();
        QVERIFY(sharedBefore >= 1);  // Git, by its name
        QVERIFY(!importer->comparison()["matched"].toBool());

        // The answer names lines by number: a right one, a doubt, and nonsense.
        importer->match();
        QVERIFY(importer->busy() && importer->matching());
        const QStringList lines = canned.asked.last().prompt.split('\n');
        auto number = [&](const QString &what) {
            for (const QString &line : lines)
                if (line.contains(" | ") && line.contains(what))
                    return line.section(" | ", 0, 0).toInt();
            return 0;
        };
        QVERIFY(number("| Emprego do sinal indicativo de crase") && number("Uso da crase") && number("Scrum"));
        QVERIFY(!canned.asked.last().prompt.contains("2027-01-10"));
        importer->cancel();
        QVERIFY(!importer->busy());
        QCOMPARE(importer->step(), QString("draft"));
        auto pair = [](int fresh, int known, const char *degree) { return QJsonObject{{"novo", fresh}, {"conhecido", known}, {"grau", degree}}; };
        canned.answers["equivalences"] = {QJsonObject{{"pares", QJsonArray{pair(number("| Emprego do sinal indicativo de crase"), number("Uso da crase"), "mesmo"), pair(number("| Concord"), number("Scrum"), "parecido"),
                                                                           pair(9999, 1, "mesmo"), pair(1, 9999, "mesmo")}}}};
        importer->match();
        QTRY_VERIFY(!importer->matching());
        QCOMPARE(importer->proposal().links.size(), 2);
        QVERIFY(importer->proposal().links[0].on && !importer->proposal().links[1].on);
        QCOMPARE(importer->comparison()["shared"].toInt(), sharedBefore + 1);
        QCOMPARE(importer->comparison()["studied"].toInt(), 2);
        importer->toggleLink(0);
        QCOMPARE(importer->comparison()["shared"].toInt(), sharedBefore);
        importer->undo();
        QCOMPARE(importer->comparison()["shared"].toInt(), sharedBefore + 1);

        // Only kept: nothing of today changes.
        const int tasks = count("SELECT COUNT(*) FROM tasks");
        QVERIFY(importer->create({{"name", "IEX"}, {"options", 2}, {"start", "2027-02-01"}, {"exam", "2027-06-13"}, {"focus", false}}));
        QCOMPARE(app->plan()["id"].toInt(), mine);
        QCOMPARE(count("SELECT COUNT(*) FROM tasks"), tasks);
        QCOMPARE(count("SELECT id FROM plans WHERE is_goal = 1"), mine);
        const int other = count("SELECT id FROM plans WHERE name = 'IEX'");
        const QString in = "SELECT COUNT(*) FROM syllabus_item_topics x JOIN syllabus_items i ON i.id = x.item_id JOIN plan_subjects p ON p.id = i.plan_subject_id WHERE p.plan_id = %1 AND x.topic_id = %2";
        QCOMPARE(count(in.arg(other).arg(crase)), 1);
        QCOMPARE(count(in.arg(other).arg(git)), 1);
        QCOMPARE(count("SELECT COUNT(*) FROM topics WHERE name = 'Crase'"), 0);  // the same one, not a second
        QCOMPARE(count("SELECT initial_level FROM subjects WHERE name = 'Língua Portuguesa'"), 4);
        QVERIFY(app->activatePlan(other));
        QCOMPARE(app->comeback()["goalName"].toString(), QString("BACEN"));
        QCOMPARE(app->database()->rows("PRAGMA foreign_key_check").size(), 0);
    }

    void anUnrelatedDocumentIsRefused() {
        plan();
        Canned canned;
        canned.answers["amendment"] = {QJsonObject{{"tipo", "nao_relacionado"}}};
        importer = std::make_unique<Importer>(app.get(), &canned, &picker, dir->path(), &clock);
        importer->setAmending(true);
        QVERIFY(importer->openText(QString("Receita de bolo de cenoura. ").repeated(20)));
        QTRY_COMPARE(importer->step(), QString("failed"));
        QVERIFY(importer->view()["error"].toString().contains("this plan"));
        importer->discard();
        QVERIFY(!importer->amending());
    }

    void aLongNoticeIsReadInParts() {
        // 150 pages of other roles, then the fixture.
        QStringList pages;
        for (int i = 0; i < 150; ++i)
            pages << QString("Cargo %1. ").arg(i) + QString("Conteúdo específico de outro cargo, que não interessa aqui. ").repeated(55);
        const QString text = pages.join('\f') + '\f' + data("edital.txt");
        Canned canned;
        QJsonObject first = object(data("overview.json")), second = first, middle = first;
        const QJsonArray roles = first["cargos"].toArray();
        first["cargos"] = QJsonArray{roles[1]};
        first["sugerido_id"] = "";
        canned.answers["overview"] = {first, second};
        canned.answers["triage"] = {QJsonObject{{"paginas", QJsonArray()}}, QJsonObject{{"paginas", QJsonArray{151, 152}}}};
        canned.answers["syllabus"] = {object(data("syllabus.json"))};
        importer = std::make_unique<Importer>(app.get(), &canned, &picker, dir->path(), &clock);
        QVERIFY(importer->openText(text));
        importer->agree();
        QTRY_COMPARE(importer->step(), QString("role"));
        QCOMPARE(canned.asked.size(), 2);
        QCOMPARE(importer->roles().size(), 2);  // each once
        QVERIFY(importer->roles().first().toMap()["suggested"].toBool());
        importer->pickRole("Analista de Sistemas");
        QVERIFY(!importer->view()["part"].toString().isEmpty());
        QTRY_COMPARE(importer->step(), QString("draft"));
        QCOMPARE(canned.asked.size(), 5);
        const QString sent = canned.asked.last().prompt;
        QVERIFY(sent.contains("[[PÁGINA 1]]") && sent.contains("[[PÁGINA 150]]") && sent.contains("[[PÁGINA 152]]"));
        QVERIFY(!sent.contains("[[PÁGINA 40]]"));
        QVERIFY(sent.size() < 60000);
        // Quotes are still looked for in all of it.
        QCOMPARE(importer->view()["pending"].toInt(), 3);
        importer->discard();
        QVERIFY(importer->openText(QString("palavra ").repeated(60000)));
        QCOMPARE(importer->step(), QString("failed"));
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

    // A real notice, read from the start: OMASTUDY_REAL_NOTICE=<pdf>,
    // OMASTUDY_REAL_ROLE=<role>; the draft goes to OUT, row by row.
    void theRealNotice() {
        if (!qEnvironmentVariableIsSet("OMASTUDY_REAL_NOTICE"))
            QSKIP("By hand only");
        Agent claude;
        Importer real(app.get(), &claude, &picker, dir->path(), &clock);
        real.openFile(qEnvironmentVariable("OMASTUDY_REAL_NOTICE"));
        QTRY_VERIFY_WITH_TIMEOUT(!real.busy(), 600000);
        if (real.step() == "consent") {
            real.agree();
            QTRY_VERIFY_WITH_TIMEOUT(!real.busy(), 600000);
        }
        if (real.step() == "role") {
            for (const QVariant &role : real.roles())
                qInfo().noquote() << "role:" << role.toMap()["name"].toString();
            real.pickRole(qEnvironmentVariable("OMASTUDY_REAL_ROLE", real.roles().first().toMap()["name"].toString()));
            QTRY_VERIFY_WITH_TIMEOUT(!real.busy(), 1500000);
        }
        QVERIFY2(real.step() == "draft", qPrintable(real.step() + real.view()["error"].toString()));
        QFile out(qEnvironmentVariable("OUT"));
        QVERIFY(out.open(QIODevice::WriteOnly | QIODevice::Text));
        QTextStream text(&out);
        for (const QVariantMap &row : real.rows()->rows()) {
            QStringList quotes;
            for (const QVariant &quote : row["quotes"].toList())
                quotes << quote.toMap()["text"].toString();
            text << row["row"].toString() << '\t' << row["name"].toString() << '\t' << quotes.join(" || ") << '\n';
        }
    }

    // The real Claude on a table with a weight for each subject: OMASTUDY_REAL_WEIGHTS=1.
    void theRealWeights() {
        if (!qEnvironmentVariableIsSet("OMASTUDY_REAL_WEIGHTS"))
            return;
        Agent claude;
        Importer real(app.get(), &claude, &picker, dir->path(), &clock);
        QVERIFY(real.openText(QString::fromUtf8("EDITAL Nº 1/2027 - TRIBUNAL FICTÍCIO\nConcurso público para o cargo de Analista de Sistemas. A prova objetiva terá 60 questões de múltipla escolha, com 5 alternativas cada, e será aplicada em 13/6/2027, com duração de 4 horas.\n"
            "QUADRO DE PROVAS - ANALISTA DE SISTEMAS\nDisciplina | Nº de questões | Peso\nLíngua Portuguesa | 20 | 1\nDireito Administrativo | 15 | 1,5\nBanco de Dados | 10 | 3\nEngenharia de Software | 15 | 2\n"
            "A nota será a soma dos acertos multiplicados pelo peso da disciplina.\nCONTEÚDO PROGRAMÁTICO\nLÍNGUA PORTUGUESA: 1 Crase. 2 Pontuação.\nDIREITO ADMINISTRATIVO: 1 Atos administrativos. 2 Poderes administrativos.\n"
            "BANCO DE DADOS: 1 Modelagem relacional. 2 SQL.\nENGENHARIA DE SOFTWARE: 1 Testes de software. 2 Scrum.\n")));
        real.agree();
        QTRY_VERIFY_WITH_TIMEOUT(!real.busy(), 300000);
        if (real.step() == "role") {
            real.pickRole("Analista de Sistemas");
            QTRY_VERIFY_WITH_TIMEOUT(!real.busy(), 600000);
        }
        QVERIFY2(real.step() == "draft", qPrintable(real.step() + real.view()["error"].toString()));
        QStringList got;
        for (const QVariantMap &row : real.rows()->rows())
            if (row["row"] == "subject")
                got << row["name"].toString() + ": " + row["detail"].toString();
        qInfo().noquote() << got.join("\n");
        QVERIFY(got.join('\n').contains("Banco de Dados: 10 questions, 3 points each, 29%"));
    }

    // The user's own plan and the real amendment to it: by hand, with
    // OMASTUDY_REAL_DB (a folder with a copy) and OMASTUDY_REAL_PDF.
    void theRealAmendment() {
        if (!qEnvironmentVariableIsSet("OMASTUDY_REAL_PDF"))
            return;
        FixedClock now(QDateTime::currentDateTime());
        Backend mine(qEnvironmentVariable("OMASTUDY_REAL_DB"), &now);
        mine.open();
        QVERIFY(mine.hasPlan());
        if (const int most = qEnvironmentVariableIntValue("OMASTUDY_REAL_MOST")) {
            Importer::maxCharacters = most;
            Importer::blockCharacters = most * 3 / 4;
        }
        Agent claude;
        Importer real(&mine, &claude, &picker, qEnvironmentVariable("OMASTUDY_REAL_DB"), &now);
        if (real.step() != "idle")
            real.discard();
        real.setAmending(qEnvironmentVariable("OMASTUDY_REAL_KIND") != "new");
        QElapsedTimer time;
        time.start();
        auto wait = [&] {
            QTRY_VERIFY_WITH_TIMEOUT(!real.busy(), 1500000);
            qInfo().noquote() << real.step() << time.elapsed() / 1000 << "s" << real.view()["error"].toString() << real.view()["note"].toString();
        };
        real.openFile(qEnvironmentVariable("OMASTUDY_REAL_PDF"));
        wait();
        if (real.step() == "consent") {
            real.agree();
            wait();
        }
        if (real.step() == "role") {
            for (const QVariant &role : real.roles())
                qInfo().noquote() << "  " << role.toMap()["name"].toString() << "|" << role.toMap()["area"].toString() << (role.toMap()["suggested"].toBool() ? "<-" : "");
            if (qEnvironmentVariableIsSet("OMASTUDY_REAL_STOP"))
                return;
            real.pickRole(qEnvironmentVariable("OMASTUDY_REAL_ROLE", real.roles().first().toMap()["name"].toString()));
            wait();
        }
        QVERIFY(real.step() == "draft");
        qInfo().noquote() << real.view()["chosenText"].toString() << real.view()["alarm"].toString() << "pending" << real.view()["pending"].toInt();
        for (const QVariantMap &row : real.rows()->rows())
            qInfo().noquote() << (row["row"] == "change" ? (row["on"].toBool() ? "[x]" : "[ ]") : "") << row["sign"].toString() << row["name"].toString().left(90) << "|" << row["detail"].toString()
                              << "|" << row["before"].toString().left(70) << "|" << row["topics"].toString().left(80) << "|" << row["doubt"].toString().left(30);
        for (const QString &note : real.view()["warnings"].toStringList())
            qInfo().noquote() << "note:" << note;
        if (real.amending() && real.view()["chosen"].toInt())
            QVERIFY(real.amend());
        QCOMPARE(mine.database()->rows("PRAGMA foreign_key_check").size(), 0);
    }

    // The real Claude, on a copy of the user's plan: OMASTUDY_REAL_MATCH=<folder>.
    void theRealMatch() {
        if (!qEnvironmentVariableIsSet("OMASTUDY_REAL_MATCH"))
            return;
        FixedClock now(QDateTime::currentDateTime());
        Backend mine(qEnvironmentVariable("OMASTUDY_REAL_MATCH"), &now);
        mine.open();
        struct Half : Canned {
            Agent real;
            Half() {
                connect(&real, &Agent::answered, this, &Agent::answered);
                connect(&real, &Agent::failed, this, &Agent::failed);
            }
            void ask(const Request &request) override { request.prompt.contains("TAREFA: equivalences") ? real.ask(request) : Canned::ask(request); }
        } half;
        QJsonObject syllabus = object(data("syllabus.json"));
        QJsonArray subjects;
        const QList<std::pair<QString, QStringList>> asked{
            {"Português", {"Uso do sinal indicativo de crase", "Interpretação textual", "Redação oficial", "Figuras de linguagem"}},
            {"Raciocínio Lógico", {"Proposições e conectivos", "Probabilidade", "Análise combinatória", "Geometria plana"}},
            {"Direito Administrativo", {"Atos da administração pública", "Improbidade (Lei nº 8.429/1992)", "Estatuto dos servidores do Ceará (Lei nº 9.826/1974)", "Lei de Licitações (Lei nº 14.133/2021)"}},
            {"Tecnologia da Informação", {"SQL", "Modelagem de dados relacional", "Conteinerização: Docker e Kubernetes", "Scrum e Kanban", "Testes automatizados", "Processo Judicial Eletrônico (PJe)", "Redes TCP/IP", "Criptografia", "Segurança do trabalho", "COBIT"}}};
        for (const auto &[name, topics] : asked) {
            QJsonArray items;
            for (const QString &topic : topics)
                items << QJsonObject{{"numero", ""}, {"trecho", topic}, {"pagina", 1}, {"assuntos", QJsonArray{QJsonObject{{"nome", topic}, {"tamanho", "normal"}}}}};
            subjects << QJsonObject{{"nome", name}, {"prova_id", "p1"}, {"questoes", QJsonObject{{"valor", "10"}}}, {"cobrada_em", "objetiva"}, {"trecho", name}, {"pagina", 1}, {"itens", items}};
        }
        syllabus["disciplinas"] = subjects;
        half.answers["overview"] = {object(data("overview.json"))};
        half.answers["syllabus"] = {syllabus};
        Importer real(&mine, &half, &picker, qEnvironmentVariable("OMASTUDY_REAL_MATCH"), &now);
        if (real.step() != "idle")
            real.discard();
        QVERIFY(real.openText(data("edital.txt")));
        real.agree();
        QTRY_COMPARE(real.step(), QString("role"));
        real.pickRole("Analista de Sistemas");
        QTRY_COMPARE(real.step(), QString("draft"));
        QElapsedTimer time;
        time.start();
        real.match();
        QTRY_VERIFY_WITH_TIMEOUT(!real.busy(), 300000);
        qInfo() << time.elapsed() / 1000 << "s" << real.comparison()["shared"].toInt() << real.comparison()["fresh"].toInt() << real.comparison()["left"].toInt() << real.comparison()["matched"].toBool();
        for (const Proposal::Link &link : real.proposal().links)
            qInfo().noquote() << (link.on ? "[x]" : "[ ]") << link.subject + " / " + link.topic << " = " << link.nameSubject + " / " + link.name;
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
