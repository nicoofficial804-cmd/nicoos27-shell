#pragma once

#include <QRegularExpression>
#include <QString>
#include <QStringList>

namespace nicoos::update {

// Versione semantica (semver.org 2.0.0).
//
// Il confronto è quello della specifica, non quello alfabetico delle stringhe:
// 1.10.0 è più recente di 1.9.0, e una pre-release (1.3.0-rc1) è *minore*
// della stessa versione stabile (1.3.0). Senza questo confronto il rilevamento
// degli aggiornamenti mentirebbe appena il numero supera una cifra.
class SemVer {
public:
    int major = 0;
    int minor = 0;
    int patch = 0;
    QStringList prerelease;
    QString build;

    // Restituisce una versione vuota con *ok = false se il testo non è una
    // versione semantica valida (un prefisso "v" o "V" è accettato, come nei
    // tag di GitHub). Non lancia eccezioni.
    static SemVer parse(const QString& text, bool* ok = nullptr);
    static bool isValid(const QString& text);
    // Toglie spazi e un prefisso "v"/"V", senza validare.
    static QString normalize(const QString& text);
    QString toString() const;

    bool isPrerelease() const { return !prerelease.isEmpty(); }
    int compare(const SemVer& other) const;

    bool operator==(const SemVer& other) const { return compare(other) == 0; }
    bool operator!=(const SemVer& other) const { return compare(other) != 0; }
    bool operator<(const SemVer& other) const { return compare(other) < 0; }
    bool operator>(const SemVer& other) const { return compare(other) > 0; }
    bool operator<=(const SemVer& other) const { return compare(other) <= 0; }
    bool operator>=(const SemVer& other) const { return compare(other) >= 0; }
};

inline QString SemVer::normalize(const QString& text)
{
    QString value = text.trimmed();
    if (value.startsWith(QLatin1Char('v')) || value.startsWith(QLatin1Char('V'))) {
        value.remove(0, 1);
    }
    return value;
}

inline SemVer SemVer::parse(const QString& text, bool* ok)
{
    if (ok) *ok = false;

    QString core = normalize(text);
    if (core.isEmpty()) return {};

    static const QRegularExpression numberPattern(
        QStringLiteral("^(0|[1-9][0-9]*)$"));
    static const QRegularExpression identifierPattern(
        QStringLiteral("^[0-9A-Za-z-]+$"));

    // Le informazioni di build (dopo '+') non contano nella precedenza, ma
    // devono comunque essere sintatticamente valide.
    QString build;
    const int plus = core.indexOf(QLatin1Char('+'));
    if (plus >= 0) {
        build = core.mid(plus + 1);
        core.truncate(plus);
        if (build.isEmpty()) return {};
        const QStringList parts = build.split(QLatin1Char('.'));
        for (const QString& part : parts) {
            if (!identifierPattern.match(part).hasMatch()) return {};
        }
    }

    QStringList prerelease;
    const int dash = core.indexOf(QLatin1Char('-'));
    if (dash >= 0) {
        const QString pre = core.mid(dash + 1);
        core.truncate(dash);
        if (pre.isEmpty()) return {};
        prerelease = pre.split(QLatin1Char('.'));
        for (const QString& id : std::as_const(prerelease)) {
            if (!identifierPattern.match(id).hasMatch()) return {};
            // Un identificatore solo numerico non può avere zeri iniziali.
            bool allDigits = !id.isEmpty();
            for (const QChar c : id) {
                if (!c.isDigit()) { allDigits = false; break; }
            }
            if (allDigits && !numberPattern.match(id).hasMatch()) return {};
        }
    }

    const QStringList parts = core.split(QLatin1Char('.'));
    if (parts.size() != 3) return {};

    int numbers[3] = {0, 0, 0};
    for (int i = 0; i < 3; ++i) {
        if (!numberPattern.match(parts.at(i)).hasMatch()) return {};
        bool converted = false;
        numbers[i] = parts.at(i).toInt(&converted);
        if (!converted) return {};
    }

    SemVer version;
    version.major = numbers[0];
    version.minor = numbers[1];
    version.patch = numbers[2];
    version.prerelease = prerelease;
    version.build = build;
    if (ok) *ok = true;
    return version;
}

inline bool SemVer::isValid(const QString& text)
{
    bool ok = false;
    parse(text, &ok);
    return ok;
}

inline QString SemVer::toString() const
{
    QString text = QStringLiteral("%1.%2.%3").arg(major).arg(minor).arg(patch);
    if (!prerelease.isEmpty()) text += QLatin1Char('-') + prerelease.join(QLatin1Char('.'));
    if (!build.isEmpty()) text += QLatin1Char('+') + build;
    return text;
}

namespace detail {

// -1: a < b, 0: uguali, 1: a > b, per due identificatori di pre-release.
inline int compareIdentifier(const QString& a, const QString& b)
{
    const auto isNumeric = [](const QString& value) {
        if (value.isEmpty()) return false;
        for (const QChar c : value) {
            if (!c.isDigit()) return false;
        }
        return true;
    };

    const bool aNumeric = isNumeric(a);
    const bool bNumeric = isNumeric(b);

    if (aNumeric && bNumeric) {
        // Confronto numerico senza overflow: prima la lunghezza, poi le cifre.
        if (a.size() != b.size()) return a.size() < b.size() ? -1 : 1;
        const int cmp = a.compare(b);
        return cmp < 0 ? -1 : (cmp > 0 ? 1 : 0);
    }
    if (aNumeric != bNumeric) return aNumeric ? -1 : 1;  // numerico < alfanumerico

    const int cmp = a.compare(b, Qt::CaseSensitive);
    return cmp < 0 ? -1 : (cmp > 0 ? 1 : 0);
}

} // namespace detail

inline int SemVer::compare(const SemVer& other) const
{
    if (major != other.major) return major < other.major ? -1 : 1;
    if (minor != other.minor) return minor < other.minor ? -1 : 1;
    if (patch != other.patch) return patch < other.patch ? -1 : 1;

    // Una versione senza pre-release è maggiore di una con pre-release.
    if (prerelease.isEmpty() && other.prerelease.isEmpty()) return 0;
    if (prerelease.isEmpty()) return 1;
    if (other.prerelease.isEmpty()) return -1;

    const int count = qMin(prerelease.size(), other.prerelease.size());
    for (int i = 0; i < count; ++i) {
        const int cmp = detail::compareIdentifier(prerelease.at(i), other.prerelease.at(i));
        if (cmp != 0) return cmp;
    }
    if (prerelease.size() == other.prerelease.size()) return 0;
    return prerelease.size() < other.prerelease.size() ? -1 : 1;
}

} // namespace nicoos::update
