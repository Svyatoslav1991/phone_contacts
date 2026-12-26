#pragma once

#include <QObject>
#include <QString>

class ContactsTableModel;

class ContactsController : public QObject
{
    Q_OBJECT

public:
    explicit ContactsController(
        ContactsTableModel& model,
        QObject* parent = nullptr);

    Q_INVOKABLE QString addContact(
        const QString& name,
        const QString& phone,
        int country);

    Q_INVOKABLE bool removeContact(int row);

private:
    ContactsTableModel& m_model;
};