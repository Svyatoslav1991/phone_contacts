#include "contactrepository.h"
#include "databasemanager.h"
#include "common/contactvalidator.h"

#include <QSqlError>
#include <QSqlQuery>
#include <QVariant>

namespace
{

void bindContact(QSqlQuery& query, const Contact& contact)
{
    query.bindValue(QStringLiteral(":name"),
                    contact.name);

    query.bindValue(QStringLiteral(":phone"),
                    contact.phone);

    query.bindValue(QStringLiteral(":country"),
                    static_cast<int>(contact.country));

    query.bindValue(QStringLiteral(":timestamp"),
                    contact.timestamp);
}

QString executeChange(QSqlQuery& query)
{
    if (!query.exec())
        return query.lastError().text();

    if (query.numRowsAffected() != 1)
    {
        return QStringLiteral(
            "Запись не найдена или не была изменена");
    }

    return {};
}

}

ContactRepository::ContactRepository(DatabaseManager& database)
    : m_database(database)
{
}

QString ContactRepository::loadAll(
    QVector<Contact>& contacts) const
{
    QSqlQuery query(m_database.database());

    if (!query.exec(QStringLiteral(
            "SELECT name, phone, country, timestamp "
            "FROM contacts ORDER BY rowid")))
    {
        return query.lastError().text();
    }

    QVector<Contact> loaded;

    while (query.next())
    {
        bool timestampOk = false;

        Contact contact;

        contact.name = query.value(0).toString();

        contact.phone = query.value(1).toString();

        contact.country =
            static_cast<Country>(query.value(2).toInt());

        contact.timestamp =
            query.value(3).toLongLong(&timestampOk);

        if (!timestampOk ||
            !ContactValidator::validate(contact).isEmpty())
        {
            return QStringLiteral(
                "В базе обнаружена некорректная запись");
        }

        loaded.append(contact);
    }

    if (query.lastError().isValid())
        return query.lastError().text();

    contacts.swap(loaded);

    return {};
}

QString ContactRepository::insert(const Contact& contact)
{
    QSqlQuery query(m_database.database());

    if (!query.prepare(QStringLiteral(
            "INSERT INTO contacts "
            "(name, phone, country, timestamp) "
            "VALUES (:name, :phone, :country, :timestamp)")))
    {
        return query.lastError().text();
    }

    bindContact(query, contact);

    return executeChange(query);
}

QString ContactRepository::update(
    const QString& oldName,
    const Contact& contact)
{
    QSqlQuery query(m_database.database());

    if (!query.prepare(QStringLiteral(
            "UPDATE contacts SET "
            "name = :name, "
            "phone = :phone, "
            "country = :country, "
            "timestamp = :timestamp "
            "WHERE name = :oldName")))
    {
        return query.lastError().text();
    }

    bindContact(query, contact);

    query.bindValue(
        QStringLiteral(":oldName"),
        oldName);

    return executeChange(query);
}

QString ContactRepository::remove(const QString& name)
{
    QSqlQuery query(m_database.database());

    if (!query.prepare(QStringLiteral(
            "DELETE FROM contacts WHERE name = :name")))
    {
        return query.lastError().text();
    }

    query.bindValue(QStringLiteral(":name"), name);

    return executeChange(query);
}