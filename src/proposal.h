#pragma once

#include "documenttext.h"

#include <QDate>
#include <QJsonArray>
#include <QJsonObject>
#include <QList>
#include <QString>
#include <QStringList>
#include <QVariant>
#include <optional>

// What an agent read in a syllabus, checked against the document and open to
// the user's corrections until it becomes a plan. Values stay as the document
// has them until here; only the app turns them into numbers.
struct Proposal {
    struct Topic {
        QString name, size = "normal";
    };
    struct Item {
        QString number, quote;
        int page = 0, pageEnd = 0;
        // verified, missing (not in the document), left (in the document, with
        // no item), accepted, manual or removed
        QString status = "verified";
        QList<Topic> topics;
        bool pending() const { return status == "missing" || status == "left"; }
    };
    struct Subject {
        QString name, part, scope = "objective";
        int questions = 0;
        QList<Item> items;
        double points = 0;  // for each question, when they aren't those of its test
        void take(const Subject &other);  // the same subject, read or named twice
        QList<Topic> topics() const;  // each once, in order, without the removed
    };
    struct Part {
        QString id, name, kind = "objective";
        int questions = 0, options = 0;  // 0: the document doesn't say
        double right = 1, wrong = 0, blank = 0;
        std::optional<double> least;
        QJsonObject essay;
    };

    QString role, organization, board, number;
    QString exam;     // ISO
    QString oddDate;  // what it said, when that is no date
    bool tentative = false;
    int minutes = 0;
    std::optional<double> least, leastEssay;
    QList<Part> parts;
    QList<Subject> subjects;
    QStringList warnings;
    // Topics that may be, under other names, some already known. Those that
    // are on become the same topic when the plan is made.
    struct Link {
        QString subject, topic;
        int id = 0;
        QString name, nameSubject;
        bool on = false;
    };
    QList<Link> links;
    bool matched = false;  // they were looked for
    int linked(const QString &subject, const QString &topic) const;

    static Proposal read(const QJsonObject &answer, const DocumentText &document);
    static Proposal fromJson(const QJsonObject &json);
    QJsonObject toJson() const;

    int pending() const;
    // What each subject has of the exam: a test that gives only its total
    // shares it among those that say nothing (I16), as the plan does.
    struct Share {
        double questions = 0, points = 1, weight = 0;
        bool estimated = false;
    };
    QList<Share> shares() const;
    int options() const;  // of the first objective part; 0 when unknown

    void editSubject(int subject, const QString &name, int questions);
    // A name that is already there makes the two one.
    void editTopic(int subject, const QString &topic, const QString &name, const QString &size);
    void removeTopic(int subject, const QString &topic);
    void addTopic(int subject, const QString &name, const QString &size);
    void settle(int subject, int item, bool keep);

    // "0,50 ponto negativo" is 0.5; how it counts is the caller's to know.
    static std::optional<double> amount(const QString &text);
    static int minutesIn(const QString &text);
};
