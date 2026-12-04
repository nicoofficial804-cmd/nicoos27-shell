#!/usr/bin/env python3
"""tools/check-i18n.py — verifica le traduzioni di NicoOS Shell.

Controlla che:

* i cataloghi it/en/fr/es/de abbiano le stesse chiavi, senza valori vuoti e
  con gli stessi segnaposto (%1, {nome});
* ogni chiave usata dal QML e dal C++ esista nei cataloghi;
* nessuna stringa visibile all'utente resti scritta a mano nel QML o nelle
  notifiche C++.

Non compila nulla e non modifica file. Uscita 0 se è tutto coerente, 1 con
l'elenco dei problemi altrimenti. Gira in CI e prima di una release.
"""

from __future__ import annotations

import json
import re
import sys
from pathlib import Path

PROJ = Path(__file__).resolve().parent.parent
I18N = PROJ / "resources" / "i18n"
QML_DIR = PROJ / "resources" / "qml"
SRC = PROJ / "src"

LANGUAGES = ("it", "en", "fr", "es", "de")
errors: list[str] = []


def error(message: str) -> None:
    errors.append(message)


def rel(path: Path) -> str:
    try:
        return str(path.relative_to(PROJ))
    except ValueError:
        return str(path)


# ---------------------------------------------------------------------------
# 1. Cataloghi
# ---------------------------------------------------------------------------
catalogs: dict[str, dict] = {}
for code in LANGUAGES:
    path = I18N / f"{code}.json"
    if not path.is_file():
        error(f"catalogo mancante: {rel(path)}")
        continue
    try:
        data = json.loads(path.read_text(encoding="utf-8"))
    except json.JSONDecodeError as exc:
        error(f"{rel(path)}: JSON non valido: {exc}")
        continue
    if not isinstance(data, dict):
        error(f"{rel(path)}: deve essere un oggetto chiave/valore")
        continue
    catalogs[code] = data


def slots(text: str) -> list[str]:
    return sorted(re.findall(r"%[0-9]", text)) + sorted(
        re.findall(r"\{[^}]+\}", text)
    )


if "it" in catalogs:
    base = catalogs["it"]
    for code, data in catalogs.items():
        for missing in sorted(set(base) - set(data)):
            error(f"i18n/{code}.json: manca la chiave '{missing}'")
        for extra in sorted(set(data) - set(base)):
            error(f"i18n/{code}.json: chiave non presente in it.json: '{extra}'")
        for key, value in data.items():
            if not isinstance(value, str) or not value.strip():
                error(f"i18n/{code}.json: '{key}' è vuota")
                continue
            if key in base and isinstance(base[key], str) and slots(base[key]) != slots(value):
                error(
                    f"i18n/{code}.json: segnaposto diversi da it.json per '{key}' "
                    f"({slots(base[key])} vs {slots(value)})"
                )

# ---------------------------------------------------------------------------
# 2. Chiavi usate dal codice
# ---------------------------------------------------------------------------
used: set[str] = set()
for path in sorted(QML_DIR.glob("*.qml")):
    used |= set(re.findall(r'I18n\.t\(\s*"([^"]+)"', path.read_text(encoding="utf-8")))
for path in sorted(SRC.rglob("*.cpp")):
    used |= set(re.findall(r'I18n::text\(\s*"([^"]+)"', path.read_text(encoding="utf-8")))

if "it" in catalogs:
    for key in sorted(used - set(catalogs["it"])):
        error(f"chiave usata nel codice ma assente dai cataloghi: '{key}'")

# ---------------------------------------------------------------------------
# 3. QML: nessun testo fisso
# ---------------------------------------------------------------------------
ALLOWED_QML = {"NicoOS"}
FORMAT_ONLY = re.compile(r"^[HhmsdMy:.,\-/ ]+$")

for path in sorted(QML_DIR.glob("*.qml")):
    text = path.read_text(encoding="utf-8")
    for match in re.finditer(
        r'\b(text|placeholderText|title|toolTipText)\s*:\s*"((?:[^"\\]|\\.)*)"', text
    ):
        prop, value = match.group(1), match.group(2)
        if value in ALLOWED_QML or value.startswith("\\u") or FORMAT_ONLY.match(value):
            continue
        error(f"{rel(path)} ({prop}): testo non tradotto: {value!r}")

# ---------------------------------------------------------------------------
# 4. C++: notifiche senza testi fissi
# ---------------------------------------------------------------------------
NOTIFY_LITERAL = re.compile(r"\b(?:notifyUser|notify)\(\s*\"")
ITALIAN_WORDS = (
    "Immagine",
    "Password errata",
    "Nessun blocco",
    "Blocco schermo non",
    "Registrazione non",
    "Registrazione salvata",
    "Nessun video",
    "Sfondo non",
    "Uscita non",
    "Hyprland non si",
    "Installa swaybg",
    "Installa wf-recorder",
    "Luce notturna non",
    "Caffeina non",
    "Profili energetici non",
    "Screenshot non",
    "Screenshot salvato",
)

for path in sorted(SRC.rglob("*.cpp")):
    for lineno, line in enumerate(path.read_text(encoding="utf-8").splitlines(), 1):
        if line.strip().startswith(("//", "*", "/*")):
            continue
        if NOTIFY_LITERAL.search(line):
            error(f"{rel(path)}:{lineno}: notifica con testo fisso (usa I18n::text)")
        for word in ITALIAN_WORDS:
            if word in line:
                error(f"{rel(path)}:{lineno}: testo italiano fisso: '{word}'")

# ---------------------------------------------------------------------------
# Esito
# ---------------------------------------------------------------------------
if errors:
    print(f"Traduzioni NON coerenti ({len(errors)} problemi):", file=sys.stderr)
    for message in errors:
        print(f"  - {message}", file=sys.stderr)
    sys.exit(1)

print(
    f"Traduzioni coerenti: {len(catalogs)} lingue, "
    f"{len(catalogs.get('it', {}))} chiavi, {len(used)} chiavi usate dal codice"
)
