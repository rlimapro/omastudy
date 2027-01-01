#include "planner.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace planner {
namespace {

constexpr double W[21] = {0.212,  1.2931, 2.3065, 8.2956, 6.4133, 0.8334, 3.0194, 0.001,  1.8722, 0.1666, 0.796,
                          1.4835, 0.0614, 0.2629, 1.6483, 0.6014, 1.8729, 0.5425, 0.0912, 0.0658, 0.1542};
constexpr int MaxInterval = 60;
constexpr double PriorWeight = 15, Decay = .98;
constexpr int ReinforceMin = 50;
constexpr int CyclePerSubject = 3, CycleMin = 12, CycleMax = 40, RefillBelow = 9;
constexpr int MinTurns[6] = {4, 4, 2, 1, 1, 1};
constexpr double ReviewShareFull = .60;
constexpr int BacklogDays = 3, VeryLateDays = 7, ReviewMin = 12;  // planning: how many fit in a focus
constexpr double ReviewReserve = .30, Slack = .25;
constexpr int EssentialMin = 25;
constexpr int SweepDays = 21, LateNewDays = 5;
constexpr double SubjectPace = 1.6;
constexpr double LowScore = .45;  // net score, guessing taken off: about 56% right with five options  // focuses a day one subject can take, on average
constexpr double SafeStability = .7;          // the user's ratings are noisy
constexpr double SubjectReviewShare = .35, SubjectReviewLate = .45;
constexpr int PracticeEnough = 5;
constexpr double MockCoverage = .20;

const double decayExponent = -W[20];
const double factor = std::pow(.9, 1 / decayExponent) - 1;

double startingDifficulty(int rating) { return W[4] - std::exp(W[5] * (rating - 1)) + 1; }

// Python's round(), half to even, which the simulation used.
int roundEven(double value) { return int(std::nearbyint(value)); }

Depth depthOf(const State &state, int topic) { return state.depth.value(topic, Depth::Complete); }

// A topic left out that is studied anyway (late in the final stretch) gets
// the essential goals.
int theoryGoal(const State &state, int topic) {
    const Topic &t = state.topics[topic];
    return depthOf(state, topic) != Depth::Complete ? std::min(t.theoryGoal, EssentialMin) : t.theoryGoal;
}

int practiceGoal(const State &state, int topic) {
    const Topic &t = state.topics[topic];
    return depthOf(state, topic) != Depth::Complete ? std::min(t.practiceGoal, EssentialMin) : t.practiceGoal;
}

// Theory ends when the user says so; past its goal it asks for one more focus.
int theoryLeft(const State &state, int topic, int goal) {
    const Topic &t = state.topics[topic];
    if (goal <= 0 || t.theoryDone)
        return 0;
    return t.theoryMin < goal ? goal - t.theoryMin : t.theoryMore ? state.config.focusMin : 0;
}

int cost(const State &state, int topic, Depth depth) {
    const Topic &t = state.topics[topic];
    if (t.memory || depth == Depth::Out)
        return 0;
    const int theory = depth == Depth::Essential ? std::min(t.theoryGoal, EssentialMin) : t.theoryGoal;
    const int practice = depth == Depth::Essential ? std::min(t.practiceGoal, EssentialMin) : t.practiceGoal;
    return rounded(state.config, theoryLeft(state, topic, theory))
           + std::max(t.practiceMin < practice ? 1 : 0, rounded(state.config, practice - t.practiceMin));
}

double priority(const Topic &t, Day day) {
    const double urgency = t.contactOn == NoDay ? 1 : 1 + std::min(day - t.contactOn, 30) / 30.0;
    return t.weight * t.need() * urgency * t.reuse;
}

double subjectWeight(const State &state, int subject) {
    double sum = 0;
    for (int t : state.subjects[subject].topics)
        sum += state.topics[t].weight;
    return sum;
}

bool countsAsDue(const State &state, const Topic &t) {
    return t.dueOn != NoDay && t.reinforceMin <= 0 && (state.exam == NoDay || t.dueOn < state.exam);
}

} // namespace

// A fifth of the time the exam has been known, a week at least: a notice two
// months out leaves twelve days of final stretch, not a third of the sprint.
int finalStretch(const State &state) {
    const Day known = std::max(state.start, state.examKnown == NoDay ? state.start : state.examKnown);
    const int span = state.exam - known;
    // A notice only weeks away keeps the old quarter, so something still fits.
    return std::min(state.config.finalDays, span >= 28 ? std::max(7, int(.2 * span)) : int(.25 * span));
}

// Reviews of the final weeks: every topic gets at least one in the last three
// (the sweep), and one that would be shaky on the exam day gets one anyway.
bool needsSweep(const State &state, const Topic &t, Day day) {
    if (state.exam == NoDay || !t.memory || t.reinforceMin > 0 || t.weight <= 0)
        return false;
    const int left = state.exam - day;
    if (left > SweepDays || left < 3 || t.reviewedOn == day)
        return false;
    return t.reviewedOn < state.exam - SweepDays
           || retrievability(state.exam - t.reviewedOn, SafeStability * t.memory->stability) < .9;
}

double retrievability(double days, double stability) { return std::pow(1 + factor * days / stability, decayExponent); }

