**qtEog** @VERSION@, a fork of qView that behaves like Eye of GNOME 50.x, made for KDE Plasma on Wayland.

This is a **pre-release**.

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

## Not tested yet
- New in 1.1, not yet seen on Plasma: the bar in Breeze's look (title bar colours from the colour scheme, Breeze-drawn window buttons) and rounded window corners with the KWin shadow under them.
- The Flatpak on a desktop: where a deleted file goes, and what Open With lists.
