#include "amendment.h"

#include "database.h"
#include "store.h"

#include <QJsonDocument>
#include <QRegularExpression>
#include <QSet>
#include <cmath>
#include <functional>

namespace {

QString plainNumber(double value) { return QString::number(value, 'g', 10); }
QString number(const QVariant &value) { return value.isNull() ? QString() : plainNumber(value.toDouble()); }

const QSet<QString> Numbers{"questoes", "pontos_por_acerto", "pontos_por_erro", "minimo_pontos", "minimo_discursivas", "duracao_minutos", "linhas_max", "pontos", "alternativas", "peso"};
const QSet<QString> Dates{"data_prova", "inicio", "fim"};
const QMap<QString, QStringList> Fields{
    {"plano", {"cargo", "data_prova", "duracao_minutos", "minimo_pontos", "minimo_discursivas"}},
    {"prova", {"nome", "questoes", "alternativas", "pontos_por_acerto", "pontos_por_erro", "minimo_pontos", "linhas_max", "pontos"}},
    {"data", {"nome", "inicio", "fim"}},
    {"disciplina", {"nome", "questoes", "peso"}},
    {"item", {"texto"}},
};
const QMap<QString, QString> Targets{{"plano", "plan"}, {"prova", "part"}, {"data", "date"}, {"disciplina", "subject"}, {"item", "item"}};

// The value as it is kept, or nothing when it can't be one.
std::optional<QString> valueFor(const QString &field, const QString &text) {
    if (Dates.contains(field)) {
        if (field == "fim" && text.trimmed().isEmpty())
            return QString();
        const QDate date = QDate::fromString(text.trimmed(), Qt::ISODate);
        return date.isValid() && date.year() >= 1990 && date.year() <= 2100 ? std::optional(date.toString(Qt::ISODate)) : std::nullopt;
    }
    if (!Numbers.contains(field))
        return text.trimmed().isEmpty() ? std::nullopt : std::optional(text.simplified());
    if (field == "duracao_minutos")
        if (const int minutes = Proposal::minutesIn(text); minutes > 0)
            return QString::number(qMin(minutes, 900));
    const auto amount = Proposal::amount(text);
    if (!amount)
        return {};
    if (field == "pontos_por_erro")
        return plainNumber(-qMin(*amount, 10.));
    if (field == "pontos_por_acerto" || field == "peso")
        return *amount > 0 && *amount <= 100 ? std::optional(plainNumber(*amount)) : std::nullopt;
    if (field == "alternativas")
        return *amount >= 2 && *amount <= 10 ? std::optional(plainNumber(std::floor(*amount))) : std::nullopt;
    if (field == "questoes" || field == "linhas_max" || field == "duracao_minutos")
        return *amount >= 1 && *amount <= 900 ? std::optional(plainNumber(std::floor(*amount))) : std::nullopt;
    return plainNumber(*amount);
}

QSet<QString> words(const QString &text) {
    static const QRegularExpression word("[^a-z0-9#+]+");
    QSet<QString> out;
    for (const QString &one : Store::key(text).split(word))
        if (one.size() > 2 || (one.size() == 2 && one != "de" && one != "da" && one != "do" && one != "em" && one != "ou" && one != "os" && one != "as"))
            out << one;
    return out;
}

// How much two names share, from 0 to 1.
double likeness(const QString &a, const QString &b) {
    const QSet<QString> left = words(a), right = words(b);
    const int together = (left | right).size();
    return together ? double((left & right).size()) / together : 0;
}

struct Item {
    QString id, subject, number, text;
    bool manual = false, taken = false;
    QList<Amendment::Topic> topics;
};

Item itemFrom(const QJsonObject &from, const QString &subject) {
    Item out{from["id"].toString(), subject, from["numero"].toString(), from["texto"].toString(), from["manual"].toBool(), false, {}};
    for (const QJsonValue &topic : from["assuntos"].toArray())
        out.topics << Amendment::Topic{topic.toObject()["nome"].toString(), topic.toObject()["tamanho"].toString(), topic.toObject()["id"].toInt()};
    return out;
}

// The topics an item ends up with: one it already had, under whatever name
// the new reading gives it, stays the same topic.
QList<Amendment::Topic> merged(const QList<Amendment::Topic> &had, const QList<Amendment::Topic> &now) {
    QList<Amendment::Topic> out, left = had;
    for (const Amendment::Topic &topic : now) {
        int best = -1;
        double most = .5;
        for (int i = 0; i < left.size(); ++i) {
            const double alike = Store::key(left[i].name) == Store::key(topic.name) ? 2 : likeness(left[i].name, topic.name);
            if (alike >= most) {
                most = alike;
                best = i;
            }
        }
        out << (best < 0 ? topic : left.takeAt(best));
    }
    return out.isEmpty() ? had : out;
}

Amendment::Topic topicFrom(const QJsonObject &from) {
    const QString size = from["tamanho"].toString();
    return {Store::wholeName(from["nome"].toString()), size == "curto" ? "short" : size == "longo" ? "long" : "normal"};
}

QString dateKind(const QString &event) {
    static const QMap<QString, QString> kinds{{"inscricao", "registration"}, {"pagamento", "payment"}, {"prova_objetiva", "exam"},
                                              {"prova_discursiva", "essay"}, {"outra_fase", "phase"}, {"resultado", "result"}};
    return kinds.value(event, "other");
}

} // namespace

