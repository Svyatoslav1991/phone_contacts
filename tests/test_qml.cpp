#include "client/connectionstatus.h"
#include "client/contactscontroller.h"
#include "client/contactsproxymodel.h"
#include "client/contactstablemodel.h"
#include "client/contactsxmlexporter.h"
#include "common/contactvalidator.h"
#include "server/contactrepository.h"
#include "server/databasemanager.h"

#include <QApplication>
#include <QDir>
#include <QFileDialog>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQmlExpression>
#include <QQuickItem>
#include <QQuickWindow>
#include <QTimer>
#include <QtTest>
#include <utility>

namespace
{
QQuickItem* itemByName(QQuickItem* parent, const QString& name)
{
    if (parent->objectName() == name)
        return parent;
    for (auto* child : parent->childItems())
    {
        if (auto* found = itemByName(child, name))
            return found;
    }
    return nullptr;
}

bool runQml(QObject* object, const QString& code)
{
    QQmlExpression expression(qmlContext(object), object, "(function(){" + code + "})()");
    const auto result = expression.evaluate();
    if (expression.hasError())
        qWarning() << expression.error();
    return !expression.hasError() && result.toBool();
}
} // namespace

class TestQml : public QObject
{
    Q_OBJECT
private slots:
    void qmlEditors()
    {
        DatabaseManager db;
        QVERIFY(db.open(":memory:").isEmpty());
        ContactRepository repo(db);
        QVector<Contact> rows;
        QVERIFY(repo.loadAll(rows).isEmpty());
        ContactsTableModel model;
        ContactsController controller(model, repo);
        QVERIFY(controller.addContact("Анна", "+38-123-100-05-55", 38).isEmpty());
        ContactsProxyModel proxy;
        proxy.setSourceModel(&model);
        ContactsXmlExporter exporter(proxy);
        ConnectionStatus status;
        QQmlApplicationEngine engine;
        auto* context = engine.rootContext();
        context->setContextProperty("xmlExporter", &exporter);
        context->setContextProperty("contactsController", &controller);
        context->setContextProperty("contactsProxyModel", &proxy);
        context->setContextProperty("startupError", QString());
        context->setContextProperty("connectionStatus", &status);
        engine.load(QUrl("qrc:/qml/Main.qml"));
        QVERIFY(!engine.rootObjects().isEmpty());
        auto* window = qobject_cast<QQuickWindow*>(engine.rootObjects().first());
        QVERIFY(window);
        QTRY_VERIFY(window->isExposed());
        QVERIFY(runQml(window,
                       "contactDialog.openForAdd(); contactDialog.save();"
                       "return contactDialog.visible && contactDialog.errorMessage.length > 0;"));
        QVERIFY(runQml(window, "contactDialog.nameInput.text='Тест';"
                               "contactDialog.phoneInput.text='+7-000-000-00-01';"
                               "contactDialog.save();return !contactDialog.visible;"));
        QCOMPARE(model.rowCount(), 2);
        QVERIFY(runQml(window, "searchField.text='тЕсТ';return true;"));
        QCOMPARE(proxy.rowCount(), 1);
        QCOMPARE(proxy.sourceRow(0), 1);
        QVERIFY(
            runQml(window,
                   "tableView.selectedRow=0;removeSelectedContact();searchField.text='';return true;"));
        QCOMPARE(model.rowCount(), 1);
        QCOMPARE(model.contactAt(0)->name, QString("Анна"));
        QCoreApplication::setAttribute(Qt::AA_DontUseNativeDialogs);
        auto* button = itemByName(window->contentItem(), "exportButton");
        QVERIFY(button && button->isEnabled());
        QSignalSpy busy(&exporter, &ContactsXmlExporter::busyChanged);
        QSignalSpy saved(&exporter, &ContactsXmlExporter::saved);
        QSignalSpy failed(&exporter, &ContactsXmlExporter::failed);
        QTimer cancel;
        connect(&cancel, &QTimer::timeout, this, [&] {
            if (auto* dialog = qobject_cast<QFileDialog*>(QApplication::activeModalWidget()))
            {
                cancel.stop();
                dialog->reject();
            }
        });
        cancel.start(20);
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                          button->mapToScene(button->boundingRect().center()).toPoint());
        QCOMPARE(busy.count(), 2);
        QVERIFY(!exporter.busy());
        QCOMPARE(saved.count(), 0);
        QCOMPARE(failed.count(), 0);

