#include "essays.h"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QLocale>
#include <QRandomGenerator>
#include <QRegularExpression>
#include <QUrl>
#include <algorithm>

namespace {

QString resource(const QString &name) {
    QFile file(":/ai/" + name);
    return file.open(QIODevice::ReadOnly) ? QString::fromUtf8(file.readAll()) : QString();
}

QString text(const QJsonObject &object) { return QString::fromUtf8(QJsonDocument(object).toJson(QJsonDocument::Compact)); }
QString text(const QJsonArray &array) { return QString::fromUtf8(QJsonDocument(array).toJson(QJsonDocument::Compact)); }
QJsonObject object(const QVariant &json) { return QJsonDocument::fromJson(json.toString().toUtf8()).object(); }
QJsonArray array(const QVariant &json) { return QJsonDocument::fromJson(json.toString().toUtf8()).array(); }
QString number(double value) { return QLocale().toString(value, 'g', 4); }

// Each piece of somebody's text between marks it can't forge.
QString fenced(const QString &name, const QString &content) {
    const QString code = QString::number(QRandomGenerator::system()->generate64(), 16);
    return name + ":\n<<<DOCUMENTO " + code + ">>>\n" + content + "\n<<<FIM DOCUMENTO " + code + ">>>\n";
}

QString ruleText(const EssayRule &rule) {
    return QString("PROVA: %1. Tema: %2. Até %3 linhas.\nNOTA MÁXIMA DE CONTEÚDO: %4\n")
        .arg(rule.genre.isEmpty() ? "dissertação" : rule.genre, rule.theme.isEmpty() ? "livre, dentro do edital" : rule.theme)
        .arg(rule.lines).arg(rule.points);
}

// The aspects always add up to the whole, whatever the agent's sum.
QJsonArray scaled(const QJsonArray &from, double points) {
    double sum = 0;
    for (const QJsonValue &one : from)
        sum += qMax(0., one.toObject()["max"].toDouble());
    QJsonArray out;
    if (sum <= 0)
        return out;
    for (const QJsonValue &value : from) {
        QJsonObject one = value.toObject();
        one["max"] = qMax(0., one["max"].toDouble()) * points / sum;
        out << one;
    }
    return out;
}

} // namespace

Essays::Essays(Backend *backend, Agent *agent, Clock *clock, QObject *parent) : QObject(parent), m_backend(backend), m_agent(agent), m_clock(clock) {
    connect(m_agent, &Agent::answered, this, &Essays::answered);
    connect(m_agent, &Agent::note, this, &Essays::toast);
    connect(m_agent, &Agent::failed, this, [this](const QString &code, qint64 resumeAt, const QString &) {
        if (m_busy.isEmpty())
            return;
        const QString error = Agent::trouble(code, resumeAt);
        emit notify(tr("Claude couldn't finish"), error, false);
        idle(error);
    });
    connect(m_backend, &Backend::changed, this, &Essays::build);
    connect(m_backend, &Backend::restored, this, [this] {
        cancel();
        m_dirty = false;
        m_prompt = m_essay = m_task = 0;
        m_suggestions = {};
        build();
    });
    m_tick.setInterval(1000);
    connect(&m_tick, &QTimer::timeout, this, &Essays::ticked);
    m_save.setSingleShot(true);
    m_save.setInterval(1500);
    connect(&m_save, &QTimer::timeout, this, &Essays::flush);
    build();
}

bool Essays::attempt(const std::function<void()> &change) {
    if (!db())
        return false;
    try {
        change();
        return true;
    } catch (const DatabaseError &error) {
        emit toast(tr("The essay isn't being saved: %1").arg(QString::fromUtf8(error.what())));
        return false;
    }
}

// --- the agent

void Essays::ask(const QString &what, const Agent::Request &request) {
    m_busy = what;
    m_error.clear();
    m_since.start();
    m_tick.start();
    emit changed();
    m_agent->ask(request);
}

void Essays::idle(const QString &error) {
    m_busy.clear();
    m_error = error;
    m_since.invalidate();
    m_tick.stop();
    build();
}

void Essays::cancel() {
    if (m_busy.isEmpty())
        return;
    m_agent->cancel();
    idle();
}

