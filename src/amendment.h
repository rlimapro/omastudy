#pragma once

#include "proposal.h"

class Database;

// What a newer document changes in a plan that is under way, one change at a
// time: what was, what becomes of it and where it says so. Nothing is applied
// until the user has seen them all.
struct Amendment {
    struct Topic {
        QString name, size = "normal";
        int id = 0;  // one already studied, which keeps its history
    };
    struct Change {
        QString op;      // set, add, remove
        QString target;  // plan, part, date, subject, item
        QString id;      // as in current(); a made up one for what is added
        QString field;   // of a set
        QString parent;  // the subject of an item
        QString name;    // what it is about
        QString before, after;
        QJsonObject value;  // what an addition brings along
        QList<Topic> topics;
        QString quote;
        int page = 0;
        QString doubt;  // missing (not in the document), left (no topic covers it), past
        bool on = true;
    };
    QList<Change> changes;
    QStringList notes;  // worth knowing, and nothing for the plan
    bool full = false;  // the document is a whole notice, compared here

    // The plan as the agent gets it and as changes refer to it.
    static QJsonObject current(Database &db, int plan);
    static Amendment read(const QJsonObject &answer, const DocumentText &document, const QJsonObject &current, const QDate &today);
    static Amendment compare(const Proposal &proposal, const QJsonObject &overview, const QJsonObject &current, const QDate &today);
    static Amendment fromJson(const QJsonObject &json);
    QJsonObject toJson() const;

    // How much two names share, from 0 to 1.
    static double alike(const QString &a, const QString &b);

    void toggle(int change, bool on);  // a new subject takes its items along
    int chosen() const;
};
