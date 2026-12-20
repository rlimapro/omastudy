#pragma once

#include <QDateTime>
#include <QString>
#include <QStringList>
#include <functional>

#include "settings.h"

// "Time to study", even with the app closed: a systemd user timer runs
// `omastudy remind` at each day's start and in the evening (A41).
class Reminders {
public:
    using Run = std::function<void(const QStringList &systemctlArguments)>;

    Reminders(const QString &unitFolder, const QString &stateFile, const QString &program, Run run);
    static Reminders standard();

    // Writes the timer, or takes it away, when it differs from what's there.
    bool sync(const Settings &settings, bool hasPlan);

    enum Kind { None, Study, Evening };
    // Which reminder this moment calls for. One more than two hours late, from
    // a computer that was asleep, says nothing; nor does one already given.
    Kind due(const Settings &settings, const QDateTime &now, bool evening = true) const;
    void given(Kind kind, const QDateTime &now);

    static QString timerText(const Settings &settings);  // empty: nothing to remind of

private:
    QString m_folder, m_state, m_program;
    Run m_run;
};