void Essays::suggest(int part) {
    if (!m_busy.isEmpty() || !db())
        return;
    m_part = part;
    m_suggestions = {};
    const EssayRule rule = EssayRule::read(db()->value("SELECT essay_rule FROM exam_parts WHERE id = ?", {part}).toString());
    const bool news = rule.theme.contains("atualidades", Qt::CaseInsensitive);
    QString fields = ruleText(rule);
    if (!news) {
        QStringList lines;
        const Store::Loaded &loaded = m_backend->loaded();
        for (int s = 0; s < loaded.subjects.size(); ++s) {
            // The essay on the role's own knowledge is about what is said to be in both.
            const QString scope = db()->value("SELECT scope FROM plan_subjects WHERE id = ?", {loaded.subjects[s].planSubject}).toString();
            const bool some = !db()->value("SELECT 1 FROM plan_subjects WHERE plan_id = ? AND scope <> 'objective'", {m_backend->planId()}).isNull();
            if (some && scope == "objective")
                continue;
            QStringList topics;
            for (int t : loaded.state.subjects[s].topics)
                topics << loaded.topics[t].name;
            if (!topics.isEmpty())
                lines << loaded.subjects[s].name + ": " + topics.join("; ");
        }
        fields += fenced("ASSUNTOS DO EDITAL", lines.join('\n').left(20000));
    }
    QStringList used;
    for (const Row &row : db()->rows("SELECT title FROM essay_prompts WHERE archived_at IS NULL ORDER BY id DESC LIMIT 40"))
        used << row["title"].toString();
    fields += fenced("TEMAS JÁ USADOS", used.isEmpty() ? "nenhum" : used.join('\n'));
    if (news)
        fields += "DATA DE HOJE: " + m_clock->today().toString(Qt::ISODate) + ". Use a busca para achar temas atuais e discutidos no Brasil nos últimos meses.\n";
    Agent::Request request{"sonnet", "medium", resource("essay_system.txt"), "TAREFA: essay_prompts, versão 1\n" + fields + resource("essay_prompts.txt"),
                           resource("essay_prompts.json"), 5};
    request.search = news;
    ask("suggesting", request);
}

void Essays::grade() {
    if (!m_busy.isEmpty() || !m_essay || !db())
        return;
    flush();
    const Row prompt = db()->row("SELECT * FROM essay_prompts WHERE id = ?", {m_prompt});
    const Row essay = db()->row("SELECT * FROM essays WHERE id = ?", {m_essay});
    if (essay["body"].toString().trimmed().isEmpty() || essay["finished_at"].isNull())
        return;
    const QJsonObject rubric = object(prompt["rubric"]);
    QStringList grid;
    for (const QJsonValue &value : rubric["aspects"].toArray()) {
        const QJsonObject one = value.toObject();
        grid << QString("id %1, maximo %2: %3").arg(one["id"].toString()).arg(one["max"].toDouble()).arg(one["text"].toString());
    }
    QString fields = ruleText(EssayRule::read(text(rubric["rule"].toObject())));
    fields += fenced("ENUNCIADO", prompt["statement"].toString());
    if (!prompt["support_text"].toString().isEmpty())
        fields += fenced("TEXTO DE APOIO", prompt["support_text"].toString());
    if (!prompt["answer_key"].toString().isEmpty())
        fields += fenced("PADRÃO DE RESPOSTA DA BANCA", prompt["answer_key"].toString());
    fields += fenced("GRADE", grid.isEmpty() ? "vazia" : grid.join('\n'));
    fields += fenced("RESPOSTA", essay["body"].toString());
    m_asked = m_essay;
    ask("grading", {"opus", "medium", resource("essay_system.txt"), "TAREFA: essay_grade, versão 1\n" + fields + resource("essay_grade.txt"),
                    resource("essay_grade.json"), 5});
}

void Essays::answered(const QJsonObject &answer) {
    if (m_busy == "suggesting") {
        for (const QJsonValue &value : answer["temas"].toArray())
            if (!value.toObject()["enunciado"].toString().trimmed().isEmpty() && m_suggestions.size() < 3)
                m_suggestions << value;
        idle(m_suggestions.isEmpty() ? Agent::trouble("answer") : QString());
        if (!m_suggestions.isEmpty())
            emit notify(tr("Essay prompts ready"), tr("Choose one to write."), false);
    } else if (m_busy == "grading") {
        marked(answer);
    }
}

// --- the marking

