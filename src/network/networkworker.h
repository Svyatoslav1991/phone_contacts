#pragma once

#include "protocol.h"

#include <QObject>

class QTcpSocket;

class NetworkWorker : public QObject
{
    Q_OBJECT

public:
    void start();

    void send(const Packet& packet);

signals:
    void received(Packet packet);

private:
    void attach(QTcpSocket* socket);

    void readFrames();

    void closePeer();

    QTcpSocket* m_socket = nullptr;

    bool m_ready = false;
};