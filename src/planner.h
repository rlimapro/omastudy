#pragma once

#include <QHash>
#include <QList>
#include <QSet>
#include <QString>
#include <optional>

// The study cycle, as pure functions: no clock, no database, no randomness.
// Days are Julian day numbers, so weekday = day % 7 with 0 = Monday. The rule
// behind each step is in docs/omastudy-painel/trilha.md, cited here as T1, T2...
namespace planner {

using Day = int;
constexpr Day NoDay = 0;

enum class DayKind { Normal, Mock, Light, Off };
enum class Phase { Normal, Final, Last, Eve, Over };
enum class Activity { None, Theory, Questions, Review };
enum class Depth { Complete, Essential, Out };
enum class Band { Low, Middle, High };
enum class Status { New, Studying, Reviewing, Mastered };

struct Config {
    int focusMin = 25, breakMin = 5, longBreakMin = 15, longEvery = 4;
    int weekMinutes[7] = {270, 270, 270, 270, 270, 300, 120};
    DayKind weekKind[7] = {DayKind::Normal, DayKind::Normal, DayKind::Normal, DayKind::Normal,
                           DayKind::Normal, DayKind::Mock, DayKind::Light};
    int finalDays = 21;
    // Off only to compare with the simulation, which left such days short.
    bool fillShortDays = true;
    // Estimates that only use can settle, so they are the user's to adjust.
    int subjectsPerDay = 4, weakFocuses = 2;     // T29
    int reviewPercent = 40;                      // most of a day that reviews take
    int hardTheoryMin = 100, practiceMin = 50;   // T8, T9, for a topic of normal size
    int recallPercent = 90;                      // T22
    int baseMinutes = 180;                       // of foundation lessons a week (T40)
    bool baseCounts = false;                     // within the hours of the day, or on top of them
};

// FSRS-6 with the default parameters (T21, T22).
struct Memory {
    double stability = 0, difficulty = 0;
};
double retrievability(double days, double stability);
Memory review(std::optional<Memory> before, int days, int rating);
int interval(double stability, int recallPercent = 90);
constexpr int FailLimit = 6;
// The next review after one on day on: never past half the time left to the
// exam, unless the topic will still be recalled on the exam day.
int examGap(Day on, Day exam, double stability, int gap);
struct State;
int finalStretch(const State &state);

double netScore(int correct, int wrong, int blank, int options);  // T14
int ratingFromScore(double score);                                // T23
int combinedRating(int own, int questions, double score);         // T24
Band band(double mastery);                                        // T10
double startingMastery(int level);                                // T13

struct Topic;
// Counts a rated review into the topic's hard streak: "forgot" adds 2, "hard"
// 1 unless the score rose since the last review. True when the topic goes
// back to theory, at most once in two weeks.
bool hardReview(Topic &t, Day day, int rating, int questions, double score);

struct Topic {
    int id = 0;
    int subject = 0;  // index into State::subjects
    int order = 0;
    int learn = 0;  // its place among those of the subject; 0: none was given
    double weight = 0;
    double a = 0, n = 15;
    int realQuestions = 0;
    int theoryGoal = 0, practiceGoal = 0;  // minutes
    int theoryMin = 0, practiceMin = 0;
    bool theoryDone = false;  // the user's word, whatever the minutes
    bool theoryMore = false;  // past its goal, and the user said it isn't over
    std::optional<Memory> memory;
    Day reviewedOn = NoDay, dueOn = NoDay, contactOn = NoDay;
    // Hard reviews in a row, in points: a "forgot" weighs 2, a "hard" 1; at
    // FailLimit the topic goes back to theory (reinforcement).
    int failStreak = 0, reinforceMin = 0;
    Day reinforcedOn = NoDay;  // when its last reinforcement ended
    double lastScore = -1;     // the net score of its last rated review
    QList<double> recent;      // the last three of those scores
    double reuse = 1;
    bool blockedOutside = false;
    QList<int> requires_;  // indexes into State::topics