Memory review(std::optional<Memory> before, int days, int rating) {
    auto clamp = [](double d) { return std::clamp(d, 1.0, 10.0); };
    if (!before)
        return {std::max(W[rating - 1], .001), clamp(startingDifficulty(rating))};
    const double s = before->stability, d = before->difficulty, r = retrievability(days, s);
    double next;
    if (rating == 1)
        next = std::min(W[11] * std::pow(d, -W[12]) * (std::pow(s + 1, W[13]) - 1) * std::exp((1 - r) * W[14]),
                        s / std::exp(W[17] * W[18]));
    else
        next = s * (1 + std::exp(W[8]) * (11 - d) * std::pow(s, -W[9]) * (std::exp((1 - r) * W[10]) - 1)
                            * (rating == 2 ? W[15] : 1) * (rating == 4 ? W[16] : 1));
    const double moved = d + (10 - d) * (-W[6] * (rating - 3)) / 9;
    return {std::max(next, .001), clamp(W[7] * startingDifficulty(4) + (1 - W[7]) * moved)};
}

int interval(double stability, int recallPercent) {
    return std::clamp(roundEven(stability / factor * (std::pow(recallPercent / 100., 1 / decayExponent) - 1)), 1, MaxInterval);
}

double netScore(int correct, int wrong, int blank, int options) {
    const int total = correct + wrong + blank;
    return total ? std::clamp((correct - wrong / double(options - 1)) / total, 0.0, 1.0) : 0;
}

int ratingFromScore(double score) { return score < .30 ? 1 : score < .55 ? 2 : score < .80 ? 3 : 4; }

int combinedRating(int own, int questions, double score) {
    if (questions < 5)
        return own;
    int rating = ratingFromScore(score);
    if (questions < 10)
        rating = std::max(rating, own - 1);
    return std::min(own, rating);
}

int examGap(Day on, Day exam, double stability, int gap) {
    if (exam == NoDay || exam <= on)
        return gap;
    const int half = std::max(1, int(exam - on) / 2);
    // A topic that will still be recalled on the exam day may wait longer,
    // but never past three weeks or half the time left, whichever is longer.
    if (retrievability(exam - on, SafeStability * stability) >= .9)
        return std::min(gap, std::max(21, half));
    return std::min(gap, half);
}

bool hardReview(Topic &t, Day day, int rating, int questions, double score) {
    const bool rose = questions >= 5 && t.lastScore >= 0 && score > t.lastScore + .05;
    if (questions >= 5) {
        t.lastScore = score;
        t.recent.append(score);
        if (t.recent.size() > 3)
            t.recent.removeFirst();
    }
    // Points from the ratings, rising scores spared; and, apart from them, a
    // topic whose last three scores stay low and flat, whatever it rated.
    t.failStreak = rating == 1 ? t.failStreak + (rose ? 1 : 2) : rating == 2 ? t.failStreak + (rose ? 0 : 1) : 0;
    bool low = false;
    if (t.recent.size() == 3) {
        const double mean = (t.recent[0] + t.recent[1] + t.recent[2]) / 3;
        low = mean < LowScore && t.recent[2] - t.recent[0] <= .1;
    }
    if (t.failStreak < FailLimit && !low)
        return false;
    if (t.reinforcedOn != NoDay && day - t.reinforcedOn < 14) {
        t.failStreak = FailLimit - 1;
        return false;
    }
    t.recent.clear();
    t.failStreak = std::max(t.failStreak, FailLimit);  // tells it apart from theory asked for
    return true;
}

Band band(double mastery) { return mastery < .5 ? Band::Low : mastery < .66 ? Band::Middle : Band::High; }

double startingMastery(int level) { return .10 + .16 * level; }

double Topic::need() const { return std::max(.10, 1 - mastery()); }

int focuses(const Config &c, int minutes) {
    int n = 0, used = 0;
    while (true) {
        const int add = c.focusMin + (n == 0 ? 0 : n % c.longEvery == 0 ? c.longBreakMin : c.breakMin);
        if (used + add > minutes)
            return n;
        used += add;
        ++n;
    }
}

int rounded(const Config &c, int minutes) {
    return minutes > 0 ? std::max(1, roundEven(minutes / double(c.focusMin))) : 0;
}

int clockMinutes(const Config &c, int focuses) {
    int used = 0;
    for (int n = 0; n < focuses; ++n)
        used += c.focusMin + (n == 0 ? 0 : n % c.longEvery == 0 ? c.longBreakMin : c.breakMin);
    return used;
}

int normalSession(const Config &c) { return std::max(1, roundEven(50.0 / c.focusMin)); }

int reviewsPerFocus(const Config &c) { return std::max(1, c.focusMin / ReviewMin); }

int reviewMinutes(const Config &c) { return std::max(1, c.focusMin / reviewsPerFocus(c)); }

int reviewFocuses(const Config &c, int reviews) {
    const int per = reviewsPerFocus(c);
    return (reviews + per - 1) / per;
}

DayKind dayKind(const State &state, Day day) { return state.config.weekKind[day % 7]; }

int capacity(const State &state, Day day) {
    if (const auto it = state.dayMinutes.constFind(day); it != state.dayMinutes.constEnd())
        return focuses(state.config, *it);
    return dayKind(state, day) == DayKind::Off ? 0 : focuses(state.config, state.config.weekMinutes[day % 7]);
}

Phase phase(const State &state, Day day) {
    if (state.exam == NoDay)
        return Phase::Normal;
    const int left = state.exam - day;
    if (left <= 0)
        return Phase::Over;
    if (left == 1)
        return Phase::Eve;
    const int stretch = finalStretch(state);
    return left <= std::min(7, stretch) ? Phase::Last : left <= stretch ? Phase::Final : Phase::Normal;
}

