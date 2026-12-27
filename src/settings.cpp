#include "settings.h"

#include <QDir>

#include "database.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <functional>

namespace {

using planner::DayKind;

const QStringList kinds{"normal", "mock", "light", "off"};

struct Field {
    std::function<QVariant(const Settings &)> get;
    std::function<bool(Settings &, const QVariant &)> set;
    int low = 0, high = 0;
};

Field number(std::function<int &(Settings &)> at, int low, int high) {
    return {[at](const Settings &s) { return at(const_cast<Settings &>(s)); },
            [=](Settings &s, const QVariant &v) {
                bool ok = false;
                const int n = v.toInt(&ok);
                if (!ok || n < low || n > high)
                    return false;
                at(s) = n;
                return true;
            },
            low, high};
}

Field flag(bool Settings::*member) {
    return {[=](const Settings &s) { return s.*member; },
            [=](Settings &s, const QVariant &v) {
                s.*member = v.toBool();
                return true;
            }};
}

bool setTime(QTime &time, const QVariant &value) {
    const QTime read = QTime::fromString(value.toString(), "H:mm");
    if (!read.isValid())
        return false;
    time = read;
    return true;
}

const QMap<QString, Field> &fields() {
    static const QMap<QString, Field> all = [] {
        QMap<QString, Field> f;
        f["focus"] = number([](Settings &s) -> int & { return s.study.focusMin; }, 15, 60);
        f["break"] = number([](Settings &s) -> int & { return s.study.breakMin; }, 1, 30);
        f["longBreak"] = number([](Settings &s) -> int & { return s.study.longBreakMin; }, 1, 60);
        f["longEvery"] = number([](Settings &s) -> int & { return s.study.longEvery; }, 2, 8);
        f["finalDays"] = number([](Settings &s) -> int & { return s.study.finalDays; }, 7, 60);
        f["subjectsPerDay"] = number([](Settings &s) -> int & { return s.study.subjectsPerDay; }, 2, 6);
        f["weakFocuses"] = number([](Settings &s) -> int & { return s.study.weakFocuses; }, 1, 4);
        f["reviewPercent"] = number([](Settings &s) -> int & { return s.study.reviewPercent; }, 20, 60);
        f["hardTheory"] = number([](Settings &s) -> int & { return s.study.hardTheoryMin; }, 25, 300);
        f["practice"] = number([](Settings &s) -> int & { return s.study.practiceMin; }, 25, 150);
        f["baseMinutes"] = number([](Settings &s) -> int & { return s.study.baseMinutes; }, 0, 600);
        f["baseCounts"] = {[](const Settings &s) { return s.study.baseCounts; },
                           [](Settings &s, const QVariant &v) {
                               s.study.baseCounts = v.toBool();
                               return true;
                           }};
        f["recallPercent"] = number([](Settings &s) -> int & { return s.study.recallPercent; }, 80, 95);
        f["pomodoro"] = flag(&Settings::pomodoro);
        f["autoBreak"] = flag(&Settings::autoBreak);
        f["autoFocus"] = flag(&Settings::autoFocus);
        f["codex"] = flag(&Settings::codex);
        f["keepGoal"] = flag(&Settings::keepGoal);
        f["sound"] = flag(&Settings::sound);
        f["notifyTimer"] = flag(&Settings::notifyTimer);
        f["notifyEvening"] = flag(&Settings::notifyEvening);
        f["profile"] = {[](const Settings &s) { return s.profile; },
                        [](Settings &s, const QVariant &v) {
                            const QString name = v.toString();
                            if (!name.isEmpty() && Settings::profileValues(name).isEmpty())
                                return false;
                            s.profile = name;
                            return true;
                        }};
        f["materials"] = {[](const Settings &s) { return s.materials; },
                          [](Settings &s, const QVariant &v) {
                              QString path = v.toString().trimmed();
                              if (path.startsWith("~/"))
                                  path = QDir::homePath() + path.mid(1);
                              if (!path.isEmpty() && !QDir::isAbsolutePath(path))
                                  return false;
                              s.materials = path.isEmpty() ? QString() : QDir::cleanPath(path);
                              return true;
                          }};
        f["evening"] = {[](const Settings &s) { return s.evening.toString("HH:mm"); },
                        [](Settings &s, const QVariant &v) { return setTime(s.evening, v); }};
        for (int day = 0; day < 7; ++day) {
            const QString n = QString::number(day);
            f["minutes" + n] = number([day](Settings &s) -> int & { return s.study.weekMinutes[day]; }, 0, 960);
            f["kind" + n] = {[day](const Settings &s) { return kinds[int(s.study.weekKind[day])]; },
                             [day](Settings &s, const QVariant &v) {
                                 const int k = kinds.indexOf(v.toString());
                                 if (k >= 0)
                                     s.study.weekKind[day] = DayKind(k);
                                 return k >= 0;
                             }};
        }
        return f;
    }();
    return all;
}

QString encode(const QVariant &value) {
    const QByteArray array = QJsonDocument(QJsonArray{QJsonValue::fromVariant(value)}).toJson(QJsonDocument::Compact);
    return QString::fromUtf8(array.mid(1, array.size() - 2));
}

QVariant decode(const QString &text) {
    return QJsonDocument::fromJson("[" + text.toUtf8() + "]").array().at(0).toVariant();
}

} // namespace

