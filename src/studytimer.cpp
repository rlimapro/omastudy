#include "studytimer.h"

StudyTimer::StudyTimer(const Clock *clock, QObject *parent) : QObject(parent), m_clock(clock) {
    m_tick.setInterval(1000);
    m_tick.setTimerType(Qt::PreciseTimer);
    connect(&m_tick, &QTimer::timeout, this, &StudyTimer::poll);
}

QString StudyTimer::phaseName() const {
    static const QStringList names{"focus", "break", "long_break", "waiting"};
    return names[m_state.phase];
}

void StudyTimer::start(int task, int topic, const QString &kind, int target, bool pomodoro) {
    m_state = {};
    m_state.task = task;
    m_state.topic = topic;
    m_state.kind = kind;
    m_state.day = m_clock->today();
    m_state.startedAt = m_clock->secs();
    m_state.pomodoro = pomodoro;
    m_state.target = qMax(1, target);
    m_state.focusNumber = 0;
    m_active = true;
    m_resting = false;
    startFocus();
}

void StudyTimer::handOver(int task, int topic, const QString &kind) {
    poll();
    m_state.task = task;
    m_state.topic = topic;
    m_state.kind = kind;
    m_state.startedAt = m_clock->secs();
    m_state.focusSecs = 0;
    m_state.paused = false;
    m_active = true;
    m_mark = m_clock->monotonicMs();
    schedule();
    emit changed();
    emit ticked();
}

void StudyTimer::restore(const State &state) {
    m_state = state;
    m_state.paused = state.phase != Waiting;
    m_active = true;
    m_resting = false;
    m_idleSince = m_clock->monotonicMs();
    m_nudged = true;  // coming back to a paused session is no news
    schedule();
    emit changed();
    emit ticked();
}

void StudyTimer::enter(Phase phase) {
    m_state.phase = phase;
    m_state.phaseSecs = 0;
    m_state.phaseLength = phase == Waiting ? 0
                          : phase == Focus ? (m_state.pomodoro ? m_rhythm.focusMin * 60 : 0)
                          : phase == Break ? m_rhythm.breakMin * 60
                                           : m_rhythm.longBreakMin * 60;
    m_state.paused = false;
    m_carryMs = 0;
    m_mark = m_idleSince = m_clock->monotonicMs();
    m_nudged = false;
    schedule();
    emit changed();
    emit ticked();
}

void StudyTimer::startFocus() {
    ++m_state.focusNumber;
    enter(Focus);
}

void StudyTimer::schedule() {
    if (m_active || m_resting)
        m_tick.start();
    else
        m_tick.stop();
}

void StudyTimer::poll() {
    const qint64 now = m_clock->monotonicMs();
    if (!m_active && !m_resting)
        return;
    if (m_active && (m_state.paused || m_state.phase == Waiting)) {
        m_mark = now;
        const int limit = m_state.paused ? 15 * 60 : 5 * 60;
        if (!m_nudged && now - m_idleSince >= limit * 1000) {
            m_nudged = true;
            emit nudge(m_state.paused);
        }
        return;
    }
    const qint64 ms = now - m_mark + m_carryMs;
    int secs = int(ms / 1000);
    m_carryMs = ms % 1000;
    m_mark = now;
    if (m_state.phaseLength)
        secs = qMin(secs, m_state.phaseLength - m_state.phaseSecs);
    m_state.phaseSecs += secs;
    if (m_state.phase == Focus)
        m_state.focusSecs += secs;
    if (m_state.phaseLength && m_state.phaseSecs >= m_state.phaseLength)
        endPhase();
    emit ticked();
}

void StudyTimer::endPhase() {
    if (m_state.phase == Focus) {
        ++m_focusesToday;
        const bool isLong = m_focusesToday % m_rhythm.longEvery == 0;
        const int number = m_state.focusNumber, target = m_state.target;
        enter(!m_rhythm.autoBreak ? Waiting : isLong ? LongBreak : Break);
        emit focusEnded(number, target, isLong ? m_rhythm.longBreakMin : m_rhythm.breakMin);
        return;
    }
    if (m_resting) {
        m_resting = false;
        schedule();
        emit changed();
        emit breakEnded(0, true);
        return;
    }
    const bool over = finished();
    if (m_rhythm.autoFocus && !over)
        startFocus();
    else
        enter(Waiting);
    emit breakEnded(m_state.focusNumber + (m_state.phase == Waiting ? 1 : 0), over);
}

void StudyTimer::pause() {
    if (!m_active || m_state.paused)
        return;
    poll();
    if (m_state.phase == Waiting)
        return;
    m_state.paused = true;
    m_idleSince = m_clock->monotonicMs();
    m_nudged = false;
    emit changed();
}

void StudyTimer::resume() {
    if (!m_active || !m_state.paused)
        return;
    m_state.paused = false;
    m_mark = m_clock->monotonicMs();
    emit changed();
}

void StudyTimer::toggle() {
    poll();
    if (!m_active)
        return;
    if (m_state.paused)
        resume();
    else if (m_state.phase == Focus)
        pause();
    else
        startFocus();
}

void StudyTimer::stop() {
    poll();
    m_resting = m_active && !m_state.paused && (m_state.phase == Break || m_state.phase == LongBreak);
    m_active = false;
    schedule();
    emit changed();
    emit ticked();
}

StudyTimer::State StudyTimer::state() {
    poll();
    return m_state;
}

int StudyTimer::shownSecs() const {
    if (!m_active && !m_resting)
        return 0;
    return m_state.phaseLength ? m_state.phaseLength - m_state.phaseSecs : m_state.pomodoro ? 0 : m_state.focusSecs;
}

double StudyTimer::progress() const {
    return (m_active || m_resting) && m_state.phaseLength ? double(m_state.phaseSecs) / m_state.phaseLength : 0;
}
