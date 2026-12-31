#pragma once

#include "protocol.h"

#include <QObject>

class QTcpServer;
class QTcpSocket;
class QTimer;

class NetworkWorker : public QObject
{
    Q_OBJECT

public:
    explicit NetworkWorker(quint16 primaryPort=45454,quint16 secondaryPort=45455);
    void start();

    void send(const Packet& packet);

    void sendSnapshot(quint64 session, ContactBatch batch);
    void confirmSnapshot(quint64 session);
    void failReceive(quint64 session, const QString& error);

signals:
    void received(quint64 session, Packet packet);
    void snapshotRequested(quint64 session);
    void snapshotReceived(quint64 session, ContactBatch batch);

    void statusChanged(
        bool online,
        QString text,
        QString error);

private:
    void tryConnect();

    void attach(QTcpSocket* socket);

    void readFrames();
    void handle(const Packet& packet, quint32 size);
    void pump();
    void checkDone();

    void closePeer(const QString& reason);

    const quint16 m_primaryPort;
    const quint16 m_secondaryPort;
    QTcpServer* m_server = nullptr;

    QTcpSocket* m_socket = nullptr;

    QTimer* m_retry = nullptr;

    QTimer* m_timeout = nullptr;

    QTimer* m_ping = nullptr;

    QTimer* m_syncTimeout = nullptr;

    // Два направления обмена завершаются независимо.
    enum class Rx { Idle, Waiting, Receiving, Applying, Done };
    enum class Tx { Idle, Preparing, Sending, AwaitAck, Done };

    Rx m_rx = Rx::Idle;
    Tx m_tx = Tx::Idle;
    ContactBatch m_in;
    ContactBatch m_out;
    int m_index = 0;
    quint64 m_inBytes = 0;
    quint64 m_session = 0;
    bool m_legacyReported = false;
    bool m_ready = false;
};