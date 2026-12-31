#pragma once

#include <QObject>
#include <QTimer>
#include <QVariantMap>
#include <functional>
#include <memory>

#include "backups.h"
#include "clock.h"
#include "database.h"
#include "amendment.h"
#include "proposal.h"
#include "rowsmodel.h"
#include "settings.h"
#include "store.h"
#include "studytimer.h"

// The app's state and everything the user can do, for QML. Each change goes
// through perform(): one transaction, one step of undo, then a fresh view.
struct ComparedTopic {
    int id = 0;  // 0: not known yet
    QString name, subject;
    bool studied = false;
};
QVariantMap comparison(const QString &other, const QString &mine, const QList<ComparedTopic> &theirs, const QList<ComparedTopic> &ours);

class Backend : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString failure READ failure NOTIFY changed)  // "", "damaged", "newer" or "failed"
    Q_PROPERTY(bool hasPlan READ hasPlan NOTIFY changed)
    Q_PROPERTY(QVariantMap plan READ plan NOTIFY changed)
    Q_PROPERTY(QVariantMap today READ today NOTIFY changed)
    Q_PROPERTY(QVariantMap cycle READ cycle NOTIFY changed)
    Q_PROPERTY(QVariantMap week READ week NOTIFY changed)
    Q_PROPERTY(QVariantMap syllabus READ syllabus NOTIFY changed)
    Q_PROPERTY(QVariantMap progress READ progress NOTIFY changed)
    Q_PROPERTY(QVariantMap settings READ settings NOTIFY changed)
    Q_PROPERTY(QVariantMap sessionTask READ sessionTask NOTIFY sessionChanged)
    Q_PROPERTY(QVariantMap notice READ notice NOTIFY noticeChanged)
    Q_PROPERTY(bool canUndo READ canUndo NOTIFY changed)
    Q_PROPERTY(bool canRedo READ canRedo NOTIFY changed)
    Q_PROPERTY(RowsModel *todayRows READ todayRows CONSTANT)
    Q_PROPERTY(RowsModel *queueRows READ queueRows CONSTANT)
    Q_PROPERTY(RowsModel *dayRows READ dayRows CONSTANT)
    Q_PROPERTY(RowsModel *trailRows READ trailRows CONSTANT)
    Q_PROPERTY(RowsModel *lessonRows READ lessonRows CONSTANT)
    Q_PROPERTY(bool trailFar READ trailFar WRITE setTrailFar NOTIFY changed)
    Q_PROPERTY(RowsModel *subjectRows READ subjectRows CONSTANT)
    Q_PROPERTY(RowsModel *topicRows READ topicRows CONSTANT)
    Q_PROPERTY(StudyTimer *timer READ timer CONSTANT)
    // Another exam has the focus: {goal, goalName, plan, name, due, ask}.
    Q_PROPERTY(QVariantMap comeback READ comeback NOTIFY changed)