double Amendment::alike(const QString &a, const QString &b) { return likeness(a, b); }

QJsonObject Amendment::current(Database &db, int plan) {
    const Row row = db.row("SELECT * FROM plans WHERE id = ?", {plan});
    QJsonArray parts, dates, subjects;
    for (const Row &part : db.rows("SELECT * FROM exam_parts WHERE plan_id = ? ORDER BY position", {plan})) {
        const QJsonObject rule = QJsonDocument::fromJson(part["essay_rule"].toString().toUtf8()).object();
        const QString kind = part["kind"].toString();
        QJsonObject one{{"id", QString("p%1").arg(part["id"].toInt())}, {"nome", part["name"].toString()},
                        {"tipo", kind == "objective" ? "objetiva" : kind == "essay" ? "discursiva" : "outra"}, {"questoes", number(part["question_count"])},
                        {"minimo_pontos", number(part["min_points"])}};
        if (kind == "essay") {
            for (const char *key : {"linhas_max", "pontos"})
                one[QLatin1String(key)] = rule[QLatin1String(key)].toObject()["valor"].toString();
        } else {
            one["alternativas"] = number(part["option_count"]);
            one["pontos_por_acerto"] = number(part["points_right"]);
            one["pontos_por_erro"] = number(part["points_wrong"]);
        }
        parts << one;
    }
    for (const Row &date : db.rows("SELECT * FROM plan_dates WHERE plan_id = ? ORDER BY starts_on, id", {plan}))
        dates << QJsonObject{{"id", QString("d%1").arg(date["id"].toInt())}, {"nome", date["name"].toString()}, {"inicio", date["starts_on"].toString()},
                             {"fim", date["ends_on"].toString()}, {"tipo", date["kind"].toString()}};
    for (const Row &subject : db.rows("SELECT ps.*, COALESCE(ps.points_right, e.points_right, 1) AS points FROM plan_subjects ps LEFT JOIN exam_parts e ON e.id = ps.exam_part_id "
                                     "WHERE ps.plan_id = ? ORDER BY ps.position, ps.id", {plan})) {
        QJsonArray items;
        for (const Row &item : db.rows("SELECT * FROM syllabus_items WHERE plan_subject_id = ? AND removed_at IS NULL ORDER BY position, id", {subject["id"]})) {
            QJsonArray topics;
            for (const Row &topic : db.rows("SELECT t.id, t.name, t.size FROM syllabus_item_topics x JOIN topics t ON t.id = x.topic_id WHERE x.item_id = ? ORDER BY x.id", {item["id"]}))
                topics << QJsonObject{{"id", topic["id"].toInt()}, {"nome", topic["name"].toString()}, {"tamanho", topic["size"].toString()}};
            items << QJsonObject{{"id", QString("i%1").arg(item["id"].toInt())}, {"numero", item["number_label"].toString()}, {"texto", item["text"].toString()},
                                 {"assuntos", topics}, {"manual", item["check_status"] == "manual"}};
        }
        subjects << QJsonObject{{"id", QString("s%1").arg(subject["id"].toInt())}, {"nome", subject["label"].toString()}, {"questoes", number(subject["question_count"])}, {"peso", number(subject["points"])},
                                {"prova_id", subject["exam_part_id"].isNull() ? QString() : QString("p%1").arg(subject["exam_part_id"].toInt())},
                                {"cobrada_em", subject["scope"].toString()}, {"itens", items}, {"aposta", subject["guess"].toString()}};
    }
    return {{"plano", QJsonObject{{"id", "plano"}, {"cargo", row["role_name"].toString()}, {"data_prova", row["exam_on"].toString()},
                                  {"duracao_minutos", number(row["exam_minutes"])}, {"minimo_pontos", number(row["min_total_points"])},
                                  {"minimo_discursivas", number(row["min_essay_points"])}}},
            {"provas", parts}, {"datas", dates}, {"disciplinas", subjects}, {"edital_publicado", row["notice_out"].toBool()}};
}

