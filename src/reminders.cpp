#include "reminders.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QMap>
#include <QProcess>
#include <QSaveFile>
#include <QStandardPaths>

#include "clock.h"

namespace {

const char *const Names[] = {"Mon", "Tue", "Wed", "Thu", "Fri", "Sat", "Sun"};

QByteArray read(const QString &path) {
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
}

bool write(const QString &path, const QByteArray &text) {
    QSaveFile file(path);
    return file.open(QIODevice::WriteOnly) && file.write(text) == text.size() && file.commit();
}

bool studies(const Settings &settings, int weekday) {
    return settings.study.weekKind[weekday] != planner::DayKind::Off && settings.study.weekMinutes[weekday] > 0;
}

} // namespace

Reminders::Reminders(const QString &unitFolder, const QString &stateFile, const QString &program, Run run)
    : m_folder(unitFolder), m_state(stateFile), m_program(program), m_run(std::move(run)) {}

Reminders Reminders::standard() {
    return Reminders(QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + "/systemd/user",
                     QDir::homePath() + "/.local/state/omastudy/reminded", QCoreApplication::applicationFilePath(),
                     [](const QStringList &arguments) {
                         // One after the other, and never behind the window's back.
                         auto *process = new QProcess(qApp);
                         QObject::connect(process, &QProcess::finished, process, [process](int code) {
                             if (code)
                                 qWarning("systemctl: %s", process->readAllStandardError().constData());
                             process->deleteLater();
                         });
                         process->start("systemctl", QStringList{"--user"} + arguments);
                         process->waitForFinished(5000);
                     });
}

QString Reminders::timerText(const Settings &settings) {
    QMap<QString, QStringList> days;  // time: its weekdays
    for (int day = 0; day < 7; ++day) {
        if (!studies(settings, day))
            continue;
        if (settings.notifyStudy) {
            const int real = settings.weekStart[day].hour() < Clock::TurnHour ? (day + 1) % 7 : day;
            days[settings.weekStart[day].toString("HH:mm")] << Names[real];
        }
        if (settings.notifyEvening) {
            // After midnight it is still that day's evening.
            const int real = settings.evening.hour() < Clock::TurnHour ? (day + 1) % 7 : day;
            const QString time = settings.evening.toString("HH:mm");
            if (!days[time].contains(Names[real]))
                days[time] << Names[real];
        }
    }
    if (days.isEmpty())
        return {};
    QString text = "[Unit]\nDescription=Omastudy reminders\n\n[Timer]\n";
    for (auto it = days.begin(); it != days.end(); ++it)
        text += "OnCalendar=" + it.value().join(',') + " *-*-* " + it.key() + ":00\n";
    return text + "AccuracySec=1s\n\n[Install]\nWantedBy=timers.target\n";
}

bool Reminders::sync(const Settings &settings, bool hasPlan) {
    const QString timer = m_folder + "/omastudy-remind.timer", service = m_folder + "/omastudy-remind.service";
    const QByteArray wanted = hasPlan ? timerText(settings).toUtf8() : QByteArray();
    // The sound and the app a click opens outlive the command itself.
    const QByteArray command = "[Unit]\nDescription=Omastudy reminder\n\n[Service]\nExecStart=\"" + m_program.toUtf8()
                               + "\" remind\nKillMode=process\n";
    if (wanted.isEmpty()) {
        if (!QFile::exists(timer))
            return true;
        m_run({"disable", "--now", "omastudy-remind.timer"});
        const bool gone = QFile::remove(timer) && (!QFile::exists(service) || QFile::remove(service));
        m_run({"daemon-reload"});
        return gone;
    }
    if (read(timer) == wanted && read(service) == command)
        return true;
    QDir().mkpath(m_folder);
    if (!write(timer, wanted) || !write(service, command))
        return false;
    m_run({"daemon-reload"});
    m_run({"enable", "omastudy-remind.timer"});
    m_run({"restart", "omastudy-remind.timer"});
    return true;
}

Reminders::Kind Reminders::due(const Settings &settings, const QDateTime &now, bool evening) const {
    const QDate today = Clock::studyDay(now);
    const int weekday = today.dayOfWeek() - 1;
    if (!studies(settings, weekday))
        return None;
    const QStringList done = QString::fromUtf8(read(m_state)).split('\n');
    const auto near = [&](const QTime &time) {
        const QDateTime when(time.hour() < Clock::TurnHour ? today.addDays(1) : today, time);
        const qint64 late = when.secsTo(now);
        return late >= -60 && late <= 2 * 3600;
    };
    const QString date = today.toString(Qt::ISODate);
    if (evening && settings.notifyEvening && near(settings.evening) && !done.contains(date + " evening"))
        return Evening;
    if (settings.notifyStudy && near(settings.weekStart[weekday]) && !done.contains(date + " study"))
        return Study;
    return None;
}

void Reminders::given(Kind kind, const QDateTime &now) {
    const QString date = Clock::studyDay(now).toString(Qt::ISODate);
    QStringList lines;
    for (const QString &line : QString::fromUtf8(read(m_state)).split('\n'))
        if (line.startsWith(date))
            lines << line;
    lines << date + (kind == Evening ? " evening" : " study");
    QDir().mkpath(QFileInfo(m_state).absolutePath());
    write(m_state, lines.join('\n').toUtf8() + '\n');
}
