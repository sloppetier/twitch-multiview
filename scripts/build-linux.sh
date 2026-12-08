#!/usr/bin/env bash
# Build Twitch Multiview on Linux and package it as a self-contained AppImage.
#
# Usage:
#   scripts/build-linux.sh                 # system Qt 6 (qmake6 / qt6-base-dev ...)
#   QT_DIR=$HOME/Qt/6.8.3/gcc_64 scripts/build-linux.sh   # Qt from the online installer / aqtinstall
#   NO_APPIMAGE=1 scripts/build-linux.sh   # only build, no packaging
#
# Requirements: cmake >= 3.21, ninja (optional), a C++17 compiler, Qt >= 6.5 with
# the Multimedia module and its FFmpeg plugin. Packaging downloads linuxdeploy and
# linuxdeploy-plugin-qt into tools-cache/ (works without FUSE).
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
BUILD_DIR="${BUILD_DIR:-$ROOT/build-linux}"
APPDIR="$BUILD_DIR/AppDir"
TOOLS="${TOOLS_DIR:-$ROOT/tools-cache}"
OUT_DIR="${OUT_DIR:-$ROOT/dist}"
BUILD_TYPE="${BUILD_TYPE:-Release}"
VERSION="$(sed -n 's/^project(TwitchMultiview VERSION \([0-9.]*\).*/\1/p' "$ROOT/CMakeLists.txt")"
ARCH="$(uname -m)"

GEN=()
command -v ninja >/dev/null 2>&1 && GEN=(-G Ninja)
CMAKE_ARGS=(-DCMAKE_BUILD_TYPE="$BUILD_TYPE" -DCMAKE_INSTALL_PREFIX=/usr)
if [[ -n "${QT_DIR:-}" ]]; then
    CMAKE_ARGS+=(-DCMAKE_PREFIX_PATH="$QT_DIR")
    export PATH="$QT_DIR/bin:$PATH"
    export LD_LIBRARY_PATH="$QT_DIR/lib:${LD_LIBRARY_PATH:-}"
fi

echo "==> Configure ($BUILD_TYPE)"
cmake -S "$ROOT" -B "$BUILD_DIR" "${GEN[@]}" "${CMAKE_ARGS[@]}"
echo "==> Build"
cmake --build "$BUILD_DIR" --parallel
if [[ -x "$BUILD_DIR/tmv_selftest" ]]; then
    echo "==> Self-test"
    "$BUILD_DIR/tmv_selftest"
fi

if [[ -n "${NO_APPIMAGE:-}" ]]; then
    echo "Binary: $BUILD_DIR/TwitchMultiview"
    exit 0
fi

echo "==> Install into AppDir"
rm -rf "$APPDIR"
DESTDIR="$APPDIR" cmake --install "$BUILD_DIR"

echo "==> Fetch linuxdeploy"
mkdir -p "$TOOLS"
fetch() { [[ -x "$TOOLS/$1" ]] || { curl -fL --retry 3 -o "$TOOLS/$1" "$2"; chmod +x "$TOOLS/$1"; }; }
fetch "linuxdeploy-$ARCH.AppImage" "https://github.com/linuxdeploy/linuxdeploy/releases/download/continuous/linuxdeploy-$ARCH.AppImage"
fetch "linuxdeploy-plugin-qt-$ARCH.AppImage" "https://github.com/linuxdeploy/linuxdeploy-plugin-qt/releases/download/continuous/linuxdeploy-plugin-qt-$ARCH.AppImage"

# qmake is how linuxdeploy-plugin-qt finds the Qt installation.
if [[ -z "${QMAKE:-}" ]]; then
    for q in "${QT_DIR:-/nonexistent}/bin/qmake" qmake6 qmake; do
        if command -v "$q" >/dev/null 2>&1; then QMAKE="$(command -v "$q")"; break; fi
    done
fi
export QMAKE
echo "    QMAKE=$QMAKE"

# Multimedia backend (FFmpeg) + image formats; wayland if the platform plugin exists.
QT_PLUGIN_DIR="$("$QMAKE" -query QT_INSTALL_PLUGINS)"
EXTRA="multimedia;imageformats;tls"
export EXTRA_QT_MODULES="${EXTRA_QT_MODULES:-}"
export EXTRA_QT_PLUGINS="$EXTRA"
if [[ -f "$QT_PLUGIN_DIR/platforms/libqwayland-generic.so" ]]; then
    export EXTRA_PLATFORM_PLUGINS="libqwayland-generic.so;libqwayland-egl.so"
    EXTRA="$EXTRA;wayland-shell-integration;wayland-decoration-client"
    export EXTRA_QT_PLUGINS="$EXTRA"
else
    echo "    (Qt Wayland plugin not found: the AppImage will use X11/XWayland)"
fi
export APPIMAGE_EXTRACT_AND_RUN=1      # no FUSE needed for the tools
export NO_STRIP="${NO_STRIP:-}"
export LDAI_OUTPUT="TwitchMultiview-$VERSION-$ARCH.AppImage"
export OUTPUT="$LDAI_OUTPUT"

EXTRA_ARGS=()
# linuxdeploy-plugin-qt does not know this Wayland plugin type (EGL buffer integration): copy it by hand.
if [[ -d "$QT_PLUGIN_DIR/wayland-graphics-integration-client" && -n "${EXTRA_PLATFORM_PLUGINS:-}" ]]; then
    mkdir -p "$APPDIR/usr/plugins"
    cp -r "$QT_PLUGIN_DIR/wayland-graphics-integration-client" "$APPDIR/usr/plugins/"
    EXTRA_ARGS+=(--deploy-deps-only "$APPDIR/usr/plugins/wayland-graphics-integration-client")
fi

echo "==> Bundle Qt and create AppImage"
cd "$BUILD_DIR"
"$TOOLS/linuxdeploy-$ARCH.AppImage" \
    --appdir "$APPDIR" \
    "${EXTRA_ARGS[@]}" \
    --executable "$APPDIR/usr/bin/TwitchMultiview" \
    --desktop-file "$ROOT/resources/twitch-multiview.desktop" \
    --icon-file "$ROOT/resources/icons/twitch-multiview.png" \
    --icon-filename twitch-multiview \
    --plugin qt \
    --output appimage

mkdir -p "$OUT_DIR"
mv -f "$BUILD_DIR/$LDAI_OUTPUT" "$OUT_DIR/"
echo
echo "AppImage: $OUT_DIR/$LDAI_OUTPUT"