// Points within each aspect's limits, and only the mistakes whose quote is in
// the text, each place once.
QJsonObject Essays::check(const QJsonObject &answer, const QString &body, const QJsonArray &rubric, double points) {
    QJsonArray aspects = rubric;
    const QJsonArray given = answer["aspectos"].toArray();
    if (aspects.isEmpty()) {
        for (const QJsonValue &value : given) {
            const QJsonObject one = value.toObject();
            aspects << QJsonObject{{"id", one["id"]}, {"text", one["texto"].toString().simplified()}, {"max", one["maximo"]}};
        }
        aspects = scaled(aspects, points);
    }
    QJsonArray marks;
    for (int i = 0; i < aspects.size(); ++i) {
        QJsonObject one = aspects[i].toObject();
        for (const QJsonValue &value : given)
            if (const QJsonObject mark = value.toObject(); mark["id"] == one["id"]) {
                // Its own grid may have had another sum.
                const double most = mark["maximo"].toDouble(), max = one["max"].toDouble();
                const double got = rubric.isEmpty() && most > 0 ? mark["pontos"].toDouble() * max / most : mark["pontos"].toDouble();
                one["points"] = qBound(0., got, max);
                one["comment"] = mark["comentario"].toString().simplified();
            }
        marks << one;
    }

    QSet<int> places;
    auto place = [&](const QString &quote) {
        const QString wanted = quote.trimmed();
        if (wanted.isEmpty())
            return -1;
        for (int at = body.indexOf(wanted); at >= 0; at = body.indexOf(wanted, at + 1))
            if (!places.contains(at)) {
                places << at;
                return at;
            }
        return -1;
    };
    QJsonArray mistakes, doubts;
    for (const QJsonValue &value : answer["erros"].toArray()) {
        const QJsonObject one = value.toObject();
        const QString quote = one["trecho"].toString().trimmed(), fix = one["correcao"].toString().trimmed();
        if (quote == fix)
            continue;
        if (const int at = place(quote); at >= 0)
            mistakes << QJsonObject{{"quote", quote}, {"fix", fix}, {"kind", one["categoria"]}, {"why", one["explicacao"].toString().simplified()}, {"at", at}, {"refused", false}};
    }
    for (const QJsonValue &value : answer["afirmacoes_a_conferir"].toArray())
        doubts << QJsonObject{{"quote", value.toObject()["trecho"]}, {"why", value.toObject()["motivo"].toString().simplified()}};
    auto first = [&](const char *key, int most) {
        QJsonArray out;
        for (const QJsonValue &value : answer[QLatin1String(key)].toArray())
            if (out.size() < most && !value.toString().trimmed().isEmpty())
                out << value.toString().simplified();
        return out;
    };
    return {{"off", answer["fuga_ao_tema"].toBool()}, {"aspects", marks}, {"mistakes", mistakes}, {"doubts", doubts},
            {"strong", first("pontos_fortes", 3)}, {"better", first("melhorias", 3)}, {"outline", first("roteiro_sugerido", 8)}};
}

double Essays::score(const QJsonObject &feedback, const EssayRule &rule, int lines) {
    if (feedback["off"].toBool())
        return 0;
    double content = 0;
    int mistakes = 0;
    for (const QJsonValue &value : feedback["aspects"].toArray())
        content += value.toObject()["points"].toDouble();
    for (const QJsonValue &value : feedback["mistakes"].toArray())
        mistakes += !value.toObject()["refused"].toBool();
    return qMax(0., content - rule.loss(mistakes, lines));
}

void Essays::marked(const QJsonObject &answer) {
    const Row essay = db() ? db()->row("SELECT e.*, p.rubric FROM essays e JOIN essay_prompts p ON p.id = e.prompt_id WHERE e.id = ?", {m_asked}) : Row();
    if (essay.isEmpty())
        return idle();
    QJsonObject rubric = object(essay["rubric"]);
    const EssayRule rule = EssayRule::read(text(rubric["rule"].toObject()));
    const QJsonObject feedback = check(answer, essay["body"].toString(), rubric["aspects"].toArray(), rule.points);
    if (feedback["aspects"].toArray().isEmpty())
        return idle(Agent::trouble("answer"));
    const double points = score(feedback, rule, essay["line_count"].toInt());
    attempt([&] {
        // The grid stays as it was the first time, so that versions compare.
        if (rubric["aspects"].toArray().isEmpty()) {
            QJsonArray grid;
            for (const QJsonValue &value : feedback["aspects"].toArray())
                grid << QJsonObject{{"id", value.toObject()["id"]}, {"text", value.toObject()["text"]}, {"max", value.toObject()["max"]}};
            rubric["aspects"] = grid;
            db()->update("essay_prompts", essay["prompt_id"].toInt(), {{"rubric", text(rubric)}});
        }
        db()->update("essays", m_asked, {{"feedback", text(feedback)}, {"score_points", points}, {"max_points", rule.points}, {"graded_at", m_clock->secs()}});
    });
    idle();
    emit notify(tr("Your essay was marked"), tr("%1 of %2 points").arg(number(points), number(rule.points)), false);
}

