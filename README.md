# NicoOS Shell

The native desktop shell of **NicoOS 27 Extreme**: a C++20 / Qt 6 shell for
**Hyprland on Wayland**, with no Electron, no browser UI and no X11
dependency. It provides the panel, launcher, control center, workspace
overview and notification daemon, and it talks to Hyprland through its IPC and
to the rest of the system through D-Bus, sysfs and `/proc` — without wrapping
or replacing the compositor.

This repository is maintained **independently** from the NicoOS distribution
repository. NicoOS 27 Extreme consumes releases published here; the shell can
also be built, installed and updated on any Arch Linux + Hyprland system.

The UI is translated into Italian, English, French, Spanish and German. The
language follows `LANG` (set by the installer); `NICOOS_LANG=en nicoos-shell`
forces a language for testing.

## Highlights

| Component | What it does |
|---|---|
| Panel | Workspaces, window list, clock, status glyphs, media and system indicators |
| Launcher | `.desktop` indexing, fuzzy search, icons resolved from the system theme |
| Control center | Wi-Fi, audio, brightness, Bluetooth, media, session and **shell updates** |
| Workspace overview | Live workspace cards, search, drag windows between workspaces |
| Notifications | Implements `org.freedesktop.Notifications` on the session bus |
| Power menu | Lock (generated hyprlock config), logout, reboot, power off |
| Quick actions | Do not disturb, night light, caffeine, screenshots, recording, profiles |
| **Updater** | GitHub Releases, semantic versions, mandatory updates, SHA-256, backup and rollback |

## Update system

The installed version is stored in:

```
/usr/share/nicoos-shell/version
```

The updater compares it with the latest stable GitHub Release using proper
semantic-version comparison and reports exactly one of three states:

| State | Meaning |
|---|---|
| 🟢 **UPDATED** | The installed version is identical to the latest stable release |
| 🟡 **UPDATE AVAILABLE** | A newer stable version is published |
| 🔴 **UPDATE REQUIRED** | The update is mandatory (security, compatibility or a critical fix) |

Controls are available in **Control Center → Updates** (`SUPER+U` by default):
check now, read the changelog, update, cancel, and restore the previous
version. The status is also shown as a card and a tile in the control center.

Every update must pass these checks before a single file is replaced:

1. The release publishes a `manifest.json` with the version, notes, mandatory
   flag and a SHA-256 per architecture.
2. The archive checksum is verified while downloading (and again by the
   privileged helper).
3. If the manifest declares a GPG signature, it must verify against the
   release keyring. SHA-256 is always mandatory; a release that *claims* a
   signature is refused when the signature cannot be verified.
4. The helper backs up the complete installed tree, swaps files with atomic
   renames, and restores the backup automatically on any error.

See [`docs/UPDATES.md`](docs/UPDATES.md) for the full architecture and
[`docs/RELEASING.md`](docs/RELEASING.md) for publishing a release.

## Requirements (Arch Linux)

```bash
sudo pacman -S --needed \
    base-devel cmake ninja pkgconf \
    qt6-base qt6-declarative qt6-svg \
    layer-shell-qt \
    hyprland socat \
    networkmanager pipewire pipewire-pulse wireplumber \
    bluez bluez-utils polkit

# optional: each one enables a feature; missing tools only dim their tile
sudo pacman -S --needed \
    swaybg hyprlock grim slurp wl-clipboard libnotify \
    cliphist playerctl power-profiles-daemon \
    wf-recorder hyprsunset papirus-icon-theme
```

`layer-shell-qt` makes every shell surface a real `wlr-layer-shell` surface
(anchored panel, exclusive zone, popup overlays). Without it the shell still
builds but falls back to frameless top-level windows; CMake prints a warning.
`polkit` provides `pkexec`, used by the updater to replace files in `/usr`.

## Build

```bash
git clone https://github.com/nicoofficial804-cmd/nicoos27-shell.git
cd nicoos27-shell

cmake -B build -S . -DCMAKE_BUILD_TYPE=Release -GNinja
cmake --build build
./build/nicoos-shell --version
```

Install system-wide:

```bash
sudo cmake --install build
```

This installs:

```
/usr/bin/nicoos-shell
/usr/share/nicoos-shell/{version,config,nicoos-shell.lua,icons/...}
/usr/share/applications/nicoos-shell.desktop
/usr/lib/nicoos-shell/nicoos-shell-update-helper
```

### Pacman package

```bash
cd packaging
makepkg -si
```

Set `source=()` to a real tarball for your build environment before packaging.

## Configuration

`~/.config/nicoos/nicoos.conf` is created on first start and reloaded live.
The complete example is in
[`config/nicoos.conf.example`](config/nicoos.conf.example).

```ini
[appearance]
accent_color=#e3272b
panel_opacity=0.72

[panel]
position=top
height=34

[update]
enabled=true
repository=nicoofficial804-cmd/nicoos27-shell
check_interval_hours=6          # 0 disables the automatic timer
include_prerelease=false
require_signature=false
#keyring=/usr/share/nicoos-shell/keys/release-key.gpg
```

`check_interval_hours` controls the background check. The **Check** button in
the control center always works, even when automatic checks are disabled.

## Hyprland integration

### Lua (Hyprland ≥ 0.55, recommended)

