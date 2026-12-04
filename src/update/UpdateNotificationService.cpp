#include "nicoos/update/UpdateNotificationService.hpp"

#include "nicoos/ConfigManager.hpp"
#include "nicoos/I18n.hpp"
#include "nicoos/Notify.hpp"
#include "nicoos/update/UpdateManager.hpp"

#include <QTimer>

namespace nicoos::update {

UpdateNotificationService::UpdateNotificationService(UpdateManager* manager, QObject* parent)
    : QObject(parent), m_manager(manager)
{
    if (!m_manager) return;

    connect(m_manager, &UpdateManager::stateChanged, this, [this] {
        if (m_manager->busy()) return;
        if (!m_manager->updateAvailable() && !m_manager->updateRequired()) return;

        const QString version = m_manager->latestVersion();
        if (version.isEmpty() || version == m_lastNotifiedVersion) return;
        m_lastNotifiedVersion = version;

        const QString title = I18n::text(
            m_manager->updateRequired() ? QStringLiteral("update.required_title")
                                        : QStringLiteral("update.available_title"));
        notifyUser(title, I18n::text(QStringLiteral("update.available_body"), {version}));
    });
}

void UpdateNotificationService::start()
{
    if (!m_manager) return;

    const ConfigManager& config = ConfigManager::instance();
    if (!config.updateEnabled() || config.updateCheckIntervalHours() <= 0) return;

    const int intervalMs = config.updateCheckIntervalHours() * 60 * 60 * 1000;
    m_timer.setInterval(intervalMs);
    m_timer.setSingleShot(false);
    connect(&m_timer, &QTimer::timeout, m_manager, &UpdateManager::checkForUpdates);
    m_timer.start();

    // Non rallentare l'avvio della sessione: il primo controllo parte dopo un
    // minuto, quando pannello e finestre hanno già trovato la loro GPU.
    QTimer::singleShot(60000, m_manager, &UpdateManager::checkForUpdates);
}

} // namespace nicoos::update