void Essays::refuse(int mistake, bool refused) {
    const Row essay = db() ? db()->row("SELECT e.*, p.rubric FROM essays e JOIN essay_prompts p ON p.id = e.prompt_id WHERE e.id = ?", {m_essay}) : Row();
    QJsonObject feedback = object(essay["feedback"]);
    QJsonArray mistakes = feedback["mistakes"].toArray();
    if (mistake < 0 || mistake >= mistakes.size())
        return;
    QJsonObject one = mistakes[mistake].toObject();
    one["refused"] = refused;
    mistakes[mistake] = one;
    feedback["mistakes"] = mistakes;
    const EssayRule rule = EssayRule::read(text(object(essay["rubric"])["rule"].toObject()));
    attempt([&] { db()->update("essays", m_essay, {{"feedback", text(feedback)}, {"score_points", score(feedback, rule, essay["line_count"].toInt())}}); });
    build();
}

// --- the prompts

int Essays::addPrompt(int part, const QString &title, const QString &statement, const QString &support, const QString &key) {
    if (statement.trimmed().isEmpty() || !db())
        return 0;
    const Row from = db()->row("SELECT * FROM exam_parts WHERE id = ?", {part});
    const QString name = title.simplified().isEmpty() ? statement.simplified().left(60) : title.simplified();
    int id = 0;
    attempt([&] {
        id = db()->insert("essay_prompts", {{"plan_id", m_backend->planId() ? m_backend->planId() : QVariant()}, {"exam_part_id", from.isEmpty() ? QVariant() : part},
                                            {"origin", "user"}, {"title", name}, {"statement", statement.trimmed()}, {"support_text", support.trimmed().isEmpty() ? QString("") : support.trimmed()},
                                            {"answer_key", key.trimmed().isEmpty() ? QString("") : key.trimmed()},
                                            {"rubric", text(QJsonObject{{"rule", object(from["essay_rule"])}, {"aspects", QJsonArray()}})}, {"created_at", m_clock->secs()}});
    });
    build();
    return id;
}

int Essays::keep(const QVariantMap &suggestion) {
    const int at = suggestion["suggestion"].toInt();
    if (at < 0 || at >= m_suggestions.size() || !db())
        return 0;
    const QJsonObject one = m_suggestions[at].toObject();
    const Row from = db()->row("SELECT * FROM exam_parts WHERE id = ?", {m_part});
    const EssayRule rule = EssayRule::read(from["essay_rule"].toString());
    QJsonArray aspects, links;
    for (const QJsonValue &value : one["aspectos"].toArray())
        aspects << QJsonObject{{"id", value.toObject()["id"]}, {"text", value.toObject()["texto"].toString().simplified()}, {"max", value.toObject()["pontos"]}};
    for (const QJsonValue &value : one["fontes"].toArray())
        if (const QUrl url(value.toString()); url.isValid() && url.scheme() == "https")
            links << url.toString();
    const QString title = one["titulo"].toString().simplified(), support = one["texto_apoio"].toString().trimmed();
    int id = 0;
    attempt([&] {
        id = db()->insert("essay_prompts", {{"plan_id", m_backend->planId() ? m_backend->planId() : QVariant()}, {"exam_part_id", from.isEmpty() ? QVariant() : m_part},
                                            {"subject_id", db()->value("SELECT id FROM subjects WHERE name_key = ?", {Store::key(one["disciplina"].toString())})},
                                            {"origin", "agent"}, {"title", title.isEmpty() ? tr("Essay") : title}, {"statement", one["enunciado"].toString().trimmed()},
                                            {"support_text", support.isEmpty() ? QString("") : support}, {"sources", text(links)},
                                            {"rubric", text(QJsonObject{{"rule", object(from["essay_rule"])}, {"aspects", scaled(aspects, rule.points)}})},
                                            {"created_at", m_clock->secs()}});
    });
    if (id)
        m_suggestions = {};
    build();
    return id;
}

