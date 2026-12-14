#!/usr/bin/env python3
"""Build the self-update manifests and file blobs for a release.

For every package variant the script lists all app files (relative to the app folder) with
their sha256 and size, and writes:

  <out>/update-manifest-<variant>.json   uploaded as release assets
  <out>/blobs/f-<sha256[:24]>.z          only files no earlier release has uploaded yet
  <out>/new-blobs.txt                    the blobs to upload with this release
  <stage>/update-installed.json          written INTO the package folder (zip/tar it afterwards)

A file whose content is unchanged keeps the download URL of the release that uploaded it first
(read from the previous releases' manifests), so every release uploads only new/changed files.
Blob format = Qt qCompress: 4-byte big-endian uncompressed size + zlib stream.

Not listed (never touched by the updater): data/ (user data, bundled Streamlink),
portable.txt, update-installed.json. The bundled Streamlink of the *-full variants is
recorded as a version ("streamlink") and refreshed by the app's own Streamlink installer.

Usage (see docs/RELEASING.md):
  scripts/make-update-manifest.py --version 1.4.0 --out OUT \
      --stage windows-x64-portable=DIR --stage windows-x64-full=DIR \
      --stage linux-x86_64-static=DIR --stage linux-x86_64-static-full=DIR \
      --stage appimage=FILE.AppImage
Options:
  --previous-dir DIR     use update-manifest-*.json from DIR instead of GitHub (tests)
  --no-previous          upload everything (first release with an updater)
  --download-base URL    default https://github.com/<repo>/releases/download/v<version>
  --api URL              default https://api.github.com (honours HTTPS_PROXY / https_proxy)
"""
import argparse
import configparser
import glob
import hashlib
import json
import os
import stat
import struct
import sys
import urllib.request
import zlib

REPO = "sloppetier/twitch-multiview"
EXCLUDE_TOP = {"data", "portable.txt", "update-installed.json", ".tmv-update"}
VARIANTS = {"windows-x64-portable", "windows-x64-full", "linux-x86_64-static",
            "linux-x86_64-static-full", "appimage"}


def sha256_file(path):
    h = hashlib.sha256()
    with open(path, "rb") as f:
        for chunk in iter(lambda: f.read(1 << 20), b""):
            h.update(chunk)
    return h.hexdigest()


def qcompress(data):
    return struct.pack(">I", len(data)) + zlib.compress(data, 9)


def fetch_json(url):
    req = urllib.request.Request(url, headers={"Accept": "application/vnd.github+json",
                                               "User-Agent": "twitch-multiview-release-script"})
    with urllib.request.urlopen(req, timeout=60) as r:
        return json.load(r)


def previous_manifests(args):
    """sha256 -> (url, download_size) of blobs already published."""
    manifests = []
    if args.no_previous:
        return {}
    if args.previous_dir:
        for p in sorted(glob.glob(os.path.join(args.previous_dir, "update-manifest-*.json"))):
            with open(p, encoding="utf-8") as f:
                manifests.append(json.load(f))
    else:
        releases = fetch_json(f"{args.api}/repos/{REPO}/releases?per_page=100")
        for rel in releases:
            if rel.get("draft") or rel.get("tag_name") == f"v{args.version}":
                continue
            for a in rel.get("assets", []):
                if a["name"].startswith("update-manifest-") and a["name"].endswith(".json"):
                    manifests.append(fetch_json(a["browser_download_url"]))
    known = {}
    for m in manifests:
        for f in m.get("files", []):
            if f.get("compression") == "zlib" and "/f-" in f.get("url", ""):
                known.setdefault(f["sha256"], (f["url"], f.get("download_size", f["size"])))
    print(f"previous manifests: {len(manifests)}, known blobs: {len(known)}")
    return known


def list_files(root):
    out = []
    for dirpath, dirnames, filenames in os.walk(root):
        rel_dir = os.path.relpath(dirpath, root)
        if rel_dir == ".":
            dirnames[:] = [d for d in dirnames if d not in EXCLUDE_TOP]
        dirnames.sort()
        for name in sorted(filenames):
            rel = name if rel_dir == "." else os.path.join(rel_dir, name).replace(os.sep, "/")
            if rel_dir == "." and name in EXCLUDE_TOP:
                continue
            if ".tmv-old" in name:
                continue
            full = os.path.join(dirpath, name)
            if os.path.islink(full):
                sys.exit(f"symlinks are not supported: {full}")
            out.append((rel, full))
    return out