Status status(const Topic &t) {
    if (t.memory)
        return t.mastery() >= .75 && t.memory->stability >= 21 && t.realQuestions >= 30 ? Status::Mastered
                                                                                        : Status::Reviewing;
    return t.theoryMin > 0 || t.practiceMin > 0 || t.theoryDone ? Status::Studying : Status::New;
}

void setGoals(Topic &t, int level, const QString &size, const Config &config) {
    const Band b = band(startingMastery(level));
    const double scale = size == "short" ? .5 : size == "long" ? 2 : 1;
    t.theoryGoal = int((b == Band::Low ? config.hardTheoryMin : b == Band::Middle ? config.hardTheoryMin / 2 : 0) * scale);
    t.practiceGoal = b == Band::High ? std::max(25, config.practiceMin / 2) : config.practiceMin;
}

double subjectMastery(const State &state, int subject) {
    double sum = 0, weight = 0;
    for (int t : state.subjects[subject].topics) {
        sum += state.topics[t].mastery() * state.topics[t].weight;
        weight += state.topics[t].weight;
    }
    return weight > 0 ? sum / weight : startingMastery(state.subjects[subject].level);
}

bool isWeak(const State &state, int subject) {
    return !state.subjects[subject].probable && state.subjects[subject].level <= 2 && subjectMastery(state, subject) < .66;
}

bool isFree(const State &state, const Topic &t) {
    if (t.blockedOutside)
        return false;
    return std::all_of(t.requires_.begin(), t.requires_.end(), [&](int r) {
        return state.topics[r].weight <= 0 || depthOf(state, r) == Depth::Out || state.topics[r].memory || band(state.topics[r].mastery()) == Band::High;
    });
}

Day fitEnd(const State &state, Day day, bool *provisional) {
    if (provisional)
        *provisional = false;
    if (state.exam != NoDay)
        return state.exam - finalStretch(state);
    const Day from = std::max(day, state.start);
    if (state.horizon == NoDay)
        return NoDay;
    if (provisional)
        *provisional = true;
    // Passed with topics still unseen: they stay at the essential, rather
    // than slowing down when the hurry is greatest.
    if (state.horizon <= from)
        return from + 1;
    // Room at the end for every topic to be reviewed at least once.
    const int margin = std::clamp(int(.15 * (state.horizon - from)), 7, std::max(7, state.config.finalDays));
    return std::max(from + 1, state.horizon - margin);
}

Fit fit(const State &state, Day day) {
    Fit result;
    const Day end = fitEnd(state, day, &result.provisional);
    QList<int> open;
    for (int i = 0; i < state.topics.size(); ++i)
        if (!state.topics[i].memory && state.topics[i].weight > 0) {
            result.needed += cost(state, i, Depth::Complete);
            open << i;
        }
    if (end != NoDay) {
        double available = 0;
        for (Day d = std::max(day, state.start); d < end; ++d)
            available += capacity(state, d) * (1 - ReviewReserve);
        const int days = std::max(0, end - std::max(day, state.start));
        if (state.mocks.on)
            for (int week = 0; week < 7; ++week)
                if (state.config.weekKind[week] == DayKind::Mock) {
                    available -= days / std::max(7, state.mocks.every) * 7 * (1 - ReviewReserve);
                    break;
                }
        if (state.essays.on)
            available -= days / 14 * state.essays.focuses * (1 - ReviewReserve);
        if (state.config.baseCounts)
            available -= std::min(state.base.lessons * 2, days * state.base.weekly / 7);
        available = std::max(0., available);
        available *= 1 - Slack;
        result.capacity = int(available);

        auto value = [&](int t) { return state.topics[t].weight * state.topics[t].need() * state.topics[t].reuse; };
        double missing = result.needed;
        // First less depth, where a focus buys the least...
        QList<int> order = open;
        std::sort(order.begin(), order.end(), [&](int x, int y) {
            const double vx = value(x) / std::max(1, cost(state, x, Depth::Complete));
            const double vy = value(y) / std::max(1, cost(state, y, Depth::Complete));
            return vx != vy ? vx < vy : x > y;
        });
        for (int t : order) {
            if (missing <= available)
                break;
            const int saved = cost(state, t, Depth::Complete) - cost(state, t, Depth::Essential);
            if (saved > 0) {
                result.depth[t] = Depth::Essential;
                missing -= saved;
            }
        }
        // ...then whole topics, the least valuable first; never for a horizon,
        // which is a guess: what doesn't fit is only told.
        if (result.provisional && missing > available)
            result.short_ = int(missing - available);
        std::sort(order.begin(), order.end(), [&](int x, int y) {
            return value(x) != value(y) ? value(x) < value(y) : x > y;
        });
        for (int t : order) {
            if (result.provisional)
                break;
            if (missing <= available)
                break;
            missing -= cost(state, t, result.depth.value(t, Depth::Complete));
            result.depth[t] = Depth::Out;
        }
    }
    // A subject goes no faster than about two focuses a day, however much the
    // plan holds: one with more to learn than that before the final stretch
    // learns all of it to the essential, and leaves out the lightest if still
    // short.
    if (end != NoDay) {
        const int days = std::max(0, end - std::max(day, state.start));
        const double room = days * SubjectPace;
        for (int x = 0; x < state.subjects.size(); ++x) {
            QList<int> mine;
            double need = 0;
            for (int t : std::as_const(open))
                if (state.topics[t].subject == x && result.depth.value(t, Depth::Complete) != Depth::Out) {
                    mine << t;
                    need += cost(state, t, result.depth.value(t, Depth::Complete));
                }
            if (need <= room)
                continue;
            auto value = [&](int t) { return state.topics[t].weight * state.topics[t].need() * state.topics[t].reuse; };
            std::sort(mine.begin(), mine.end(), [&](int a, int b) { return value(a) != value(b) ? value(a) < value(b) : a > b; });
            // All of it to the essential, not only its last topics: those
            // studied first would spend the time the last ones need.
            for (int t : std::as_const(mine)) {
                if (result.depth.value(t, Depth::Complete) == Depth::Complete) {
                    need -= cost(state, t, Depth::Complete) - cost(state, t, Depth::Essential);
                    result.depth[t] = Depth::Essential;
                }
            }
            for (int t : std::as_const(mine)) {
                if (need <= room || result.provisional)
                    break;
                need -= cost(state, t, result.depth.value(t, Depth::Complete));
                result.depth[t] = Depth::Out;
            }
        }
    }
    for (int t = 0; t < state.topics.size(); ++t) {
        if (state.topics[t].weight <= 0)
            continue;
        const Depth d = result.depth.value(t, Depth::Complete);
        ++(d == Depth::Complete ? result.complete : d == Depth::Essential ? result.essential : result.out);
    }
    return result;
}