public:
    Backend(const QString &folder, Clock *clock, QObject *parent = nullptr);
    ~Backend() override;

    // Opens the database and the day. Safe to call again after a failure.
    Q_INVOKABLE void open();
    Q_INVOKABLE void refresh();  // rebuilds every text, after a change of language

    QString failure() const { return m_failure; }
    bool hasPlan() const { return m_plan > 0; }
    QVariantMap plan() const { return m_planView; }
    QVariantMap today() const { return m_todayView; }
    QVariantMap cycle() const { return m_cycleView; }
    QVariantMap week() const { return m_weekView; }
    QVariantMap syllabus() const { return m_syllabusView; }
    QVariantMap progress() const { return m_progressView; }
    QVariantMap settings() const { return m_settings.toMap(); }
    QVariantMap sessionTask() const { return m_sessionView; }
    QVariantMap notice() const { return m_notice; }
    bool canUndo() const { return m_db && m_db->canUndo(); }
    bool canRedo() const { return m_db && m_db->canRedo(); }
    RowsModel *todayRows() { return &m_todayRows; }
    RowsModel *queueRows() { return &m_queueRows; }
    RowsModel *dayRows() { return &m_dayRows; }
    RowsModel *trailRows() { return &m_trailRows; }
    RowsModel *lessonRows() { return &m_lessonRows; }
    bool trailFar() const { return m_trailFar; }
    void setTrailFar(bool far);
    RowsModel *subjectRows() { return &m_subjectRows; }
    RowsModel *topicRows() { return &m_topicRows; }
    StudyTimer *timer() { return &m_timer; }
    QVariantMap comeback() const { return m_comeback; }
    Q_INVOKABLE bool setGoal(int plan);
    Q_INVOKABLE bool comeBack();
    Q_INVOKABLE void comeBackLater();
    // What two plans share, and what only one asks: counts and rows to show.
    QList<ComparedTopic> topicsOf(int plan) const;
    Q_INVOKABLE QVariantMap comparePlans(int mine, int other) const;
    const Settings &currentSettings() const { return m_settings; }
    Database *database() { return m_db.get(); }

    // --- the session
    Q_INVOKABLE bool startTask(int task);
    // Whether a review just handed the focus may give way to this task.
    Q_INVOKABLE bool switchable(int task);
    Q_INVOKABLE void space(int task);  // pause, resume, next focus, or start the given task
    Q_INVOKABLE void discardSession();
    Q_INVOKABLE QVariantMap logForm(int task);
    Q_INVOKABLE QVariantMap logFormForTopic(int topic);
    Q_INVOKABLE QVariantMap logFormForExtra(int topic);
    Q_INVOKABLE bool setTopicNote(int topic, const QString &text);
    // Theory again after the topic moved on: 1 to 3 focuses, 0 calls it off.
    Q_INVOKABLE bool askTheory(int topic, int focuses, const QString &why);
    // The plan's topics studied today, for the extra questions.
    Q_INVOKABLE QVariantList studiedToday() const;
    // Right answers of each topic of a subject, the weakest first.
    Q_INVOKABLE QVariantList topicAnswers(int subject) const;
    Q_INVOKABLE QVariantMap logFormForSession(int session);
    // "none", or the rating suggested by the answers: 0 when none is, so the user must choose.
    Q_INVOKABLE QVariantMap ratingFor(const QVariantMap &form) const;
    Q_INVOKABLE bool save(const QVariantMap &form);
    // Points seen of a topic: the user's own words, only to remember what was
    // seen and when. Questions and reviews stay with the topic.
    Q_INVOKABLE QVariantList pointsOf(int topic) const;
    Q_INVOKABLE QVariantMap topicBank(int topic) const;
    Q_INVOKABLE bool setTopicBank(int topic, const QString &link, const QString &errorsLink, int total);
    Q_INVOKABLE bool addPoint(int topic, const QString &name);
    Q_INVOKABLE bool renamePoint(int point, const QString &name);
    Q_INVOKABLE bool removePoint(int point);
    Q_INVOKABLE void setLogging(bool open);  // the form is on screen
    Q_INVOKABLE bool removeSession(int session);

    // --- today
    Q_INVOKABLE bool postpone(int task);
    Q_INVOKABLE bool skip(int task);
    Q_INVOKABLE QVariantList swapOptions(int task) const;
    Q_INVOKABLE bool swap(int task, int turn);
    Q_INVOKABLE bool studyMore();
    Q_INVOKABLE bool replanToday();
    Q_INVOKABLE QVariantMap dayHours(const QString &date) const;
    Q_INVOKABLE bool setDayMinutes(const QString &date, int minutes);  // -1 goes back to the routine
    Q_INVOKABLE QVariantMap taskDetail(int task, int turn) const;

    // --- the queue
    Q_INVOKABLE bool pin(int turn, int shift);  // 0 pins on the foreseen day, or lets go
    Q_INVOKABLE bool unpinTask(int task);

    Q_INVOKABLE void openTrailDay(const QString &date);  // one at a time; empty closes it

    // --- mock exams
    Q_INVOKABLE QVariantMap mockForm(int task) const;  // 0: one out of the plan
    Q_INVOKABLE QVariantList mockSubjectsAll() const;
    Q_INVOKABLE QString mockScore(const QVariantList &results) const;
    Q_INVOKABLE bool saveMock(const QVariantMap &form);
    Q_INVOKABLE bool removeMock(int mock);

    // An essay was written: its task, today's or none, is done.
    bool logEssay(int essay, int task, int minutes);
    QDate studyDay() const { return openDate(); }
    Clock *clock() const { return m_clock; }
    int planId() const { return m_plan; }
    const Store::Loaded &loaded() const { return m_loaded; }

    // --- foundation lessons
    Q_INVOKABLE QVariantList lessonSets() const;  // ready made ones not in use
    Q_INVOKABLE bool addLessonSet(const QString &code);
    Q_INVOKABLE bool addTrack(const QString &name);
    Q_INVOKABLE bool editTrack(int track, const QString &name, bool enabled);
    Q_INVOKABLE bool addLesson(int track, const QString &name, const QString &url);
    Q_INVOKABLE bool editLesson(int topic, const QString &name, const QString &url, bool done);
    Q_INVOKABLE bool removeLesson(const QVariantMap &row);
    Q_INVOKABLE bool moveLesson(int topic, int by);
    // The order of learning within the subject on show: one topic up or down,
    // or whole lists at once.
    Q_INVOKABLE bool moveTopic(int topic, int by);
    bool orderTopics(const QList<QList<int>> &lists);
    QList<int> topicOrder(int planSubject) const;  // as shown and learned

    // --- plans
    Q_INVOKABLE QVariantList plans() const;
    Q_INVOKABLE int createPlan(const QString &name, int options, const QString &start, const QString &exam, bool noticeOut = false);
    // What was read in a syllabus and checked by the user. Values as in
    // createPlan: name, options, start and exam.
    // Applies the changes that are on; what leaves keeps its history.
    bool amendPlan(const Amendment &amendment, int plan, int document, int import);
    bool importPlan(const Proposal &proposal, const QJsonObject &overview, const QVariantMap &values, int document, int import);
    Q_INVOKABLE bool updatePlan(const QVariantMap &values);
    Q_INVOKABLE void setBoard(const QString &board);  // of the plan at hand; empty for none
    Q_INVOKABLE bool activatePlan(int plan);
    Q_INVOKABLE bool archivePlan(int plan, bool archived);
    Q_INVOKABLE bool removePlan(int plan);
    Q_INVOKABLE QVariantMap foresee(const QString &start, const QString &exam, bool fresh = false) const;

    // --- the syllabus
    Q_INVOKABLE void selectSubject(int planSubject);
    Q_INVOKABLE bool addSubject(const QString &name);
    Q_INVOKABLE QVariantMap conflict(int planSubject, const QString &name) const;
    Q_INVOKABLE bool addItem(int planSubject, const QString &name, const QString &size, bool link);
    Q_INVOKABLE bool editSubject(int planSubject, const QString &name, int questions);
    Q_INVOKABLE bool editTopic(int topic, const QString &name, const QString &size, const QVariantList &requires_);
    Q_INVOKABLE bool removeSubject(int planSubject);
    Q_INVOKABLE bool removeTopic(int topic);
    Q_INVOKABLE bool changeSubjectLevel(int planSubject, int by);
    Q_INVOKABLE bool changeTopicLevel(int topic, int by);
    Q_INVOKABLE bool inheritLevel(int topic);
    Q_INVOKABLE QVariantMap settingLimits(const QString &key) const { return Settings::limits(key); }
    Q_INVOKABLE void resetPlanning();
    Q_INVOKABLE QVariantMap pastePreview(const QString &text) const;
    // A subject outside the last notice: a bet ("bet") or only likely
    // ("high", "medium", "low"). The preview says what would be added.
    Q_INVOKABLE QVariantMap guessPreview(const QString &name, const QString &text) const;
    Q_INVOKABLE bool addGuess(const QString &name, const QString &text, const QString &kind, int level, const QStringList &linked = {});
    // Another kind for one, or none: then it is a subject as any other.
    Q_INVOKABLE bool setGuess(int planSubject, const QString &kind);
    // The kind of a subject of the plan by its name, "" when in the notice.
    Q_INVOKABLE QString outsideOf(const QString &subject) const;
    // Whether the topic already had its review on that day (ISO).
    Q_INVOKABLE bool reviewedOn(int topic, const QString &date) const;
    Q_INVOKABLE bool paste(const QString &text, const QStringList &linked);
    Q_INVOKABLE QVariantMap topicView(int topic) const;
    // Every logging of questions of a topic, newest first, each with the
    // running totals up to it: to tell what a question bank's notebook added.
    Q_INVOKABLE QVariantMap topicQuestionHistory(int topic) const;
    Q_INVOKABLE QVariantList otherTopics(int topic) const;
    Q_INVOKABLE QVariantMap activityOn(const QString &date) const;

    // --- settings and data
    Q_INVOKABLE bool set(const QString &key, const QVariant &value);
    // A preset of the planning values (long, balanced, close, custom); close
    // takes months, 1 to 36, to see all of the plan in. The queue and the rest
    // of today follow at once.
    Q_INVOKABLE bool setProfile(const QString &name, int months = 0);
    static constexpr int MinHorizonMonths = 1, MaxHorizonMonths = 36;
    // Pages that configure things: their changes become one step of undo, and
    // the queue is rebuilt once, on the way out (A18).
    Q_INVOKABLE void setVisiting(bool visiting);
    Q_INVOKABLE QVariantList backups() const;
    Q_INVOKABLE bool restoreBackup(const QString &name);
    Q_INVOKABLE void undo();
    Q_INVOKABLE void redo();
    Q_INVOKABLE void dismissNotice();
    Q_INVOKABLE void dismissNoticeCard();
    // Achievements earned since the window last asked, now counted as seen.
    // The first time, all there are count as seen, so none of the past shows.
    Q_INVOKABLE QVariantList newAchievements();
    Q_INVOKABLE QVariant state(const QString &key) const;  // small things the window remembers
    Q_INVOKABLE void setState(const QString &key, const QVariant &value);
    Q_INVOKABLE void shutdown();  // pauses and saves

    // Small conversions the forms need.
    Q_INVOKABLE QString durationText(int minutes) const { return duration(minutes); }
    Q_INVOKABLE QString focusText(int minutes) const;     // "about 8 focuses (3h20)"
    Q_INVOKABLE int focusesIn(int minutes) const { return planner::focuses(m_settings.study, minutes); }
    Q_INVOKABLE QString dateText(const QString &iso) const;
    Q_INVOKABLE QString parseDate(const QString &text) const;  // ISO, or empty
    Q_INVOKABLE QString dateHint() const;
    Q_INVOKABLE QString dayName(int weekday) const;  // 0 is Monday

    QString reminderTitle() const;
    QString reminderText() const;  // empty when there is nothing to say
    void dayMayHaveTurned();

