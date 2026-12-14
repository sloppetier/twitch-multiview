# PROGRESS — self-update (v1.4.0)

- [x] 1. Core: version compare, notes language extraction, manifest parse/plan, safe apply + rollback, selftests
- [ ] 2. Network: checker (releases list, manifest, SHA256SUMS), downloader; headless --check-update / --self-update
- [ ] 3. UI: update dialog, Help menu, startup check, settings, RU translation
- [ ] 4. scripts/make-update-manifest.py + docs/RELEASING.md
- [ ] 5. E2E with mock GitHub (Linux static, AppImage, Wine), proxy, corrupted blob rollback
- [ ] 6. Docs/screenshots, release v1.4.0

## Design notes
- Bundled Streamlink (data/streamlink, ~2000-2800 files) is NOT blob-listed (GitHub limit 1000 assets/release);
  the manifest carries its version as a component; if newer, the app's own Streamlink installer updates it.
- Blobs: `f-<sha256[:24]>.z` = Qt qCompress format (4-byte BE size + zlib); AppImage entry points at the regular .AppImage asset (compression "none").
