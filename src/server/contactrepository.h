/// @file
#pragma once

#include "common/contact.h"
#include <QMap>
#include <QVector>

class DatabaseManager;

/// @brief Согласует журнал версий с доступной для чтения таблицей контактов.
/// Репозиторий работает в потоке своего DatabaseManager. Операции над версиями и видимыми строками
/// образуют одну транзакцию. Вместе с моделью кэш меняется только после успешной фиксации.
class ContactRepository
{
public:
    /// @brief Индекс по UUID для журнала или по уникальному имени для проекции.
    using Map = QMap<QString, Contact>;

    /// @brief Заимствует менеджер, который должен пережить репозиторий.
    explicit ContactRepository(DatabaseManager& database);
    /// @brief Загружает и сверяет обе таблицы. При первом запуске переносит старые строки в таблицу
    /// версий.
    /// @param[out] contacts Видимые записи. При отказе сохраняют предыдущее значение.
    /// @return Пустая строка при успехе или причина остановки запуска.
    QString loadAll(QVector<Contact>& contacts);
    /// @brief Обрабатывает одно изменение с учётом его происхождения.
    /// @param[in,out] c Локальной версии назначаются UUID, автор и возрастающее время.
    /// @param local Для удалённой версии сохраняются исходные метаданные.
    /// @param[out] accepted Истина только для сохранённого изменения.
    /// @return Текст ошибки или пустая строка, включая пропуск старой версии.
    QString merge(Contact& c, bool local, bool& accepted);
    /// @brief Копирует журнал вместе с удалениями для обмена без доступа сетевого потока к SQL.
    QVector<Contact> snapshot() const;
    /// @brief Выбирает победителя для каждого UUID и атомарно применяет разницу проекций.
    /// @param incoming Полный кадрированный набор без служебных пакетов.
    /// @param[out] accepted Ложь при ошибке и при повторе уже известных данных.
    /// @return Диагностика первой ошибки, при успехе пустая строка.
    /// @see visible()
    QString mergeBatch(const QVector<Contact>& incoming, bool& accepted);
    /// @brief Заимствованная проекция после последнего успешного чтения или коммита.
    const Map& visible() const { return m_visible; }

private:
    /// @brief Читает исходную таблицу и проверяет типы до миграции, чтобы SQLite не округлил
    /// повреждённые метки.
    QString loadLegacy(QVector<Contact>& contacts) const;
    /// @brief Заменяет только выигравшую версию по UUID в текущей транзакции.
    QString writeVersion(const Contact& c);
    /// @brief Добавляет отсутствующее имя в проекцию contacts.
    QString insert(const Contact& contact);
    /// @brief Удаляет исчезнувшее имя из проекции, сохраняя историю в contact_versions.
    QString remove(const QString& name);
    /// @brief Обновляет ровно одну существующую строку проекции, контролируя число затронутых записей.
    QString update(const QString& oldName, const Contact& contact);

    /// @brief Соединение принадлежит вызывающему коду.
    DatabaseManager& m_database;
    /// @brief Последняя версия каждого UUID, включая удаления.
    Map m_versions;
    /// @brief Проекция без удалённых записей с детерминированными именами.
    Map m_visible;
    /// @brief Идентификатор локального автора в пределах жизни репозитория.
    QString m_writer;
    /// @brief Максимальная принятая метка для упорядочения локальных изменений.
    qint64 m_clock = 0;
};