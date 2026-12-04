#pragma once

#include <QCryptographicHash>
#include <QFile>
#include <QObject>
#include <QPointer>
#include <QString>

#include <QtNetwork/QNetworkReply>

class QNetworkAccessManager;

namespace nicoos::update {

// Scarica un asset di release in un file temporaneo e ne verifica lo SHA-256
// *mentre* scrive, così un download corrotto o interrotto non arriva mai
// all'installer. Il file finale compare solo dopo la verifica.
class UpdateDownloader : public QObject {
    Q_OBJECT

public:
    enum class Error {
        None,
        Network,
        Checksum,
        Cancelled,
        WriteFailed,
    };
    Q_ENUM(Error)

    explicit UpdateDownloader(QNetworkAccessManager* network, QObject* parent = nullptr);

    void fetch(const QUrl& url, const QString& destination,
               const QString& expectedSha256, qint64 expectedSize = -1);
    void abort();
    bool busy() const { return m_running; }

signals:
    void progress(qint64 received, qint64 total);
    void finished(bool ok, const QString& path,
                  nicoos::update::UpdateDownloader::Error error, const QString& detail);

private:
    void complete();
    void cleanup();
    void fail(Error error, const QString& detail);

    QNetworkAccessManager* m_network;
    QPointer<QNetworkReply> m_reply;
    QFile m_file;
    QCryptographicHash m_hash{QCryptographicHash::Sha256};
    QString m_destination;
    QString m_part;
    QString m_expectedSha;
    qint64 m_expectedSize{-1};
    qint64 m_received{0};
    qint64 m_total{0};
    bool m_running{false};
    bool m_cancelled{false};
};

} // namespace nicoos::update
