#include "contactscontroller.h"
#include "contactstablemodel.h"

#include "common/contactvalidator.h"
#include "server/contactrepository.h"

#include <QDateTime>

ContactsController::ContactsController(
    ContactsTableModel& model,
    ContactRepository& repository,
    QObject* parent)
    : QObject(parent)
    , m_model(model)
    , m_repository(repository)
{
}

QVariantMap ContactsController::getContact(int row) const
{
    const auto c = m_model.contactAt(row);

    if (!c)
        return {};

    return {
        {"name", c->name},
        {"phone", c->phone},
        {"country", static_cast<int>(c->country)}
    };
}

QString ContactsController::addContact(
    const QString& name,
    const QString& phone,
    int country)
{
    return updateContact(
        {},
        name,
        phone,
        country);
}

QString ContactsController::updateContact(
    const QString& oldName,
    const QString& name,
    const QString& phone,
    int country)
{
    const Contact c{
        name.trimmed(),
        phone.trimmed(),
        static_cast<Country>(country),
        QDateTime::currentMSecsSinceEpoch()
    };

    return apply(
        {Packet::Upsert, c, oldName},
        Origin::Local);
}

QString ContactsController::removeContact(int row)
{
    auto c = m_model.contactAt(row);

    if (!c)
        return QStringLiteral("Контакт не найден");

    c->timestamp =
        QDateTime::currentMSecsSinceEpoch();

    return apply(
        {Packet::Remove, *c, {}},
        Origin::Local);
}

void ContactsController::applyRemote(
    const Packet& packet)
{
    const QString error =
        apply(packet, Origin::Remote);

    if (!error.isEmpty())
        emit syncError(error);
}

QString ContactsController::apply(
    const Packet& packet,
    Origin origin)
{
    const auto& c = packet.person;

    const bool local =
        origin == Origin::Local;

    const QString key =
        packet.oldName.isEmpty()
            ? c.name
            : packet.oldName;

    const int row =
        m_model.rowForName(key);

    if (packet.kind == Packet::Remove)
    {
        if (row < 0)
        {
            return local
                       ? QStringLiteral("Контакт не найден")
                       : QString();
        }

        const QString error =
            m_repository.remove(key);

        if (!error.isEmpty())
            return error;

        m_model.removeContact(row);
    }
    else if (packet.kind == Packet::Upsert)
    {
        const QString validation =
            ContactValidator::validate(c);

        if (!validation.isEmpty())
            return validation;

        if (local &&
            !packet.oldName.isEmpty() &&
            row < 0)
        {
            return QStringLiteral(
                "Контакт больше не существует");
        }

        const int target =
            key == c.name
                ? row
                : m_model.rowForName(c.name);

        const auto existing =
            m_model.contactAt(target);

        if (!local &&
            existing &&
            (row < 0 || row == target) &&
            existing->timestamp == c.timestamp &&
            existing->phone == c.phone &&
            existing->country == c.country)
        {
            return {};
        }

        if (target >= 0 &&
            (packet.oldName.isEmpty() || target != row))
        {
            return QStringLiteral(
                "Контакт с таким именем уже существует");
        }

        const QString error =
            row < 0
                ? m_repository.insert(c)
                : m_repository.update(key, c);

        if (!error.isEmpty())
            return error;

        if (row < 0)
            m_model.addContact(c);
        else
            m_model.updateContact(row, c);
    }
    else
    {
        return {};
    }

    if (local)
        emit localChange(packet);
    else
        emit remoteApplied(key);

    return {};
}