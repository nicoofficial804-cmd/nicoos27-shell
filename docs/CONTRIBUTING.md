# Contributing

Thanks for helping with NicoOS Shell. This repository is maintained
independently from the NicoOS distribution; changes here are consumed by the
distribution through GitHub Releases.

## Before you start

- Use an issue or discussion for large changes, new dependencies or changes
  to the update protocol.
- Security issues: do not open a public issue with exploit details. Contact
  the maintainer listed in the repository profile.
- Keep pull requests focused. Do not mix refactors, translations and behaviour
  changes in one patch.

## Build and test

```bash
cmake -B build -S . -GNinja -DCMAKE_BUILD_TYPE=Debug -DNICOOS_BUILD_TESTS=ON
cmake --build build
ctest --test-dir build --output-on-failure
python3 tools/check-i18n.py
bash -n packaging/nicoos-shell-update-helper
```

`layer-shell-qt` is optional at build time but required for a real panel. CI
builds with it; do not silence the CMake warning.

The tests must not touch the host installation. The installer suite runs the
real helper against a temporary `--root` through `NICOOS_SHELL_ROOT`.

## Code conventions

- C++20, Qt 6, four-space indentation, no tabs.
- Public headers live in `include/nicoos/`, implementation in `src/`.
- The only Hyprland IPC layer is `src/hyprland/`; do not call `hyprctl` from
  widgets or clients.
- Update logic belongs in `include/nicoos/update/` and `src/update/`. The QML
  must stay a view over `UpdateManager` properties.
- Never execute or install unverified artifacts. Checksums are mandatory; any
  new download path must verify a SHA-256 before publishing the file.
- Do not write outside the helper's fixed path list. User configuration is
  never touched by an update.

## UI strings and translations

Every user-visible string must go through `I18n.t()` in QML or
`I18n::text()` in C++. Add the key to **all five** catalogues
(`resources/i18n/{it,en,fr,es,de}.json`) with identical `%1` placeholders.
`tools/check-i18n.py` rejects missing keys, empty values, placeholder
mismatches and hard-coded QML text.

The Italian catalogue is the base language; missing keys in another language
fall back to Italian at runtime, but CI requires completeness anyway.

## Update protocol changes

When changing the manifest, the checker or the helper:

1. Update `docs/UPDATES.md` and `docs/RELEASING.md`.
2. Keep old releases installable where possible; a client must not accept a
   manifest it cannot verify.
3. Add or adjust a test in `tests/` for the new state or failure.
4. Run the full suite before opening the pull request.

## Commits and pull requests

- Write a short imperative subject. Explain *why* in the body when the change
  is not obvious.
- Reference the issue (`Fixes #12`).
- Include the commands you ran and their result.
- Do not commit build directories, release artifacts, keys or logs.

## Versioning

Semantic Versioning is used for the shell and for the update protocol.
`MAJOR` changes may require an update; `MINOR` adds compatible features;
`PATCH` fixes bugs. Mandatory compatibility updates are expressed through
`min_supported_version` in the release manifest, not by changing the version
scheme.
