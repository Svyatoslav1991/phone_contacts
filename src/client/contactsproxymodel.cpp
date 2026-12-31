#include "contactsproxymodel.h"

ContactsProxyModel::ContactsProxyModel(QObject* parent) : QSortFilterProxyModel(parent)
{
    setFilterCaseSensitivity(Qt::CaseInsensitive);
    setFilterKeyColumn(-1);
    setDynamicSortFilter(true);
}

//------------------------------------------------------------------------------

int ContactsProxyModel::sourceRow(int proxyRow) const
{
    const QModelIndex proxyIndex = index(proxyRow, 0);

    if (!proxyIndex.isValid())
        return -1;

    const QModelIndex sourceIndex = mapToSource(proxyIndex);

    return sourceIndex.row();
}