# Progress: Twitch auth "level 1" (auth-token cookie) + v1.2.0

Checkpoints (tick when committed):
- [x] 1. TwitchAuth core: token normalization, storage (DPAPI / 0600 file), per-process streamlink config file, selftests
- [x] 2. Settings tab "Twitch account" (+ validate), StreamTile integration, error hints, ru translation 100%
- [x] 3. Real-streamlink verification (--config + twitch-api-header), Wine DPAPI check
- [x] 4. Docs (README en/ru), screenshots of the new tab
- [x] 5. Release v1.2.0: bump version, build all variants (Linux, static, AppImage, Windows cross), full variant with latest Streamlink, GitHub release, verify

## Notes
- 2026-12-13: box was replaced (no cmake/g++/qt/wine); reinstalled build deps via apt (see scripts/ docs). /workspace persisted.
- Code written so far (uncommitted at this note): src/TwitchAuth.{h,cpp}, selftest additions, CMake (crypt32 on WIN32).
- Checkpoint 3: Linux GUI run with a fake token (validate -> graceful 401 message; tiles show "Twitch rejected the account token"; no token -> streams play; token never in log/INI; temp config dir empty after start; stale config removed at start). Wine: selftest 51 PASS (DPAPI roundtrip), GUI saves/restores the token via DPAPI (INI has only the blob). Fixed Windows writeSecretFile (MoveFileExW after the temp file object is destroyed).
- Checkpoint 4: README.md / README.ru.md sections + settings-tab screenshots done.
- Checkpoint 5: assets built in /workspace/twitch-multiview-release/assets120 (Streamlink 8.6.3-1 is still the latest windows-builds release).
