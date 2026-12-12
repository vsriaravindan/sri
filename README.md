# sri

A small Omarchy desktop control panel for the **neon theme stack** and the
**shell plugins** — one window, keyboard-first, following the live Omarchy
accent and Hyprland's corner rounding.

![sri, showing neon mode on, a done boot state, and the shell plugin list](docs/screenshot.png)

The screenshot was taken offscreen with the built-in default accent (`#FFD60A`)
and made-up plugin data, so it does not depend on the current theme or show
anything from this machine.

## What it does

### Neon mode

The master switch runs the `sri.hud` plugin's CLI:

```sh
neon-mode on
neon-mode off
```

Both can take minutes because a GTK password dialog may appear for the
login/bootloader layer. The command runs in a `QProcess`, so the window stays
responsive and shows a busy row naming the action. When the process exits, the
status is read again automatically. A non-zero exit shows the **last stderr
line in an inline banner in the window** — never a modal that hides it.

### Desktop only

The second switch runs only the unprivileged half:

```sh
neon-mode on --user-only
neon-mode off --user-only
```

It never opens a password dialog.

### Status

`sri` reads `neon-mode status`, whose JSON is:

```json
{"enabled": true, "theme": "neon-hud", "boot": "done", "plymouth": "neon-hud"}
```

The status panel shows the theme, the boot/login state (`done`, `partial`,
`pending-revert`, or `none`), the splash theme, and the reminder that **login and
bootloader visuals only change after logout or reboot**.

### Plugins

The full list from `omarchy plugin list --json` is shown with each plugin's
name, monospace id, enabled/disabled state, kinds, and source (first-party or
third-party). Enabled plugins sort first, then by name. A filter field narrows
the list by name, id, kind, or source.

Each row has a switch that runs:

```sh
omarchy plugin enable <id>
omarchy plugin disable <id>
```

and then reads the list again (the row is never patched locally). Plugins the
shell marks `canDisable: false` show a locked switch.

### Boot theming

The login screen, boot splash, and bootloader are shown as three compact
layers. **Republish** runs `neon-mode on` again, which is how a `partial` state
is completed; a note says the files are written to disk and appear at the next
logout or reboot.

## Requirements

- Omarchy with Qt 6: `qt6-base`, `qt6-declarative`, `qt6-wayland`, `qmake6`,
  `make`, and a C++ compiler.
- The `sri.hud` plugin is **optional**. If `neon-mode` is missing, the window
  shows “Plugin not installed” and the neon controls are disabled; the plugin
  list still works. If `omarchy` is missing, the plugin panel says so.
- No root access is needed to build, run, or read the status.

## Build and run

```sh
bin/build
./build/sri
```

`bin/build` runs `qmake6` and `make` into `build/sri`.

```sh
bin/test
```

`bin/test` builds the Qt Test binary and runs it with
`QT_QPA_PLATFORM=offscreen`. It covers status parsing (including the four boot
states, clamping, and bad JSON), plugin-list parsing and sorting, command-line
argument assembly (no shell), the async action path and its last-stderr-line
reporting, missing commands/plugins, the theme fallback/rounding, and the
translator.

### Install

```sh
bin/install
```

This builds and then runs `makepkg -fsi` in `pkgbuild/`, installing the binary,
the `.desktop` entry, the icon, and the license. It was **not** run during
development, since it needs `sudo`.

## Command line

`sri status --json` prints the same status without opening a window. The
platform is forced to `offscreen` before `QGuiApplication`, so no display is
needed — useful for scripts and agents:

```sh
$ sri status --json
{"boot":"done","enabled":true,"pluginInstalled":true,"plymouth":"neon-hud","theme":"neon-hud"}
```

`sri status` prints the same fields as text. The command exits `0` on success
and `1` when the plugin is missing or the status cannot be read, with the error
on stderr. `sri open` (or no argument) opens the window.

## Shortcuts

| Key | Action |
|---|---|
| `Q` | Quit |
| `R` | Refresh status and plugins |
| `Space` | Refresh, same as `R` |
| `?` | Show or hide the shortcut overlay |
| `Esc` | Close the overlay |

Every action is also clickable. Single-key shortcuts pause while the plugin
filter field has focus, so typing a query cannot quit the app or refresh it;
press `Esc` in the field to clear it and release focus.

## Behavior and safety

- A switch runs its command **only when the user flips it**. Opening the window
  reads `neon-mode status` and `omarchy plugin list --json`; it never runs a
  toggle.
- Commands are started as argument lists. There is no `bash -c`, and a plugin
  id is always one argument.
- Every string that comes from command output is trimmed, clamped, and
  displayed with `Text.PlainText`; no output is interpreted as markup.
- Nothing under `/boot`, `/usr/share`, the sudo configuration, or the neon
  scripts is written by this app. It only invokes the CLIs above.
- Errors stay in the window: the action banner, the status panel, and the
  plugin panel each report their own failure.
- `pending-revert` means the desktop is back but the privileged revert failed;
  since Republish intentionally runs `on`, the boot note suggests running
  `neon-mode off` again to retry the revert.

## Theme and language

The accent is read from
`~/.local/state/omarchy/current/theme/colors.toml` and watched, so a theme
switch updates the window live. Hyprland's `decoration:rounding` is polled with
`hyprctl` and used for every panel and Material control, so corners stay sharp
on the default theme and round when the desktop does.

All visible strings go through `qsTr()` / `tr()` and the English catalog is
compiled in (`src/i18n/en.json`); this is a personal tool, so no other
translations are shipped.

## Files

```text
sri.pro                    qmake project
bin/build bin/test         build and offscreen tests
src/main.cpp               window setup plus the `status` CLI
src/backend.{h,cpp}        neon-mode and omarchy plugin state/commands
src/theme.{h,cpp}          live accent and Hyprland rounding
src/translator.{h,cpp}     Omarchy language file and English catalog
src/Main.qml               the window
src/Panel.qml              a bordered section
src/PluginRow.qml          one plugin row
src/BootLayer.qml          one privileged boot layer
src/ShortcutOverlay.qml    the `?` overlay
src/i18n/en.json           English catalog (plural forms)
tests/sri_tests.{pro,cpp}  Qt Test backend suite
pkgbuild/                  PKGBUILD, desktop entry, icon
docs/screenshot.png        offscreen screenshot
```

## License

MIT. See [LICENSE](LICENSE). Portions of the theme/i18n scaffolding are adapted
from Omacut and Monologue (MIT, David Heinemeier Hansson).
