#pragma once

#include <QDateTime>
#include <QHash>
#include <QString>

#include "nicoos/update/SemVer.hpp"

namespace nicoos::update {

enum class UpdateStatus {
    Updated,          // installata == ultima stabile
    UpdateAvailable,  // esiste una versione più nuova
    UpdateRequired,   // obbligatorio: sicurezza, compatibilità o bug critico
    Checking,
    Unknown,          // nessun controllo fatto o versione locale ignota
    Error,
};

// Nome stabile ("updated", "available", …) usato dal QML per scegliere la
// chiave di traduzione e il colore, senza confrontare testi tradotti.
QString statusName(UpdateStatus status);

struct ReleaseAsset {
    QString name;
    QString sha256;   // esadecimale minuscolo, 64 caratteri
    qint64 size = -1;  // -1 se la release non lo dichiara
    QString signature; // nome del file di firma, vuoto se non firmata
};

struct ReleaseInfo {
    QString version;  // versione semantica normalizzata (senza "v")
    QString tag;      // tag GitHub originale (es. "v1.3.0")
    QString title;
    QString body;     // note di rilascio dal corpo della release GitHub
    QString channel = QStringLiteral("stable");
    QDateTime releasedAt;
    bool mandatory = false;
    bool critical = false;
    QString minSupportedVersion;
    QHash<QString, QString> notes;      // lingua -> note
    QHash<QString, ReleaseAsset> assets;  // architettura -> pacchetto
    QHash<QString, QString> assetUrls;   // nome file -> URL di download

    bool hasAsset(const QString& architecture) const
    {
        return assets.contains(architecture);
    }
    ReleaseAsset asset(const QString& architecture) const
    {
        return assets.value(architecture);
    }
};

// Lettura del file `manifest.json` pubblicato come asset della release.
//
// Il manifest è l'unica fonte per checksum, obbligatorietà e note: una release
// senza manifest non viene installata, perché non se ne potrebbe verificare
// l'integrità.
class ReleaseManifest {
public:
    static ReleaseManifest fromJson(const QByteArray& data, bool* ok, QString* error);

    // UPDATED / UPDATE AVAILABLE / UPDATE REQUIRED, oppure Error se una delle
    // due versioni non è valida.
    static UpdateStatus evaluate(const ReleaseInfo& release, const QString& installedVersion,
                                 QString* reason = nullptr);
    static QString statusName(UpdateStatus status);
    static QString notesFor(const ReleaseInfo& release, const QString& language);

    bool isValid() const { return m_valid; }
    const ReleaseInfo& release() const { return m_release; }
    UpdateStatus status(const QString& installedVersion, QString* reason = nullptr) const
    {
        return evaluate(m_release, installedVersion, reason);
    }

private:
    ReleaseInfo m_release;
    bool m_valid = false;
};

} // namespace nicoos::update
