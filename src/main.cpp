
#include <QCoreApplication>
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QUrl>

#include <cstdlib>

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

    QQmlApplicationEngine engine;

    const QUrl mainUrl(
        QStringLiteral("qrc:/qml/Main.qml"));

    engine.load(mainUrl);

    if (engine.rootObjects().isEmpty())
    {
        return EXIT_FAILURE;
    }

    return app.exec();
}
