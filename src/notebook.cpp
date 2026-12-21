#include "notebook.h"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QLocale>
#include <QRandomGenerator>
#include <QRegularExpression>
#include <QUrl>

using namespace planner;

namespace {

constexpr int MostMistakes = 10, MostCharacters = 15000, GuidedCards = 5, GuidedMistakes = 5, PracticeItems = 20;

QString resource(const QString &name) {
    QFile file(":/ai/" + name);
    return file.open(QIODevice::ReadOnly) ? QString::fromUtf8(file.readAll()) : QString();
}

QString fenced(const QString &name, const QString &content) {
    const QString code = QString::number(QRandomGenerator::system()->generate64(), 16);
    return name + ":\n<<<DOCUMENTO " + code + ">>>\n" + content + "\n<<<FIM DOCUMENTO " + code + ">>>\n";
}

QVariant orNull(const QString &text) { return text.trimmed().isEmpty() ? QVariant() : QVariant(text.trimmed()); }

// "B" with what B says, when the question has its choices.
QString withText(const QString &answer, const QString &question) {
    static const QRegularExpression letter("^[A-E]$");
    if (letter.match(answer).hasMatch()) {
        const QRegularExpression choice("^\\s*\\(?" + answer + "\\s*[).:\\-–]\\s*(\\S.*)$", QRegularExpression::CaseInsensitiveOption | QRegularExpression::MultilineOption);
        if (const auto match = choice.match(question); match.hasMatch())
            return answer + ") " + match.captured(1).trimmed();
    }
    return answer;
}

QString reasonCode(const QString &text) {
    const QString key = Store::key(text);
    static const QList<QPair<QString, QString>> words{{"unknown", "unknown"}, {"confused", "confused"}, {"misread", "misread"}, {"careless", "careless"},
                                                      {"nao sabia", "unknown"}, {"confundi", "confused"}, {"li errado", "misread"}, {"leitura", "misread"},
                                                      {"desatencao", "careless"}, {"descuido", "careless"}};
    for (const auto &[word, code] : words)
        if (key.startsWith(word))
            return code;
    return {};
}

} // namespace

Notebook::Notebook(Backend *backend, Agent *agent, Clock *clock, QObject *parent) : QObject(parent), m_backend(backend), m_agent(agent), m_clock(clock) {
    connect(m_agent, &Agent::answered, this, &Notebook::answered);
    connect(m_agent, &Agent::note, this, &Notebook::toast);
    connect(m_agent, &Agent::failed, this, [this](const QString &code, qint64 resumeAt, const QString &) {
        if (m_busy.isEmpty())
            return;
        const QString error = Agent::trouble(code, resumeAt);
        emit notify(tr("Claude couldn't finish"), error, false);
        if (m_busy == "order")
            emit toast(error);
        idle(error);
    });
    connect(m_backend, &Backend::changed, this, &Notebook::build);
    connect(m_backend, &Backend::restored, this, [this] {
        cancel();
        m_items.clear();
        m_guided = -1;
        m_topic = 0;
        m_orders = m_backend->state("orders").toList();
        build();
    });
    m_orders = m_backend->state("orders").toList();
    m_tick.setInterval(1000);
    connect(&m_tick, &QTimer::timeout, this, &Notebook::ticked);
    build();
}

bool Notebook::attempt(const std::function<void()> &change) {
    if (!db())
        return false;
    try {
        db()->begin();
        change();
        db()->commit();
        return true;
    } catch (const DatabaseError &error) {
        db()->rollback();
        emit toast(tr("Nothing was changed: %1").arg(QString::fromUtf8(error.what())));
        return false;
    }
}

// --- the questions

