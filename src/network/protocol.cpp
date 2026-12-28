#include "protocol.h"

#include "common/contactvalidator.h"

#include <QJsonDocument>
#include <QJsonObject>
#include <QtEndian>

#include <cmath>

QByteArray Protocol::frame(const Packet& p)
{
    QJsonObject obj{{"v", 1}};

    const auto& c = p.person;

    switch (p.kind)
    {
    case Packet::Hello:
        obj["type"] = "hello";
        obj["app"] = "phone_contacts";
        break;

    case Packet::Ping:
        obj["type"] = "ping";
        break;

    case Packet::Upsert:
        obj["type"] = "upsert";
        obj["oldName"] = p.oldName;

        obj["Person"] = QJsonObject{
            {"name", c.name},
            {"phone", c.phone},
            {"country", static_cast<int>(c.country)},
            {"timestamp", c.timestamp}
        };

        break;

    case Packet::Remove:
        obj["type"] = "remove";
        obj["name"] = c.name;
        obj["timestamp"] = c.timestamp;
        break;
    }

    const auto body =
        QJsonDocument(obj).toJson(
            QJsonDocument::Compact);

    if (body.size() > MaxBody)
        return {};

    QByteArray header(4, '\0');

    qToBigEndian<quint32>(
        static_cast<quint32>(body.size()),
        header.data());

    return header + body;
}

std::optional<Packet> Protocol::decode(
    const QByteArray& body)
{
    const auto obj =
        QJsonDocument::fromJson(body).object();

    if (obj.value("v").toInt() != 1)
        return {};

    const auto type =
        obj.value("type").toString();

    if (type == "hello" &&
        obj.value("app").toString() == "phone_contacts")
    {
        return Packet{};
    }

    if (type == "ping")
        return Packet{Packet::Ping, {}, {}};

    if (type != "upsert" && type != "remove")
        return {};

    const bool removing = type == "remove";

    const auto data =
        removing ? obj : obj.value("Person").toObject();

    const double ms =
        data.value("timestamp").toDouble(-1);

    constexpr double MaxExactInteger =
        9007199254740991.0; // 2^53 - 1

    if (ms < 0 ||
        ms > MaxExactInteger ||
        std::floor(ms) != ms)
    {
        return {};
    }

    Contact c;

    c.timestamp = static_cast<qint64>(ms);

    c.name = data.value("name").toString();

    if (c.name.isEmpty() ||
        c.name != c.name.trimmed())
    {
        return {};
    }

    if (removing)
        return Packet{Packet::Remove, c, {}};

    c.phone = data.value("phone").toString();

    c.country = static_cast<Country>(
        data.value("country").toInt(-1));

    const auto old = obj.value("oldName");

    if (!old.isString() ||
        old.toString() != old.toString().trimmed() ||
        !ContactValidator::validate(c).isEmpty())
    {
        return {};
    }

    return Packet{
        Packet::Upsert,
        c,
        old.toString()
    };
}