Amendment Amendment::read(const QJsonObject &answer, const DocumentText &document, const QJsonObject &current, const QDate &today) {
    Amendment out;
    QHash<QString, QJsonObject> known;
    QHash<QString, QString> parent;
    known["plano"] = current["plano"].toObject();
    for (const char *list : {"provas", "datas", "disciplinas"})
        for (const QJsonValue &value : current[QLatin1String(list)].toArray()) {
            const QJsonObject one = value.toObject();
            known[one["id"].toString()] = one;
            for (const QJsonValue &item : one["itens"].toArray()) {
                known[item.toObject()["id"].toString()] = item.toObject();
                parent[item.toObject()["id"].toString()] = one["id"].toString();
            }
        }
    static const QMap<QString, QChar> letters{{"prova", 'p'}, {"data", 'd'}, {"disciplina", 's'}, {"item", 'i'}};
    QHash<QString, QString> added;  // subjects this document brings
    QSet<QString> gone, seen;
    for (const QJsonValue &value : answer["avisos"].toArray())
        if (const QString text = value.toString().simplified(); !text.isEmpty())
            out.notes << text;
    const QJsonArray list = answer["alteracoes"].toArray();
    // Subjects first: an item may come before the one it belongs to.
    for (int pass = 0; pass < 2; ++pass)
        for (const QJsonValue &entry : list) {
            const QJsonObject from = entry.toObject();
            const QString target = from["alvo"].toString(), op = from["operacao"].toString(), id = from["alvo_id"].toString().trimmed(), field = from["campo"].toString();
            if ((target == "disciplina") != (pass == 0) || !Targets.contains(target))
                continue;
            Change change;
            change.op = op == "alterar" ? "set" : op == "incluir" ? "add" : "remove";
            change.target = Targets[target];
            change.quote = from["trecho"].toString().simplified();
            const DocumentText::Place place = document.find(change.quote, from["pagina"].toInt());
            change.page = place.found() ? place.pageStart : from["pagina"].toInt();
            if (!place.found()) {
                change.doubt = "missing";
                change.on = false;
            }
            auto lost = [&] {
                const QString what = change.quote.isEmpty() ? from["nome"].toString() : change.quote;
                if (!what.isEmpty())
                    out.notes << QObject::tr("This change couldn't be matched to the plan: “%1”").arg(what.left(200));
            };
            if (change.op == "add") {
                change.name = from["nome"].toString().simplified();
                if (target == "disciplina") {
                    if (Store::key(change.name).isEmpty()) {
                        lost();
                        continue;
                    }
                    change.id = "n" + QString::number(added.size() + 1);
                    added[id] = change.id;
                    change.value = {{"questoes", valueFor("questoes", from["valor_novo"].toString()).value_or(QString())}, {"cobrada_em", "objective"}, {"prova_id", QString()}};
                    change.after = change.name;
                } else if (target == "data") {
                    const auto start = valueFor("inicio", from["inicio"].toString());
                    if (change.name.isEmpty() || !start) {
                        lost();
                        continue;
                    }
                    const QString end = valueFor("fim", from["fim"].toString()).value_or(QString());
                    change.value = {{"tipo", "other"}, {"inicio", *start}, {"fim", end >= *start ? end : QString()}};
                    change.after = *start;
                } else if (target == "item") {
                    const QString subject = from["disciplina_id"].toString().trimmed();
                    change.parent = added.value(subject, known.contains(subject) && subject.startsWith('s') ? subject : QString());
                    change.after = from["valor_novo"].toString().simplified();
                    for (const QJsonValue &topic : from["assuntos"].toArray())
                        if (const Topic one = topicFrom(topic.toObject()); Store::inText(one.name, change.after))
                            change.topics << one;
                    change.name = change.after;
                    if (change.parent.isEmpty() || Store::key(change.after).isEmpty()) {
                        lost();
                        continue;
                    }
                    QStringList pieces;
                    for (const Topic &topic : std::as_const(change.topics))
                        pieces << topic.name;
                    if (!Store::covers(pieces, change.after))
                        change.topics.clear();
                    if (change.topics.isEmpty())
                        change.topics << Topic{Store::wholeName(change.after)};
                } else {
                    lost();
                    continue;
                }
                out.changes << change;
                continue;
            }
            if (!known.contains(id) || (target == "plano" ? id != "plano" : !id.startsWith(letters[target]))) {
                lost();
                continue;
            }
            const QJsonObject &was = known[id];
            change.id = id;
            change.parent = parent.value(id);
            change.name = target == "item" ? was["texto"].toString() : was["nome"].toString();
            if (change.op == "remove") {
                if (target == "plano" || target == "prova" || gone.contains(id)) {
                    if (target == "plano" || target == "prova")
                        lost();
                    continue;
                }
                gone << id;
                change.before = change.name;
                out.changes << change;
                continue;
            }
            const auto now = valueFor(field, from["valor_novo"].toString());
            if (!Fields[target].contains(field) || !now || seen.contains(id + field)) {
                lost();
                continue;
            }
            seen << id + field;
            change.field = field;
            change.before = was[field].toString();
            change.after = *now;
            if (target == "item") {
                const Item item = itemFrom(was, change.parent);
                QList<Topic> named;
                for (const QJsonValue &topic : from["assuntos"].toArray())
                    if (const Topic one = topicFrom(topic.toObject()); Store::inText(one.name, change.after))
                        named << one;
                QStringList pieces;
                for (const Topic &topic : std::as_const(named))
                    pieces << topic.name;
                if (!Store::covers(pieces, change.after))
                    named = {Topic{Store::wholeName(change.after)}};
                change.topics = merged(item.topics, named);
            }
            if (change.before == change.after)
                continue;
            if (field == "data_prova" && QDate::fromString(change.after, Qt::ISODate) < today) {
                change.doubt = "past";
                change.on = false;
            }
            out.changes << change;
        }
    return out;
}