QList<Notebook::Question> Notebook::parse(const QString &text) {
    static const QRegularExpression field(R"(^\s*(resposta(?: certa)?|gabarito|answer|marquei|marcada|chosen|motivo|reason|racioc[íi]nio|reasoning|link)\s*:\s*(.*)$)",
                                          QRegularExpression::CaseInsensitiveOption);
    // Only before a choice: a statement may have lists and equations of its own.
    static const QRegularExpression marked(R"(^\s*(\*|[xX](?=\s))\s*(?:(\(?([A-Ea-e])\s*[).:\-–]\s*\S.*)|(certo|errado|verdadeiro|falso|right|wrong|true|false)\s*[.;]?\s*)$)",
                                           QRegularExpression::CaseInsensitiveOption);
    QList<Question> found;
    QString *open = nullptr;  // a field may go on for several lines
    bool started = false;
    for (QString line : QString(text).remove('\r').split('\n')) {
        if (line.startsWith('#')) {
            found << Question{line.remove(QRegularExpression("^#+\\s*")), {}, {}, {}, {}, {}};
            started = true;
            open = &found.last().text;
            continue;
        }
        if (!started) {
            if (line.trimmed().isEmpty())
                continue;
            found << Question();
            started = true;
            open = &found.last().text;
        }
        Question &one = found.last();
        if (const auto match = marked.match(line); match.hasMatch()) {
            QString &into = match.captured(1) == "*" ? one.answer : one.chosen;
            open = &one.text;
            if (match.captured(4).isEmpty()) {
                into = match.captured(3).toUpper();
                line = match.captured(2);
            } else {  // right or wrong is an answer, and no part of the statement
                into = match.captured(4).left(1).toUpper() + match.captured(4).mid(1).toLower();
                continue;
            }
        }
        if (const auto match = field.match(line); match.hasMatch()) {
            const QString key = Store::key(match.captured(1)), value = match.captured(2).trimmed();
            if (key == "motivo" || key == "reason") {
                one.reason = reasonCode(value);
                open = &one.text;
                continue;
            }
            open = key.startsWith("resposta") || key == "gabarito" || key == "answer" ? &one.answer
                   : key == "marquei" || key == "marcada" || key == "chosen"         ? &one.chosen
                   : key == "link"                                                   ? &one.reference
                                                                                     : &one.reasoning;
            *open = value;
            // Only the reasoning runs on; after the others the question does.
            if (open != &one.reasoning)
                open = &one.text;
            continue;
        }
        *open += (open->isEmpty() ? "" : "\n") + line;
    }
    for (Question &one : found) {
        one.text = one.text.trimmed();
        one.reasoning = one.reasoning.trimmed();
    }
    found.removeIf([](const Question &one) { return one.text.isEmpty() && one.reference.isEmpty(); });
    return found;
}

int Notebook::addMistakes(int topic, const QString &text, const QVariantMap &more, int mock) {
    QList<Question> found = parse(text);
    if (found.isEmpty() || !db() || db()->value("SELECT 1 FROM topics WHERE id = ?", {topic}).isNull())
        return 0;
    if (found.size() == 1) {
        auto fill = [&](QString &into, const char *key) {
            if (const QString value = more[QLatin1String(key)].toString().trimmed(); !value.isEmpty())
                into = value;
        };
        fill(found[0].answer, "answer");
        fill(found[0].chosen, "chosen");
        fill(found[0].reasoning, "reasoning");
        fill(found[0].reason, "reason");
    }
    const int session = mock ? 0 : db()->value("SELECT id FROM sessions WHERE topic_id = ? AND study_on = ? ORDER BY id DESC LIMIT 1", {topic, today()}).toInt();
    const bool ok = attempt([&] {
        for (const Question &one : std::as_const(found))
            db()->insert("mistakes", {{"topic_id", topic}, {"question", orNull(one.text)}, {"answer", orNull(one.answer)}, {"chosen", orNull(one.chosen)},
                                      {"reasoning", orNull(one.reasoning)}, {"reference", orNull(one.reference)}, {"reason", orNull(one.reason)},
                                      {"session_id", session ? QVariant(session) : QVariant()}, {"mock_exam_id", mock ? QVariant(mock) : QVariant()},
                                      {"due_on", m_backend->studyDay().addDays(2).toString(Qt::ISODate)}, {"created_at", m_clock->secs()}});
    });
    if (!ok)
        return 0;
    m_backend->refresh();
    emit toast(tr("%Ln questions kept. They come back in 2 days.", "", found.size()));
    return found.size();
}

