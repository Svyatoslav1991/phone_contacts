#include "contactvalidator.h"

#include <QRegularExpression>

QString ContactValidator::validate(const Contact& contact)
{
    if (contact.name.trimmed().isEmpty())
    {
        return QStringLiteral("Введите наименование");
    }

    switch (contact.country)
    {
    case Country::Russia:
    case Country::USA:
    case Country::Ukraine:
        break;

    default:
        return QStringLiteral("Некорректная страна");
    }

    static const QRegularExpression phoneRegex(
        QStringLiteral(
            R"(\A\+[0-9]{1,2}-[0-9]{3}-[0-9]{3}-[0-9]{2}-[0-9]{2}\z)")
        );

    if (!phoneRegex.match(contact.phone).hasMatch())
    {
        return QStringLiteral("Некорректный формат телефона");
    }

    return QString();
}