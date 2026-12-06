#!/usr/bin/env bash
# Build qtEog-<version>-<arch>.AppImage with linuxdeploy and its Qt plugin.
#
# It downloads linuxdeploy's "continuous" AppImages (unpinned) into WORK_DIR/tools and runs them.
# Built on Arch (Qt 6.12.1, KF 6.32) on 2026-12-05.
#
# Needs Qt 6.5 or later (qmake6), KF6 WindowSystem, wayland-client, wayland-protocols, cmake and
# ninja. The AppImage runs on systems with the build system's glibc or newer.
#
# Usage: dist/scripts/appimage.sh [VERSION]
# Environment: WORK_DIR (default bin/appimage), REQUIRE_WINDOW_FEATURES (default ON; OFF lets a
# build without the KDE window menu or shadow through).
set -euo pipefail

root=$(cd "$(dirname "$0")/../.." && pwd)
work=${WORK_DIR:-$root/bin/appimage}
arch=$(uname -m)
id=io.github.dusky_dev.qtEog
version=${1:-$(sed -n 's/^project(qView VERSION \([0-9.]*\).*/\1/p' "$root/CMakeLists.txt")}

mkdir -p "$work/tools"
for tool in linuxdeploy linuxdeploy-plugin-qt; do
    file="$work/tools/$tool-$arch.AppImage"
    if [ ! -x "$file" ]; then
        curl -fsSL -o "$file" \
            "https://github.com/linuxdeploy/$tool/releases/download/continuous/$tool-$arch.AppImage"
        chmod +x "$file"
    fi
done
export PATH="$work/tools:$PATH"
# linuxdeploy and its plugin are AppImages themselves: run them without FUSE.
export APPIMAGE_EXTRACT_AND_RUN=1
# linuxdeploy's bundled strip doesn't know newer sections (.relr.dyn on Arch) and fails on them.
export NO_STRIP=1

cmake -S "$root" -B "$work/build" -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=/usr \
    -DQV_REQUIRE_WINDOW_FEATURES="${REQUIRE_WINDOW_FEATURES:-ON}" \
    -DQV_DECORATION_MODULE=OFF
cmake --build "$work/build"
appdir="$work/AppDir"
if [ -e "$appdir" ]; then
    echo "$appdir already exists; remove it first" >&2
    exit 1
fi
DESTDIR="$appdir" cmake --install "$work/build"
# appimagetool makes the AppImage's own icon (.DirIcon) from a PNG at the top of the AppDir.
cp "$appdir/usr/share/icons/hicolor/256x256/apps/$id.png" "$appdir/"

export QMAKE=${QMAKE:-$(command -v qmake6 || command -v qmake)}
plugins=$("$QMAKE" -query QT_INSTALL_PLUGINS)

# Wayland as well as xcb, under whichever name this Qt's platform plugin has.
for name in libqwayland.so libqwayland-generic.so; do
    if [ -e "$plugins/platforms/$name" ]; then
        export EXTRA_PLATFORM_PLUGINS="$name"
        break
    fi
done
# KWindowSystem's own plugins (the KWin shadow on Wayland and X11), found through Qt's library
# paths, which the Qt plugin's qt.conf points into the AppDir.
deploy_deps=()
if [ -d "$plugins/kf6/kwindowsystem" ]; then
    mkdir -p "$appdir/usr/plugins/kf6"
    cp -r "$plugins/kf6/kwindowsystem" "$appdir/usr/plugins/kf6/"
    deploy_deps=(--deploy-deps-only "$appdir/usr/plugins/kf6/kwindowsystem")
fi

export LDAI_OUTPUT="qtEog-$version-$arch.AppImage"
cd "$work"
linuxdeploy-"$arch".AppImage --appdir "$appdir" \
    --desktop-file "$appdir/usr/share/applications/$id.desktop" \
    --icon-file "$appdir/usr/share/icons/hicolor/256x256/apps/$id.png" \
    "${deploy_deps[@]}" --plugin qt --output appimage
echo "$work/$LDAI_OUTPUT"