bool Notebook::editMistake(int id, const QVariantMap &values) {
    const QString text = values["question"].toString().trimmed(), reference = values["reference"].toString().trimmed();
    if (text.isEmpty() && reference.isEmpty())
        return false;
    const bool ok = attempt([&] {
        db()->update("mistakes", id, {{"question", orNull(text)}, {"answer", orNull(values["answer"].toString())}, {"chosen", orNull(values["chosen"].toString())},
                                      {"reasoning", orNull(values["reasoning"].toString())}, {"reference", orNull(reference)}, {"reason", orNull(values["reason"].toString())}});
    });
    build();
    return ok;
}

// 2, 7 and 21 days after each right answer in a row; a wrong one starts over.
void Notebook::settle(int mistake) {
    int row = 0;
    for (const Row &one : db()->rows("SELECT is_correct FROM mistake_attempts WHERE mistake_id = ? ORDER BY answered_on DESC", {mistake})) {
        if (!one["is_correct"].toBool())
            break;
        ++row;
    }
    const int days = row == 0 ? 2 : row == 1 ? 7 : 21;
    db()->update("mistakes", mistake, {{"due_on", row >= 3 ? QVariant() : QVariant(m_backend->studyDay().addDays(days).toString(Qt::ISODate))}});
}

QVariantList Notebook::mockTopics(int mock) const {
    QVariantList list;
    if (db())
        for (const Row &row : db()->rows("SELECT t.id, t.name, s.name AS subject FROM mock_exam_topics m JOIN topics t ON t.id = m.topic_id JOIN subjects s ON s.id = t.subject_id "
                                         "WHERE m.mock_exam_id = ? ORDER BY m.id", {mock}))
            list << QVariantMap{{"topic", row["id"]}, {"name", row["name"]}, {"subject", row["subject"]}};
    return list;
}

// --- cards and summaries

int Notebook::addCard(int topic, const QString &front, const QString &back) {
    if (front.trimmed().isEmpty() || back.trimmed().isEmpty() || !db() || db()->value("SELECT 1 FROM topics WHERE id = ?", {topic}).isNull())
        return 0;
    int id = 0;
    attempt([&] {
        id = db()->insert("flashcards", {{"topic_id", topic}, {"origin", "user"}, {"front", front.trimmed()}, {"back", back.trimmed()},
                                         {"due_on", m_backend->studyDay().addDays(1).toString(Qt::ISODate)}, {"created_at", m_clock->secs()}});
    });
    m_backend->refresh();
    return id;
}

bool Notebook::editCard(int id, const QString &front, const QString &back) {
    if (front.trimmed().isEmpty() || back.trimmed().isEmpty())
        return false;
    const bool ok = attempt([&] { db()->update("flashcards", id, {{"front", front.trimmed()}, {"back", back.trimmed()}, {"origin", "user"}}); });
    build();
    return ok;
}

bool Notebook::saveSummary(int topic, const QString &body) {
    if (body.trimmed().isEmpty())
        return false;
    const bool ok = attempt([&] {
        db()->run("INSERT INTO summaries(topic_id, origin, body, created_at) VALUES(?, 'user', ?, ?) ON CONFLICT(topic_id) DO UPDATE SET origin = 'user', body = excluded.body",
                  {topic, body.trimmed(), m_clock->secs()});
    });
    build();
    return ok;
}

bool Notebook::remove(const QVariantMap &row) {
    const QString kind = row["row"].toString();
    const QString table = kind == "card" ? "flashcards" : kind == "mistake" ? "mistakes" : kind == "summary" ? "summaries" : QString();
    if (table.isEmpty())
        return false;
    const bool ok = attempt([&] { db()->run("DELETE FROM " + table + " WHERE id = ?", {row["id"]}); });
    m_backend->refresh();
    return ok;
}