Amendment Amendment::compare(const Proposal &proposal, const QJsonObject &overview, const QJsonObject &current, const QDate &today) {
    Amendment out;
    out.full = true;
    out.notes = proposal.warnings;
    auto set = [&](const QString &target, const QString &id, const QString &name, const QString &field, const QString &before, const QString &after) {
        // What the document doesn't say isn't a change.
        if (after.isEmpty() || before == after)
            return;
        Change change;
        change.op = "set";
        change.target = target;
        change.id = id;
        change.name = name;
        change.field = field;
        change.before = before;
        change.after = after;
        out.changes << change;
    };
    auto known = [](const std::optional<double> &value) { return value ? plainNumber(*value) : QString(); };
    auto count = [](int value) { return value ? QString::number(value) : QString(); };

    const QJsonObject plan = current["plano"].toObject();
    set("plan", "plano", {}, "cargo", plan["cargo"].toString(), proposal.role);
    set("plan", "plano", {}, "data_prova", plan["data_prova"].toString(), proposal.exam);
    const bool past = !proposal.exam.isEmpty() && QDate::fromString(proposal.exam, Qt::ISODate) < today;
    if (past && !out.changes.isEmpty() && out.changes.last().field == "data_prova") {
        out.changes.last().doubt = "past";
        out.changes.last().on = false;
    }
    if (!current["edital_publicado"].toBool() && !proposal.exam.isEmpty() && !past)
        set("plan", "plano", {}, "edital_publicado", "0", "1");
    set("plan", "plano", {}, "duracao_minutos", plan["duracao_minutos"].toString(), count(proposal.minutes));
    set("plan", "plano", {}, "minimo_pontos", plan["minimo_pontos"].toString(), known(proposal.least));
    set("plan", "plano", {}, "minimo_discursivas", plan["minimo_discursivas"].toString(), known(proposal.leastEssay));

    // Dates: the same event by its name, or the only one of its kind.
    QList<QJsonObject> had;
    for (const QJsonValue &value : current["datas"].toArray())
        had << value.toObject();
    QList<Change> dates;
    for (const QJsonValue &value : overview["datas"].toArray()) {
        const QJsonObject now = value.toObject();
        const QString name = now["nome"].toString().simplified(), kind = dateKind(now["evento"].toString());
        const auto start = valueFor("inicio", now["inicio"].toString());
        if (name.isEmpty() || !start)
            continue;
        QString end = valueFor("fim", now["fim"].toString()).value_or(QString());
        if (end < *start)
            end.clear();
        int match = -1;
        double most = .5;
        for (int i = 0; i < had.size(); ++i) {
            const double alike = Store::key(had[i]["nome"].toString()) == Store::key(name) ? 2
                                 : kind != "other" && kind != "result" && kind != "phase" && had[i]["tipo"] == kind ? 1
                                 : likeness(had[i]["nome"].toString(), name) + (had[i]["tipo"] == kind && had[i]["inicio"] == *start ? .51 : 0);
            if (alike > most) {
                most = alike;
                match = i;
            }
        }
        if (match >= 0) {
            const QJsonObject was = had.takeAt(match);
            const int from = out.changes.size();
            set("date", was["id"].toString(), was["nome"].toString(), "inicio", was["inicio"].toString(), *start);
            if (was["fim"].toString() != end) {
                Change change{"set", "date", was["id"].toString(), "fim", {}, was["nome"].toString(), was["fim"].toString(), end, {}, {}, {}, 0, {}, true};
                out.changes << change;
            }
            for (int i = from; i < out.changes.size(); ++i) {
                out.changes[i].quote = now["trecho"].toString().simplified();
                out.changes[i].page = now["pagina"].toInt();
            }
            continue;
        }
        Change change;
        change.op = "add";
        change.target = "date";
        change.name = name;
        change.after = *start;
        change.value = {{"tipo", kind}, {"inicio", *start}, {"fim", end}};
        change.quote = now["trecho"].toString().simplified();
        change.page = now["pagina"].toInt();
        dates << change;
    }
    if (!overview["datas"].toArray().isEmpty())
        for (const QJsonObject &was : std::as_const(had))
            dates << Change{"remove", "date", was["id"].toString(), {}, {}, was["nome"].toString(), was["inicio"].toString(), {}, {}, {}, {}, 0, {}, true};
    out.changes << dates;

    // Tests: the same name, or the same place among those of its kind.
    static const QMap<QString, QString> kinds{{"objetiva", "objective"}, {"discursiva", "essay"}, {"outra", "other"}};
    QList<QJsonObject> tests;
    for (const QJsonValue &value : current["provas"].toArray())
        tests << value.toObject();
    QHash<QString, QString> partId;
    for (int p = 0; p < proposal.parts.size(); ++p) {
        const Proposal::Part &part = proposal.parts[p];
        int match = -1;
        for (int i = 0; i < tests.size() && match < 0; ++i)
            if (kinds[tests[i]["tipo"].toString()] == part.kind && Store::key(tests[i]["nome"].toString()) == Store::key(part.name))
                match = i;
        for (int i = 0; i < tests.size() && match < 0; ++i)
            if (kinds[tests[i]["tipo"].toString()] == part.kind)
                match = i;
        const QString lines = part.essay["linhas_max"].toObject()["valor"].toString(), points = part.essay["pontos"].toObject()["valor"].toString();
        if (match < 0) {
            Change change;
            change.op = "add";
            change.target = "part";
            change.id = "np" + QString::number(p + 1);
            change.name = part.name.isEmpty() ? "P" + QString::number(p + 1) : part.name;
            change.after = change.name;
            change.value = {{"kind", part.kind}, {"questions", part.questions}, {"options", part.options ? part.options : proposal.options() ? proposal.options() : 5},
                            {"right", part.right}, {"wrong", part.wrong}, {"blank", part.blank}, {"least", known(part.least)}, {"essay", part.essay}};
            partId[part.id] = change.id;
            out.changes << change;
            continue;
        }
        const QJsonObject was = tests.takeAt(match);
        const QString id = was["id"].toString(), name = was["nome"].toString();
        partId[part.id] = id;
        set("part", id, name, "questoes", was["questoes"].toString(), count(part.questions));
        set("part", id, name, "minimo_pontos", was["minimo_pontos"].toString(), known(part.least));
        if (part.kind == "essay") {
            set("part", id, name, "linhas_max", was["linhas_max"].toString(), lines);
            set("part", id, name, "pontos", was["pontos"].toString(), points);
        } else {
            set("part", id, name, "alternativas", was["alternativas"].toString(), count(part.options));
            set("part", id, name, "pontos_por_acerto", was["pontos_por_acerto"].toString(), plainNumber(part.right));
            set("part", id, name, "pontos_por_erro", was["pontos_por_erro"].toString(), plainNumber(part.wrong));
        }
    }
    if (!proposal.parts.isEmpty())
        for (const QJsonObject &was : std::as_const(tests))
            out.changes << Change{"remove", "part", was["id"].toString(), {}, {}, was["nome"].toString(), was["nome"].toString(), {}, {}, {}, {}, 0, {}, true};

    // Subjects: by name, then by the nearest name.
    QList<QJsonObject> subjects;
    for (const QJsonValue &value : current["disciplinas"].toArray())
        subjects << value.toObject();
    QHash<int, int> pair;
    QSet<int> used;
    for (int s = 0; s < proposal.subjects.size(); ++s)
        for (int i = 0; i < subjects.size(); ++i)
            if (!used.contains(i) && !pair.contains(s) && Store::key(subjects[i]["nome"].toString()) == Store::key(proposal.subjects[s].name)) {
                pair[s] = i;
                used << i;
            }
    // The notice's own subjects first: a bet or a likely one only takes a
    // name none of them was near.
    for (const bool guessed : {false, true})
        for (int s = 0; s < proposal.subjects.size(); ++s) {
            if (pair.contains(s))
                continue;
            int best = -1;
            double most = .5;
            for (int i = 0; i < subjects.size(); ++i)
                if (const double alike = likeness(subjects[i]["nome"].toString(), proposal.subjects[s].name);
                    !used.contains(i) && subjects[i]["aposta"].toString().isEmpty() != guessed && alike >= most) {
                    most = alike;
                    best = i;
                }
            if (best >= 0) {
                pair[s] = best;
                used << best;
            }
        }
    QHash<QString, QList<Item>> items;
    for (const QJsonObject &subject : std::as_const(subjects))
        for (const QJsonValue &value : subject["itens"].toArray())
            items[subject["id"].toString()] << itemFrom(value.toObject(), subject["id"].toString());
    auto takeFrom = [&](const QString &subject, const std::function<bool(const Item &)> &fits) -> Item * {
        for (Item &item : items[subject])
            if (!item.taken && fits(item)) {
                item.taken = true;
                return &item;
            }
        return nullptr;
    };
    struct Fresh {
        QString subject, normal;
        const Proposal::Item *item;
    };
    QList<Fresh> fresh;
    int made = 0;
    for (int s = 0; s < proposal.subjects.size(); ++s) {
        const Proposal::Subject &now = proposal.subjects[s];
        QString id;
        if (pair.contains(s)) {
            const QJsonObject &was = subjects[pair[s]];
            id = was["id"].toString();
            const QString name = was["nome"].toString();
            if (Store::key(name) != Store::key(now.name))
                set("subject", id, name, "nome", name, now.name);
            set("subject", id, name, "questoes", was["questoes"].toString(), count(now.questions));
            if (now.points > 0)  // else it goes with its test
                set("subject", id, name, "peso", was["peso"].toString(), plainNumber(now.points));
            set("subject", id, name, "cobrada_em", was["cobrada_em"].toString(), now.scope);
            if (partId.contains(now.part))
                set("subject", id, name, "prova_id", was["prova_id"].toString(), partId[now.part]);
            // A bet or a likely subject the notice brings: one as any other now.
            if (const QString guess = was["aposta"].toString(); !guess.isEmpty())
                out.changes << Change{"set", "subject", id, "aposta", {}, name, guess, {}, {}, {}, {}, 0, {}, true};
        } else {
            Change change;
            change.op = "add";
            change.target = "subject";
            change.id = id = "n" + QString::number(++made);
            change.name = change.after = now.name;
            change.value = {{"questoes", count(now.questions)}, {"peso", now.points > 0 ? plainNumber(now.points) : QString()}, {"cobrada_em", now.scope}, {"prova_id", partId.value(now.part)}};
            out.changes << change;
        }
        for (const Proposal::Item &item : now.items) {
            if (item.status == "removed")
                continue;
            const QString normal = DocumentText::normalized(item.quote);
            if (!takeFrom(id, [&](const Item &was) { return DocumentText::normalized(was.text) == normal; }))
                fresh << Fresh{id, normal, &item};
        }
    }
    // What is left on both sides of a subject: an item written another way, or
    // moved from another subject, is still the same one.
    for (const Fresh &one : std::as_const(fresh)) {
        Change change;
        change.target = "item";
        change.parent = one.subject;
        change.after = one.item->quote;
        change.quote = one.item->quote;
        change.page = one.item->page;
        change.doubt = one.item->pending() ? one.item->status : QString();
        change.on = !one.item->pending();
        change.value = {{"numero", one.item->number}};
        for (const Proposal::Topic &topic : one.item->topics)
            change.topics << Topic{topic.name, topic.size};
        Item *was = nullptr;
        if (!one.item->pending()) {
            double most = .5;
            for (Item &item : items[one.subject])
                if (const double alike = likeness(item.text, one.item->quote) + (item.number == one.item->number ? .01 : 0); !item.taken && alike >= most) {
                    most = alike;
                    was = &item;
                }
        }
        if (was) {
            was->taken = true;
            change.op = "set";
            change.field = "texto";
            change.id = was->id;
            change.name = change.before = was->text;
            change.topics = merged(was->topics, change.topics);
        } else {
            change.op = "add";
            change.name = change.after;
            for (auto it = items.begin(); it != items.end(); ++it)
                for (const Item &item : std::as_const(*it))
                    if (!item.taken && it.key() != one.subject && DocumentText::normalized(item.text) == one.normal)
                        change.topics = item.topics;
        }
        out.changes << change;
    }
    for (int i = 0; i < subjects.size(); ++i) {
        const QString id = subjects[i]["id"].toString(), name = subjects[i]["nome"].toString();
        if (!used.contains(i)) {
            out.changes << Change{"remove", "subject", id, {}, {}, name, name, {}, {}, {}, {}, 0, {}, true};
            continue;
        }
        // What the user added stays; of a guessed subject, the topics typed
        // that the notice has not may go, if the user ticks them.
        const bool guessed = !subjects[i]["aposta"].toString().isEmpty();
        for (const Item &item : std::as_const(items[id]))
            if (!item.taken && (!item.manual || guessed))
                out.changes << Change{"remove", "item", item.id, {}, id, item.text, item.text, {}, {}, item.topics, {}, 0, {}, !item.manual};
    }
    return out;
}

