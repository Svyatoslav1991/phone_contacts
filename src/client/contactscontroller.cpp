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

QString ContactsController::addContact(
    const QString& name,
    const QString& phone,
    int country)
{
    Contact contact;

    contact.name = name.trimmed();
    contact.phone = phone.trimmed();
    contact.country = static_cast<Country>(country);
    contact.timestamp = QDateTime::currentMSecsSinceEpoch();

    const QString error = ContactValidator::validate(contact);

    if (!error.isEmpty())
        return error;

    if (m_model.containsContact(contact.name))
    {
        return QStringLiteral("Контакт с таким именем уже существует");
    }

    const QString insertError =
        m_repository.insert(contact);

    if (!insertError.isEmpty())
        return insertError;

    m_model.addContact(contact);

    return QString();
}

QString ContactsController::removeContact(int row)
{
    const auto contact = m_model.contactAt(row);

    if (!contact)
        return QStringLiteral("Контакт не найден");

    const QString error =
        m_repository.remove(contact->name);

    if (!error.isEmpty())
        return error;

    m_model.removeContact(row);

    return {};
}

QVariantMap ContactsController::getContact(int row) const
{
    const auto contact = m_model.contactAt(row);

    if (!contact)
        return {};

    return {
        {QStringLiteral("name"), contact->name},
        {QStringLiteral("phone"), contact->phone},
        {QStringLiteral("country"), static_cast<int>(contact->country)}
    };
}

QString ContactsController::updateContact(
    int row,
    const QString& name,
    const QString& phone,
    int country)
{
    const auto oldContact = m_model.contactAt(row);

    if (!oldContact)
        return QStringLiteral("Контакт не найден");

    Contact contact;

    contact.name = name.trimmed();
    contact.phone = phone.trimmed();
    contact.country = static_cast<Country>(country);
    contact.timestamp = QDateTime::currentMSecsSinceEpoch();

    const QString error = ContactValidator::validate(contact);

    if (!error.isEmpty())
        return error;

    if (contact.name != oldContact->name &&
        m_model.containsContact(contact.name))
    {
        return QStringLiteral(
            "Контакт с таким именем уже существует");
    }

    const QString updateError =
        m_repository.update(oldContact->name, contact);

    if (!updateError.isEmpty())
        return updateError;

    m_model.updateContact(row, contact);

    return {};
}