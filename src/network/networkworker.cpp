#include "networkworker.h"

#include <QDebug>
#include <QTcpServer>
#include <QTcpSocket>
#include <QtEndian>

void NetworkWorker::start()
{
    constexpr quint16 portA = 45454;
    constexpr quint16 portB = 45455;

    auto* server = new QTcpServer(this);

    if (!server->listen(QHostAddress::LocalHost, portA) &&
        !server->listen(QHostAddress::LocalHost, portB))
    {
        qWarning() << "TCP:" << server->errorString();
        return;
    }

    qInfo() << "TCP listening on"
            << server->serverPort();

    connect(
        server,
        &QTcpServer::newConnection,
        this,
        [this, server]
        {
            while (auto* peer =
                   server->nextPendingConnection())
            {
                if (m_socket)
                {
                    peer->abort();
                    peer->deleteLater();
                    continue;
                }

                attach(peer);

                send(Packet{});

                readFrames();
            }
        });

    if (server->serverPort() == portB)
    {
        attach(new QTcpSocket(this));

        m_socket->connectToHost(
            QHostAddress::LocalHost,
            portA);
    }
}

void NetworkWorker::attach(QTcpSocket* socket)
{
    m_socket = socket;

    socket->setReadBufferSize(
        4 + Protocol::MaxBody);

    connect(
        socket,
        &QTcpSocket::connected,
        this,
        [this]
        {
            send(Packet{});
        });

    connect(
        socket,
        &QTcpSocket::readyRead,
        this,
        &NetworkWorker::readFrames);

    connect(
        socket,
        &QTcpSocket::disconnected,
        this,
        &NetworkWorker::closePeer);

    connect(
        socket,
        &QTcpSocket::errorOccurred,
        this,
        [this]
        {
            qWarning() << "TCP:"
                       << m_socket->errorString();

            closePeer();
        });
}

void NetworkWorker::send(const Packet& packet)
{
    if (!m_socket ||
        (!m_ready && packet.kind != Packet::Hello))
    {
        return;
    }

    const auto bytes = Protocol::frame(packet);

    if (bytes.isEmpty() ||
        m_socket->write(bytes) != bytes.size())
    {
        closePeer();
    }
}

void NetworkWorker::readFrames()
{
    while (m_socket &&
           m_socket->bytesAvailable() >= 4)
    {
        const auto header = m_socket->peek(4);

        const auto size =
            qFromBigEndian<quint32>(
                header.constData());

        if (size == 0 || size > Protocol::MaxBody)
        {
            qWarning() << "TCP: invalid frame size";

            return closePeer();
        }

        if (m_socket->bytesAvailable() < 4 + size)
            return;

        m_socket->read(4);

        const auto packet = Protocol::decode(
            m_socket->read(size));

        if (!packet ||
            (!m_ready && packet->kind != Packet::Hello) ||
            (m_ready && packet->kind == Packet::Hello))
        {
            qWarning() << "TCP: invalid packet";

            return closePeer();
        }

        if (!m_ready)
        {
            m_ready = true;

            qInfo() << "TCP: hello received";
        }
        else
        {
            qInfo() << "TCP: packet received"
                    << packet->kind;

            emit received(*packet);
        }
    }
}

void NetworkWorker::closePeer()
{
    if (!m_socket)
        return;

    m_socket->disconnect(this);

    m_socket->abort();

    m_socket->deleteLater();

    m_socket = nullptr;

    m_ready = false;

    qInfo() << "TCP: disconnected";
}