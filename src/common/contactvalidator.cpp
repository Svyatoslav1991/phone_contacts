#include "contactvalidator.h"

#include <QRegularExpression>

const QVector<CountryRule>& ContactValidator::countries()
{
    static const QVector<CountryRule> rules{{Country::Russia, QStringLiteral("Россия"), {"+8", "+7"}},
                                            {Country::USA, QStringLiteral("США"), {"+1"}},
                                            {Country::Ukraine, QStringLiteral("Украина"), {"+38"}}};
    return rules;
}

//------------------------------------------------------------------------------

const CountryRule* ContactValidator::rule(Country country)
{
    for (const auto& item : countries())
    {
        if (item.country == country)
            return &item;
    }
    return nullptr;
}

//------------------------------------------------------------------------------

QString ContactValidator::validateStored(const Contact& contact)
{
    if (contact.name.trimmed().isEmpty())
        return QStringLiteral("Введите наименование");
    if (!rule(contact.country))
        return QStringLiteral("Некорректная страна");

    static const QRegularExpression phoneRegex(
        QStringLiteral(R"(\A\+[0-9]{1,2}-[0-9]{3}-[0-9]{3}-[0-9]{2}-[0-9]{2}\z)"));
    if (!phoneRegex.match(contact.phone).hasMatch())
        return QStringLiteral("Заполните номер полностью по маске");
    return {};
}

//------------------------------------------------------------------------------

QString ContactValidator::validate(const Contact& contact)
{
    if (contact.name.size() > MaxNameLength)
        return QStringLiteral("Сократите наименование до %1 символов").arg(MaxNameLength);
    if (contact.name.contains(QChar::Null) || contact.name != contact.name.trimmed())
        return QStringLiteral("Проверьте наименование");

    const auto error = validateStored(contact);
    if (!error.isEmpty())
        return error;

    const auto& prefixes = rule(contact.country)->prefixes;
    if (!prefixes.contains(contact.phone.section('-', 0, 0)))
        return QStringLiteral("Допустимое начало номера — %1").arg(prefixes.join(" или "));
    return {};
}