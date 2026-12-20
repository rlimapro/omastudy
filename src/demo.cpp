#include "demo.h"

#include <QRandomGenerator>

#include "backend.h"
#include "essays.h"
#include "importer.h"
#include "library.h"
#include "notebook.h"

namespace {

const char *const Syllabus = R"(
# Português
Compreensão de textos
Concordância verbal
Concordância nominal
Regência verbal
Regência nominal
Crase
Pontuação
Colocação pronominal
Tipos e gêneros textuais
Coesão textual
# Engenharia de Software
Padrões de projeto
Testes de software
Requisitos
Arquitetura de microsserviços
Integração contínua
Métodos ágeis
APIs REST
Qualidade de código
# Infraestrutura
TLS
Modelo TCP/IP
Contêineres
Computação em nuvem
Balanceamento de carga
DNS
# Ciência de Dados
Regressão linear
Classificação
Agrupamento
Avaliação de modelos
Redes neurais
# RLM e Estatística
Razão e proporção
Porcentagem
Juros simples
Lógica proposicional
Tabela-verdade
Conjuntos
Probabilidade
# Economia
Inflação
Política monetária
Câmbio
Sistema Financeiro Nacional
# Segurança
Criptografia
Assinatura digital
OWASP Top 10
Gestão de identidades
# Direito Administrativo
Atos administrativos
Licitações
Servidores públicos
# Bancos de Dados
Modelagem relacional
Normalização
SQL
Transações
Índices
# Gestão em TI
Gestão de riscos
ITIL
COBIT
)";

} // namespace

void fillDemo(Backend &app, FixedClock &clock, const char *name) {
    const QString scene = name;
    if (scene == "empty")
        return;
    const QDateTime now = clock.now();
    const int days = scene == "new" ? 0 : 38;
    clock.jumpTo(now.addDays(-days));
    app.dayMayHaveTurned();
    app.createPlan("BACEN · TI", 5, {}, scene == "exam" ? now.date().addDays(95).toString(Qt::ISODate) : QString());
    app.setVisiting(true);
    app.paste(Syllabus, {});
    const int questions[] = {25, 24, 17, 14, 10, 10, 7, 5, 4, 4}, levels[] = {1, 4, 3, 2, 1, 0, 2, 1, 3, 3};
    for (int i = 0; i < 10; ++i) {
        const QVariantMap row = app.subjectRows()->at(i);
        app.editSubject(row["subject"].toInt(), row["name"].toString(), questions[i]);
        app.changeSubjectLevel(row["subject"].toInt(), levels[i]);
    }
    app.selectSubject(app.subjectRows()->at(0)["subject"].toInt());
    app.setVisiting(false);

    QRandomGenerator dice(7);
    for (int day = days; day >= 0 && days; --day) {
        clock.jumpTo(now.addDays(-day));
        app.dayMayHaveTurned();
        // One gap a while ago, then a streak; today is half done.
        int left = day == 13 ? 0 : day == 0 ? app.todayRows()->count() / 2 : 99;
        for (int i = 0; i < app.todayRows()->count() && left > 0; ++i) {
            const QVariantMap row = app.todayRows()->at(i);
            if (row["row"] != "task" || row["done"].toBool() || (day && dice.bounded(9) == 0))
                continue;
            QVariantMap form = app.logForm(row["task"].toInt());
            if (form["kind"] != "theory") {
                form["correct"] = form["kind"] == "review" ? 5 + dice.bounded(3) : 9 + dice.bounded(5);
                form["wrong"] = dice.bounded(5);
            }
            form["rating"] = 2 + dice.bounded(3);
            app.save(form);
            --left;
            i = -1;
        }
    }
    app.dismissNotice();
    app.database()->clearHistory();
    if (scene == "new")
        return;
    for (const QVariantMap &row : app.todayRows()->rows())
        if (row["row"] == "task" && !row["done"].toBool()) {
            app.startTask(row["task"].toInt());
            break;
        }
    clock.advance(8 * 60 + 18);
    app.timer()->poll();
}

