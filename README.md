<h1 align=center>qtEog</h1>

<p align=center>A Qt image viewer that behaves like Eye of GNOME.</p>

qtEog follows Eye of GNOME 50's behaviour: zoom steps and limits, fit to window, keys, mouse buttons,
drag and drop, and one header bar that holds the window controls (KWin still moves, snaps and
shadows the window). It is a modified version of [qView](https://github.com/jurplel/qView) by
jurplel and the qView contributors, under the GPLv3.

## Install

### Arch Linux

```bash
cd dist/linux/arch-release && makepkg -si
```

This builds the latest tagged release (package `qteog`); the PKGBUILD is also attached to each
release. `dist/linux/arch/PKGBUILD` (package `qteog-git`) builds the `main` branch instead. Until
the qtEog work is merged into `main`, change `#branch=main` in it to the branch that has it;
upstream's `main` does not build with it.

### Flatpak

```bash
flatpak remote-add --user --if-not-exists flathub https://dl.flathub.org/repo/flathub.flatpakrepo
```

```bash
flatpak-builder --user --install --install-deps-from=flathub --force-clean build-flatpak dist/linux/flatpak/io.github.dusky_dev.qtEog.yml
```

### AppImage

```bash
dist/scripts/appimage.sh
```

This builds `bin/appimage/qtEog-<version>-x86_64.AppImage`, with Qt, the Wayland and xcb platform
plugins and KWindowSystem's plugins inside. It uses the system's X11/xcb, Wayland client, OpenGL and font
libraries, as AppImages do, and runs on systems with the build system's glibc or newer, so build it on
the oldest system it should run on. It downloads linuxdeploy and its Qt plugin first.

### From source

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build && sudo cmake --install build
```

Notes on how qtEog matches eog, and what still differs: [docs/eog-behaviour.md](docs/eog-behaviour.md).
