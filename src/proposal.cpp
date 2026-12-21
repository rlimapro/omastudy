#include "proposal.h"

#include "store.h"

#include <QRegularExpression>

namespace {

QString valueOf(const QJsonObject &from, const char *key) { return from[QLatin1String(key)].toObject()["valor"].toString().simplified(); }

// Words of at least two letters; a heading between two lists is all capitals.
bool worthAsking(const QString &text) {
    static const QRegularExpression word(R"(\p{L}{2,})");
    int letters = 0;
    bool small = false;
    auto found = word.globalMatch(text);
    while (found.hasNext()) {
        const QString one = found.next().captured();
        letters += one.size();
        small = small || one != one.toUpper();
    }
    return letters > 3 && small;
}

// Without the number of an item, which a space follows: ".NET" and "3DES" are names.
QString cropped(QString name, bool numbered = true) {
    static const QRegularExpression head(R"(^(?:\d+(?:\.\d+)*[.)\-–]?\s+|[-–•]\s+)+)");
    name = name.simplified();
    static const QRegularExpression listed(R"(^\d+(?:\.\d+)*[.)]\s+)");
    name.remove(numbered ? head : listed);
    while (name.endsWith('.') || name.endsWith(';') || name.endsWith(','))
        name.chop(1);
    const int most = numbered ? 60 : 160;  // a name cut short may become another's
    if (name.size() <= most)
        return name;
    const int space = name.lastIndexOf(' ', most);
    return name.left(space > 20 ? space : most);
}

bool same(const QString &a, const QString &b) { return Store::key(a) == Store::key(b); }

} // namespace

void Proposal::Subject::take(const Subject &other) {
    items += other.items;
    if (scope == "essay" && other.scope != "essay")
        part = other.part;
    if (scope != other.scope)
        scope = "both";
    questions = qMin(500, questions + other.questions);
    points = points > 0 ? points : other.points;
}

QList<Proposal::Topic> Proposal::Subject::topics() const {
    QList<Topic> out;
    QStringList seen;
    for (const Item &item : items) {
        if (item.status == "removed" || item.status == "left")
            continue;
        for (const Topic &topic : item.topics)
            if (const QString key = Store::key(topic.name); !seen.contains(key)) {
                seen << key;
                out << topic;
            }
    }
    return out;
}

std::optional<double> Proposal::amount(const QString &text) {
    static const QRegularExpression number(R"(\d+(?:[.,]\d+)?)");
    if (const auto match = number.match(text); match.hasMatch())
        return match.captured().replace(',', '.').toDouble();
    static const QStringList words{"zero", "um", "dois", "tres", "quatro", "cinco", "seis", "sete", "oito", "nove", "dez"};
    for (const QString &word : Store::key(text).split(' '))
        if (const int n = word == "uma" ? 1 : word == "duas" ? 2 : words.indexOf(word); n >= 0)
            return n;
    return {};
}

int Proposal::minutesIn(const QString &text) {
    static const QRegularExpression hours(R"((\d+)\s*h)", QRegularExpression::CaseInsensitiveOption), minutes(R"((\d+)\s*min)", QRegularExpression::CaseInsensitiveOption),
        clock(R"((\d+)\s*h(?:oras?)?\s*(?:e\s*)?(\d{2})\b)", QRegularExpression::CaseInsensitiveOption);
    if (const auto both = clock.match(text); both.hasMatch())
        return both.captured(1).toInt() * 60 + both.captured(2).toInt();
    return hours.match(text).captured(1).toInt() * 60 + minutes.match(text).captured(1).toInt();
}