Task activity(const State &state, Day day, int subject, const QSet<int> &used, Phase phase) {
    const QList<int> &topics = state.subjects[subject].topics;
    const int limit = band(subjectMastery(state, subject)) == Band::Low ? 1 : normalSession(state.config);
    auto task = [&](Activity kind, int topic, int focuses) {
        return Task{kind, topic, focuses, 0, false, isWeak(state, subject)};
    };

    for (int t : topics)
        if (state.topics[t].reinforceMin > 0 && !used.contains(t))
            return task(Activity::Theory, t, std::min(limit, rounded(state.config, state.topics[t].reinforceMin)));

    int open = -1;
    for (int t : topics)
        if (status(state.topics[t]) == Status::Studying) {
            open = t;
            break;
        }
    // In the final stretch a topic never seen still opens if it is among the
    // heaviest third of those not seen, until five days before the exam.
    const bool late = phase == Phase::Final && state.exam - day > LateNewDays;
    double heavy = 0;
    if (late) {
        QList<double> weights;
        for (const Topic &t : state.topics)
            if (status(t) == Status::New && t.weight > 0)
                weights << t.weight;
        std::sort(weights.begin(), weights.end(), std::greater<>());
        heavy = weights.isEmpty() ? 1e9 : weights[(weights.size() - 1) / 3];
    }
    if (open < 0 && (phase == Phase::Normal || late)) {
        // What is learned first comes first; with no order, what weighs more.
        double best = -1;
        int place = 0;
        for (int t : topics) {
            const Topic &topic = state.topics[t];
            if (status(topic) != Status::New || topic.weight <= 0 || (!late && depthOf(state, t) == Depth::Out)
                || (late && topic.weight < heavy) || !isFree(state, topic))
                continue;
            const int here = topic.learn > 0 ? topic.learn : std::numeric_limits<int>::max();
            if (const double p = priority(topic, day); open < 0 || here < place || (here == place && p > best)) {
                best = p;
                place = here;
                open = t;
            }
        }
    }
    if (open >= 0 && phase != Phase::Last && phase != Phase::Eve && !used.contains(open)) {
        if (const int theory = theoryLeft(state, open, theoryGoal(state, open)); theory > 0)
            return task(Activity::Theory, open, std::min(limit, rounded(state.config, theory)));
        return task(Activity::Questions, open,
                    std::min(limit, std::max(1, rounded(state.config, practiceGoal(state, open)
                                                                          - state.topics[open].practiceMin))));
    }

    int best = -1;
    double top = -1;
    for (int t : topics) {
        const Topic &topic = state.topics[t];
        if (!topic.memory || topic.reinforceMin > 0 || topic.weight <= 0 || used.contains(t))
            continue;
        if (const double p = priority(topic, day); p > top) {
            top = p;
            best = t;
        }
    }
    return best >= 0 ? task(Activity::Questions, best, limit) : Task{};
}

QList<Turn> newCycle(State &state, Day day) { return newCycle(state, day, {}); }