        auto* editor = window->findChild<QObject*>("cellEditor");
        QVERIFY(editor);
        auto* input = window->findChild<QObject*>("cellName");
        auto* phone = window->findChild<QObject*>("cellPhone");
        auto* country = window->findChild<QObject*>("cellCountry");
        QVERIFY(input && phone && country);

        for (const int column : {2, 3, 1})
        {
            const QString name = QString("cell_0_%1").arg(column);
            QTRY_VERIFY(itemByName(window->contentItem(), name));
            auto* cell = itemByName(window->contentItem(), name);
            const QPoint center = cell->mapToScene(cell->boundingRect().center()).toPoint();
            QTest::mouseDClick(window, Qt::LeftButton, Qt::NoModifier, center);
            QTRY_VERIFY(editor->property("opened").toBool());
            QCOMPARE(editor->property("fieldColumn").toInt(), column);
            if (column == 2)
                input->setProperty("text", "Вера");
            if (column == 3)
                phone->setProperty("text", "+38-222-444-66-77");
            if (column == 1)
            {
                country->setProperty("currentIndex", 0);
                QVERIFY(QMetaObject::invokeMethod(country, "activated", Q_ARG(int, 0)));
                QCOMPARE(phone->property("text").toString(), QString("+8-222-444-66-77"));
            }
            if (column == 2 || column == 3)
                QTest::keyClick(window, Qt::Key_Return);
            else
                QVERIFY(QMetaObject::invokeMethod(editor, "save"));
            QTRY_VERIFY(!editor->property("visible").toBool());
        }
        QCOMPARE(model.contactAt(0)->name, QString("Вера"));
        QCOMPARE(model.contactAt(0)->phone, QString("+8-222-444-66-77"));
        QVERIFY(model.contactAt(0)->country == Country::Russia);
        // Отмена по Escape не должна писать изменения в БД.
        QTRY_VERIFY(itemByName(window->contentItem(), "cell_0_2"));
        auto* cell = itemByName(window->contentItem(), "cell_0_2");
        QTest::mouseDClick(window, Qt::LeftButton, Qt::NoModifier,
                           cell->mapToScene(cell->boundingRect().center()).toPoint());
        QTRY_VERIFY(editor->property("opened").toBool());
        input->setProperty("text", "Отменено");
        QTest::keyClick(window, Qt::Key_Escape);
        QTRY_VERIFY(!editor->property("visible").toBool());
        QCOMPARE(model.contactAt(0)->name, QString("Вера"));

        QVERIFY(runQml(window, "contactDialog.openForEdit(0);return contactDialog.visible;"));
        auto* combo = window->findChild<QObject*>("dialogCountry");
        auto* field = window->findChild<QObject*>("dialogPhone");
        QVERIFY(combo && field);
        combo->setProperty("currentIndex", 2);
        QVERIFY(QMetaObject::invokeMethod(combo, "activated", Q_ARG(int, 2)));
        QCOMPARE(field->property("text").toString(), QString("+38-222-444-66-77"));
        auto changed = *model.contactAt(0);
        changed.timestamp++;
        changed.name = "Ирина";
        controller.applySnapshot(42, {changed});
        QVERIFY(runQml(window, "contactDialog.save();return contactDialog.stale;"));
        QCOMPARE(model.contactAt(0)->name, QString("Ирина"));
        QVERIFY(runQml(window, "contactDialog.close();return true;"));
        QTRY_VERIFY(itemByName(window->contentItem(), "cell_0_2"));
        cell = itemByName(window->contentItem(), "cell_0_2");
        QTest::mouseDClick(window, Qt::LeftButton, Qt::NoModifier,
                           cell->mapToScene(cell->boundingRect().center()).toPoint());
        QTRY_VERIFY(editor->property("opened").toBool());
        input->setProperty("text", "Старый черновик");
        ++changed.timestamp;
        changed.phone = "+7-555-555-55-55";
        controller.applyRemote(42, {Packet::Upsert, changed});
        QVERIFY(editor->property("stale").toBool());
        QVERIFY(QMetaObject::invokeMethod(editor, "save"));
        QCOMPARE(model.contactAt(0)->name, QString("Ирина"));
        QCOMPARE(model.contactAt(0)->phone, changed.phone);
    }
};

QTEST_MAIN(TestQml)
#include "test_qml.moc"