def streamlink_version(root):
    ini = os.path.join(root, "data", "streamlink", "install.ini")
    if not os.path.isfile(ini):
        return ""
    cp = configparser.ConfigParser()
    cp.read(ini, encoding="utf-8")
    for section in cp.sections() + ["General"]:
        if cp.has_option(section, "version"):
            return cp.get(section, "version")
    with open(ini, encoding="utf-8") as f:  # QSettings may write keys without a section
        for line in f:
            if line.startswith("version="):
                return line.split("=", 1)[1].strip()
    return ""


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--version", required=True)
    ap.add_argument("--out", required=True)
    ap.add_argument("--stage", action="append", default=[], metavar="VARIANT=PATH")
    ap.add_argument("--previous-dir")
    ap.add_argument("--no-previous", action="store_true")
    ap.add_argument("--download-base")
    ap.add_argument("--api", default="https://api.github.com")
    args = ap.parse_args()
    base = (args.download_base or f"https://github.com/{REPO}/releases/download/v{args.version}").rstrip("/")

    known = previous_manifests(args)
    blob_dir = os.path.join(args.out, "blobs")
    os.makedirs(blob_dir, exist_ok=True)
    new_blobs = {}  # name -> path
    reused = 0

    for spec in args.stage:
        variant, _, path = spec.partition("=")
        if variant not in VARIANTS:
            sys.exit(f"unknown variant {variant!r} (expected one of {sorted(VARIANTS)})")
        manifest = {"format": 1, "app": "TwitchMultiview", "version": args.version, "variant": variant,
                    "streamlink": "", "files": []}
        if variant == "appimage":
            if not os.path.isfile(path):
                sys.exit(f"{path}: AppImage file expected")
            name = os.path.basename(path)
            size = os.path.getsize(path)
            manifest["files"].append({"path": "$APPIMAGE", "sha256": sha256_file(path), "size": size,
                                      "download_size": size, "url": f"{base}/{name}",
                                      "compression": "none", "exec": True})
        else:
            if not os.path.isdir(path):
                sys.exit(f"{path}: package folder expected")
            manifest["streamlink"] = streamlink_version(path)
            record = {"format": 1, "version": args.version, "variant": variant, "files": []}
            for rel, full in list_files(path):
                digest = sha256_file(full)
                size = os.path.getsize(full)
                is_exec = variant.startswith("linux") and bool(os.stat(full).st_mode & stat.S_IXUSR)
                if digest in known:
                    url, dsize = known[digest]
                    reused += 1  # published by an earlier release, or shared with another package
                else:
                    blob = f"f-{digest[:24]}.z"
                    blob_path = os.path.join(blob_dir, blob)
                    if blob not in new_blobs:
                        with open(full, "rb") as f:
                            data = f.read()
                        with open(blob_path, "wb") as f:
                            f.write(qcompress(data))
                        new_blobs[blob] = blob_path
                    url, dsize = f"{base}/{blob}", os.path.getsize(blob_path)
                    known[digest] = (url, dsize)
                manifest["files"].append({"path": rel, "sha256": digest, "size": size, "download_size": dsize,
                                          "url": url, "compression": "zlib", "exec": is_exec})
                record["files"].append({"path": rel, "sha256": digest})
            with open(os.path.join(path, "update-installed.json"), "w", encoding="utf-8") as f:
                json.dump(record, f, indent=1)
                f.write("\n")
        out = os.path.join(args.out, f"update-manifest-{variant}.json")
        with open(out, "w", encoding="utf-8") as f:
            json.dump(manifest, f, indent=1)
            f.write("\n")
        total = sum(x["size"] for x in manifest["files"])
        print(f"{variant}: {len(manifest['files'])} files, {total} bytes, streamlink={manifest['streamlink'] or '-'}")

    with open(os.path.join(args.out, "new-blobs.txt"), "w") as f:
        for name in sorted(new_blobs):
            f.write(os.path.abspath(new_blobs[name]) + "\n")
    blob_bytes = sum(os.path.getsize(p) for p in new_blobs.values())
    print(f"new blobs: {len(new_blobs)} ({blob_bytes} bytes); file entries reusing an existing blob: {reused}")
    if len(new_blobs) + 20 > 1000:
        sys.exit("too many assets for one GitHub release (limit 1000)")


if __name__ == "__main__":
    main()