QList<Turn> newCycle(State &state, Day day, const QHash<int, int> &had) {
    state.depth = fit(state, day).depth;
    const Phase now = phase(state, day);
    QList<int> alive;
    for (int x = 0; x < state.subjects.size(); ++x)
        if (subjectWeight(state, x) > 0 && activity(state, day, x, {}, now).kind != Activity::None)
            alive << x;
    if (alive.isEmpty())
        return {};

    QHash<int, double> share;
    double total = 0;
    for (int x : alive) {
        double sum = 0;
        for (int t : state.subjects[x].topics) {
            const Topic &topic = state.topics[t];
            // Questions on a topic in review feed the mastery, not the memory:
            // its reviews keep it, so only what is not yet in review asks for
            // turns. A subject all in review still has its one turn a volta.
            if (!topic.memory)
                sum += topic.weight * topic.need() * topic.reuse;
        }
        // After a notice that came out late, what it brought that is still
        // unseen weighs double: the new comes first, the firm still has turns.
        if (state.exam != NoDay && state.examKnown != NoDay && state.examKnown > state.start && !state.subjects[x].probable) {
            double unseen = 0, all = 0;
            for (int t : state.subjects[x].topics) {
                all += state.topics[t].weight;
                unseen += status(state.topics[t]) == Status::New ? state.topics[t].weight : 0;
            }
            if (all > 0)
                sum *= 1 + unseen / all;
        }
        share[x] = sum;
        total += sum;
    }
    if (total <= 0)  // all in review and none asks: equal turns
        for (int x : alive) {
            share[x] = 1;
            total += 1;
        }
    const int size = std::clamp(CyclePerSubject * int(alive.size()), CycleMin, CycleMax);
    QHash<int, double> ideal;
    QHash<int, int> minimum, count;
    int given = 0;
    for (int x : alive) {
        ideal[x] = size * share[x] / total;
        minimum[x] = isWeak(state, x)
                         ? std::max(1, std::min(MinTurns[state.subjects[x].level], roundEven(2 * ideal[x])))
                         : 1;
        count[x] = std::max(minimum[x], int(ideal[x]));
        given += count[x];
    }
    QList<int> byRemainder = alive;
    std::stable_sort(byRemainder.begin(), byRemainder.end(),
                     [&](int x, int y) { return ideal[x] - int(ideal[x]) > ideal[y] - int(ideal[y]); });
    for (int x : byRemainder) {
        if (given >= size)
            break;
        if (count[x] <= ideal[x]) {
            ++count[x];
            ++given;
        }
    }
    for (int x : alive)
        if (state.subjects[x].probable)
            count[x] = std::min(count[x], 2);
    for (int x : alive)
        if (const int before = had.value(x); before > 0) {
            count[x] = std::max(0, count[x] - before);
            minimum[x] = std::min(minimum[x], count[x]);
        }

    struct Slot {
        double place;
        int subject, focuses;
    };
    QList<Slot> slots_;
    for (int x : alive) {
        if (count[x] <= 0)
            continue;
        const int turns = state.subjects[x].probable ? 1 : std::max(std::max(1, minimum[x]), (count[x] + 1) / 2);
        for (int j = 0; j < turns; ++j)
            slots_ << Slot{(j + .5) / turns, x, count[x] / turns + (j < count[x] % turns ? 1 : 0)};
    }
    std::stable_sort(slots_.begin(), slots_.end(), [](const Slot &a, const Slot &b) { return a.place < b.place; });
    ++state.cycle;
    QList<Turn> added;
    for (const Slot &s : slots_)
        added << Turn{state.nextTurnId--, s.subject, s.focuses, state.cycle, NoDay};
    state.queue += added;
    return added;
}

QList<int> refill(State &state, Day day, bool *added) {
    *added = false;
    QList<int> dropped;
    const Phase now = phase(state, day);
    const bool phaseChanged = now != state.lastPhase;
    state.lastPhase = now;
    for (int i = state.queue.size() - 1; i >= 0; --i) {
        const Turn &turn = state.queue[i];
        if (turn.pinnedOn >= day)
            continue;
        if (phaseChanged || activity(state, day, turn.subject, {}, now).kind == Activity::None) {
            dropped << turn.id;
            state.queue.removeAt(i);
        }
    }
    int left = 0;
    for (const Turn &turn : state.queue)
        left += turn.focuses;
    if (day >= state.start && now != Phase::Over && left < RefillBelow)
        *added = !newCycle(state, day).isEmpty();
    return dropped;
}

int mockSize(const State &state, bool full) {
    if (full)
        return state.mocks.questions;
    const int part = int(std::lround(state.mocks.questions * coverage(state) / 10)) * 10;
    return std::min(state.mocks.questions, std::max(30, part));
}

Extras extras(const State &state, Day day, const Used &used) {
    Extras out;
    const Phase now = phase(state, day);
    const DayKind kind = dayKind(state, day);
    int room = capacity(state, day) - used.focuses;
    if (capacity(state, day) <= 0 || day < state.start || now == Phase::Over || now == Phase::Eve || kind == DayKind::Off)
        return out;

    auto lesson = [&](int most) {
        const Foundation &b = state.base;
        if (used.lesson || b.lessons <= 0 || now != Phase::Normal || kind == DayKind::Light || most <= 0)
            return 0;
        const Day monday = day - day % 7;
        const int left = b.weekly - (b.week == monday ? b.done : 0);
        int days = 0;
        for (Day d = day; d < monday + 7; ++d)
            days += dayKind(state, d) != DayKind::Light && capacity(state, d) > 0;
        return left > 0 ? std::min({2, (left + days - 1) / std::max(1, days), most}) : 0;
    };
    if (!state.config.baseCounts)  // on top of the day, however full it is
        out.lesson = lesson(2);
    if (room <= 0)
        return out;

    // Cards and questions wait until there is enough for a focus, or one has
    // waited two days.
    int due = 0, late = 0;
    for (Day d : state.practice) {
        due += d <= day;
        late += d <= day - 2;
    }
    if (!used.practice && (due >= PracticeEnough || late)) {
        out.practice = 1;
        --room;
    }
    if (kind == DayKind::Light || room <= 0)
        return out;

    const Mocks &m = state.mocks;
    const bool ready = now != Phase::Normal || coverage(state) >= MockCoverage;
    // Weekly in the last six weeks, the last one a week before the exam.
    const int mockEvery = state.exam != NoDay && state.exam - day <= 42 ? std::min(m.every, 7) : m.every;
    if (m.on && !used.mock && kind == DayKind::Mock && ready && day - std::max(m.last, state.start) >= mockEvery
        && (state.exam == NoDay || state.exam - day > 6)) {
        out.full = now != Phase::Normal || mockSize(state, false) >= m.questions;
        out.questions = mockSize(state, out.full);
        // A focus as the clock counts it, breaks included, since a mock has none.
        const int whole = capacity(state, day);
        const double minutes = state.dayMinutes.contains(day) ? state.dayMinutes[day] : state.config.weekMinutes[day % 7];
        const double each = minutes / std::max(1, whole);
        auto cost = [&](int questions) {
            out.mock = std::max(1, int(std::lround(questions * m.minutesEach / each)));
            out.fix = std::max(1, int(std::lround(questions * m.minutesEach / 2 / each)));
            return out.mock + out.fix;
        };
        while (cost(out.questions) > room && !out.full && out.questions > 20)
            out.questions -= 10;
        if (out.mock + out.fix > room && (!out.full || out.mock > room + 2))
            out.questions = out.mock = out.fix = 0, out.full = false;  // too short a day for one worth taking
        else if (out.mock + out.fix > room)  // a whole one may run over; its correction takes what is left
            out.fix = std::max(1, room - out.mock);
        room -= out.mock + out.fix;
    }

    const EssayDays &e = state.essays;
    const int every = state.exam != NoDay && state.exam - day <= 56 ? 7 : 14;
    if (e.on && !used.essay && !out.mock && !(used.mock && kind == DayKind::Mock) && ready && day - std::max(e.last, state.start) >= every && e.focuses <= room
        && (state.exam == NoDay || state.exam - day > 6)) {
        // A mock day with no mock is the best one for it: wait, if it is near.
        bool better = false;
        for (Day d = day + 1; kind != DayKind::Mock && d <= day + 6; ++d)
            better = better || (dayKind(state, d) == DayKind::Mock && capacity(state, d) >= e.focuses
                                && !(m.on && d - std::max(m.last, state.start) >= m.every));
        if (!better) {
            out.essay = e.focuses;
            room -= out.essay;
        }
    }

    if (state.config.baseCounts)
        out.lesson = lesson(room);
    return out;
}

