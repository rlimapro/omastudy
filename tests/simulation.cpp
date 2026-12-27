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
};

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
    app.createPlan("Simulação · TI", 5, {}, start.date().addDays(Days).toString(Qt::ISODate));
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
    QHash<int, int> asked;               // flexible: topics that asked for theory
    auto subjectOf = [&](int topic) { return db->value("SELECT subject_id FROM topics WHERE id = ?", {topic}).toInt(); };
    auto topicName = [&](int topic) { return db->value("SELECT name FROM topics WHERE id = ?", {topic}).toString(); };

    for (int day = 0; day < Days; ++day) {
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
                    const double acc = std::min(.97, p.accuracy + p.growth * sessionsOf.value(topic) / 10.0 + (dice.generateDouble() - .5) * .15);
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
          << db->value("SELECT COUNT(*) FROM topic_memory WHERE due_on IS NOT NULL").toInt() << ","
          << db->value("SELECT COUNT(*) FROM topic_memory WHERE due_on < ?", {date}).toInt() << ","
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
    // The progress page at the end, as the user would see it.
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
