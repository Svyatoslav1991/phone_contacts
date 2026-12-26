#include "contactscontroller.h"
#include "contactstablemodel.h"
#include "common/contactvalidator.h"

#include <QDateTime>

ContactsController::ContactsController(
    ContactsTableModel& model,
    QObject* parent)
    : QObject(parent)
    , m_model(model)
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

    m_model.addContact(contact);

    return QString();
}

bool ContactsController::removeContact(int row)
{
    return m_model.removeContact(row);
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

    if (!m_model.updateContact(row, contact))
        return QStringLiteral("Не удалось изменить контакт");

    return {};
}