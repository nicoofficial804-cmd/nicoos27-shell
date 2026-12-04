#include "nicoos/I18n.hpp"

#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocale>
#include <QVariant>

namespace nicoos {

namespace {

// "fr_FR.UTF-8@euro" -> "fr"; stringhe non riconosciute -> vuoto.
QString normalize(const QString& raw) {
    QString code = raw.trimmed().toLower();
    code = code.section('@', 0, 0).section('.', 0, 0).section('_', 0, 0);
    code = code.trimmed();
    return code;
}

} // namespace

I18n::I18n(QObject* parent) : QObject(parent) {
    m_language = detectLanguage();
    load(m_language);
}

I18n& I18n::instance() {
    static I18n instance;
    return instance;
}

QStringList I18n::supportedLanguages() {
    return {QStringLiteral("it"), QStringLiteral("en"), QStringLiteral("fr"),
            QStringLiteral("es"), QStringLiteral("de")};
}

QString I18n::detectLanguage() {
    QString code;

    // Prova forzata (utile per provare una lingua senza cambiare la locale).
    const QByteArray forced = qgetenv("NICOOS_LANG");
    if (!forced.isEmpty()) code = normalize(QString::fromLocal8Bit(forced));

    // La stessa precedenza di POSIX per i messaggi.
    if (code.isEmpty()) {
        for (const char* variable : {"LC_ALL", "LC_MESSAGES", "LANG"}) {
            const QByteArray value = qgetenv(variable);
            if (!value.isEmpty()) {
                code = normalize(QString::fromLocal8Bit(value));
                break;
            }
        }
    }

    if (code.isEmpty()) code = normalize(QLocale::system().name());
    if (!supportedLanguages().contains(code)) return QStringLiteral("it");
    return code;
}

void I18n::load(const QString& code) {
    // La lingua base è l'italiano: qualunque chiave mancante resta in italiano.
    m_strings = read(QStringLiteral("it"));
    if (code != QStringLiteral("it")) {
        const QHash<QString, QString> overlay = read(code);
        for (auto it = overlay.constBegin(); it != overlay.constEnd(); ++it) {
            m_strings.insert(it.key(), it.value());
        }
    }
}

QHash<QString, QString> I18n::read(const QString& code) {
    QHash<QString, QString> strings;
    QFile file(QStringLiteral(":/nicoos/i18n/%1.json").arg(code));
    if (!file.open(QIODevice::ReadOnly)) return strings;

    const QJsonDocument document = QJsonDocument::fromJson(file.readAll());
    if (!document.isObject()) return strings;

    const QJsonObject object = document.object();
    for (auto it = object.constBegin(); it != object.constEnd(); ++it) {
        if (it.value().isString()) strings.insert(it.key(), it.value().toString());
    }
    return strings;
}

QString I18n::language() const { return m_language; }

void I18n::setLanguage(const QString& code) {
    const QString normalized = normalize(code);
    if (normalized == m_language || !supportedLanguages().contains(normalized)) return;
    m_language = normalized;
    load(m_language);
    emit languageChanged();
}

QString I18n::t(const QString& key) const {
    return m_strings.value(key, key);
}

QString I18n::t(const QString& key, const QVariantList& args) const {
    QString text = t(key);
    for (int i = 0; i < args.size(); ++i) {
        text.replace(QStringLiteral("%") + QString::number(i + 1), args.at(i).toString());
    }
    return text;
}

QString I18n::text(const QString& key) { return instance().t(key); }

QString I18n::text(const QString& key, const QVariantList& args)
{
    return instance().t(key, args);
}

} // namespace nicoos
