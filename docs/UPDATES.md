# Shell updates

NicoOS Shell updates itself from **GitHub Releases** published by this
repository. The updater is part of the shell: there is no separate service,
daemon or package to keep in sync.

## Components

| Component | Class | Responsibility |
|---|---|---|
| Version manager | `nicoos::update::SemVer`, `UpdateManager` | Read `/usr/share/nicoos-shell/version`, parse and compare semantic versions |
| GitHub release checker | `GitHubReleaseChecker` | Call the GitHub API, select the latest stable release, download `manifest.json`, classify errors |
| Update downloader | `UpdateDownloader` | Stream the archive to a `.part` file while hashing it, emit progress, publish only after verification |
| Integrity verification | `UpdateDownloader`, `SignatureVerifier`, helper | SHA-256 always; optional GPG detached signature; helper re-checks the archive |
| Update installer | `UpdateInstaller`, `nicoos-shell-update-helper` | Extract, validate, back up, replace atomically via `pkexec` |
| Backup and rollback manager | `nicoos-shell-update-helper` | Full backup in `/var/lib/nicoos-shell/backups/`, automatic restore on error, manual rollback |
| Update notification service | `UpdateNotificationService` | Configurable periodic checks and one notification per version |

The QML surface (`resources/qml/Updates.qml`) and the control-center card talk
only to `UpdateManager`; they never touch the network or the filesystem.

## Installed version

The authoritative local version is:

```
/usr/share/nicoos-shell/version
```

It contains a single semantic version such as `1.3.0`. The shell installed by
CMake or by the package always writes it. If the file is missing (for example
a source-tree run), `UpdateManager` falls back to the version compiled into the
binary. `nicoos-shell --version` prints the compiled version.

## Release manifest

Every release must publish a `manifest.json` asset. A release without it is
reported as invalid and is never installed, because checksums and mandatory
flags cannot be verified.

```json
{
  "schema": 1,
  "version": "1.3.0",
  "channel": "stable",
  "released_at": "2026-12-04T10:00:00Z",
  "mandatory": false,
  "critical": false,
  "min_supported_version": "1.2.0",
  "notes": {
    "it": "Correzioni e nuove funzioni.",
    "en": "Fixes and new features."
  },
  "assets": {
    "x86_64": {
      "name": "nicoos-shell-1.3.0-x86_64.tar.zst",
      "sha256": "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef",
      "size": 1234567,
      "signature": "nicoos-shell-1.3.0-x86_64.tar.zst.sig"
    }
  }
}
```

Rules enforced by the parser:

- `version` and `min_supported_version` must be valid semantic versions;
- every asset needs a 64-character hexadecimal SHA-256 and a plain file name;
- architecture keys are lowercase (`x86_64`, `aarch64`);
- `notes` is keyed by language; missing languages fall back to `en`, then `it`;
- `signature` is optional; if present it must name an asset of the release;
- the tag (`v1.3.0`) and the manifest version must match.

## Status evaluation

| Installed vs. latest stable | Manifest | State |
|---|---|---|
| equal, or installed is newer | any | 🟢 `UPDATED` |
| installed older | `mandatory=false`, `critical=false`, installed ≥ `min_supported_version` | 🟡 `UPDATE AVAILABLE` |
| installed older | `mandatory=true` or `critical=true` | 🔴 `UPDATE REQUIRED` |
| installed older | installed < `min_supported_version` | 🔴 `UPDATE REQUIRED` |
| installed version invalid | any | error (never silently "up to date") |

Comparisons are semantic, not lexical: `1.10.0 > 1.9.9`, and `1.3.0-rc1 <
1.3.0`. Build metadata is ignored.

## Detection flow

1. `UpdateManager::checkForUpdates()` sets the state to checking and calls the
   checker with `[update] repository`.
2. The checker requests `GET /repos/<owner>/<repo>/releases/latest` (or
   `/releases?per_page=30` when pre-releases are enabled, selecting the highest
   semantic version).
3. It finds the `manifest.json` asset in the release and downloads it.
4. It validates the tag/manifest match and returns a `ReleaseInfo`.
5. `ReleaseManifest::evaluate()` produces the state.
6. `UpdateNotificationService` notifies once per new version when the state is
   available or required.

