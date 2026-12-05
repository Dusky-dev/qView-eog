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

### Flatpak

```bash
flatpak-builder --user --install --force-clean build-flatpak dist/linux/flatpak/io.github.dusky_dev.qtEog.yml
```

### AppImage

```bash
dist/scripts/appimage.sh
```

### From source

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build && sudo cmake --install build
```

Notes on how qtEog matches eog, and what still differs: [docs/eog-behaviour.md](docs/eog-behaviour.md).
