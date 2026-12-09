#!/usr/bin/env bash
# OPTIONAL: cross-compile the Windows build on Linux with MinGW-w64 and assemble a
# portable folder/zip without windeployqt. The native scripts/build-windows.ps1 is the
# recommended way; this script exists so Windows builds can be produced from Linux CI.
#
# Requirements (Debian/Ubuntu):
#   sudo apt install g++-mingw-w64-x86-64-posix cmake ninja-build qt6-base-dev qt6-multimedia-dev qt6-tools-dev qt6-tools-dev-tools
#   pip install aqtinstall
#   aqt install-qt windows desktop 6.8.2 win64_mingw -m qtmultimedia -O ~/qt-win
# The host Qt (used for moc/rcc) must have the same version as the Windows Qt.
#
# Usage: QT_WIN_DIR=~/qt-win/6.8.2/mingw_64 scripts/cross-windows-mingw.sh
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
: "${QT_WIN_DIR:?set QT_WIN_DIR to the Windows Qt (…/6.x.y/mingw_64)}"
QT_HOST_DIR="${QT_HOST_DIR:-/usr}"
QT_HOST_CMAKE_DIR="${QT_HOST_CMAKE_DIR:-/usr/lib/$(gcc -dumpmachine)/cmake}"
BUILD_DIR="${BUILD_DIR:-$ROOT/build-win-cross}"
VERSION="$(sed -n 's/^project(TwitchMultiview VERSION \([0-9.]*\).*/\1/p' "$ROOT/CMakeLists.txt")"
NAME="TwitchMultiview-$VERSION-win64-mingw"
OUT="$ROOT/dist/$NAME"
TRIPLE=x86_64-w64-mingw32

cmake -S "$ROOT" -B "$BUILD_DIR" -G Ninja -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_TOOLCHAIN_FILE="$ROOT/cmake/mingw-w64-x86_64.cmake" \
    -DCMAKE_PREFIX_PATH="$QT_WIN_DIR" -DQt6_DIR="$QT_WIN_DIR/lib/cmake/Qt6" \
    -DQT_HOST_PATH="$QT_HOST_DIR" -DQT_HOST_PATH_CMAKE_DIR="$QT_HOST_CMAKE_DIR" \
    -DQt6LinguistTools_DIR="$QT_HOST_CMAKE_DIR/Qt6LinguistTools"   # host lrelease (the Windows one cannot run here)
cmake --build "$BUILD_DIR" --parallel
${TRIPLE}-strip "$BUILD_DIR/TwitchMultiview.exe"

rm -rf "$OUT"
mkdir -p "$OUT"/{platforms,styles,multimedia,imageformats,tls,networkinformation,translations}
cp "$BUILD_DIR/TwitchMultiview.exe" "$OUT/"
P="$QT_WIN_DIR/plugins"
cp "$P/platforms/qwindows.dll" "$OUT/platforms/"
cp "$P"/styles/*.dll "$OUT/styles/" 2>/dev/null || true
cp "$P/multimedia/ffmpegmediaplugin.dll" "$OUT/multimedia/"
cp "$P/imageformats/"{qico,qjpeg,qgif}.dll "$OUT/imageformats/"
cp "$P/tls/"*.dll "$OUT/tls/"
cp "$P/networkinformation/"*.dll "$OUT/networkinformation/" 2>/dev/null || true
cp "$QT_WIN_DIR/translations/qtbase_ru.qm" "$OUT/translations/" 2>/dev/null || true

# C++ runtime of the cross compiler (newer than Qt's, backwards compatible).
GCCDIR="$(dirname "$(${TRIPLE}-g++-posix -print-libgcc-file-name)")"
SEARCH=("$QT_WIN_DIR/bin" "$GCCDIR" "/usr/$TRIPLE/lib" "/usr/$TRIPLE/bin")

# Copy every non-system DLL the exe and plugins import (recursively).
declare -A SEEN
copy_deps() {
    local f="$1" dll src
    for dll in $(${TRIPLE}-objdump -p "$f" | sed -n 's/^\s*DLL Name: //p'); do
        [[ -n "${SEEN[$dll]:-}" ]] && continue
        SEEN[$dll]=1
        src=""
        for d in "$GCCDIR" "/usr/$TRIPLE/lib" "$QT_WIN_DIR/bin"; do
            [[ -f "$d/$dll" ]] && { src="$d/$dll"; break; }
        done
        [[ -z "$src" ]] && continue          # Windows system DLL
        cp -n "$src" "$OUT/"
        copy_deps "$src"
    done
}
while IFS= read -r -d '' f; do copy_deps "$f"; done < <(find "$OUT" -name '*.exe' -print0 -o -name '*.dll' -print0)
# FFmpeg libraries are loaded by the multimedia plugin
for lib in "$QT_WIN_DIR"/bin/{avcodec,avformat,avutil,swresample,swscale}-*.dll; do cp -n "$lib" "$OUT/"; done

printf 'Portable mode: settings and Streamlink are stored in the "data" folder next to TwitchMultiview.exe.\r\nDelete this file to use %%LOCALAPPDATA%%\\TwitchMultiview instead.\r\n' > "$OUT/portable.txt"
cp "$ROOT/README.md" "$ROOT/README.ru.md" "$OUT/" 2>/dev/null || true
(cd "$ROOT/dist" && rm -f "$NAME.zip" && zip -qr "$NAME.zip" "$NAME")
echo "Windows portable build: $OUT  ($ROOT/dist/$NAME.zip)"
