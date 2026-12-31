#include "protocol.h"
#include "common/contactvalidator.h"
#include <QJsonDocument>
#include <QJsonObject>
#include <QUuid>
#include <QtEndian>
#include <cmath>

QByteArray Protocol::frame(const Packet& p)
{
    QJsonObject obj{{"v", 2}};
    const auto& c = p.person;

    if (p.kind == Packet::Hello)
    {
        obj["type"] = "hello";
        obj["app"] = "phone_contacts";
    }
    else if (p.kind == Packet::Ping || p.kind == Packet::SyncOffer)
    {
        obj["type"] = "ping";
        if (p.kind == Packet::SyncOffer)
            obj["sync"] = 1;
    }
    else if (p.kind == Packet::SyncBegin)
        obj["type"] = "sync_begin";
    else if (p.kind == Packet::SyncEnd)
        obj["type"] = "sync_end";
    else if (p.kind == Packet::SyncAck)
        obj["type"] = "sync_ack";
    else
    {
        obj["id"] = c.id;
        obj["writer"] = c.writer;

        if (p.kind == Packet::Remove)
        {
            obj["type"] = "remove";
            obj["timestamp"] = c.timestamp;
        }
        else
        {
            obj["type"] = "upsert";
            obj["Person"] = QJsonObject{{"name", c.name},
                                        {"phone", c.phone},
                                        {"country", static_cast<int>(c.country)},
                                        {"timestamp", c.timestamp}};
        }
    }

    const auto body = QJsonDocument(obj).toJson(QJsonDocument::Compact);
    if (body.size() > MaxBody)
        return {};

    QByteArray header(4, '\0');
    qToBigEndian<quint32>(static_cast<quint32>(body.size()), header.data());
    return header + body;
}

//------------------------------------------------------------------------------

std::optional<Packet> Protocol::decode(const QByteArray& body)
{
    if (body.isEmpty() || body.size() > MaxBody)
        return {};
    const auto obj = QJsonDocument::fromJson(body).object();
    if (obj.value("v").toInt() != 2)
        return {};

    const auto type = obj.value("type").toString();
    if (type == "hello" && obj.value("app").toString() == "phone_contacts")
        return Packet{};
    if (type == "ping")
        return Packet{obj.value("sync").toInt() == 1 ? Packet::SyncOffer : Packet::Ping, {}};
    if (type == "sync_begin")
        return Packet{Packet::SyncBegin, {}};
    if (type == "sync_end")
        return Packet{Packet::SyncEnd, {}};
    if (type == "sync_ack")
        return Packet{Packet::SyncAck, {}};
    if (type != "upsert" && type != "remove")
        return {};

    Contact c;
    c.deleted = type == "remove";
    const QUuid id(obj.value("id").toString());
    const QUuid writer(obj.value("writer").toString());
    if (id.isNull() || writer.isNull())
        return {};

    c.id = id.toString(QUuid::WithoutBraces);
    c.writer = writer.toString(QUuid::WithoutBraces);

    const auto data = c.deleted ? obj : obj.value("Person").toObject();
    const double ms = data.value("timestamp").toDouble(-1);
    if (ms < 0 || ms > ContactValidator::MaxTimestamp || std::floor(ms) != ms)
        return {};

    c.timestamp = static_cast<qint64>(ms);
    if (c.deleted)
        return Packet{Packet::Remove, c};

    c.name = data.value("name").toString();
    c.phone = data.value("phone").toString();
    c.country = static_cast<Country>(data.value("country").toInt(-1));
    if (c.name != c.name.trimmed() || !ContactValidator::validate(c).isEmpty())
        return {};

    return Packet{Packet::Upsert, c};
}