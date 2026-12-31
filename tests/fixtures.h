#pragma once
#include "common/contact.h"

inline Contact person(const QString& name)
{
    Contact c;
    c.name = name;
    c.phone = "+8-444-444-44-44";
    return c;
}

inline Contact version(const QString& name, qint64 stamp = 1)
{
    auto c = person(name);
    c.id = c.writer = "11111111-1111-4111-8111-111111111111";
    c.timestamp = stamp;
    return c;
}