QList<Task> buildDay(const State &original, Day day, const Used &before, QList<int> *keptOut) {
    const Phase now = phase(original, day);
    if (now == Phase::Over || day < original.start)
        return {};
    State state = original;  // the content loop tries progress on this copy
    const Config &config = state.config;
    DayKind kind = dayKind(state, day);
    int room = capacity(state, day);
    if (now == Phase::Eve) {
        room /= 2;
        kind = DayKind::Light;
    }
    const Extras beside = extras(original, day, before);
    room -= before.focuses + beside.total() - (config.baseCounts ? 0 : beside.lesson);

    QList<Task> tasks;
    QSet<int> used = before.topics;
    QHash<int, int> today = before.subjects;
    auto advance = [&](const Task &task) {
        Topic &t = state.topics[task.topic];
        const int minutes = task.focuses * config.focusMin;
        if (t.reinforceMin > 0) {
            used << task.topic;
        } else if (task.kind == Activity::Theory) {
            t.theoryMin += minutes;
            t.theoryMore = false;
        } else if (!t.memory) {
            t.practiceMin += minutes;
            if (t.practiceMin >= practiceGoal(state, task.topic))
                used << task.topic;
        } else {
            used << task.topic;
        }
    };

    // Pinned turns hold their day whatever else fits (T36).
    for (const Turn &turn : std::as_const(original.queue)) {
        if (turn.pinnedOn != day || before.turns.contains(turn.id))
            continue;
        Task task = activity(state, day, turn.subject, used, now);
        if (task.kind == Activity::None)
            continue;
        task.focuses = turn.focuses;
        task.turn = turn.id;
        task.pinned = true;
        tasks << task;
        today[turn.subject] += task.focuses;
        room -= task.focuses;
        advance(task);
    }
    state.queue.removeIf([&](const Turn &turn) { return turn.pinnedOn != NoDay || before.turns.contains(turn.id); });
    if (room <= 0)
        return tasks;
    const int whole = room;

    // Reviews under their ceiling (T26), and a partner for an odd one (T27).
    QList<int> due;
    for (int t = 0; t < state.topics.size(); ++t)
        if (countsAsDue(state, state.topics[t]) && state.topics[t].dueOn <= day && !used.contains(t)
            && state.topics[t].weight > 0)
            due << t;
    std::sort(due.begin(), due.end(), [&](int x, int y) {
        const Topic &a = state.topics[x], &b = state.topics[y];
        const bool lateA = day - a.dueOn > VeryLateDays, lateB = day - b.dueOn > VeryLateDays;
        if (lateA != lateB)
            return lateA;
        if (lateA)
            return a.dueOn != b.dueOn ? a.dueOn < b.dueOn : x < y;
        const double va = a.weight * (1 - retrievability(day - a.reviewedOn, a.memory->stability));
        const double vb = b.weight * (1 - retrievability(day - b.reviewedOn, b.memory->stability));
        return va != vb ? va > vb : x < y;
    });
    const int per = reviewsPerFocus(config);
    double ceiling = config.reviewPercent / 100.;
    if (now != Phase::Normal)
        ceiling = std::max(ceiling, ReviewShareFull);
    if (due.size() > BacklogDays * per * std::max(1, int(whole * ceiling)))
        ceiling = std::max(ceiling, ReviewShareFull);
    if (kind == DayKind::Light)
        ceiling = 1;
    const int ceilingFocuses = std::max(0, std::max(1, int(whole * ceiling)) - reviewFocuses(config, before.reviews));
    // In the final weeks, topics no review is due for yet but that the sweep
    // asks for (needsSweep) come after those due.
    QList<int> sweep;
    if (now != Phase::Eve && kind != DayKind::Light)
        for (int t = 0; t < state.topics.size(); ++t)
            if (!used.contains(t) && !due.contains(t) && needsSweep(state, state.topics[t], day))
                sweep << t;
    auto atExam = [&](int t) {
        const Topic &x = state.topics[t];
        return retrievability(state.exam - x.reviewedOn, SafeStability * x.memory->stability);
    };
    std::stable_sort(sweep.begin(), sweep.end(), [&](int x, int y) { return atExam(x) < atExam(y); });
    QList<int> soon;
    for (int t = 0; t < state.topics.size(); ++t) {
        const Topic &topic = state.topics[t];
        if (countsAsDue(state, topic) && day < topic.dueOn && topic.dueOn <= day + 2 && topic.reviewedOn < day - 1
            && !used.contains(t) && topic.weight > 0)
            soon << t;
    }
    std::stable_sort(soon.begin(), soon.end(), [&](int x, int y) { return state.topics[x].dueOn < state.topics[y].dueOn; });
    int reviewRoom = std::min({room, ceilingFocuses, reviewFocuses(config, due.size() + sweep.size())});
    const int places = reviewRoom * per;

    // No subject takes more than its share of the reviews; the rest wait for
    // the next days. The share grows when one of the subject's reviews is
    // late, and there is none when only one subject has any.
    QSet<int> subjects;
    for (const QList<int> *list : {&due, &soon, &sweep})
        for (int t : *list)
            subjects << state.topics[t].subject;
    QHash<int, int> taken;
    auto fits = [&](int t) {
        if (subjects.size() < 2)
            return true;
        bool behind = false;
        for (int other : std::as_const(due))
            behind |= state.topics[other].subject == state.topics[t].subject && day - state.topics[other].dueOn > BacklogDays;
        const int most = std::max(1, int(std::ceil(places * (behind ? SubjectReviewLate : SubjectReviewShare))));
        return taken.value(state.topics[t].subject) < most;
    };
    QList<int> reviews;
    auto take = [&](const QList<int> &from) {
        for (int t : from)
            if (reviews.size() < places && !reviews.contains(t) && fits(t)) {
                reviews << t;
                ++taken[state.topics[t].subject];
            }
    };
    take(due);
    if (reviews.size() < places)
        take(soon);
    if (reviews.size() < places)
        take(sweep);
    for (int t : std::as_const(reviews)) {
        tasks << Task{Activity::Review, t, 0, 0, false, false};
        used << t;
    }
    if (reviews.size() < places && !reviews.isEmpty())
        reviewRoom = std::min(reviewRoom, reviewFocuses(config, reviews.size()));
    else if (reviews.isEmpty())
        reviewRoom = 0;
    room -= reviewRoom;

    // The goal behind this exam takes what its reviews leave: the places free
    // in their last focus and one focus more, or all of a light day. Nothing
    // in the final stretch, which is this exam's alone.
    int keptRoom = 0;
    if (now == Phase::Normal && !original.kept.isEmpty()) {
        QList<Kept> waiting;
        for (const Kept &one : original.kept)
            if (one.dueOn != NoDay && one.dueOn <= day && !before.kept.contains(one.id))
                waiting << one;
        std::stable_sort(waiting.begin(), waiting.end(), [&](const Kept &a, const Kept &b) {
            return retrievability(day - a.reviewedOn, a.memory.stability) < retrievability(day - b.reviewedOn, b.memory.stability);
        });
        const int spare = std::max(0, reviewRoom * per - int(reviews.size()));
        const int more = std::min(room, kind == DayKind::Light ? room : std::min(before.kept.isEmpty() ? 1 : 0, std::max(0, ceilingFocuses - reviewRoom)));
        waiting = waiting.mid(0, spare + more * per);
        keptRoom = reviewFocuses(config, std::max(0, int(waiting.size()) - spare));
        room -= keptRoom;
        if (keptOut)
            for (const Kept &one : std::as_const(waiting))
                *keptOut << one.id;
    }
    // A light day is its reviews first, then content for the time it still
    // has; the eve of the exam only reviews.
    if (now == Phase::Eve)
        return tasks;

    // Content: walk the queue (T29).
    QList<Task> content;
    const int perSubject = std::max(2, int(std::ceil((whole - reviewRoom - keptRoom) / double(config.subjectsPerDay))));
    // When the day can't be filled within its limits, one subject more
    // comes first; only then does a subject take more focuses than its
    // limit, a hard one's included.
    int stage = 0;  // 1: one subject more; 2: past focuses a subject
    while (room > 0 && !state.queue.isEmpty()) {
        int found = -1, focuses = 0;
        Task task;
        for (int i = 0; i < state.queue.size(); ++i) {
            const Turn &turn = state.queue[i];
            if (!today.contains(turn.subject) && today.size() >= config.subjectsPerDay + (stage > 0))
                continue;
            const int limit = stage == 2 ? 99 : isWeak(state, turn.subject) ? config.weakFocuses : perSubject;
            const int already = today.value(turn.subject);
            if (already >= limit)
                continue;
            task = activity(state, day, turn.subject, used, now);
            if (task.kind == Activity::None)
                continue;
            found = i;
            focuses = std::min({turn.focuses, task.focuses, room, limit - already});
            break;
        }
        if (found < 0) {
            if (stage == 2) {
                // Still room: what today's practice finishes lets its subject
                // open another topic, rather than leaving the day empty.
                bool opened = false;
                for (int t : std::as_const(used))
                    if (config.fillShortDays && !state.topics[t].memory && state.topics[t].reinforceMin <= 0) {
                        state.topics[t].memory = review({}, 0, 3);
                        opened = true;
                    }
                if (!opened)
                    break;
            }
            stage = std::min(stage + 1, 2);
            continue;
        }
        Turn &turn = state.queue[found];
        task.focuses = focuses;
        task.turn = turn.id;
        content << task;
        today[turn.subject] += focuses;
        room -= focuses;
        turn.focuses -= focuses;
        if (turn.focuses <= 0)
            state.queue.removeAt(found);
        advance(task);
    }

    // The queue's order, but two blocks of one subject don't sit together
    // when another can come between.
    int previous = -1;
    while (!content.isEmpty()) {
        int next = 0;
        for (int i = 0; i < content.size(); ++i)
            if (state.topics[content[i].topic].subject != previous) {
                next = i;
                break;
            }
        const Task task = content.takeAt(next);
        previous = state.topics[task.topic].subject;
        tasks << task;
    }
    return tasks;
}

