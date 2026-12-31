#include "contactscontroller.h"
#include "contactstablemodel.h"

#include "common/contactvalidator.h"
#include "server/contactrepository.h"

#include <QDateTime>
#include <utility>

ContactsController::ContactsController(ContactsTableModel& model, ContactRepository& repository,
                                       QObject* parent)
    : QObject(parent), m_model(model), m_repository(repository)
{
    checkStoredContacts();
}

//------------------------------------------------------------------------------

QVariantList ContactsController::countries() const
{
    QVariantList result;
    for (const auto& rule : ContactValidator::countries())
    {
        result.append(QVariantMap{{"name", rule.label},
                                  {"code", static_cast<int>(rule.country)},
                                  {"prefixes", rule.prefixes}});
    }
    return result;
}

//------------------------------------------------------------------------------

int ContactsController::maxNameLength() const
{
    return ContactValidator::MaxNameLength;
}

//------------------------------------------------------------------------------

void ContactsController::checkStoredContacts()
{
    m_repairId.clear();
    m_repairMessage.clear();
    // Проверяем исходные имена до добавления суффиксов при конфликте.
    const auto versions = m_repository.snapshot();
    for (const auto& item : versions)
    {
        if (item.deleted)
            continue;
        const auto issue = ContactValidator::validate(item);
        if (!issue.isEmpty())
        {
            m_repairId = item.id;
            m_repairMessage = QStringLiteral("Синхронизация приостановлена. %1").arg(issue);
            break;
        }
    }
}

//------------------------------------------------------------------------------

int ContactsController::repairRow() const
{
    if (!m_repairId.isEmpty())
    {
        for (int i = 0; i < m_model.rowCount(); ++i)
        {
            const auto c = m_model.contactAt(i);
            if (c && c->id == m_repairId)
                return i;
        }
    }
    return -1;
}

//------------------------------------------------------------------------------

QVariantMap ContactsController::getContact(int row) const
{
    const auto c = m_model.contactAt(row);

    if (!c)
        return {};

    return {{"name", c->name}, {"phone", c->phone}, {"country", static_cast<int>(c->country)}};
}

//------------------------------------------------------------------------------

QString ContactsController::addContact(const QString& name, const QString& phone, int country)
{
    return updateContact({}, name, phone, country);
}

//------------------------------------------------------------------------------

QString ContactsController::updateContact(const QString& oldName, const QString& name,
                                          const QString& phone, int country)
{
    Contact c;
    c.name = name.trimmed();
    c.phone = phone.trimmed();
    c.country = static_cast<Country>(country);

    const int row = m_model.rowForName(oldName);
    if (!oldName.isEmpty())
    {
        const auto prev = m_model.contactAt(row);
        if (!prev)
            return QStringLiteral("Контакт больше не существует");
        c.id = prev->id;
    }

    if (oldName != c.name && m_model.rowForName(c.name) >= 0)
        return QStringLiteral("Контакт с таким именем уже существует");

    return apply({Packet::Upsert, c}, Origin::Local);
}

//------------------------------------------------------------------------------

QString ContactsController::removeContact(int row)
{
    const auto c = m_model.contactAt(row);
    if (!c)
        return QStringLiteral("Контакт не найден");

    return apply({Packet::Remove, *c}, Origin::Local);
}

//------------------------------------------------------------------------------

void ContactsController::applyRemote(quint64 session, const Packet& packet)
{
    const auto error = apply(packet, Origin::Remote);
    if (!error.isEmpty())
    {
        emit receiveFailed(session, error);
        emit syncError(error);
    }
}

//------------------------------------------------------------------------------

void ContactsController::prepareSnapshot(quint64 session)
{
    emit snapshotReady(session, m_repository.snapshot());
}

//------------------------------------------------------------------------------

void ContactsController::applySnapshot(quint64 session, const ContactBatch& batch)
{
    const auto before = m_repository.visible();
    bool accepted = false;
    const auto error = m_repository.mergeBatch(batch, accepted);
    if (!error.isEmpty())
    {
        emit receiveFailed(session, error);
        return;
    }

    if (accepted)
    {
        const auto& after = m_repository.visible();
        QStringList changed;
        for (const auto& old : before)
        {
            const auto it = after.constFind(old.name);
            if (it == after.cend() || it->id != old.id || it->writer != old.writer ||
                it->timestamp != old.timestamp || it->phone != old.phone || it->country != old.country)
                changed.append(old.name);
        }

        if (!changed.isEmpty() || before.size() != after.size())
        {
            QVector<Contact> rows;
            rows.reserve(after.size());
            for (const auto& item : after)
                rows.append(item);

            m_model.replaceContacts(std::move(rows));
            emit snapshotApplied(changed);
        }
    }

    emit snapshotSaved(session);
}

//------------------------------------------------------------------------------

QString ContactsController::apply(Packet packet, Origin origin)
{
    if (packet.kind != Packet::Upsert && packet.kind != Packet::Remove)
        return {};

    const bool local = origin == Origin::Local;
    auto& c = packet.person;
    c.deleted = packet.kind == Packet::Remove;
    if (local)
        c.timestamp = QDateTime::currentMSecsSinceEpoch();

    const auto before = m_repository.visible();
    bool accepted = false;
    const auto error = m_repository.merge(c, local, accepted);
    if (!error.isEmpty() || !accepted)
        return error;

    const auto& after = m_repository.visible();
    for (const auto& old : before)
    {
        if (!after.contains(old.name))
        {
            m_model.removeContact(m_model.rowForName(old.name));
            if (!local)
                emit remoteApplied(old.name);
        }
    }

    for (const auto& item : after)
    {
        const auto prev = before.constFind(item.name);
        if (prev == before.cend())
            m_model.addContact(item);
        else if (prev->id != item.id || prev->timestamp != item.timestamp ||
                 prev->writer != item.writer || prev->phone != item.phone ||
                 prev->country != item.country)
            m_model.updateContact(m_model.rowForName(item.name), item);
        else
            continue;

        if (!local)
            emit remoteApplied(item.name);
    }

    if (local)
    {
        emit localChange(packet);
        if (!m_repairId.isEmpty())
        {
            checkStoredContacts();
            emit repairChanged();
        }
    }

    return {};
}