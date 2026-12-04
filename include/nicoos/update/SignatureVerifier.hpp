#pragma once

#include <QString>

namespace nicoos::update {

// Verifica di una firma GPG detached (`.sig`) con la chiave pubblica delle
// release. Usa `gpgv` (nessun accesso al keyring dell'utente) e ripiega su
// `gpg` con un keyring esplicito. Se nessuno dei due è disponibile la firma
// non si può verificare: il chiamante decide se rifiutare la release.
class SignatureVerifier {
public:
    static bool available();
    static bool verify(const QString& file, const QString& signature,
                       const QString& keyring, QString* error);
};

} // namespace nicoos::update
