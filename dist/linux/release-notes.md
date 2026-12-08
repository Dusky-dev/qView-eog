**qtEoG** @VERSION@, a fork of qView that behaves like Eye of GNOME 50.x, made for KDE Plasma on Wayland.

Built by GitHub Actions from commit @COMMIT@.

## AppImage

`@APPIMAGE@`, sha256 `@APPIMAGE_SHA256@`

```bash
chmod +x @APPIMAGE@
./@APPIMAGE@
```

If a plain launch fails, try `./@APPIMAGE@ --appimage-extract-and-run`.

- Built on Arch Linux with Qt @QT@ using `dist/scripts/appimage.sh`. Qt and the KDE window libraries are bundled; only the usual system libraries come from the host (X11/xcb, the Wayland client, OpenGL, fonts).
- It needs a glibc as new as Arch's, so it won't start on older distros such as Ubuntu 24.04.

## Flatpak

`@FLATPAK@`, sha256 `@FLATPAK_SHA256@`

```bash
flatpak remote-add --user --if-not-exists flathub https://dl.flathub.org/repo/flathub.flatpakrepo
```
```bash
flatpak install --user @FLATPAK@
```

- It uses the KDE runtime 6.11 from Flathub; add the Flathub remote first, as above.
- It has access to the whole file system, like Flathub's eog, so previous/next, rename and delete work on the image's folder. Not tested on a desktop: a file deleted under the home folder is expected to go to a trash inside the sandbox, not the desktop's.

## Arch Linux

`PKGBUILD`, sha256 `@PKGBUILD_SHA256@`. It builds the `qteog` package from this tag's source:

```bash
makepkg -si
```

Run it in a folder that holds only the `PKGBUILD`. It conflicts with `qteog-git`.

## Tested
Each file passed a smoke test in CI: it starts and prints its version. Earlier local builds of the same source were checked by hand:
- X11: the AppImage runs entirely from its bundle.
- Wayland, against KWin 5.27: right app ID, the KWin shadow set up, and the first open at eog's 777×741.
- The Flatpak runs in its sandbox; the Arch package builds, passes namcap, installs and runs.
- KDE Plasma 6 on Wayland (the 1.0 Arch package): the first open at eog's size, one title bar, the right-click window menu, the KWin shadow, and moving, snapping, maximising and resizing the window.
- The 1.2 window decoration in a Plasma 6.8.3 container under Xvfb, with the Breeze widget style: Breeze, Oxygen and the Willow Dark Aurorae theme, hover and press, at 1×, 1.5× and 2× scaling.
- KDE Plasma on Wayland, the 1.2 Arch package: eog's Properties side pane, and the bar's height and 16 px icons.
- New in 1.3, in the same container under X11 with a compositor: the decoration read where a global theme puts it (`~/.config/kdedefaults`); rounded window corners taken from the decoration (Willow Dark, WillowDarkAlt, Oxygen), square ones for a theme that draws none (Willow Dark Alt (Shaders)), and the window buttons drawn whole when hovered, at 1× and 1.5×.
- KDE Plasma on Wayland, the 1.3 Arch package: the bar hosts the global theme's decoration (WillowDarkAlt) with rounded window corners and the close button drawn whole when hovered; with Willow Dark Alt (Shaders) the window is square, as the desktop's other windows are with that theme.
- New in 1.4, in the Arch container: Mac icons (`image/x-icns`) are now among the file types qtEoG declares, and an `.icns` file opens (with `qt6-imageformats` installed).
- KDE Plasma on Wayland, the 1.4 Arch package: Plasma lists qtEoG for Mac icons without the "does not advertise support" note.
- New in 1.5, in the build: the new icon is installed at every size from 16 to 256 px, and the window title with no image open is qtEoG (in the tests). The program, package, settings folder and app ID keep the old spelling (`qteog`, `qtEog`), so settings carry over and `--version` still prints `qtEog`.

## Not tested yet
- New in 1.5, not yet seen on a Plasma desktop: the new icon and the name qtEoG (in the launcher, the title bar and the About window).
- The bar drawn by the window decoration (new in 1.2) is in the Arch package only. The AppImage and the Flatpak keep the bar's own buttons, and so do Aurorae QML themes such as Plastik. The part that hosts the decoration is tied to the Plasma version: after a Plasma update, rebuild the Arch package, or the bar falls back to its own buttons until you do.
- New in 1.2, not yet seen on a Plasma desktop: eog's right-click menu.
- New in 1.1, not yet seen on Plasma: the bar in Breeze's look (title bar colours from the colour scheme, Breeze-drawn window buttons) and rounded window corners with the KWin shadow under them.
- The Flatpak on a desktop: where a deleted file goes, and what Open With lists.
