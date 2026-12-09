#!/usr/bin/env bash
# Fully static Linux build (musl + static Qt 6, no glibc/system library dependencies).
#
#   scripts/build-linux-static.sh            # Docker or Podman if available, else an Alpine chroot (sudo)
#   ENGINE=chroot scripts/build-linux-static.sh
#
# Everything is built inside Alpine Linux by scripts/static/alpine-build.sh:
# libXau, xcb-util*, libpulse, FFmpeg (minimal), Qt 6 (qtbase/qtshadertools/qtmultimedia/
# qtwayland/qttranslations/qttools[lrelease]) as static libraries, then TwitchMultiview itself.
# The first run takes ~1-2 hours on 8 cores; later runs only rebuild the application.
# Cache: build-static/ (safe to delete). Result: dist/TwitchMultiview-<ver>-linux-x86_64-static.tar.gz
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
ALPINE_VER="${ALPINE_VER:-3.25}"
ALPINE_REL="${ALPINE_REL:-3.25.0}"
ARCH="$(uname -m)"
WORK="$ROOT/build-static"
mkdir -p "$ROOT/dist"; [[ -d "$WORK" ]] || mkdir -p "$WORK"

ENGINE="${ENGINE:-}"
if [[ -z "$ENGINE" ]]; then
    if command -v podman >/dev/null; then ENGINE=podman
    elif command -v docker >/dev/null && docker info >/dev/null 2>&1; then ENGINE=docker
    else ENGINE=chroot; fi
fi
echo "==> using $ENGINE"

case "$ENGINE" in
docker|podman)
    "$ENGINE" run --rm -e JOBS="${JOBS:-}" -v "$ROOT:/src" "docker.io/library/alpine:$ALPINE_VER" \
        sh /src/scripts/static/alpine-build.sh
    ;;
chroot)
    R="$WORK/alpine-root"
    if [[ ! -x "$R/bin/sh" ]]; then
        sudo mkdir -p "$R"
        curl -fL "https://dl-cdn.alpinelinux.org/alpine/v$ALPINE_VER/releases/$ARCH/alpine-minirootfs-$ALPINE_REL-$ARCH.tar.gz" \
            | sudo tar xz -C "$R"
        sudo cp /etc/resolv.conf "$R/etc/resolv.conf"
    fi
    cleanup() { for d in src dev/pts dev sys proc; do mountpoint -q "$R/$d" && sudo umount -l "$R/$d"; done; true; }
    trap cleanup EXIT
    for d in proc sys dev dev/pts; do mountpoint -q "$R/$d" || sudo mount --bind "/$d" "$R/$d"; done
    sudo mkdir -p "$R/src"
    mountpoint -q "$R/src" || sudo mount --bind "$ROOT" "$R/src"
    sudo chroot "$R" /usr/bin/env -i HOME=/root PATH=/usr/sbin:/usr/bin:/sbin:/bin JOBS="${JOBS:-}" \
        /bin/sh /src/scripts/static/alpine-build.sh
    ;;
*) echo "unknown ENGINE=$ENGINE" >&2; exit 1 ;;
esac

VER="$(sed -n 's/^project(TwitchMultiview VERSION \([0-9.]*\).*/\1/p' "$ROOT/CMakeLists.txt")"
NAME="TwitchMultiview-$VER-linux-$ARCH-static"
OUT="$ROOT/dist/$NAME"
rm -rf "$OUT"; mkdir -p "$OUT"
cp "$WORK/TwitchMultiview" "$OUT/"
chmod u+w "$OUT/TwitchMultiview"
# drop the leftover build-time RUNPATH (meaningless for a static binary)
command -v patchelf >/dev/null && patchelf --remove-rpath "$OUT/TwitchMultiview" || true
cp "$ROOT/resources/twitch-multiview.desktop" "$ROOT/resources/icons/twitch-multiview.png" "$OUT/"
cp "$ROOT/README.md" "$ROOT/README.ru.md" "$ROOT/THIRD_PARTY_NOTICES.md" "$OUT/" 2>/dev/null || true
cat > "$OUT/README.txt" <<TXT
Twitch Multiview $VER - static Linux x86_64 build (musl, Qt 6 linked statically).
Independent of glibc and system libraries: run ./TwitchMultiview on any distribution with X11 or Wayland.
Video is drawn in software (no OpenGL); sound goes through PulseAudio/PipeWire.
The app downloads Streamlink itself on first run (needs glibc >= 2.28); on musl distributions (Alpine)
install streamlink and ffmpeg from packages and set the path in Settings.
Portable mode: a file named portable.txt next to the program keeps all data in ./data.
UI language: Settings -> Interface (English / Russian), or ./TwitchMultiview --lang ru. Licenses: THIRD_PARTY_NOTICES.md

Twitch Multiview $VER - статическая сборка для Linux x86_64 (musl, Qt 6 статически).
Не зависит от glibc и системных библиотек: запускайте ./TwitchMultiview на любом дистрибутиве с X11 или Wayland.
Видео рисуется программно (без OpenGL), звук - PulseAudio/PipeWire.
Streamlink скачивается приложением при первом запуске (нужен glibc >= 2.28); на musl-дистрибутивах (Alpine)
поставьте streamlink и ffmpeg пакетами и укажите путь в настройках.
Портативный режим: файл portable.txt рядом с программой - данные в ./data.
Язык интерфейса: Настройки -> Интерфейс (English / Русский) или ./TwitchMultiview --lang ru.
TXT
tar -C "$ROOT/dist" -czf "$ROOT/dist/$NAME.tar.gz" "$NAME"
ls -la "$ROOT/dist/$NAME.tar.gz" "$OUT/TwitchMultiview"
