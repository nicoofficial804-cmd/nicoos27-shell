#!/usr/bin/env bash
#
# tools/make-release-assets.sh — crea gli asset di una release della shell.
#
# Da un albero già installato (DESTDIR con usr/) produce:
#   nicoos-shell-<versione>-<arch>.tar.zst
#   nicoos-shell-<versione>-<arch>.tar.zst.sha256
#   manifest.json           (letto dall'aggiornatore)
#   *.sig                   (solo con --sign-key e gpg disponibile)
#
# Le note vengono dalla sezione corrispondente di CHANGELOG.md.
#
# Uso:
#   tools/make-release-assets.sh --version 1.3.0 --stage out/root --dest out
#   tools/make-release-assets.sh ... --sign-key <fingerprint> --mandatory
#
# Uscita 0 in caso di successo, 2 su uso errato, 1 su errore.
set -Eeuo pipefail

PROJ=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)
VERSION=""
STAGE=""
DEST=""
ARCH=$(uname -m)
SIGN_KEY=${NICOOS_SHELL_GPG_KEY:-}
MANDATORY=false
MIN_SUPPORTED=""

die() { printf 'ERRORE: %s\n' "$*" >&2; exit 1; }
usage() {
    cat <<'EOF'
uso: tools/make-release-assets.sh --version X.Y.Z --stage DIR --dest DIR [opzioni]

  --version X.Y.Z      versione della release (semantica)
  --stage DIR          albero installato che contiene usr/
  --dest DIR           directory di uscita degli asset
  --arch ARCH          architettura (default: uname -m)
  --sign-key FPR       firma l'archivio con GPG (o NICOOS_SHELL_GPG_KEY)
  --mandatory          marca l'aggiornamento come obbligatorio
  --min-supported VER  versione minima supportata (aggiornamento obbligatorio
                       per installazioni più vecchie)
EOF
}

while (( $# )); do
    case $1 in
        --version) (( $# >= 2 )) || { usage >&2; exit 2; }; VERSION=$2; shift 2 ;;
        --stage) (( $# >= 2 )) || { usage >&2; exit 2; }; STAGE=$2; shift 2 ;;
        --dest) (( $# >= 2 )) || { usage >&2; exit 2; }; DEST=$2; shift 2 ;;
        --arch) (( $# >= 2 )) || { usage >&2; exit 2; }; ARCH=$2; shift 2 ;;
        --sign-key) (( $# >= 2 )) || { usage >&2; exit 2; }; SIGN_KEY=$2; shift 2 ;;
        --mandatory) MANDATORY=true; shift ;;
        --min-supported) (( $# >= 2 )) || { usage >&2; exit 2; }; MIN_SUPPORTED=$2; shift 2 ;;
        -h|--help) usage; exit 0 ;;
        *) printf 'opzione sconosciuta: %s\n' "$1" >&2; usage >&2; exit 2 ;;
    esac
done

[[ -n $VERSION ]] || { usage >&2; exit 2; }
[[ $VERSION =~ ^[0-9]+\.[0-9]+\.[0-9]+([-+][0-9A-Za-z.-]+)?$ ]] \
    || die "versione non semantica: $VERSION"
[[ -n $STAGE && -d $STAGE/usr ]] || die "--stage deve contenere usr/"
[[ -n $DEST ]] || { usage >&2; exit 2; }
[[ $ARCH =~ ^[a-z0-9_]+$ ]] || die "architettura non valida: $ARCH"
command -v tar >/dev/null 2>&1 || die "tar non è installato"
command -v sha256sum >/dev/null 2>&1 || die "sha256sum non è installato"
command -v zstd >/dev/null 2>&1 || die "zstd non è installato"
command -v jq >/dev/null 2>&1 || die "jq non è installato"

[[ -f $STAGE/usr/share/nicoos-shell/version ]] \
    || die "versione installata assente dallo stage: usr/share/nicoos-shell/version"
installed=$(tr -d '[:space:]' < "$STAGE/usr/share/nicoos-shell/version")
[[ $installed == "$VERSION" ]] \
    || die "lo stage contiene la versione $installed, attesa $VERSION"
[[ -x $STAGE/usr/bin/nicoos-shell ]] || die "usr/bin/nicoos-shell assente dallo stage"
[[ -f $STAGE/usr/lib/nicoos-shell/nicoos-shell-update-helper ]] \
    || die "helper di aggiornamento assente dallo stage"

mkdir -p -- "$DEST"

name="nicoos-shell-$VERSION-$ARCH.tar.zst"
archive="$DEST/$name"
rm -f -- "$archive" "$archive.sha256" "$archive.sig"

# L'archivio contiene usr/ come radice, così l'helper può estrarlo e
# sostituire i percorsi senza ambiguità.
tar --zstd -cf "$archive" -C "$STAGE" usr

sha=$(sha256sum -- "$archive" | awk '{ print $1 }')
size=$(stat -c %s -- "$archive")
( cd -- "$DEST" && sha256sum -- "$name" > "$name.sha256" )

signature=""
if [[ -n $SIGN_KEY ]]; then
    command -v gpg >/dev/null 2>&1 || die "gpg richiesto per firmare la release"
    gpg --batch --list-secret-keys -- "$SIGN_KEY" >/dev/null 2>&1 \
        || die "chiave segreta GPG '$SIGN_KEY' non trovata"
    sign_args=(--batch --yes --armor --detach-sign --local-user "$SIGN_KEY")
    if [[ -n ${NICOOS_SHELL_GPG_PASSPHRASE:-} ]]; then
        printf '%s' "$NICOOS_SHELL_GPG_PASSPHRASE" \
            | gpg "${sign_args[@]}" --pinentry-mode loopback --passphrase-fd 0 \
                --output "$archive.sig" "$archive"
    else
        gpg "${sign_args[@]}" --output "$archive.sig" "$archive"
    fi
    gpg --batch --verify "$archive.sig" "$archive" >/dev/null 2>&1 \
        || die "la firma appena creata non verifica"
    signature="$name.sig"
fi

# Note di rilascio: la sezione "## <versione>" del changelog.
notes=$(awk -v version="$VERSION" '
    $0 ~ "^##[[:space:]]+" version "([[:space:]]|$)" { inside = 1; next }
    inside && /^##[[:space:]]/ { exit }
    inside { print }
' "$PROJ/CHANGELOG.md")
[[ -n ${notes//[[:space:]]/} ]] || notes="NicoOS Shell $VERSION"
released_at=$(date -u +%Y-%m-%dT%H:%M:%SZ)

jq -n \
    --arg version "$VERSION" \
    --arg arch "$ARCH" \
    --arg name "$name" \
    --arg sha "$sha" \
    --argjson size "$size" \
    --arg signature "$signature" \
    --arg released "$released_at" \
    --argjson mandatory "$MANDATORY" \
    --arg min "$MIN_SUPPORTED" \
    --arg notes "$notes" \
    '{
        schema: 1,
        version: $version,
        channel: "stable",
        released_at: $released,
        mandatory: $mandatory,
        critical: $mandatory,
        notes: { it: $notes },
        assets: {
            ($arch): ({
                name: $name,
                sha256: $sha,
                size: $size
            } + (if $signature != "" then { signature: $signature } else {} end))
        }
    } + (if $min != "" then { min_supported_version: $min } else {} end)' \
    > "$DEST/manifest.json"

printf 'asset creati in %s\n' "$DEST"
printf '  %s\n  %s\n  manifest.json\n' "$name" "$name.sha256"
[[ -n $signature ]] && printf '  %s\n' "$signature"
printf '  sha256: %s\n' "$sha"
exit 0
