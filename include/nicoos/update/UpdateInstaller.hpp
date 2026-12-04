#pragma once

#include <QObject>
#include <QProcess>
#include <QString>

namespace nicoos::update {

// Esegue l'installazione vera e propria tramite un helper privilegiato
// (`pkexec` su un sistema normale). L'helper crea sempre un backup completo
// della shell installata prima di sostituire un solo file; se qualcosa va
// storto ripristina il backup e lo dichiara.
//
// Per le prove e per l'impacchettamento (DESTDIR) `NICOOS_SHELL_ROOT` sposta
// l'intero albero di installazione in una directory temporanea e l'helper
// viene invocato direttamente, senza pkexec.
class UpdateInstaller : public QObject {
    Q_OBJECT

public:
    enum class Error {
        None,
        HelperMissing,
        Rejected,       // niente backup da ripristinare
        InstallFailed,
        RolledBack,     // installazione fallita, backup ripristinato
        RollbackFailed,
        Cancelled,
    };
    Q_ENUM(Error)

    explicit UpdateInstaller(QObject* parent = nullptr);

    static QString defaultRoot();
    static QString defaultHelperPath();
    static QString backupDir(const QString& root);
    static bool hasBackup(const QString& root);

    void install(const QString& archive, const QString& version, const QString& sha256);
    void rollback();
    void abort();
    bool busy() const { return m_process != nullptr; }

signals:
    void progress(int percent, const QString& phase);
    void finished(bool ok, nicoos::update::UpdateInstaller::Error error,
                  const QString& detail, bool rolledBack);

private:
    void start(const QStringList& arguments, const QString& phase);
    void consumeOutput();
    void handleFinished(int exitCode, QProcess::ExitStatus status);
    void emitFinished(bool ok, Error error, const QString& detail, bool rolledBack);

    QProcess* m_process{nullptr};
    QString m_output;
    QString m_lineBuffer;
    QString m_lastPhase;
    bool m_cancelled{false};
};

} // namespace nicoos::update
