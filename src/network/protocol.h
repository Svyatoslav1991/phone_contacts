/// @file
#pragma once

#include "common/contact.h"

#include <QByteArray>
#include <QMetaType>
#include <QVector>

#include <optional>

/// @brief Снимок для передачи через очередь сигналов без SQL-дескрипторов.
using ContactBatch = QVector<Contact>;
Q_DECLARE_METATYPE(ContactBatch)

/// @brief Типизированный пакет протокола v2 после снятия префикса длины.
struct Packet
{
    /// @brief Варианты сообщений одного TCP-сеанса.
    enum Kind
    {
        /// @brief Приветствие с идентификатором приложения.
        Hello,
        /// @brief Признак активности без изменения состояния.
        Ping,
        /// @brief Добавление или замена версии.
        Upsert,
        /// @brief Распространение удаления по UUID.
        Remove,
        /// @brief Предложение обмена через совместимый пакет ping.
        SyncOffer,
        /// @brief Открывает набор для атомарного применения.
        SyncBegin,
        /// @brief Завершает набор и запускает сохранение.
        SyncEnd,
        /// @brief Подтверждает успешную обработку полного набора.
        SyncAck
    };

    /// @brief Начальное значение соответствует первому пакету сеанса.
    Kind kind = Hello;

    /// @brief Полезная нагрузка Upsert и Remove. Для служебных сообщений игнорируется.
    Contact person;
};

Q_DECLARE_METATYPE(Packet)

/// @brief Кодек JSON v2 без состояния соединения. Обрамление входящего потока выполняет NetworkWorker.
namespace Protocol
{
/// @brief Предел размера JSON в байтах без четырёх байтов длины.
constexpr int MaxBody = 64 * 1024;

/// @brief Сериализует пакет в UTF-8 и добавляет длину в сетевом порядке байтов.
/// @return Полный кадр либо пустой массив при превышении лимита.
QByteArray frame(const Packet& packet);

/// @brief Проверяет версию протокола, тип, UUID, метку времени и данные контакта.
/// @param body Только JSON, без префикса длины.
/// @return Распознанное сообщение либо std::nullopt при нарушении формата.
std::optional<Packet> decode(const QByteArray& body);
} // namespace Protocol