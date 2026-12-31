#include "fixtures.h"
#include "server/contactrepository.h"
#include "server/databasemanager.h"
#include <QSqlQuery>
#include <QtTest>

class TestStorage : public QObject
{
    Q_OBJECT
private slots:
    void connectionLifetime()
    {
        QString key;
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        {
            DatabaseManager db;
            key = db.database().connectionName();
            QVERIFY(!db.open(dir.filePath("missing/db")).isEmpty());
            QVERIFY(db.open(":memory:").isEmpty());
            QVERIFY(!db.open(":memory:").isEmpty());
            QVERIFY(QSqlDatabase::contains(key));
        }
        QVERIFY(!QSqlDatabase::contains(key));
    }

    //------------------------------------------------------------------------------

    void migration_data()
    {
        QTest::addColumn<QString>("stamp");
        for (auto x : {"-1", "1.5", "9007199254740992", "'bad'"})
            QTest::newRow(x) << QString(x);
    }

    //------------------------------------------------------------------------------

    void migration()
    {
        QFETCH(QString, stamp);
        DatabaseManager db;
        QVERIFY(db.open(":memory:").isEmpty());
        QSqlQuery q(db.database());
        QVERIFY(q.exec("INSERT INTO contacts VALUES ('A','+7-123-456-78-90',8," + stamp + ")"));
        ContactRepository repo(db);
        QVector<Contact> rows;
        QVERIFY(!repo.loadAll(rows).isEmpty());
        QVERIFY(!db.database().tables().contains("contact_versions"));
        QVERIFY(q.exec("UPDATE contacts SET timestamp=0"));
        QVERIFY(repo.loadAll(rows).isEmpty());
        QCOMPARE(int(rows.size()), 1);
    }

    //------------------------------------------------------------------------------

    void inconsistentReload()
    {
        DatabaseManager db;
        QVERIFY(db.open(":memory:").isEmpty());
        ContactRepository repo(db);
        QVector<Contact> rows;
        QVERIFY(repo.loadAll(rows).isEmpty());
        bool accepted = false;
        QVERIFY(repo.mergeBatch({version("A")}, accepted).isEmpty());
        QVERIFY(accepted);
        QVERIFY(repo.loadAll(rows).isEmpty());
        QSqlQuery q(db.database());
        QVERIFY(q.exec("UPDATE contact_versions SET name='B'"));
        QVERIFY(!repo.loadAll(rows).isEmpty());
        QCOMPARE(rows.first().name, QString("A"));
        QVERIFY(repo.visible().contains("A"));
        QCOMPARE(repo.snapshot().first().name, QString("A"));
        QVERIFY(q.exec("UPDATE contact_versions SET name='A',deleted=2"));
        QVERIFY(q.exec("DELETE FROM contacts"));
        QVERIFY(!repo.loadAll(rows).isEmpty());
    }

    //------------------------------------------------------------------------------

    void rollback_data()
    {
        QTest::addColumn<QString>("table");
        QTest::addColumn<QString>("operation");
        QTest::newRow("version") << QString("contact_versions") << QString("INSERT");
        for (auto op : {"UPDATE", "INSERT", "DELETE"})
            QTest::newRow(op) << QString("contacts") << QString(op);
    }

    //------------------------------------------------------------------------------

    void rollback()
    {
        QFETCH(QString, table);
        QFETCH(QString, operation);
        DatabaseManager db;
        QVERIFY(db.open(":memory:").isEmpty());
        ContactRepository repo(db);
        QVector<Contact> rows;
        QVERIFY(repo.loadAll(rows).isEmpty());
        auto c = version("A");
        bool accepted = false;
        QVERIFY(repo.mergeBatch({c}, accepted).isEmpty());
        QSqlQuery q(db.database());
        QVERIFY(q.exec("CREATE TRIGGER stop BEFORE " + operation + " ON " + table +
                       " BEGIN SELECT RAISE(ABORT,'rollback'); END"));
        ++c.timestamp;
        c.deleted = operation == "DELETE";
        if (operation == "INSERT")
            c.name = "B";
        QVERIFY(!repo.mergeBatch({c}, accepted).isEmpty());
        QVERIFY(!accepted);
        QCOMPARE(repo.visible().value("A").timestamp, qint64(1));
        QVERIFY(repo.loadAll(rows).isEmpty());
        QCOMPARE(rows.first().timestamp, qint64(1));
        QVERIFY(q.exec("DROP TRIGGER stop"));
        QVERIFY(repo.mergeBatch({c}, accepted).isEmpty());
        QVERIFY(accepted);
        QVERIFY(repo.loadAll(rows).isEmpty());
        QCOMPARE(rows.isEmpty(), c.deleted);
    }

    //------------------------------------------------------------------------------