Error mapping:

| Situation | User-visible result |
|---|---|
| No connection, DNS, TLS, timeout | "Cannot reach GitHub." |
| HTTP 403/429 with exhausted quota | "GitHub request limit reached. Try again later." |
| HTTP 404 | "The GitHub release is not valid." |
| Invalid JSON/tag/manifest | "The GitHub release is not valid." |
| Release without `manifest.json` | "The GitHub release is not valid." |

The 15-second request timeout avoids hanging the interface; the control center
stays usable while checking.

## Installation flow

1. The manager picks the asset for the current architecture
   (`x86_64`/`aarch64` from `QSysInfo`). A missing architecture is reported,
   not guessed.
2. `UpdateDownloader` downloads to
   `~/.cache/nicoos/updates/<version>/<asset>` through a `.part` file,
   calculating SHA-256 as data arrives and showing progress.
3. If the manifest declares a signature, the `.sig` asset is downloaded and
   verified with `gpgv` (or `gpg`) against `[update] keyring`. A declared
   signature that cannot be verified aborts the update. With
   `require_signature=true`, an unsigned release is refused too.
4. `pkexec /usr/lib/nicoos-shell/nicoos-shell-update-helper install ...` runs
   as root. The helper:
   - re-computes the archive SHA-256;
   - extracts into a temporary directory under the target filesystem;
   - requires `usr/bin/nicoos-shell`, the helper itself and a version file
     matching the requested version;
   - copies the current tree to
     `/var/lib/nicoos-shell/backups/<UTC timestamp>-<old version>/`;
   - replaces files and directories with atomic renames;
   - records `/var/lib/nicoos-shell/update-info`.
5. The running shell process is untouched: the new binary is used the next
   time the session starts. The UI says so after a successful update.

User configuration (`~/.config/nicoos/`) is never part of the archive and is
never modified. Only the shell paths listed in the helper are touched.

## Rollback

- **Automatic:** the helper installs an `ERR` trap after creating the backup.
  Any failure in extraction or replacement restores every backed-up path and
  prints `rolled-back`; `UpdateManager` reports that the previous version was
  restored.
- **Manual:** "Restore" in the Updates panel (visible when a backup exists)
  runs `nicoos-shell-update-helper rollback --root /`. The restored tree is
  the complete previous installation, not just the binary.

After a successful rollback the `latest` backup pointer is removed, so a
second rollback cannot silently restore an older state. Older timestamped
backups remain until the administrator removes them.

Backups are root-owned and relatively small (the shell binary, QML resources
compiled into it, icons, config example and integration files).

## Configuration

```ini
[update]
enabled=true
repository=nicoofficial804-cmd/nicoos27-shell
check_interval_hours=6
include_prerelease=false
require_signature=false
#keyring=/usr/share/nicoos-shell/keys/release-key.gpg
```

- `enabled=false` or `check_interval_hours=0`: no background checks and no
  automatic notifications. Manual checks still work.
- The interval is clamped to 0–168 hours.
- `include_prerelease=true` is for testers; stable systems should keep it off.
- `repository` accepts only `owner/name`, so a malformed value cannot produce
  an arbitrary URL. The checker always calls the GitHub API (or
  `NICOOS_UPDATE_API_BASE`, intended for GitHub Enterprise and tests).

## Packaging and pacman

The shell remains a normal pacman package in NicoOS 27 Extreme. Installing an
update through the shell replaces package-owned files on disk; the package
database still records the original version. `pacman -S nicoos-shell`
reinstalls the packaged version. In a managed fleet, prefer publishing the new
package through the distribution; the updater exists so a running system can
receive security fixes without rebuilding the ISO.

## Security model

- No code is executed from the internet: only the shell archive is installed,
  and only after a mandatory checksum match.
- The archive is re-hashed by the privileged helper, so a compromised
  unprivileged downloader cannot substitute a different payload between check
  and install.
- Signature verification uses a dedicated keyring, not the user's keyring.
- Privilege elevation goes through polkit; the helper cannot be induced to
  write outside its fixed path list or its `--root`.
- `--root` exists for tests and packaging. The shell only uses `/` in
  production.
