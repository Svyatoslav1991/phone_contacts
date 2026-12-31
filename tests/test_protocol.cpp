#include "fixtures.h"
#include "network/protocol.h"
#include <QtEndian>

#include <QtTest>

class TestProtocol : public QObject
{
    Q_OBJECT
private slots:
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

    //------------------------------------------------------------------------------

    void roundTrip()
    {
        const auto c = version("Анна <&>", 9007199254740991LL);
        for (auto kind : {Packet::Hello, Packet::Ping, Packet::Upsert, Packet::Remove,
                          Packet::SyncOffer, Packet::SyncBegin, Packet::SyncEnd, Packet::SyncAck})
        {
            const auto bytes = Protocol::frame({kind, c});
            QVERIFY(bytes.size() > 4);
            QCOMPARE(qFromBigEndian<quint32>(bytes.constData()), quint32(bytes.size() - 4));
            auto decoded = Protocol::decode(bytes.mid(4));
            QVERIFY(decoded);
            QCOMPARE(decoded->kind, kind);
            if (kind == Packet::Upsert || kind == Packet::Remove)
            {
                QCOMPARE(decoded->person.timestamp, c.timestamp);
                QCOMPARE(decoded->person.id, c.id);
                QCOMPARE(decoded->person.writer, c.writer);
                QCOMPARE(decoded->person.deleted, kind == Packet::Remove);
                if (kind == Packet::Upsert)
                    QCOMPARE(decoded->person.name, c.name);
            }
        }
    }

    //------------------------------------------------------------------------------

    void malformed_data()
    {
        QTest::addColumn<QByteArray>("body");
        QTest::newRow("bad-json") << QByteArray("{");
        QTest::newRow("array") << QByteArray("[]");
        QTest::newRow("hello") << QByteArray(R"({"v":2,"type":"hello","app":"other"})");
        QTest::newRow("unknown") << QByteArray(R"({"v":2,"type":"v3"})");
        QTest::newRow("size") << (QByteArray(Protocol::MaxBody, ' ') + R"({"v":2,"type":"ping"})");
        auto base = Protocol::frame({Packet::Upsert, version("Имя")}).mid(4);
        for (auto stamp : {"-1", "1.25", "9007199254740992", "null", "\"1\""})
        {
            QTest::newRow(stamp) << QByteArray(base).replace("\"timestamp\":1",
                                                             QByteArray("\"timestamp\":") + stamp);
        }
        QTest::newRow("uuid") << QByteArray(base).replace("11111111-", "bad-");
        QTest::newRow("name") << QByteArray(base).replace("Имя", " Имя");
        QTest::newRow("country") << QByteArray(base).replace("\"country\":8", "\"country\":1");
        QTest::newRow("missing") << QByteArray(base).replace("Person", "person");
    }

    //------------------------------------------------------------------------------

    void malformed()
    {
        QFETCH(QByteArray, body);
        QVERIFY(!Protocol::decode(body));
    }
};

QTEST_GUILESS_MAIN(TestProtocol)
#include "test_protocol.moc"