void Amendment::toggle(int at, bool on) {
    if (at < 0 || at >= changes.size())
        return;
    changes[at].on = on;
    const QString id = changes[at].id;
    if (changes[at].op == "add" && changes[at].target == "subject") {
        for (Change &change : changes)
            if (change.parent == id && (change.doubt.isEmpty() || !on))
                change.on = on;
    } else if (on) {
        for (Change &change : changes)
            if (change.op == "add" && change.target == "subject" && change.id == changes[at].parent)
                change.on = true;
    }
}

int Amendment::chosen() const {
    int count = 0;
    for (const Change &change : changes)
        count += change.on;
    return count;
}

QJsonObject Amendment::toJson() const {
    QJsonArray list;
    for (const Change &c : changes) {
        QJsonArray topics;
        for (const Topic &topic : c.topics)
            topics << QJsonObject{{"name", topic.name}, {"size", topic.size}, {"id", topic.id}};
        list << QJsonObject{{"op", c.op}, {"target", c.target}, {"id", c.id}, {"field", c.field}, {"parent", c.parent}, {"name", c.name}, {"before", c.before},
                            {"after", c.after}, {"value", c.value}, {"topics", topics}, {"quote", c.quote}, {"page", c.page}, {"doubt", c.doubt}, {"on", c.on}};
    }
    return {{"changes", list}, {"notes", QJsonArray::fromStringList(notes)}, {"full", full}};
}

Amendment Amendment::fromJson(const QJsonObject &json) {
    Amendment out;
    out.full = json["full"].toBool();
    for (const QJsonValue &note : json["notes"].toArray())
        out.notes << note.toString();
    for (const QJsonValue &value : json["changes"].toArray()) {
        const QJsonObject c = value.toObject();
        Change change{c["op"].toString(), c["target"].toString(), c["id"].toString(), c["field"].toString(), c["parent"].toString(), c["name"].toString(),
                      c["before"].toString(), c["after"].toString(), c["value"].toObject(), {}, c["quote"].toString(), c["page"].toInt(), c["doubt"].toString(), c["on"].toBool()};
        for (const QJsonValue &entry : c["topics"].toArray())
            change.topics << Topic{entry.toObject()["name"].toString(), entry.toObject()["size"].toString(), entry.toObject()["id"].toInt()};
        out.changes << change;
    }
    return out;
}
