#include "contactstablemodel.h"

#include "common/contactvalidator.h"
#include <algorithm>
#include <utility>

namespace
{
/// @brief Строгий порядок даже для имён, отличающихся только регистром.
bool byName(const Contact& a, const Contact& b)
{
    const int result = QString::compare(a.name, b.name, Qt::CaseInsensitive);
    return result == 0 ? a.name < b.name : result < 0;
}
} // namespace

//------------------------------------------------------------------------------

ContactsTableModel::ContactsTableModel(QObject* parent) : QAbstractTableModel(parent)
{
}

//------------------------------------------------------------------------------

ContactsTableModel::ContactsTableModel(QVector<Contact> contacts, QObject* parent)
    : QAbstractTableModel(parent), m_contacts(std::move(contacts))
{
    std::sort(m_contacts.begin(), m_contacts.end(), byName);
}

//------------------------------------------------------------------------------

int ContactsTableModel::rowCount(const QModelIndex& parent) const
{
    if (parent.isValid())
        return 0;

    return m_contacts.size();
}

//------------------------------------------------------------------------------

int ContactsTableModel::columnCount(const QModelIndex& parent) const
{
    if (parent.isValid())
        return 0;

    return 4;
}

//------------------------------------------------------------------------------

QVariant ContactsTableModel::data(const QModelIndex& index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= m_contacts.size())
    {
        return QVariant();
    }

    if (role != Qt::DisplayRole)
        return QVariant();

    const Contact& contact = m_contacts.at(index.row());

    switch (index.column())
    {
    case 0:
        return index.row() + 1 + (index.row() >= m_firstShifted ? m_numberOffset : 0);

    case 1:
        if (const auto* rule = ContactValidator::rule(contact.country))
            return rule->label;
        return {};

    case 2:
        return contact.name;

    case 3:
        return contact.phone;

    default:
        return QVariant();
    }
}

//------------------------------------------------------------------------------

QVariant ContactsTableModel::headerData(int section, Qt::Orientation orientation, int role) const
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

//------------------------------------------------------------------------------

void ContactsTableModel::replaceContacts(QVector<Contact> contacts)
{
    std::sort(contacts.begin(), contacts.end(), byName);
    beginResetModel();
    m_contacts.swap(contacts);
    endResetModel();
}

//------------------------------------------------------------------------------

void ContactsTableModel::addContact(const Contact& contact)
{
    const auto pos = std::lower_bound(m_contacts.cbegin(), m_contacts.cend(), contact, byName);
    const int row = static_cast<int>(pos - m_contacts.cbegin());

    beginInsertRows(QModelIndex(), row, row);

    m_contacts.insert(row, contact);

    m_firstShifted = row + 1;
    m_numberOffset = -1;
    endInsertRows();
    m_numberOffset = 0;
    notifyNumbers(row + 1);
}

//------------------------------------------------------------------------------

void ContactsTableModel::notifyNumbers(int first)
{
    // «№» — вычисляемое поле. Его использует и фильтр по всем столбцам.
    if (first < rowCount())
        emit dataChanged(index(first, 0), index(rowCount() - 1, 0), {Qt::DisplayRole});
}

//------------------------------------------------------------------------------

int ContactsTableModel::rowForName(const QString& name) const
{
    for (int row = 0; row < rowCount(); ++row)
    {
        if (m_contacts.at(row).name == name)
            return row;
    }

    return -1;
}

//------------------------------------------------------------------------------

bool ContactsTableModel::removeContact(int row)
{
    if (row < 0 || row >= m_contacts.size())
        return false;

    beginRemoveRows(QModelIndex(), row, row);

    m_contacts.removeAt(row);

    m_firstShifted = row;
    m_numberOffset = 1;
    endRemoveRows();
    m_numberOffset = 0;
    notifyNumbers(row);

    return true;
}

//------------------------------------------------------------------------------

std::optional<Contact> ContactsTableModel::contactAt(int row) const
{
    if (row < 0 || row >= m_contacts.size())
        return std::nullopt;

    return m_contacts.at(row);
}

//------------------------------------------------------------------------------

bool ContactsTableModel::updateContact(int row, const Contact& contact)
{
    if (row < 0 || row >= m_contacts.size())
        return false;

    // Переименование контроллер проводит как удаление и вставку.
    if (m_contacts.at(row).name != contact.name)
        return false;

    m_contacts[row] = contact;

    emit dataChanged(index(row, 1), index(row, 3), {Qt::DisplayRole});

    return true;
}