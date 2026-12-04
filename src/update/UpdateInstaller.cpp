#include "nicoos/update/UpdateInstaller.hpp"

#include <QDir>
#include <QFileInfo>
#include <QRegularExpression>
#include <QStandardPaths>

namespace nicoos::update {

namespace {

int percentForPhase(const QString& phase)
{
    if (phase == QStringLiteral("extracting")) return 5;
    if (phase == QStringLiteral("verifying")) return 15;
    if (phase == QStringLiteral("backing-up")) return 25;
    if (phase == QStringLiteral("installing")) return 40;
    if (phase == QStringLiteral("rolling-back")) return 50;
    if (phase == QStringLiteral("done")) return 100;
    return -1;
}

} // namespace

UpdateInstaller::UpdateInstaller(QObject* parent) : QObject(parent) {}

QString UpdateInstaller::defaultRoot()
{
    const QString root = qEnvironmentVariable("NICOOS_SHELL_ROOT");
    return root.isEmpty() ? QStringLiteral("/") : root;
}

QString UpdateInstaller::defaultHelperPath()
{
    const QString override = qEnvironmentVariable("NICOOS_SHELL_HELPER");
    if (!override.isEmpty()) return override;
    return QStringLiteral("/usr/lib/nicoos-shell/nicoos-shell-update-helper");
}

QString UpdateInstaller::backupDir(const QString& root)
{
    const QString override = qEnvironmentVariable("NICOOS_SHELL_BACKUP_DIR");
    if (!override.isEmpty()) return override;
    return QDir(root).filePath(QStringLiteral("var/lib/nicoos-shell/backups"));
}

bool UpdateInstaller::hasBackup(const QString& root)
{
    const QFileInfo latest(QDir(backupDir(root)).filePath(QStringLiteral("latest")));
    return latest.exists() || latest.isSymLink();
}

void UpdateInstaller::install(const QString& archive, const QString& version,
                              const QString& sha256)
{
    if (busy()) return;

    const QString root = defaultRoot();
    QStringList arguments{
        QStringLiteral("install"),
        QStringLiteral("--root"), root,
        QStringLiteral("--archive"), archive,
        QStringLiteral("--version"), version,
    };
    if (!sha256.trimmed().isEmpty()) {
        arguments << QStringLiteral("--sha256") << sha256.trimmed().toLower();
    }
    start(arguments, QStringLiteral("installing"));
}

void UpdateInstaller::rollback()
{
    if (busy()) return;

    const QString root = defaultRoot();
    if (!hasBackup(root)) {
        emitFinished(false, Error::Rejected, QStringLiteral("no backup to restore"), false);
        return;
    }
    start({QStringLiteral("rollback"), QStringLiteral("--root"), root},
          QStringLiteral("rolling-back"));
}

void UpdateInstaller::start(const QStringList& arguments, const QString& phase)
{
    const QString helper = defaultHelperPath();
    const QFileInfo helperInfo(helper);
    if (!helperInfo.exists() || !helperInfo.isFile()) {
        emitFinished(false, Error::HelperMissing,
                     QStringLiteral("update helper not found: %1").arg(helper), false);
        return;
    }
    if (!helperInfo.isExecutable()) {
        emitFinished(false, Error::HelperMissing,
                     QStringLiteral("update helper is not executable: %1").arg(helper), false);
        return;
    }

    const QString root = defaultRoot();
    QString program = helper;
    QStringList args = arguments;

    if (root == QStringLiteral("/")) {
        const QString pkexec = QStandardPaths::findExecutable(QStringLiteral("pkexec"));
        if (pkexec.isEmpty()) {
            emitFinished(false, Error::HelperMissing,
                         QStringLiteral("pkexec is not installed (polkit)"), false);
            return;
        }
        program = pkexec;
        args.prepend(helper);
    }

    m_output.clear();
    m_lineBuffer.clear();
    m_lastPhase = phase;
    m_cancelled = false;

    m_process = new QProcess(this);
    m_process->setProcessChannelMode(QProcess::MergedChannels);
    connect(m_process, &QProcess::readyRead, this, &UpdateInstaller::consumeOutput);
    connect(m_process, &QProcess::finished, this, &UpdateInstaller::handleFinished);
    connect(m_process, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error != QProcess::FailedToStart) return;
        if (m_process) {
            m_process->deleteLater();
            m_process = nullptr;
        }
        emitFinished(false, Error::HelperMissing,
                     QStringLiteral("cannot start update helper"), false);
    });

    emit progress(0, m_lastPhase);
    m_process->start(program, args);
}

void UpdateInstaller::consumeOutput()
{
    if (!m_process) return;
    const QString chunk = QString::fromLocal8Bit(m_process->readAll());
    m_output += chunk;

    m_lineBuffer += chunk;
    const QStringList lines = m_lineBuffer.split(QLatin1Char('\n'));
    m_lineBuffer = lines.last();

    for (int i = 0; i + 1 < lines.size(); ++i) {
        const QString line = lines.at(i).trimmed();
        if (line.isEmpty()) continue;

        if (line.startsWith(QStringLiteral("PHASE "))) {
            m_lastPhase = line.mid(6).trimmed();
            const int percent = percentForPhase(m_lastPhase);
            if (percent >= 0) emit progress(percent, m_lastPhase);
            continue;
        }
        if (line.startsWith(QStringLiteral("PROGRESS "))) {
            bool ok = false;
            const int percent = line.mid(9).trimmed().toInt(&ok);
            if (ok) emit progress(qBound(0, percent, 100), m_lastPhase);
        }
    }
}

void UpdateInstaller::handleFinished(int exitCode, QProcess::ExitStatus status)
{
    if (!m_process) return;

    QProcess* process = m_process;
    // Legge l'output rimasto (compreso "rolled-back") prima di azzerare il
    // puntatore usato da consumeOutput().
    consumeOutput();
    m_process = nullptr;
    process->deleteLater();

    if (m_cancelled) {
        m_cancelled = false;
        emitFinished(false, Error::Cancelled, QString(), false);
        return;
    }

    const bool ok = status == QProcess::NormalExit && exitCode == 0;
    const bool rolledBack = m_output.contains(QStringLiteral("rolled-back"));
    const QString detail = ok ? QString() : m_output.trimmed().right(3000);

    if (ok) {
        emit progress(100, QStringLiteral("done"));
        emitFinished(true, Error::None, QString(), false);
        return;
    }

    emitFinished(false, rolledBack ? Error::RolledBack : Error::InstallFailed, detail, rolledBack);
}

void UpdateInstaller::abort()
{
    if (!m_process) return;
    m_cancelled = true;
    m_process->kill();
}

void UpdateInstaller::emitFinished(bool ok, Error error, const QString& detail, bool rolledBack)
{
    emit finished(ok, error, detail, rolledBack);
}

} // namespace nicoos::update
