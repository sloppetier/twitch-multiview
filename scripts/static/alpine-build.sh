#!/bin/sh
# Runs INSIDE an Alpine Linux (musl) container/chroot. Builds every dependency as a
# static library, a static Qt 6 (no OpenGL, xcb + wayland, OpenSSL linked) and finally
# a fully static TwitchMultiview binary.
#   SRC  = project directory (default /src)
#   WORK = build/cache directory (default $SRC/build-static)
set -eu
SRC="${SRC:-/src}"
WORK="${WORK:-$SRC/build-static}"
PREFIX="$WORK/prefix"          # static deps + Qt
DL="$WORK/downloads"
JOBS="${JOBS:-$(nproc)}"
QT_VER="${QT_VER:-6.8.5}"
FFMPEG_VER="${FFMPEG_VER:-7.1.2}"
PULSE_VER="${PULSE_VER:-17.0}"
mkdir -p "$PREFIX" "$DL" "$WORK/src"
export PKG_CONFIG_PATH="$PREFIX/lib/pkgconfig:$PREFIX/share/pkgconfig"
export CFLAGS="-O2 -fPIC" CXXFLAGS="-O2 -fPIC"
export PATH="$PREFIX/bin:$PATH"

apk add --no-cache build-base cmake ninja perl python3 linux-headers pkgconf bash curl xz meson nasm \
    autoconf automake libtool util-macros xorgproto xcb-proto m4 gettext-dev file \
    libxcb-dev libxcb-static libx11-dev libx11-static libxkbcommon-dev libxkbcommon-static libxdmcp-dev \
    fontconfig-dev fontconfig-static freetype-dev freetype-static libpng-dev libpng-static \
    zlib-dev zlib-static expat-dev expat-static bzip2-dev bzip2-static brotli-dev brotli-static \
    openssl-dev openssl-libs-static libsndfile-dev libxext-dev libxext-static wayland-dev wayland-static wayland-protocols \
    libffi-dev gettext-static font-dejavu >/dev/null

fetch() {
    [ -f "$DL/$2" ] && return 0
    curl -fsSL --retry 3 --connect-timeout 20 --speed-limit 1000 --speed-time 60 -o "$DL/$2.part" "$1"
    mv "$DL/$2.part" "$DL/$2"
}
unpack() { rm -rf "$WORK/src/$2"; mkdir -p "$WORK/src/$2"; tar xf "$DL/$1" -C "$WORK/src/$2" --strip-components=1; }
done_mark() { [ -f "$WORK/.done-$1" ]; }
mark() { touch "$WORK/.done-$1"; }

autotools_static() { # name url
    name=$1; url=$2; file=$(basename "$url")
    done_mark "$name" && return 0
    echo "==> $name"; fetch "$url" "$file"; unpack "$file" "$name"
    (cd "$WORK/src/$name" && ./configure --prefix="$PREFIX" --enable-static --disable-shared >/dev/null && make -j"$JOBS" >/dev/null && make install >/dev/null)
    mark "$name"
}

# ---- X11 helpers that Alpine ships only as shared libs ---------------------------
X=https://xorg.freedesktop.org/archive/individual/lib
autotools_static libXau          $X/libXau-1.0.12.tar.xz
autotools_static xcb-util        $X/xcb-util-0.4.1.tar.xz
autotools_static xcb-util-image  $X/xcb-util-image-0.4.1.tar.xz
autotools_static xcb-util-keysyms $X/xcb-util-keysyms-0.4.1.tar.xz
autotools_static xcb-util-renderutil $X/xcb-util-renderutil-0.3.10.tar.xz
autotools_static xcb-util-wm     $X/xcb-util-wm-0.4.2.tar.xz
autotools_static xcb-util-cursor $X/xcb-util-cursor-0.1.5.tar.xz
# Qt Multimedia's FFmpeg plugin links Xrandr/Xext (X11 screen capture code)
autotools_static libXrender      $X/libXrender-0.9.12.tar.xz
autotools_static libXrandr       $X/libXrandr-1.5.4.tar.xz
# Alpine's libxcb.a needs libXau.a: make sure ours is preferred
cp -f "$PREFIX/lib/libXau.a" /usr/lib/libXau.a

