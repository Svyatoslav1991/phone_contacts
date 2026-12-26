#pragma once

#include <QSortFilterProxyModel>

class ContactsProxyModel : public QSortFilterProxyModel
{
    Q_OBJECT

public:
    explicit ContactsProxyModel(QObject* parent = nullptr);

    Q_INVOKABLE int sourceRow(int proxyRow) const;
};