void Essays::drop() {
    m_suggestions = {};
    build();
}

bool Essays::removePrompt(int prompt) {
    if (m_busy == "grading" && db() && db()->value("SELECT prompt_id FROM essays WHERE id = ?", {m_asked}).toInt() == prompt) {
        emit toast(tr("Wait for the marking to finish."));
        return false;
    }
    if (prompt == m_prompt) {
        m_dirty = false;
        m_prompt = m_essay = 0;
    }
    // The time spent on it stays in the history.
    const bool ok = attempt([&] { db()->run("DELETE FROM essay_prompts WHERE id = ?", {prompt}); });
    build();
    return ok;
}

// --- writing

int Essays::draftOf(int task) const {
    return db() ? db()->value("SELECT prompt_id FROM essays WHERE task_id = ? AND finished_at IS NULL ORDER BY id DESC LIMIT 1", {task}).toInt() : 0;
}

bool Essays::open(int prompt, int task) {
    flush();
    if (!db() || db()->value("SELECT 1 FROM essay_prompts WHERE id = ?", {prompt}).isNull())
        return false;
    m_prompt = prompt;
    m_task = task;
    m_secs = 0;
    m_lastKey.invalidate();
    Row last = db()->row("SELECT * FROM essays WHERE prompt_id = ? ORDER BY version DESC LIMIT 1", {prompt});
    // From a task of today, what comes next is writing.
    const bool again = !last.isEmpty() && !last["finished_at"].isNull() && task;
    if (last.isEmpty() || again)
        attempt([&] {
            const int id = db()->insert("essays", {{"prompt_id", prompt}, {"version", last["version"].toInt() + 1}, {"task_id", task ? task : QVariant()}, {"created_at", m_clock->secs()}});
            last = db()->row("SELECT * FROM essays WHERE id = ?", {id});
        });
    else if (task && last["finished_at"].isNull())
        attempt([&] { db()->update("essays", last["id"].toInt(), {{"task_id", task}}); });
    m_essay = last["id"].toInt();
    m_body = last["body"].toString();
    m_dirty = false;
    m_error.clear();
    build();
    return m_essay > 0;
}

void Essays::show(int version) {
    flush();
    const Row row = db() ? db()->row("SELECT * FROM essays WHERE prompt_id = ? AND version = ?", {m_prompt, version}) : Row();
    if (row.isEmpty())
        return;
    m_essay = row["id"].toInt();
    m_body = row["body"].toString();
    m_error.clear();
    build();
}

bool Essays::rewrite() {
    if (!db() || !m_prompt || !m_busy.isEmpty())
        return false;
    const Row last = db()->row("SELECT * FROM essays WHERE prompt_id = ? ORDER BY version DESC LIMIT 1", {m_prompt});
    if (last["finished_at"].isNull()) {
        show(last["version"].toInt());
        return true;
    }
    m_task = 0;
    m_secs = 0;
    const bool ok = attempt([&] {
        m_essay = db()->insert("essays", {{"prompt_id", m_prompt}, {"version", last["version"].toInt() + 1}, {"body", m_body}, {"created_at", m_clock->secs()}});
    });
    build();
    return ok;
}

void Essays::write(const QString &body) {
    if (!m_essay || body == m_body || m_current["finished"].toBool())
        return;
    m_body = body;
    m_dirty = true;
    // Thinking counts as writing; leaving for lunch doesn't.
    if (m_lastKey.isValid())
        m_secs += int(qMin<qint64>(m_lastKey.elapsed(), 120000) / 1000);
    m_lastKey.start();
    m_save.start();
    m_current["body"] = m_body;
    m_current["lines"] = EssayRule::linesOf(m_body);
    emit changed();
}

void Essays::flush() {
    m_save.stop();
    if (!m_dirty || !m_essay)
        return;
    if (attempt([&] { db()->update("essays", m_essay, {{"body", m_body.isEmpty() ? QString("") : m_body}}); }))
        m_dirty = false;
}