void Notebook::generate(int topic, const QString &what, bool withMistakes) {
    if (!m_busy.isEmpty() || !db() || (what != "flashcards" && what != "summary"))
        return;
    const Row row = db()->row("SELECT t.name, s.name AS subject FROM topics t JOIN subjects s ON s.id = t.subject_id WHERE t.id = ?", {topic});
    if (row.isEmpty())
        return;
    QStringList items, mistakes, cards;
    for (const Row &item : db()->rows("SELECT DISTINCT i.text FROM syllabus_items i JOIN syllabus_item_topics t ON t.item_id = i.id WHERE t.topic_id = ? AND i.removed_at IS NULL LIMIT 10", {topic}))
        items << item["text"].toString();
    m_sent.clear();
    int size = 0;
    if (withMistakes)
        for (const Row &one : db()->rows("SELECT * FROM mistakes WHERE topic_id = ? ORDER BY due_on IS NULL, created_at DESC, id DESC", {topic})) {
            QStringList lines{one["question"].isNull() ? "(questão não copiada)" : one["question"].toString()};
            lines << "Resposta certa: " + (one["answer"].isNull() ? "não informada" : one["answer"].toString());
            if (!one["chosen"].isNull())
                lines << "O estudante marcou: " + one["chosen"].toString();
            if (!one["reasoning"].isNull())
                lines << "Raciocínio do estudante: " + one["reasoning"].toString();
            const QString text = lines.join('\n');
            if (m_sent.size() == MostMistakes || size + text.size() > MostCharacters)
                break;
            size += text.size();
            m_sent << one["id"].toInt();
            mistakes << QString("ERRO %1\n").arg(m_sent.size()) + text;
        }
    for (const Row &card : db()->rows("SELECT front FROM flashcards WHERE topic_id = ? ORDER BY id DESC LIMIT 40", {topic}))
        cards << card["front"].toString();
    QString prompt = "TAREFA: " + what + ", versão 1\n" + fenced("ASSUNTO", row["subject"].toString() + ": " + row["name"].toString() + (items.isEmpty() ? QString() : "\nNo edital: " + items.join(" ")))
                     + fenced("ERROS", mistakes.isEmpty() ? "nenhum" : mistakes.join("\n\n"));
    if (what == "flashcards")
        prompt += fenced("CARTÕES QUE JÁ EXISTEM", cards.isEmpty() ? "nenhum" : cards.join('\n'));
    m_busy = what;
    m_asked = topic;
    m_error.clear();
    m_since.start();
    m_tick.start();
    emit changed();
    m_agent->ask({"sonnet", "medium", resource("notebook_system.txt"), prompt + resource(what + ".txt"), resource(what + ".json"), 5});
}

