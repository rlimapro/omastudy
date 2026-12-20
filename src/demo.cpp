#include "demo.h"

#include <QRandomGenerator>

#include "backend.h"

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
