/// @file
#pragma once

#include <QSortFilterProxyModel>

/// @brief Предоставляет динамический поиск по отображаемым ячейкам, включая страну и исходный номер.
/// @note Номер в отфильтрованной таблице не обязательно совпадает с позицией плюс один.
class ContactsProxyModel : public QSortFilterProxyModel
{
    Q_OBJECT

public:
    /// @brief Включает фильтрацию всех столбцов без учёта регистра.
    explicit ContactsProxyModel(QObject* parent = nullptr);

    /// @brief Преобразует текущую позицию в таблице QML в индекс исходной модели.
    /// @return Номер с нуля или -1 при отсутствии строки.
    Q_INVOKABLE int sourceRow(int proxyRow) const;
};