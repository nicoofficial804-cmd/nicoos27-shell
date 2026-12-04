#!/usr/bin/env bash
#
# tools/publish-repo.sh — pubblica questa directory come repository GitHub
# indipendente.
#
# Non viene eseguito dalla build: serve una sola volta, quando si crea il
# repository dedicato della shell. Richiede `gh` autenticato.
#
#   tools/publish-repo.sh
#   NICOOS_SHELL_REPO=nicoofficial804-cmd/nicoos27-shell tools/publish-repo.sh
#
# Il repository locale deve essere già inizializzato e avere almeno un commit
# (vedi README). Se il repository remoto esiste, viene aggiunto come `origin` e
# push; altrimenti viene creato pubblico.
set -Eeuo pipefail

REPO=${NICOOS_SHELL_REPO:-nicoofficial804-cmd/nicoos27-shell}
BRANCH=${NICOOS_SHELL_BRANCH:-main}

# Lo script può essere invocato da qualunque directory: git deve lavorare sul
# repository della shell, non su quello della distribuzione che lo contiene.
PROJ=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)
cd -- "$PROJ"

die() { printf 'ERRORE: %s\n' "$*" >&2; exit 1; }

command -v gh >/dev/null 2>&1 || die "gh (GitHub CLI) non è installato"
command -v git >/dev/null 2>&1 || die "git non è installato"
gh auth status >/dev/null 2>&1 || die "esegui prima: gh auth login"

git rev-parse --is-inside-work-tree >/dev/null 2>&1 \
    || die "esegui questo script dalla radice del repository nicoos27-shell"
git rev-parse --verify HEAD >/dev/null 2>&1 \
    || die "nessun commit: crea il primo commit prima di pubblicare"

if [[ -n $(git status --porcelain) ]]; then
    die "working tree non pulito: committa o metti in stash le modifiche"
fi

if gh repo view "$REPO" >/dev/null 2>&1; then
    printf 'repository %s già esistente: aggiungo origin e push\n' "$REPO"
    if git remote get-url origin >/dev/null 2>&1; then
        git remote set-url origin "https://github.com/$REPO.git"
    else
        git remote add origin "https://github.com/$REPO.git"
    fi
    git push -u origin "$BRANCH"
else
    printf 'creo il repository pubblico %s\n' "$REPO"
    gh repo create "$REPO" \
        --public \
        --source . \
        --remote origin \
        --push \
        --description "Native Qt6/Hyprland desktop shell for NicoOS 27 Extreme, with a verified GitHub Releases updater"
fi

gh repo edit "$REPO" \
    --add-topic nicoos \
    --add-topic hyprland \
    --add-topic wayland \
    --add-topic qt6 \
    --add-topic linux-desktop \
    --add-topic updater || true

printf '\nRepository pubblicato: https://github.com/%s\n' "$REPO"
printf 'Prossimo passo: crea il tag della release\n'
printf '  git tag -a v%s -m "NicoOS Shell %s"\n' \
    "$(sed -n 's/^project(nicoos27-shell VERSION \([0-9.]*\).*/\1/p' CMakeLists.txt | head -1)" \
    "$(sed -n 's/^project(nicoos27-shell VERSION \([0-9.]*\).*/\1/p' CMakeLists.txt | head -1)"
