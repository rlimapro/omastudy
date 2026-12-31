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

void StudyTimer::start(int task, int topic, const QString &kind, int target, bool pomodoro, int focusMin, int shares) {
    m_state = {};
    m_state.task = task;
    m_state.topic = topic;
    m_state.kind = kind;
    m_state.day = m_clock->today();
    m_state.startedAt = m_clock->secs();
    m_state.pomodoro = pomodoro;
    m_state.target = qMax(1, target);
    m_state.focusMin = focusMin;
    m_state.shares = qMax(1, shares);
    m_state.focusNumber = 0;
    m_active = true;
    m_resting = false;
    startFocus();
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
    if (phase == Focus)
        m_endedLength = 0;
    m_state.phase = phase;
    m_state.phaseSecs = 0;
    m_state.phaseLength = phase == Waiting ? 0
                          : phase == Focus ? (m_state.pomodoro ? focusLength() : 0)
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
        const int length = m_state.phaseLength;
        if (m_state.shares > 1 && ++m_shared < m_state.shares) {
            // A review done, the next may follow: no break in between.
            enter(Waiting);
            m_endedLength = length;
            emit reviewEnded();
            return;
        }
        m_shared = 0;
        ++m_focusesToday;
        const bool isLong = m_focusesToday % m_rhythm.longEvery == 0;
        const int number = m_state.focusNumber, target = m_state.target;
        enter(!m_rhythm.autoBreak ? Waiting : isLong ? LongBreak : Break);
        m_endedLength = length;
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

int StudyTimer::addedMin() const {
    if (!m_active || !m_state.pomodoro || m_state.phase != Focus || !m_state.phaseLength)
        return 0;
    return qMax(0, (m_state.phaseLength - focusLength()) / 60);
}

bool StudyTimer::extendable() const {
    return m_active && m_state.pomodoro && ((m_state.phase == Focus && m_state.phaseLength) || m_endedLength);
}

bool StudyTimer::extend(int minutes) {
    poll();
    if (!extendable() || !minutes)
        return false;
    if (m_state.phase != Focus) {
        if (minutes < 0)
            return false;
        // The break gives way: the same focus, a little longer.
        --m_focusesToday;
        m_state.phase = Focus;
        m_state.phaseSecs = m_endedLength;
        m_state.phaseLength = m_endedLength + minutes * 60;
        m_state.paused = false;
        m_endedLength = 0;
        m_carryMs = 0;
        m_mark = m_idleSince = m_clock->monotonicMs();
        m_nudged = false;
        schedule();
        emit changed();
        emit ticked();
        return true;
    }
    // Never shorter than usual, nor than what is already behind.
    const int length = qMax(qMax(focusLength(), m_state.phaseSecs + 60), m_state.phaseLength + minutes * 60);
    if (length == m_state.phaseLength)
        return false;
    m_state.phaseLength = length;
    emit changed();
    emit ticked();
    return true;
}

void StudyTimer::stop() {
    poll();
    m_endedLength = 0;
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