void Essays::setLines(int lines) {
    if (!m_essay || !m_current["finished"].toBool() || lines < 0 || lines > 500)
        return;
    const Row essay = db()->row("SELECT e.*, p.rubric FROM essays e JOIN essay_prompts p ON p.id = e.prompt_id WHERE e.id = ?", {m_essay});
    const int count = qMax(1, lines ? lines : EssayRule::linesOf(m_body));
    attempt([&] {
        Row values{{"line_count", count}};
        if (!essay["feedback"].isNull())
            values["score_points"] = score(object(essay["feedback"]), EssayRule::read(text(object(essay["rubric"])["rule"].toObject())), count);
        db()->update("essays", m_essay, values);
    });
    build();
}

bool Essays::finish() {
    if (!m_essay || m_body.trimmed().isEmpty() || m_current["finished"].toBool())
        return false;
    m_dirty = true;
    flush();
    if (!attempt([&] { db()->update("essays", m_essay, {{"finished_at", m_clock->secs()}, {"line_count", qMax(1, EssayRule::linesOf(m_body))}}); }))
        return false;
    m_backend->logEssay(m_essay, m_task, qMax(1, m_secs / 60));
    m_task = 0;
    build();
    return true;
}

// --- what the window shows

void Essays::refresh() { build(); }

