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