Settings Settings::load(const Database &database) {
    Settings settings;
    for (const Row &row : database.rows("SELECT key, value FROM settings"))
        if (const auto field = fields().constFind(row["key"].toString()); field != fields().constEnd())
            field->set(settings, decode(row["value"].toString()));
    return settings;
}

bool Settings::store(const Database &database, const QString &key, const QVariant &value) {
    const auto field = fields().constFind(key);
    Settings settings;
    const QVariant standard = field == fields().constEnd() ? QVariant() : field->get(settings);
    if (field == fields().constEnd() || !field->set(settings, value))
        return false;
    const QVariant clean = field->get(settings);
    if (clean == standard)
        database.run("DELETE FROM settings WHERE key = ?", {key});
    else
        database.run("INSERT INTO settings(key, value) VALUES(?, ?) ON CONFLICT(key) DO UPDATE SET value = excluded.value",
                     {key, encode(clean)});
    return true;
}

QVariantMap Settings::limits(const QString &key) {
    const Field field = fields().value(key);
    return {{"low", field.low}, {"high", field.high}, {"standard", field.get ? field.get(Settings()) : QVariant()}};
}

QStringList Settings::planning() {
    return {"subjectsPerDay", "weakFocuses", "reviewPercent", "hardTheory", "practice", "recallPercent", "baseMinutes", "baseCounts", "finalDays", "keepGoal"};
}

QVariantMap Settings::toMap() const {
    QVariantMap map;
    for (auto it = fields().begin(); it != fields().end(); ++it)
        map[it.key()] = it->get(*this);
    map["profileNow"] = profileNow();
    return map;
}

QVariantMap Settings::toMapPlain() const {
    QVariantMap map;
    for (auto it = fields().begin(); it != fields().end(); ++it)
        map[it.key()] = it->get(*this);
    return map;
}

QStringList Settings::profileKeys() { return {"hardTheory", "subjectsPerDay", "reviewPercent"}; }

QVariantMap Settings::profileValues(const QString &name) {
    if (name == "long")
        return {{"hardTheory", 100}, {"subjectsPerDay", 3}, {"reviewPercent", 40}};
    if (name == "balanced")
        return {{"hardTheory", 85}, {"subjectsPerDay", 5}, {"reviewPercent", 50}};
    if (name == "close")
        return {{"hardTheory", 70}, {"subjectsPerDay", 5}, {"reviewPercent", 50}};
    return {};
}

// What was chosen, while its values are still the ones in use; a change to
// any of them makes it the user's own.
QString Settings::profileNow() const {
    const QVariantMap now = toMapPlain();
    auto holds = [&](const QString &name) {
        const QVariantMap want = profileValues(name);
        for (const QString &key : profileKeys())
            if (now.value(key) != want.value(key))
                return false;
        return true;
    };
    if (!profile.isEmpty())
        return holds(profile) ? profile : "custom";
    // None chosen yet: values that match one are that one.
    for (const QString &name : {"long", "balanced", "close"})
        if (QString(name) != "close" && holds(name))
            return name;
    return "custom";
}
