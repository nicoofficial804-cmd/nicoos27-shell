#include <QtTest>

#include "FakeHttpServer.hpp"
#include "nicoos/update/GitHubReleaseChecker.hpp"

using namespace nicoos::update;

namespace {

QByteArray releaseJson(const QString& baseUrl)
{
    return QStringLiteral(R"({
        "tag_name": "v1.3.0",
        "name": "NicoOS Shell 1.3.0",
        "body": "GitHub body notes",
        "draft": false,
        "prerelease": false,
        "published_at": "2026-12-04T10:00:00Z",
        "assets": [
            { "name": "manifest.json",
              "browser_download_url": "%1/manifest.json", "size": 200 },
            { "name": "nicoos-shell-1.3.0-x86_64.tar.zst",
              "browser_download_url": "%1/archive.tar.zst", "size": 10 }
        ]
    })").arg(baseUrl).toUtf8();
}

QByteArray manifestJson()
{
    return QStringLiteral(R"({
        "schema": 1,
        "version": "1.3.0",
        "channel": "stable",
        "released_at": "2026-12-04T10:00:00Z",
        "min_supported_version": "1.0.0",
        "notes": { "it": "Note italiane", "en": "English notes" },
        "assets": {
            "x86_64": {
                "name": "nicoos-shell-1.3.0-x86_64.tar.zst",
                "sha256": "%1",
                "size": 10
            }
        }
    })").arg(QString(64, QLatin1Char('b'))).toUtf8();
}

struct Result {
    bool called = false;
    bool ok = false;
    ReleaseInfo release;
    GitHubReleaseChecker::Error error = GitHubReleaseChecker::Error::None;
    QString detail;
};

void connectResult(GitHubReleaseChecker* checker, Result* result)
{
    QObject::connect(checker, &GitHubReleaseChecker::finished, checker,
                     [result](bool ok, const ReleaseInfo& release,
                              GitHubReleaseChecker::Error error, const QString& detail) {
                         result->called = true;
                         result->ok = ok;
                         result->release = release;
                         result->error = error;
                         result->detail = detail;
                     });
}

} // namespace

class CheckerTest : public QObject {
    Q_OBJECT

private slots:
    void init()
    {
        QCoreApplication::setOrganizationName(QStringLiteral("NicoOSTest"));
    }

    void cleanup()
    {
        qunsetenv("NICOOS_UPDATE_API_BASE");
    }

    void success()
    {
        FakeHttpServer server;
        QVERIFY(server.listen());
        const QString base = server.url(QString()).toString();
        server.setResponse(QStringLiteral("/repos/test/repo/releases/latest"),
                           {200, releaseJson(base), {}});
        server.setResponse(QStringLiteral("/manifest.json"), {200, manifestJson(), {}});
        qputenv("NICOOS_UPDATE_API_BASE", base.toUtf8());

        GitHubReleaseChecker checker(new QNetworkAccessManager(this));
        Result result;
        connectResult(&checker, &result);
        checker.checkLatest(QStringLiteral("test/repo"));

        QTRY_VERIFY_WITH_TIMEOUT(result.called, 10000);
        QVERIFY2(result.ok, qPrintable(result.detail));
        QCOMPARE(result.release.version, QStringLiteral("1.3.0"));
        QVERIFY(result.release.hasAsset(QStringLiteral("x86_64")));
        QCOMPARE(server.requestCount(QStringLiteral("/manifest.json")), 1);
        QVERIFY(result.release.assetUrls.contains(
            QStringLiteral("nicoos-shell-1.3.0-x86_64.tar.zst")));
    }

    void rateLimited()
    {
        FakeHttpServer server;
        QVERIFY(server.listen());
        const QString base = server.url(QString()).toString();
        FakeHttpServer::Response response{403,
            QByteArrayLiteral(R"({"message":"API rate limit exceeded"})"), {}};
        response.headers.insert("X-RateLimit-Remaining", "0");
        server.setResponse(QStringLiteral("/repos/test/repo/releases/latest"), response);
        qputenv("NICOOS_UPDATE_API_BASE", base.toUtf8());

        GitHubReleaseChecker checker(new QNetworkAccessManager(this));
        Result result;
        connectResult(&checker, &result);
        checker.checkLatest(QStringLiteral("test/repo"));

        QTRY_VERIFY_WITH_TIMEOUT(result.called, 10000);
        QVERIFY(!result.ok);
        QCOMPARE(result.error, GitHubReleaseChecker::Error::RateLimited);
    }

    void notFound()
    {
        FakeHttpServer server;
        QVERIFY(server.listen());
        const QString base = server.url(QString()).toString();
        server.setResponse(QStringLiteral("/repos/test/repo/releases/latest"),
                           {404, QByteArrayLiteral(R"({"message":"Not Found"})"), {}});
        qputenv("NICOOS_UPDATE_API_BASE", base.toUtf8());

        GitHubReleaseChecker checker(new QNetworkAccessManager(this));
        Result result;
        connectResult(&checker, &result);
        checker.checkLatest(QStringLiteral("test/repo"));

        QTRY_VERIFY_WITH_TIMEOUT(result.called, 10000);
        QVERIFY(!result.ok);
        QCOMPARE(result.error, GitHubReleaseChecker::Error::NotFound);
    }

    void invalidJson()
    {
        FakeHttpServer server;
        QVERIFY(server.listen());
        const QString base = server.url(QString()).toString();
        server.setResponse(QStringLiteral("/repos/test/repo/releases/latest"),
                           {200, QByteArrayLiteral("this is not json"), {}});
        qputenv("NICOOS_UPDATE_API_BASE", base.toUtf8());

        GitHubReleaseChecker checker(new QNetworkAccessManager(this));
        Result result;
        connectResult(&checker, &result);
        checker.checkLatest(QStringLiteral("test/repo"));

        QTRY_VERIFY_WITH_TIMEOUT(result.called, 10000);
        QVERIFY(!result.ok);
        QCOMPARE(result.error, GitHubReleaseChecker::Error::InvalidResponse);
    }

    void missingManifest()
    {
        FakeHttpServer server;
        QVERIFY(server.listen());
        const QString base = server.url(QString()).toString();
        QByteArray release = releaseJson(base);
        release.replace(QByteArrayLiteral("\"manifest.json\""),
                        QByteArrayLiteral("\"other.json\""));
        server.setResponse(QStringLiteral("/repos/test/repo/releases/latest"),
                           {200, release, {}});
        qputenv("NICOOS_UPDATE_API_BASE", base.toUtf8());

        GitHubReleaseChecker checker(new QNetworkAccessManager(this));
        Result result;
        connectResult(&checker, &result);
        checker.checkLatest(QStringLiteral("test/repo"));

        QTRY_VERIFY_WITH_TIMEOUT(result.called, 10000);
        QVERIFY(!result.ok);
        QCOMPARE(result.error, GitHubReleaseChecker::Error::NoManifest);
    }

    void networkFailure()
    {
        FakeHttpServer server;
        QVERIFY(server.listen());
        const QString base = server.url(QString()).toString();
        server.close();
        qputenv("NICOOS_UPDATE_API_BASE", base.toUtf8());

        GitHubReleaseChecker checker(new QNetworkAccessManager(this));
        Result result;
        connectResult(&checker, &result);
        checker.checkLatest(QStringLiteral("test/repo"));

        QTRY_VERIFY_WITH_TIMEOUT(result.called, 10000);
        QVERIFY(!result.ok);
        QCOMPARE(result.error, GitHubReleaseChecker::Error::Network);
    }
};

QTEST_GUILESS_MAIN(CheckerTest)
#include "test_checker.moc"
