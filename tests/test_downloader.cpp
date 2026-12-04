#include <QtTest>

#include <QCryptographicHash>
#include <QTemporaryDir>

#include "FakeHttpServer.hpp"
#include "nicoos/update/UpdateDownloader.hpp"

using namespace nicoos::update;

namespace {

QString sha256(const QByteArray& data)
{
    return QString::fromLatin1(QCryptographicHash::hash(data, QCryptographicHash::Sha256).toHex());
}

struct Result {
    bool called = false;
    bool ok = false;
    QString path;
    UpdateDownloader::Error error = UpdateDownloader::Error::None;
    QString detail;
    qint64 lastReceived = 0;
    qint64 lastTotal = 0;
};

} // namespace

class DownloaderTest : public QObject {
    Q_OBJECT

private slots:
    void success()
    {
        FakeHttpServer server;
        QVERIFY(server.listen());
        const QByteArray payload(1024 * 256, 'x');
        server.setResponse(QStringLiteral("/archive"), {200, payload, {}});

        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString destination = dir.filePath(QStringLiteral("archive.tar.zst"));

        UpdateDownloader downloader(new QNetworkAccessManager(this));
        Result result;
        connect(&downloader, &UpdateDownloader::finished, &downloader,
                [&result](bool ok, const QString& path, UpdateDownloader::Error error,
                          const QString& detail) {
                    result.called = true;
                    result.ok = ok;
                    result.path = path;
                    result.error = error;
                    result.detail = detail;
                });
        connect(&downloader, &UpdateDownloader::progress, &downloader,
                [&result](qint64 received, qint64 total) {
                    result.lastReceived = received;
                    result.lastTotal = total;
                });

        downloader.fetch(server.url(QStringLiteral("/archive")), destination, sha256(payload));
        QTRY_VERIFY_WITH_TIMEOUT(result.called, 10000);
        QVERIFY2(result.ok, qPrintable(result.detail));
        QCOMPARE(result.path, destination);
        QVERIFY(QFile::exists(destination));
        QVERIFY(!QFile::exists(destination + QStringLiteral(".part")));
        QVERIFY(result.lastReceived > 0);
        QVERIFY(result.lastTotal > 0);

        QFile file(destination);
        QVERIFY(file.open(QIODevice::ReadOnly));
        QCOMPARE(file.readAll(), payload);
    }

    void corruptedChecksumRejected()
    {
        FakeHttpServer server;
        QVERIFY(server.listen());
        const QByteArray payload(4096, 'y');
        server.setResponse(QStringLiteral("/archive"), {200, payload, {}});

        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString destination = dir.filePath(QStringLiteral("archive.tar.zst"));

        UpdateDownloader downloader(new QNetworkAccessManager(this));
        Result result;
        connect(&downloader, &UpdateDownloader::finished, &downloader,
                [&result](bool ok, const QString& path, UpdateDownloader::Error error,
                          const QString& detail) {
                    result.called = true;
                    result.ok = ok;
                    result.path = path;
                    result.error = error;
                    result.detail = detail;
                });

        downloader.fetch(server.url(QStringLiteral("/archive")), destination,
                         QString(64, QLatin1Char('0')));
        QTRY_VERIFY_WITH_TIMEOUT(result.called, 10000);
        QVERIFY(!result.ok);
        QCOMPARE(result.error, UpdateDownloader::Error::Checksum);
        QVERIFY(!QFile::exists(destination));
        QVERIFY(!QFile::exists(destination + QStringLiteral(".part")));
    }

    void cancellationFinalizesDownload()
    {
        FakeHttpServer server;
        QVERIFY(server.listen());
        server.setResponse(QStringLiteral("/archive"), {200, QByteArray(4096, 'z'), {}});

        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString destination = dir.filePath(QStringLiteral("archive.tar.zst"));

        UpdateDownloader downloader(new QNetworkAccessManager(this));
        Result result;
        connect(&downloader, &UpdateDownloader::finished, &downloader,
                [&result](bool ok, const QString& path, UpdateDownloader::Error error,
                          const QString& detail) {
                    result.called = true;
                    result.ok = ok;
                    result.path = path;
                    result.error = error;
                    result.detail = detail;
                });

        downloader.fetch(server.url(QStringLiteral("/archive")), destination, QString());
        downloader.abort();

        QTRY_VERIFY_WITH_TIMEOUT(result.called, 10000);
        QVERIFY(!result.ok);
        QCOMPARE(result.error, UpdateDownloader::Error::Cancelled);
        QVERIFY(!downloader.busy());
        QVERIFY(!QFile::exists(destination));
        QVERIFY(!QFile::exists(destination + QStringLiteral(".part")));
    }

    void networkFailure()
    {
        FakeHttpServer server;
        QVERIFY(server.listen());
        const QUrl url = server.url(QStringLiteral("/archive"));
        server.close();

        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString destination = dir.filePath(QStringLiteral("archive.tar.zst"));

        UpdateDownloader downloader(new QNetworkAccessManager(this));
        Result result;
        connect(&downloader, &UpdateDownloader::finished, &downloader,
                [&result](bool ok, const QString& path, UpdateDownloader::Error error,
                          const QString& detail) {
                    result.called = true;
                    result.ok = ok;
                    result.path = path;
                    result.error = error;
                    result.detail = detail;
                });

        downloader.fetch(url, destination, QString());
        QTRY_VERIFY_WITH_TIMEOUT(result.called, 15000);
        QVERIFY(!result.ok);
        QCOMPARE(result.error, UpdateDownloader::Error::Network);
        QVERIFY(!QFile::exists(destination));
    }
};

QTEST_GUILESS_MAIN(DownloaderTest)
#include "test_downloader.moc"
