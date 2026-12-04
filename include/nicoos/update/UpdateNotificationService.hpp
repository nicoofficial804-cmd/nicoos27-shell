#pragma once

#include <QObject>
#include <QString>
#include <QTimer>

namespace nicoos::update {

class UpdateManager;

// Controllo periodico in background e notifica una sola volta per versione.
// L'intervallo viene da [update] check_interval_hours; 0 (o enabled=false)
// disattiva i controlli automatici, ma il pulsante "Controlla" resta attivo.
class UpdateNotificationService : public QObject {
    Q_OBJECT

public:
    explicit UpdateNotificationService(UpdateManager* manager, QObject* parent = nullptr);

    void start();

private:
    UpdateManager* m_manager;
    QTimer m_timer;
    QString m_lastNotifiedVersion;
};

} // namespace nicoos::update
