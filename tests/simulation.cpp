// Six months of use, each subject studied in its own way, written out for a
// review of what the app asked for and when. Not a test: it never fails, it
// reports. Run: OMASTUDY_SIM_OUT=<dir> QT_QPA_PLATFORM=offscreen ./simulation
#include "backend.h"
#include "clock.h"
#include "database.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QGuiApplication>
#include <QHash>
#include <QRandomGenerator>
#include <QTemporaryDir>
#include <QTextStream>

namespace {

const char *const Syllabus = R"(# Português
Compreensão de textos
Ortografia
Acentuação
Crase
Concordância
Regência
Pontuação
Colocação pronominal
# Engenharia de Software
Requisitos
Testes de software
Padrões de projeto
Métodos ágeis
Arquitetura de software
DevOps
Qualidade de código
# Banco de Dados
Modelo relacional
SQL
Normalização
Transações
Índices
NoSQL
# Redes
Modelo OSI
TCP/IP
DNS
Roteamento
Segurança de redes
# Raciocínio Lógico
Lógica proposicional
Conjuntos
Combinatória
Probabilidade
# Direito Administrativo
Princípios
Atos administrativos
Licitações
Servidores públicos
Controle da administração
)";

// How each subject is studied.
struct Profile {
    QString name, kind;   // kind: perfect, flexible, weak, avoided, strong, extra
    int level;            // the level the user gives the subject (0-5)
    int questions;        // questions of the subject in the exam
    double accuracy;      // right share at the start
    double growth;        // gained per 10 sessions of the topic
};

const QList<Profile> Profiles{
    {"Português", "perfect", 2, 20, .72, .08},
    {"Engenharia de Software", "flexible", 2, 25, .65, .08},
    {"Banco de Dados", "weak", 1, 15, .45, .05},
    {"Redes", "avoided", 2, 10, .60, .06},
    {"Raciocínio Lógico", "strong", 4, 10, .88, .03},
    {"Direito Administrativo", "extra", 0, 10, .62, .08},
    // Only in the "reform" notice, which brings it in.
    {"Segurança da Informação", "newcomer", 1, 15, .55, .08},
};

// The "reform" notice: a subject leaves, one with fifteen topics comes in,
// and some topics leave and others arrive in the subjects that stay.
const char *const Reform = R"(# Segurança da Informação
Princípios de segurança
Criptografia simétrica
Criptografia assimétrica
Certificação digital
Assinatura digital
Controle de acesso
Autenticação multifator
Malware
Ataques a aplicações web
Firewall e IDS
VPN
Backup e continuidade
Gestão de riscos
ISO 27001
LGPD
# Português
Redação oficial
# Engenharia de Software
Gestão de projetos
# Redes
Computação em nuvem
# Banco de Dados
Data warehouse
)";
const QStringList ReformOut{"Colocação pronominal", "DevOps", "Roteamento", "Normalização"};

// The topics of the plan, for counts that leave out what a notice removed.
const QString InPlan = "(SELECT it.topic_id FROM syllabus_item_topics it JOIN syllabus_items i ON i.id = it.item_id JOIN plan_subjects ps ON ps.id = i.plan_subject_id)";

QString csv(QString text) { return "\"" + text.replace('"', "'") + "\""; }

} // namespace

