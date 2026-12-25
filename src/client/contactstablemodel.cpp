#include "contactstablemodel.h"

ContactsTableModel::ContactsTableModel(QObject* parent)
    : QAbstractTableModel(parent)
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
    Q_UNUSED(index);
    Q_UNUSED(role);

    return QVariant();
}