void ScriptedAgent::ask(const Request &request) {
    asked << request;
    const int turn = ++m_turn;
    QTimer::singleShot(0, this, [this, turn, task = request.prompt.section("TAREFA: ", 1).section(',', 0, 0)] {
        if (turn != m_turn)
            return;
        if (!trouble.isEmpty())
            return emit failed(trouble, 0, {});
        QFile file(m_folder + '/' + task + ".json");
        if (!file.open(QIODevice::ReadOnly))
            return emit failed("answer", 0, {});
        emit answered(QJsonDocument::fromJson(file.readAll()).object());
    });
}

void fillDemoImport(Importer &importer, const QString &folder, bool check) {
    QObject::connect(&importer, &Importer::changed, &importer, [&importer, check] {
        // Not from inside the change itself.
        QTimer::singleShot(0, &importer, [&importer, check] {
            if (importer.step() == "consent")
                importer.agree();
            else if (check && importer.step() == "role" && !importer.roles().isEmpty())
                importer.pickRole(importer.roles().constFirst().toMap()["name"].toString());
        });
    });
    QFile text(folder + "/edital.txt");
    if (text.open(QIODevice::ReadOnly))
        importer.openText(QString::fromUtf8(text.readAll()));
    else
        importer.openFile(folder + "/edital.pdf");
}

void fillDemoEssays(Essays &essays, Backend &backend) {
    Database *db = backend.database();
    if (!db || !backend.planId())
        return;
    const QString rule = R"({"genero":{"valor":"Dissertação"},"tema":{"valor":"Conhecimentos específicos"},"linhas_max":{"valor":"40"},"pontos":{"valor":"30,00"},"desconto":{"tipo":"por_linha","fator":"6"}})";
    const int part = db->insert("exam_parts", {{"plan_id", backend.planId()}, {"position", 9}, {"name", "P3"}, {"kind", "essay"}, {"essay_rule", rule}});
    essays.refresh();
    essays.addPrompt(part, "Segurança em integração contínua", "Discorra sobre a segurança no ciclo de integração e entrega contínuas.", {}, {});
    const int prompt = essays.addPrompt(part, "Microsserviços e monólitos", "Compare a arquitetura de microsserviços com a monolítica. Em seu texto, aborde: 1) o acoplamento e a implantação; 2) a consistência dos dados; 3) um critério para escolher entre elas.", {}, {});
    essays.open(prompt, 0);
    const QString body = "A arquitetura monolítica reune todas as funções em uma única aplicação, o que simplifica a implantação no início do projeto. Já os microsserviços dividem o sistema em serviços pequenos, implantados de forma independente.\n\n"
                         "Quanto aos dados, o monólito costuma usar um único banco e transações locais. Nos microsserviços, cada serviço é dono dos seus dados, e a consistência passa a ser eventual, obtida com filas e compensações.\n\n"
                         "Portanto a escolha depende do tamanho da equipe e da necessidade de escalar partes do sistema.";
    essays.write(body);
    const QString feedback = R"({"off":false,"aspects":[{"id":"1","text":"Acoplamento e implantação","max":10,"points":8,"comment":"Compara bem a implantação, mas não cita o acoplamento entre módulos."},{"id":"2","text":"Consistência dos dados","max":10,"points":9,"comment":"Correto e direto."},{"id":"3","text":"Critério de escolha","max":10,"points":5,"comment":"O critério aparece só na conclusão, sem exemplo."}],"mistakes":[{"quote":"reune","fix":"reúne","kind":"grafia","why":"O u do hiato leva acento.","at":25,"refused":false},{"quote":"Portanto a escolha","fix":"Portanto, a escolha","kind":"pontuacao","why":"A conjunção deslocada pede vírgula.","at":AT,"refused":false}],"doubts":[],"strong":["Estrutura clara, um parágrafo por aspecto."],"better":["Dê um exemplo no terceiro aspecto: uma equipe pequena começa com o monólito e separa o serviço de pagamentos quando ele precisa escalar."],"outline":["Definir as duas arquiteturas","Acoplamento e implantação","Dados e consistência","Critério, com exemplo"]})";
    db->run("UPDATE essays SET body = ?, finished_at = 1, line_count = 9, feedback = ?, score_points = 20.67, max_points = 30, graded_at = 1 WHERE prompt_id = ?",
            {body, QString(feedback).replace("AT", QString::number(body.indexOf("Portanto a"))), prompt});
    essays.refresh();
}

