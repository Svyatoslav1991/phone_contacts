#include "contactstablemodel.h"

#include <utility>

ContactsTableModel::ContactsTableModel(QObject* parent)
    : QAbstractTableModel(parent)
{
}

ContactsTableModel::ContactsTableModel(
    QVector<Contact> contacts,
    QObject* parent)
    : QAbstractTableModel(parent)
    , m_contacts(std::move(contacts))
{
}

int ContactsTableModel::rowCount(const QModelIndex& parent) const
{
    if (parent.isValid())
        return 0;

    return m_contacts.size();
}

int ContactsTableModel::columnCount(const QModelIndex& parent) const
{
    if (parent.isValid())
        return 0;

    return 4;
}

QVariant ContactsTableModel::data(
    const QModelIndex& index, int role) const
{
    if (!index.isValid() ||
        index.row() < 0 ||
        index.row() >= m_contacts.size())
    {
        return QVariant();
    }

    if (role != Qt::DisplayRole)
        return QVariant();

    const Contact& contact = m_contacts.at(index.row());

    switch (index.column())
    {
    case 0:
        return index.row() + 1;

    case 1:
        switch (contact.country)
        {
        case Country::Russia:
            return QStringLiteral("Россия");
        case Country::USA:
            return QStringLiteral("США");
        case Country::Ukraine:
            return QStringLiteral("Украина");
        }
        return QVariant();

    case 2:
        return contact.name;

    case 3:
        return contact.phone;

    default:
        return QVariant();
    }
}

QVariant ContactsTableModel::headerData(
    int section,
    Qt::Orientation orientation,
    int role) const
{
    if (role != Qt::DisplayRole)
        return QVariant();

    if (orientation == Qt::Horizontal)
    {
        switch (section)
        {
        case 0:
            return QStringLiteral("№");

        case 1:
            return QStringLiteral("Страна");

        case 2:
            return QStringLiteral("Наименование");

        case 3:
            return QStringLiteral("Телефон");
        }
    }

    return QVariant();
}

void ContactsTableModel::replaceContacts(QVector<Contact> contacts)
{
    beginResetModel();
    m_contacts.swap(contacts);
    endResetModel();
}

void ContactsTableModel::addContact(const Contact& contact)
{
    const int row = rowCount();

    beginInsertRows(QModelIndex(), row, row);

    m_contacts.append(contact);

    endInsertRows();
}

int ContactsTableModel::rowForName(
    const QString& name) const
{
    for (int row = 0; row < rowCount(); ++row)
    {
        if (m_contacts.at(row).name == name)
            return row;
    }

    return -1;
}

bool ContactsTableModel::removeContact(int row)
{
    if (row < 0 || row >= m_contacts.size())
        return false;

    beginRemoveRows(QModelIndex(), row, row);

    m_contacts.removeAt(row);

    endRemoveRows();

    return true;
}

std::optional<Contact> ContactsTableModel::contactAt(int row) const
{
    if (row < 0 || row >= m_contacts.size())
        return std::nullopt;

    return m_contacts.at(row);
}

bool ContactsTableModel::updateContact(
    int row,
    const Contact& contact)
{
    if (row < 0 || row >= m_contacts.size())
        return false;

    m_contacts[row] = contact;

    emit dataChanged(
        index(row, 1),
        index(row, 3),
        {Qt::DisplayRole}
        );

    return true;
}