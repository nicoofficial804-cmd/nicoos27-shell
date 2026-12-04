# Update troubleshooting

## Read the state first

```bash
nicoos-shell --version                    # compiled version
cat /usr/share/nicoos-shell/version       # installed version (authoritative)
cat /var/lib/nicoos-shell/update-info     # last shell update + backup path
ls -l /var/lib/nicoos-shell/backups/      # available rollbacks
```

The Updates panel shows the same information plus the exact error text.

## "Cannot reach GitHub"

- Check connectivity: `curl -sS https://api.github.com/rate_limit`.
- Corporate proxies: GitHub access must be allowed; the updater uses the
  system proxy configuration of Qt.
- Behind a proxy that rewrites TLS, the failure is intentional until the
  proxy's CA is trusted by the system.
- GitHub Enterprise: set `NICOOS_UPDATE_API_BASE` or, for a permanent setup,
  point `[update] repository` at the enterprise repository (the base URL is
  environment-level, never taken from the manifest).

## "GitHub request limit reached"

Unauthenticated GitHub API calls are limited per IP. Wait for the reset (the
response includes it) or use a token-aware proxy. This is not treated as
"up to date": the panel keeps the error state and the previous result's notes
are not presented as current.

## "The GitHub release is not valid"

The release exists but is not installable:

- `manifest.json` is missing from the release assets → republish the release;
- the tag and manifest version differ → the release was assembled from the
  wrong tree;
- checksum is not 64 hexadecimal characters, an asset name contains `/`, or
  the architecture key is malformed.

Check the release page and `manifest.json`; do not bypass the check.

## "Checksum invalid: download aborted"

The downloaded bytes do not match the manifest. Causes: truncated connection,
proxy/cache corruption, or a manifest that does not describe the uploaded
archive. Retry once (the downloader never publishes a partial file); if it
persists, the release is broken.

## "Invalid signature: installation refused"

- The release declares `signature` but the client keyring is missing or does
  not contain the signing key.
- Install the public key:
  ```bash
  sudo install -Dm644 release-key.gpg /usr/share/nicoos-shell/keys/release-key.gpg
  ```
- Check manually:
  ```bash
  gpgv --keyring /usr/share/nicoos-shell/keys/release-key.gpg \
       archive.tar.zst.sig archive.tar.zst
  ```
- With `[update] require_signature=true`, unsigned releases are refused by
  design. Set it to `false` only if you accept checksum-only integrity.

## The install asks for authentication and fails

The updater runs `/usr/lib/nicoos-shell/nicoos-shell-update-helper` through
`pkexec`. If polkit is absent or no authentication agent is running in the
session, elevation fails.

```bash
command -v pkexec
pkexec /usr/lib/nicoos-shell/nicoos-shell-update-helper --help
```

On a minimal Hyprland setup, install `polkit` and start an authentication
agent (for example `polkit-gnome` or `lxqt-policykit`) in the session.

## Installation failed / previous version restored

The helper always restores the backup when replacement fails. Verify:

```bash
cat /usr/share/nicoos-shell/version
cat /var/lib/nicoos-shell/update-info
```

If `update-info` is missing but the version is old, the failure happened before
the backup was created (checksum, archive layout or version mismatch) and
nothing was modified.

Failed installs are also logged by the shell. Depending on how the session is
started:

```bash
journalctl --user -b | grep -i nicoos
journalctl -b | grep -i nicoos-shell
```

## Roll back manually

```bash
sudo /usr/lib/nicoos-shell/nicoos-shell-update-helper rollback --root /
```

This restores the complete previous installation recorded in
`/var/lib/nicoos-shell/backups/latest`. The action is also available as
"Restore" in the Updates panel. If no backup exists, reinstall the package:

```bash
sudo pacman -S nicoos-shell
```

## The update installed but the old version still runs

The running process keeps its own binary. Log out and back in (or restart the
Hyprland session) to start the new version. `nicoos-shell --version` shows
what a new process would run.

## pacman reports modified files

Installing through the shell replaces package-owned files, so
`pacman -Qkk nicoos-shell` can report alterations. This is expected for
self-updated systems. Reinstalling the package restores the packaged version;
the updater's backup remains available under `/var/lib/nicoos-shell/backups/`.

## Automatic checks do not run

```ini
[update]
enabled=true
check_interval_hours=6
```

`0` disables the timer. Invalid values are clamped (0–168). The timer starts
60 seconds after the shell, then repeats. Manual checks always work. Restart
the shell after editing the configuration if the value was invalid at startup.

## Reporting a problem

Include the shell version, distribution, architecture, the exact panel error,
`cat /usr/share/nicoos-shell/version`, the output of
`cat /var/lib/nicoos-shell/update-info` (if present) and the relevant journal
lines. Do **not** attach private keys or the contents of your home directory.
