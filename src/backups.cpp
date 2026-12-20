#include "backups.h"

#include "database.h"

#include <QDir>
#include <QFile>
#include <QSaveFile>

bool Backups::hasDaily(const QDate &day) const {
    return QFile::exists(m_folder + "/omastudy-" + day.toString(Qt::ISODate) + ".db");
}

void Backups::make(const Database &database, const QString &name) const {
    if (!QDir().mkpath(m_folder))
        throw DatabaseError("can't create " + m_folder);
    const QString final = m_folder + "/" + name, temporary = final + ".tmp";
    QFile::remove(temporary);
    database.copyTo(temporary);
    Database::check(temporary);
    QFile::remove(final);
    if (!QFile::rename(temporary, final))
        throw DatabaseError("can't write " + final);
}

void Backups::makeDaily(const Database &database, const QDate &day) {
    make(database, "omastudy-" + day.toString(Qt::ISODate) + ".db");
    prune("omastudy-*.db", Daily);
}

void Backups::makeSpecial(const Database &database, const QString &reason, qint64 stamp, const QString &keep) {
    make(database, QString("before-%1-%2.db").arg(reason).arg(stamp));
    prune("before-" + reason + "-*.db", Special, keep);
}

void Backups::prune(const QString &pattern, int keep, const QString &spare) const {
    // The names sort by date.
    const QStringList files = QDir(m_folder).entryList({pattern}, QDir::Files, QDir::Name | QDir::Reversed);
    for (int i = keep; i < files.size(); ++i)
        if (files[i] != spare)
            QFile::remove(m_folder + "/" + files[i]);
}

QStringList Backups::list() const { return QDir(m_folder).entryList({"*.db"}, QDir::Files, QDir::Time); }

void Backups::restore(const QString &name, const QString &databasePath) const {
    const QString source = m_folder + "/" + name;
    Database::check(source);
    QFile from(source);
    QSaveFile to(databasePath);
    to.setDirectWriteFallback(false);
    if (!from.open(QIODevice::ReadOnly) || !to.open(QIODevice::WriteOnly))
        throw DatabaseError("can't open the backup");
    while (!from.atEnd())
        if (to.write(from.read(1 << 20)) < 0)
            throw DatabaseError("can't write the database");
    // A log left from the old file would be replayed into the new one.
    QFile::remove(databasePath + "-wal");
    QFile::remove(databasePath + "-shm");
    if (!to.commit())
        throw DatabaseError("can't write the database");
}
