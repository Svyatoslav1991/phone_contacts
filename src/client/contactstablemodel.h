#pragma once

#include <QAbstractTableModel>
#include <QVector>

#include "common/contact.h"

class ContactsTableModel : public QAbstractTableModel
{
    Q_OBJECT

public:
    explicit ContactsTableModel(QObject* parent = nullptr);

    int rowCount(
        const QModelIndex& parent = QModelIndex()) const override;

    int columnCount(
        const QModelIndex& parent = QModelIndex()) const override;

    QVariant data(
        const QModelIndex& index,
        int role = Qt::DisplayRole) const override;

private:
    QVector<Contact> m_contacts;
};