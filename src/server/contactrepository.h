#pragma once

#include "common/contact.h"
#include <QMap>
#include <QVector>

class DatabaseManager;

class ContactRepository
{
public:
    using Map = QMap<QString, Contact>;

    explicit ContactRepository(DatabaseManager& database);
    QString loadAll(QVector<Contact>& contacts);
    QString merge(Contact& c, bool local, bool& accepted);
    QVector<Contact> snapshot() const;
    QString mergeBatch(const QVector<Contact>& incoming, bool& accepted);
    const Map& visible() const { return m_visible; }

private:
    QString loadLegacy(QVector<Contact>& contacts) const;
    QString writeVersion(const Contact& c);
    QString insert(const Contact& contact);
    QString remove(const QString& name);
    QString update(const QString& oldName, const Contact& contact);

    DatabaseManager& m_database;
    Map m_versions;
    Map m_visible;
    QString m_writer;
    qint64 m_clock = 0;
};