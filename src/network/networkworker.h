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
    void start();

    void send(const Packet& packet);

signals:
    void received(Packet packet);

    void statusChanged(
        bool online,
        QString text,
        QString error);

private:
    void tryConnect();

    void attach(QTcpSocket* socket);

    void readFrames();

    void closePeer(const QString& reason);

    QTcpServer* m_server = nullptr;

    QTcpSocket* m_socket = nullptr;

    QTimer* m_retry = nullptr;

    QTimer* m_timeout = nullptr;

    QTimer* m_ping = nullptr;

    bool m_ready = false;
};