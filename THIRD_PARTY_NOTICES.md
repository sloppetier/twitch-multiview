# Third-party components / Сторонние компоненты

Лицензия самого кода Twitch Multiview в репозитории **не указана** (выбор лицензии — за автором).
Ниже — чужие компоненты, которые входят в готовые сборки (релизы на GitHub), и их лицензии.
Исходный код Twitch Multiview полностью открыт в этом репозитории, поэтому все сборки можно
пересобрать самостоятельно (см. README, раздел «Сборка»).

| Компонент | Где используется | Лицензия | Исходный код |
|---|---|---|---|
| **Qt 6** (Core, Gui, Widgets, Network, Multimedia, Wayland) | все сборки (Windows и AppImage — Qt 6.8.2, динамически; статическая Linux — Qt 6.8.5, статически) | LGPL v3 (модули Qt Wayland — LGPLv3/GPL) | <https://download.qt.io/archive/qt/6.8/> |
| **FFmpeg** (libavcodec/format/util/swscale/swresample) | Windows: DLL из пакета Qt (сборка LGPL v2.1+); статическая Linux: FFmpeg 7.1.2, собран нами без `--enable-gpl` (LGPL v2.1+); AppImage: библиотеки Debian 13 (**GPL v2+**, собраны с libx264/libx265) | LGPL v2.1+ (GPL v2+ в AppImage) | <https://ffmpeg.org/releases/>, для AppImage — исходники пакета Debian `ffmpeg` (`apt source ffmpeg`, Debian 13) |
| **miniz** | распаковка zip (third_party/miniz, в репозитории) | MIT | <https://github.com/richgel999/miniz> |
| **Streamlink** | скачивается приложением при первом запуске; в вариантах «full» лежит в `data/streamlink` | BSD-2-Clause | <https://github.com/streamlink/streamlink>, сборки: <https://github.com/streamlink/windows-builds>, <https://github.com/streamlink/streamlink-appimage> |
| **FFmpeg из сборки Streamlink** (`ffmpeg.exe` / `usr/bin/ffmpeg`) | только то, что скачано/положено в `data/streamlink`; отдельная программа, запускается как процесс | GPL v3 (см. `ffmpeg/LICENSE.txt` в архиве Streamlink) | см. `ffmpeg/BUILDINFO.txt` в архиве, <https://github.com/streamlink/windows-builds> |
| **PulseAudio client library** (libpulse 17) | статическая Linux-сборка (Qt Multimedia → звук) | LGPL v2.1+ | <https://freedesktop.org/software/pulseaudio/releases/> |
| OpenSSL 3, FreeType, fontconfig, HarfBuzz, libpng, zlib, bzip2, brotli, expat, libxcb/X11, xkbcommon, libffi, wayland, pcre2, libjpeg | статическая Linux-сборка (Alpine Linux 3.25 пакеты/исходники) | Apache-2.0 / FTL / MIT / BSD / zlib и аналогичные разрешающие | пакеты и исходники Alpine/апстримов, см. `scripts/static/alpine-build.sh` |
| musl libc | статическая Linux-сборка | MIT | <https://musl.libc.org/> |
| libgcc / libstdc++ / MinGW-w64 runtime (`libgcc_s_seh-1.dll`, `libstdc++-6.dll`), winpthread | статическая Linux / Windows | GPLv3 с Runtime Library Exception; winpthread — MIT/ZPL | GCC / MinGW-w64 |
| DejaVu Sans | встроен в статическую сборку как запасной шрифт | Bitstream Vera / DejaVu (свободная) | <https://dejavu-fonts.github.io/> |

## Как заменить / пересобрать LGPL-библиотеки (relink)

* **Windows** и **AppImage**: Qt и FFmpeg лежат отдельными DLL / `.so` рядом с программой (в AppImage —
  внутри; `./Файл.AppImage --appimage-extract`). Их можно заменить своими сборками той же версии.
* **Статическая Linux-сборка**: Qt и FFmpeg слиты в один файл. Чтобы получить свой бинарник с изменённым Qt/FFmpeg,
  отредактируйте версии/параметры в `scripts/static/alpine-build.sh` и выполните
  `scripts/build-linux-static.sh` — скрипт скачивает исходники (Qt, FFmpeg, libpulse), собирает их статически
  в Alpine Linux и заново линкует приложение. Все исходники приложения — в этом репозитории.
* Тексты лицензий LGPL/GPL: <https://www.gnu.org/licenses/>.

Эта заметка — информационная и не является юридической консультацией.