Proposal Proposal::read(const QJsonObject &answer, const DocumentText &document) {
    Proposal out;
    out.role = valueOf(answer, "cargo");
    out.organization = valueOf(answer, "orgao");
    out.board = valueOf(answer, "banca");
    out.number = valueOf(answer, "numero_edital");
    const QString exam = valueOf(answer, "data_prova");
    if (const QDate date = QDate::fromString(exam, Qt::ISODate); date.isValid() && date.year() >= 1990 && date.year() <= 2100)
        out.exam = exam;
    else if (!exam.isEmpty())
        out.oddDate = exam;
    out.tentative = answer["data_prova"].toObject()["certeza"] != "confirmada";
    out.minutes = minutesIn(valueOf(answer, "duracao_objetivas"));
    out.least = amount(valueOf(answer, "minimo_conjunto_pontos"));
    out.leastEssay = amount(valueOf(answer, "minimo_discursivas"));
    for (const QJsonValue &warning : answer["avisos"].toArray())
        if (const QString text = warning.toObject()["texto"].toString().simplified(); !text.isEmpty())
            out.warnings << text;

    for (const QJsonValue &value : answer["provas"].toArray()) {
        const QJsonObject from = value.toObject();
        Part part;
        part.id = from["id"].toString();
        part.name = from["nome"].toString().simplified();
        part.kind = from["tipo"] == "objetiva" ? "objective" : from["tipo"] == "discursiva" ? "essay" : "other";
        const QString format = valueOf(from, "formato");
        const int choices = int(amount(valueOf(from, "alternativas")).value_or(0));
        part.options = format == "certo_errado" ? 2 : choices >= 2 && choices <= 10 ? choices : 0;
        part.questions = int(qBound(0., amount(valueOf(from, "questoes")).value_or(0), 500.));
        if (const auto right = amount(valueOf(from, "pontos_por_acerto")); right && *right > 0 && *right <= 100)
            part.right = *right;
        // Whatever way the document puts it, a mistake never adds points.
        part.wrong = -qBound(0., amount(valueOf(from, "pontos_por_erro")).value_or(0), 10.);
        part.blank = qBound(-10., amount(valueOf(from, "pontos_por_branco")).value_or(0), 10.);
        part.least = amount(valueOf(from, "minimo_pontos"));
        for (const QJsonValue &essay : answer["discursivas"].toArray())
            if (essay.toObject()["prova_id"] == from["id"] && part.kind == "essay")
                part.essay = essay.toObject();
        out.parts << part;
    }

    // Points for each question of a subject. A test may repeat what its
    // subjects say; where it says something else, a weight multiplies it.
    auto pointsOf = [&](const QJsonObject &from) {
        const double weight = amount(valueOf(from, "peso")).value_or(0);
        double base = 1;
        for (const Part &part : std::as_const(out.parts))
            if (part.id == from["prova_id"].toString())
                base = part.right;
        if (weight <= 0 || weight > 100 || weight == base)
            return 0.;
        bool repeated = false;
        for (const QJsonValue &other : answer["disciplinas"].toArray())
            repeated = repeated || (other.toObject()["prova_id"] == from["prova_id"] && amount(valueOf(other.toObject(), "peso")).value_or(0) == base);
        return repeated ? weight : qMin(100., weight * base);
    };

    // Each quote is looked for after the one before it; then whatever lies
    // between two of them and belongs to neither was left out.
    QList<int> heads;
    const QJsonArray subjects = answer["disciplinas"].toArray();
    for (const QJsonValue &value : subjects) {
        const QJsonObject from = value.toObject();
        heads << document.find(from["trecho"].toString(), from["pagina"].toInt()).start;
    }
    for (int s = 0; s < subjects.size(); ++s) {
        const QJsonObject from = subjects[s].toObject();
        const QString name = from["nome"].toString().simplified();
        if (Store::key(name).isEmpty())
            continue;
        Subject subject;
        subject.name = name;
        subject.part = from["prova_id"].toString();
        subject.scope = from["cobrada_em"] == "discursiva" ? "essay" : from["cobrada_em"] == "ambas" ? "both" : "objective";
        subject.questions = int(qBound(0., amount(valueOf(from, "questoes")).value_or(0), 500.));
        subject.points = pointsOf(from);
        const auto title = document.find(from["trecho"].toString(), from["pagina"].toInt());
        int cursor = title.found() && !title.layout ? title.end : -1;
        auto between = [&](int start, int end) {
            // Further apart than this, they are two parts of the document.
            if (start < 0 || end <= start || end - start > 2500)
                return;
            DocumentText::Gap gap = document.between(start, end);
            // The number of the item it stops at.
            static const QRegularExpression tail(R"([.;]\s+[\dIVX][\dIVX.]*$)");
            gap.text.remove(tail);
            if (worthAsking(gap.text))
                subject.items << Item{{}, gap.text, gap.page, gap.page, "left", {{cropped(gap.text), "normal"}}};
        };
        for (const QJsonValue &entry : from["itens"].toArray()) {
            const QJsonObject one = entry.toObject();
            Item item;
            item.number = one["numero"].toString().simplified();
            item.quote = one["trecho"].toString().simplified();
            if (DocumentText::normalized(item.quote).isEmpty())
                continue;
            DocumentText::Place place;
            if (cursor >= 0)
                place = document.find(item.quote, one["pagina"].toInt(), cursor);
            if (!place.found())
                place = document.find(item.quote, one["pagina"].toInt());
            item.status = place.found() ? "verified" : "missing";
            item.page = place.found() ? place.pageStart : one["pagina"].toInt();
            item.pageEnd = place.found() ? place.pageEnd : item.page;
            for (const QJsonValue &topic : one["assuntos"].toArray()) {
                const QString size = topic.toObject()["tamanho"].toString();
                const QString named = cropped(topic.toObject()["nome"].toString(), false);
                if (!Store::key(named).isEmpty())
                    item.topics << Topic{named, size == "curto" ? "short" : size == "longo" ? "long" : "normal"};
            }
            if (item.topics.isEmpty())
                item.topics << Topic{cropped(item.quote), "normal"};
            if (Store::key(item.topics.first().name).isEmpty())
                continue;  // only a number
            if (place.found() && !place.layout) {
                between(cursor, place.start);
                cursor = place.end;
            }
            subject.items << item;
        }
        // Up to the next subject, when one follows right away.
        int next = -1;
        for (int head : heads)
            if (head >= cursor && cursor >= 0 && (next < 0 || head < next))
                next = head;
        between(cursor, next);
        Subject *twin = nullptr;
        for (Subject &before : out.subjects)
            if (same(before.name, subject.name))
                twin = &before;
        if (twin)
            twin->take(subject);
        else
            out.subjects << subject;
    }
    for (Part &part : out.parts) {
        int sum = 0;
        for (const Subject &subject : std::as_const(out.subjects))
            sum += subject.part == part.id ? subject.questions : 0;
        if (part.kind == "objective" && part.questions == 0)
            part.questions = sum;
    }
    return out;
}

