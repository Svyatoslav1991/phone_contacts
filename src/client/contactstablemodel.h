/// @file
#pragma once

#include <QAbstractTableModel>
#include <QVector>
#include <optional>

#include "common/contact.h"

/// @brief Сортированная проекция для Qt Quick TableView. Меняется контроллером после записи в SQLite.
/// @note Порядок задаёт сравнение имён без регистра, равенство разрешается точным сравнением.
class ContactsTableModel : public QAbstractTableModel
{
    Q_OBJECT

public:
    /// @brief Создаёт пустую таблицу для последующего заполнения.
    explicit ContactsTableModel(QObject* parent = nullptr);

    /// @brief Принимает во владение строки при запуске и упорядочивает их до подключения представлений.
    explicit ContactsTableModel(QVector<Contact> contacts, QObject* parent = nullptr);

    /// @brief Число активных контактов. Вложенные элементы отсутствуют.
    int rowCount(const QModelIndex& parent = QModelIndex()) const override;

    /// @brief Четыре столбца доступны только в корне плоской модели.
    int columnCount(const QModelIndex& parent = QModelIndex()) const override;

    /// @brief Выдаёт DisplayRole, включая локализованную страну и производный номер.
    QVariant data(const QModelIndex& index, int role = Qt::DisplayRole) const override;

    /// @brief Поставляет горизонтальные подписи HorizontalHeaderView.
    QVariant headerData(int section, Qt::Orientation orientation,
                        int role = Qt::DisplayRole) const override;

    /// @brief Сортирует снимок и заменяет строки одним сбросом, инвалидируя индексы.
    void replaceContacts(QVector<Contact> contacts);

    /// @brief Вставляет новую строку по порядку, затем уведомляет об изменении нумерации.
    void addContact(const Contact& contact);

    /// @brief Находит точный ключ отображаемой строки. При отсутствии возвращает -1.
    int rowForName(const QString& name) const;

    /// @brief При допустимом индексе удаляет строку и обновляет номера следующих контактов.
    bool removeContact(int row);

    /// @brief Возвращает копию или std::nullopt, чтобы редактор не хранил ссылку на перемещаемый
    /// элемент.
    std::optional<Contact> contactAt(int row) const;

    /// @brief Принимает изменение без переименования. Смена ключа требует удаления и вставки для
    /// сортировки.
    bool updateContact(int row, const Contact& contact);

private:
    /// @brief Обновляет DisplayRole после структурного сигнала, включая зависимые фильтры.
    void notifyNumbers(int first);

    // До завершения структурного сигнала существующие ячейки хранят прежний номер.
    /// @brief Первая ранее существовавшая строка, получающая новый номер.
    int m_firstShifted = 0;
    /// @brief Компенсация сдвига на время rowsInserted или rowsRemoved.
    int m_numberOffset = 0;
    /// @brief Собственная отсортированная копия видимых версий.
    QVector<Contact> m_contacts;
};