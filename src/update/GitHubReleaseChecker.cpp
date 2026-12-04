#include "nicoos/update/GitHubReleaseChecker.hpp"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QNetworkAccessManager>
#include <QNetworkRequest>
#include <QUrl>

namespace nicoos::update {

namespace {

QNetworkRequest githubRequest(const QUrl& url)
{
    QNetworkRequest request(url);
    request.setRawHeader("Accept", "application/vnd.github+json");
    request.setRawHeader("X-GitHub-Api-Version", "2022-11-28");
    request.setRawHeader("User-Agent", "nicoos-shell/" NICOOS_SHELL_VERSION);
    request.setTransferTimeout(15000);
    return request;
}

} // namespace

QString GitHubReleaseChecker::apiBase()
{
    QString base = qEnvironmentVariable("NICOOS_UPDATE_API_BASE");
    if (base.isEmpty()) base = QStringLiteral("https://api.github.com");
    while (base.endsWith(QLatin1Char('/'))) base.chop(1);
    return base;
}

GitHubReleaseChecker::GitHubReleaseChecker(QNetworkAccessManager* network, QObject* parent)
    : QObject(parent), m_network(network)
{
}

QNetworkReply* GitHubReleaseChecker::get(const QUrl& url)
{
    m_reply = m_network->get(githubRequest(url));
    return m_reply;
}

void GitHubReleaseChecker::checkLatest(const QString& repository, bool includePrerelease)
{
    if (!m_network) {
        emit finished(false, {}, Error::Network, QStringLiteral("network unavailable"));
        return;
    }

    m_repository = repository.trimmed();
    static const QRegularExpression repositoryPattern(
        QStringLiteral("^[A-Za-z0-9_.-]+/[A-Za-z0-9_.-]+$"));
    if (!repositoryPattern.match(m_repository).hasMatch()) {
        emit finished(false, {}, Error::InvalidResponse,
                      QStringLiteral("invalid repository name: %1").arg(m_repository));
        return;
    }
    if (m_reply) abort();
    m_includePrerelease = includePrerelease;
    m_aborted = false;

    const QString path = m_includePrerelease
        ? QStringLiteral("/repos/%1/releases?per_page=30").arg(m_repository)
        : QStringLiteral("/repos/%1/releases/latest").arg(m_repository);
    QNetworkReply* reply = get(QUrl(apiBase() + path));
    connect(reply, &QNetworkReply::finished, this, [this, reply] {
        if (reply == m_reply) handleRelease(reply);
    });
}

void GitHubReleaseChecker::abort()
{
    if (!m_reply) return;
    m_aborted = true;
    QNetworkReply* reply = m_reply;
    m_reply = nullptr;
    reply->abort();
    reply->deleteLater();
}

void GitHubReleaseChecker::fail(Error error, const QString& detail)
{
    emit finished(false, {}, error, detail);
}

void GitHubReleaseChecker::succeed(const ReleaseInfo& release)
{
    emit finished(true, release, Error::None, QString());
}

void GitHubReleaseChecker::handleRelease(QNetworkReply* reply)
{
    if (reply != m_reply) {
        reply->deleteLater();
        return;
    }
    m_reply = nullptr;
    reply->deleteLater();

    if (m_aborted) {
        m_aborted = false;
        return;
    }

    const QByteArray body = reply->readAll();
    const int httpStatus = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();

    // Qt segnala 403 e 404 come errori del reply: lo stato HTTP va letto prima,
    // altrimenti un limite di richieste diventerebbe un falso errore di rete.
    if (httpStatus == 0) {
        fail(Error::Network, reply->errorString());
        return;
    }

    const int remaining = reply->rawHeader("x-ratelimit-remaining").toInt();
    if (httpStatus == 403 || httpStatus == 429) {
        if (remaining <= 0 || body.contains("rate limit")) {
            fail(Error::RateLimited, QStringLiteral("GitHub API rate limit reached"));
        } else {
            fail(Error::InvalidResponse,
                  QStringLiteral("GitHub returned HTTP %1").arg(httpStatus));
        }
        return;
    }
    if (httpStatus == 404) {
        fail(Error::NotFound, QStringLiteral("repository or release not found"));
        return;
    }
    if (httpStatus < 200 || httpStatus >= 300) {
        fail(Error::InvalidResponse, QStringLiteral("GitHub returned HTTP %1").arg(httpStatus));
        return;
    }

    QJsonParseError parseError;
    const QJsonDocument document = QJsonDocument::fromJson(body, &parseError);
    if (parseError.error != QJsonParseError::NoError || document.isNull()) {
        fail(Error::InvalidResponse,
             QStringLiteral("invalid release JSON: %1").arg(parseError.errorString()));
        return;
    }

    QJsonArray releases;
    if (document.isArray()) {
        releases = document.array();
    } else if (document.isObject()) {
        releases.append(document.object());
    } else {
        fail(Error::InvalidResponse, QStringLiteral("unexpected release JSON"));
        return;
    }

    QJsonObject chosen;
    bool found = false;
    SemVer best;
    for (const QJsonValue& value : std::as_const(releases)) {
        if (!value.isObject()) continue;
        const QJsonObject object = value.toObject();
        if (object.value(QStringLiteral("draft")).toBool()) continue;
        if (object.value(QStringLiteral("prerelease")).toBool() && !m_includePrerelease) continue;

        bool valid = false;
        const SemVer version = SemVer::parse(object.value(QStringLiteral("tag_name")).toString(), &valid);
        if (!valid) continue;

        if (!m_includePrerelease) {
            chosen = object;
            found = true;
            break;
        }
        if (!found || version > best) {
            chosen = object;
            best = version;
            found = true;
        }
    }

    if (!found) {
        fail(Error::InvalidResponse, QStringLiteral("no usable release found"));
        return;
    }

    ReleaseInfo release;
    release.tag = chosen.value(QStringLiteral("tag_name")).toString();
    release.version = SemVer::normalize(release.tag);
    if (!SemVer::isValid(release.version)) {
        fail(Error::InvalidResponse,
             QStringLiteral("invalid release tag: %1").arg(release.tag));
        return;
    }
    release.title = chosen.value(QStringLiteral("name")).toString();
    if (release.title.isEmpty()) release.title = release.version;
    release.body = chosen.value(QStringLiteral("body")).toString();
    release.releasedAt =
        QDateTime::fromString(chosen.value(QStringLiteral("published_at")).toString(), Qt::ISODate);
    release.channel = chosen.value(QStringLiteral("prerelease")).toBool()
                          ? QStringLiteral("prerelease")
                          : QStringLiteral("stable");

    QString manifestUrl;
    const QJsonArray assets = chosen.value(QStringLiteral("assets")).toArray();
    for (const QJsonValue& value : std::as_const(assets)) {
        const QJsonObject asset = value.toObject();
        const QString name = asset.value(QStringLiteral("name")).toString();
        const QString url = asset.value(QStringLiteral("browser_download_url")).toString();
        if (name.isEmpty() || url.isEmpty()) continue;
        release.assetUrls.insert(name, url);
        if (name == QStringLiteral("manifest.json")) manifestUrl = url;
    }

    if (manifestUrl.isEmpty()) {
        fail(Error::NoManifest,
             QStringLiteral("release %1 has no manifest.json asset").arg(release.tag));
        return;
    }

    QNetworkReply* manifestReply = get(QUrl(manifestUrl));
    connect(manifestReply, &QNetworkReply::finished, this, [this, manifestReply, release] {
        if (manifestReply == m_reply) handleManifest(manifestReply, release);
    });
}

void GitHubReleaseChecker::handleManifest(QNetworkReply* reply, const ReleaseInfo& release)
{
    if (reply != m_reply) {
        reply->deleteLater();
        return;
    }
    m_reply = nullptr;
    reply->deleteLater();

    if (m_aborted) {
        m_aborted = false;
        return;
    }

    const QByteArray body = reply->readAll();
    const int httpStatus = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    if (httpStatus == 0) {
        fail(Error::Network, reply->errorString());
        return;
    }

    if (httpStatus == 403 || httpStatus == 429) {
        fail(Error::RateLimited, QStringLiteral("GitHub API rate limit reached"));
        return;
    }
    if (httpStatus < 200 || httpStatus >= 300) {
        fail(Error::InvalidResponse,
             QStringLiteral("manifest download returned HTTP %1").arg(httpStatus));
        return;
    }

    bool ok = false;
    QString error;
    ReleaseManifest manifest = ReleaseManifest::fromJson(body, &ok, &error);
    if (!ok) {
        fail(Error::InvalidResponse, error);
        return;
    }

    ReleaseInfo merged = manifest.release();

    // Il tag GitHub e il manifest devono descrivere la stessa versione: un
    // disallineamento significa un manifest vecchio o manomesso.
    if (SemVer::parse(release.tag).compare(SemVer::parse(merged.version)) != 0) {
        fail(Error::InvalidResponse,
             QStringLiteral("manifest version %1 does not match tag %2")
                 .arg(merged.version, release.tag));
        return;
    }

    merged.tag = release.tag;
    if (merged.title.isEmpty()) merged.title = release.title;
    if (merged.body.isEmpty()) merged.body = release.body;
    if (!merged.releasedAt.isValid()) merged.releasedAt = release.releasedAt;
    if (merged.channel.isEmpty()) merged.channel = release.channel;
    merged.assetUrls = release.assetUrls;

    succeed(merged);
}

} // namespace nicoos::update