void Notebook::answered(const QJsonObject &answer) {
    if (m_busy == "order") {
        QVariantList orders;
        for (const QJsonValue &value : answer["disciplinas"].toArray()) {
            const QJsonObject one = value.toObject();
            const int subject = one["numero"].toInt();
            if (!m_sentTopics.contains(subject))
                continue;
            // Whatever it says, every topic comes once and none is made up.
            const QList<int> sent = m_sentTopics.take(subject);
            QList<int> order;
            for (const QJsonValue &number : one["ordem"].toArray())
                if (const int id = sent.value(number.toInt() - 1); id && !order.contains(id))
                    order << id;
            for (const int id : sent)
                if (!order.contains(id))
                    order << id;
            if (order == sent && !m_backend->database()->value("SELECT 1 FROM topics WHERE id = ? AND learn_order IS NOT NULL", {sent.first()}).isNull())
                continue;  // already so
            QStringList names;
            QVariantList ids;
            for (const int id : order) {
                names << db()->value("SELECT name FROM topics WHERE id = ?", {id}).toString();
                ids << id;
            }
            orders << QVariantMap{{"subject", subject}, {"name", db()->value("SELECT label FROM plan_subjects WHERE id = ?", {subject}).toString()},
                                  {"why", one["motivo"].toString().simplified().left(240)}, {"on", true}, {"ids", ids}, {"topics", names}};
        }
        m_sentTopics.clear();
        keepOrders(orders);
        idle();
        emit notify(tr("An order to study in"), orders.isEmpty() ? tr("The order you have is already a good one.") : tr("Claude's suggestion is in Syllabus, for you to check."), false);
        emit toast(orders.isEmpty() ? tr("The order you have is already a good one.") : tr("The order is ready to check, in Syllabus."));
        return;
    }
    if (m_busy.isEmpty())
        return;
    const QString name = db() ? db()->value("SELECT name FROM topics WHERE id = ?", {m_asked}).toString() : QString();
    if (name.isEmpty())
        return idle();
    if (m_busy == "flashcards") {
        int made = 0;
        attempt([&] {
            for (const QJsonValue &value : answer["cartoes"].toArray()) {
                const QString front = value.toObject()["frente"].toString().trimmed(), back = value.toObject()["verso"].toString().trimmed();
                if (front.isEmpty() || back.isEmpty() || made == 8)
                    continue;
                db()->insert("flashcards", {{"topic_id", m_asked}, {"origin", "agent"}, {"front", front.left(400)}, {"back", back.left(1000)},
                                            {"due_on", m_backend->studyDay().addDays(1).toString(Qt::ISODate)}, {"created_at", m_clock->secs()}});
                ++made;
            }
        });
        idle(made ? QString() : Agent::trouble("answer"));
        if (made)
            emit notify(tr("Cards ready"), name, false);
        m_backend->refresh();
        return;
    }
    QStringList text;
    const QJsonArray care = answer["cuidados"].toArray();
    if (!care.isEmpty()) {
        text << tr("Where you slip");
        for (const QJsonValue &value : care)
            text << "• " + value.toString().simplified();
    }
    for (const QJsonValue &value : answer["secoes"].toArray()) {
        text << QString() << value.toObject()["titulo"].toString().simplified();
        for (const QJsonValue &line : value.toObject()["linhas"].toArray())
            text << "• " + line.toString().simplified();
    }
    if (answer["faltando_gabarito"].toBool())
        text << QString() << tr("Some questions were sent without the right answer, so it wasn't assumed.");
    const QString body = text.join('\n').trimmed();
    if (answer["secoes"].toArray().isEmpty())
        return idle(Agent::trouble("answer"));
    QJsonArray used;
    for (int id : std::as_const(m_sent))
        used << id;
    attempt([&] {
        db()->run("DELETE FROM summaries WHERE topic_id = ?", {m_asked});
        db()->insert("summaries", {{"topic_id", m_asked}, {"origin", "agent"}, {"body", body}, {"created_at", m_clock->secs()},
                                   {"mistakes", QString::fromUtf8(QJsonDocument(used).toJson(QJsonDocument::Compact))}});
    });
    idle();
    emit notify(tr("Summary ready"), name, false);
}

void Notebook::idle(const QString &error) {
    m_busy.clear();
    m_error = error;
    m_since.invalidate();
    m_tick.stop();
    build();
}

void Notebook::cancel() {
    if (m_busy.isEmpty())
        return;
    m_agent->cancel();
    idle();
}

// Says back what was read, so that a mark out of place is seen before saving.
QVariantMap Notebook::understood(const QString &text) const {
    const QList<Question> found = parse(text);
    QStringList answers;
    int missing = 0;
    for (const Question &one : found) {
        missing += one.answer.isEmpty();
        answers << (one.answer.isEmpty() ? QString("–") : one.answer);
    }
    return {{"count", found.size()}, {"missing", missing},
            {"text", found.isEmpty() ? QString() : tr("%Ln questions", "", found.size()) + ". " + tr("Right: %1").arg(answers.join(", "))}};
}

// --- the order to learn in

void Notebook::suggestOrder(int planSubject) {
    if (!db() || !m_busy.isEmpty())
        return;
    m_sentTopics.clear();
    QString text;
    for (const Row &row : db()->rows("SELECT id, label FROM plan_subjects WHERE plan_id = (SELECT id FROM plans WHERE is_active = 1) AND (? = 0 OR id = ?) ORDER BY position", {planSubject, planSubject})) {
        const int subject = row["id"].toInt();
        const QList<int> order = m_backend->topicOrder(subject);
        if (order.size() < 2)
            continue;
        m_sentTopics[subject] = order;
        text += QString("DISCIPLINA %1: %2\n").arg(subject).arg(row["label"].toString());
        for (int i = 0; i < order.size(); ++i)
            text += QString("%1. %2\n").arg(i + 1).arg(db()->value("SELECT name FROM topics WHERE id = ?", {order[i]}).toString());
        text += '\n';
    }
    if (m_sentTopics.isEmpty())
        return emit toast(tr("There is nothing to put in order yet."));
    m_busy = "order";
    m_asked = -1;  // of no topic in particular
    m_error.clear();
    m_since.start();
    m_tick.start();
    m_agent->ask({"sonnet", "medium", resource("system.txt"), "TAREFA: order, versão 1\n" + resource("order.txt") + fenced("DISCIPLINAS", text), resource("order.json"), 5});
    build();
}