    double mastery() const { return a / n; }
    double need() const;
};

struct Subject {
    int id = 0;
    int level = 0;
    QList<int> topics;
    // Outside the last notice and only likely to come: one turn a cycle at
    // most, never boosted as weak (a bet is planned as any other subject).
    bool probable = false;
};

struct Turn {
    int id = 0;  // the row in cycle_turns; negative while only foreseen
    int subject = 0;
    int focuses = 0;
    int cycle = 0;
    Day pinnedOn = NoDay;
};

// Mock exams, on the days kept for them (T42 to T44).
struct Mocks {
    bool on = false;
    int questions = 60;         // in the whole exam
    double minutesEach = 1.75;
    int every = 14;             // days; 7 once the notice is out
    Day last = NoDay;           // taken, or foreseen
};

// Foundation lessons, which run beside the cycle.
struct Foundation {
    int lessons = 0;            // not finished yet
    int weekly = 0, done = 0;   // focuses, and those of the week that starts on `week`
    Day week = NoDay;
};

// Essays, when the exam has any (T58).
struct EssayDays {
    bool on = false;
    int focuses = 3;
    Day last = NoDay;
};

// A topic of the final goal while another exam has the focus: it isn't
// studied, only kept from being forgotten, where the day has room.
struct Kept {
    int id = 0;  // of the topic itself
    Memory memory;
    Day reviewedOn = NoDay, dueOn = NoDay;
};

struct State {
    Config config;
    QList<Subject> subjects;
    QList<Topic> topics;
    QList<Turn> queue;
    QHash<int, Depth> depth;  // by topic index; missing means complete
    QHash<Day, int> dayMinutes;
    Day start = NoDay, exam = NoDay;
    Day examKnown = NoDay;  // when the exam date came to be known (the notice); NoDay: from the start
    // A date the user wants all of it seen by, with no exam date yet: it only
    // sizes the depth (fit), never the exam's own features.
    Day horizon = NoDay;
    Phase lastPhase = Phase::Normal;
    int cycle = 0;
    int nextTurnId = -1;
    Mocks mocks;
    Foundation base;
    EssayDays essays;
    QList<Kept> kept;
    QList<Day> practice;  // when each card and question of the notebook falls due (T57)
};

struct Task {
    Activity kind = Activity::None;
    int topic = -1;
    int focuses = 0;  // 0 for a review, which shares the block's focuses
    int turn = 0;
    bool pinned = false;
    bool weak = false;
};

// What already happened in a day being planned again.
struct Used {
    int focuses = 0;
    int reviews = 0;
    QHash<int, int> subjects;
    QSet<int> topics;
    QSet<int> turns;
    QSet<int> kept;  // by topic id
    bool mock = false, lesson = false, essay = false, practice = false;  // had their chance today
};

// What a day holds besides topics, in focuses.
struct Extras {
    int questions = 0;  // of the mock exam
    bool full = false;
    int mock = 0, fix = 0, lesson = 0, essay = 0, practice = 0;
    int total() const { return mock + fix + lesson + essay + practice; }
};

struct Forecast {
    struct DayPlan {
        Day day;
        DayKind kind;
        int capacity;
        QList<Task> tasks;
        Extras extras;
        int cycleEnded = 0;
        QList<int> kept = {};
    };
    QList<DayPlan> days;
    double coverage = 0;  // at the end, if everything foreseen is done
};

struct Fit {
    int capacity = 0, needed = 0;
    int complete = 0, essential = 0, out = 0;
    int short_ = 0;          // focuses still missing with everything essential (horizon only)
    bool provisional = false; // sized for the horizon, not an exam
    QHash<int, Depth> depth;
};
// The day new topics should be done by: before the final stretch of a known
// exam, or a margin before the horizon; NoDay when there is neither.
Day fitEnd(const State &state, Day day, bool *provisional = nullptr);

int focuses(const Config &config, int minutes);      // T1
int rounded(const Config &config, int minutes);      // minutes to whole focuses, at least one
int clockMinutes(const Config &config, int focuses); // the other way round, breaks included
int normalSession(const Config &config);             // T3
// A review's own time on the clock: its share of a focus.
int reviewMinutes(const Config &config);
int reviewsPerFocus(const Config &config);
int capacity(const State &state, Day day);
DayKind dayKind(const State &state, Day day);
Phase phase(const State &state, Day day);            // T31
Status status(const Topic &topic);                   // T7
void setGoals(Topic &topic, int level, const QString &size, const Config &config = {});  // T8, T9
double subjectMastery(const State &state, int subject);
bool isWeak(const State &state, int subject);
bool isFree(const State &state, const Topic &topic); // T41
Fit fit(const State &state, Day day);                // T52
QList<Turn> newCycle(State &state, Day day);         // T50; appends to the queue and returns the new turns
// Rebuilt within a lap: a whole cycle by the new priorities, less what each
// subject (by index) already had of this lap, never below none.
QList<Turn> newCycle(State &state, Day day, const QHash<int, int> &had);
// Drops turns with nothing to study and starts a cycle when the queue runs
// low. Returns the dropped turn ids; added is true when a cycle began.
QList<int> refill(State &state, Day day, bool *added);
Task activity(const State &state, Day day, int subject, const QSet<int> &used, Phase phase);
Extras extras(const State &state, Day day, const Used &used = {});
int mockSize(const State &state, bool full);  // T42, before it is cut to fit a day
// The reviews of the final goal, by topic id, go to `kept`.
QList<Task> buildDay(const State &state, Day day, const Used &used = {}, QList<int> *kept = nullptr);
Task nextTask(const State &state, Day day, const Used &used);  // "Study more"
int reviewFocuses(const Config &config, int reviews);
void consume(State &state, int turn, int focuses);
void answer(Topic &topic, double questions, double score);
void record(State &state, Day day, const Task &task, int minutes, double questions, double score, int rating);
Forecast forecast(State state, Day from, int days);
double coverage(const State &state);                 // share of the weight under review

} // namespace planner