    void damagedFile()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QFile file(dir.filePath("corrupt.sqlite"));
        QVERIFY(file.open(QIODevice::WriteOnly));
        const QByteArray original(512, 'X');
        QCOMPARE(file.write(original), qint64(original.size()));
        file.close();
        {
            DatabaseManager db;
            QVERIFY(!db.open(file.fileName()).isEmpty());
        }
        QVERIFY(file.open(QIODevice::ReadOnly));
        QCOMPARE(file.readAll(), original);
    }

    //------------------------------------------------------------------------------

    void migrationRefused()
    {
        DatabaseManager db;
        QVERIFY(db.open(":memory:").isEmpty());
        ContactRepository repo(db);
        QVector<Contact> rows;
        QSqlQuery q(db.database());
        QVERIFY(q.exec("PRAGMA query_only=ON"));
        QVERIFY(!repo.loadAll(rows).isEmpty());
        QVERIFY(!db.database().tables().contains("contact_versions"));
        QVERIFY(q.exec("PRAGMA query_only=OFF"));
        QVERIFY(repo.loadAll(rows).isEmpty());
    }

    //------------------------------------------------------------------------------

    void invalidBatchIsAtomic()
    {
        DatabaseManager db;
        QVERIFY(db.open(":memory:").isEmpty());
        ContactRepository repo(db);
        QVector<Contact> rows;
        QVERIFY(repo.loadAll(rows).isEmpty());
        auto bad = version("X");
        bad.writer.clear();
        bool accepted = true;
        QVERIFY(!repo.mergeBatch({version("A"), bad}, accepted).isEmpty());
        QVERIFY(!accepted);
        QVERIFY(repo.snapshot().isEmpty());
        QVERIFY(repo.loadAll(rows).isEmpty());
        QVERIFY(rows.isEmpty());
    }

    //------------------------------------------------------------------------------

    void brokenSchema()
    {
        DatabaseManager db;
        QVERIFY(db.open(":memory:").isEmpty());
        QSqlQuery q(db.database());
        ContactRepository repo(db);
        QVector<Contact> rows;
        QVERIFY(repo.loadAll(rows).isEmpty());
        QVERIFY(q.exec("DROP TABLE contact_versions"));
        bool accepted = true;
        QVERIFY(!repo.mergeBatch({version("X")}, accepted).isEmpty());
        QVERIFY(!accepted);
        QVERIFY(q.exec("CREATE TABLE contact_versions (id TEXT)"));
        QVERIFY(!repo.loadAll(rows).isEmpty());
        QVERIFY(q.exec("DROP TABLE contacts"));
        QVERIFY(!repo.loadAll(rows).isEmpty());
    }

    //------------------------------------------------------------------------------

    void lostRow()
    {
        DatabaseManager db;
        QVERIFY(db.open(":memory:").isEmpty());
        ContactRepository repo(db);
        QVector<Contact> rows;
        QVERIFY(repo.loadAll(rows).isEmpty());
        bool accepted = false;
        auto c = version("X");
        QVERIFY(repo.mergeBatch({c}, accepted).isEmpty());
        QSqlQuery q(db.database());
        QVERIFY(q.exec("DELETE FROM contacts"));
        QVERIFY(!repo.loadAll(rows).isEmpty());
        ++c.timestamp;
        QVERIFY(!repo.mergeBatch({c}, accepted).isEmpty());
        QVERIFY(!accepted);
        QCOMPARE(repo.snapshot().first().timestamp, qint64(1));
    }

    //------------------------------------------------------------------------------

    void failedCommit()
    {
        DatabaseManager db;
        QVERIFY(db.open(":memory:").isEmpty());
        QSqlQuery q(db.database());
        QVERIFY(q.exec("PRAGMA foreign_keys=ON"));
        ContactRepository repo(db);
        QVector<Contact> rows;
        QVERIFY(repo.loadAll(rows).isEmpty());
        // Ограничение отложено до COMMIT. Оба INSERT к этому моменту уже успешны.
        QVERIFY(q.exec("CREATE TABLE refs(name TEXT REFERENCES contacts(name) "
                       "DEFERRABLE INITIALLY DEFERRED)"));
        QVERIFY(q.exec("CREATE TRIGGER invalidate AFTER INSERT ON contacts "
                       "BEGIN INSERT INTO refs VALUES('missing'); END"));
        bool accepted = false;
        QVERIFY(!repo.mergeBatch({version("A")}, accepted).isEmpty());
        QVERIFY(!accepted);
        QVERIFY(repo.loadAll(rows).isEmpty());
        QVERIFY(repo.snapshot().isEmpty());
        QVERIFY(q.exec("DROP TRIGGER invalidate"));
        QVERIFY(repo.mergeBatch({version("A")}, accepted).isEmpty());
        QVERIFY(accepted);
    }

    //------------------------------------------------------------------------------

    void conflicts()
    {
        DatabaseManager db;
        QVERIFY(db.open(":memory:").isEmpty());
        ContactRepository repo(db);
        QVector<Contact> rows;
        QVERIFY(repo.loadAll(rows).isEmpty());
        auto a = version("A"), b = version("A", 2), reserved = version("A (2)");
        b.id.replace('1', '2');
        reserved.id.replace('1', '3');
        bool accepted = false;
        QVERIFY(repo.mergeBatch({b, a, reserved, a}, accepted).isEmpty());
        QCOMPARE(repo.visible().value("A (3)").id, a.id);
        QCOMPARE(repo.visible().value("A").id, b.id);
        QVERIFY(repo.mergeBatch({reserved, b, a}, accepted).isEmpty());
        QVERIFY(!accepted);
        b.deleted = true;
        QVERIFY(repo.mergeBatch({b}, accepted).isEmpty());
        QCOMPARE(repo.visible().value("A").id, a.id);
        QVERIFY(repo.loadAll(rows).isEmpty());
        QCOMPARE(int(rows.size()), 2);
        auto last = version("A", 9007199254740991LL);
        QVERIFY(repo.mergeBatch({last}, accepted).isEmpty());
        auto next = person("X");
        QVERIFY(!repo.merge(next, true, accepted).isEmpty());
        QVERIFY(!accepted);
    }
};
QTEST_GUILESS_MAIN(TestStorage)
#include "test_storage.moc"
