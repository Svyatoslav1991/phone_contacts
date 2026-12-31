#include "client/contactsproxymodel.h"
#include "client/contactstablemodel.h"
#include "fixtures.h"
#include <QAbstractItemModelTester>

#include <QtTest>

class TestModel : public QObject
{
    Q_OBJECT
private slots:
    void orderAndFilter()
    {
        ContactsTableModel model({person("В"), person("А"), person("Б")});
        ContactsProxyModel proxy;
        proxy.setSourceModel(&model);
        proxy.setFilterFixedString("1");
        QCOMPARE(proxy.rowCount(), 1);
        QCOMPARE(proxy.index(0, 2).data().toString(), QString("А"));
        QVERIFY(model.removeContact(proxy.sourceRow(0)));
        QCOMPARE(proxy.rowCount(), 1);
        QCOMPARE(proxy.index(0, 2).data().toString(), QString("Б"));
        model.addContact(person("А"));
        QCOMPARE(proxy.rowCount(), 1);
        QCOMPARE(proxy.index(0, 2).data().toString(), QString("А"));
        proxy.setFilterFixedString("2");
        QVERIFY(model.removeContact(0));
        QCOMPARE(proxy.sourceRow(0), 1);
        QCOMPARE(proxy.index(0, 2).data().toString(), QString("В"));
        model.replaceContacts({person("Яна"), person("Аня")});
        QCOMPARE(proxy.index(0, 2).data().toString(), QString("Яна"));
        proxy.setFilterFixedString("анЯ");
        QCOMPARE(proxy.sourceRow(0), 0);
    }

    //------------------------------------------------------------------------------

    void modelContract()
    {
        ContactsTableModel model;
        ContactsProxyModel proxy;
        proxy.setSourceModel(&model);
        using Tester = QAbstractItemModelTester;
        Tester sourceTest(&model, Tester::FailureReportingMode::QtTest);
        Tester proxyTest(&proxy, Tester::FailureReportingMode::QtTest);
        QSignalSpy inserted(&model, &QAbstractItemModel::rowsInserted);
        QSignalSpy changed(&model, &QAbstractItemModel::dataChanged);
        QSignalSpy removed(&model, &QAbstractItemModel::rowsRemoved);
        QSignalSpy reset(&model, &QAbstractItemModel::modelReset);
        QCOMPARE(proxy.sourceRow(-1), -1);
        QCOMPARE(proxy.sourceRow(0), -1);
        QVERIFY(!model.removeContact(0));
        QVERIFY(!model.contactAt(-1));
        QVERIFY(!model.updateContact(0, person("X")));
        QVERIFY(!model.data({}).isValid());
        model.addContact(person("alpha"));
        model.addContact(person("Alpha"));
        QCOMPARE(inserted.count(), 2);
        QCOMPARE(model.rowForName("Alpha"), 0);
        QVERIFY(!model.updateContact(1, person("beta")));
        QCOMPARE(model.rowCount(model.index(0, 0)), 0);
        QCOMPARE(model.columnCount(model.index(0, 0)), 0);
        QVERIFY(!model.headerData(4, Qt::Horizontal).isValid());
        QVERIFY(!model.headerData(0, Qt::Vertical).isValid());
        QVERIFY(!model.headerData(0, Qt::Horizontal, Qt::EditRole).isValid());
        for (int i = 0; i < 4; ++i)
            QVERIFY(model.headerData(i, Qt::Horizontal).isValid());
        proxy.setFilterFixedString("сШа");
        QCOMPARE(proxy.rowCount(), 0);
        auto us = person("alpha");
        us.country = Country::USA;
        us.phone = "+1-123-456-78-90";
        changed.clear();
        QVERIFY(model.updateContact(1, us));
        QCOMPARE(changed.count(), 1);
        QCOMPARE(proxy.sourceRow(0), 1);
        proxy.setFilterFixedString("456-78");
        QCOMPARE(proxy.rowCount(), 1);
        QVERIFY(model.removeContact(0));
        QCOMPARE(removed.count(), 1);
        QCOMPARE(proxy.sourceRow(0), 0);
        model.replaceContacts({});
        QCOMPARE(reset.count(), 1);
        QCOMPARE(proxy.rowCount(), 0);
    }
};

QTEST_GUILESS_MAIN(TestModel)
#include "test_model.moc"