int Proposal::options() const {
    for (const Part &part : parts)
        if (part.kind == "objective")
            return part.options;
    return 0;
}

int Proposal::pending() const {
    int count = 0;
    for (const Subject &subject : subjects)
        for (const Item &item : subject.items)
            count += item.pending();
    return count;
}

QList<Proposal::Share> Proposal::shares() const {
    QHash<QString, int> given, silent, total;
    QHash<QString, double> right;
    for (const Part &part : parts) {
        total[part.id] = part.questions;
        right[part.id] = part.right;
    }
    for (const Subject &subject : subjects)
        if (subject.scope != "essay") {
            given[subject.part] += subject.questions;
            silent[subject.part] += subject.questions <= 0;
        }
    QList<Share> out;
    double known = 0, sum = 0;
    int counted = 0;
    for (const Subject &subject : subjects) {
        Share share;
        share.points = subject.points > 0 ? subject.points : right.value(subject.part, 1);
        if (subject.scope != "essay") {
            const int left = total[subject.part] - given[subject.part];
            share.estimated = subject.questions <= 0;
            share.questions = !share.estimated ? subject.questions : left > 0 ? left / double(silent[subject.part]) : 0;
            share.weight = share.questions * share.points;
            known += share.weight;
            counted += share.weight > 0;
        }
        out << share;
    }
    for (int i = 0; i < out.size(); ++i) {
        if (subjects[i].scope != "essay" && out[i].weight <= 0)
            out[i].weight = counted ? known / counted : 1;
        sum += out[i].weight;
    }
    for (Share &share : out)
        share.weight = sum > 0 ? share.weight / sum : 0;
    return out;
}

void Proposal::editSubject(int at, const QString &name, int questions) {
    if (at < 0 || at >= subjects.size() || Store::key(name).isEmpty())
        return;
    subjects[at].name = name.simplified();
    subjects[at].questions = qBound(0, questions, 500);
    for (int other = 0; other < subjects.size(); ++other)
        if (other != at && same(subjects[other].name, name)) {
            subjects[other].take(subjects[at]);
            subjects.removeAt(at);
            return;
        }
}

void Proposal::editTopic(int at, const QString &topic, const QString &name, const QString &size) {
    if (at < 0 || at >= subjects.size() || Store::key(name).isEmpty())
        return;
    for (Item &item : subjects[at].items) {
        QList<Topic> kept;
        for (Topic one : std::as_const(item.topics)) {
            if (same(one.name, topic) || same(one.name, name))
                one = {name.simplified(), size};
            bool twice = false;
            for (const Topic &before : std::as_const(kept))
                twice = twice || same(before.name, one.name);
            if (!twice)
                kept << one;
        }
        item.topics = kept;
    }
}

void Proposal::removeTopic(int at, const QString &topic) {
    if (at < 0 || at >= subjects.size())
        return;
    for (Item &item : subjects[at].items) {
        if (item.status == "left" || item.status == "removed")
            continue;
        const int before = item.topics.size();
        item.topics.removeIf([&](const Topic &one) { return same(one.name, topic); });
        if (item.topics.isEmpty() && before)
            item.status = "removed";
    }
}

void Proposal::addTopic(int at, const QString &name, const QString &size) {
    if (at >= 0 && at < subjects.size() && !Store::key(name).isEmpty())
        subjects[at].items << Item{{}, name.simplified(), 0, 0, "manual", {{name.simplified(), size}}};
}

