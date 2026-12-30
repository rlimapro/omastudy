#pragma once

#include "database.h"
#include "planner.h"
#include "settings.h"

#include <QDate>

// Between the tables and the planner: reads the active plan as a
// planner::State, writes cycles back, and replays a topic's history.
class Store {
public:
    explicit Store(Database &database) : m_db(database) {}

    struct SubjectInfo {
        int planSubject = 0, id = 0;
        QString name;
        int questions = 0;
        double weight = 0;
        bool estimated = false, essayOnly = false;
        double points = 1;  // for each question
        // Outside the last notice: "bet" (planned as any other) or a
        // likelihood, "high", "medium" or "low" (probable). Empty otherwise.
        QString guess;
        bool probable() const { return !guess.isEmpty() && guess != "bet"; }
    };
    struct TopicInfo {
        QString name, size;
        bool ownLevel = false;
        int level = 0;
    };
    struct Loaded {
        planner::State state;
        QList<SubjectInfo> subjects;  // the plan's, in order; the same index as state.subjects
        QList<TopicInfo> topics;      // the same index as state.topics
        QHash<int, int> topicIndex, subjectIndex;
    };

    Loaded load(int plan, const Settings &settings) const;
    // For a WHERE on a topic's cards and questions: those only of plans that
    // are neither the focus nor the goal being kept wait for their turn.
    static QString relevant(const QString &topic, bool keepGoal);

    // Replays every session of the topic in order (A6). Call it after any
    // change to its sessions, its level or its size.
    void rebuild(int topic);
    void rebuildSubject(int subject);  // the topics that inherit its level

    void saveCycle(int plan, planner::State &state, const QList<planner::Turn> &turns, planner::Day day,
                   const QString &reason);
    // Drops, refills and saves; called when a day opens.
    void refill(int plan, planner::State &state, planner::Day day, const QString &reason);
    // Forgets the rest of the queue and starts over (T51), leaving alone the
    // turns in keep and the pinned ones.
    void restartCycle(int plan, Loaded &loaded, planner::Day day, const QString &reason, const QSet<int> &keep);

    Row nextEssayPart(int plan) const;  // empty when the exam has no essay

    static QString key(const QString &name);  // lower case, no accents, single spaces
    // Topics are named in the notice's own words: a name is a run of whole
    // words of the item's text, or else the whole text.
    static bool inText(const QString &name, const QString &text);
    static QString wholeName(const QString &text);
    // Topics typed in one box, split at a full stop (a dot before a space or
    // the end) or a new line: "OAuth 2.0" and "Node.js" stay whole, and so do
    // abbreviations ("art. 5º") and a piece that goes on in lower case.
    static QStringList splitTopics(const QString &text);
    // Whether the pieces leave no word of the text out, but for "e", "de" and
    // the like: a split that drops "geométricos e matriciais" loses them.
    static bool covers(const QStringList &pieces, const QString &text);

    struct Pasted {
        QString subject;
        QStringList items;
    };
    static QList<Pasted> parse(const QString &text);

    static QString iso(planner::Day day) { return QDate::fromJulianDay(day).toString(Qt::ISODate); }
    static planner::Day day(const QVariant &text) {
        return text.toString().isEmpty() ? planner::NoDay
                                         : planner::Day(QDate::fromString(text.toString(), Qt::ISODate).toJulianDay());
    }

private:
    Database &m_db;
};