void Essays::build() {
    QList<QVariantMap> rows;
    m_parts.clear();
    m_current.clear();
    if (!db()) {
        m_rows.setRows({});
        emit changed();
        return;
    }
    for (const Row &row : db()->rows("SELECT * FROM exam_parts WHERE plan_id = ? AND kind = 'essay' ORDER BY position", {m_backend->planId()})) {
        const EssayRule rule = EssayRule::read(row["essay_rule"].toString());
        m_parts << QVariantMap{{"value", row["id"]}, {"text", row["name"]},
                               {"detail", QStringList{rule.genre, rule.theme, tr("up to %Ln lines", "", rule.lines), tr("%1 points").arg(number(rule.points))}
                                              .filter(QRegularExpression(".")).join(", ")}};
    }
    for (int i = 0; i < m_suggestions.size(); ++i) {
        const QJsonObject one = m_suggestions[i].toObject();
        rows << QVariantMap{{"row", "suggestion"}, {"key", QString("suggestion%1").arg(i)}, {"suggestion", i}, {"prompt", 0}, {"title", one["titulo"].toString()},
                            {"text", one["enunciado"].toString()}, {"detail", one["motivo"].toString()}};
    }
    for (const Row &row : db()->rows("SELECT p.id, p.title, p.statement, e.name AS part, (SELECT COUNT(*) FROM essays w WHERE w.prompt_id = p.id) AS versions, "
                                     "(SELECT w.finished_at IS NULL FROM essays w WHERE w.prompt_id = p.id ORDER BY version DESC LIMIT 1) AS draft, "
                                     "(SELECT w.score_points FROM essays w WHERE w.prompt_id = p.id AND w.graded_at IS NOT NULL ORDER BY version DESC LIMIT 1) AS points, "
                                     "(SELECT w.max_points FROM essays w WHERE w.prompt_id = p.id AND w.graded_at IS NOT NULL ORDER BY version DESC LIMIT 1) AS most "
                                     "FROM essay_prompts p LEFT JOIN exam_parts e ON e.id = p.exam_part_id WHERE p.plan_id IS NULL OR p.plan_id = ? ORDER BY p.created_at DESC, p.id DESC",
                                     {m_backend->planId()})) {
        QStringList words;
        if (!row["points"].isNull())
            words << tr("%1 of %2 points").arg(number(row["points"].toDouble()), number(row["most"].toDouble()));
        if (row["versions"].toInt() > 1)
            words << tr("%Ln versions", "", row["versions"].toInt());
        if (row["versions"].toInt() == 0)
            words << tr("not written");
        else if (row["draft"].toInt())
            words << tr("draft");
        rows << QVariantMap{{"row", "prompt"}, {"key", "prompt" + row["id"].toString()}, {"prompt", row["id"]}, {"title", row["title"]}, {"text", row["statement"]},
                            {"detail", row["part"].toString()}, {"state", words.join(", ")}};
    }
    m_rows.setRows(rows);

    const Row prompt = m_prompt ? db()->row("SELECT p.*, e.name AS part FROM essay_prompts p LEFT JOIN exam_parts e ON e.id = p.exam_part_id WHERE p.id = ?", {m_prompt}) : Row();
    const Row essay = prompt.isEmpty() ? Row() : db()->row("SELECT * FROM essays WHERE id = ?", {m_essay});
    if (!essay.isEmpty()) {
        const QJsonObject rubric = object(prompt["rubric"]), feedback = object(essay["feedback"]);
        const EssayRule rule = EssayRule::read(text(rubric["rule"].toObject()));
        const bool finished = !essay["finished_at"].isNull();
        const int lines = finished ? essay["line_count"].toInt() : EssayRule::linesOf(m_body);
        QVariantList aspects, mistakes, versions;
        double content = 0;
        int counted = 0;
        for (const QJsonValue &value : (feedback.isEmpty() ? rubric : feedback)["aspects"].toArray()) {
            const QJsonObject one = value.toObject();
            content += one["points"].toDouble();
            aspects << QVariantMap{{"text", one["text"].toString()}, {"comment", one["comment"].toString()},
                                   {"points", feedback.isEmpty() ? tr("%1 points").arg(number(one["max"].toDouble()))
                                                                 : tr("%1 of %2").arg(number(one["points"].toDouble()), number(one["max"].toDouble()))}};
        }
        auto kindText = [](const QString &kind) {
            return kind == "grafia" ? tr("spelling") : kind == "morfossintaxe" ? tr("grammar") : kind == "pontuacao" ? tr("punctuation")
                   : kind == "vocabulario" ? tr("word choice") : QString();
        };
        // The text with each mistake underlined, as safe rich text.
        QList<QPair<int, int>> marks;
        for (const QJsonValue &value : feedback["mistakes"].toArray()) {
            const QJsonObject one = value.toObject();
            const bool refused = one["refused"].toBool();
            counted += !refused;
            if (!refused)
                marks << QPair<int, int>{one["at"].toInt(), int(one["quote"].toString().size())};
            mistakes << QVariantMap{{"quote", one["quote"].toString()}, {"fix", one["fix"].toString()}, {"why", one["why"].toString()}, {"refused", refused},
                                    {"kind", kindText(one["kind"].toString())}};
        }
        std::sort(marks.begin(), marks.end());
        QString rich;
        int at = 0;
        for (const auto &[start, size] : std::as_const(marks)) {
            if (start < at)
                continue;
            rich += m_body.mid(at, start - at).toHtmlEscaped() + "<u><b>" + m_body.mid(start, size).toHtmlEscaped() + "</b></u>";
            at = start + size;
        }
        rich += m_body.mid(at).toHtmlEscaped();
        rich.replace('\n', "<br>");
        for (const Row &row : db()->rows("SELECT version, score_points, max_points, graded_at FROM essays WHERE prompt_id = ? ORDER BY version", {m_prompt}))
            versions << QVariantMap{{"value", row["version"]}, {"text", row["graded_at"].isNull() ? tr("Version %1").arg(row["version"].toInt())
                                                                        : tr("Version %1: %2").arg(row["version"].toInt()).arg(number(row["score_points"].toDouble()))}};
        QString sum;
        if (!feedback.isEmpty())
            sum = feedback["off"].toBool() ? tr("Off the subject: zero.")
                  : rule.perLine         ? tr("%1 of content − %2 × %Ln mistakes ÷ %3 lines", "", counted).arg(number(content), number(rule.factor)).arg(lines)
                                         : tr("%1 of content − %2 × %Ln mistakes", "", counted).arg(number(content), number(rule.factor));
        auto strings = [&](const char *key) { return feedback[QLatin1String(key)].toArray().toVariantList(); };
        m_current = {{"prompt", m_prompt}, {"title", prompt["title"]}, {"part", prompt["part"].toString()}, {"statement", prompt["statement"]}, {"support", prompt["support_text"]},
                     {"made", prompt["origin"] == "agent"}, {"links", array(prompt["sources"]).toVariantList()}, {"version", essay["version"]}, {"versions", versions},
                     {"body", m_body}, {"rich", rich}, {"lines", lines}, {"limit", rule.lines}, {"finished", finished}, {"marked", !feedback.isEmpty()},
                     {"points", feedback.isEmpty() ? QString() : number(essay["score_points"].toDouble())}, {"most", number(rule.points)}, {"sum", sum}, {"standard", rule.standard},
                     {"aspects", aspects}, {"mistakes", mistakes}, {"doubts", feedback["doubts"].toArray().toVariantList()}, {"strong", strings("strong")},
                     {"better", strings("better")}, {"outline", strings("outline")}, {"task", m_task}};
    }
    emit changed();
}
