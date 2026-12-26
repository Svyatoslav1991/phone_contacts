#include "contactscontroller.h"
#include "contactstablemodel.h"

#include <QDateTime>

ContactsController::ContactsController(
    ContactsTableModel& model,
    QObject* parent)
    : QObject(parent)
    , m_model(model)
{
}

void ContactsController::addContact(
    const QString& name,
    const QString& phone,
    int country)
{
    Contact contact;

    contact.name = name;
    contact.phone = phone;
    contact.country = static_cast<Country>(country);
    contact.timestamp = QDateTime::currentMSecsSinceEpoch();

    m_model.addContact(contact);
}