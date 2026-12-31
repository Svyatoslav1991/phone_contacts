#include "client/connectionstatus.h"
#include "client/contactsxmlexporter.h"
#include "client/contactscontroller.h"
#include "client/contactsproxymodel.h"
#include "client/contactstablemodel.h"
#include "common/contactvalidator.h"
#include "server/contactrepository.h"
#include "server/databasemanager.h"

#include <QApplication>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QTemporaryDir>
#include <QTimer>
#include <QXmlStreamReader>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQmlExpression>
#include <QQuickItem>
#include <QQuickWindow>
#include <QSqlQuery>
#include <QtTest>
#include <utility>

namespace
{
Contact person(const QString& name)
{
    Contact c;
    c.name = name;
    c.phone = "+8-444-444-44-44";
    return c;
}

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
}

class TestContacts : public QObject
{
    Q_OBJECT

private slots:
    void validation()
    {
        auto c = person(QString(ContactValidator::MaxNameLength, 'a'));
        QVERIFY(ContactValidator::validate(c).isEmpty());
        c.name += 'a';
        QVERIFY(!ContactValidator::validate(c).isEmpty());
        c.name = "Анна";
        c.phone = "+7-444-444-44-44";
        QVERIFY(ContactValidator::validate(c).isEmpty());
        c.country = Country::Ukraine;
        QVERIFY(!ContactValidator::validate(c).isEmpty());
        c.phone = "+89-444-444-44-44";
        QVERIFY(!ContactValidator::validate(c).isEmpty());
        c.phone = "+38-444-444-44-44";
        QVERIFY(ContactValidator::validate(c).isEmpty());
        c.country = Country::USA;
        c.phone = "+1-444-444-44-44";
        QVERIFY(ContactValidator::validate(c).isEmpty());
    }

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

    void frameLimit()
    {
        auto c = person("X");
        c.id = c.writer = "11111111-1111-4111-8111-111111111111";
        const int overhead = int(Protocol::frame({Packet::Upsert, c}).size()) - 5;
        c.name = QString(Protocol::MaxBody - overhead, 'X');
        QCOMPARE(int(Protocol::frame({Packet::Upsert, c}).size()), Protocol::MaxBody + 4);
        c.name += 'X';
        QVERIFY(Protocol::frame({Packet::Upsert, c}).isEmpty());
    }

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

    void xmlVisibleRows()
    {
        const QString name = QStringLiteral("Б метка & <тест> \"🎵\"");
        ContactsTableModel model({person("Г метка"), person(name), person("А"), person("В")});
        ContactsProxyModel proxy;
        proxy.setSourceModel(&model);
        ContactsXmlExporter exporter(proxy);
        QCOMPARE(int(exporter.snapshot().size()), 4);
        proxy.setFilterFixedString("метка");
        const auto rows = exporter.snapshot();
        QCOMPARE(int(rows.size()), 2);
        model.replaceContacts({person("Другая запись")});

        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.filePath("Мои контакты.XML");
        QVERIFY(ContactsXmlExporter::writeFile(path, rows).isEmpty());
        QFile file(path);
        QVERIFY(file.open(QIODevice::ReadOnly));
        QXmlStreamReader xml(&file);
        QVERIFY(xml.readNextStartElement());
        QCOMPARE(xml.name().toString(), QString("contacts"));
        QCOMPARE(xml.attributes().value("count").toString(), QString("2"));
        for (int i = 0; i < 2; ++i)
        {
            QVERIFY(xml.readNextStartElement());
            QCOMPARE(xml.name().toString(), QString("contact"));
            QCOMPARE(xml.attributes().value("number").toString(), QString::number(2 + 2 * i));
            QVERIFY(xml.readNextStartElement());
            QCOMPARE(xml.name().toString(), QString("country"));
            QCOMPARE(xml.readElementText(), QString("Россия"));
            QVERIFY(xml.readNextStartElement());
            QCOMPARE(xml.name().toString(), QString("name"));
            QCOMPARE(xml.readElementText(), i == 0 ? name : QString("Г метка"));
            QVERIFY(xml.readNextStartElement());
            QCOMPARE(xml.name().toString(), QString("phone"));
            QCOMPARE(xml.readElementText(), QString("+8-444-444-44-44"));
            QVERIFY(!xml.readNextStartElement());
        }
        QVERIFY(!xml.readNextStartElement());
        while (!xml.atEnd())
            xml.readNext();
        QVERIFY2(!xml.hasError(), qPrintable(xml.errorString()));
    }

    void xmlEmpty()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.filePath("empty.xml");
        QVERIFY(ContactsXmlExporter::writeFile(path, {}).isEmpty());
        QFile file(path);
        QVERIFY(file.open(QIODevice::ReadOnly));
        QXmlStreamReader xml(&file);
        QVERIFY(xml.readNextStartElement());
        QCOMPARE(xml.name().toString(), QString("contacts"));
        QCOMPARE(xml.attributes().value("count").toString(), QString("0"));
        QVERIFY(!xml.readNextStartElement());
        while (!xml.atEnd())
            xml.readNext();
        QVERIFY(!xml.hasError());
    }

    void xmlFailure()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.filePath("old.xml");
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        QCOMPARE(file.write("original"), qint64(8));
        file.close();
        ContactsXmlExporter::Rows rows{{1, "Россия", "Анна", "+7-123-456-78-90"}};
        QVERIFY(!ContactsXmlExporter::writeFile(dir.filePath("missing/x.xml"), rows).isEmpty());
        QVERIFY(!ContactsXmlExporter::writeFile(dir.filePath("db.sqlite"), rows).isEmpty());
        rows.append({2, "Россия", QString(1, QChar(1)), "+7-123-456-78-91"});
        QVERIFY(!ContactsXmlExporter::writeFile(path, rows).isEmpty());
        QVERIFY(file.open(QIODevice::ReadOnly));
        QCOMPARE(file.readAll(), QByteArray("original"));
        file.close();
        rows.removeLast();
        QVERIFY(ContactsXmlExporter::writeFile(path, rows).isEmpty());
        QVERIFY(file.open(QIODevice::ReadOnly));
        QVERIFY(file.readAll().contains("<name>"));
    }

    void xmlDialog()
    {
        QCoreApplication::setAttribute(Qt::AA_DontUseNativeDialogs);
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        ContactsTableModel model({person("Аня")});
        ContactsProxyModel proxy;
        proxy.setSourceModel(&model);
        ContactsXmlExporter exporter(proxy);
        QSignalSpy saved(&exporter, &ContactsXmlExporter::saved);
        QSignalSpy failed(&exporter, &ContactsXmlExporter::failed);
        const QString path = dir.filePath("result.xml");
        QTimer select;
        connect(&select, &QTimer::timeout, this, [&] {
            auto* dialog = qobject_cast<QFileDialog*>(QApplication::activeModalWidget());
            if (!dialog)
                return;
            select.stop();
            dialog->setDirectory(dir.path());
            dialog->selectFile("result");
            if (QDir::fromNativeSeparators(dialog->selectedFiles().value(0)) == path)
                QMetaObject::invokeMethod(dialog, "accept");
            else
                dialog->reject();
        });
        select.start(20);
        exporter.chooseFile(nullptr);
        QTRY_VERIFY(!exporter.busy());
        QCOMPARE(failed.count(), 0);
        QCOMPARE(saved.count(), 1);
        QCOMPARE(saved.first().at(1).toInt(), 1);
        QVERIFY(QFile::exists(path));
    }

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

QTEST_MAIN(TestContacts)
#include "test_contacts.moc"