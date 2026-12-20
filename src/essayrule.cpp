#include "essayrule.h"

#include "proposal.h"

#include <QJsonDocument>
#include <cmath>

EssayRule EssayRule::read(const QString &json) {
    const QJsonObject from = QJsonDocument::fromJson(json.toUtf8()).object();
    const auto value = [&](const char *key) { return from[QLatin1String(key)].toObject()["valor"].toString().simplified(); };
    EssayRule rule;
    rule.genre = value("genero");
    rule.theme = value("tema");
    if (const auto lines = Proposal::amount(value("linhas_max")); lines && *lines >= 1)
        rule.lines = qMin(300, int(*lines));
    if (const auto points = Proposal::amount(value("pontos")); points && *points > 0)
        rule.points = *points;
    rule.minutes = Proposal::minutesIn(value("duracao"));
    const QJsonObject loss = from["desconto"].toObject();
    const auto factor = Proposal::amount(loss["fator"].toString());
    if (factor && loss["tipo"] != "nao_informado") {
        rule.factor = *factor;
        rule.perLine = loss["tipo"] == "por_linha";
    } else {
        rule.standard = true;
        rule.factor = 6 * rule.points / 30;
    }
    return rule;
}

double EssayRule::loss(int mistakes, int lines) const {
    return perLine ? factor * mistakes / qMax(1, lines) : factor * mistakes;
}

int EssayRule::linesOf(const QString &body) {
    int lines = 0;
    for (const QString &paragraph : body.split('\n'))
        if (!paragraph.trimmed().isEmpty())
            lines += (paragraph.simplified().size() + 69) / 70;
    return lines;
}
