
#include <QCoreApplication>
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QUrl>
#include <cstdlib>
#include <QQmlContext>
#include <QDateTime>

#include "client/contactstablemodel.h"
#include "client/contactscontroller.h"
#include "client/contactsproxymodel.h"

int main(int argc, char* argv[])
{
#if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
    QCoreApplication::setAttribute(Qt::AA_EnableHighDpiScaling);
#endif

    QGuiApplication app(argc, argv);

    QCoreApplication::setApplicationName(
        QStringLiteral("phone_contacts"));

    QCoreApplication::setApplicationVersion(
        QStringLiteral("0.1.0"));

    ContactsTableModel contactsModel;

    contactsModel.addContact({
        QStringLiteral("Иван"),
        QStringLiteral("+8-999-123-45-67"),
        Country::Russia,
        QDateTime::currentMSecsSinceEpoch()
    });

    contactsModel.addContact({
        QStringLiteral("John"),
        QStringLiteral("+1-999-987-65-43"),
        Country::USA,
        QDateTime::currentMSecsSinceEpoch()
    });

    ContactsController contactsController(contactsModel);

    ContactsProxyModel contactsProxyModel;
    contactsProxyModel.setSourceModel(&contactsModel);

    QQmlApplicationEngine engine;

    engine.rootContext()->setContextProperty(
        QStringLiteral("contactsModel"),
        &contactsModel);

    engine.rootContext()->setContextProperty(
        QStringLiteral("contactsController"),
        &contactsController);

    engine.rootContext()->setContextProperty(
        QStringLiteral("contactsProxyModel"),
        &contactsProxyModel);

    const QUrl mainUrl(
        QStringLiteral("qrc:/qml/Main.qml"));

    engine.load(mainUrl);

    if (engine.rootObjects().isEmpty())
    {
        return EXIT_FAILURE;
    }

    return app.exec();
}