void Notebook::keepOrders(const QVariantList &orders) {
    m_orders = orders;
    m_backend->setState("orders", orders);
    emit changed();
}

void Notebook::toggleOrder(int index) {
    if (index < 0 || index >= m_orders.size())
        return;
    QVariantMap one = m_orders[index].toMap();
    one["on"] = !one["on"].toBool();
    QVariantList orders = m_orders;
    orders[index] = one;
    keepOrders(orders);
}

void Notebook::acceptOrders() {
    QList<QList<int>> lists;
    for (const QVariant &value : std::as_const(m_orders)) {
        const QVariantMap one = value.toMap();
        if (!one["on"].toBool())
            continue;
        // The syllabus may have changed since: only what is still there.
        const QList<int> now = m_backend->topicOrder(one["subject"].toInt());
        QList<int> order;
        for (const QVariant &id : one["ids"].toList())
            if (now.contains(id.toInt()))
                order << id.toInt();
        for (const int id : now)
            if (!order.contains(id))
                order << id;
        if (!order.isEmpty())
            lists << order;
    }
    if (lists.isEmpty() || !m_backend->orderTopics(lists))
        return;
    keepOrders({});
    emit toast(tr("The new topics will come in this order, from tomorrow."));
}

void Notebook::dropOrders() { keepOrders({}); }

// --- the guided review

bool Notebook::has(int topic) const {
    if (!db())
        return false;
    const QString mine = Store::relevant("d.topic_id", m_backend->currentSettings().keepGoal);
    if (!topic)
        return !db()->value("SELECT 1 FROM flashcards d WHERE due_on <= ? AND " + mine + " UNION ALL SELECT 1 FROM mistakes d WHERE due_on <= ? AND " + mine + " LIMIT 1", {today(), today()}).isNull();
    return !db()->value("SELECT 1 FROM flashcards WHERE topic_id = ? UNION ALL SELECT 1 FROM mistakes WHERE topic_id = ? AND due_on IS NOT NULL "
                        "UNION ALL SELECT 1 FROM summaries WHERE topic_id = ? LIMIT 1", {topic, topic, topic}).isNull();
}

bool Notebook::begin(int topic) {
    if (!has(topic))
        return false;
    m_items.clear();
    m_at = 0;
    m_shown = false;
    m_guided = topic;
    const QString day = today();
    auto add = [&](const QString &kind, const Rows &rows) {
        for (const Row &row : rows)
            m_items << Item{kind, row["id"].toInt()};
    };
    if (topic) {
        // What is due, or a few all the same: a review is the time for them.
        add("card", db()->rows("SELECT id FROM flashcards WHERE topic_id = ? AND (last_reviewed_on IS NULL OR last_reviewed_on < ?) ORDER BY due_on, id LIMIT ?", {topic, day, GuidedCards}));
        add("mistake", db()->rows("SELECT id FROM mistakes m WHERE topic_id = ? AND due_on IS NOT NULL AND NOT EXISTS(SELECT 1 FROM mistake_attempts a WHERE a.mistake_id = m.id "
                                  "AND a.answered_on = ?) ORDER BY due_on, id LIMIT ?", {topic, day, GuidedMistakes}));
        add("summary", db()->rows("SELECT id FROM summaries WHERE topic_id = ?", {topic}));
    } else {
        const QString mine = Store::relevant("d.topic_id", m_backend->currentSettings().keepGoal);
        add("card", db()->rows("SELECT id FROM flashcards d WHERE due_on <= ? AND " + mine + " ORDER BY due_on, id LIMIT ?", {day, PracticeItems}));
        add("mistake", db()->rows("SELECT id FROM mistakes d WHERE due_on <= ? AND " + mine + " ORDER BY due_on, id LIMIT ?", {day, PracticeItems / 2}));
    }
    buildStep();
    emit changed();
    return true;
}

