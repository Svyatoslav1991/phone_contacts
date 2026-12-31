#include "client/connectionstatus.h"
#include "fixtures.h"
#include "network/networkworker.h"
#include <QHostAddress>
#include <QTcpServer>
#include <QTcpSocket>
#include <QtTest>

namespace
{
QByteArray frame(Packet::Kind kind)
{
    return Protocol::frame({kind, version("Тест")});
}
} // namespace

class TestNetwork : public QObject
{
    Q_OBJECT
    quint16 port = 0;
    quint16 backup = 0;
private slots:
    void initTestCase()
    {
        qRegisterMetaType<Packet>("Packet");
        qRegisterMetaType<ContactBatch>("ContactBatch");
        QTcpServer a, b;
        QVERIFY(a.listen(QHostAddress::LocalHost));
        QVERIFY(b.listen(QHostAddress::LocalHost));
        port = a.serverPort();
        backup = b.serverPort();
    }

    //------------------------------------------------------------------------------

    void status()
    {
        ConnectionStatus status;
        QSignalSpy changed(&status, &ConnectionStatus::changed);
        status.update(false, "A", "B");
        status.update(false, "A", "B");
        QCOMPARE(changed.count(), 1);
        QCOMPARE(status.error(), QString("B"));
        status.update(false, "A", {});
        status.update(true, "A", {});
        QVERIFY(status.online());
        QCOMPARE(status.text(), QString("A"));
        QCOMPARE(changed.count(), 3);
    }

    //------------------------------------------------------------------------------

    void fragmentAndJoin()
    {
        NetworkWorker worker(port, backup);
        QSignalSpy events(&worker, &NetworkWorker::received);
        worker.start();
        QTcpSocket sock;
        sock.connectToHost(QHostAddress::LocalHost, port);
        QTRY_VERIFY(sock.bytesAvailable() >= frame(Packet::Hello).size());
        QCOMPARE(sock.readAll(), frame(Packet::Hello));
        const auto bytes = frame(Packet::Hello) + frame(Packet::Upsert);
        sock.write(bytes.left(2));
        QTest::qWait(30);
        sock.write(bytes.mid(2, bytes.size() - 3));
        QTRY_VERIFY(sock.bytesAvailable() >= frame(Packet::SyncOffer).size());
        QCOMPARE(sock.readAll(), frame(Packet::SyncOffer));
        QCOMPARE(events.count(), 0);
        sock.write(bytes.right(1) + frame(Packet::Ping) + frame(Packet::Remove));
        QTRY_COMPARE(events.count(), 2);
        QCOMPARE(events.at(0).at(1).value<Packet>().kind, Packet::Upsert);
        QCOMPARE(events.at(1).at(1).value<Packet>().kind, Packet::Remove);
        QTcpSocket extra;
        extra.connectToHost(QHostAddress::LocalHost, port);
        QTRY_COMPARE(extra.state(), QAbstractSocket::UnconnectedState);
        worker.failReceive(0, "old");
        QCOMPARE(sock.state(), QAbstractSocket::ConnectedState);
        worker.failReceive(events.at(0).at(0).toULongLong(), "rollback");
        QTRY_COMPARE(sock.state(), QAbstractSocket::UnconnectedState);
    }

    //------------------------------------------------------------------------------

    void badFrames_data()
    {
        QTest::addColumn<QByteArray>("data");
        auto hello = frame(Packet::Hello);
        QTest::newRow("zero") << QByteArray(4, '\0');
        QTest::newRow("oversize") << QByteArray::fromHex("00010001");
        QTest::newRow("malformed") << QByteArray::fromHex("000000017b");
        QTest::newRow("before-hello") << frame(Packet::Upsert);
        QTest::newRow("duplicate") << hello + hello;
        QTest::newRow("early-begin") << hello + frame(Packet::SyncBegin);
        QTest::newRow("early-end") << hello + frame(Packet::SyncEnd);
        QTest::newRow("early-ack") << hello + frame(Packet::SyncAck);
        QTest::newRow("two-offers") << hello + frame(Packet::SyncOffer) + frame(Packet::SyncOffer);
    }

    //------------------------------------------------------------------------------

    void badFrames()
    {
        QFETCH(QByteArray, data);
        NetworkWorker worker(port, backup);
        QSignalSpy events(&worker, &NetworkWorker::received);
        QSignalSpy status(&worker, &NetworkWorker::statusChanged);
        worker.start();
        QTcpSocket sock;
        sock.connectToHost(QHostAddress::LocalHost, port);
        QTRY_VERIFY(sock.bytesAvailable() > 0);
        sock.write(data);
        QTRY_COMPARE(sock.state(), QAbstractSocket::UnconnectedState);
        QCOMPARE(events.count(), 0);
        QVERIFY(!status.last().last().toString().isEmpty());
    }

