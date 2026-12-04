#include "nicoos/update/UpdateManager.hpp"

#include "nicoos/ConfigManager.hpp"
#include "nicoos/I18n.hpp"
#include "nicoos/Notify.hpp"
#include "nicoos/update/GitHubReleaseChecker.hpp"
#include "nicoos/update/SignatureVerifier.hpp"
#include "nicoos/update/UpdateDownloader.hpp"
#include "nicoos/update/UpdateInstaller.hpp"

#include <QDir>
#include <QFile>
#include <QLocale>
#include <QNetworkAccessManager>
#include <QStandardPaths>
#include <QSysInfo>

namespace nicoos::update {

UpdateManager::UpdateManager(QObject* parent)
    : QObject(parent),
      m_network(new QNetworkAccessManager(this)),
      m_checker(new GitHubReleaseChecker(m_network, this)),
      m_downloader(new UpdateDownloader(m_network, this)),
      m_installer(new UpdateInstaller(this))
{
    const ConfigManager& config = ConfigManager::instance();
    m_repository = config.updateRepository();
    m_intervalHours = config.updateCheckIntervalHours();
    m_includePrerelease = config.updateIncludePrerelease();
    m_requireSignature = config.updateRequireSignature();
    m_keyring = config.updateKeyringPath();
    m_autoCheck = config.updateEnabled() && m_intervalHours > 0;

    connect(m_checker, &GitHubReleaseChecker::finished, this, &UpdateManager::handleCheck);

    connect(m_downloader, &UpdateDownloader::progress, this,
            [this](qint64 received, qint64 total) {
                if (m_stage != Stage::Downloading && m_stage != Stage::Verifying) return;
                const int percent = total > 0 ? int((received * 100) / total) : 0;
                m_progress = m_downloadingSignature
                                 ? 50 + qBound(0, percent, 100) * 10 / 100
                                 : qBound(0, percent, 100) * 50 / 100;
                emit progressChanged();
                emit stateChanged();
            });
    connect(m_downloader, &UpdateDownloader::finished, this, &UpdateManager::handleDownload);
    connect(m_installer, &UpdateInstaller::progress, this,
            [this](int percent, const QString&) {
                if (m_stage != Stage::Installing && m_stage != Stage::Verifying) return;
                setStage(percent < 25 ? Stage::Verifying : Stage::Installing);
                m_progress = 60 + qBound(0, percent, 100) * 40 / 100;
                emit progressChanged();
                emit stateChanged();
            });
    connect(m_installer, &UpdateInstaller::finished, this, &UpdateManager::handleInstall);

    refresh();
}

UpdateManager::~UpdateManager() = default;

QString UpdateManager::installedVersionFrom(const QString& root)
{
    const QString override = qEnvironmentVariable("NICOOS_SHELL_VERSION_FILE");
    QString path = override;
    if (path.isEmpty()) {
        path = QDir(root).filePath(QStringLiteral("usr/share/nicoos-shell/version"));
    }

    QFile file(path);
    if (file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        const QString text = QString::fromUtf8(file.readAll()).trimmed();
        if (!text.isEmpty()) return text;
    }
    return QStringLiteral(NICOOS_SHELL_VERSION);
}

QString UpdateManager::architecture()
{
    const QString arch = QSysInfo::currentCpuArchitecture().toLower();
    if (arch == QStringLiteral("arm64") || arch == QStringLiteral("aarch64")) {
        return QStringLiteral("aarch64");
    }
    if (arch == QStringLiteral("x86_64") || arch == QStringLiteral("amd64")) {
        return QStringLiteral("x86_64");
    }
    return arch;
}

QString UpdateManager::status() const
{
    return statusName(m_status);
}

QString UpdateManager::statusLabel() const
{
    return I18n::text(QStringLiteral("update.status_") + status());
}

QString UpdateManager::releaseNotes() const
{
    return ReleaseManifest::notesFor(m_release, I18n::instance().language());
}

QString UpdateManager::busyText() const
{
    if (!busy()) return QString();
    switch (m_stage) {
    case Stage::Downloading:
        return I18n::instance().t(QStringLiteral("update.downloading"),
                                  {QString::number(m_progress)});
    case Stage::Verifying:
        return I18n::text(QStringLiteral("update.verifying"));
    case Stage::Installing:
        return I18n::text(QStringLiteral("update.installing"));
    case Stage::Checking:
        return I18n::text(QStringLiteral("update.status_checking"));
    case Stage::Idle:
        break;
    }
    return QString();
}

QString UpdateManager::lastCheckedText() const
{
    if (!m_lastChecked.isValid()) {
        return I18n::text(QStringLiteral("update.never_checked"));
    }
    return QLocale().toString(m_lastChecked, QLocale::ShortFormat);
}

bool UpdateManager::canRollback() const
{
    return m_stage == Stage::Idle && UpdateInstaller::hasBackup(UpdateInstaller::defaultRoot());
}

void UpdateManager::setStage(Stage stage)
{
    m_stage = stage;
}

void UpdateManager::emitState()
{
    emit stateChanged();
    emit progressChanged();
}

void UpdateManager::fail(const QString& error)
{
    m_stage = Stage::Idle;
    m_status = UpdateStatus::Error;
    m_error = error;
    m_progress = 0;
    emitState();
}

void UpdateManager::refresh()
{
    m_installed = installedVersionFrom(UpdateInstaller::defaultRoot());

    if (!SemVer::isValid(m_installed)) {
        m_status = UpdateStatus::Error;
        m_error = I18n::instance().t(QStringLiteral("update.invalid_version"), {m_installed});
    } else if (!SemVer::isValid(m_release.version)) {
        m_status = UpdateStatus::Unknown;
        m_error.clear();
    } else {
        m_status = ReleaseManifest::evaluate(m_release, m_installed);
        m_error.clear();
    }

    m_progress = 0;
    emitState();
}

void UpdateManager::checkForUpdates()
{
    if (m_stage != Stage::Idle) return;

    m_error.clear();
    m_status = UpdateStatus::Checking;
    m_stage = Stage::Checking;
    emitState();

    m_checker->checkLatest(m_repository, m_includePrerelease);
}

void UpdateManager::handleCheck(bool ok, const ReleaseInfo& release,
                                GitHubReleaseChecker::Error error, const QString& detail)
{
    if (m_stage != Stage::Checking) return;

    m_stage = Stage::Idle;
    m_lastChecked = QDateTime::currentDateTime();

    if (!ok) {
        if (error == GitHubReleaseChecker::Error::RateLimited) {
            m_error = I18n::text(QStringLiteral("update.rate_limited"));
        } else if (error == GitHubReleaseChecker::Error::Network) {
            m_error = I18n::text(QStringLiteral("update.network_error"));
        } else {
            m_error = I18n::text(QStringLiteral("update.invalid_release"));
        }
        m_status = UpdateStatus::Error;
        qWarning() << "[UpdateManager] update check failed:" << detail;
        emitState();
        return;
    }

    m_release = release;
    m_installed = installedVersionFrom(UpdateInstaller::defaultRoot());

    if (!SemVer::isValid(m_installed)) {
        m_status = UpdateStatus::Error;
        m_error = I18n::instance().t(QStringLiteral("update.invalid_version"), {m_installed});
    } else {
        QString reason;
        m_status = ReleaseManifest::evaluate(release, m_installed, &reason);
        if (m_status == UpdateStatus::Error) {
            m_error = I18n::instance().t(QStringLiteral("update.invalid_version"), {release.version});
        } else {
            m_error.clear();
        }
    }

    emitState();
}

void UpdateManager::installUpdate()
{
    if (m_stage != Stage::Idle) return;
    if (m_status != UpdateStatus::UpdateAvailable && m_status != UpdateStatus::UpdateRequired) {
        return;
    }

    const QString arch = architecture();
    if (!m_release.hasAsset(arch)) {
        m_status = UpdateStatus::Error;
        m_error = I18n::instance().t(QStringLiteral("update.no_asset"), {arch});
        emitState();
        return;
    }

    const ReleaseAsset asset = m_release.asset(arch);
    const QString url = m_release.assetUrls.value(asset.name);
    if (url.isEmpty()) {
        fail(I18n::text(QStringLiteral("update.invalid_release")));
        return;
    }

    QString signatureUrl;
    if (!asset.signature.isEmpty()) {
        signatureUrl = m_release.assetUrls.value(asset.signature);
        if (signatureUrl.isEmpty()) {
            fail(I18n::text(QStringLiteral("update.signature_failed")));
            return;
        }
    } else if (m_requireSignature) {
        fail(I18n::text(QStringLiteral("update.signature_missing")));
        return;
    }

    m_pendingAsset = asset;
    m_pendingSignatureUrl = signatureUrl;
    m_downloadingSignature = false;
    m_rollbackInProgress = false;

    const QString cacheDir = QStandardPaths::writableLocation(QStandardPaths::CacheLocation) +
                             QStringLiteral("/nicoos/updates/") + m_release.version;
    QDir().mkpath(cacheDir);
    m_pendingArchive = cacheDir + QLatin1Char('/') + asset.name;
    m_pendingSignature = signatureUrl.isEmpty()
                             ? QString()
                             : cacheDir + QLatin1Char('/') + asset.signature;

    m_error.clear();
    m_progress = 0;
    m_stage = Stage::Downloading;
    emitState();

    m_downloader->fetch(QUrl(url), m_pendingArchive, asset.sha256, asset.size);
}

void UpdateManager::handleDownload(bool ok, const QString& path,
                                   UpdateDownloader::Error error, const QString& detail)
{
    if (m_cancelled) {
        m_cancelled = false;
        return;
    }
    if (m_stage != Stage::Downloading && m_stage != Stage::Verifying) return;

    if (!ok) {
        if (error == UpdateDownloader::Error::Checksum) {
            fail(I18n::text(QStringLiteral("update.checksum_failed")));
        } else if (error == UpdateDownloader::Error::Network) {
            fail(I18n::instance().t(QStringLiteral("update.error"),
                                    {I18n::text(QStringLiteral("update.network_error"))}));
        } else if (error == UpdateDownloader::Error::Cancelled) {
            return;
        } else {
            fail(I18n::text(QStringLiteral("update.invalid_release")));
        }
        qWarning() << "[UpdateManager] update download failed:" << detail;
        return;
    }

    if (!m_downloadingSignature && !m_pendingSignatureUrl.isEmpty()) {
        m_downloadingSignature = true;
        m_stage = Stage::Verifying;
        m_progress = 55;
        emitState();
        m_downloader->fetch(QUrl(m_pendingSignatureUrl), m_pendingSignature, QString(), -1);
        Q_UNUSED(path)
        return;
    }

    if (m_downloadingSignature && path != m_pendingSignature) {
        fail(I18n::text(QStringLiteral("update.signature_failed")));
        return;
    }

    startInstallation();
}

void UpdateManager::startInstallation()
{
    if (!m_pendingAsset.signature.isEmpty()) {
        QString signatureError;
        if (!SignatureVerifier::verify(m_pendingArchive, m_pendingSignature, m_keyring,
                                       &signatureError)) {
            qWarning() << "[UpdateManager] signature rejected:" << signatureError;
            m_stage = Stage::Idle;
            m_status = UpdateStatus::Error;
            m_error = I18n::text(QStringLiteral("update.signature_failed"));
            emitState();
            return;
        }
    }

    m_stage = Stage::Installing;
    m_progress = 60;
    emitState();
    m_installer->install(m_pendingArchive, m_release.version, m_pendingAsset.sha256);
}

void UpdateManager::handleInstall(bool ok, UpdateInstaller::Error error,
                                  const QString& detail, bool rolledBack)
{
    if (m_cancelled) {
        m_cancelled = false;
        return;
    }
    if (m_stage != Stage::Installing && m_stage != Stage::Verifying) return;

    m_stage = Stage::Idle;
    m_installed = installedVersionFrom(UpdateInstaller::defaultRoot());

    if (ok) {
        m_progress = 100;
        if (m_rollbackInProgress) {
            m_rollbackInProgress = false;
            m_status = SemVer::isValid(m_release.version)
                           ? ReleaseManifest::evaluate(m_release, m_installed)
                           : UpdateStatus::Unknown;
            m_error.clear();
            notifyUser(I18n::text(QStringLiteral("update.title")),
                       I18n::text(QStringLiteral("update.rollback_ok")));
        } else {
            m_status = UpdateStatus::Updated;
            m_error.clear();
            notifyUser(I18n::text(QStringLiteral("update.install_ok")),
                       I18n::text(QStringLiteral("update.restart_hint")));
        }
        emitState();
        return;
    }

    m_rollbackInProgress = false;
    m_pendingAsset = {};
    m_pendingArchive.clear();
    m_pendingSignature.clear();
    m_pendingSignatureUrl.clear();
    m_downloadingSignature = false;

    if (error == UpdateInstaller::Error::Cancelled) {
        m_status = UpdateStatus::Unknown;
        m_error.clear();
        m_progress = 0;
        emitState();
        return;
    }

    m_progress = 0;
    m_status = UpdateStatus::Error;
    if (rolledBack || error == UpdateInstaller::Error::RolledBack) {
        m_error = I18n::text(QStringLiteral("update.install_failed"));
    } else {
        m_error = I18n::text(QStringLiteral("update.install_failed_no_rollback"));
    }
    qWarning() << "[UpdateManager] update install failed:" << detail;
    notifyUser(I18n::text(QStringLiteral("update.title")), m_error);
    emitState();
}

void UpdateManager::rollback()
{
    if (m_stage != Stage::Idle) return;
    if (!UpdateInstaller::hasBackup(UpdateInstaller::defaultRoot())) {
        m_status = UpdateStatus::Error;
        m_error = I18n::text(QStringLiteral("update.rollback_failed"));
        emitState();
        return;
    }

    m_rollbackInProgress = true;
    m_error.clear();
    m_progress = 0;
    m_stage = Stage::Installing;
    emitState();
    m_installer->rollback();
}

void UpdateManager::cancel()
{
    if (m_stage == Stage::Idle) return;
    m_cancelled = true;
    m_checker->abort();
    m_downloader->abort();
    m_installer->abort();

    m_stage = Stage::Idle;
    m_status = UpdateStatus::Unknown;
    m_error.clear();
    m_progress = 0;
    m_rollbackInProgress = false;
    m_downloadingSignature = false;
    emitState();
}

} // namespace nicoos::update