```bash
cp packaging/nicoos-shell.lua ~/.config/hypr/nicoos-shell.lua
```

```lua
-- ~/.config/hypr/hyprland.lua
require("nicoos-shell")
```

If the file is not next to `hyprland.lua`:

```lua
package.path = package.path .. ";/usr/share/nicoos-shell/?.lua"
require("nicoos-shell")
```

### Legacy `.conf`

```bash
mkdir -p ~/.config/hypr/conf.d
cp packaging/hyprland-nicoos.conf ~/.config/hypr/conf.d/nicoos-shell.conf
```

```ini
source = ~/.config/hypr/conf.d/nicoos-shell.conf
```

Reload with `hyprctl reload`, then log out and back in. The shell starts with
`LIBGL_ALWAYS_SOFTWARE=1 QT_QUICK_BACKEND=software` in the provided config,
which is what makes it start reliably on any GPU, VM or the live ISO.

| Shortcut | Action |
|---|---|
| `SUPER+R` | Launcher |
| `SUPER+N` | Control center |
| `SUPER+Tab` | Workspace overview |
| `SUPER+X` | Power menu |
| `SUPER+W` | Wallpapers |
| `SUPER+V` | Clipboard history |
| `SUPER+C` | Calendar |
| `SUPER+U` | Shell updates |
| `SUPER+L` | Lock screen |
| `Print` / `SHIFT+Print` | Screenshot area / full screen |
| `SUPER+SHIFT+R` | Start/stop recording |
| `SUPER+SHIFT+N` | Do not disturb |
| `SUPER+SHIFT+W` | Random wallpaper |

## Development

Tests cover semantic versions, manifest evaluation, GitHub errors, download
integrity and installation/rollback against the real helper in a temporary
root:

```bash
cmake -B build -S . -GNinja -DCMAKE_BUILD_TYPE=Debug -DNICOOS_BUILD_TESTS=ON
cmake --build build
ctest --test-dir build --output-on-failure
```

Useful environment variables for development:

| Variable | Effect |
|---|---|
| `NICOOS_LANG=en` | Force the UI language |
| `NICOOS_UPDATE_API_BASE` | Point the checker at GitHub Enterprise or a test server |
| `NICOOS_SHELL_ROOT` | Install/rollback into a temporary root (tests, packaging) |
| `NICOOS_SHELL_HELPER` | Override the update helper path |
| `NICOOS_SHELL_VERSION_FILE` | Read the installed version from another file |

Run the shell without installing it (from inside a Hyprland session):

```bash
./build/nicoos-shell
```

Outside Hyprland it still starts (useful for UI work) but logs a warning and
the workspace/window features stay inert.

## Project layout

```
nicoos27-shell/
├── CMakeLists.txt
├── include/nicoos/            # public headers, including update/
├── src/
│   ├── shell/                 # ShellApplication, LayerSurfaceWindow, popups
│   ├── panel/                 # panel widgets
│   ├── launcher/              # app index, fuzzy search, launcher
│   ├── controlcenter/         # Wi-Fi/audio/brightness/Bluetooth clients
│   ├── notifications/         # notification daemon
│   ├── workspaces/            # workspace overview
│   ├── hyprland/              # the only Hyprland IPC layer
│   ├── system/                # config, i18n, system monitor
│   └── update/                # version, GitHub, download, install, rollback
├── resources/qml/             # shell surfaces, including Updates.qml
├── resources/i18n/            # it/en/fr/es/de catalogs
├── config/                    # version template + commented config
├── packaging/                 # PKGBUILD, helper, desktop entry, Hyprland integration
├── tests/                     # updater test suite
├── docs/                      # updates, releases, troubleshooting, contributing
└── .github/workflows/         # CI and release publishing
```

## Documentation

- [`docs/UPDATES.md`](docs/UPDATES.md) — how updates are detected, verified, installed and rolled back
- [`docs/RELEASING.md`](docs/RELEASING.md) — how maintainers publish a release
- [`docs/TROUBLESHOOTING.md`](docs/TROUBLESHOOTING.md) — update failures and diagnostics
- [`CHANGELOG.md`](CHANGELOG.md) — version history
- [`LICENSE`](LICENSE) — GNU GPL v3.0

## Versioning and releases

Releases follow [Semantic Versioning](https://semver.org/): `MAJOR.MINOR.PATCH`.
Tags are `vMAJOR.MINOR.PATCH`. Each release publishes:

- `nicoos-shell-<version>-<arch>.tar.zst`
- `nicoos-shell-<version>-<arch>.tar.zst.sha256`
- `manifest.json` (consumed by the updater)
- `*.sig` when a signing key is configured

The installed version and the CMake project version are checked against the
release tag, so a mislabelled package is refused.

## Contributing

Bug reports, translations and pull requests are welcome. Read
[`docs/CONTRIBUTING.md`](docs/CONTRIBUTING.md) and run the test suite before
opening a pull request. Please keep user-visible strings in all five
catalogues; CI rejects untranslated QML text.

## License

The shell is free software distributed under the **GNU General Public License
v3.0** (see [`LICENSE`](LICENSE)). It contains no vendored third-party source
code. Qt 6, Hyprland and the optional command-line tools remain under their own
licenses and are used as system dependencies, not redistributed here.
