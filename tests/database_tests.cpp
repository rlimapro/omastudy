#include <QSqlQuery>
#include <QTemporaryDir>
#include <QtTest>

#include "backups.h"
#include "database.h"

namespace {

// Every row of every table, to compare a database before and after.
QByteArray dump(const Database &db) {
    QByteArray out;
    for (const Row &table : db.rows("SELECT name FROM main.sqlite_master WHERE type='table' ORDER BY name")) {
        const QString name = table["name"].toString();
        if (name.startsWith("sqlite_"))
            continue;
        out += name.toUtf8() + '\n';
        for (const Row &row : db.rows("SELECT rowid AS rid, * FROM main." + name + " ORDER BY rowid")) {
            for (auto it = row.begin(); it != row.end(); ++it)
                out += it.key().toUtf8() + '=' + it.value().toString().toUtf8() + '|';
            out += '\n';
        }
    }
    return out;
}

int addPlan(Database &db, const QString &name) {
    return db.insert("plans", {{"name", name}, {"start_on", "2026-12-21"}, {"created_at", 1}});
}

int addSubject(Database &db, const QString &name) {
    return db.insert("subjects", {{"name", name}, {"name_key", name.toLower()}});
}

} // namespace

class DatabaseTests : public QObject {
    Q_OBJECT

private slots:
    void createsAndReopens() {
        QTemporaryDir dir;
        {
            Database db(dir.filePath("a.db"));
            db.open();
            addPlan(db, "BACEN");
        }
        Database db(dir.filePath("a.db"));
        db.open();
        QCOMPARE(db.value("SELECT name FROM plans").toString(), QString("BACEN"));
        QCOMPARE(db.value("PRAGMA user_version").toInt(), Database::Version);
    }

    // A file from the first version keeps its data, and a copy is left beside it.
    void bringsAnOldFileUpToDate() {
        QTemporaryDir dir;
        const QString path = dir.filePath("a.db");
        {
            Database db(path);
            db.open();
            addPlan(db, "BACEN");
        }
        {
            QSqlDatabase raw = QSqlDatabase::addDatabase("QSQLITE", "raw");
            raw.setDatabaseName(path);
            QVERIFY(raw.open());
            QSqlQuery query(raw);
            for (const char *table : {"session_points", "topic_points", "mistake_attempts", "mistakes", "flashcards", "summaries", "topic_files", "shelf_files", "shelf_folders"})
                QVERIFY(query.exec(QString("DROP TABLE %1").arg(table)));
            QVERIFY(query.exec("ALTER TABLE plans DROP COLUMN material_package"));
            QVERIFY(query.exec("ALTER TABLE topics DROP COLUMN learn_order")); QVERIFY(query.exec("ALTER TABLE plans DROP COLUMN is_goal"));
            QVERIFY(query.exec("ALTER TABLE plans DROP COLUMN notice_out"));
            QVERIFY(query.exec("ALTER TABLE topics DROP COLUMN bank_link")); QVERIFY(query.exec("ALTER TABLE topics DROP COLUMN bank_errors_link")); QVERIFY(query.exec("ALTER TABLE topics DROP COLUMN bank_total")); QVERIFY(query.exec("ALTER TABLE topics DROP COLUMN bank_total_on")); QVERIFY(query.exec("ALTER TABLE sessions DROP COLUMN redone")); QVERIFY(query.exec("ALTER TABLE sessions DROP COLUMN redone_wrong")); QVERIFY(query.exec("ALTER TABLE sessions DROP COLUMN new_errors")); QVERIFY(query.exec("ALTER TABLE sessions DROP COLUMN is_extra")); for (const char *c : {"note", "note_on", "theory_ask_min", "theory_ask_at"}) QVERIFY(query.exec(QString("ALTER TABLE topics DROP COLUMN %1").arg(c))); QVERIFY(query.exec("ALTER TABLE plans DROP COLUMN exam_known_on")); QVERIFY(query.exec("ALTER TABLE plans DROP COLUMN notice_summary")); QVERIFY(query.exec("ALTER TABLE mock_exams DROP COLUMN outside_count")); QVERIFY(query.exec("ALTER TABLE question_results DROP COLUMN board")); QVERIFY(query.exec("ALTER TABLE topic_memory DROP COLUMN reinforced_on")); QVERIFY(query.exec("ALTER TABLE plans DROP COLUMN horizon_on")); QVERIFY(query.exec("ALTER TABLE plan_subjects DROP COLUMN guess")); 
            QVERIFY(query.exec("PRAGMA user_version = 1"));
        }
        QSqlDatabase::removeDatabase("raw");
        Database db(path);
        db.open();
        QCOMPARE(db.value("SELECT name FROM plans").toString(), QString("BACEN"));
        QCOMPARE(db.value("SELECT notice_out FROM plans").toInt(), 0);
        QVERIFY(QFile::exists(path + ".before-2"));
    }

