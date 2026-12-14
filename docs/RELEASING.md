# Releasing Twitch Multiview

Since 1.4.0 the app updates itself from GitHub releases, so a release is more than the six packages: it also
carries the **update manifests** and the **file blobs** the updater downloads. Follow these steps exactly.

## 1. Build the packages

```sh
# version: project(... VERSION x.y.z) in CMakeLists.txt (+ the Windows dist name in README*.md)
QT_WIN_DIR=.../qt-win/6.8.2/mingw_64 scripts/cross-windows-mingw.sh   # dist/TwitchMultiview-x.y.z-win64-mingw/
ENGINE=chroot scripts/build-linux-static.sh                           # dist/...-linux-x86_64-static/
TOOLS_DIR=... scripts/build-linux.sh                                  # dist/...-x86_64.AppImage
```

Stage one folder per package (not zipped yet):

| Package (variant)            | Folder / file                                                          |
|------------------------------|------------------------------------------------------------------------|
| `windows-x64-portable`       | the mingw dist folder + `THIRD_PARTY_NOTICES.md`                        |
| `windows-x64-full`           | the same + `data/streamlink` (official Streamlink windows-builds zip)   |
| `linux-x86_64-static`        | the static dist folder                                                  |
| `linux-x86_64-static-full`   | the same + `portable.txt` + `data/streamlink` (extracted Streamlink AppImage) |
| `appimage`                   | the `.AppImage` file                                                    |

## 2. Make the update manifests (before zipping!)

```sh
scripts/make-update-manifest.py --version x.y.z --out upd \
  --stage windows-x64-portable=stage/TwitchMultiview-x.y.z-windows-x64-portable \
  --stage windows-x64-full=stage/TwitchMultiview-x.y.z-windows-x64-full \
  --stage linux-x86_64-static=stage/TwitchMultiview-x.y.z-linux-x86_64-static \
  --stage linux-x86_64-static-full=stage/TwitchMultiview-x.y.z-linux-x86_64-static-full \
  --stage appimage=stage/TwitchMultiview-x.y.z-x86_64.AppImage
```

It

* writes `update-installed.json` **into each package folder** — that is how an installed copy knows its variant and
  which files belong to it (only those may ever be deleted by an update);
* reads the manifests of the earlier releases from GitHub: a file whose sha256 is already published keeps that old
  download URL, so only **new or changed files** become new blobs `upd/blobs/f-<sha256[:24]>.z`
  (Qt `qCompress` format: 4-byte big-endian size + zlib), listed in `upd/new-blobs.txt`;
* writes `upd/update-manifest-<variant>.json` (path, sha256, size, compressed size, URL, exec bit per file).

`data/` (user data, bundled Streamlink), `portable.txt` and `update-installed.json` are never listed. The bundled
Streamlink of the *full* packages (≈2000–2800 files, more than GitHub's 1000 assets per release) is recorded only as
`"streamlink": "<version>"`; when it is newer than the installed one, the app runs its Streamlink installer after
the update. The AppImage is listed as one entry `$APPIMAGE` that points at the normal `.AppImage` asset.

Use `--no-previous` only for a release that must upload everything (1.4.0 did).

## 3. Archive and checksum

```sh
zip -r  ...-windows-x64-portable.zip  ...-windows-x64-portable/     # and -full
tar czf ...-linux-x86_64-static.tar.gz ...-linux-x86_64-static/     # and -static-full
cp upd/update-manifest-*.json assets/
sha256sum TwitchMultiview-* update-manifest-*.json > SHA256SUMS.txt
```

The app verifies the manifest against `SHA256SUMS.txt` when it lists it, so include the manifests there.

## 4. Publish

1. Tag the release commit `vx.y.z` (target the exact commit).
2. Create the release **as a draft**; upload the 6 packages, `SHA256SUMS.txt`, the 5 manifests and **every file in
   `upd/new-blobs.txt`**.
3. Release notes: one section per language, marked so the app can show only the UI language:

   ```markdown
   # Twitch Multiview x.y.z

   <!-- lang:en -->
   ### What's new
   - ...
   <!-- lang:ru -->
   ### Что нового
   - ...
   ```

   Text before the first marker is shown in every language. Keep it short: the update dialog shows it.
4. Publish the draft (only now do running apps see it — they ignore drafts and pre-releases).
5. Verify: download the public assets and run `sha256sum -c SHA256SUMS.txt`; check that every URL in the manifests
   answers (`curl -sIL`); run an older version with `--check-update`.

**Never delete or replace assets of older releases**: later manifests point at their blobs. Pre-releases are not
offered to users. A test hook exists for local testing only: `TMV_UPDATE_URL=http://127.0.0.1:<port>` (loopback
addresses only) replaces `https://api.github.com` and allows loopback download URLs.
