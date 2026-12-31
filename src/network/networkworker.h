/// @file
#pragma once

#include "protocol.h"

#include <QObject>

class QTcpServer;
class QTcpSocket;
class QTimer;

/// @brief Управляет одним TCP-сеансом в потоке с собственным циклом событий.
/// Сокеты и таймеры создаются после moveToThread. Запросы к контроллеру идут через очередь, поэтому
/// ответы несут номер сеанса. Оба направления снимков завершаются независимо.
/// @warning Вызывать методы из другого потока можно только через очередь.
class NetworkWorker : public QObject
{
    Q_OBJECT

public:
    /// @brief Задаёт пару разных локальных портов. По умолчанию два процесса согласуют роли без
    /// конфигурации.
    explicit NetworkWorker(quint16 primaryPort = 45454, quint16 secondaryPort = 45455);
    /// @brief Один раз создаёт дочерние объекты в рабочем потоке и выбирает роль по доступному порту.
    void start();

    /// @brief Передаёт кадр в буфер сокета. Изменения до приветствия попадут в следующий снимок.
    void send(const Packet& packet);

    /// @brief Принимает от контроллера версии для отправки по мере освобождения буфера.
    /// @param session Номер соединения, запросившего снимок.
    /// @param batch Копия журнала, переходящая во владение рабочего объекта.
    void sendSnapshot(quint64 session, ContactBatch batch);
    /// @brief Посылает ACK только для текущего сеанса после успешной транзакции.
    void confirmSnapshot(quint64 session);
    /// @brief Разрывает соответствующий сеанс без подтверждения, сохраняя диагностику для интерфейса.
    void failReceive(quint64 session, const QString& error);

signals:
    /// @brief Одиночная версия вне снимка готова к обработке в потоке интерфейса.
    void received(quint64 session, Packet packet);
    /// @brief Запрашивает согласованную копию журнала при первом предложении синхронизации.
    void snapshotRequested(quint64 session);
    /// @brief Передаёт законченный набор. При прерванном приёме сигнал не возникает.
    void snapshotReceived(quint64 session, ContactBatch batch);

    /// @brief Передаёт признак готовности, русскую подпись состояния и последнюю причину отключения.
    void statusChanged(bool online, QString text, QString error);

private:
    /// @brief Первый порт ждёт входящее соединение, второй подключается к первому с повторами.
    void tryConnect();

    /// @brief Назначает новый номер сеанса и запускает ограничение времени приветствия.
    void attach(QTcpSocket* socket);

    /// @brief Снимает только полные кадры, оставляя неполный заголовок или тело в сокете.
    void readFrames();
    /// @brief Проверяет порядок сообщений и ведёт независимые состояния приёма и передачи.
    void handle(const Packet& packet, quint32 size);
    /// @brief Заполняет окно передачи и продолжает по bytesWritten без блокирующего ожидания.
    void pump();
    /// @brief Завершает обмен после локального сохранения и подтверждения другой стороны.
    void checkDone();

    /// @brief Сбрасывает незавершённый снимок, отключает сигналы сокета и планирует повтор для клиента.
    void closePeer(const QString& reason);

    /// @brief Адрес назначения клиента на loopback.
    const quint16 m_primaryPort;
    /// @brief Резервный порт, отличающий активный экземпляр от ожидающего.
    const quint16 m_secondaryPort;
    /// @brief Слушатель сохраняется между сеансами и принадлежит работнику.
    QTcpServer* m_server = nullptr;

    /// @brief Единственный активный сокет. Освобождается через deleteLater.
    QTcpSocket* m_socket = nullptr;

    /// @brief Однократная задержка между попытками подключения.
    QTimer* m_retry = nullptr;

    /// @brief Сначала контролирует hello, затем отсутствие входящих кадров.
    QTimer* m_timeout = nullptr;

    /// @brief Поддерживает активность в отсутствие правок.
    QTimer* m_ping = nullptr;

    /// @brief Отдельный предел ожидания прогресса снимка, не продлеваемый ping.
    QTimer* m_syncTimeout = nullptr;

    // Два направления обмена завершаются независимо.
    /// @brief Входящий снимок ждёт начала, принимает версии и ждёт фиксации перед ACK.
    enum class Rx
    {
        Idle,
        Waiting,
        Receiving,
        Applying,
        Done
    };
    /// @brief Исходящий снимок готовится в GUI, отправляется порциями и ждёт ACK.
    enum class Tx
    {
        Idle,
        Preparing,
        Sending,
        AwaitAck,
        Done
    };

    /// @brief Состояние набора, получаемого от второй копии.
    Rx m_rx = Rx::Idle;
    /// @brief Состояние локального набора для отправки.
    Tx m_tx = Tx::Idle;
    /// @brief Промежуточные версии до sync_end.
    ContactBatch m_in;
    /// @brief Неизменяемая на время отправки копия журнала.
    ContactBatch m_out;
    /// @brief Позиция следующей версии для pump().
    int m_index = 0;
    /// @brief Сумма длин принятых тел JSON, ограничивает память снимка.
    quint64 m_inBytes = 0;
    /// @brief Счётчик для отбрасывания отложенных ответов предыдущего соединения.
    quint64 m_session = 0;
    /// @brief Предотвращает повтор сообщения о партнёре без обмена снимками.
    bool m_legacyReported = false;
    /// @brief Разрешение передачи после получения корректного приветствия.
    bool m_ready = false;
};