Task nextTask(const State &state, Day day, const Used &used) {
    const Phase now = phase(state, day);
    for (const Turn &turn : state.queue) {
        if (used.turns.contains(turn.id) || turn.pinnedOn != NoDay)
            continue;
        Task task = activity(state, day, turn.subject, used.topics, now);
        if (task.kind == Activity::None)
            continue;
        task.focuses = std::min(task.focuses, turn.focuses);
        task.turn = turn.id;
        return task;
    }
    return {};
}

void consume(State &state, int turn, int focuses) {
    for (int i = 0; i < state.queue.size(); ++i)
        if (state.queue[i].id == turn) {
            state.queue[i].focuses -= focuses;
            if (state.queue[i].focuses <= 0)
                state.queue.removeAt(i);
            return;
        }
}

void answer(Topic &t, double questions, double score) {
    const double keep = std::pow(Decay, questions);
    t.a = t.a * keep + questions * score;
    t.n = t.n * keep + questions;
    t.realQuestions += int(questions);
}

void record(State &state, Day day, const Task &task, int minutes, double questions, double score, int rating) {
    Topic &t = state.topics[task.topic];
    t.contactOn = day;
    if (task.turn)
        consume(state, task.turn, task.focuses);
    if (task.kind == Activity::Theory) {
        if (t.reinforceMin > 0) {
            t.reinforceMin = std::max(0, t.reinforceMin - minutes);
            if (t.reinforceMin == 0) {
                t.failStreak = 0;
                t.reinforcedOn = day;
                t.dueOn = day + 1;
            }
        } else {
            t.theoryMin += minutes;
            t.theoryMore = false;
        }
        return;
    }
    if (questions > 0)
        answer(t, questions, score);
    if (task.kind == Activity::Questions && !t.memory) {
        t.practiceMin += minutes;
        if (t.practiceMin < practiceGoal(state, task.topic))
            return;
    } else if (task.kind == Activity::Questions) {
        return;  // in review, practice feeds the mastery, not the memory
    }
    if (t.reviewedOn == day)
        return;
    const int final = combinedRating(rating, int(questions), score);
    t.memory = review(t.memory, t.reviewedOn == NoDay ? 0 : day - t.reviewedOn, final);
    t.reviewedOn = day;
    // As in the store: never past half the time left to the exam.
    const int gap = interval(t.memory->stability, state.config.recallPercent);
    t.dueOn = day + examGap(day, state.exam, t.memory->stability, gap);
    if (hardReview(t, day, final, int(questions), score)) {
        t.reinforceMin = ReinforceMin;
        t.dueOn = NoDay;
    }
}

