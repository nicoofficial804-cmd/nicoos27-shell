#pragma once

#include <QHash>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QVariantList>

namespace nicoos {

// Traduzioni della shell NicoOS.
//
// La lingua segue la locale della sessione (LANG/LC_MESSAGES), quindi quella
// scelta nell'installer e scritta in /etc/locale.conf; NICOOS_LANG permette di
// forzarla per una prova (`NICOOS_LANG=de nicoos-shell`).
//
// I cataloghi sono JSON dentro le risorse (`:/nicoos/i18n/<lingua>.json`) e
// vengono compilati nel binario: una lingua non può "mancare" sul sistema
// installato. L'italiano è la base, le altre lingue lo sovrascrivono, così una
// chiave non ancora tradotta resta in italiano invece di mostrare il nome
// tecnico della chiave.
//
// Uso da QML (dopo `import NicoOS.I18n 1.0`):
//     text: I18n.t("controlcenter.title")
//     text: I18n.t("overview.windows", [n, m])
// Uso da C++:
//     I18n::text("network.kind_none")
class I18n : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString language READ language NOTIFY languageChanged)

public:
    explicit I18n(QObject* parent = nullptr);

    static I18n& instance();

    // Testo tradotto nella lingua corrente.
    Q_INVOKABLE QString t(const QString& key) const;
    // Come t(), sostituendo %1…%9 con gli argomenti.
    Q_INVOKABLE QString t(const QString& key, const QVariantList& args) const;

    static QString text(const QString& key);
    // Come text(), sostituendo %1…%9 con gli argomenti.
    static QString text(const QString& key, const QVariantList& args);

    QString language() const;
    void setLanguage(const QString& code);

    static QStringList supportedLanguages();
    static QString detectLanguage();

signals:
    void languageChanged();

private:
    void load(const QString& code);
    static QHash<QString, QString> read(const QString& code);

    QString m_language;
    QHash<QString, QString> m_strings;
};

} // namespace nicoos
