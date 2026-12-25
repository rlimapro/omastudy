#pragma once

#include <QSqlDatabase>
#include <QString>
#include <QStringList>
#include <QVariantMap>
#include <stdexcept>

using Row = QVariantMap;
using Rows = QList<QVariantMap>;

struct DatabaseError : std::runtime_error {
    enum Kind { Failed, Damaged, Newer };
    explicit DatabaseError(const QString &message, Kind kind = Failed)
        : std::runtime_error(message.toStdString()), kind(kind) {}
    Kind kind;
};

// One SQLite connection: migrations, transactions, and an undo history kept by
// temporary triggers that write the inverse of every change (A15).
class Database {
public:
    static constexpr int Version = 13;
    static constexpr int ApplicationId = 1330467668;  // "OMST"
    static constexpr int UndoLevels = 50;

    explicit Database(const QString &path);
    ~Database();
    Database(const Database &) = delete;
    Database &operator=(const Database &) = delete;

    void open();  // throws DatabaseError
    void close();
    bool isOpen() const { return m_db.isOpen(); }
    QString path() const { return m_path; }

    // Every failure throws, so a change is whole or it isn't there.
    Rows rows(const QString &sql, const QVariantList &values = {}) const;
    Row row(const QString &sql, const QVariantList &values = {}) const;
    QVariant value(const QString &sql, const QVariantList &values = {}) const;
    int insert(const QString &table, const Row &values);
    void update(const QString &table, int id, const Row &values);
    void run(const QString &sql, const QVariantList &values = {}) const;

    void begin();
    void commit();
    void rollback();

    // Changes between these two form one step back. Nothing written means no step.
    void beginGroup(const QString &label);
    void endGroup();
    void dropGroup();
    int undoDepth() const { return m_undo.size(); }
    // Turns every step since depth into one.
    void mergeFrom(int depth, const QString &label);
    bool canUndo() const { return !m_undo.isEmpty(); }
    bool canRedo() const { return !m_redo.isEmpty(); }
    QString undoLabel() const { return m_undo.isEmpty() ? QString() : m_undo.last().label; }
    void undo();
    void redo();
    void clearHistory();

    // What a backup must be before it is trusted: ours, whole, and not newer.
    static void check(const QString &path);
    void copyTo(const QString &path) const;  // a consistent copy; path must not exist

private:
    struct Group {
        int id;
        QString label;
    };
    void migrate();
    void installUndo();
    void setGroup(int group) const;
    void replay(const Group &from, int into);

    QString m_path;
    QString m_connection;
    QSqlDatabase m_db;
    QList<Group> m_undo, m_redo;
    int m_nextGroup = 1;
    Group m_open{0, {}};
};
