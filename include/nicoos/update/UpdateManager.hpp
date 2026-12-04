#pragma once

#include <QDateTime>
#include <QObject>
#include <QString>

#include "nicoos/update/GitHubReleaseChecker.hpp"
#include "nicoos/update/ReleaseManifest.hpp"
#include "nicoos/update/UpdateDownloader.hpp"
#include "nicoos/update/UpdateInstaller.hpp"

class QNetworkAccessManager;

namespace nicoos::update {

// Facciata del sistema di aggiornamento, esposta al QML come `updater`.
//
// Orchestrazione completa: controllo GitHub, download con checksum, verifica
// della firma, installazione privilegiata con backup e rollback. Ogni stato
// intermedio è una proprietà osservabile, così l'interfaccia non deve
// indovinare cosa sta succedendo.
class UpdateManager : public QObject {
    Q_OBJECT

    Q_PROPERTY(QString installedVersion READ installedVersion NOTIFY stateChanged)
    Q_PROPERTY(QString latestVersion READ latestVersion NOTIFY stateChanged)
    Q_PROPERTY(QString status READ status NOTIFY stateChanged)
    Q_PROPERTY(QString statusLabel READ statusLabel NOTIFY stateChanged)
    Q_PROPERTY(QString releaseNotes READ releaseNotes NOTIFY stateChanged)
    Q_PROPERTY(QString errorText READ errorText NOTIFY stateChanged)
    Q_PROPERTY(QString busyText READ busyText NOTIFY stateChanged)
    Q_PROPERTY(QString lastCheckedText READ lastCheckedText NOTIFY stateChanged)
    Q_PROPERTY(QString repository READ repository CONSTANT)
    Q_PROPERTY(bool busy READ busy NOTIFY stateChanged)
    Q_PROPERTY(bool updateAvailable READ updateAvailable NOTIFY stateChanged)
    Q_PROPERTY(bool updateRequired READ updateRequired NOTIFY stateChanged)
    Q_PROPERTY(bool canRollback READ canRollback NOTIFY stateChanged)
    Q_PROPERTY(bool autoCheck READ autoCheck NOTIFY stateChanged)
    Q_PROPERTY(int checkIntervalHours READ checkIntervalHours CONSTANT)
    Q_PROPERTY(int progress READ progress NOTIFY progressChanged)

public:
    explicit UpdateManager(QObject* parent = nullptr);
    ~UpdateManager() override;

    QString installedVersion() const { return m_installed; }
    QString latestVersion() const { return m_release.version; }
    QString status() const;
    QString statusLabel() const;
    QString releaseNotes() const;
    QString errorText() const { return m_error; }
    QString busyText() const;
    QString lastCheckedText() const;
    QString repository() const { return m_repository; }
    bool busy() const { return m_stage != Stage::Idle; }
    bool updateAvailable() const { return m_status == UpdateStatus::UpdateAvailable; }
    bool updateRequired() const { return m_status == UpdateStatus::UpdateRequired; }
    bool canRollback() const;
    bool autoCheck() const { return m_autoCheck; }
    int checkIntervalHours() const { return m_intervalHours; }
    int progress() const { return m_progress; }

    Q_INVOKABLE void checkForUpdates();
    Q_INVOKABLE void installUpdate();
    Q_INVOKABLE void cancel();
    Q_INVOKABLE void rollback();
    Q_INVOKABLE void refresh();

    // Versione installata in un albero di installazione (per prove e per
    // pacchetti). Ricade sulla versione compilata se il file non c'è.
    static QString installedVersionFrom(const QString& root);
    static QString architecture();

signals:
    void stateChanged();
    void progressChanged();

private:
    enum class Stage { Idle, Checking, Downloading, Verifying, Installing };

    void setStage(Stage stage);
    void emitState();
    void fail(const QString& error);
    void handleCheck(bool ok, const ReleaseInfo& release,
                     nicoos::update::GitHubReleaseChecker::Error error,
                     const QString& detail);
    void handleDownload(bool ok, const QString& path,
                        nicoos::update::UpdateDownloader::Error error,
                        const QString& detail);
    void handleInstall(bool ok, nicoos::update::UpdateInstaller::Error error,
                       const QString& detail, bool rolledBack);
    void startInstallation();

    QNetworkAccessManager* m_network;
    GitHubReleaseChecker* m_checker;
    UpdateDownloader* m_downloader;
    UpdateInstaller* m_installer;

    ReleaseInfo m_release;
    ReleaseAsset m_pendingAsset;
    QString m_pendingArchive;
    QString m_pendingSignature;
    QString m_pendingSignatureUrl;
    QString m_installed;
    QString m_error;
    QString m_repository;
    QString m_keyring;
    QDateTime m_lastChecked;

    bool m_requireSignature{false};
    bool m_includePrerelease{false};
    bool m_autoCheck{true};
    bool m_downloadingSignature{false};
    bool m_rollbackInProgress{false};
    bool m_cancelled{false};
    int m_intervalHours{6};
    int m_progress{0};
    UpdateStatus m_status{UpdateStatus::Unknown};
    Stage m_stage{Stage::Idle};
};

} // namespace nicoos::update
