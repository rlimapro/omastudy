#pragma once

#include <QDateTime>
#include <QElapsedTimer>

// The only source of time in the app, so tests and the demo can hold it.
class Clock {
public:
    virtual ~Clock() = default;
    virtual QDateTime now() const = 0;       // local wall clock
    virtual qint64 monotonicMs() const = 0;  // for measuring, never goes back

    qint64 secs() const { return now().toSecsSinceEpoch(); }
    // The study day turns at 04:00: studying past midnight is still yesterday.
    static QDate studyDay(const QDateTime &time) { return time.addSecs(-TurnHour * 3600).date(); }
    QDate today() const { return studyDay(now()); }
    qint64 msToTurn() const {
        const QDateTime current = now();
        return qMax<qint64>(1000, current.msecsTo(QDateTime(today().addDays(1), QTime(TurnHour, 0))));
    }
    static constexpr int TurnHour = 4;
};

class SystemClock : public Clock {
public:
    SystemClock() { m_timer.start(); }
    QDateTime now() const override { return QDateTime::currentDateTime(); }
    qint64 monotonicMs() const override { return m_timer.elapsed(); }

private:
    QElapsedTimer m_timer;
};

class FixedClock : public Clock {
public:
    explicit FixedClock(const QDateTime &start) : m_now(start) {}
    QDateTime now() const override { return m_now; }
    qint64 monotonicMs() const override { return m_monotonic; }
    void advance(qint64 seconds) {
        m_now = m_now.addSecs(seconds);
        m_monotonic += seconds * 1000;
    }
    void jumpTo(const QDateTime &time) { m_now = time; }

private:
    QDateTime m_now;
    qint64 m_monotonic = 0;
};