    void refusesANewerOrForeignFile() {
        QTemporaryDir dir;
        {
            Database db(dir.filePath("a.db"));
            db.open();
            db.run("PRAGMA user_version = 99");
        }
        auto kind = [](const QString &path) {
            try {
                Database(path).open();
            } catch (const DatabaseError &error) {
                return int(error.kind);
            }
            return -1;
        };
        QCOMPARE(kind(dir.filePath("a.db")), int(DatabaseError::Newer));
        QFile file(dir.filePath("b.db"));
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write(QByteArray(4096, 'x'));
        file.close();
        QCOMPARE(kind(dir.filePath("b.db")), int(DatabaseError::Damaged));
    }

    void undoBringsBackTheExactRows() {
        QTemporaryDir dir;
        Database db(dir.filePath("a.db"));
        db.open();
        const int plan = addPlan(db, "BACEN"), subject = addSubject(db, "Português");
        QList<QByteArray> states{dump(db)};
        auto step = [&](auto change) {
            db.begin();
            db.beginGroup("step");
            change();
            db.endGroup();
            db.commit();
            states << dump(db);
        };
        step([&] { db.update("plans", plan, {{"name", "It's \"quoted\""}, {"exam_on", "2027-05-01"}}); });
        step([&] {
            const int ps = db.insert("plan_subjects", {{"plan_id", plan}, {"subject_id", subject}, {"position", 1}, {"label", "P"}});
            db.insert("syllabus_items", {{"plan_subject_id", ps}, {"position", 1}, {"text", "Crase"}, {"check_status", "manual"}});
        });
        step([&] { db.run("DELETE FROM plans WHERE id = ?", {plan}); });  // cascades
        step([&] { db.run("INSERT INTO settings VALUES('a', '1') ON CONFLICT(key) DO UPDATE SET value = excluded.value"); });

        for (int i = states.size() - 2; i >= 0; --i) {
            db.undo();
            QCOMPARE(dump(db), states[i]);
        }
        QVERIFY(!db.canUndo());
        for (int i = 1; i < states.size(); ++i) {
            db.redo();
            QCOMPARE(dump(db), states[i]);
        }

        db.mergeFrom(1, "visit");
        QCOMPARE(db.undoDepth(), 2);
        db.undo();
        QCOMPARE(dump(db), states[1]);
        db.redo();
        QCOMPARE(dump(db), states.last());
    }

    void aFailedChangeLeavesNothing() {
        QTemporaryDir dir;
        Database db(dir.filePath("a.db"));
        db.open();
        const QByteArray before = dump(db);
        db.begin();
        db.beginGroup("x");
        addPlan(db, "kept?");
        QVERIFY_THROWS_EXCEPTION(DatabaseError, db.insert("plans", {{"name", ""}, {"start_on", "x"}, {"created_at", 1}}));
        db.rollback();
        db.dropGroup();
        QCOMPARE(dump(db), before);
        QVERIFY(!db.canUndo());
    }

    void backupsRotateAndRestore() {
        QTemporaryDir dir;
        const QString path = dir.filePath("a.db");
        Database db(path);
        db.open();
        addPlan(db, "first");
        Backups backups(dir.filePath("backups"));
        const QDate start(2026, 12, 1);
        for (int i = 0; i < 20; ++i)
            backups.makeDaily(db, start.addDays(i));
        QCOMPARE(backups.list().size(), Backups::Daily);
        QVERIFY(backups.hasDaily(start.addDays(19)));
        QVERIFY(!backups.hasDaily(start));

        const QByteArray before = dump(db);
        addPlan(db, "second");
        db.close();
        backups.restore("omastudy-2026-12-20.db", path);
        Database restored(path);
        restored.open();
        QCOMPARE(dump(restored), before);

        QFile broken(backups.folder() + "/broken.db");
        QVERIFY(broken.open(QIODevice::WriteOnly));
        broken.write("nope");
        broken.close();
        QVERIFY_THROWS_EXCEPTION(DatabaseError, backups.restore("broken.db", path));
    }
};

QTEST_GUILESS_MAIN(DatabaseTests)
#include "database_tests.moc"
