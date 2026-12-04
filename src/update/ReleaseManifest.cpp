#include "nicoos/update/ReleaseManifest.hpp"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QRegularExpression>

namespace nicoos::update {

namespace {

bool readSha256(const QJsonValue& value, QString* sha256)
{
    if (!value.isString()) return false;
    const QString text = value.toString().trimmed().toLower();
    static const QRegularExpression pattern(QStringLiteral("^[0-9a-f]{64}$"));
    if (!pattern.match(text).hasMatch()) return false;
    *sha256 = text;
    return true;
}

bool readSize(const QJsonValue& value, qint64* size)
{
    if (value.isUndefined() || value.isNull()) return true;  // facoltativo
    if (!value.isDouble()) return false;
    const double number = value.toDouble();
    if (number < 0 || number != static_cast<double>(static_cast<qint64>(number))) return false;
    *size = static_cast<qint64>(number);
    return true;
}

} // namespace

QString statusName(UpdateStatus status)
{
    switch (status) {
    case UpdateStatus::Updated: return QStringLiteral("updated");
    case UpdateStatus::UpdateAvailable: return QStringLiteral("available");
    case UpdateStatus::UpdateRequired: return QStringLiteral("required");
    case UpdateStatus::Checking: return QStringLiteral("checking");
    case UpdateStatus::Error: return QStringLiteral("error");
    case UpdateStatus::Unknown: break;
    }
    return QStringLiteral("unknown");
}

QString ReleaseManifest::statusName(UpdateStatus status)
{
    return nicoos::update::statusName(status);
}

ReleaseManifest ReleaseManifest::fromJson(const QByteArray& data, bool* ok, QString* error)
{
    if (ok) *ok = false;
    const auto fail = [error](const QString& message) {
        if (error) *error = message;
        return ReleaseManifest{};
    };

    QJsonParseError parseError;
    const QJsonDocument document = QJsonDocument::fromJson(data, &parseError);
    if (parseError.error != QJsonParseError::NoError || !document.isObject()) {
        return fail(QStringLiteral("manifest.json: JSON non valido: %1").arg(parseError.errorString()));
    }

    const QJsonObject object = document.object();
    const QJsonValue schema = object.value(QStringLiteral("schema"));
    if (schema.isDouble() && schema.toInt() != 1) {
        return fail(QStringLiteral("manifest.json: schema non supportato: %1").arg(schema.toInt()));
    }

    ReleaseInfo release;

    bool versionValid = false;
    release.version = SemVer::normalize(object.value(QStringLiteral("version")).toString());
    SemVer::parse(release.version, &versionValid);
    if (!versionValid) {
        return fail(QStringLiteral("manifest.json: version non è una versione semantica valida"));
    }

    release.channel = object.value(QStringLiteral("channel")).toString().trimmed();
    if (release.channel.isEmpty()) release.channel = QStringLiteral("stable");
    release.mandatory = object.value(QStringLiteral("mandatory")).toBool(false);
    release.critical = object.value(QStringLiteral("critical")).toBool(false);

    const QJsonValue minimum = object.value(QStringLiteral("min_supported_version"));
    if (!minimum.isUndefined() && !minimum.isNull()) {
        const QString text = SemVer::normalize(minimum.toString());
        if (!SemVer::isValid(text)) {
            return fail(QStringLiteral("manifest.json: min_supported_version non valida"));
        }
        release.minSupportedVersion = text;
    }

    const QJsonValue releasedAt = object.value(QStringLiteral("released_at"));
    if (!releasedAt.isUndefined() && !releasedAt.isNull()) {
        release.releasedAt = QDateTime::fromString(releasedAt.toString(), Qt::ISODate);
        if (!release.releasedAt.isValid()) {
            return fail(QStringLiteral("manifest.json: released_at non valida"));
        }
    }

    const QJsonValue notes = object.value(QStringLiteral("notes"));
    if (!notes.isUndefined() && !notes.isNull()) {
        if (!notes.isObject()) return fail(QStringLiteral("manifest.json: notes deve essere un oggetto"));
        const QJsonObject notesObject = notes.toObject();
        for (auto it = notesObject.constBegin(); it != notesObject.constEnd(); ++it) {
            if (!it.value().isString()) {
                return fail(QStringLiteral("manifest.json: nota '%1' non è una stringa").arg(it.key()));
            }
            const QString text = it.value().toString().trimmed();
            if (!text.isEmpty()) release.notes.insert(it.key(), text);
        }
    }

    const QJsonValue assets = object.value(QStringLiteral("assets"));
    if (!assets.isObject() || assets.toObject().isEmpty()) {
        return fail(QStringLiteral("manifest.json: assets mancanti"));
    }
    static const QRegularExpression archPattern(QStringLiteral("^[a-z0-9_]+$"));
    const QJsonObject assetsObject = assets.toObject();
    for (auto it = assetsObject.constBegin(); it != assetsObject.constEnd(); ++it) {
        if (!archPattern.match(it.key()).hasMatch()) {
            return fail(QStringLiteral("manifest.json: architettura '%1' non valida").arg(it.key()));
        }
        if (!it.value().isObject()) {
            return fail(QStringLiteral("manifest.json: asset di '%1' non è un oggetto").arg(it.key()));
        }
        const QJsonObject entry = it.value().toObject();

        ReleaseAsset asset;
        asset.name = entry.value(QStringLiteral("name")).toString().trimmed();
        if (asset.name.isEmpty() || asset.name.contains(QLatin1Char('/'))) {
            return fail(QStringLiteral("manifest.json: nome del pacchetto di '%1' non valido").arg(it.key()));
        }
        if (!readSha256(entry.value(QStringLiteral("sha256")), &asset.sha256)) {
            return fail(QStringLiteral("manifest.json: sha256 di '%1' non valido").arg(it.key()));
        }
        if (!readSize(entry.value(QStringLiteral("size")), &asset.size)) {
            return fail(QStringLiteral("manifest.json: size di '%1' non valido").arg(it.key()));
        }
        const QJsonValue signature = entry.value(QStringLiteral("signature"));
        if (!signature.isUndefined() && !signature.isNull()) {
            if (!signature.isString() || signature.toString().trimmed().isEmpty()) {
                return fail(QStringLiteral("manifest.json: firma di '%1' non valida").arg(it.key()));
            }
            asset.signature = signature.toString().trimmed();
        }
        release.assets.insert(it.key(), asset);
    }

    ReleaseManifest manifest;
    manifest.m_release = release;
    manifest.m_valid = true;
    if (ok) *ok = true;
    return manifest;
}

UpdateStatus ReleaseManifest::evaluate(const ReleaseInfo& release, const QString& installedVersion,
                                        QString* reason)
{
    const auto setReason = [reason](const QString& text) {
        if (reason) *reason = text;
    };

    bool installedValid = false;
    const SemVer installed = SemVer::parse(installedVersion, &installedValid);
    if (!installedValid) {
        setReason(QStringLiteral("installed version is not semantic: %1").arg(installedVersion));
        return UpdateStatus::Error;
    }

    bool remoteValid = false;
    const SemVer remote = SemVer::parse(release.version, &remoteValid);
    if (!remoteValid) {
        setReason(QStringLiteral("release version is not semantic: %1").arg(release.version));
        return UpdateStatus::Error;
    }

    const int comparison = installed.compare(remote);
    if (comparison >= 0) {
        // Installata uguale o più recente dell'ultima stabile: c'è solo una
        // build di sviluppo in esecuzione, non un aggiornamento mancante.
        setReason(QString());
        return UpdateStatus::Updated;
    }

    if (release.mandatory || release.critical) {
        setReason(QStringLiteral("release marked mandatory"));
        return UpdateStatus::UpdateRequired;
    }

    if (!release.minSupportedVersion.isEmpty()) {
        bool minimumValid = false;
        const SemVer minimum = SemVer::parse(release.minSupportedVersion, &minimumValid);
        if (minimumValid && installed < minimum) {
            setReason(QStringLiteral("installed %1 is older than minimum supported %2")
                          .arg(installedVersion, release.minSupportedVersion));
            return UpdateStatus::UpdateRequired;
        }
    }

    setReason(QString());
    return UpdateStatus::UpdateAvailable;
}

QString ReleaseManifest::notesFor(const ReleaseInfo& release, const QString& language)
{
    const QString preferred = language.trimmed().toLower().section(QLatin1Char('_'), 0, 0);
    if (!preferred.isEmpty() && release.notes.contains(preferred)) return release.notes.value(preferred);
    if (release.notes.contains(QStringLiteral("en"))) return release.notes.value(QStringLiteral("en"));
    if (release.notes.contains(QStringLiteral("it"))) return release.notes.value(QStringLiteral("it"));
    for (auto it = release.notes.constBegin(); it != release.notes.constEnd(); ++it) {
        if (!it.value().trimmed().isEmpty()) return it.value();
    }
    return release.body;
}

} // namespace nicoos::update
