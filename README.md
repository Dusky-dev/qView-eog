<h1 align=center>qtEog</h1>

<p align=center>A Qt image viewer that behaves like Eye of GNOME.</p>

qtEog follows Eye of GNOME 50's behaviour: zoom steps and limits, fit to window, keys, mouse buttons,
drag and drop, and one header bar that holds the window controls (KWin still moves, snaps and
shadows the window). It is a modified version of [qView](https://github.com/jurplel/qView) by
jurplel and the qView contributors, under the GPLv3.

## Install

### Arch Linux

```bash
cd dist/linux/arch && makepkg -si
```

The PKGBUILD builds the `main` branch. Until the qtEog work is merged into `main`, change
`#branch=main` in it to the branch that has it; upstream's `main` does not build with it.

### Flatpak

```bash
flatpak remote-add --user --if-not-exists flathub https://dl.flathub.org/repo/flathub.flatpakrepo
```

```bash
flatpak-builder --user --install --install-deps-from=flathub --force-clean build-flatpak dist/linux/flatpak/io.github.dusky_dev.qtEog.yml
```

### AppImage

`dist/scripts/appimage.sh` is meant to build one with linuxdeploy, but it has not been run yet.

### From source

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build && sudo cmake --install build
```

Notes on how qtEog matches eog, and what still differs: [docs/eog-behaviour.md](docs/eog-behaviour.md).
