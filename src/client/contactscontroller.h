#pragma once

#include "network/protocol.h"

#include <QObject>
#include <QStringList>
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

    void applyRemote(quint64 session, const Packet& packet);
    void prepareSnapshot(quint64 session);
    void applySnapshot(quint64 session, const ContactBatch& batch);

signals:
    void localChange(Packet packet);
    void snapshotReady(quint64 session, ContactBatch batch);
    void snapshotSaved(quint64 session);
    void receiveFailed(quint64 session, QString error);
    void snapshotApplied(QStringList changedNames);

    void remoteApplied(QString key);

    void syncError(QString message);

private:
    enum class Origin
    {
        Local,
        Remote
    };

    QString apply(Packet packet, Origin origin);

    ContactsTableModel& m_model;

    ContactRepository& m_repository;
};