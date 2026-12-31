#include "client/contactsproxymodel.h"
#include "client/contactstablemodel.h"
#include "client/contactsxmlexporter.h"
#include "fixtures.h"
#include <QFileDialog>
#include <QLineEdit>
#include <QXmlStreamReader>

#include <QtTest>

class TestXml : public QObject
{
    Q_OBJECT
private slots:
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

    //------------------------------------------------------------------------------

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

    //------------------------------------------------------------------------------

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

    //------------------------------------------------------------------------------

    void xmlDialog_data()
    {
        QTest::addColumn<bool>("invalid");
        QTest::newRow("success") << false;
        QTest::newRow("background-error") << true;
    }

    //------------------------------------------------------------------------------

    void xmlDialog()
    {
        QFETCH(bool, invalid);
        QCoreApplication::setAttribute(Qt::AA_DontUseNativeDialogs);
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        ContactsTableModel model({person(invalid ? QString(1, QChar(1)) : QString("Аня"))});
        ContactsProxyModel proxy;
        proxy.setSourceModel(&model);
        ContactsXmlExporter exporter(proxy);
        QSignalSpy saved(&exporter, &ContactsXmlExporter::saved);
        QSignalSpy failed(&exporter, &ContactsXmlExporter::failed);
        const QString path = dir.filePath("result.xml");
        QString selected;
        bool accepted = false;
        QTimer select;
        connect(&select, &QTimer::timeout, this, [&] {
            auto* dialog = qobject_cast<QFileDialog*>(QApplication::activeModalWidget());
            if (!dialog)
                return;
            select.stop();
            // Повторный вызов во время модального диалога не открывает ещё одно окно.
            exporter.chooseFile(nullptr);
            // selectFile() может сохранить текст поля в фокусе у уже открытого диалога.
            // Вводим полный путь и отдельно проверяем добавление расширения.
            auto* edit = dialog->findChild<QLineEdit*>("fileNameEdit");
            if (!edit)
            {
                dialog->reject();
                return;
            }
            edit->setText(dir.filePath("result"));
            selected = QDir::fromNativeSeparators(dialog->selectedFiles().value(0));
            if (selected == path)
                QMetaObject::invokeMethod(dialog, "accept");
            accepted = dialog->result() == QDialog::Accepted;
            if (!accepted)
                dialog->reject();
        });
        select.start(20);
        exporter.chooseFile(nullptr);
        QCOMPARE(selected, path);
        QVERIFY(accepted);
        QTRY_VERIFY(!exporter.busy());
        QCOMPARE(failed.count(), invalid ? 1 : 0);
        QCOMPARE(saved.count(), invalid ? 0 : 1);
        if (!invalid)
            QCOMPARE(saved.first().at(1).toInt(), 1);
        else
            QVERIFY(failed.first().first().toString().contains("XML"));
        QCOMPARE(QFile::exists(path), !invalid);
    }

    //------------------------------------------------------------------------------

    void invalidXml()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const auto path = dir.filePath("rows.xml");
        for (const auto& bad : {QString(1, QChar(0xdc00)), QString(1, QChar(0xd800)),
                                QString(1, QChar(0xd800)) + "a", QString(1, QChar(0xffff))})
        {
            QVERIFY(!ContactsXmlExporter::writeFile(path, {{1, "Россия", bad, "1"}}).isEmpty());
            QVERIFY(!QFile::exists(path));
        }
        QVERIFY(QDir().mkdir(path));
        QVERIFY(!ContactsXmlExporter::writeFile(path, {}).isEmpty());
    }
};

QTEST_MAIN(TestXml)
#include "test_xml.moc"