signals:
    void changed();
    void sessionChanged();
    void noticeChanged();
    void toast(const QString &text, bool undoable);
    void notify(const QString &title, const QString &body, bool sound);
    void settingsSaved();
    void restored();  // another database is in place

private:
    friend class Shelf;
    bool perform(const QString &label, const std::function<void()> &change, const QString &message = {});
    int pointFor(int topic, const QString &name, const QString &date);  // found or made; 0 for a blank name
    bool performThenRestart(const QString &why, const QString &label, const std::function<void()> &change, const QString &message = {});
    void switchTo(int plan);
    Row goalRow() const;
    void settleGoal();
    void addKept(const QList<int> &topics, int &position);
    void buildComeback();
    int optionsFor(int topic) const;
    QVariantMap m_comeback;
    void openDay();
    void closeDays(const QDate &last);
    void needRestart(const QString &reason);
    void examKnown(int plan);
    void noticeSettled();
    void restartIfNeeded();
    void reload();
    void loadState();
    void buildToday();
    void buildCycle();
    void buildTrail();
    void buildWeek();
    void buildLessons();
    void buildSyllabus();
    void buildTopicRows();
    void buildProgress();
    void buildSession();
    void setNotice(const QString &code, const QString &text, const QString &action = {});
    void saveSession();
    void endSession(bool log);
    void applyRhythm();

    planner::State afterToday() const;
    planner::Used usedToday(const planner::State &ahead) const;
    QSet<int> turnsInUse() const;
    int addTask(const planner::Task &task, planner::Day day, int position, const planner::State &state);
    void fillToday();
    void addExtras(int &position);  // the mock exam and the lesson of the day
    QVariantMap nextLesson() const;
    void rebuildMock(int mock);
    bool updateWeights(const QVariantList &subjects);
    void updateEssays(const QVariantList &essays);
    bool insertLesson(int track, const QString &name, const QString &url);
    void dropOrphans();
    int nextTurnOf(int subject) const;
    void consumeTurn(int turn, int focuses, bool skipped);
    void giveBackTurn(int turn, int focuses);
    void toFront(int turn);
    int topicFor(int planSubject, const QString &name, const QString &size, bool link);
    int addItemRow(int planSubject, int topic, const QString &text);
    int subjectFor(const QString &name);
    int addPlanSubject(const QString &name);
    QVariantMap formFor(int topic, const QString &kind) const;

    // The day on screen. It may lag the clock while a focus crosses 04:00.
    QDate openDate() const { return m_openedOn.isValid() ? m_openedOn : m_clock->today(); }
    bool moreToday() const;