void Notebook::reveal() {
    m_shown = true;
    buildStep();
    emit changed();
}

void Notebook::answer(int rating) {
    if (m_at >= m_items.size() || !m_shown || rating < 1 || rating > 4)
        return;
    const Item item = m_items[m_at];
    const QString day = today();
    if (item.kind == "summary" || (item.kind == "mistake" && rating != 1 && rating != 3))
        return;
    const bool ok = attempt([&] {
        if (item.kind == "card") {
            const Row card = db()->row("SELECT * FROM flashcards WHERE id = ?", {item.id});
            if (card.isEmpty())
                return;
            const Day now = Store::day(day), last = Store::day(card["last_reviewed_on"]);
            const auto before = card["stability"].isNull() ? std::nullopt : std::optional<Memory>(Memory{card["stability"].toDouble(), card["difficulty"].toDouble()});
            const Memory memory = planner::review(before, last == NoDay ? 0 : now - last, rating);
            db()->update("flashcards", item.id, {{"stability", memory.stability}, {"difficulty", memory.difficulty}, {"last_reviewed_on", day},
                                                 {"due_on", Store::iso(now + interval(memory.stability, m_backend->currentSettings().study.recallPercent))}});
        } else {
            db()->run("INSERT INTO mistake_attempts(mistake_id, answered_on, is_correct) VALUES(?, ?, ?) ON CONFLICT(mistake_id, answered_on) DO UPDATE SET is_correct = excluded.is_correct",
                      {item.id, day, rating >= 3 ? 1 : 0});
            settle(item.id);
        }
    });
    if (ok)
        next();
}

void Notebook::next() {
    if (m_at < m_items.size())
        ++m_at;
    m_shown = false;
    buildStep();
    emit changed();
}

void Notebook::buildStep() {
    m_step.clear();
    if (!db() || m_guided < 0)
        return;
    // Something may have been deleted on the way.
    while (m_at < m_items.size()) {
        const Item &item = m_items[m_at];
        const QString table = item.kind == "card" ? "flashcards" : item.kind == "mistake" ? "mistakes" : "summaries";
        const Row row = db()->row("SELECT x.*, t.name AS topic FROM " + table + " x JOIN topics t ON t.id = x.topic_id WHERE x.id = ?", {item.id});
        if (row.isEmpty()) {
            m_items.removeAt(m_at);
            continue;
        }
        m_step = {{"kind", item.kind}, {"id", item.id}, {"topic", row["topic"]}, {"shown", m_shown || item.kind == "summary"}, {"last", m_at == m_items.size() - 1}};
        if (item.kind == "card")
            m_step.insert({{"title", tr("Card")}, {"front", row["front"]}, {"back", row["back"]}});
        else if (item.kind == "mistake")
            m_step.insert({{"title", tr("A question you got wrong")}, {"front", row["question"].isNull() ? row["reference"] : row["question"]}, {"back", withText(row["answer"].toString(), row["question"].toString())},
                           {"chosen", withText(row["chosen"].toString(), row["question"].toString())}, {"reasoning", row["reasoning"].toString()}, {"link", QUrl(row["reference"].toString()).scheme().startsWith("http") ? row["reference"].toString() : QString()}});
        else
            m_step.insert({{"title", tr("Summary")}, {"front", row["body"]}, {"made", row["origin"] == "agent"}});
        break;
    }
    m_step["count"] = tr("%1 of %2").arg(qMin<int>(m_at + 1, m_items.size())).arg(m_items.size());
    m_step["over"] = m_at >= m_items.size();
    m_step["guided"] = m_guided;
}

// --- what the window shows

void Notebook::open(int topic) {
    m_topic = topic;
    m_error.clear();
    build();
}

