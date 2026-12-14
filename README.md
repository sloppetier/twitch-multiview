# Twitch Multiview — multi-stream Twitch viewer on Qt 6 + Streamlink

🇬🇧 **English** · 🇷🇺 [Русский](README.ru.md)

<img src="docs/screenshots/hero-main-corner-8-streams.jpg" alt="Twitch Multiview on Windows: main + right and bottom layout with 8 live streams" width="100%">

A desktop application (Windows / Linux) for watching several Twitch streams at once.
Pure Qt 6 Widgets / C++17 — no Electron, no Python inside the application. The app downloads and installs
Streamlink **by itself, into its own folder** (official portable builds; you don't need Python).

## Screenshots

<table>
  <tr>
    <td width="50%"><img src="docs/screenshots/main-corner-en.jpg" alt="English UI, main + right and bottom layout"><br><sub><b>English UI</b> — “main + right and bottom” layout, 5 streams</sub></td>
    <td width="50%"><img src="docs/screenshots/grid-2x2.jpg" alt="Grid 2x2 layout"><br><sub><b>Grid 2×2</b> — four streams</sub></td>
  </tr>
  <tr>
    <td width="50%"><img src="docs/screenshots/grid-3x3.jpg" alt="Grid 3x3 layout"><br><sub><b>Grid 3×3</b> — nine streams</sub></td>
    <td width="50%"><img src="docs/screenshots/layout-main-right.jpg" alt="Main + right layout"><br><sub><b>Main + right</b> — one big stream, three small ones on the right</sub></td>
  </tr>
  <tr>
    <td width="50%"><img src="docs/screenshots/layout-main-corner-after-swap.jpg" alt="Main + right and bottom after swapping the main stream"><br><sub><b>Swap main by click</b> — chess is now the main stream (streams are not restarted)</sub></td>
    <td width="50%"><img src="docs/screenshots/settings-interface-en.png" alt="Settings, Interface tab, language selector"><br><sub><b>Settings → Interface</b> — UI language: System / English / Русский</sub></td>
  </tr>
  <tr>
    <td width="50%"><img src="docs/screenshots/settings-twitch-en.png" alt="Settings, Twitch account tab"><br><sub><b>Settings → Twitch account</b> — log in with the auth-token for ad-free viewing and sub-only streams</sub></td>
    <td width="50%"><img src="docs/screenshots/followed-panel-en.png" alt="Followed channels panel"><br><sub><b>View → Followed channels (F2)</b> — live channels first, filter, double-click to add</sub></td>
  </tr>
</table>

## Download

Ready-made builds are on the [Releases](https://github.com/sloppetier/twitch-multiview/releases) page.

| File | For whom | Streamlink |
|---|---|---|
| `TwitchMultiview-<version>-windows-x64-portable.zip` | **Windows 10/11 x64** — unzip and run `TwitchMultiview.exe` (portable, data in `data/`) | downloaded by the app on first run (~85 MB) |
| `TwitchMultiview-<version>-windows-x64-full.zip` | the same, **works right away, nothing to download** | already in `data/streamlink` |
| `TwitchMultiview-<version>-x86_64.AppImage` | **Linux desktop** (X11/Wayland), GPU video output, needs glibc ≥ 2.39 (Ubuntu 24.04+, Debian 13, Fedora 40+, Arch) | downloaded by the app |
| `TwitchMultiview-<version>-linux-x86_64-static.tar.gz` | **Linux, anything** (old distributions, Alpine, minimal systems): one static file with no dependency on glibc or system libraries; video is drawn on the CPU, sound via PulseAudio/PipeWire | downloaded by the app (needs glibc ≥ 2.28) or a system `streamlink` + `ffmpeg` (set the path in Settings) |
| `TwitchMultiview-<version>-linux-x86_64-static-full.tar.gz` | the same + Streamlink inside, ready without downloading | already in `data/streamlink` (needs glibc ≥ 2.28) |
| `SHA256SUMS.txt` | checksums of all files: `sha256sum -c SHA256SUMS.txt` | |

How to choose: Windows → *portable* or *full*; modern Linux with a GPU → AppImage; everything else → *static*.
Third-party components and their licenses: [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).

## Features

* **Stream tiles**: channel field (name or `twitch.tv/...` link), quality choice
  (`best`, `1080p60`, `720p60`, `720p`, `480p`, …, `audio_only`; after start the list is replaced by the
  channel's real options), mute, volume, restart, "make main", expand, close.
* **Sound from one tile only** (optional): clicking a video moves the sound to that tile,
  the active tile gets a purple frame.
* **Layouts** (View menu, Ctrl+1…9, or the toolbar list): 1×1, 2 side by side (2×1), 2 stacked (1×2),
  grid 2×2, grid 3×3, "main + right", "main + bottom", **"main + right and bottom"**, auto grid
  (picks the number of columns for the number of streams and the window shape).
* **"Main + right and bottom"** (Ctrl+8): a big main stream in the top-left corner, small ones in a column on
  the right and a row along the bottom (an "L" shape). A k×k grid where the main tile takes (k−1)×(k−1):
  up to 6 streams — 3×3 (5 small), up to 8 — 4×4 (7 small), up to 10 — 5×5, and so on. The right column
  fills first, then the bottom row (right to left); while the bottom row is empty the main tile uses the full height.
* **Swap main by click**: in all "Main + …" layouts, clicking a small tile swaps it with the main one.
  Streams are not restarted (widgets are only moved), **the sound follows the new main stream**
  (with "sound from one tile only" on, the others are muted). Clicking the main tile just gives it the sound.
  The middle mouse button / the ↑ button on a tile does the same. Changing the layout does not restart video;
  tiles that don't fit into the layout are stopped and start again by themselves when they become visible.
  Double-click on an empty slot adds a channel.
* **Full screen** for the window (F11) and for **a single tile** (double-click on the video / tile button; Esc leaves).
* **Proxy**: none / HTTP / SOCKS5 (host, port, login, password, "DNS through the proxy" = `socks5h://`).
  Passed to streamlink as `--http-proxy …` and used by the app when downloading Streamlink
  (QNetworkProxy). There is a "Test" button.
* Twitch options: low latency (`--twitch-low-latency`), your own extra streamlink arguments.
  Ads are removed by Streamlink itself; with a Twitch account (Turbo/sub) there are none at all — see
  [Twitch account](#twitch-account-ad-free-viewing-sub-only-streams).
* **Followed channels** panel (F2): live/offline lists of your Twitch follows, filter, double-click to add — see
  [Followed channels](#followed-channels).
* **Auto-reconnect**: offline channels are checked every N seconds, an interrupted stream is restarted.
* **Persistence**: window, layout, open channels, quality, volume, which tile has the sound,
  all settings (QSettings, INI file). Everything is restored at startup.
* streamlink/ffmpeg log (Ctrl+L) — shows the full command line (the proxy password is masked).
* **UI languages**: English and Русский; choose in Settings → Interface (System / English / Русский).
  Default is the system language, English for unknown languages. New languages need no C++ changes:
  [docs/TRANSLATING.md](docs/TRANSLATING.md).
* Dark theme, HiDPI (fractional scales 125/150/175 % without rounding).

Shortcuts: Ctrl+N — add, F5 — restart all, F11 — full screen, Ctrl+H — hide tile control bars,
Ctrl+L — log, F2 — followed channels, Ctrl+, — settings, middle mouse button on a video — make it the main one.

## How it works

```
streamlink --stdout https://www.twitch.tv/<channel> <quality> [--http-proxy …]
   └─(pipe)→ ffmpeg -i pipe:0 -c copy -f mpegts pipe:1      # remux, no re-encoding
        └─→ LiveStreamBuffer (QIODevice) → QMediaPlayer::setSourceDevice → QVideoWidget
```

* Playback uses **Qt Multimedia (the Qt 6.5+ FFmpeg backend)** with hardware decoding
  (Windows: D3D11VA — works on both an RTX 5070 and a Radeon 780M; Linux: VA-API/CUDA if a driver is present).
* Why an ffmpeg remux: Twitch increasingly serves **fragmented MP4**. Qt's FFmpeg backend always seeks to the
  start after opening, and the MP4 demuxer breaks on a live stream after that (verified with both
  `--player-external-http` and a QIODevice). MPEG-TS has no such problem, so the stream is copied
  (`-c copy`, ~zero load) into MPEG-TS. ffmpeg comes from the same portable Streamlink build (the Windows
  build has it; on Linux the `streamlink+ffmpeg` AppImage variant is installed).
  If ffmpeg is not found, MPEG-TS streams still work, fMP4 ones don't (it is written to the log).
* No local HTTP ports: video goes through a pipe, so there are no firewall prompts.
* streamlink/ffmpeg processes are guaranteed to end together with the tile and the app:
  Linux — a separate process group + `PR_SET_PDEATHSIG`; Windows — a Job Object with `KILL_ON_JOB_CLOSE`
  (it also kills the python.exe that `streamlink.exe` starts).

### Streamlink installation by the app

On first run (or "Streamlink → Install / update", or in Settings) the app takes the latest release through the
GitHub API:

| OS | Repository | File | What happens |
|---|---|---|---|
| Windows | `streamlink/windows-builds` | `streamlink-<ver>-py3xx-x86_64.zip` (~85 MB) | unpacked by the bundled **miniz** library (a single .c file in `third_party/`), `bin\streamlink.exe` and `ffmpeg\ffmpeg.exe` are located |
| Linux | `streamlink/streamlink-appimage` | `streamlink+ffmpeg-<ver>-…-x86_64.AppImage` (~90 MB) | `chmod +x`, then `--appimage-extract` (FUSE is needed neither now nor at run time), `squashfs-root/AppRun` is used |

The installation goes into a temporary folder, is checked with `streamlink --version`, and only then atomically
replaces the old version. Download progress is shown; the download goes through the proxy if one is set.
You can set your own path to streamlink (and ffmpeg) in Settings.

Why miniz and not Windows' `tar.exe`: `tar` exists only in Windows 10 1803+, policies/antiviruses may cut it
down, and it has problems with non-ASCII profile paths; miniz is one file, MIT, builds on every platform
(and is covered by the self-test — unpacking a real Streamlink zip).

Where the data lives:
* The Windows build from `build-windows.ps1` is **portable**: `portable.txt` sits next to the exe,
  so settings and Streamlink are stored in `.\data\`. Delete `portable.txt` to use
  `%LOCALAPPDATA%\TwitchMultiview` instead.
* Linux: `~/.local/share/TwitchMultiview/` (Streamlink) and `~/.config/TwitchMultiview/TwitchMultiview.ini`.

## Twitch account (ad-free viewing, sub-only streams)

Streamlink only removes ads by skipping ad segments. If you are logged in with **Twitch Turbo** or are a **subscriber**
of a channel, Twitch itself serves you no ads, and subscriber-only streams open too. Without a web view in the app,
the login works through the browser cookie: in **Settings → Twitch account** paste the value of the `auth-token` cookie.

<img src="docs/screenshots/settings-twitch-en.png" alt="Settings, Twitch account tab" width="520">

1. Log in at twitch.tv in your browser.
2. Press **F12** → **Application** (Chrome/Edge) or **Storage** (Firefox) → **Cookies** → `https://www.twitch.tv`.
3. Copy the **Value** of the `auth-token` cookie and paste it into the field (a leading `OAuth ` and quotes are removed).
4. Press **Check**: the app asks `https://id.twitch.tv/oauth2/validate` (through your proxy settings) and shows
   the account name. Then **Save**; running streams can be restarted right away, new ones use the account automatically.

**Warning:** the token gives full access to your Twitch account. Never share it. If it leaks, log out of
twitch.tv everywhere (Security and privacy → Log out everywhere).

How the token is handled:

* **Storage — never in the settings INI.** Windows: encrypted with **DPAPI** (`CryptProtectData`, tied to your Windows
  account; only the base64 blob is kept in the settings, so portable mode works as usual). Linux: a separate file
  `twitch-token` in the data folder (`~/.local/share/TwitchMultiview/`), created atomically with mode `0600`.
  "Log out / clear" deletes it. Only the (non-secret) account name is cached in the INI to show it in the status bar.
* **Passing to Streamlink — not on the command line** (it would be visible to every process of the machine).
  For each stream the app writes a private temporary config (`0600`, in a `0700` directory under `$XDG_RUNTIME_DIR`
  or `%TEMP%`) with `twitch-api-header=Authorization=OAuth <token>` and starts Streamlink with `--config <file>`.
  The file is deleted as soon as Streamlink has read it, when the process ends, and stale files are removed at
  start-up. The token is masked in the log (Ctrl+L).
* The config also has `webbrowser=false`: with an invalid token Streamlink would otherwise open a visible
  Chrome window to get a client-integrity token. (Consequence: a token that Twitch additionally wants an
  integrity check for cannot be used — such a case is shown as an error on the tile.)
* If Twitch rejects the token, the tile shows "Twitch rejected the account token — check it in Settings → Twitch
  account" and does not retry in a loop. An expired token is the usual reason; copy a fresh cookie.
* Without a token everything works as before (anonymous playback, ads skipped by Streamlink).

## Followed channels

With a Twitch account set up (see above), **View → Followed channels** (**F2**) opens a side panel with the channels
you follow: live ones on top (most viewers first; avatar, name, game, viewers; the stream title is in the tooltip),
offline ones below (by name, collapsible). Type in the filter box to search by name or game.

<img src="docs/screenshots/followed-panel-en.png" alt="The Followed panel" width="260">

* **Double-click** (or Enter, or the **+** button) adds the channel to the layout. If it is already open, its tile is
  brought forward and flashes instead. Right-click: add, open on twitch.tv in the browser, copy the name.
* The list refreshes by itself every 2 minutes while the panel is open (**Settings → Interface**: 1–60 min or manual only)
  and with the ⟳ button; the footer shows "Updated hh:mm". A channel that has just gone live gets a **NEW** mark, the
  panel title shows the live count, and the status bar announces it (can be turned off in Settings).
* Without a token the panel shows a hint with a link to **Settings → Twitch account**. The panel is hidden by default,
  its state is remembered, and nothing is requested from Twitch while it is closed.
* Avatars are loaded lazily and cached in memory only; everything goes through the proxy from Settings.

How it works (and its limits): the list comes from Twitch's **internal GraphQL API** (`https://gql.twitch.tv/gql`,
the same one twitch.tv itself uses) with your `auth-token` — Twitch has no official, token-less way to read your follows
without registering an OAuth application. The query is plain GraphQL text (no persisted-query hashes), requested 100
follows per page until all of them are loaded. It is an *unofficial* interface that Twitch may change at any time:
then the panel shows a clear message (a smaller "live channels only" query is tried first), never a crash.
The token is sent only to `gql.twitch.tv` and is never logged.

## Updates

Since **1.4.0** the app updates itself from the GitHub releases of this repository.

<img src="docs/screenshots/update-dialog-en.png" alt="The update dialog" width="520">

* At startup (at most every 12 hours, can be turned off in **Settings → Interface**) it quietly asks GitHub for the
  newest release. If there is one, an **⬆ Update X available** button appears in the status bar. **Help → Check for
  updates…** checks at any time.
* The dialog shows **what changed** (the release notes in the UI language; if you skipped several versions, the notes
  of all of them) and **how much will be downloaded**. Buttons: *Update and restart*, *Skip this version*, *Later*,
  *Release page*.
* **Only new and changed files are downloaded.** Every release publishes a small manifest per package
  (`update-manifest-<package>.json`) with the sha256 of each app file; the app compares it with the files it has and
  downloads just the different ones (compressed), so a typical update of the Windows build is a few MB instead of the
  whole zip. The AppImage and the static Linux binary are single files and are replaced whole.
* Everything goes through the **proxy from Settings** (HTTP or SOCKS5), like the Streamlink installer.
* It is **safe**: files are downloaded into a staging folder next to the app, each one is checked against its sha256,
  and only then swapped in (on Windows the running files are renamed to `*.tmv-old` and removed at the next start).
  If anything fails, nothing is changed. Your settings, account token, `data/` folder and the Streamlink installed by
  the app are never touched. The bundled Streamlink of the *full* packages is refreshed by the Streamlink installer
  when a release ships a newer one.
* If the app folder is not writable (e.g. installed by an administrator), the dialog says so and links to the release
  page.
* Versions **1.3.0 and older have no updater** — download 1.4.0 once by hand; later versions update themselves.

Without a window: `TwitchMultiview --check-update` prints the plan, `--self-update` installs it.

## Building

You need: CMake ≥ 3.21, a C++17 compiler, **Qt ≥ 6.5** with the **Qt Multimedia** module (FFmpeg backend) and
**Qt Linguist Tools** (`lrelease`/`lupdate`, package `qt6-tools-dev` on Debian/Ubuntu; for translations).
Qt 6.8 LTS is recommended.

### Linux

```bash
# Debian 13 / Ubuntu 24.04+:
sudo apt install cmake ninja-build g++ qt6-base-dev qt6-multimedia-dev libqt6multimedia6 \
                 qt6-wayland qt6-translations-l10n qt6-tools-dev qt6-tools-dev-tools libgl-dev patchelf file
scripts/build-linux.sh                     # build + self-test + AppImage in dist/
NO_APPIMAGE=1 scripts/build-linux.sh       # build only (build-linux/TwitchMultiview)
QT_DIR=~/Qt/6.8.3/gcc_64 scripts/build-linux.sh   # Qt from the online installer / aqtinstall
```

The AppImage is built with `linuxdeploy` + `linuxdeploy-plugin-qt` (downloaded into `tools-cache/`) and contains
Qt, the plugins (xcb, wayland, multimedia/FFmpeg, TLS) and the FFmpeg libraries. An AppImage built on
Debian 13 needs glibc ≥ 2.39 (Ubuntu 24.04+, Debian 13, Fedora 40+, Arch). For older
distributions build on the oldest one you need (e.g. Ubuntu 22.04 + Qt from aqtinstall via `QT_DIR`).

Run: `chmod +x TwitchMultiview-*.AppImage && ./TwitchMultiview-*.AppImage`.

### Linux: fully static binary (no glibc, no system libraries)

```bash
scripts/build-linux-static.sh              # Docker/Podman if present; otherwise an Alpine chroot via sudo
ENGINE=chroot scripts/build-linux-static.sh
```

Everything is built inside Alpine Linux 3.25 (musl) by `scripts/static/alpine-build.sh`:
libXau, xcb-util*, libXrender/libXrandr, the libpulse 17 client, a minimal FFmpeg 7.1 (H.264/HEVC/AAC,
MPEG-TS), Qt 6.8.5 statically (qtbase without OpenGL, xcb + wayland, OpenSSL; qtmultimedia with FFmpeg and
PulseAudio; qtwayland; qttools' `lrelease` for the translations), then the application itself with `-static`.
The first run takes about an hour on 8 cores; afterwards only the application is rebuilt. The cache is
`build-static/` (owned by root, delete with sudo).
Result: `dist/TwitchMultiview-<ver>-linux-x86_64-static.tar.gz` — a single `TwitchMultiview` file (~33 MB,
`static-pie linked`, `ldd`: statically linked, not a single `GLIBC_` symbol).

Notes about the static build:
* **Video is drawn on the CPU** (`SoftwareVideoWidget`: QVideoSink → QImage → QPainter): a static musl binary
  cannot load the system OpenGL/Vulkan driver. Decoding is software too. In the test VM
  (8 vCPU Xeon, Xvfb) 4 streams at 720p: ~155 % CPU (the normal build with QVideoWidget there: ~178 %, because GL is
  software too). On real hardware the AppImage/Windows build with GPU output and hardware decoding
  is cheaper — the static build is for compatibility, not speed. You can force this output in a normal
  build with `TMV_SOFTWARE_VIDEO=1`.
* Sound goes through the PulseAudio protocol (works with PipeWire via pipewire-pulse). Plain ALSA is not supported.
* HTTPS certificates are looked up in the usual distribution locations (`/etc/ssl/certs/ca-certificates.crt`,
  `/etc/pki/tls/certs/ca-bundle.crt`, `/etc/ssl/cert.pem`, … or `SSL_CERT_FILE`).
* If fontconfig finds no fonts at all, an embedded DejaVu Sans is used.
* Platforms: X11 (xcb) and Wayland; there is `-platform offscreen` for headless installation.
* Streamlink is still downloaded by the app (the streamlink+ffmpeg AppImage, needs glibc ≥ 2.28). On
  musl distributions (Alpine) install `streamlink` and `ffmpeg` from packages and set the path in Settings.

Tested on: Debian 13 (host), Ubuntu 20.04 (glibc 2.31, no fonts or Qt — Streamlink installed over HTTPS,
6 streams), Alpine 3.25 (musl, system streamlink, 3 streams).

### Windows (MSVC 2022 recommended, or MinGW)

1. Install **Qt 6.8.x** with the online installer: the *MSVC 2022 64-bit* (or *MinGW 13.1 64-bit*) component
   + *Additional Libraries → Qt Multimedia*. In *Developer and Designer Tools* — *CMake* and *Ninja*.
2. For MSVC — **Visual Studio 2022** (or Build Tools) with the "Desktop development with C++" workload.
   For MinGW — the *MinGW 13.1 64-bit* component in Qt Tools.
3. In PowerShell from the project root:

```powershell
powershell -ExecutionPolicy Bypass -File scripts\build-windows.ps1 -QtDir C:\Qt\6.8.3\msvc2022_64
# or
powershell -ExecutionPolicy Bypass -File scripts\build-windows.ps1 -QtDir C:\Qt\6.8.3\mingw_64
```

The script sets up the Visual Studio environment (vswhere + vcvars64) or MinGW from `C:\Qt\Tools` itself, builds
Release, runs the self-test, calls `windeployqt`, copies the FFmpeg DLLs and (for MSVC) the
`msvcp140/vcruntime140` runtime right into the folder — no VC++ Redistributable needed. Result:
`dist\TwitchMultiview-1.4.0-win64\` and `dist\TwitchMultiview-1.4.0-win64.zip` — a portable folder
that runs on any Windows 10/11 x64 without installing Qt.

Static build for Windows (a single exe): build Qt statically
(`configure -static -static-runtime -release -submodules qtbase,qtmultimedia -feature-ffmpeg -ffmpeg-dir … -ffmpeg-static`),
then `cmake -DCMAKE_PREFIX_PATH=<static-qt>` — the project needs nothing special. The gain is
small: a downloaded Streamlink will still sit next to it.

### Cross-building Windows from Linux (optional)

`scripts/cross-windows-mingw.sh` — MinGW-w64 + Qt for Windows from aqtinstall + a host Qt of the same version,
produces `dist/TwitchMultiview-<ver>-win64-mingw.zip` without windeployqt (see the comment in the script).

## HiDPI

Qt 6 scales the UI automatically (Windows: per-monitor DPI v2; Linux: Wayland/X11 scale).
The `PassThrough` policy is on, so 150 % / 175 % on a 2.8K screen are not rounded up to 200 %.
Video is rendered at physical resolution. You can set the scale manually if needed:
`QT_SCALE_FACTOR=1.25`.

## Hardware decoding

Qt picks it by itself. To force it (for example NVIDIA on Linux):
`QT_FFMPEG_DECODING_HW_DEVICE_TYPES=cuda,vaapi`. Nine 1080p60 streams without hardware decoding need a
powerful CPU — for multi-viewing a quality of 720p60 / 480p is sensible (the default is 720p60).

## Translations

Source strings in the code are English; the Russian translation is `translations/TwitchMultiview_ru.ts`
(Qt Linguist). CMake compiles the `.qm` files and embeds them into the program (the static and Windows builds
too). How to add a language, update a translation after strings change and test the result (`--lang xx`) —
see [docs/TRANSLATING.md](docs/TRANSLATING.md).

## Code structure

| File | Purpose |
|---|---|
| `src/main.cpp` | QApplication, dark theme, HiDPI, language selection, command-line options |
| `src/I18n.*`, `translations/*.ts` | UI language selection and loading (embedded `.qm`), translation files |
| `src/MainWindow.*` | window, toolbar, menus, full screen, sound focus, save/restore |
| `src/StreamTile.*` | tile: controls, the streamlink → ffmpeg → player pipeline, reconnection |
| `src/LiveStreamBuffer.*` | thread-safe QIODevice between the process and QMediaPlayer |
| `src/LayoutManager.*` | placing tiles according to the layouts (no re-parenting of widgets), swap with the main tile |
| `src/SoftwareVideoWidget.*` | video output without OpenGL (QVideoSink → QImage → QPainter) for the static build |
| `src/StreamlinkManager.*` | streamlink/ffmpeg paths, argument building, channel/quality normalisation |
| `src/StreamlinkInstaller.*`, `src/InstallDialog.*` | downloading/installing Streamlink with progress |
| `src/SettingsDialog.*`, `src/AppSettings.*`, `src/ProxyConfig.*` | settings and proxy |
| `src/ProcessGuard.*` | terminating the process tree (Job Object / process group) |
| `src/UpdateCore.*`, `src/Updater.*`, `src/UpdateDialog.*` | self-update: versions, release notes, manifests, delta download, safe swap, dialog |
| `scripts/make-update-manifest.py`, `docs/RELEASING.md` | building the update manifests and blobs for a release |
| `src/ZipExtractor.*`, `third_party/miniz` | zip extraction without external dependencies |
| `tests/selftest.cpp` | self-test: proxy URL, quality, release asset choice, zip extraction, language matching |

Command line: `--channels a,b,c`, `--layout 2x2|3x3|1x1|2x1|1x2|main-right|main-bottom|main-corner|auto`,
`--no-restore`, `--lang system|en|ru|…` (UI language for this run), `--install-streamlink` (install/update Streamlink
without a window), `--print-command <channel>` (show the streamlink command line with the current settings), `--check-update` / `--self-update`
(check for / install an update without a window).

## License

The Twitch Multiview code is released under the [MIT](LICENSE) license. Licenses of the libraries used (Qt — LGPLv3,
FFmpeg — LGPL, miniz — MIT, Streamlink — BSD-2, etc.) and how to rebuild are in
[THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).
