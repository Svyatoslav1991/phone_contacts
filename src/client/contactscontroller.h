#pragma once

#include "network/protocol.h"

#include <QObject>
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

    Q_INVOKABLE QString updateContact(
        const QString& oldName,
        const QString& name,
        const QString& phone,
        int country);

    Q_INVOKABLE QString removeContact(int row);

    Q_INVOKABLE QVariantMap getContact(int row) const;

    void applyRemote(const Packet& packet);

signals:
    void localChange(Packet packet);

    void remoteApplied(QString key);

    void syncError(QString message);

private:
    enum class Origin
    {
        Local,
        Remote
    };

    QString apply(
        const Packet& packet,
        Origin origin);

    ContactsTableModel& m_model;

    ContactRepository& m_repository;
};