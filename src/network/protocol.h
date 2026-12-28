#pragma once

#include "common/contact.h"

#include <QByteArray>
#include <QMetaType>

#include <optional>

struct Packet
{
    enum Kind
    {
        Hello,
        Ping,
        Upsert,
        Remove
    };

    Kind kind = Hello;

    Contact person;

    QString oldName;
};

Q_DECLARE_METATYPE(Packet)

namespace Protocol
{
constexpr int MaxBody = 64 * 1024;

QByteArray frame(const Packet& packet);

std::optional<Packet> decode(
    const QByteArray& body);
}