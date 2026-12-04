#include "nicoos/update/SignatureVerifier.hpp"

#include <QFileInfo>
#include <QProcess>
#include <QStandardPaths>

namespace nicoos::update {

bool SignatureVerifier::available()
{
    return !QStandardPaths::findExecutable(QStringLiteral("gpgv")).isEmpty() ||
           !QStandardPaths::findExecutable(QStringLiteral("gpg")).isEmpty();
}

bool SignatureVerifier::verify(const QString& file, const QString& signature,
                               const QString& keyring, QString* error)
{
    const auto fail = [error](const QString& message) {
        if (error) *error = message;
        return false;
    };

    if (!QFileInfo::exists(file)) return fail(QStringLiteral("file to verify is missing"));
    if (!QFileInfo::exists(signature)) return fail(QStringLiteral("signature is missing"));
    if (keyring.isEmpty() || !QFileInfo::exists(keyring)) {
        return fail(QStringLiteral("release keyring is missing: %1").arg(keyring));
    }

    const QString gpgv = QStandardPaths::findExecutable(QStringLiteral("gpgv"));
    const QString gpg = QStandardPaths::findExecutable(QStringLiteral("gpg"));

    QProcess process;
    process.setProcessChannelMode(QProcess::MergedChannels);
    if (!gpgv.isEmpty()) {
        process.start(gpgv, {QStringLiteral("--keyring"), keyring, signature, file});
    } else if (!gpg.isEmpty()) {
        process.start(gpg, {QStringLiteral("--batch"), QStringLiteral("--no-tty"),
                            QStringLiteral("--no-default-keyring"),
                            QStringLiteral("--keyring"), keyring,
                            QStringLiteral("--verify"), signature, file});
    } else {
        return fail(QStringLiteral("gpgv and gpg are both missing"));
    }

    if (!process.waitForFinished(20000)) {
        process.kill();
        process.waitForFinished(2000);
        return fail(QStringLiteral("signature verification timed out"));
    }

    if (process.exitStatus() != QProcess::NormalExit || process.exitCode() != 0) {
        const QString output = QString::fromLocal8Bit(process.readAll()).trimmed();
        return fail(output.isEmpty() ? QStringLiteral("signature does not verify") : output);
    }

    return true;
}

} // namespace nicoos::update
