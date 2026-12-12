#!/bin/sh
# Builds the ResinTinker AppImage from a configured and built CMake build directory.
#   packaging/linux/build-appimage.sh <build-dir> <version> [output-dir]
# Uses linuxdeploy + linuxdeploy-plugin-qt (pinned below, checked by SHA-256). Qt is taken from QMAKE (or qmake6 /
# qmake on PATH). RESINTINKER_TOOLS_DIR caches the downloaded tools between runs.
set -eu

build=$(cd "$1" && pwd)
version=$2
out=$(mkdir -p "${3:-.}" && cd "${3:-.}" && pwd)
here=$(cd "$(dirname "$0")" && pwd)
root=$(cd "$here/../.." && pwd)
app_id=io.github.deepfoundry.ResinTinker

LINUXDEPLOY_URL=https://github.com/linuxdeploy/linuxdeploy/releases/download/1-alpha-20251107-1/linuxdeploy-x86_64.AppImage
LINUXDEPLOY_SHA256=c20cd71e3a4e3b80c3483cef793cda3f4e990aca14014d23c544ca3ce1270b4d
QT_PLUGIN_URL=https://github.com/linuxdeploy/linuxdeploy-plugin-qt/releases/download/1-alpha-20250213-1/linuxdeploy-plugin-qt-x86_64.AppImage
QT_PLUGIN_SHA256=15106be885c1c48a021198e7e1e9a48ce9d02a86dd0a1848f00bdbf3c1c92724

work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
tools=${RESINTINKER_TOOLS_DIR:-$work/tools}
mkdir -p "$tools"

fetch() { # url sha256 file
    if [ ! -f "$tools/$3" ] || ! echo "$2  $tools/$3" | sha256sum -c --status; then
        curl -sSfL -o "$tools/$3" "$1"
    fi
    echo "$2  $tools/$3" | sha256sum -c --quiet
    chmod +x "$tools/$3"
}
fetch "$LINUXDEPLOY_URL" "$LINUXDEPLOY_SHA256" linuxdeploy-x86_64.AppImage
fetch "$QT_PLUGIN_URL" "$QT_PLUGIN_SHA256" linuxdeploy-plugin-qt-x86_64.AppImage

cmake --install "$build" --prefix "$work/AppDir/usr"

export QMAKE="${QMAKE:-$(command -v qmake6 || command -v qmake)}"
export QML_SOURCES_PATHS="$root/src/app/qml"
# Native Wayland with an XCB fallback (the xcb plugin is always deployed). Qt 6.8 has libqwayland-egl/-generic,
# newer Qt one libqwayland: take what this Qt has.
plugins=$("$QMAKE" -query QT_INSTALL_PLUGINS)
wayland=""
for p in libqwayland.so libqwayland-egl.so libqwayland-generic.so; do
    if [ -f "$plugins/platforms/$p" ]; then
        wayland="${wayland:+$wayland;}$p"
    fi
done
[ -n "$wayland" ] || { echo "No Wayland platform plugin in $plugins" >&2; exit 1; }
export EXTRA_PLATFORM_PLUGINS="$wayland"
# The Qt plugin deploys the Wayland platform plugins but not the client-side integrations they load at run time
# (xdg-shell, decorations, EGL graphics integration): without xdg-shell no window opens on Wayland. Copy them in
# and let linuxdeploy deploy their dependencies.
deps_only=""
for d in wayland-shell-integration wayland-decoration-client wayland-graphics-integration-client; do
    if [ -d "$plugins/$d" ]; then
        mkdir -p "$work/AppDir/usr/plugins/$d"
        cp "$plugins/$d"/*.so "$work/AppDir/usr/plugins/$d/"
        deps_only="$deps_only --deploy-deps-only=$work/AppDir/usr/plugins/$d"
    fi
done
export APPIMAGE_EXTRACT_AND_RUN=1 # no FUSE needed (CI containers)
export OUTPUT="$out/ResinTinker-$version-x86_64.AppImage"
export PATH="$tools:$PATH"

# shellcheck disable=SC2086 # deps_only is a list of options
"$tools/linuxdeploy-x86_64.AppImage" \
    --appdir "$work/AppDir" \
    $deps_only \
    --desktop-file "$work/AppDir/usr/share/applications/$app_id.desktop" \
    --icon-file "$work/AppDir/usr/share/icons/hicolor/256x256/apps/$app_id.png" \
    --plugin qt \
    --output appimage

echo "Built $OUTPUT"
