#pragma once

#include "contact.h"
#include <QStringList>
#include <QVector>

struct CountryRule
{
    Country country;
    QString label;
    QStringList prefixes;
};

class ContactValidator
{
public:
    static constexpr qint64 MaxTimestamp=9007199254740991LL;
    static constexpr int MaxNameLength = 128;

    static const QVector<CountryRule>& countries();
    static const CountryRule* rule(Country country);

    // Старые строки можно открыть и исправить в интерфейсе.
    static QString validateStored(const Contact& contact);
    static QString validate(const Contact& contact);
};