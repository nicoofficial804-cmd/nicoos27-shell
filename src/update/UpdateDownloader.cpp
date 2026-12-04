#include "nicoos/update/UpdateDownloader.hpp"

#include <QDir>
#include <QFileInfo>
#include <QNetworkAccessManager>
#include <QNetworkRequest>

namespace nicoos::update {

UpdateDownloader::UpdateDownloader(QNetworkAccessManager* network, QObject* parent)
    : QObject(parent), m_network(network)
{
}

void UpdateDownloader::fetch(const QUrl& url, const QString& destination,
                             const QString& expectedSha256, qint64 expectedSize)
{
    if (m_running) abort();

    m_running = true;
    m_cancelled = false;
    m_destination = destination;
    m_part = destination + QStringLiteral(".part");
    m_expectedSha = expectedSha256.trimmed().toLower();
    m_expectedSize = expectedSize;
    m_received = 0;
    m_total = expectedSize;
    m_hash.reset();

    if (!m_network) {
        fail(Error::Network, QStringLiteral("network unavailable"));
        return;
    }

    QDir().mkpath(QFileInfo(destination).absolutePath());
    QFile::remove(m_part);
    m_file.setFileName(m_part);
    if (!m_file.open(QIODevice::WriteOnly)) {
        fail(Error::WriteFailed, m_file.errorString());
        return;
    }

    QNetworkRequest request(url);
    request.setRawHeader("User-Agent", "nicoos-shell/" NICOOS_SHELL_VERSION);
    request.setTransferTimeout(60000);
    m_reply = m_network->get(request);
    QNetworkReply* reply = m_reply;

    connect(reply, &QNetworkReply::readyRead, this, [this] {
        if (!m_reply) return;
        const QByteArray data = m_reply->readAll();
        if (data.isEmpty()) return;

        m_received += data.size();
        m_hash.addData(data);
        if (m_file.write(data) != data.size()) {
            m_reply->abort();
            return;
        }

        if (m_total <= 0) {
            m_total = m_reply->header(QNetworkRequest::ContentLengthHeader).toLongLong();
        }
        emit progress(m_received, m_total);
    });

    connect(reply, &QNetworkReply::finished, this, &UpdateDownloader::complete);
}

void UpdateDownloader::abort()
{
    if (!m_running) return;
    m_cancelled = true;

    if (m_reply) {
        // Azzera il puntatore prima di abort(): il finished sincrono emesso da
        // Qt troverebbe m_reply nullo e uscirebbe senza finalizzare.
        QNetworkReply* reply = m_reply;
        m_reply = nullptr;
        reply->abort();
        reply->deleteLater();
    }

    cleanup();
    emit finished(false, QString(), Error::Cancelled, QString());
}

void UpdateDownloader::cleanup()
{
    m_file.close();
    m_file.remove();
    QFile::remove(m_part);
    m_reply = nullptr;
    m_running = false;
    m_received = 0;
    m_total = 0;
}

void UpdateDownloader::fail(Error error, const QString& detail)
{
    cleanup();
    emit finished(false, QString(), error, detail);
}

void UpdateDownloader::complete()
{
    QNetworkReply* reply = m_reply;
    if (!reply) return;
    m_reply = nullptr;
    reply->deleteLater();

    // read() finale: readyRead non consegna gli ultimi byte.
    const QByteArray remaining = reply->readAll();
    if (!remaining.isEmpty()) {
        m_received += remaining.size();
        m_hash.addData(remaining);
        m_file.write(remaining);
    }
    m_file.flush();
    m_file.close();

    if (m_cancelled) {
        cleanup();
        emit finished(false, QString(), Error::Cancelled, QString());
        return;
    }

    if (reply->error() != QNetworkReply::NoError) {
        const QString detail = reply->errorString();
        cleanup();
        emit finished(false, QString(), Error::Network, detail);
        return;
    }

    if (!m_expectedSha.isEmpty()) {
        const QString actual = QString::fromLatin1(m_hash.result().toHex());
        if (actual.compare(m_expectedSha, Qt::CaseInsensitive) != 0) {
            cleanup();
            emit finished(false, QString(), Error::Checksum,
                          QStringLiteral("expected %1, got %2")
                              .arg(m_expectedSha, actual));
            return;
        }
    }
    if (m_expectedSize >= 0 && m_received != m_expectedSize) {
        cleanup();
        emit finished(false, QString(), Error::Checksum,
                      QStringLiteral("expected %1 bytes, got %2")
                          .arg(m_expectedSize).arg(m_received));
        return;
    }

    QFile::remove(m_destination);
    if (!QFile::rename(m_part, m_destination)) {
        cleanup();
        emit finished(false, QString(), Error::WriteFailed,
                      QStringLiteral("cannot move %1 to %2").arg(m_part, m_destination));
        return;
    }

    m_running = false;
    m_received = 0;
    m_total = 0;
    emit progress(1, 1);
    emit finished(true, m_destination, Error::None, QString());
}

} // namespace nicoos::update
