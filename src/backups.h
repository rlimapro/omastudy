#pragma once

#include <QDate>
#include <QString>
#include <QStringList>

class Database;

// Daily copies of the database, and putting one back (A12, A14).
class Backups {
public:
    static constexpr int Daily = 14, Special = 3;

    explicit Backups(const QString &folder) : m_folder(folder) {}

    QString folder() const { return m_folder; }
    bool hasDaily(const QDate &day) const;
    void makeDaily(const Database &database, const QDate &day);
    void makeSpecial(const Database &database, const QString &reason, qint64 stamp, const QString &keep = {});
    QStringList list() const;  // newest first, file names
    // Replaces the database file with the named copy. The database must be closed.
    void restore(const QString &name, const QString &databasePath) const;

private:
    void make(const Database &database, const QString &name) const;
    void prune(const QString &pattern, int keep, const QString &spare = {}) const;
    QString m_folder;
};
