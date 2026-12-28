#pragma once

#include <QObject>
#include <QString>
#include <QVariantMap>

class ContactsTableModel;
class ContactRepository;

class ContactsController : public QObject
{
    Q_OBJECT

public:
    explicit ContactsController(
        ContactsTableModel& model,
        ContactRepository& repository,
        QObject* parent = nullptr);

    Q_INVOKABLE QString addContact(
        const QString& name,
        const QString& phone,
        int country);

    Q_INVOKABLE QString removeContact(int row);

    Q_INVOKABLE QVariantMap getContact(int row) const;

    Q_INVOKABLE QString updateContact(
        int row,
        const QString& name,
        const QString& phone,
        int country);

private:
    ContactsTableModel& m_model;
    ContactRepository& m_repository;
};