    //------------------------------------------------------------------------------

    void snapshotLimits()
    {
        NetworkWorker worker(port, backup);
        QSignalSpy requests(&worker, &NetworkWorker::snapshotRequested);
        QSignalSpy status(&worker, &NetworkWorker::statusChanged);
        worker.start();
        worker.send(Packet{});
        QTcpSocket sock;
        sock.connectToHost(QHostAddress::LocalHost, port);
        QTRY_VERIFY(sock.bytesAvailable() > 0);
        sock.write(frame(Packet::Hello) + frame(Packet::SyncOffer));
        QTRY_COMPARE(requests.count(), 1);
        worker.sendSnapshot(requests.first().first().toULongLong(), ContactBatch(100001));
        QTRY_COMPARE(sock.state(), QAbstractSocket::UnconnectedState);
        QVERIFY(status.last().last().toString().contains("Слишком много"));
    }

    //------------------------------------------------------------------------------

    void syncTimeout()
    {
        NetworkWorker worker(port, backup);
        QSignalSpy status(&worker, &NetworkWorker::statusChanged);
        worker.start();
        QTcpSocket sock;
        sock.connectToHost(QHostAddress::LocalHost, port);
        QTRY_VERIFY(sock.bytesAvailable() > 0);
        sock.write(frame(Packet::Hello) + frame(Packet::SyncOffer));
        // Активность TCP не должна скрывать остановку обмена снимками.
        QTimer timer;
        connect(&timer, &QTimer::timeout, &sock, [&sock] {
            if (sock.state() == QAbstractSocket::ConnectedState)
                sock.write(frame(Packet::Ping));
        });
        timer.start(1000);
        QTRY_COMPARE_WITH_TIMEOUT(sock.state(), QAbstractSocket::UnconnectedState, 35000);
        QVERIFY(status.last().last().toString().contains("Таймаут синхронизации"));
    }

    //------------------------------------------------------------------------------

    void timeout_data()
    {
        QTest::addColumn<bool>("hello");
        QTest::newRow("handshake") << false;
        QTest::newRow("idle") << true;
    }

    //------------------------------------------------------------------------------

    void timeout()
    {
        QFETCH(bool, hello);
        NetworkWorker worker(port, backup);
        QSignalSpy status(&worker, &NetworkWorker::statusChanged);
        worker.start();
        QTcpSocket sock;
        sock.connectToHost(QHostAddress::LocalHost, port);
        QTRY_VERIFY(sock.bytesAvailable() > 0);
        if (hello)
            sock.write(frame(Packet::Hello));
        QTRY_COMPARE_WITH_TIMEOUT(sock.state(), QAbstractSocket::UnconnectedState, 13000);
        QVERIFY(status.last().last().toString().contains(hello ? "Нет входящих" : "Таймаут"));
    }

    //------------------------------------------------------------------------------

    void twoWorkers()
    {
        NetworkWorker a(port, backup), b(port, backup), third(port, backup);
        ConnectionStatus status;
        connect(&b, &NetworkWorker::statusChanged, &status, &ConnectionStatus::update);
        QSignalSpy denied(&third, &NetworkWorker::statusChanged);
        QSignalSpy received(&b, &NetworkWorker::snapshotReceived);
        for (auto w : {&a, &b})
        {
            connect(
                w, &NetworkWorker::snapshotRequested, w,
                [w](quint64 session) {
                    w->sendSnapshot(session - 1, {});
                    w->sendSnapshot(session, ContactBatch(900, version("Тест")));
                },
                Qt::QueuedConnection);
            connect(
                w, &NetworkWorker::snapshotReceived, w,
                [w](quint64 session) {
                    w->confirmSnapshot(session - 1);
                    w->confirmSnapshot(session);
                },
                Qt::QueuedConnection);
            w->start();
        }
        third.start();
        QVERIFY(!denied.isEmpty());
        QVERIFY(!denied.first().last().toString().isEmpty());
        QTRY_VERIFY_WITH_TIMEOUT(status.online(), 10000);
        QCOMPARE(received.count(), 1);
        QCOMPARE(int(received.first().at(1).value<ContactBatch>().size()), 900);
        a.failReceive(1, "test");
        QTRY_VERIFY(!status.online());
        QTRY_VERIFY_WITH_TIMEOUT(status.online(), 10000);
        QCOMPARE(received.count(), 2);
    }
};

QTEST_GUILESS_MAIN(TestNetwork)
#include "test_network.moc"
