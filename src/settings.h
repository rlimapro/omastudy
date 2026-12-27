#pragma once

#include "planner.h"

#include <QString>
#include <QTime>
#include <QVariantMap>

class Database;

// What the user configured, over the defaults in code; the table keeps only
// what differs.
struct Settings {
    planner::Config study;
    bool pomodoro = true;
    bool autoBreak = true, autoFocus = false;
    bool sound = true;
    bool codex = true;  // when Claude's plan is nearly used up
    bool keepGoal = true;  // its reviews go on while another exam has the focus
    bool notifyTimer = true, notifyEvening = true;
    QTime evening{21, 0};
    QString materials;  // the folder of course materials; empty is the standard one
    QString profile;    // the preset last chosen: long, balanced, close; empty for none

    // Profiles: presets of the planning values that shape the plan most.
    static QStringList profileKeys();                       // the values a profile sets
    static QVariantMap profileValues(const QString &name);  // empty for an unknown one
    QString profileNow() const;
    QVariantMap toMapPlain() const;  // the chosen one while its values hold, else custom

    static Settings load(const Database &database);
    // Returns false, writing nothing, for a key or value that makes no sense.
    static bool store(const Database &database, const QString &key, const QVariant &value);
    QVariantMap toMap() const;
    // {low, high, standard} of a number.
    static QVariantMap limits(const QString &key);
    // What calibrates the plan, and goes back to the standard together.
    static QStringList planning();
};