public:
    bool subjectIsWeak(int subject) const;  // as the planner sees it, for tests
private:
    planner::Day todayNumber() const { return planner::Day(openDate().toJulianDay()); }
    QString reason(const QString &code, const QVariantMap &args) const;
    QString kindName(const QString &kind) const;
    QString statusName(const planner::Topic &topic) const;
    QString duration(int minutes) const;
    QString counted() const { return m_settings.study.baseCounts ? "1" : "kind <> 'lesson'"; }  // of sessions and tasks, for the totals
    QString shortDay(planner::Day day) const;
    QString longDay(const QDate &date) const;
    QString subjectName(int index) const { return m_loaded.subjects.value(index).name; }

    QString m_folder;
    Clock *m_clock;
    std::unique_ptr<Database> m_db;
    std::unique_ptr<Store> m_store;
    Backups m_backups;
    StudyTimer m_timer;
    Settings m_settings;
    Store::Loaded m_loaded;
    planner::Forecast m_forecast;
    planner::Fit m_fit;

    int m_plan = 0;
    int m_selectedSubject = 0;
    bool m_visiting = false;
    bool m_logging = false;
    int m_addedShown = 0;
    int m_visitDepth = 0;
    QString m_restartReason;
    planner::Day m_trailDay = planner::NoDay;
    bool m_trailFar = false;
    QString m_failure;
    QDate m_openedOn;
    QVariantMap m_planView, m_todayView, m_cycleView, m_weekView, m_syllabusView, m_progressView, m_sessionView, m_notice;
    RowsModel m_todayRows, m_queueRows, m_dayRows, m_trailRows, m_lessonRows, m_subjectRows, m_topicRows;
    QTimer m_turn, m_autosave;
};
