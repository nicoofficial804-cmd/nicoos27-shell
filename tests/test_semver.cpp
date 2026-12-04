#include <QtTest>

#include "nicoos/update/SemVer.hpp"

using namespace nicoos::update;

class SemVerTest : public QObject {
    Q_OBJECT

private slots:
    void parsesStable()
    {
        const SemVer version = SemVer::parse(QStringLiteral("1.3.0"));
        QCOMPARE(version.major, 1);
        QCOMPARE(version.minor, 3);
        QCOMPARE(version.patch, 0);
        QVERIFY(!version.isPrerelease());
        QCOMPARE(version.toString(), QStringLiteral("1.3.0"));
    }

    void acceptsTagPrefixAndBuild()
    {
        bool ok = false;
        const SemVer version = SemVer::parse(QStringLiteral("v2.10.4+build.7"), &ok);
        QVERIFY(ok);
        QCOMPARE(version.toString(), QStringLiteral("2.10.4+build.7"));
        QCOMPARE(SemVer::normalize(QStringLiteral(" v1.2.3 ")), QStringLiteral("1.2.3"));
    }

    void rejectsInvalid_data()
    {
        QTest::addColumn<QString>("text");
        QTest::newRow("empty") << QString();
        QTest::newRow("two parts") << QStringLiteral("1.2");
        QTest::newRow("non numeric") << QStringLiteral("1.2.x");
        QTest::newRow("leading zero") << QStringLiteral("01.2.3");
        QTest::newRow("empty prerelease") << QStringLiteral("1.2.3-");
        QTest::newRow("empty identifier") << QStringLiteral("1.2.3-alpha..1");
        QTest::newRow("numeric leading zero") << QStringLiteral("1.2.3-01");
        QTest::newRow("empty build") << QStringLiteral("1.2.3+");
    }

    void rejectsInvalid()
    {
        QFETCH(QString, text);
        QVERIFY(!SemVer::isValid(text));
        bool ok = true;
        SemVer::parse(text, &ok);
        QVERIFY(!ok);
    }

    void comparesNumerically_data()
    {
        QTest::addColumn<QString>("left");
        QTest::addColumn<QString>("right");
        QTest::addColumn<int>("expected");

        QTest::newRow("equal") << "1.2.3" << "1.2.3" << 0;
        QTest::newRow("minor ten") << "1.10.0" << "1.9.9" << 1;
        QTest::newRow("major") << "2.0.0" << "1.99.99" << 1;
        QTest::newRow("patch") << "1.2.4" << "1.2.3" << 1;
        QTest::newRow("older") << "1.2.4" << "1.3.0" << -1;
        QTest::newRow("tag prefix") << "v1.3.0" << "1.3.0" << 0;
        QTest::newRow("build ignored") << "1.3.0+a" << "1.3.0+b" << 0;
    }

    void comparesNumerically()
    {
        QFETCH(QString, left);
        QFETCH(QString, right);
        QFETCH(int, expected);

        const int comparison = SemVer::parse(left).compare(SemVer::parse(right));
        QCOMPARE(comparison, expected);
    }

    void comparesPrerelease_data()
    {
        QTest::addColumn<QString>("left");
        QTest::addColumn<QString>("right");
        QTest::addColumn<int>("expected");

        QTest::newRow("rc before stable") << "1.3.0-rc1" << "1.3.0" << -1;
        QTest::newRow("alpha before beta") << "1.3.0-alpha" << "1.3.0-beta" << -1;
        QTest::newRow("numeric before alphanumeric") << "1.3.0-1" << "1.3.0-alpha" << -1;
        QTest::newRow("shorter before longer") << "1.3.0-alpha" << "1.3.0-alpha.1" << -1;
        QTest::newRow("numeric identifiers") << "1.3.0-rc.10" << "1.3.0-rc.9" << 1;
        QTest::newRow("prerelease stable newer") << "1.4.0-rc1" << "1.3.9" << 1;
    }

    void comparesPrerelease()
    {
        QFETCH(QString, left);
        QFETCH(QString, right);
        QFETCH(int, expected);

        QCOMPARE(SemVer::parse(left).compare(SemVer::parse(right)), expected);
    }
};

QTEST_GUILESS_MAIN(SemVerTest)
#include "test_semver.moc"
