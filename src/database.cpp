#include "database.h"

#include <QFile>
#include <QRegularExpression>
#include <QSqlError>
#include <QSqlQuery>
#include <QSqlRecord>
#include <QUuid>

namespace {

// Files, running state and AI results stay out of undo (A16).
const QStringList &untracked() {
    static const QStringList tables{"documents", "active_session", "study_days", "app_state", "agent_jobs", "material_files", "material_sections", "material_folders", "material_checks", "material_terms"};
    return tables;
}

[[noreturn]] void fail(const QSqlError &error, const QString &sql) {
    // SQLITE_CORRUPT and SQLITE_NOTADB
    const bool damaged = error.nativeErrorCode() == "11" || error.nativeErrorCode() == "26";
    throw DatabaseError(error.text() + " — " + sql.left(200), damaged ? DatabaseError::Damaged : DatabaseError::Failed);
}

void exec(QSqlQuery &query, const QString &sql, const QVariantList &values) {
    if (!query.prepare(sql))
        fail(query.lastError(), sql);
    for (const QVariant &value : values)
        query.addBindValue(value);
    if (!query.exec())
        fail(query.lastError(), sql);
}

// QSQLITE runs one statement per exec.
QStringList statements(QString sql) {
    static const QRegularExpression comment("--[^\n]*");
    sql.remove(comment);
    QStringList found;
    for (const QString &statement : sql.split(';'))
        if (!statement.trimmed().isEmpty())
            found << statement.trimmed();
    return found;
}

} // namespace

Database::Database(const QString &path)
    : m_path(path), m_connection("omastudy-" + QUuid::createUuid().toString(QUuid::WithoutBraces)) {}

Database::~Database() { close(); }

void Database::open() {
    m_db = QSqlDatabase::addDatabase("QSQLITE", m_connection);
    m_db.setDatabaseName(m_path);
    m_db.setConnectOptions("QSQLITE_BUSY_TIMEOUT=5000");
    if (!m_db.open())
        fail(m_db.lastError(), "open");
    run("PRAGMA foreign_keys = ON");
    const int version = value("PRAGMA user_version").toInt();
    if (version > Version)
        throw DatabaseError("newer database", DatabaseError::Newer);
    if (version > 0 && value("PRAGMA application_id").toInt() != ApplicationId)
        throw DatabaseError("another application's database", DatabaseError::Damaged);
    if (version > 0 && value("PRAGMA quick_check").toString() != "ok")
        throw DatabaseError("damaged database", DatabaseError::Damaged);
    value("PRAGMA journal_mode = WAL");
    run("PRAGMA synchronous = FULL");
    migrate();
    installUndo();
}

void Database::close() {
    if (!m_db.isValid())
        return;
    m_db.close();
    m_db = {};
    QSqlDatabase::removeDatabase(m_connection);
    m_undo.clear();
    m_redo.clear();
}

void Database::migrate() {
    const int found = value("PRAGMA user_version").toInt();
    for (int version = found + 1; version <= Version; ++version) {
        if (found > 0 && version == found + 1) {  // a new file has nothing to keep
            const QString copy = m_path + QString(".before-%1").arg(version);
            QFile::remove(copy);
            copyTo(copy);
        }
        QFile file(QString(":/schema/%1.sql").arg(version));
        if (!file.open(QIODevice::ReadOnly))
            throw DatabaseError("missing schema");
        begin();
        try {
            for (const QString &statement : statements(QString::fromUtf8(file.readAll())))
                run(statement);
            run(QString("PRAGMA application_id = %1").arg(ApplicationId));
            run(QString("PRAGMA user_version = %1").arg(version));
            commit();
        } catch (...) {
            rollback();
            throw;
        }
    }
}

Rows Database::rows(const QString &sql, const QVariantList &values) const {
    QSqlQuery query(m_db);
    query.setForwardOnly(true);
    exec(query, sql, values);
    Rows found;
    const QSqlRecord record = query.record();
    while (query.next()) {
        Row row;
        for (int i = 0; i < record.count(); ++i)
            row.insert(record.fieldName(i), query.value(i));
        found << row;
    }
    return found;
}

Row Database::row(const QString &sql, const QVariantList &values) const {
    const Rows found = rows(sql, values);
    return found.isEmpty() ? Row() : found.first();
}

QVariant Database::value(const QString &sql, const QVariantList &values) const {
    QSqlQuery query(m_db);
    exec(query, sql, values);
    return query.next() ? query.value(0) : QVariant();
}

int Database::insert(const QString &table, const Row &values) {
    QStringList marks;
    for (int i = 0; i < values.size(); ++i)
        marks << "?";
    QSqlQuery query(m_db);
    exec(query, QString("INSERT INTO %1(%2) VALUES(%3)").arg(table, QStringList(values.keys()).join(','), marks.join(',')),
         values.values());
    return query.lastInsertId().toInt();
}

void Database::update(const QString &table, int id, const Row &values) {
    QStringList sets;
    for (const QString &key : values.keys())
        sets << key + " = ?";
    run(QString("UPDATE %1 SET %2 WHERE rowid = ?").arg(table, sets.join(", ")), values.values() << id);
}

void Database::run(const QString &sql, const QVariantList &values) const {
    QSqlQuery query(m_db);
    exec(query, sql, values);
}

void Database::begin() { run("BEGIN IMMEDIATE"); }
void Database::commit() { run("COMMIT"); }
void Database::rollback() {
    QSqlQuery query(m_db);
    query.exec("ROLLBACK");
}