void Notebook::build() {
    QList<QVariantMap> topics, rows;
    m_current.clear();
    if (!db()) {
        m_topics.setRows({});
        m_rows.setRows({});
        emit changed();
        return;
    }
    for (const Row &row : db()->rows("SELECT t.id, t.name, s.name AS subject, (SELECT COUNT(*) FROM mistakes m WHERE m.topic_id = t.id AND m.due_on IS NOT NULL) AS open, "
                                     "(SELECT COUNT(*) FROM mistakes m WHERE m.topic_id = t.id) AS mistakes, (SELECT COUNT(*) FROM flashcards f WHERE f.topic_id = t.id) AS cards, "
                                     "EXISTS(SELECT 1 FROM summaries z WHERE z.topic_id = t.id) AS summary FROM topics t JOIN subjects s ON s.id = t.subject_id "
                                     "WHERE mistakes > 0 OR cards > 0 OR summary ORDER BY open DESC, mistakes DESC, t.name")) {
        QStringList words;
        if (row["open"].toInt())
            words << tr("%Ln mistakes", "", row["open"].toInt());
        else if (row["mistakes"].toInt())
            words << tr("mistakes settled");
        if (row["cards"].toInt())
            words << tr("%Ln cards", "", row["cards"].toInt());
        if (row["summary"].toBool())
            words << tr("summary");
        topics << QVariantMap{{"key", "topic" + row["id"].toString()}, {"topic", row["id"]}, {"name", row["name"]}, {"subject", row["subject"]}, {"detail", words.join(", ")}};
    }
    m_topics.setRows(topics);

    const Row topic = m_topic ? db()->row("SELECT t.name, s.name AS subject FROM topics t JOIN subjects s ON s.id = t.subject_id WHERE t.id = ?", {m_topic}) : Row();
    if (!topic.isEmpty()) {
        auto when = [&](const QVariant &due) {
            if (due.isNull())
                return tr("settled");
            const qint64 days = m_backend->studyDay().daysTo(QDate::fromString(due.toString(), Qt::ISODate));
            return days <= 0 ? tr("due") : tr("in %Ln days", "", int(days));
        };
        const Row summary = db()->row("SELECT * FROM summaries WHERE topic_id = ?", {m_topic});
        QSet<int> used;
        for (const QJsonValue &id : QJsonDocument::fromJson(summary["mistakes"].toString().toUtf8()).array())
            used << id.toInt();
        int mistakes = 0, fresh = 0;
        if (!summary.isEmpty())
            rows << QVariantMap{{"row", "summary"}, {"key", "summary"}, {"id", summary["id"]}, {"title", tr("Summary")}, {"text", summary["body"]}, {"made", summary["origin"] == "agent"}, {"detail", ""}};
        for (const Row &row : db()->rows("SELECT * FROM mistakes WHERE topic_id = ? ORDER BY due_on IS NULL, due_on, id", {m_topic})) {
            ++mistakes;
            fresh += !used.contains(row["id"].toInt());
            const QString text = row["question"].isNull() ? row["reference"].toString() : row["question"].toString();
            rows << QVariantMap{{"row", "mistake"}, {"key", "mistake" + row["id"].toString()}, {"id", row["id"]}, {"title", text.simplified()}, {"text", text}, {"made", false},
                                {"answer", row["answer"].toString()}, {"chosen", row["chosen"].toString()}, {"reasoning", row["reasoning"].toString()},
                                {"reference", row["reference"].toString()}, {"reason", row["reason"].toString()}, {"question", row["question"].toString()}, {"detail", when(row["due_on"])}};
        }
        for (const Row &row : db()->rows("SELECT * FROM flashcards WHERE topic_id = ? ORDER BY due_on, id", {m_topic}))
            rows << QVariantMap{{"row", "card"}, {"key", "card" + row["id"].toString()}, {"id", row["id"]}, {"title", row["front"].toString().simplified()}, {"text", row["back"]},
                                {"front", row["front"]}, {"back", row["back"]}, {"made", row["origin"] == "agent"}, {"detail", when(row["due_on"])}};
        m_current = {{"topic", m_topic}, {"name", topic["name"]}, {"subject", topic["subject"]}, {"mistakes", mistakes}, {"sending", qMin(mistakes, MostMistakes)},
                     {"hasSummary", !summary.isEmpty()}, {"fresh", summary.isEmpty() ? 0 : fresh}};
    }
    m_rows.setRows(rows);
    buildStep();
    emit changed();
}
