First build of **qtEog**, a fork of qView that behaves like Eye of GNOME 50.x, made for KDE Plasma on Wayland.

This is a **pre-release**. Nothing has run on a real KDE Plasma 6 session yet.

## AppImage

`@FILE@`

sha256: `@SHA256@`

```bash
chmod +x @FILE@
./@FILE@
```

If a plain launch fails, try `./@FILE@ --appimage-extract-and-run`.

- Built by GitHub Actions on Arch Linux with Qt @QT@, from commit @COMMIT@, using `dist/scripts/appimage.sh`.
- Qt and the KDE window libraries are bundled. Only the usual system libraries come from the host: X11/xcb, the Wayland client, OpenGL and fonts.
- It needs a glibc as new as Arch's, so it won't start on older distros such as Ubuntu 24.04.

## Tested
This file passed a smoke test: it starts under a virtual X server and prints its version.

An earlier local build of the same source was checked by hand:
- X11: runs entirely from the bundle.
- Wayland, against KWin 5.27: reports the right app ID, sets up the KWin shadow, and first opens at eog's 777×741.

## Not tested yet
- A real KWin 6 / Plasma 6 session: first open, single title bar, KWin shadow.
- The right-click window menu on Wayland.

The Arch package (`dist/linux/arch/PKGBUILD`) and the Flatpak manifest (`dist/linux/flatpak/`) are in the source. They aren't attached here.
