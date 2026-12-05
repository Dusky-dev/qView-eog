# qtEog: rebrand and packages — design

Date: 2026-12-05. Asked for: name "qtEog"; packages for Arch, AppImage and Flatpak.

## Identity

| What | Value |
|---|---|
| Display name (window title, About, menus, metainfo `<name>`) | `qtEog` |
| Binary, Arch package, licence dir | `qteog` (Arch package `qteog-git`) |
| App ID (desktop file, metainfo, icons, `setDesktopFileName`, Wayland app_id) | `io.github.dusky_dev.qtEog` |
| QSettings organisation / application | `qtEog` / `qtEog` → `~/.config/qtEog/qtEog.conf` |
| Version | `1.0` (CMake `project(... VERSION 1.0)`) |

- App ID follows Flathub's rules: lower-case domain part, the GitHub user's `-` written `_`, at least
  4 components, upper case allowed in the last one. Flathub derives the repository URL from the ID
  (`github.com/dusky-dev/qtEog`); the repository is `qView-eog`, so a Flathub submission would need
  the repository renamed. Submission is out of scope.
- The ID must match exactly in: `setDesktopFileName` (no `.desktop` suffix), the `.desktop` file
  name, metainfo file name, `<id>`, `<launchable>`, and all seven hicolor icon files
  (Flatpak exports only files prefixed with the ID).
- Settings: a fresh config, no migration from `~/.config/qView/qView.conf`. The existing
  "upstream defaults" migration in `settingsmanager` stays (harmless on a fresh file).

## What changes

- User-visible strings that say "qView" → "qtEog" (window title, About, welcome, options, update
  texts). Those strings fall back to English in the ~30 translations until retranslated.
- About dialog: source link to `github.com/Dusky-dev/qView-eog`; keep "Copyright © jurplel and qView
  contributors"; add "qtEog is a modified version of qView." (GPL modified-version notice);
  drop the interversehq.com link.
- Update checker: upstream's CMake condition is inverted: with the option OFF (default) the
  sources are compiled but the disable macro is also defined, so the checker is already inert.
  Fix the condition and default `QV_DISABLE_ONLINE_VERSION_CHECK` to ON: same behaviour, two fewer
  sources, and an upstream fix of the condition can't start offering qView releases.
- Open With: exclude the app's own desktop file by the new ID only; upstream qView is now a
  different app and may appear there.
- KWin gate script: write `qtEog/qtEog.conf`.
- metainfo: new name, summary, description, developer, URLs to the fork; no screenshots
  (upstream's are of qView); one `<release version="1.0">`.
- New CMake option `QV_REQUIRE_WINDOW_FEATURES` (default OFF): when ON, configuration fails if any of
  the three window-feature status lines would say `off`, or Qt 6 is older than 6.5 (the Wayland
  menu code is compiled out there). All three recipes turn it on.
- Icons: upstream's icons renamed to the new ID as placeholders.

Not changed: `QV*` class names, `project(qView ...)` target name, `i18n/qview_*.ts` file names,
Windows/macOS files, `dist/linux/rpm` and `debian`, internal comments that mean upstream qView.

## Packages

- **Arch**: `dist/linux/arch/PKGBUILD`, package `qteog-git`, built from
  `git+https://github.com/Dusky-dev/qView-eog.git#branch=main` (so it needs PR #1 merged, or the
  branch changed). Dependencies from the `find_package` calls, checked in the chroot (`pacman -Ql`, `namcap`). Verified by building it in an Arch bootstrap chroot from the local checkout.
- **Flatpak**: `dist/linux/flatpak/io.github.dusky_dev.qtEog.yml`, runtime `org.kde.Platform` 6.11
  (latest on Flathub on 2026-12-05), source the local checkout. finish-args:
  `--share=ipc --socket=wayland --socket=fallback-x11 --device=dri --filesystem=host` (previous/next,
  folder watch, rename, delete and save need the folder, not just the portal's one file).
  Flathub's eog has `filesystems=xdg-run/gvfsd;host;` (checked with `flatpak remote-info`).
- **AppImage**: replace `dist/scripts/linuxdeployqt.sh` (qt5ct, Qt 5 era, upstream update URL) with
  `dist/scripts/appimage.sh` using linuxdeploy + its Qt plugin, bundling the Wayland platform plugin
  and KWindowSystem's Wayland plugin. Built inside the Arch chroot (Qt 6.5+ with KF6), so it runs on
  systems with that glibc or newer. No update information. (Later: `build.yml` and the old script were removed; `release.yml` builds it.)

## Verification

- `desktop-file-validate`, `appstreamcli validate --no-net` on the staged install.
- `grep -ri 'qview\|interversehq'` over the staged tree: only the About credit may remain (inside the
  binary).
- Both test suites (Qt 6 and Qt 5, offscreen and xcb) stay at 0 failed; the KWin gate on
  `build/qteog`.
- WM_CLASS under Xvfb and the Wayland app_id in the KWin gate's `WAYLAND_DEBUG` output match
  `StartupWMClass` / the ID.
- Each package: built and launched (offscreen or Xvfb) — or reported as blocked with the cause.
  The Flatpak and Arch builds are the first compiles of the Qt 6.5+ Wayland menu code.

Out of scope: Windows/macOS branding, rpm/debian, AUR/Flathub submission, CI packaging job, new icon.

## Checked before the rename (2026-12-05)

The current head (`4e3b61b`) builds in the Flathub `org.kde.Sdk//6.11` (Qt 6.11) with all three
status lines `on`, no errors: the first compile of the Qt 6.5+ Wayland menu code.
`viewbehaviourtests` there: 60 passed, 0 failed (offscreen); ctest 100%.
