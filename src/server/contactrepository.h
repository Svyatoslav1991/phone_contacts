#pragma once

#include "common/contact.h"

#include <QVector>

class DatabaseManager;

class ContactRepository
{
public:
    explicit ContactRepository(DatabaseManager& database);

    QString loadAll(QVector<Contact>& contacts) const;

    QString insert(const Contact& contact);

    QString update(
        const QString& oldName,
        const Contact& contact);

    QString remove(const QString& name);

private:
    DatabaseManager& m_database;
};