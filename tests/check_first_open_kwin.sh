#!/bin/bash
# Opens IMAGE with BIN under a private KWin (virtual backend, native Wayland) and checks the
# sizes KWin asks for: no configure at 640 x 480 (the size the window had before its image
# loaded, which KWin reasserted on activation), and, given EXPECTED_WxH, that the window's last
# set_window_geometry has that size.
# Usage: tests/check_first_open_kwin.sh BIN IMAGE [EXPECTED_WxH]
# Exits 77 when kwin_wayland or dbus-run-session is missing.
set -u

if [ $# -lt 2 ]; then
    echo "usage: $0 BIN IMAGE [EXPECTED_WxH]" >&2
    exit 2
fi
bin=$(readlink -f "$1")
image=$(readlink -f "$2")
expected=${3:-}

if [ -z "${QV_KWIN_IN_DBUS:-}" ]; then
    if [ ! -x /usr/bin/kwin_wayland ] || ! command -v dbus-run-session > /dev/null; then
        echo "kwin_wayland or dbus-run-session not found: skipped"
        exit 77
    fi
    QV_KWIN_IN_DBUS=1 exec dbus-run-session -- "$0" "$@"
fi

work=$(mktemp -d)
cleanup() {
    [ -n "${app:-}" ] && kill "$app" 2> /dev/null
    [ -n "${kwin:-}" ] && kill "$kwin" 2> /dev/null
    wait 2> /dev/null
    rm -rf "$work"
}
trap cleanup EXIT

# A copy runs without the file capability the installed binary has (refused in containers).
cp /usr/bin/kwin_wayland "$work/kwin_wayland"
export XDG_RUNTIME_DIR="$work/runtime"
mkdir -m 700 "$XDG_RUNTIME_DIR"
"$work/kwin_wayland" --virtual --socket qv-kwin --width 2560 --height 1440 > "$work/kwin.log" 2>&1 &
kwin=$!
for _ in $(seq 40); do
    [ -S "$XDG_RUNTIME_DIR/qv-kwin" ] && break
    sleep 0.25
done
if [ ! -S "$XDG_RUNTIME_DIR/qv-kwin" ]; then
    echo "KWin did not start:"
    tail -5 "$work/kwin.log"
    exit 1
fi

# Fresh settings with the welcome dialog already seen.
export XDG_CONFIG_HOME="$work/config"
mkdir -p "$XDG_CONFIG_HOME/qtEog"
printf '[General]\nfirstlaunch=true\n' > "$XDG_CONFIG_HOME/qtEog/qtEog.conf"

WAYLAND_DISPLAY=qv-kwin QT_QPA_PLATFORM=wayland WAYLAND_DEBUG=1 "$bin" "$image" \
    > /dev/null 2> "$work/wayland.log" &
app=$!
sleep 4
kill "$app" 2> /dev/null
wait "$app" 2> /dev/null
app=

# libwayland 1.26 (Arch, 2026) writes "interface#id"; 1.22 (Ubuntu 24.04) writes "interface@id".
configures=$(grep -E 'xdg_toplevel[@#][0-9]+\.configure\(' "$work/wayland.log" | grep -v -- ' -> ')
geometries=$(grep -E 'xdg_surface[@#][0-9]+\.set_window_geometry\(' "$work/wayland.log")
echo "$configures"
echo "$geometries"
# A frameless window asks for no server-side decoration.
grep -E 'zxdg_toplevel_decoration_v1[@#][0-9]+\.(set_mode|configure)\(' "$work/wayland.log"
# The shadow KWin draws, where the build has it.
grep -E -- '-> org_kde_kwin_shadow(_manager)?[@#][0-9]+\.(create|commit)\(' "$work/wayland.log"
echo "app_id: $(grep -oE -- '-> xdg_toplevel[@#][0-9]+\.set_app_id\("[^"]*"' "$work/wayland.log" | head -1 | sed 's/.*(//')"

status=0
if [ -z "$configures" ]; then
    echo "FAIL: no configure seen"
    status=1
fi
if grep -q 'configure(640, 480' <<< "$configures"; then
    echo "FAIL: KWin asked for 640 x 480"
    status=1
fi
if [ -n "$expected" ]; then
    last=$(tail -n 1 <<< "$geometries" | sed -E 's/.*set_window_geometry\(-?[0-9]+, -?[0-9]+, ([0-9]+), ([0-9]+)\).*/\1x\2/')
    if [ "$last" != "$expected" ]; then
        echo "FAIL: last window geometry $last, expected $expected"
        status=1
    fi
fi
[ $status -eq 0 ] && echo "PASS"
exit $status
