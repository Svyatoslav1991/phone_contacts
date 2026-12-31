#include "client/contactscontroller.h"
#include "client/contactstablemodel.h"
#include "common/contactvalidator.h"
#include "fixtures.h"
#include "server/contactrepository.h"
#include "server/databasemanager.h"
#include <QSqlQuery>

#include <QtTest>

class TestController : public QObject
{
    Q_OBJECT
private slots:
    void oldDatabase()
    {
        DatabaseManager db;
        QVERIFY(db.open(":memory:").isEmpty());
        const QString huge(23000, QChar(0x6f22));
        QSqlQuery query(db.database());
        QVERIFY(query.prepare("INSERT INTO contacts VALUES (?, '+8-444-444-44-44', 8, 1)"));
        query.addBindValue(huge);
        QVERIFY(query.exec());
        ContactRepository repo(db);
        QVector<Contact> rows;
        QVERIFY(repo.loadAll(rows).isEmpty());
        ContactsTableModel model(std::move(rows));
        ContactsController controller(model, repo);
        QVERIFY(!controller.repairMessage().isEmpty());
        QCOMPARE(controller.repairRow(), 0);
        QVERIFY(controller.updateContact(huge, "А", "+8-444-444-44-44", 8).isEmpty());
        QVERIFY(controller.repairMessage().isEmpty());
        QVERIFY(!controller.addContact(huge, "+8-444-444-44-44", 8).isEmpty());
        QCOMPARE(model.rowCount(), 1);
        QVERIFY(query.exec("SELECT name FROM contacts"));
        QVERIFY(query.next());
        QCOMPARE(query.value(0).toString(), QString("А"));
        QVERIFY(!query.next());
    }

    //------------------------------------------------------------------------------

    void collisionAtNameLimit()
    {
        DatabaseManager db;
        QVERIFY(db.open(":memory:").isEmpty());
        ContactRepository repo(db);
        QVector<Contact> rows;
        QVERIFY(repo.loadAll(rows).isEmpty());
        ContactsTableModel model;
        ContactsController controller(model, repo);
        auto a = person(QString(ContactValidator::MaxNameLength, 'X'));
        a.id = a.writer = "11111111-1111-4111-8111-111111111111";
        auto b = a;
        b.id = b.writer = "22222222-2222-4222-8222-222222222222";
        controller.applySnapshot(1, {a, b});
        const QString display = a.name + " (2)";
        QVERIFY(model.rowForName(display) >= 0);
        QVERIFY(controller.updateContact(display, display, "+7-555-555-55-55", 8).isEmpty());
        QCOMPARE(model.rowCount(), 2);
        const auto versions = repo.snapshot();
        for (const auto& c : versions)
            QVERIFY(ContactValidator::validate(c).isEmpty());
    }

    //------------------------------------------------------------------------------

    void crudAndSignals()
    {
        qRegisterMetaType<Packet>("Packet");
        qRegisterMetaType<ContactBatch>("ContactBatch");
        DatabaseManager db;
        QVERIFY(db.open(":memory:").isEmpty());
        ContactRepository repo(db);
        ContactBatch rows;
        QVERIFY(repo.loadAll(rows).isEmpty());
        ContactsTableModel model;
        ContactsController api(model, repo);
        QSignalSpy local(&api, &ContactsController::localChange);
        QSignalSpy remote(&api, &ContactsController::remoteApplied);
        QSignalSpy sync(&api, &ContactsController::syncError);
        QSignalSpy failed(&api, &ContactsController::receiveFailed);
        QSignalSpy ready(&api, &ContactsController::snapshotReady);
        QSignalSpy saved(&api, &ContactsController::snapshotSaved);
        QSignalSpy applied(&api, &ContactsController::snapshotApplied);
        QCOMPARE(api.repairRow(), -1);
        QVERIFY(api.getContact(-1).isEmpty());
        QVERIFY(!api.removeContact(0).isEmpty());
        const auto phone = person("").phone;
        QVERIFY(!api.updateContact("нет", "X", phone, 8).isEmpty());
        QVERIFY(api.addContact("  А ", phone, 8).isEmpty());
        QVERIFY(!api.addContact("А", phone, 8).isEmpty());
        QVERIFY(!api.addContact("Б", phone, 1).isEmpty());
        QCOMPARE(local.count(), 1);
        QCOMPARE(api.getContact(0).value("name").toString(), QString("А"));
        auto c = *model.contactAt(0);
        api.applyRemote(1, {Packet::Ping, {}});
        api.applyRemote(1, {Packet::Upsert, c});
        QCOMPARE(remote.count(), 0);
        c.timestamp++;
        c.name = "Б";
        api.applyRemote(1, {Packet::Upsert, c});
        QCOMPARE(remote.count(), 2);
        QCOMPARE(local.count(), 1);
        QCOMPARE(model.rowForName("Б"), 0);
        api.prepareSnapshot(5);
        QCOMPARE(ready.count(), 1);
        QCOMPARE(ready.first().first().toULongLong(), quint64(5));
        api.applySnapshot(5, {c});
        QCOMPARE(saved.count(), 1);
        QCOMPARE(applied.count(), 0);
        auto bad = c;
        bad.phone = "X";
        api.applyRemote(5, {Packet::Upsert, bad});
        QCOMPARE(sync.count(), 1);
        QCOMPARE(failed.count(), 1);
        bad.timestamp++;
        api.applySnapshot(6, {bad});
        QCOMPARE(failed.count(), 2);
        QCOMPARE(saved.count(), 1);
        QVERIFY(api.removeContact(0).isEmpty());
        QCOMPARE(model.rowCount(), 0);
        QCOMPARE(local.count(), 2);
        QVERIFY(repo.snapshot().first().deleted);
        QVERIFY(api.addContact("Б", phone, 8).isEmpty());
        QCOMPARE(int(repo.snapshot().size()), 2);
        QVERIFY(model.contactAt(0)->id != c.id);
    }

    //------------------------------------------------------------------------------

    void snapshotWithTombstone()
    {
        DatabaseManager db;
        QVERIFY(db.open(":memory:").isEmpty());
        ContactRepository repo(db);
        ContactBatch rows;
        QVERIFY(repo.loadAll(rows).isEmpty());
        ContactsTableModel model;
        ContactsController api(model, repo);
        QSignalSpy applied(&api, &ContactsController::snapshotApplied);
        QSignalSpy saved(&api, &ContactsController::snapshotSaved);
        auto c = version("X");
        api.applySnapshot(1, {c});
        QCOMPARE(model.rowCount(), 1);
        c.deleted = true;
        api.applySnapshot(1, {c});
        QCOMPARE(model.rowCount(), 0);
        QCOMPARE(applied.count(), 2);
        QCOMPARE(applied.last().first().toStringList(), QStringList{"X"});
        QCOMPARE(saved.count(), 2);
        ContactsController restarted(model, repo);
        QCOMPARE(restarted.repairRow(), -1);
    }
};

QTEST_GUILESS_MAIN(TestController)
#include "test_controller.moc"