void Database::installUndo() {
    run("CREATE TEMP TABLE undo_log(seq INTEGER PRIMARY KEY AUTOINCREMENT, grp INTEGER NOT NULL, sql TEXT NOT NULL)");
    run("CREATE TEMP TABLE undo_state(id INTEGER PRIMARY KEY CHECK (id = 1), grp INTEGER NOT NULL)");
    run("INSERT INTO undo_state VALUES(1, 0)");
    for (const Row &table : rows("SELECT name FROM main.sqlite_master WHERE type = 'table' AND name NOT LIKE 'sqlite_%'")) {
        const QString name = table["name"].toString();
        if (untracked().contains(name))
            continue;
        QStringList columns, inserts, sets;
        for (const Row &info : rows(QString("PRAGMA main.table_info(%1)").arg(name))) {
            const QString column = info["name"].toString();
            columns << column;
            inserts << "quote(old." + column + ")";
            sets << QString("'%1=' || quote(old.%1)").arg(column);
        }
        auto trigger = [&](const QString &event, const QString &inverse) {
            run(QString("CREATE TEMP TRIGGER undo_%1_%2 AFTER %1 ON main.%2 BEGIN "
                        "INSERT INTO undo_log(grp, sql) SELECT grp, %3 FROM undo_state WHERE grp > 0; END")
                    .arg(event, name, inverse));
        };
        trigger("INSERT", QString("'DELETE FROM main.%1 WHERE rowid=' || new.rowid").arg(name));
        trigger("UPDATE", QString("'UPDATE main.%1 SET ' || %2 || ' WHERE rowid=' || old.rowid")
                              .arg(name, sets.join(" || ',' || ")));
        trigger("DELETE", QString("'INSERT INTO main.%1(rowid,%2) VALUES(' || old.rowid || ',' || %3 || ')'")
                              .arg(name, columns.join(','), inserts.join(" || ',' || ")));
    }
}

void Database::setGroup(int group) const { run("UPDATE undo_state SET grp = ?", {group}); }

void Database::beginGroup(const QString &label) {
    m_open = {m_nextGroup++, label};
    setGroup(m_open.id);
}

void Database::endGroup() {
    setGroup(0);
    if (value("SELECT 1 FROM undo_log WHERE grp = ? LIMIT 1", {m_open.id}).isNull())
        return;
    for (const Group &group : std::as_const(m_redo))
        run("DELETE FROM undo_log WHERE grp = ?", {group.id});
    m_redo.clear();
    m_undo << m_open;
    while (m_undo.size() > UndoLevels)
        run("DELETE FROM undo_log WHERE grp = ?", {m_undo.takeFirst().id});
}

// After a rollback, which took the log and the state row back with it.
void Database::dropGroup() { setGroup(0); }

void Database::mergeFrom(int depth, const QString &label) {
    if (m_undo.size() - depth < 1)
        return;
    const int target = m_undo[depth].id;
    for (int i = depth + 1; i < m_undo.size(); ++i)
        run("UPDATE undo_log SET grp = ? WHERE grp = ?", {target, m_undo[i].id});
    m_undo.resize(depth + 1);
    m_undo.last().label = label;
}

void Database::replay(const Group &from, int into) {
    const Rows log = rows("SELECT sql FROM undo_log WHERE grp = ? ORDER BY seq DESC", {from.id});
    begin();
    try {
        run("PRAGMA defer_foreign_keys = ON");
        setGroup(into);
        for (const Row &entry : log)
            run(entry["sql"].toString());
        setGroup(0);
        run("DELETE FROM undo_log WHERE grp = ?", {from.id});
        commit();
    } catch (...) {
        rollback();
        throw;
    }
}

void Database::undo() {
    if (m_undo.isEmpty())
        return;
    const Group group = m_undo.last(), back{m_nextGroup++, group.label};
    replay(group, back.id);
    m_undo.removeLast();
    m_redo << back;
}

void Database::redo() {
    if (m_redo.isEmpty())
        return;
    const Group group = m_redo.last(), back{m_nextGroup++, group.label};
    replay(group, back.id);
    m_redo.removeLast();
    m_undo << back;
}

void Database::clearHistory() {
    run("DELETE FROM undo_log");
    m_undo.clear();
    m_redo.clear();
}

void Database::check(const QString &path) {
    if (!QFile::exists(path))
        throw DatabaseError("missing file");
    const QString name = "check-" + QUuid::createUuid().toString(QUuid::WithoutBraces);
    QString problem;
    DatabaseError::Kind kind = DatabaseError::Damaged;
    {
        QSqlDatabase db = QSqlDatabase::addDatabase("QSQLITE", name);
        db.setDatabaseName(path);
        db.setConnectOptions("QSQLITE_OPEN_READONLY");
        auto ask = [&](const QString &sql) {
            QSqlQuery query(db);
            return query.exec(sql) && query.next() ? query.value(0) : QVariant();
        };
        if (!db.open() || ask("PRAGMA application_id").toInt() != ApplicationId)
            problem = "not an Omastudy database";
        else if (ask("PRAGMA user_version").toInt() > Version) {
            problem = "newer database";
            kind = DatabaseError::Newer;
        } else if (ask("PRAGMA quick_check").toString() != "ok" || !ask("PRAGMA foreign_key_check").isNull())
            problem = "damaged database";
        db.close();
    }
    QSqlDatabase::removeDatabase(name);
    if (!problem.isEmpty())
        throw DatabaseError(problem, kind);
}

void Database::copyTo(const QString &path) const { run("VACUUM INTO ?", {path}); }
