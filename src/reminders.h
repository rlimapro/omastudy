#pragma once

#include <QDateTime>
#include <QString>
#include <QStringList>
#include <functional>

#include "settings.h"

// A nudge in the evening, even with the app closed, when the day has had no
// study: a systemd user timer runs `omastudy remind` (A41). There is no
// reminder at a set hour to start: the user's days have none.
class Reminders {
public:
    using Run = std::function<void(const QStringList &systemctlArguments)>;

    Reminders(const QString &unitFolder, const QString &stateFile, const QString &program, Run run);
    static Reminders standard();

    // Writes the timer, or takes it away, when it differs from what's there.
    bool sync(const Settings &settings, bool hasPlan);

    enum Kind { None, Evening };
    // Which reminder this moment calls for. One more than two hours late, from
    // a computer that was asleep, says nothing; nor does one already given.
    Kind due(const Settings &settings, const QDateTime &now) const;
    void given(Kind kind, const QDateTime &now);

    static QString timerText(const Settings &settings);  // empty: nothing to remind of

private:
    QString m_folder, m_state, m_program;
    Run m_run;
};