# ---- PulseAudio client library (works with PulseAudio and PipeWire-pulse) ------
if ! done_mark pulse; then
    echo "==> libpulse $PULSE_VER (client only, static)"
    fetch https://freedesktop.org/software/pulseaudio/releases/pulseaudio-$PULSE_VER.tar.xz pulse.tar.xz
    unpack pulse.tar.xz pulse
    cd "$WORK/src/pulse"
    meson setup b --prefix="$PREFIX" --buildtype=release -Ddaemon=false -Dclient=true -Ddoxygen=false \
        -Dman=false -Dtests=false -Ddatabase=simple -Dglib=disabled -Dgtk=disabled -Ddbus=disabled \
        -Dx11=disabled -Dsystemd=disabled -Dbluez5=disabled -Dopenssl=disabled -Dasyncns=disabled \
        -Davahi=disabled -Dipv6=true -Dgsettings=disabled -Dtcpwrap=disabled -Dlirc=disabled \
        -Dudev=disabled -Delogind=disabled -Dconsolekit=disabled -Dfftw=disabled -Dsoxr=disabled \
        -Dspeex=disabled -Dwebrtc-aec=disabled -Dorc=disabled -Dvalgrind=disabled -Doss-output=disabled \
        -Djack=disabled -Dalsa=disabled -Dgstreamer=disabled -Dhal-compat=false -Dstream-restore-clear-old-devices=false \
        -Dbashcompletiondir=no -Dzshcompletiondir=no >/dev/null
    # only the object files matter (linking the .so may fail because of libintl): -k 0
    ninja -C b -k 0 >/dev/null 2>&1 || true
    ls b/src/pulse/libpulse.so.*.p/context.c.o b/src/libpulsecommon-$PULSE_VER.so.p/pulsecore_pstream.c.o >/dev/null
    # libpulse is always built shared by meson: turn its objects into one static archive
    rm -f "$PREFIX/lib/libpulse.a"
    ar rcs "$PREFIX/lib/libpulse.a" $(find b/src -path '*libpulse.so*.p/*.o' -o -path '*libpulsecommon*.p/*.o' | sort)
    mkdir -p "$PREFIX/include/pulse" "$PREFIX/lib/pkgconfig"
    cp src/pulse/*.h b/src/pulse/version.h "$PREFIX/include/pulse/" 2>/dev/null || true
    cat > "$PREFIX/lib/pkgconfig/libpulse.pc" <<PC
prefix=$PREFIX
libdir=\${prefix}/lib
includedir=\${prefix}/include
Name: libpulse
Description: PulseAudio client (static)
Version: $PULSE_VER
Libs: -L\${libdir} -lpulse -lintl -lpthread -lm
Cflags: -I\${includedir} -D_REENTRANT
PC
    cd "$WORK"; mark pulse
fi
# qtmultimedia looks for PulseAudioConfig.cmake (normally installed by the full PulseAudio)
mkdir -p "$PREFIX/lib/cmake/PulseAudio"
cat > "$PREFIX/lib/cmake/PulseAudio/PulseAudioConfig.cmake" <<CM
set(PulseAudio_FOUND TRUE)
set(PULSEAUDIO_FOUND TRUE)
set(PULSEAUDIO_VERSION "$PULSE_VER")
set(PULSEAUDIO_INCLUDE_DIR "$PREFIX/include")
set(PULSEAUDIO_LIBRARY "$PREFIX/lib/libpulse.a;/usr/lib/libintl.a")
CM

# ---- FFmpeg: only what a Twitch stream (MPEG-TS, H.264/HEVC/AV1?, AAC) needs ------
if ! done_mark ffmpeg; then
    echo "==> FFmpeg $FFMPEG_VER (static, minimal)"
    fetch https://ffmpeg.org/releases/ffmpeg-$FFMPEG_VER.tar.xz ffmpeg.tar.xz
    unpack ffmpeg.tar.xz ffmpeg
    cd "$WORK/src/ffmpeg"
    ./configure --prefix="$PREFIX" --enable-static --disable-shared --enable-pic --disable-programs \
        --disable-doc --disable-debug --disable-autodetect --disable-everything --disable-avdevice \
        --enable-avcodec --enable-avformat --enable-avutil --enable-swscale --enable-swresample --enable-avfilter \
        --enable-decoder=h264,hevc,aac,aac_latm,aac_fixed,mp3,mp3float,opus,vorbis,flac,pcm_s16le,mjpeg,png \
        --enable-parser=h264,hevc,aac,aac_latm,mpegaudio,opus \
        --enable-demuxer=mpegts,mov,aac,mp3,hls,matroska,wav,ogg,flac \
        --enable-protocol=file,pipe \
        --enable-bsf=h264_mp4toannexb,hevc_mp4toannexb,aac_adtstoasc,extract_extradata \
        --enable-filter=scale,aresample,format,aformat,anull,null,abuffer,abuffersink,buffer,buffersink \
        --enable-encoder=pcm_s16le --enable-muxer=wav >/dev/null
    make -j"$JOBS" >/dev/null && make install >/dev/null
    cd "$WORK"; mark ffmpeg
fi

# ---- Qt ---------------------------------------------------------------------------
QTURL=https://download.qt.io/archive/qt/${QT_VER%.*}/$QT_VER/submodules
QT_PREFIX="$PREFIX/qt6"
if ! done_mark qtbase; then
    echo "==> qtbase $QT_VER (static, no OpenGL)"
    fetch $QTURL/qtbase-everywhere-opensource-src-$QT_VER.tar.xz qtbase.tar.xz
    unpack qtbase.tar.xz qtbase
    mkdir -p "$WORK/src/qtbase/b" && cd "$WORK/src/qtbase/b"
    ../configure -prefix "$QT_PREFIX" -static -release -optimize-size -no-pch \
        -nomake tests -nomake examples -no-opengl -no-feature-vulkan -no-feature-egl \
        -no-glib -no-icu -no-dbus -no-gtk -no-feature-sql -no-feature-printsupport \
        -no-feature-eglfs -no-feature-linuxfb -no-feature-vnc -no-feature-directfb -no-feature-kms \
        -xcb -xcb-xlib -bundled-xcb-xinput -feature-xkbcommon-x11 \
        -fontconfig -system-freetype -qt-harfbuzz -qt-libpng -qt-libjpeg -system-zlib -qt-pcre \
        -openssl-linked -feature-wayland \
        -- -DCMAKE_PREFIX_PATH="$PREFIX" -DOPENSSL_USE_STATIC_LIBS=ON \
           -DCMAKE_FIND_LIBRARY_SUFFIXES=".a" >"$WORK/qtbase-configure.log" 2>&1 \
        || { tail -60 "$WORK/qtbase-configure.log"; exit 1; }
    cmake --build . --parallel "$JOBS" >"$WORK/qtbase-build.log" 2>&1 || { tail -60 "$WORK/qtbase-build.log"; exit 1; }
    cmake --install . >/dev/null
    cd "$WORK"; mark qtbase
fi

qt_module() { # name
    m=$1; shift
    done_mark "$m" && return 0
    echo "==> $m $QT_VER"
    fetch $QTURL/$m-everywhere-opensource-src-$QT_VER.tar.xz $m.tar.xz
    unpack $m.tar.xz $m
    mkdir -p "$WORK/src/$m/b" && cd "$WORK/src/$m/b"
    "$QT_PREFIX/bin/qt-configure-module" .. "$@" -- -DCMAKE_PREFIX_PATH="$PREFIX" \
        -DCMAKE_FIND_LIBRARY_SUFFIXES=".a" >"$WORK/$m-configure.log" 2>&1 || { tail -60 "$WORK/$m-configure.log"; exit 1; }
    cmake --build . --parallel "$JOBS" >"$WORK/$m-build.log" 2>&1 || { tail -60 "$WORK/$m-build.log"; exit 1; }
    cmake --install . >/dev/null
    cd "$WORK"; mark "$m"
}
qt_module qtshadertools
qt_module qtmultimedia -no-feature-gstreamer -feature-ffmpeg -feature-pulseaudio -no-feature-alsa
qt_module qtwayland -no-feature-wayland-egl -no-feature-wayland-brcm -no-feature-wayland-vulkan-server-buffer \
    -no-feature-wayland-drm-egl-server-buffer -no-feature-wayland-libhybris-egl-server-buffer -no-feature-wayland-dmabuf-server-buffer \
    -no-feature-wayland-server
# only lrelease/lupdate (Qt Linguist command-line tools) - used to compile the app's .ts into embedded .qm
qt_module qttools -feature-linguist -no-feature-assistant -no-feature-designer -no-feature-qdoc -no-feature-clang \
    -no-feature-pixeltool -no-feature-distancefieldgenerator -no-feature-kmap2qmap -no-feature-qdbus -no-feature-qev \
    -no-feature-qtattributionsscanner -no-feature-qtdiag -no-feature-qtplugininfo
# needs lrelease from qttools above to produce qtbase_<lang>.qm (embedded into the app)
qt_module qttranslations

# ---- the application ------------------------------------------------------------
[ "${SKIP_APP:-0}" = 1 ] && exit 0
TMV_STATIC_EXTRA_LIBS="${TMV_STATIC_EXTRA_LIBS:-$PREFIX/lib/libpulse.a;intl;fontconfig;freetype;expat;png;bz2;brotlidec;brotlicommon;z;xkbcommon-x11;xkbcommon;Xrandr;Xrender;Xext;X11-xcb;X11;xcb;Xau;Xdmcp;ssl;crypto;ffi}"
echo "==> TwitchMultiview (static)"
APPB="$WORK/app"
rm -f "$APPB/CMakeCache.txt"
cmake -S "$SRC" -B "$APPB" -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_FIND_LIBRARY_SUFFIXES=.a -DCMAKE_PREFIX_PATH="$QT_PREFIX;$PREFIX" \
    -DTMV_STATIC=ON -DTMV_QT_TRANSLATIONS_DIR="$QT_PREFIX/translations" \
    -DTMV_FALLBACK_FONT=/usr/share/fonts/dejavu/DejaVuSans.ttf \
    -DTMV_STATIC_EXTRA_LIBS="$TMV_STATIC_EXTRA_LIBS" \
    -DCMAKE_EXE_LINKER_FLAGS="-static -static-libgcc -static-libstdc++" >/dev/null
cmake --build "$APPB" --parallel "$JOBS"
"$APPB/tmv_selftest"
strip -o "$WORK/TwitchMultiview" "$APPB/TwitchMultiview"
file "$WORK/TwitchMultiview"
ls -la "$WORK/TwitchMultiview"
