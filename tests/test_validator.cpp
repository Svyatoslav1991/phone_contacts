#include "common/contactvalidator.h"
#include "fixtures.h"

#include <QtTest>

class TestValidator : public QObject
{
    Q_OBJECT
private slots:
    void validation()
    {
        auto c = person(QString(ContactValidator::MaxNameLength, 'a'));
        QVERIFY(ContactValidator::validate(c).isEmpty());
        c.name += 'a';
        QVERIFY(!ContactValidator::validate(c).isEmpty());
        c.name = "Анна";
        c.phone = "+7-444-444-44-44";
        QVERIFY(ContactValidator::validate(c).isEmpty());
        c.country = Country::Ukraine;
        QVERIFY(!ContactValidator::validate(c).isEmpty());
        c.phone = "+89-444-444-44-44";
        QVERIFY(!ContactValidator::validate(c).isEmpty());
        c.phone = "+38-444-444-44-44";
        QVERIFY(ContactValidator::validate(c).isEmpty());
        c.country = Country::USA;
        c.phone = "+1-444-444-44-44";
        QVERIFY(ContactValidator::validate(c).isEmpty());
    }

    //------------------------------------------------------------------------------

    void rejected_data()
    {
        QTest::addColumn<QString>("name");
        QTest::addColumn<QString>("phone");
        QTest::addColumn<int>("country");
        const auto phone = person("").phone;
        QTest::newRow("empty") << QString() << phone << 8;
        QTest::newRow("spaces") << QString("   ") << phone << 8;
        QTest::newRow("trailing") << QString("Имя ") << phone << 8;
        QTest::newRow("nul") << (QString("A") + QChar::Null) << phone << 8;
        QTest::newRow("unknown") << QString("X") << phone << 7;
        QTest::newRow("short") << QString("X") << phone.chopped(1) << 8;
        QTest::newRow("newline") << QString("X") << (phone + "\n") << 8;
        QTest::newRow("non-ascii") << QString("X") << QString("+8-𝟙44-444-44-44") << 8;
        QTest::newRow("prefix") << QString("X") << phone << 1;
    }

    //------------------------------------------------------------------------------

    void rejected()
    {
        QFETCH(QString, name);
        QFETCH(QString, phone);
        QFETCH(int, country);
        auto c = person(name);
        c.phone = phone;
        c.country = static_cast<Country>(country);
        QVERIFY(!ContactValidator::validate(c).isEmpty());
    }
};

QTEST_GUILESS_MAIN(TestValidator)
#include "test_validator.moc"
