#include "contactrepository.h"
#include "common/contactvalidator.h"
#include "databasemanager.h"
#include "network/protocol.h"

#include <QSet>
#include <QSqlError>
#include <QSqlQuery>
#include <QUuid>
#include <QVariant>
#include <algorithm>
#include <tuple>
#include <utility>

namespace
{

/// @brief Связывает только поля совместимой таблицы, сохраняя числовой тип страны.
void bindContact(QSqlQuery& query, const Contact& contact)
{
    query.bindValue(QStringLiteral(":name"), contact.name);
    query.bindValue(QStringLiteral(":phone"), contact.phone);
    query.bindValue(QStringLiteral(":country"), static_cast<int>(contact.country));
    query.bindValue(QStringLiteral(":timestamp"), contact.timestamp);
}

//------------------------------------------------------------------------------

/// @brief Ноль изменённых строк означает расхождение проекции с SQLite и требует отката.
QString executeChange(QSqlQuery& query)
{
    if (!query.exec())
        return query.lastError().text();

    if (query.numRowsAffected() != 1)
    {
        return QStringLiteral("Запись не найдена или не была изменена");
    }

    return {};
}

} // namespace

//------------------------------------------------------------------------------

ContactRepository::ContactRepository(DatabaseManager& database) : m_database(database)
{
}

//------------------------------------------------------------------------------

