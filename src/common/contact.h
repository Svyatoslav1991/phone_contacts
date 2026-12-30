#pragma once

#include <QString>
#include <QtGlobal>

enum class Country : int
{
    Russia = 8,
    USA = 1,
    Ukraine = 38
};

struct Contact
{
    QString name;
    QString phone;
    Country country = Country::Russia;
    qint64 timestamp = 0;

    QString id;
    QString writer;
    bool deleted = false;
};