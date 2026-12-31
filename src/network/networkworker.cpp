#include "networkworker.h"

#include <QDebug>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTimer>
#include <QtEndian>
#include <utility>

namespace
{

constexpr int RetryMs = 2000;
constexpr int PingMs = 2000;
constexpr int HelloMs = 5000;
constexpr int IdleMs = 10000;
constexpr int SyncMs = 30000;
constexpr int MaxRecords = 100000;
constexpr quint64 MaxSnapshotBytes = 64 * 1024 * 1024;
constexpr qint64 WriteWindow = 128 * 1024;
} // namespace

//------------------------------------------------------------------------------

NetworkWorker::NetworkWorker(quint16 primaryPort, quint16 secondaryPort)
    : m_primaryPort(primaryPort), m_secondaryPort(secondaryPort)
{
}

//------------------------------------------------------------------------------

void NetworkWorker::start()
{
    m_retry = new QTimer(this);
    m_retry->setSingleShot(true);

    connect(m_retry, &QTimer::timeout, this, &NetworkWorker::tryConnect);

    m_timeout = new QTimer(this);
    m_timeout->setSingleShot(true);
    m_timeout->setTimerType(Qt::PreciseTimer);

    connect(m_timeout, &QTimer::timeout, this,
            [this] { closePeer(m_ready ? "Нет входящих пакетов" : "Таймаут подключения или hello"); });

    m_syncTimeout = new QTimer(this);
    m_syncTimeout->setSingleShot(true);
    m_syncTimeout->setInterval(SyncMs);
    connect(m_syncTimeout, &QTimer::timeout, this, [this] { closePeer("Таймаут синхронизации"); });

    m_ping = new QTimer(this);

    connect(m_ping, &QTimer::timeout, this, [this] {
        if (m_ready && m_rx == Rx::Idle && !m_legacyReported)
        {
            m_legacyReported = true;
            emit statusChanged(true, "Подключено · без автосинхронизации", {});
        }
        send({Packet::Ping, {}});
    });

    m_server = new QTcpServer(this);

    connect(m_server, &QTcpServer::newConnection, this, [this] {
        while (auto* peer = m_server->nextPendingConnection())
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

//------------------------------------------------------------------------------

void NetworkWorker::tryConnect()
{
    if (m_socket)
        return;

    if (!m_server->isListening())
    {
        if (!m_server->listen(QHostAddress::LocalHost, m_primaryPort) &&
            !m_server->listen(QHostAddress::LocalHost, m_secondaryPort))
        {
            emit statusChanged(
                false,
                QStringLiteral("Порты %1 и %2 недоступны").arg(m_primaryPort).arg(m_secondaryPort),
                m_server->errorString());
            m_retry->start(RetryMs);

            return;
        }

        qInfo() << "TCP listening on" << m_server->serverPort();

        if (m_server->serverPort() == m_primaryPort)
        {
            emit statusChanged(false, "Ожидание второго экземпляра", {});

            return;
        }

        emit statusChanged(false, "Подключение", {});
    }

    if (m_server->serverPort() == m_secondaryPort)
    {
        attach(new QTcpSocket(this));
        m_socket->connectToHost(QHostAddress::LocalHost, m_primaryPort);
    }
}

//------------------------------------------------------------------------------

void NetworkWorker::attach(QTcpSocket* socket)
{
    m_retry->stop();
    m_timeout->start(HelloMs);

    m_socket = socket;
    ++m_session;

    connect(socket, &QTcpSocket::bytesWritten, this, &NetworkWorker::pump, Qt::QueuedConnection);

    socket->setReadBufferSize(4 + Protocol::MaxBody);

    connect(socket, &QTcpSocket::connected, this, [this] { send(Packet{}); });

    connect(socket, &QTcpSocket::readyRead, this, &NetworkWorker::readFrames);

    connect(socket, &QTcpSocket::disconnected, this, [this] { closePeer("Соединение закрыто"); });

    connect(socket, &QTcpSocket::errorOccurred, this, [this](QAbstractSocket::SocketError code) {
        closePeer(code == QAbstractSocket::RemoteHostClosedError
                      ? QStringLiteral("Второй экземпляр отключился")
                      : m_socket->errorString());
    });
}

//------------------------------------------------------------------------------

void NetworkWorker::send(const Packet& packet)
{
    if (!m_socket || (!m_ready && packet.kind != Packet::Hello))
    {
        return;
    }

    const auto bytes = Protocol::frame(packet);

    if (bytes.isEmpty() || m_socket->bytesToWrite() > 1024 * 1024 ||
        m_socket->write(bytes) != bytes.size())
    {
        closePeer("Ошибка отправки пакета");
    }
}

//------------------------------------------------------------------------------

void NetworkWorker::readFrames()
{
    while (m_socket && m_socket->bytesAvailable() >= 4)
    {
        const auto header = m_socket->peek(4);

        const auto size = qFromBigEndian<quint32>(header.constData());

        if (size == 0 || size > Protocol::MaxBody)
        {
            return closePeer("Неверная длина пакета");
        }

        if (m_socket->bytesAvailable() < 4 + size)
            return;
        m_socket->read(4);

        const auto packet = Protocol::decode(m_socket->read(size));

        if (!packet || (!m_ready && packet->kind != Packet::Hello) ||
            (m_ready && packet->kind == Packet::Hello))
        {
            return closePeer("Ошибка протокола");
        }

        m_timeout->start(IdleMs);

        handle(*packet, size);
    }
}

//------------------------------------------------------------------------------

void NetworkWorker::handle(const Packet& packet, quint32 size)
{
    switch (packet.kind)
    {
    case Packet::Hello:
        m_ready = true;
        m_ping->start(PingMs);
        emit statusChanged(false, "Проверка поддержки синхронизации", {});
        send({Packet::SyncOffer, {}});
        return;

    case Packet::Ping:
        return;

    case Packet::SyncOffer:
        if (m_rx != Rx::Idle)
            break;
        m_rx = Rx::Waiting;
        m_tx = Tx::Preparing;
        m_syncTimeout->start();
        emit statusChanged(false, "Синхронизация", {});
        emit snapshotRequested(m_session);
        return;

    case Packet::SyncBegin:
        if (m_rx != Rx::Waiting)
            break;
        m_rx = Rx::Receiving;
        m_syncTimeout->start();
        return;

    case Packet::Upsert:
    case Packet::Remove:
        if (m_rx != Rx::Receiving)
        {
            emit received(m_session, packet);
            return;
        }

        // Текущие изменения внутри снимка тоже участвуют в выборе версии.
        m_inBytes += size;
        if (m_in.size() >= MaxRecords || m_inBytes > MaxSnapshotBytes)
            return closePeer("Превышен лимит снимка");
        m_in.append(packet.person);
        m_syncTimeout->start();
        return;

    case Packet::SyncEnd:
        if (m_rx != Rx::Receiving)
            break;
        m_rx = Rx::Applying;
        m_syncTimeout->start();
        emit snapshotReceived(m_session, std::move(m_in));
        return;

    case Packet::SyncAck:
        if (m_tx != Tx::AwaitAck)
            break;
        m_tx = Tx::Done;
        m_syncTimeout->start();
        checkDone();
        return;
    }

    closePeer("Нарушен порядок пакетов синхронизации");
}

//------------------------------------------------------------------------------

void NetworkWorker::sendSnapshot(quint64 session, ContactBatch batch)
{
    if (!m_socket || session != m_session || m_tx != Tx::Preparing)
        return;

    if (batch.size() > MaxRecords)
        return closePeer("Слишком много записей для синхронизации");

    m_out = std::move(batch);
    m_index = 0;
    m_tx = Tx::Sending;
    m_syncTimeout->start();
    send({Packet::SyncBegin, {}});
    pump();
}

//------------------------------------------------------------------------------

void NetworkWorker::pump()
{
    if (!m_socket || m_tx != Tx::Sending)
        return;

    if (m_socket->bytesToWrite() < WriteWindow)
        m_syncTimeout->start();

    while (m_index < m_out.size())
    {
        if (m_socket->bytesToWrite() >= WriteWindow)
            return;

        const auto& c = m_out.at(m_index++);
        send({c.deleted ? Packet::Remove : Packet::Upsert, c});
        if (!m_socket)
            return;
    }

    m_out = {};
    m_tx = Tx::AwaitAck;
    m_syncTimeout->start();
    send({Packet::SyncEnd, {}});
}

//------------------------------------------------------------------------------

void NetworkWorker::confirmSnapshot(quint64 session)
{
    if (!m_socket || session != m_session || m_rx != Rx::Applying)
        return;

    m_rx = Rx::Done;
    m_syncTimeout->start();
    send({Packet::SyncAck, {}});
    checkDone();
}

//------------------------------------------------------------------------------

void NetworkWorker::checkDone()
{
    if (m_rx == Rx::Done && m_tx == Tx::Done)
    {
        m_syncTimeout->stop();
        emit statusChanged(true, "Подключено · синхронизация завершена", {});
    }
}

//------------------------------------------------------------------------------

void NetworkWorker::failReceive(quint64 session, const QString& error)
{
    if (session == m_session)
        closePeer(error);
}

//------------------------------------------------------------------------------

void NetworkWorker::closePeer(const QString& reason)
{
    if (!m_socket)
        return;
    m_timeout->stop();
    m_ping->stop();
    m_syncTimeout->stop();
    m_rx = Rx::Idle;
    m_tx = Tx::Idle;
    m_in = {};
    m_out = {};
    m_inBytes = 0;
    m_index = 0;
    m_legacyReported = false;
    m_ready = false;
    m_socket->disconnect(this);
    m_socket->abort();
    m_socket->deleteLater();

    m_socket = nullptr;

    if (m_server->serverPort() == m_secondaryPort)
    {
        emit statusChanged(false, "Переподключение", reason);
        m_retry->start(RetryMs);
    }
    else
    {
        emit statusChanged(false, "Ожидание подключения", reason);
    }
}