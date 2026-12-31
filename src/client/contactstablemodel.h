#pragma once

#include <QAbstractTableModel>
#include <QVector>
#include <optional>

#include "common/contact.h"

class ContactsTableModel : public QAbstractTableModel
{
    Q_OBJECT

public:
    explicit ContactsTableModel(QObject* parent = nullptr);

    explicit ContactsTableModel(
        QVector<Contact> contacts,
        QObject* parent = nullptr);

    int rowCount(
        const QModelIndex& parent = QModelIndex()) const override;

    int columnCount(
        const QModelIndex& parent = QModelIndex()) const override;

    QVariant data(
        const QModelIndex& index,
        int role = Qt::DisplayRole) const override;

    QVariant headerData(
        int section,
        Qt::Orientation orientation,
        int role = Qt::DisplayRole) const override;

    void replaceContacts(QVector<Contact> contacts);

    void addContact(const Contact& contact);

    int rowForName(const QString& name) const;

    bool removeContact(int row);

    std::optional<Contact> contactAt(int row) const;

    bool updateContact(int row, const Contact& contact);

private:
    void notifyNumbers(int first);

    // До завершения структурного сигнала существующие ячейки хранят прежний номер.
    int m_firstShifted = 0;
    int m_numberOffset = 0;
    QVector<Contact> m_contacts;
};