Forecast forecast(State state, Day from, int days) {
    Forecast result;
    for (Day day = from; day < from + days; ++day) {
        bool added;
        refill(state, day, &added);
        QList<int> kept;
        Forecast::DayPlan plan{day, dayKind(state, day), capacity(state, day), buildDay(state, day, {}, &kept), extras(state, day), 0, {}};
        plan.kept = kept;
        for (Kept &one : state.kept)
            if (kept.contains(one.id)) {
                one.memory = review(one.memory, day - one.reviewedOn, 3);
                one.reviewedOn = day;
                one.dueOn = day + interval(one.memory.stability, state.config.recallPercent);
            }
        const int first = state.queue.isEmpty() ? 0 : state.queue.first().cycle;
        for (const Task &task : std::as_const(plan.tasks)) {
            const double questions = task.kind == Activity::Questions ? 14 * task.focuses
                                     : task.kind == Activity::Review  ? 7
                                                                      : 0;
            record(state, day, task, task.focuses * state.config.focusMin, questions,
                   state.topics[task.topic].mastery(), 3);
        }
        if (first && (state.queue.isEmpty() || state.queue.first().cycle != first))
            plan.cycleEnded = first;
        if (plan.extras.questions)
            state.mocks.last = day;
        if (plan.extras.practice)
            state.practice.removeIf([&](Day due) { return due <= day; });
        if (plan.extras.essay)
            state.essays.last = day;
        if (plan.extras.lesson) {
            const Day monday = day - day % 7;
            state.base.done = plan.extras.lesson + (state.base.week == monday ? state.base.done : 0);
            state.base.week = monday;
            --state.base.lessons;
        }
        // A pinned turn that had nothing to do must not stay ahead forever.
        for (Turn &turn : state.queue)
            if (turn.pinnedOn != NoDay && turn.pinnedOn <= day)
                turn.pinnedOn = NoDay;
        result.days << plan;
    }
    result.coverage = coverage(state);
    return result;
}

double coverage(const State &state) {
    double reviewed = 0, total = 0;
    for (const Topic &t : state.topics) {
        total += t.weight;
        if (t.memory)
            reviewed += t.weight;
    }
    return total > 0 ? reviewed / total : 0;
}

} // namespace planner
