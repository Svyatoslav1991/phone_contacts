#include <QCoreApplication>
#include <QApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QUrl>
#include <QDir>
#include <QDebug>
#include <cstdlib>
#include <utility>
#include <QThread>
#include <QTimer>

#include "network/networkworker.h"
#include "client/contactstablemodel.h"
#include "client/contactscontroller.h"
#include "client/contactsproxymodel.h"
#include "server/databasemanager.h"
#include "server/contactrepository.h"
#include "client/connectionstatus.h"
#include "client/contactsxmlexporter.h"

int main(int argc, char* argv[])
{
#if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
    QCoreApplication::setAttribute(
        Qt::AA_EnableHighDpiScaling);
#endif

    QApplication app(argc, argv);

    QCoreApplication::setApplicationName(
        QStringLiteral("phone_contacts"));

    QCoreApplication::setApplicationVersion(
        QStringLiteral("0.1.0"));

    const bool smoke = app.arguments().contains(QStringLiteral("--smoke-test"));
    const QString dbPath = smoke ? QStringLiteral(":memory:") :
        QDir(QCoreApplication::applicationDirPath())
            .filePath(QStringLiteral("contacts.sqlite"));

    DatabaseManager database;

    ContactRepository repository(database);

    QVector<Contact> contacts;

    QString startupError = database.open(dbPath);

    if (startupError.isEmpty())
        startupError = repository.loadAll(contacts);

    if (!startupError.isEmpty())
    {
        startupError = QStringLiteral(
                           "Не удалось загрузить базу %1\n%2")
                           .arg(dbPath, startupError);

        qCritical().noquote() << startupError;
    }

    ContactsTableModel contactsModel(std::move(contacts));

    ContactsController contactsController(
        contactsModel,
        repository);

    ContactsProxyModel contactsProxyModel;
    contactsProxyModel.setSourceModel(&contactsModel);

    ConnectionStatus connectionStatus;
    ContactsXmlExporter xmlExporter(contactsProxyModel);

    QQmlApplicationEngine engine;

    engine.rootContext()->setContextProperty(
        QStringLiteral("connectionStatus"),
        &connectionStatus);

    engine.rootContext()->setContextProperty(
        QStringLiteral("startupError"),
        startupError);

    engine.rootContext()->setContextProperty(
        QStringLiteral("contactsController"),
        &contactsController);

    engine.rootContext()->setContextProperty(
        QStringLiteral("contactsProxyModel"),
        &contactsProxyModel);

    engine.rootContext()->setContextProperty(
        QStringLiteral("xmlExporter"),
        &xmlExporter);

    const QUrl mainUrl(
        QStringLiteral("qrc:/qml/Main.qml"));

    engine.load(mainUrl);

    if (engine.rootObjects().isEmpty())
        return EXIT_FAILURE;

    QThread networkThread;

    auto startNetwork = [&] {
        if (!startupError.isEmpty() || networkThread.isRunning() ||
            !contactsController.repairMessage().isEmpty())
            return;

        qRegisterMetaType<Packet>("Packet");
        qRegisterMetaType<ContactBatch>("ContactBatch");

        auto* worker = new NetworkWorker;

        worker->moveToThread(&networkThread);

        QObject::connect(
            &networkThread,
            &QThread::started,
            worker,
            &NetworkWorker::start);

        QObject::connect(
            &networkThread,
            &QThread::finished,
            worker,
            &QObject::deleteLater);

        QObject::connect(
            worker,
            &NetworkWorker::statusChanged,
            &connectionStatus,
            &ConnectionStatus::update,
            Qt::QueuedConnection);

        QObject::connect(
            &contactsController,
            &ContactsController::localChange,
            worker,
            &NetworkWorker::send,
            Qt::QueuedConnection);

        QObject::connect(
            worker,
            &NetworkWorker::received,
            &contactsController,
            &ContactsController::applyRemote,
            Qt::QueuedConnection);

        QObject::connect(worker, &NetworkWorker::snapshotRequested,
                         &contactsController, &ContactsController::prepareSnapshot,
                         Qt::QueuedConnection);
        QObject::connect(&contactsController, &ContactsController::snapshotReady,
                         worker, &NetworkWorker::sendSnapshot, Qt::QueuedConnection);
        QObject::connect(worker, &NetworkWorker::snapshotReceived,
                         &contactsController, &ContactsController::applySnapshot,
                         Qt::QueuedConnection);
        QObject::connect(&contactsController, &ContactsController::snapshotSaved,
                         worker, &NetworkWorker::confirmSnapshot, Qt::QueuedConnection);
        QObject::connect(&contactsController, &ContactsController::receiveFailed,
                         worker, &NetworkWorker::failReceive, Qt::QueuedConnection);

        networkThread.start();
    };

    QObject::connect(&contactsController, &ContactsController::repairChanged,
                     &app, startNetwork);
    if (smoke)
        QTimer::singleShot(0, &app, &QCoreApplication::quit);
    else
        startNetwork();

    const int result = app.exec();

    networkThread.quit();

    networkThread.wait();

    return startupError.isEmpty()
               ? result
               : EXIT_FAILURE;
}
