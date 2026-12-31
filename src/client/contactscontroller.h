/// @file
#pragma once

#include "network/protocol.h"

#include <QObject>
#include <QStringList>
#include <QVariantMap>

class ContactsTableModel;
class ContactRepository;

/// @brief Координирует команды QML, сохранение в SQLite и обновление модели в GUI-потоке.
/// Только успешно сохранённая локальная правка порождает localChange. Удалённые версии не отправляются
/// обратно как новые правки.
class ContactsController : public QObject
{
    Q_OBJECT
    /// @brief Справочник с ключами name, code и prefixes для обоих редакторов.
    Q_PROPERTY(QVariantList countries READ countries CONSTANT)
    /// @brief Ограничение ввода до добавления суффиксов при конфликте.
    Q_PROPERTY(int maxNameLength READ maxNameLength CONSTANT)
    /// @brief Причина временной блокировки синхронизации старых данных.
    Q_PROPERTY(QString repairMessage READ repairMessage NOTIFY repairChanged)

public:
    /// @brief Заимствует загруженные модель и репозиторий на весь срок жизни контроллера.
    explicit ContactsController(ContactsTableModel& model, ContactRepository& repository,
                                QObject* parent = nullptr);

    /// @brief Адаптирует общий справочник правил для ComboBox.
    QVariantList countries() const;
    /// @brief Возвращает предел имени в единицах UTF-16.
    int maxNameLength() const;
    /// @brief Пустая строка означает готовность хранимых версий к обмену.
    QString repairMessage() const { return m_repairMessage; }
    /// @brief Заново находит ошибочную запись по UUID после сортировки или возвращает -1.
    Q_INVOKABLE int repairRow() const;

    /// @brief Нормализует края полей и проверяет уникальность. Возвращает текст ошибки или пустую
    /// строку.
    Q_INVOKABLE QString addContact(const QString& name, const QString& phone, int country);

    /// @brief Создаёт или изменяет запись без смены её UUID при переименовании.
    /// @param oldName Исходный ключ или пустая строка при добавлении.
    /// @param name Новое наименование.
    /// @param phone Полный номер с префиксом.
    /// @param country Код Country из справочника.
    /// @return Пустая строка при успехе либо сообщение для редактора.
    Q_INVOKABLE QString updateContact(const QString& oldName, const QString& name, const QString& phone,
                                      int country);

    /// @brief Создаёт версию удаления по строке исходной модели. Возвращает текст ошибки при отказе.
    Q_INVOKABLE QString removeContact(int row);

    /// @brief Возвращает поля для редактирования или пустую карту при устаревшем индексе.
    Q_INVOKABLE QVariantMap getContact(int row) const;

    /// @brief Применяет пакет без сетевого эха. При отказе уведомляет интерфейс и отправителя задания.
    void applyRemote(quint64 session, const Packet& packet);
    /// @brief Копирует версии в GUI-потоке для указанного сеанса.
    void prepareSnapshot(quint64 session);
    /// @brief Применяет весь набор одной транзакцией и подтверждает даже повтор без изменений.
    void applySnapshot(quint64 session, const ContactBatch& batch);

signals:
    /// @brief Требуется повторно проверить возможность запуска сети и строку для исправления.
    void repairChanged();
    /// @brief Сохранённую локальную версию можно отправить второй копии.
    void localChange(Packet packet);
    /// @brief Готова независимая копия данных для сетевого потока.
    void snapshotReady(quint64 session, ContactBatch batch);
    /// @brief Транзакция завершена, можно подтвердить приём указанному сеансу.
    void snapshotSaved(quint64 session);
    /// @brief Ошибка требует закрытия сеанса без отправки ACK.
    void receiveFailed(quint64 session, QString error);
    /// @brief Список прежних ключей, для которых открытые черновики потеряли актуальность.
    void snapshotApplied(QStringList changedNames);

    /// @brief Указывает затронутый ключ для сброса выбора и защиты открытого редактора.
    void remoteApplied(QString key);

    /// @brief Диагностика отказа сохранения отдельного сетевого пакета.
    void syncError(QString message);

private:
    /// @brief Ищет первое нарушение в исходных версиях до формирования конфликтных суффиксов.
    void checkStoredContacts();
    /// @brief Причина приостановки сети, отображаемая внизу окна.
    QString m_repairMessage;
    /// @brief UUID для поиска строки независимо от её текущей позиции.
    QString m_repairId;

    /// @brief Различает назначение локальной версии и сохранение метаданных партнёра.
    enum class Origin
    {
        /// @brief Команда редактора, требующая рассылки после фиксации.
        Local,
        /// @brief Уже версионированная команда партнёра.
        Remote
    };

    /// @brief Вычисляет изменения по разнице проекций до и после фиксации одной версии.
    QString apply(Packet packet, Origin origin);

    /// @brief Заимствованная модель исходных строк, без фильтра.
    ContactsTableModel& m_model;

    /// @brief Единственный источник согласованного состояния после записи.
    ContactRepository& m_repository;
};