void fillDemoNotebook(Notebook &notebook, Backend &backend) {
    Database *db = backend.database();
    const int topic = db ? db->value("SELECT id FROM topics WHERE name = 'Crase'").toInt() : 0;
    if (!topic)
        return;
    notebook.addMistakes(topic, "# Assinale a frase em que o sinal de crase está correto.\nA) Voltei à casa cedo.\nB) Refiro-me à aluna nova.\nC) Começou à chover.\nResposta: B\nMarquei: A\nMotivo: confundi\n"
                                "Raciocínio: Achei que casa sempre leva artigo.\n# O acento é obrigatório em “fui a Bahia”. Certo ou errado?\nResposta: Certo\nMarquei: Errado", {}, 0);
    notebook.addCard(topic, "Quando “casa” aceita crase?", "Só quando vem especificada: voltei à casa de meus pais. Sem especificação, não há artigo.");
    notebook.addCard(topic, "Há crase antes de verbo?", "Nunca: verbo não aceita artigo feminino.");
    notebook.saveSummary(topic, "Onde você escorrega\n• “Casa” sem especificação não tem artigo, então não há crase.\n\nRegra\n• Crase é a fusão da preposição a com o artigo a. Faltando um dos dois, não há acento.");
    db->run("UPDATE summaries SET origin = 'agent'");
    notebook.refresh();
}

void fillDemoLibrary(Library &library, Backend &backend) {
    Database *db = backend.database();
    const int topic = db ? db->value("SELECT id FROM topics WHERE name = 'Crase'").toInt() : 0;
    if (!topic)
        return;
    library.open(topic);
    library.addText("Gramática, capítulo 12", "A crase é a fusão da preposição a com o artigo feminino a. Não ocorre crase antes de verbo. Diante da palavra casa sem especificação não há artigo.");
    const char *content = R"({"titulo":"Crase","blocos":[
        {"id":"b1","secao":"objetivos","tipo":"lista","texto":"- Reconhecer quando há **fusão** de preposição e artigo\n- Aplicar o teste do masculino","marca":"","citacoes":[]},
        {"id":"b2","secao":"explicacao","tipo":"titulo","texto":"O que é","marca":"","citacoes":[]},
        {"id":"b3","secao":"explicacao","tipo":"paragrafo","texto":"Crase é o encontro de dois sons iguais. Na escrita, o acento grave avisa que a **preposição a** se juntou ao **artigo a**. Se faltar um dos dois, não há acento.","marca":"fonte","citacoes":[{"trecho":"A crase é a fusão da preposição a com o artigo feminino a.","titulo":"Gramática, capítulo 12","pagina":1}]},
        {"id":"b4","secao":"explicacao","tipo":"tabela","texto":"| Frase | Teste | Crase |\n|---|---|---|\n| Fui à escola | Fui ao colégio | sim |\n| Começou a chover | verbo não tem artigo | não |","marca":"nao_verificado","citacoes":[]},
        {"id":"b5","secao":"pegadinhas","tipo":"paragrafo","texto":"“Casa”, quando é o próprio lar, vem sem artigo: voltei a casa. Especificada, ganha artigo: voltei à casa de meus pais.","marca":"fonte","citacoes":[{"trecho":"Diante da palavra casa sem especificação não há artigo.","titulo":"Gramática, capítulo 12","pagina":1}]}],
        "perguntas":[{"pergunta":"Há crase antes de verbo?","resposta":"Nunca."}],"lacunas":["Crase facultativa antes de nomes próprios femininos."]})";
    db->insert("materials", {{"topic_id", topic}, {"content", QString::fromUtf8(content)}, {"created_at", 1}});
    library.open(topic);
    library.mark("highlight", {{"block", "b3"}, {"quote", "Se faltar um dos dois, não há acento."}}, {});
    library.mark("note", {{"block", "b5"}, {"quote", "voltei a casa"}}, "Errei isto no simulado.");
    library.open(0);
}
