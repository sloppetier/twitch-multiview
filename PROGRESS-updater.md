# PROGRESS — self-update (v1.4.0)

- [x] 1. Core: version compare, notes language extraction, manifest parse/plan, safe apply + rollback, selftests
- [x] 2. Network: checker (releases list, manifest, SHA256SUMS), downloader; headless --check-update / --self-update
- [x] 3. UI: update dialog, Help menu, startup check, settings, RU translation
- [x] 4. scripts/make-update-manifest.py + docs/RELEASING.md
- [x] 5. E2E with mock GitHub (Linux static, AppImage, Wine), proxy, corrupted blob rollback
- [x] 6. Docs/screenshots, release v1.4.0

## Design notes
- Bundled Streamlink (data/streamlink, ~2000-2800 files) is NOT blob-listed (GitHub limit 1000 assets/release);
  the manifest carries its version as a component; if newer, the app's own Streamlink installer updates it.
- Blobs: `f-<sha256[:24]>.z` = Qt qCompress format (4-byte BE size + zlib); AppImage entry points at the regular .AppImage asset (compression "none").

## Test log (mock GitHub on 127.0.0.1:8766, real 1.4.0 -> 1.4.1 packages)
- Linux static: 2 of 7 files (README.txt + binary), 14.4 MB of 34 MB; OK, --version 1.4.1
- Linux static-full: same + "bundled Streamlink update" flag -> after GUI restart the Streamlink installer ran
- AppImage (extract-and-run): whole file replaced at $APPIMAGE (renamed file kept its name), 89 MB
- Windows portable under Wine: exe 451 KB + 2 READMEs = 464 KB; running exe renamed to .tmv-old, cleaned next start;
  with a changed loaded DLL + removed styles plugin: in-use rename works; GUI restart OK
- Corrupted blob (first or last file): checksum error, nothing changed, staging removed (Linux + Wine)
- Not writable folder -> clear error; rate limit 403 -> message with reset time; offline -> message
- Proxy: HTTP CONNECT and SOCKS5 to api.github.com seen in proxy log; Qt bypasses proxies for loopback, so the mock
  download path through a proxy is verified against the real release instead (1.3.99 test build -> real v1.4.0)
- Real release: a 1.3.99 test build (variant linux-x86_64-static) updated itself to the published v1.4.0 through
  HTTP proxy (CONNECT api.github.com, github.com, release-assets.githubusercontent.com) and through SOCKS5; with
  READMEs already present only 4 of 7 files were fetched.

## Release v1.4.0
- commit ef2ea2b56cc12175f0d4e0c0a85292942cfa7be7, https://github.com/sloppetier/twitch-multiview/releases/tag/v1.4.0
- 44 assets: 6 packages/SHA256SUMS + 5 manifests + 33 blobs (45 MB); all public downloads verified (sha256sum -c,
  every manifest URL decompressed and hashed)
