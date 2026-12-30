#include "networkworker.h"

#include <QDebug>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTimer>
#include <QtEndian>

namespace
{
constexpr quint16 PortA = 45454;
constexpr quint16 PortB = 45455;

constexpr int RetryMs = 2000;
constexpr int PingMs = 2000;
constexpr int HelloMs = 5000;
constexpr int IdleMs = 10000;
}

void NetworkWorker::start()
{
    m_retry = new QTimer(this);

    m_retry->setSingleShot(true);

    connect(
        m_retry,
        &QTimer::timeout,
        this,
        &NetworkWorker::tryConnect);

    m_timeout = new QTimer(this);

    m_timeout->setSingleShot(true);

    m_timeout->setTimerType(Qt::PreciseTimer);

    connect(
        m_timeout,
        &QTimer::timeout,
        this,
        [this]
        {
            closePeer(
                m_ready
                    ? "Нет входящих пакетов"
                    : "Таймаут подключения или hello");
        });

    m_ping = new QTimer(this);

    connect(
        m_ping,
        &QTimer::timeout,
        this,
        [this]
        {
            send({Packet::Ping, {}, {}});
        });

    m_server = new QTcpServer(this);

    connect(
        m_server,
        &QTcpServer::newConnection,
        this,
        [this]
        {
            while (auto* peer =
                   m_server->nextPendingConnection())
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

    tryConnect();
}

void NetworkWorker::tryConnect()
{
    if (m_socket)
        return;

    if (!m_server->isListening())
    {
        if (!m_server->listen(
                QHostAddress::LocalHost, PortA) &&
            !m_server->listen(
                QHostAddress::LocalHost, PortB))
        {
            emit statusChanged(
                false,
                "Порты 45454 и 45455 недоступны",
                m_server->errorString());

            m_retry->start(RetryMs);

            return;
        }

        qInfo() << "TCP listening on"
                << m_server->serverPort();

        if (m_server->serverPort() == PortA)
        {
            emit statusChanged(
                false,
                "Ожидание второго экземпляра",
                {});

            return;
        }

        emit statusChanged(
            false,
            "Подключение",
            {});
    }

    if (m_server->serverPort() == PortB)
    {
        attach(new QTcpSocket(this));

        m_socket->connectToHost(
            QHostAddress::LocalHost,
            PortA);
    }
}

void NetworkWorker::attach(QTcpSocket* socket)
{
    m_retry->stop();

    m_timeout->start(HelloMs);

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
        [this]
        {
            closePeer("Соединение закрыто");
        });

    connect(
        socket,
        &QTcpSocket::errorOccurred,
        this,
        [this](QAbstractSocket::SocketError code)
        {
            closePeer(
                code == QAbstractSocket::RemoteHostClosedError
                    ? QStringLiteral("Второй экземпляр отключился")
                    : m_socket->errorString());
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
        m_socket->bytesToWrite() > 1024 * 1024 ||
        m_socket->write(bytes) != bytes.size())
    {
        closePeer("Ошибка отправки пакета");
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

        if (size == 0 ||
            size > Protocol::MaxBody)
        {
            return closePeer(
                "Неверная длина пакета");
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
            return closePeer("Ошибка протокола");
        }

        m_timeout->start(IdleMs);

        if (!m_ready)
        {
            m_ready = true;

            m_ping->start(PingMs);

            emit statusChanged(
                true,
                "Подключено",
                {});
        }
        else if (packet->kind != Packet::Ping)
        {
            emit received(*packet);
        }
    }
}

void NetworkWorker::closePeer(
    const QString& reason)
{
    if (!m_socket)
        return;

    m_timeout->stop();

    m_ping->stop();

    m_ready = false;

    m_socket->disconnect(this);

    m_socket->abort();

    m_socket->deleteLater();

    m_socket = nullptr;

    if (m_server->serverPort() == PortB)
    {
        emit statusChanged(
            false,
            "Переподключение",
            reason);

        m_retry->start(RetryMs);
    }
    else
    {
        emit statusChanged(
            false,
            "Ожидание подключения",
            reason);
    }
}