# Progress: static Linux build + L layout (checkpoint)

- [x] Alpine 3.25 chroot, static deps (libXau, xcb-util*, libXrender/Xrandr, libpulse, FFmpeg 7.1.2 minimal) — build-static/prefix
- [x] Static Qt 6.8.5: qtbase (-no-opengl, xcb+wayland, openssl-linked), qtshadertools, qtmultimedia (ffmpeg+pulse), qtwayland, qttranslations
- [x] App static-pie musl binary (build-static/TwitchMultiview), selftest passes, ldd: statically linked
- [x] SoftwareVideoWidget (QVideoSink->QPainter), CA bundle fallback, embedded DejaVu font, offscreen plugin
- [x] Tested: host Debian 13 (Xvfb), Ubuntu 20.04 rootfs (glibc 2.31, no fonts; HTTPS installer OK), Alpine musl rootfs (system streamlink)
- [x] CPU: 4x720p static software ~155% vs dynamic QVideoWidget ~178% (8 vCPU Xeon VM, Xvfb)
- [x] L layout "main-corner" + swap-on-click for all main layouts (no stream restart, audio follows main)
- [x] scripts/build-linux-static.sh end-to-end run (chroot mode) -> dist/*-static.tar.gz
- [x] Rebuild AppImage + Windows cross with final code, selftests
- [x] Copy artifacts to /workspace, src zip, git commit, final screenshots
