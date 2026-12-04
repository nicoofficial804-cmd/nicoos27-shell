#pragma once

#include <QObject>
#include <QPointer>
#include <QString>

#include <QtNetwork/QNetworkReply>

#include "nicoos/update/ReleaseManifest.hpp"

class QNetworkAccessManager;

namespace nicoos::update {

// Interroga l'API delle release di GitHub e restituisce l'ultima release
// stabile (o la più recente, se si includono le pre-release).
//
// Errori distinti, perché l'interfaccia deve dire *cosa* è successo:
//   Network        la rete non risponde (offline, DNS, TLS, timeout)
//   RateLimited    GitHub ha risposto 403/429 e ha esaurito le richieste
//   NotFound       repository o release assenti (404)
//   InvalidResponse JSON, tag o manifest non validi
//   NoManifest     la release non pubblica manifest.json, quindi non è
//                  verificabile e non va installata
class GitHubReleaseChecker : public QObject {
    Q_OBJECT

public:
    enum class Error {
        None,
        Network,
        RateLimited,
        NotFound,
        InvalidResponse,
        NoManifest,
    };
    Q_ENUM(Error)

    explicit GitHubReleaseChecker(QNetworkAccessManager* network, QObject* parent = nullptr);

    void checkLatest(const QString& repository, bool includePrerelease = false);
    void abort();
    bool busy() const { return !m_reply.isNull(); }

    // GitHub di default; NICOOS_UPDATE_API_BASE permette GitHub Enterprise o
    // un mirror locale per le prove, senza toccare il codice.
    static QString apiBase();

signals:
    void finished(bool ok, const nicoos::update::ReleaseInfo& release,
                  nicoos::update::GitHubReleaseChecker::Error error,
                  const QString& detail);

private:
    void fail(Error error, const QString& detail);
    void succeed(const ReleaseInfo& release);
    void handleRelease(QNetworkReply* reply);
    void handleManifest(QNetworkReply* reply, const ReleaseInfo& release);
    QNetworkReply* get(const QUrl& url);

    QNetworkAccessManager* m_network;
    QPointer<QNetworkReply> m_reply;
    QString m_repository;
    bool m_includePrerelease{false};
    bool m_aborted{false};
};

} // namespace nicoos::update