QString ContactRepository::loadLegacy(QVector<Contact>& contacts) const
{
    QSqlQuery query(m_database.database());

    if (!query.exec(
            QStringLiteral("SELECT name, phone, country, timestamp, typeof(timestamp), typeof(country) "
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
        contact.country = static_cast<Country>(query.value(2).toInt());
        contact.timestamp = query.value(3).toLongLong(&timestampOk);

        if (!timestampOk || query.value(4).toString() != "integer" ||
            query.value(5).toString() != "integer" || contact.timestamp < 0 ||
            contact.timestamp > ContactValidator::MaxTimestamp ||
            !ContactValidator::validateStored(contact).isEmpty())
        {
            return QStringLiteral("В базе обнаружена некорректная запись");
        }

        loaded.append(contact);
    }

    if (query.lastError().isValid())
        return query.lastError().text();

    contacts.swap(loaded);

    return {};
}

//------------------------------------------------------------------------------

QString ContactRepository::insert(const Contact& contact)
{
    QSqlQuery query(m_database.database());

    if (!query.prepare(QStringLiteral("INSERT INTO contacts "
                                      "(name, phone, country, timestamp) "
                                      "VALUES (:name, :phone, :country, :timestamp)")))
    {
        return query.lastError().text();
    }

    bindContact(query, contact);

    return executeChange(query);
}

//------------------------------------------------------------------------------

QString ContactRepository::update(const QString& oldName, const Contact& contact)
{
    QSqlQuery query(m_database.database());

    if (!query.prepare(QStringLiteral("UPDATE contacts SET "
                                      "name = :name, "
                                      "phone = :phone, "
                                      "country = :country, "
                                      "timestamp = :timestamp "
                                      "WHERE name = :oldName")))
    {
        return query.lastError().text();
    }

    bindContact(query, contact);
    query.bindValue(QStringLiteral(":oldName"), oldName);

    return executeChange(query);
}

//------------------------------------------------------------------------------

QString ContactRepository::remove(const QString& name)
{
    QSqlQuery query(m_database.database());

    if (!query.prepare(QStringLiteral("DELETE FROM contacts WHERE name = :name")))
    {
        return query.lastError().text();
    }

    query.bindValue(QStringLiteral(":name"), name);

    return executeChange(query);
}

namespace
{
using Map = ContactRepository::Map;

/// @brief Лексикографический порядок одинаков на обеих сторонах. При равной метке удаление побеждает,
/// следующие поля однозначно разрешают ничью.
bool newer(const Contact& a, const Contact& b)
{
    return std::tie(a.timestamp, a.deleted, a.writer, a.name, a.phone, a.country, a.id) >
           std::tie(b.timestamp, b.deleted, b.writer, b.name, b.phone, b.country, b.id);
}

//------------------------------------------------------------------------------

/// @brief Одинаковое исходное имя на двух копиях даёт один UUID v5. Счётчик позволяет создать запись
/// заново после удаления без повторного использования UUID.
QString nextId(const Map& versions, const QString& name)
{
    const QUuid ns("{86625aa7-dee2-42ca-8893-e30063a1b08b}");
    for (int i = 0;; ++i)
    {
        const auto key = QByteArray::number(i) + ':' + name.toUtf8();
        const auto id = QUuid::createUuidV5(ns, key).toString(QUuid::WithoutBraces);
        if (!versions.contains(id))
            return id;
    }
}

//------------------------------------------------------------------------------

/// @brief Резервирует все исходные имена до выдачи суффиксов. Если уже есть «А (2)», второй контакт «А»
/// получит «А (3)». Журнал не меняется.
Map project(const Map& versions)
{
    QVector<Contact> active;
    QSet<QString> reserved;
    for (const auto& c : versions)
    {
        if (!c.deleted)
        {
            active.append(c);
            reserved.insert(c.name);
        }
    }

    std::sort(active.begin(), active.end(), newer);
    Map result;
    for (auto c : active)
    {
        const QString base = c.name;
        if (result.contains(base))
        {
            int n = 2;
            do
            {
                c.name = base + " (" + QString::number(n++) + ")";
            } while (reserved.contains(c.name) || result.contains(c.name));
        }
        result.insert(c.name, c);
    }
    return result;
}

//------------------------------------------------------------------------------

/// @brief Фиксирует обе таблицы вместе. При отказе записи или commit откатывает транзакцию и возвращает
/// первую ошибку.
template <class F> QString transaction(QSqlDatabase db, F work)
{
    if (!db.transaction())
        return db.lastError().text();

    QString error = work();
    if (error.isEmpty() && !db.commit())
        error = db.lastError().text();
    if (!error.isEmpty())
        db.rollback();
    return error;
}
} // namespace

//------------------------------------------------------------------------------

QString ContactRepository::writeVersion(const Contact& c)
{
    QSqlQuery q(m_database.database());
    if (!q.prepare("INSERT OR REPLACE INTO contact_versions "
                   "(id,writer,stamp,deleted,name,phone,country) VALUES (?,?,?,?,?,?,?)"))
        return q.lastError().text();

    q.addBindValue(c.id);
    q.addBindValue(c.writer);
    q.addBindValue(c.timestamp);
    q.addBindValue(c.deleted ? 1 : 0);
    q.addBindValue(c.name);
    q.addBindValue(c.phone);
    q.addBindValue(static_cast<int>(c.country));
    return q.exec() ? QString() : q.lastError().text();
}

//------------------------------------------------------------------------------

QString ContactRepository::loadAll(QVector<Contact>& contacts)
{
    qint64 clock = 0;
    auto db = m_database.database();
    QVector<Contact> rows;
    const auto error = loadLegacy(rows);
    if (!error.isEmpty())
        return error;

    if (!db.tables().contains("contact_versions"))
    {
        const QString migration = transaction(db, [&]() -> QString {
            QSqlQuery q(db);
            if (!q.exec("CREATE TABLE contact_versions (id TEXT PRIMARY KEY NOT NULL,"
                        "writer TEXT NOT NULL, stamp INTEGER NOT NULL, deleted INTEGER NOT NULL,"
                        "name TEXT, phone TEXT, country INTEGER)"))
                return q.lastError().text();

            for (auto c : rows)
            {
                c.id = nextId({}, c.name);
                c.writer = c.id;
                const auto e = writeVersion(c);
                if (!e.isEmpty())
                    return e;
            }
            return {};
        });
        if (!migration.isEmpty())
            return migration;
    }

    QSqlQuery q(db);
    if (!q.exec("SELECT id,writer,stamp,deleted,name,phone,country, "
                "typeof(stamp),typeof(deleted),typeof(country) FROM contact_versions"))
        return q.lastError().text();

    Map versions;
    while (q.next())
    {
        Contact c;
        c.id = q.value(0).toString();
        c.writer = q.value(1).toString();
        c.timestamp = q.value(2).toLongLong();
        c.deleted = q.value(3).toBool();
        c.name = q.value(4).toString();
        c.phone = q.value(5).toString();
        c.country = static_cast<Country>(q.value(6).toInt());
        if (QUuid(c.id).isNull() || QUuid(c.writer).isNull() || q.value(7).toString() != "integer" ||
            q.value(8).toString() != "integer" ||
            (q.value(3).toLongLong() != 0 && q.value(3).toLongLong() != 1) ||
            (!c.deleted && q.value(9).toString() != "integer") || c.timestamp < 0 ||
            c.timestamp > ContactValidator::MaxTimestamp ||
            (!c.deleted && !ContactValidator::validateStored(c).isEmpty()))
            return QStringLiteral("Некорректная версия контакта");

        versions.insert(c.id, c);
        clock = qMax(clock, c.timestamp);
    }
    if (q.lastError().isValid())
        return q.lastError().text();

    auto visible = project(versions);
    const QString mismatch = QStringLiteral("Таблицы contacts и contact_versions расходятся");
    if (rows.size() != visible.size())
        return mismatch;

    for (auto& row : rows)
    {
        const auto c = visible.value(row.name);
        if (c.id.isEmpty() || c.phone != row.phone || c.country != row.country ||
            c.timestamp != row.timestamp)
            return mismatch;
        row = c;
    }

    // Публикуем новое состояние только после сверки обеих таблиц.
    m_versions.swap(versions);
    m_visible.swap(visible);
    m_clock = clock;
    if (m_writer.isEmpty())
        m_writer = QUuid::createUuid().toString(QUuid::WithoutBraces);
    contacts.swap(rows);
    return {};
}

//------------------------------------------------------------------------------

QString ContactRepository::merge(Contact& c, bool local, bool& accepted)
{
    accepted = false;
    if (local)
    {
        if (c.id.isEmpty())
            c.id = nextId(m_versions, c.name);
        c.writer = m_writer;
        c.timestamp = qMax(c.timestamp, m_clock + 1);
        if (c.timestamp > ContactValidator::MaxTimestamp)
            return QStringLiteral("Превышен диапазон timestamp");
    }
    if (c.deleted)
    {
        c.name.clear();
        c.phone.clear();
        c.country = Country::Russia;
    }

    if (local)
    {
        if (!c.deleted)
        {
            // Суффикс « (2)» добавляет проекция при конфликте имён.
            // При правке телефона не отправляем длинный служебный суффикс.
            if (c.name.size() > ContactValidator::MaxNameLength)
            {
                const auto shown = m_visible.constFind(c.name);
                const auto original = m_versions.constFind(c.id);
                if (shown != m_visible.cend() && shown->id == c.id && original != m_versions.cend())
                    c.name = original->name;
            }
        }
        if (Protocol::frame({c.deleted ? Packet::Remove : Packet::Upsert, c}).isEmpty())
            return QStringLiteral("Запись превышает размер сетевого пакета");
    }

    return mergeBatch({c}, accepted);
}

//------------------------------------------------------------------------------

QVector<Contact> ContactRepository::snapshot() const
{
    QVector<Contact> result;
    result.reserve(m_versions.size());
    for (const auto& item : m_versions)
        result.append(item);
    return result;
}

//------------------------------------------------------------------------------

QString ContactRepository::mergeBatch(const QVector<Contact>& incoming, bool& accepted)
{
    accepted = false;
    Map versions = m_versions;
    QSet<QString> changed;
    qint64 clock = m_clock;

    for (const auto& c : incoming)
    {
        if (QUuid(c.id).isNull() || QUuid(c.writer).isNull() || c.timestamp < 0 ||
            c.timestamp > ContactValidator::MaxTimestamp)
            return QStringLiteral("Некорректная версия контакта");
        if (!c.deleted)
        {
            const auto issue = ContactValidator::validate(c);
            if (!issue.isEmpty())
                return issue;
        }
        const auto it = versions.constFind(c.id);
        if (it != versions.cend() && !newer(c, it.value()))
            continue;

        versions.insert(c.id, c);
        changed.insert(c.id);
        clock = qMax(clock, c.timestamp);
    }

    if (changed.isEmpty())
        return {};

    const auto next = project(versions);

    const QString error = transaction(m_database.database(), [&]() -> QString {
        QString e;
        for (const auto& id : std::as_const(changed))
        {
            e = writeVersion(versions.value(id));
            if (!e.isEmpty())
                return e;
        }

        for (const auto& old : std::as_const(m_visible))
        {
            if (!next.contains(old.name))
            {
                e = remove(old.name);
                if (!e.isEmpty())
                    return e;
            }
        }
        for (const auto& item : next)
        {
            const auto prev = m_visible.constFind(item.name);
            if (prev == m_visible.cend())
                e = insert(item);
            else if (prev->timestamp != item.timestamp || prev->phone != item.phone ||
                     prev->country != item.country)
                e = update(item.name, item);

            if (!e.isEmpty())
                return e;
        }
        return {};
    });

    if (!error.isEmpty())
        return error;

    m_clock = clock;
    m_versions.swap(versions);
    m_visible = next;
    accepted = true;
    return {};
}