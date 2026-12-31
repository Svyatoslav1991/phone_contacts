#include "databasemanager.h"

#include <QSqlError>
#include <QSqlQuery>
#include <QUuid>

DatabaseManager::DatabaseManager()
    : m_database(QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), QUuid::createUuid().toString()))
{
}

//------------------------------------------------------------------------------

DatabaseManager::~DatabaseManager()
{
    const QString name = m_database.connectionName();

    m_database.close();
    m_database = QSqlDatabase();

    QSqlDatabase::removeDatabase(name);
}

//------------------------------------------------------------------------------

QString DatabaseManager::open(const QString& path)
{
    if (!m_database.isValid())
        return QStringLiteral("Недоступен драйвер SQLite (QSQLITE)");

    if (m_database.isOpen())
        return QStringLiteral("База данных уже открыта");

    m_database.setDatabaseName(path);

    if (!m_database.open())
        return m_database.lastError().text();

    QSqlQuery query(m_database);

    if (!query.exec(QStringLiteral("CREATE TABLE IF NOT EXISTS contacts ("
                                   "name TEXT PRIMARY KEY NOT NULL, "
                                   "phone TEXT NOT NULL, "
                                   "country INTEGER NOT NULL, "
                                   "timestamp INTEGER NOT NULL)")))
    {
        return query.lastError().text();
    }

    return {};
}