int main(int argc, char **argv) {
    qputenv("QT_QPA_PLATFORM", "offscreen");
    QGuiApplication qapp(argc, argv);
    const QString out = qEnvironmentVariable("OMASTUDY_SIM_OUT", QDir::currentPath() + "/simulation");
    QDir().mkpath(out);
    QTemporaryDir dir;
    const QDateTime start(QDate(2027, 1, 4), QTime(8, 0));
    const int Days = 182;
    FixedClock clock(start);
    Backend app(dir.path(), &clock);
    app.open();
    // OMASTUDY_SIM_SCENARIO=edital: no exam date until the notice comes out in
    // the fourth month (day NoticeDay), with two months left; the notice
    // reweighs two subjects and adds two topics.
    const QString scenario = qEnvironmentVariable("OMASTUDY_SIM_SCENARIO");
    const bool reform = scenario == "reform";  // the edital scenario, with a different notice
    const bool notice = scenario == "edital" || reform;
    const int NoticeDay = 120;
    app.createPlan("Simulação · TI", 5, {}, notice ? QString() : start.date().addDays(Days).toString(Qt::ISODate));
    app.setVisiting(true);
    app.paste(Syllabus, {});
    QHash<int, Profile> profileOf;  // by subject id
    for (int i = 0; i < app.subjectRows()->count(); ++i) {
        const QVariantMap row = app.subjectRows()->at(i);
        for (const Profile &p : Profiles)
            if (p.name == row["name"].toString()) {
                app.editSubject(row["subject"].toInt(), p.name, p.questions);
                app.changeSubjectLevel(row["subject"].toInt(), p.level);
                profileOf[row["subject"].toInt()] = p;
            }
    }
    app.setVisiting(false);
    Database *db = app.database();
    QRandomGenerator dice(42);

    QFile daily(out + "/daily.csv"), tasks(out + "/tasks.csv"), events(out + "/events.log");
    daily.open(QIODevice::WriteOnly | QIODevice::Truncate);
    tasks.open(QIODevice::WriteOnly | QIODevice::Truncate);
    events.open(QIODevice::WriteOnly | QIODevice::Truncate);
    QTextStream d(&daily), t(&tasks), e(&events);
    d << "day,date,weekday,studied,planned_focuses,done_focuses,reviews_planned,reviews_done,due_total,overdue,seen,mastered,streak,estimate\n";
    t << "day,date,subject,profile,topic,kind,focuses,reason,outcome,right,wrong,rating\n";

    QHash<int, int> sessionsOf;          // by topic, for the growth of accuracy
    // Forgetting: each topic has a hidden memory, its stability in days, that
    // the app never sees. Answers come at the topic's skill times what is
    // still recalled; a retrieval spaced enough makes the memory last longer.
    QHash<int, double> hidden;           // by topic: stability in days
    QHash<int, int> lastContact;         // by topic: the day of its last session
    auto recall = [&](int topic, int day) {
        if (!hidden.contains(topic))
            return 1.0;
        return 1.0 / (1 + (day - lastContact.value(topic)) / (9 * hidden[topic]));
    };
    auto touch = [&](int topic, int day, bool retrieval) {
        if (!hidden.contains(topic)) {
            hidden[topic] = 2 * std::exp(.3 * (dice.generateDouble() * 2 - 1));
        } else if (retrieval) {
            const double r = recall(topic, day);
            hidden[topic] *= 1 + 2.2 * (1 - r) + .15;  // the harder the recall, the more it gains
        }
        lastContact[topic] = day;
    };
    QHash<int, int> asked;               // flexible: topics that asked for theory
    auto subjectOf = [&](int topic) { return db->value("SELECT subject_id FROM topics WHERE id = ?", {topic}).toInt(); };
    auto topicName = [&](int topic) { return db->value("SELECT name FROM topics WHERE id = ?", {topic}).toString(); };

    for (int day = 0; day < Days; ++day) {
        if (notice && day == NoticeDay) {
            clock.jumpTo(QDateTime(start.date().addDays(day), QTime(7, 0)));
            app.dayMayHaveTurned();
            const QString estimateBefore = app.progress()["estimate"].toMap()["points"].toString();
            app.setVisiting(true);
            const QVariantMap plan = app.plan();
            QVariantMap values{{"name", plan["name"]}, {"start", plan["start"]}, {"options", 5}, {"notice", true},
                               {"exam", start.date().addDays(Days).toString(Qt::ISODate)}};
            const bool dated = app.updatePlan(values);
            const bool pasted = app.paste(reform ? Reform : "# Redes\nComputação em nuvem\n# Banco de Dados\nData warehouse\n", {});
            QStringList did;
            for (int i = app.subjectRows()->count() - 1; i >= 0; --i) {
                const QVariantMap row = app.subjectRows()->at(i);
                const int ps = row["subject"].toInt();
                const QString name = row["name"].toString();
                if (name == "Banco de Dados")
                    app.editSubject(ps, name, 20);
                if (name == "Direito Administrativo")
                    did << (reform ? (app.removeSubject(ps) ? "Direito Administrativo removed" : "REMOVE REFUSED")
                                   : (app.editSubject(ps, name, 5) ? "Direito Administrativo 10->5" : "?"));
                if (name == "Segurança da Informação")
                    did << QString("Segurança da Informação in (15 topics, 15 questions, level 1): %1")
                               .arg(app.editSubject(ps, name, 15) && app.changeSubjectLevel(ps, 1) ? "ok" : "REFUSED");
            }
            if (reform)
                for (const QString &name : ReformOut) {
                    const int topic = db->value("SELECT id FROM topics WHERE name = ?", {name}).toInt();
                    did << QString("topic %1 removed%2").arg(name, app.removeTopic(topic) ? "" : " REFUSED");
                }
            app.setVisiting(false);
            e << start.date().addDays(day).toString(Qt::ISODate) << " NOTICE OUT: exam on " << values["exam"].toString()
              << (dated ? "" : " (date refused)") << (pasted ? ", topics pasted" : " (paste refused)")
              << ", Banco de Dados 15->20 questions; " << did.join("; ") << "\n";
            const QVariantMap card = app.today()["notice"].toMap();
            QStringList lines;
            for (const QVariant &v : card["lines"].toList())
                lines << v.toMap()["label"].toString() + ": " + v.toMap()["names"].toString();
            e << "CHECK notice card: " << (card.isEmpty() ? "MISSING" : "shown") << " | " << lines.join(" | ") << " | " << card["fitText"].toString()
              << " " << card["left"].toString() << "\n";
            e << "CHECK estimate at the notice: " << estimateBefore << " -> " << app.progress()["estimate"].toMap()["points"].toString()
              << " (" << app.progress()["estimate"].toMap()["range"].toString() << ")\n";
            for (int i = 0; i < app.subjectRows()->count(); ++i) {
                const QVariantMap row = app.subjectRows()->at(i);
                for (const Profile &p : Profiles)
                    if (p.name == row["name"].toString())
                        profileOf[row["subject"].toInt()] = p;
            }
        }
        clock.jumpTo(QDateTime(start.date().addDays(day), QTime(8, 0)));
        app.dayMayHaveTurned();
        const QString date = clock.today().toString(Qt::ISODate);
        // Life: a week off at the start of April, a missed day now and then.
        const bool holiday = day >= 85 && day < 92;
        const bool missed = !holiday && dice.bounded(100) < 7;
        int planned = 0, done = 0, reviewsPlanned = 0, reviewsDone = 0;
        for (const QVariantMap &row : app.todayRows()->rows())
            if (row["row"] == "task") {
                planned += row["focuses"].toInt();
                reviewsPlanned += row["kind"] == "review";
            }
        if (holiday || missed) {
            e << date << " " << (holiday ? "holiday" : "missed") << ": nothing studied, " << planned << " focuses planned\n";
            for (const QVariantMap &row : app.todayRows()->rows())
                if (row["row"] == "task" && !row["done"].toBool()) {
                    const int topic = row["topic"].toInt();
                    const Profile p = profileOf.value(subjectOf(topic));
                    t << day << "," << date << "," << csv(p.name) << "," << p.kind << "," << csv(topicName(topic)) << "," << row["kind"].toString()
                      << "," << row["focuses"].toInt() << "," << csv(row["detail"].toString()) << ",not studied,,,\n";
                }
        } else {
            for (int guard = 0; guard < 40; ++guard) {
                QVariantMap row;
                for (const QVariantMap &r : app.todayRows()->rows())
                    if (r["row"] == "task" && !r["done"].toBool()) { row = r; break; }
                if (row.isEmpty())
                    break;
                const int task = row["task"].toInt(), topic = row["topic"].toInt();
                const Profile p = profileOf.value(subjectOf(topic));
                const QString kind = row["kind"].toString();
                auto line = [&](const QString &outcome, int right, int wrong, int rating) {
                    t << day << "," << date << "," << csv(p.name) << "," << p.kind << "," << csv(topicName(topic)) << "," << kind << ","
                      << row["focuses"].toInt() << "," << csv(row["detail"].toString()) << "," << outcome << ","
                      << (right >= 0 ? QString::number(right) : "") << "," << (wrong >= 0 ? QString::number(wrong) : "") << "," << (rating ? QString::number(rating) : "") << "\n";
                };
                // The avoided subject is put off four times in ten.
                if (p.kind == "avoided" && kind != "review" && dice.bounded(10) < 4 && app.postpone(task)) {
                    line("postponed", -1, -1, 0);
                    continue;
                }
                if (kind == "mock") {
                    // The mock exam: each subject at its current accuracy.
                    QVariantMap exam = app.mockForm(task);
                    QVariantList results;
                    int got = 0, all = 0;
                    for (const QVariant &value : exam["subjects"].toList()) {
                        QVariantMap one = value.toMap();
                        Profile sp;
                        for (const Profile &x : Profiles) if (x.name == one["name"].toString()) sp = x;
                        const double acc = std::min(.95, sp.accuracy + sp.growth * day / 60.0);
                        one["correct"] = int(std::lround(one["count"].toInt() * acc));
                        one["wrong"] = one["count"].toInt() - one["correct"].toInt();
                        got += one["correct"].toInt();
                        all += one["count"].toInt();
                        results << one;
                    }
                    exam["results"] = results;
                    const bool ok = app.saveMock(exam);
                    e << date << " mock exam: " << got << " of " << all << (ok ? "" : " (refused)") << "\n";
                    line(ok ? "done" : "save refused", got, all - got, 0);
                    done += row["focuses"].toInt();
                    if (!ok)
                        break;
                    continue;
                }
                QVariantMap form = app.logForm(task);
                if (form.isEmpty()) {
                    line("no form", -1, -1, 0);
                    break;
                }
                int right = -1, wrong = -1;
                if (kind == "theory") {
                    // Perfect ticks at the goal; flexible needs one more focus
                    // the first time; the rest tick at the goal too.
                    if (form["goalReached"].toBool())
                        form["theoryDone"] = !(p.kind == "flexible" && !asked.contains(-topic) && (asked[-topic] = 1));
                    if (p.kind == "flexible" && dice.bounded(3) == 0)
                        form["note"] = "rever exemplos";
                } else if (kind == "questions" || kind == "review") {
                    const int n = kind == "review" ? 6 + dice.bounded(5) : 12 + dice.bounded(8);
                    const double skill = std::min(.97, p.accuracy + p.growth * sessionsOf.value(topic) / 10.0);
                    const double guess = .2;
                    const double acc = std::clamp(guess + (skill - guess) * recall(topic, day) + (dice.generateDouble() - .5) * .15, 0., 1.);
                    right = int(std::lround(n * acc));
                    wrong = n - right;
                    form["correct"] = right;
                    form["wrong"] = wrong;
                    if (p.kind == "weak" || p.kind == "perfect")
                        form["newErrors"] = wrong;
                }
                const QVariantMap rating = app.ratingFor(form);
                int chosen = 0;
                if (rating["needed"].toBool()) {
                    chosen = rating["suggested"].toInt() ? rating["suggested"].toInt() : 3;
                    if (p.kind == "weak" && dice.bounded(3) == 0)
                        chosen = std::max(1, chosen - 1);
                    else if (dice.bounded(5) == 0)  // anyone's rating is a little off now and then
                        chosen = std::clamp(chosen + (dice.bounded(2) ? 1 : -1), 1, 4);
                    form["rating"] = chosen;
                }
                // Flexible, once a topic is in review: asks for one focus of theory.
                if (p.kind == "flexible" && kind == "review" && !asked.contains(topic) && dice.bounded(4) == 0) {
                    form["note"] = "aprofundar um ponto que as questões mostraram";
                    form["askTheory"] = 1;
                    asked[topic] = 1;
                    e << date << " asked theory: " << topicName(topic) << "\n";
                }
                if (!app.save(form)) {
                    line("save refused", right, wrong, chosen);
                    e << date << " SAVE REFUSED " << kind << " " << topicName(topic) << "\n";
                    break;
                }
                ++sessionsOf[topic];
                touch(topic, day, kind != "theory");
                done += row["focuses"].toInt();
                reviewsDone += kind == "review";
                line("done", right, wrong, chosen);
            }
            // The extra subject: questions at night, twice a week.
            if (dice.bounded(7) < 2) {
                for (const QVariant &v : app.studiedToday()) {
                    const int topic = v.toMap()["topic"].toInt();
                    if (profileOf.value(subjectOf(topic)).kind != "extra")
                        continue;
                    QVariantMap form = app.logFormForExtra(topic);
                    form["correct"] = 7 + dice.bounded(4);
                    form["wrong"] = 1 + dice.bounded(4);
                    form["minutes"] = 20;
                    if (app.ratingFor(form)["needed"].toBool())
                        form["rating"] = 3;
                    e << date << " extra questions: " << topicName(topic) << (app.save(form) ? "" : " (refused)") << "\n";
                    break;
                }
            }
        }
        const QVariantMap progress = app.progress();
        const QVariantMap syllabus = progress["syllabus"].toMap();
        d << day << "," << date << "," << clock.today().dayOfWeek() << "," << (!holiday && !missed) << "," << planned << "," << done << ","
          << reviewsPlanned << "," << reviewsDone << ","
          << db->value("SELECT COUNT(*) FROM topic_memory WHERE due_on IS NOT NULL AND topic_id IN " + InPlan).toInt() << ","
          << db->value("SELECT COUNT(*) FROM topic_memory WHERE due_on < ? AND topic_id IN " + InPlan, {date}).toInt() << ","
          << syllabus["seen"].toInt() << "," << syllabus["mastered"].toInt() << "," << progress["streakDays"].toInt() << ","
          << csv(progress["estimate"].toMap()["points"].toString()) << "\n";
    }

    d.flush(); t.flush(); e.flush();
    // Where each topic ended.
    QFile topics(out + "/topics.csv");
    topics.open(QIODevice::WriteOnly | QIODevice::Truncate);
    QTextStream tp(&topics);
    tp << "subject,profile,topic,status,theory_min,theory_goal,practice_min,practice_goal,questions,right_share,mastery,reviews,last_review,due,first_session,first_review,theory_done_on,note,asked\n";
    for (const Row &r : db->rows("SELECT t.id, t.name, t.subject_id, t.theory_done_on, t.note, t.theory_ask_min, m.theory_done_min, m.theory_budget_min, m.practice_done_min, "
                                 "m.practice_budget_min, m.real_question_count, m.mastery_a, m.mastery_n, m.last_reviewed_on, m.due_on FROM topics t "
                                 "LEFT JOIN topic_memory m ON m.topic_id = t.id ORDER BY t.subject_id, t.id")) {
        const int id = r["id"].toInt();
        const Profile p = profileOf.value(r["subject_id"].toInt());
        const Row q = db->row("SELECT SUM(correct_count) AS c, SUM(correct_count + wrong_count + blank_count) AS n FROM question_results WHERE topic_id = ?", {id});
        tp << csv(p.name) << "," << p.kind << "," << csv(r["name"].toString()) << "," << csv(app.topicView(id)["status"].toString()) << ","
           << r["theory_done_min"].toInt() << "," << r["theory_budget_min"].toInt() << "," << r["practice_done_min"].toInt() << "," << r["practice_budget_min"].toInt() << ","
           << q["n"].toInt() << "," << (q["n"].toInt() ? QString::number(q["c"].toDouble() / q["n"].toDouble(), 'f', 2) : "") << ","
           << (r["mastery_n"].toDouble() > 0 ? QString::number(r["mastery_a"].toDouble() / r["mastery_n"].toDouble(), 'f', 2) : "") << ","
           << db->value("SELECT COUNT(*) FROM reviews WHERE topic_id = ?", {id}).toInt() << "," << r["last_reviewed_on"].toString() << "," << r["due_on"].toString() << ","
           << db->value("SELECT MIN(study_on) FROM sessions WHERE topic_id = ?", {id}).toString() << ","
           << db->value("SELECT MIN(reviewed_on) FROM reviews WHERE topic_id = ?", {id}).toString() << ","
           << r["theory_done_on"].toString() << "," << csv(r["note"].toString()) << "," << r["theory_ask_min"].toInt() << "\n";
    }
    // Review intervals, topic by topic.
    QFile reviews(out + "/reviews.csv");
    reviews.open(QIODevice::WriteOnly | QIODevice::Truncate);
    QTextStream rv(&reviews);
    rv << "subject,topic,reviewed_on,rating,user_rating,question_rating,stability,difficulty\n";
    for (const Row &r : db->rows("SELECT s.name AS subject, t.name, r.reviewed_on, r.rating, r.user_rating, r.question_rating, r.stability, r.difficulty FROM reviews r "
                                 "JOIN topics t ON t.id = r.topic_id JOIN subjects s ON s.id = t.subject_id ORDER BY s.id, t.id, r.reviewed_on"))
        rv << csv(r["subject"].toString()) << "," << csv(r["name"].toString()) << "," << r["reviewed_on"].toString() << "," << r["rating"].toInt() << ","
           << r["user_rating"].toInt() << "," << r["question_rating"].toString() << "," << QString::number(r["stability"].toDouble(), 'f', 1) << ","
           << QString::number(r["difficulty"].toDouble(), 'f', 2) << "\n";
    // Retention on the exam day, by the hidden memory, and the checks each fix
    // promises; a failed one is written out, the run goes on.
    {
        const int examDay = Days;
        double sum = 0, weight = 0;
        int shaky = 0, unseen = 0, all = 0;
        for (const Row &row : db->rows("SELECT t.id, t.name, ps.question_count AS q FROM topics t JOIN syllabus_item_topics it ON it.topic_id = t.id "
                                       "JOIN syllabus_items i ON i.id = it.item_id JOIN plan_subjects ps ON ps.id = i.plan_subject_id")) {
            const int id = row["id"].toInt();
            ++all;
            if (!hidden.contains(id)) {
                ++unseen;
                continue;
            }
            const double r = recall(id, examDay);
            sum += r * std::max(1, row["q"].toInt());
            weight += std::max(1, row["q"].toInt());
            shaky += r < .8;
        }
        e << "EXAM DAY retention (hidden memory, weighted by questions): " << QString::number(weight ? sum / weight : 0, 'f', 3)
          << "; topics under .8: " << shaky << " of " << all << "; never seen: " << unseen << "\n";
        int worst = 0;
        for (const Row &day : db->rows("SELECT t.planned_on, s.id AS subject, COUNT(*) AS n, (SELECT COUNT(*) FROM tasks x WHERE x.planned_on = t.planned_on AND x.kind = 'review') AS all_n "
                                       "FROM tasks t JOIN topics p ON p.id = t.topic_id JOIN subjects s ON s.id = p.subject_id WHERE t.kind = 'review' GROUP BY t.planned_on, s.id"))
            if (day["all_n"].toInt() >= 4 && day["n"].toDouble() / day["all_n"].toInt() > .5)
                ++worst;
        e << "CHECK days where one subject had more than half of 4+ reviews: " << worst << "\n";
        const int stale = db->value("SELECT COUNT(*) FROM topic_memory m WHERE m.topic_id IN " + InPlan + " AND (m.last_reviewed_on IS NULL OR m.last_reviewed_on < ?)",
                                    {start.date().addDays(Days - 30).toString(Qt::ISODate)}).toInt();
        e << "CHECK topics in review not reviewed in the last 30 days: " << stale << "\n";
    }
    // The progress page at the end, as the user would see it.
    // The whole database, for a reviewer who wants what the app itself holds.
    QFile::remove(out + "/omastudy.db");
    db->run("VACUUM INTO ?", {out + "/omastudy.db"});
    QFile end(out + "/progress_end.txt");
    end.open(QIODevice::WriteOnly | QIODevice::Truncate);
    QTextStream en(&end);
    const QVariantMap progress = app.progress();
    for (auto it = progress.begin(); it != progress.end(); ++it)
        en << it.key() << ": " << QVariant(it.value()).toString() << " " << (it.value().canConvert<QVariantList>() ? QString::number(it.value().toList().size()) + " items" : "") << "\n";
    for (const QString &key : {"right", "weak", "weeks", "kept", "syllabus", "estimate", "achievements"}) {
        en << "\n== " << key << "\n";
        const QVariant v = progress[key];
        if (v.canConvert<QVariantList>() && v.typeId() == QMetaType::QVariantList)
            for (const QVariant &item : v.toList())
                en << "  " << QVariant(item.toMap()).toMap().keys().join(",") << " -> " << item.toMap()["name"].toString() << " " << item.toMap()["text"].toString() << " " << item.toMap()["mastery"].toString() << item.toMap()["title"].toString() << " " << item.toMap()["earned"].toString() << "\n";
        else {
            const QVariantMap map = v.toMap();
            for (auto it = map.begin(); it != map.end(); ++it)
                en << "  " << it.key() << ": " << it.value().toString() << "\n";
        }
    }
    qInfo().noquote() << "written to" << out;
    return 0;
}