void Proposal::settle(int at, int item, bool keep) {
    if (at < 0 || at >= subjects.size() || item < 0 || item >= subjects[at].items.size())
        return;
    Item &one = subjects[at].items[item];
    if (one.pending())
        one.status = !keep ? "removed" : "accepted";
}

int Proposal::linked(const QString &subject, const QString &topic) const {
    for (const Link &link : links)
        if (link.on && same(link.subject, subject) && same(link.topic, topic))
            return link.id;
    return 0;
}

// --- as it is kept between two visits

QJsonObject Proposal::toJson() const {
    auto number = [](const std::optional<double> &value) { return value ? QJsonValue(*value) : QJsonValue(); };
    QJsonArray partList, subjectList;
    for (const Part &part : parts)
        partList << QJsonObject{{"id", part.id}, {"name", part.name}, {"kind", part.kind}, {"questions", part.questions}, {"options", part.options},
                                {"right", part.right}, {"wrong", part.wrong}, {"blank", part.blank}, {"least", number(part.least)}, {"essay", part.essay}};
    for (const Subject &subject : subjects) {
        QJsonArray items;
        for (const Item &item : subject.items) {
            QJsonArray topics;
            for (const Topic &topic : item.topics)
                topics << QJsonObject{{"name", topic.name}, {"size", topic.size}};
            items << QJsonObject{{"number", item.number}, {"quote", item.quote}, {"page", item.page}, {"pageEnd", item.pageEnd},
                                 {"status", item.status}, {"topics", topics}};
        }
        subjectList << QJsonObject{{"name", subject.name}, {"part", subject.part}, {"scope", subject.scope}, {"questions", subject.questions}, {"points", subject.points}, {"items", items}};
    }
    QJsonArray linkList;
    for (const Link &link : links)
        linkList << QJsonObject{{"subject", link.subject}, {"topic", link.topic}, {"id", link.id}, {"name", link.name}, {"nameSubject", link.nameSubject}, {"on", link.on}};
    return {{"links", linkList}, {"matched", matched}, {"role", role}, {"organization", organization}, {"board", board}, {"number", this->number}, {"exam", exam}, {"oddDate", oddDate}, {"tentative", tentative},
            {"minutes", minutes}, {"least", number(least)}, {"leastEssay", number(leastEssay)}, {"parts", partList}, {"subjects", subjectList},
            {"warnings", QJsonArray::fromStringList(warnings)}};
}

Proposal Proposal::fromJson(const QJsonObject &json) {
    auto number = [](const QJsonValue &value) { return value.isDouble() ? std::optional<double>(value.toDouble()) : std::nullopt; };
    Proposal out;
    out.matched = json["matched"].toBool();
    for (const QJsonValue &value : json["links"].toArray()) {
        const QJsonObject one = value.toObject();
        out.links << Link{one["subject"].toString(), one["topic"].toString(), one["id"].toInt(), one["name"].toString(), one["nameSubject"].toString(), one["on"].toBool()};
    }
    out.role = json["role"].toString();
    out.organization = json["organization"].toString();
    out.board = json["board"].toString();
    out.number = json["number"].toString();
    out.exam = json["exam"].toString();
    out.oddDate = json["oddDate"].toString();
    out.tentative = json["tentative"].toBool();
    out.minutes = json["minutes"].toInt();
    out.least = number(json["least"]);
    out.leastEssay = number(json["leastEssay"]);
    for (const QJsonValue &value : json["warnings"].toArray())
        out.warnings << value.toString();
    for (const QJsonValue &value : json["parts"].toArray()) {
        const QJsonObject from = value.toObject();
        out.parts << Part{from["id"].toString(), from["name"].toString(), from["kind"].toString(), from["questions"].toInt(), from["options"].toInt(),
                          from["right"].toDouble(1), from["wrong"].toDouble(), from["blank"].toDouble(), number(from["least"]), from["essay"].toObject()};
    }
    for (const QJsonValue &value : json["subjects"].toArray()) {
        const QJsonObject from = value.toObject();
        Subject subject{from["name"].toString(), from["part"].toString(), from["scope"].toString(), from["questions"].toInt(), {}, from["points"].toDouble()};
        for (const QJsonValue &entry : from["items"].toArray()) {
            const QJsonObject one = entry.toObject();
            Item item{one["number"].toString(), one["quote"].toString(), one["page"].toInt(), one["pageEnd"].toInt(), one["status"].toString(), {}};
            for (const QJsonValue &topic : one["topics"].toArray())
                item.topics << Topic{topic.toObject()["name"].toString(), topic.toObject()["size"].toString()};
            subject.items << item;
        }
        out.subjects << subject;
    }
    return out;
}
