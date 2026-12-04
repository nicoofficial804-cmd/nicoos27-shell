# Publishing a release

Releases are built by `.github/workflows/release.yml` on GitHub-hosted
runners (inside an `archlinux:latest` container) whenever a `v*` tag is
pushed. No self-hosted builder is required.

## 1. Bump the version

Versions follow [Semantic Versioning](https://semver.org): `MAJOR.MINOR.PATCH`.

```bash
# CMakeLists.txt
project(nicoos27-shell VERSION 1.4.0 LANGUAGES CXX)
```

Update `packaging/PKGBUILD` (`pkgver=1.4.0`, reset `pkgrel=1`) and add a
`CHANGELOG.md` section:

```markdown
## 1.4.0

### Added
- ...
```

The workflow refuses to publish if the tag (`v1.4.0`) does not match the CMake
project version.

## 2. Test locally

```bash
cmake -B build -S . -GNinja -DCMAKE_BUILD_TYPE=Release -DNICOOS_BUILD_TESTS=ON
cmake --build build
ctest --test-dir build --output-on-failure
python3 tools/check-i18n.py
bash -n packaging/nicoos-shell-update-helper
```

Build a local release layout and manifest exactly as CI does:

```bash
DESTDIR="$PWD/out/root" cmake --install build --prefix /usr
tools/make-release-assets.sh \
    --version 1.4.0 \
    --stage out/root \
    --dest out \
    --arch "$(uname -m)"
```

Inspect `out/manifest.json`, `out/*.sha256` and the archive contents
(`tar --zstd -tf out/*.tar.zst | head`). The archive must start with `usr/`.

## 3. Create the tag

A normal release:

```bash
git tag -a v1.4.0 -m "NicoOS Shell 1.4.0"
git push origin v1.4.0
```

A **mandatory** release (security, compatibility or a critical fix) carries
the metadata in the annotated tag, so it travels with the release and cannot
go stale in the repository:

```bash
git tag -a v1.4.0 -m "NicoOS Shell 1.4.0" \
    -m "NICOOS-MANDATORY: true" \
    -m "NICOOS-MIN-SUPPORTED: 1.2.0"
git push origin v1.4.0
```

`NICOOS-MIN-SUPPORTED` is optional. When set, every installation older than
that version is told the update is required even if `mandatory` were false.

## 4. What the workflow does

1. Installs Qt 6, LayerShellQt, CMake, Ninja, jq, zstd and GPG in Arch.
2. Verifies the tag against the CMake version.
3. Builds the shell and runs all updater tests.
4. Runs `tools/check-i18n.py` and shellcheck.
5. Installs into `out/root/usr` and calls `tools/make-release-assets.sh`.
6. Signs the archive when a signing key is configured.
7. Publishes a GitHub Release with:
   - `nicoos-shell-<version>-<arch>.tar.zst`
   - `nicoos-shell-<version>-<arch>.tar.zst.sha256`
   - `manifest.json`
   - `*.sig` (only when signed)

The workflow currently builds `x86_64`. `manifest.json` is
architecture-keyed, so an `aarch64` native builder can later publish the same
release layout for that architecture; clients without a matching asset get a
clear error instead of installing the wrong binary.

## 5. Signing (recommended)

Configure these in the repository settings:

| Kind | Name | Value |
|---|---|---|
| Secret | `NICOOS_SHELL_GPG_PRIVATE_KEY` | ASCII-armored private signing key |
| Secret | `NICOOS_SHELL_GPG_PASSPHRASE` | Key passphrase, if any |
| Variable | `NICOOS_SHELL_GPG_KEY` | Fingerprint of the signing key |

When the variable/secret are absent the workflow publishes an unsigned
release. The SHA-256 checksum is still mandatory for installation; signing
adds authenticity on top of integrity.

The matching public key is exported to a keyring installed on client systems:

```bash
gpg --export --armor "$FINGERPRINT" | gpg --dearmor > release-key.gpg
sudo install -Dm644 release-key.gpg /usr/share/nicoos-shell/keys/release-key.gpg
```

Clients verify with `[update] keyring=/usr/share/nicoos-shell/keys/release-key.gpg`.
A release that declares `signature` but whose signature does not verify is
refused.

## 6. After publishing

- Verify the release page lists `manifest.json` first or at least visibly.
- Run a real update on a test installation:
  ```bash
  nicoos-shell --version
  cat /usr/share/nicoos-shell/version
  ```
  then check the Updates panel, read the notes and install.
- Confirm the notification appears once per version.
- Confirm "Restore" brings back the previous version.
- For a mandatory release, confirm the panel shows the red
  **UPDATE REQUIRED** state and the mandatory hint.

## Manifest schema

```json
{
  "schema": 1,
  "version": "1.4.0",
  "channel": "stable",
  "released_at": "2026-12-04T10:00:00Z",
  "mandatory": false,
  "critical": false,
  "min_supported_version": "1.2.0",
  "notes": { "it": "..." },
  "assets": {
    "x86_64": {
      "name": "nicoos-shell-1.4.0-x86_64.tar.zst",
      "sha256": "<64 hex>",
      "size": 1234567,
      "signature": "nicoos-shell-1.4.0-x86_64.tar.zst.sig"
    }
  }
}
```

`critical` is accepted for compatibility with releases that mark a critical
fix separately; either `mandatory` or `critical` produces `UPDATE REQUIRED`.
