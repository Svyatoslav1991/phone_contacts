/// @file
#pragma once

#include "contact.h"
#include <QStringList>
#include <QVector>

/// @brief Общее для C++ и QML правило проверки и отображения страны.
struct CountryRule
{
    /// @brief Число, сохраняемое в SQLite и JSON.
    Country country;
    /// @brief Русское название для таблицы, поиска и XML.
    QString label;
    /// @brief Разрешённые начала номера. Первое используется при смене страны.
    QStringList prefixes;
};

/// @brief Проверяет пользовательские данные без доступа к интерфейсу и базе.
class ContactValidator
{
public:
    /// @brief Верхняя граница целого, точно представимого в JSON обеими версиями Qt.
    static constexpr qint64 MaxTimestamp = 9007199254740991LL;
    /// @brief Лимит имени в кодовых единицах UTF-16 до разрешения коллизий.
    static constexpr int MaxNameLength = 128;

    /// @brief Возвращает неизменяемый справочник в порядке пунктов ComboBox.
    static const QVector<CountryRule>& countries();
    /// @brief Возвращает правило со временем жизни приложения или nullptr для неизвестного кода.
    static const CountryRule* rule(Country country);

    // Старые строки можно открыть и исправить в интерфейсе.
    /// @brief Допускает восстановимые отклонения старой схемы, включая устаревший префикс.
    /// @return Пустая строка при успешной проверке либо причина отказа загрузки.
    static QString validateStored(const Contact& contact);
    /// @brief Проверяет имя, маску ASCII и соответствие префикса стране.
    /// @return Сообщение для пользователя или пустая строка, если ввод допустим.
    static QString validate(const Contact& contact);
};