#pragma once

#include <QSqlDatabase>

class DatabaseManager
{
public:
    DatabaseManager();
    ~DatabaseManager();

    QString open(const QString& path);

    const QSqlDatabase& database() const
    {
        return m_database;
    }

private:
    Q_DISABLE_COPY(DatabaseManager)

    QSqlDatabase m_database;
};