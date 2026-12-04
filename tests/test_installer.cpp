#include <QtTest>

#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QStandardPaths>
#include <QTemporaryDir>

#include "nicoos/update/UpdateInstaller.hpp"

using namespace nicoos::update;

namespace {

bool writeFile(const QString& path, const QByteArray& data,
               QFileDevice::Permissions permissions = QFileDevice::Permissions())
{
    QDir().mkpath(QFileInfo(path).absolutePath());
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly)) return false;
    if (file.write(data) != data.size()) return false;
    file.close();
    if (permissions == QFileDevice::Permissions()) {
        permissions = QFileDevice::ReadOwner | QFileDevice::WriteOwner;
    }
    return QFile::setPermissions(path, permissions);
}

QByteArray readFile(const QString& path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) return {};
    return file.readAll();
}

QString sha256File(const QString& path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) return {};
    return QString::fromLatin1(
        QCryptographicHash::hash(file.readAll(), QCryptographicHash::Sha256).toHex());
}

bool makeArchive(const QString& stage, const QString& archive)
{
    QProcess process;
    process.start(QStringLiteral("tar"),
                  {QStringLiteral("--zstd"), QStringLiteral("-cf"), archive,
                   QStringLiteral("-C"), stage, QStringLiteral("usr")});
    return process.waitForFinished(30000) && process.exitStatus() == QProcess::NormalExit &&
           process.exitCode() == 0;
}

QFileDevice::Permissions executablePermissions()
{
    return QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner |
           QFileDevice::ReadGroup | QFileDevice::ExeGroup |
           QFileDevice::ReadOther | QFileDevice::ExeOther;
}

// Crea un albero di installazione minimo ma completo, come quello prodotto da
// `cmake --install`.
void createInstallTree(const QString& root, const QString& version, const QByteArray& binary)
{
    writeFile(root + QStringLiteral("/usr/bin/nicoos-shell"), binary, executablePermissions());
    writeFile(root + QStringLiteral("/usr/share/nicoos-shell/version"),
              version.toUtf8() + '\n');
    writeFile(root + QStringLiteral("/usr/share/nicoos-shell/config/nicoos.conf.example"),
              QByteArrayLiteral("config\n"));
    writeFile(root + QStringLiteral("/usr/share/applications/nicoos-shell.desktop"),
              QByteArrayLiteral("[Desktop Entry]\nName=NicoOS Shell\n"));
    writeFile(root + QStringLiteral("/usr/lib/nicoos-shell/nicoos-shell-update-helper"),
              QByteArrayLiteral("#!/bin/sh\nexit 1\n"), executablePermissions());
}

struct Result {
    bool called = false;
    bool ok = false;
    UpdateInstaller::Error error = UpdateInstaller::Error::None;
    QString detail;
    bool rolledBack = false;
};

void connectResult(UpdateInstaller* installer, Result* result)
{
    QObject::connect(installer, &UpdateInstaller::finished, installer,
                     [result](bool ok, UpdateInstaller::Error error, const QString& detail,
                              bool rolledBack) {
                         result->called = true;
                         result->ok = ok;
                         result->error = error;
                         result->detail = detail;
                         result->rolledBack = rolledBack;
                     });
}

} // namespace

class InstallerTest : public QObject {
    Q_OBJECT

private slots:
    void initTestCase()
    {
        const QString helper =
            QStringLiteral(NICOOS_SHELL_SOURCE_DIR) + QStringLiteral("/packaging/nicoos-shell-update-helper");
        if (!QFileInfo::exists(helper)) QSKIP("helper di aggiornamento non trovato");
        if (QStandardPaths::findExecutable(QStringLiteral("bash")).isEmpty()) {
            QSKIP("bash non disponibile");
        }
        if (QStandardPaths::findExecutable(QStringLiteral("zstd")).isEmpty() ||
            QStandardPaths::findExecutable(QStringLiteral("tar")).isEmpty()) {
            QSKIP("tar/zstd non disponibili");
        }
        qputenv("NICOOS_SHELL_HELPER", helper.toUtf8());
    }

    void installAndRollback()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString root = dir.filePath(QStringLiteral("root"));
        const QString stage = dir.filePath(QStringLiteral("stage"));
        QDir().mkpath(root);

        createInstallTree(root, QStringLiteral("1.2.0"), QByteArrayLiteral("old"));
        createInstallTree(stage, QStringLiteral("1.3.0"), QByteArrayLiteral("new"));

        const QString archive = dir.filePath(QStringLiteral("nicoos-shell-1.3.0-x86_64.tar.zst"));
        QVERIFY(makeArchive(stage, archive));
        const QString checksum = sha256File(archive);
        QVERIFY(!checksum.isEmpty());

