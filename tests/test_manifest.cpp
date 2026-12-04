#include <QtTest>

#include "nicoos/update/ReleaseManifest.hpp"

using namespace nicoos::update;

namespace {

QByteArray manifestJson(const QString& version = QStringLiteral("1.3.0"),
                        const QString& extra = QString())
{
    return QStringLiteral(R"({
        "schema": 1,
        "version": "%1",
        "channel": "stable",
        "released_at": "2026-12-04T10:00:00Z",
        "notes": { "it": "Note italiane", "en": "English notes" },
        "assets": {
            "x86_64": {
                "name": "nicoos-shell-%1-x86_64.tar.zst",
                "sha256": "%2",
                "size": 1234
            }
        }%3
    })").arg(version, QString(64, QLatin1Char('a')), extra).toUtf8();
}

ReleaseManifest parse(const QByteArray& json)
{
    bool ok = false;
    QString error;
    ReleaseManifest manifest = ReleaseManifest::fromJson(json, &ok, &error);
    if (!ok) qWarning() << "manifest error:" << error;
    return manifest;
}

} // namespace

class ManifestTest : public QObject {
    Q_OBJECT

private slots:
    void parsesValidManifest()
    {
        ReleaseManifest manifest = parse(manifestJson());
        QVERIFY(manifest.isValid());
        QCOMPARE(manifest.release().version, QStringLiteral("1.3.0"));
        QVERIFY(manifest.release().hasAsset(QStringLiteral("x86_64")));
        QCOMPARE(manifest.release().asset(QStringLiteral("x86_64")).sha256,
                 QString(64, QLatin1Char('a')));
    }

    void rejectsInvalidJson()
    {
        bool ok = true;
        QString error;
        ReleaseManifest::fromJson(QByteArrayLiteral("not json"), &ok, &error);
        QVERIFY(!ok);
        QVERIFY(!error.isEmpty());
    }

    void rejectsInvalidVersion()
    {
        QVERIFY(!parse(manifestJson(QStringLiteral("1.3"))).isValid());
    }

    void rejectsInvalidChecksum()
    {
        QByteArray json = manifestJson();
        json.replace(QByteArray(64, 'a'), QByteArrayLiteral("xyz"));
        QVERIFY(!parse(json).isValid());
    }

    void requiresAssets()
    {
        QByteArray json = manifestJson();
        json.replace(QByteArrayLiteral("\"assets\": {"), QByteArrayLiteral("\"unused\": {"));
        QVERIFY(!parse(json).isValid());
    }

    void statusUpdated()
    {
        const ReleaseInfo release = parse(manifestJson()).release();
        QCOMPARE(ReleaseManifest::evaluate(release, QStringLiteral("1.3.0")),
                 UpdateStatus::Updated);
    }

    void statusAvailable()
    {
        const ReleaseInfo release = parse(manifestJson()).release();
        QCOMPARE(ReleaseManifest::evaluate(release, QStringLiteral("1.2.2")),
                 UpdateStatus::UpdateAvailable);
    }

    void statusInstalledAheadIsUpdated()
    {
        const ReleaseInfo release = parse(manifestJson()).release();
        QCOMPARE(ReleaseManifest::evaluate(release, QStringLiteral("1.4.0")),
                 UpdateStatus::Updated);
    }

    void statusMandatory()
    {
        const ReleaseInfo release =
            parse(manifestJson(QStringLiteral("1.3.0"), QStringLiteral(R"(,
                "mandatory": true)"))).release();
        QCOMPARE(ReleaseManifest::evaluate(release, QStringLiteral("1.2.2")),
                 UpdateStatus::UpdateRequired);
    }

    void statusCritical()
    {
        ReleaseInfo release = parse(manifestJson()).release();
        release.critical = true;
        QCOMPARE(ReleaseManifest::evaluate(release, QStringLiteral("1.2.2")),
                 UpdateStatus::UpdateRequired);
    }

    void statusMinimumSupported()
    {
        const ReleaseInfo release =
            parse(manifestJson(QStringLiteral("2.0.0"), QStringLiteral(R"(,
                "min_supported_version": "1.3.0")"))).release();
        QCOMPARE(ReleaseManifest::evaluate(release, QStringLiteral("1.2.2")),
                 UpdateStatus::UpdateRequired);
        QCOMPARE(ReleaseManifest::evaluate(release, QStringLiteral("1.3.0")),
                 UpdateStatus::UpdateAvailable);
    }

    void statusInvalidInstalled()
    {
        const ReleaseInfo release = parse(manifestJson()).release();
        QCOMPARE(ReleaseManifest::evaluate(release, QStringLiteral("not-a-version")),
                 UpdateStatus::Error);
    }

    void notesFollowLanguageWithFallback()
    {
        const ReleaseInfo release = parse(manifestJson()).release();
        QCOMPARE(ReleaseManifest::notesFor(release, QStringLiteral("it")),
                 QStringLiteral("Note italiane"));
        QCOMPARE(ReleaseManifest::notesFor(release, QStringLiteral("en")),
                 QStringLiteral("English notes"));
        QCOMPARE(ReleaseManifest::notesFor(release, QStringLiteral("de")),
                 QStringLiteral("English notes"));
    }
};

QTEST_GUILESS_MAIN(ManifestTest)
#include "test_manifest.moc"
