#pragma once

#include <QDate>
#include <QObject>
#include <QTimer>

#include "clock.h"

// The stopwatch of one task, free or Pomodoro (A21 to A25). It knows nothing
// of the database: changed() says when to save, and state() what.
class StudyTimer : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool active READ active NOTIFY changed)
    Q_PROPERTY(int taskId READ taskId NOTIFY changed)
    Q_PROPERTY(QString phase READ phaseName NOTIFY changed)
    Q_PROPERTY(bool paused READ paused NOTIFY changed)
    Q_PROPERTY(bool running READ running NOTIFY changed)
    Q_PROPERTY(bool pomodoro READ pomodoro NOTIFY changed)
    Q_PROPERTY(int focusNumber READ focusNumber NOTIFY changed)
    Q_PROPERTY(int target READ target NOTIFY changed)
    Q_PROPERTY(bool finished READ finished NOTIFY changed)
    Q_PROPERTY(int focusSecs READ focusSecs NOTIFY ticked)
    Q_PROPERTY(int shownSecs READ shownSecs NOTIFY ticked)
    Q_PROPERTY(double progress READ progress NOTIFY ticked)
    // A break that outlives its task: the last focus was logged during it.
    Q_PROPERTY(bool resting READ resting NOTIFY changed)
    // Minutes given to this focus beyond the usual length, by the +5.
    Q_PROPERTY(int addedMin READ addedMin NOTIFY changed)
    Q_PROPERTY(bool extendable READ extendable NOTIFY changed)

public:
    enum Phase { Focus, Break, LongBreak, Waiting };
    struct Rhythm {
        int focusMin = 25, breakMin = 5, longBreakMin = 15, longEvery = 4;
        bool autoBreak = true, autoFocus = false;
    };
    struct State {
        int task = 0, topic = 0;
        QString kind;
        QDate day;
        qint64 startedAt = 0;
        int focusSecs = 0;
        bool pomodoro = true;
        Phase phase = Focus;
        int phaseSecs = 0, phaseLength = 0;  // length 0: no end
        int focusNumber = 1, target = 1;
        bool paused = false;
        // A review's focus is a share of a whole one: its own minutes, and
        // the break only once the shares make a whole focus.
        int focusMin = 0, shares = 1;
    };

    explicit StudyTimer(const Clock *clock, QObject *parent = nullptr);

    void setRhythm(const Rhythm &rhythm) { m_rhythm = rhythm; }
    // Focuses finished today, for the long break; the backend keeps it.
    void setFocusesToday(int count) { m_focusesToday = count; }
    int focusesToday() const { return m_focusesToday; }
    int focusLength() const { return (m_state.focusMin ? m_state.focusMin : m_rhythm.focusMin) * 60; }

    void start(int task, int topic, const QString &kind, int target, bool pomodoro, int focusMin = 0, int shares = 1);
    void restore(const State &state);  // always paused
    Q_INVOKABLE void pause();
    Q_INVOKABLE void resume();
    Q_INVOKABLE void toggle();  // what Space does
    // More (or, negative, less) time for this focus alone. Right after a
    // focus has ended it opens that focus again for the extra minutes.
    Q_INVOKABLE bool extend(int minutes);
    void stop();    // the task is over; a break under way goes on as rest
    void poll();    // brings the state up to the clock

    State state();
    bool active() const { return m_active; }
    int taskId() const { return m_active ? m_state.task : 0; }
    QString phaseName() const;
    bool paused() const { return m_active && m_state.paused; }
    bool running() const { return m_active && !m_state.paused && m_state.phase != Waiting; }
    bool focusing() const { return running() && m_state.phase == Focus; }
    bool pomodoro() const { return m_state.pomodoro; }
    int focusNumber() const { return m_state.focusNumber; }
    int target() const { return m_state.target; }
    bool finished() const { return m_active && m_state.pomodoro && m_state.phase != Focus && m_state.focusNumber >= m_state.target; }
    int focusSecs() const { return m_active ? m_state.focusSecs : 0; }
    int shownSecs() const;
    double progress() const;
    bool resting() const { return m_resting; }
    int addedMin() const;
    bool extendable() const;

signals:
    void changed();
    void ticked();
    void focusEnded(int number, int target, int breakMin);
    void breakEnded(int nextFocus, bool finished);
    void reviewEnded();  // its share of the focus, with no break yet
    void nudge(bool paused);  // forgotten, waiting or paused

private:
    void enter(Phase phase);
    void startFocus();
    void endPhase();
    void schedule();

    const Clock *m_clock;
    Rhythm m_rhythm;
    State m_state;
    bool m_active = false, m_resting = false, m_nudged = false;
    int m_focusesToday = 0;
    int m_endedLength = 0;
    int m_shared = 0;  // reviews ended since the last whole focus  // the focus that just ended, while it may still go on
    qint64 m_mark = 0, m_carryMs = 0, m_idleSince = 0;
    QTimer m_tick;
};