        qputenv("NICOOS_SHELL_ROOT", root.toUtf8());
        UpdateInstaller installer;

        Result installResult;
        connectResult(&installer, &installResult);
        installer.install(archive, QStringLiteral("1.3.0"), checksum);
        QTRY_VERIFY_WITH_TIMEOUT(installResult.called, 30000);
        QVERIFY2(installResult.ok, qPrintable(installResult.detail));

        QCOMPARE(readFile(root + QStringLiteral("/usr/share/nicoos-shell/version")).trimmed(),
                 QByteArrayLiteral("1.3.0"));
        QCOMPARE(readFile(root + QStringLiteral("/usr/bin/nicoos-shell")), QByteArrayLiteral("new"));
        QVERIFY(UpdateInstaller::hasBackup(root));

        Result rollbackResult;
        connectResult(&installer, &rollbackResult);
        installer.rollback();
        QTRY_VERIFY_WITH_TIMEOUT(rollbackResult.called, 30000);
        QVERIFY2(rollbackResult.ok, qPrintable(rollbackResult.detail));

        QCOMPARE(readFile(root + QStringLiteral("/usr/share/nicoos-shell/version")).trimmed(),
                 QByteArrayLiteral("1.2.0"));
        QCOMPARE(readFile(root + QStringLiteral("/usr/bin/nicoos-shell")), QByteArrayLiteral("old"));
        QVERIFY(!UpdateInstaller::hasBackup(root));
    }

    void failedChecksumKeepsPreviousVersion()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString root = dir.filePath(QStringLiteral("root"));
        const QString stage = dir.filePath(QStringLiteral("stage"));
        QDir().mkpath(root);

        createInstallTree(root, QStringLiteral("1.2.0"), QByteArrayLiteral("old"));
        createInstallTree(stage, QStringLiteral("1.3.0"), QByteArrayLiteral("new"));
        const QString archive = dir.filePath(QStringLiteral("archive.tar.zst"));
        QVERIFY(makeArchive(stage, archive));

        qputenv("NICOOS_SHELL_ROOT", root.toUtf8());
        UpdateInstaller installer;

        Result result;
        connectResult(&installer, &result);
        installer.install(archive, QStringLiteral("1.3.0"), QString(64, QLatin1Char('f')));
        QTRY_VERIFY_WITH_TIMEOUT(result.called, 30000);
        QVERIFY(!result.ok);
        QCOMPARE(result.error, UpdateInstaller::Error::InstallFailed);

        QCOMPARE(readFile(root + QStringLiteral("/usr/share/nicoos-shell/version")).trimmed(),
                 QByteArrayLiteral("1.2.0"));
        QCOMPARE(readFile(root + QStringLiteral("/usr/bin/nicoos-shell")), QByteArrayLiteral("old"));
        QVERIFY(!UpdateInstaller::hasBackup(root));
    }

    void versionMismatchKeepsPreviousVersion()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString root = dir.filePath(QStringLiteral("root"));
        const QString stage = dir.filePath(QStringLiteral("stage"));
        QDir().mkpath(root);

        createInstallTree(root, QStringLiteral("1.2.0"), QByteArrayLiteral("old"));
        createInstallTree(stage, QStringLiteral("1.3.0"), QByteArrayLiteral("new"));
        const QString archive = dir.filePath(QStringLiteral("archive.tar.zst"));
        QVERIFY(makeArchive(stage, archive));
        const QString checksum = sha256File(archive);

        qputenv("NICOOS_SHELL_ROOT", root.toUtf8());
        UpdateInstaller installer;

        Result result;
        connectResult(&installer, &result);
        installer.install(archive, QStringLiteral("1.2.9"), checksum);
        QTRY_VERIFY_WITH_TIMEOUT(result.called, 30000);
        QVERIFY(!result.ok);

        QCOMPARE(readFile(root + QStringLiteral("/usr/share/nicoos-shell/version")).trimmed(),
                 QByteArrayLiteral("1.2.0"));
        QCOMPARE(readFile(root + QStringLiteral("/usr/bin/nicoos-shell")), QByteArrayLiteral("old"));
        QVERIFY(!UpdateInstaller::hasBackup(root));
    }

    void rollbackWithoutBackupIsRejected()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString root = dir.filePath(QStringLiteral("root"));
        QDir().mkpath(root);

        qputenv("NICOOS_SHELL_ROOT", root.toUtf8());
        UpdateInstaller installer;
        Result result;
        connectResult(&installer, &result);
        installer.rollback();
        QTRY_VERIFY_WITH_TIMEOUT(result.called, 10000);
        QVERIFY(!result.ok);
        QCOMPARE(result.error, UpdateInstaller::Error::Rejected);
    }
};

QTEST_GUILESS_MAIN(InstallerTest)
#include "test_installer.moc"
