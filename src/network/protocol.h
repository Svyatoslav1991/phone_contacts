#pragma once

#include "common/contact.h"

#include <QByteArray>
#include <QMetaType>
#include <QVector>

#include <optional>

using ContactBatch = QVector<Contact>;
Q_DECLARE_METATYPE(ContactBatch)

struct Packet
{
    enum Kind
    {
        Hello,
        Ping,
        Upsert,
        Remove,
        SyncOffer,
        SyncBegin,
        SyncEnd,
        SyncAck
    };

    Kind kind = Hello;

    Contact person;
};

Q_DECLARE_METATYPE(Packet)

namespace Protocol
{
constexpr int MaxBody = 64 * 1024;

QByteArray frame(const Packet& packet);

std::optional<Packet> decode(
    const QByteArray& body);
}