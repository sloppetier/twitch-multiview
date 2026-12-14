#pragma once
#include <QByteArray>
#include <QDateTime>
#include <QHash>
#include <QList>
#include <QString>
#include <QStringList>
#include <QUrl>

// Pure logic of the self-updater (no network, no widgets): versions, release notes,
// update manifests, the download plan and the safe file swap with rollback.
//
// Release layout (see docs/RELEASING.md):
//   update-manifest-<variant>.json  one per package variant, lists every app file with sha256/size/url
//   f-<sha256[:24]>.z               file contents, Qt qCompress format (4-byte BE size + zlib);
//                                   uploaded once — later releases point to the older asset URL
//   update-installed.json           shipped inside each package: what is installed (paths + sha256)
namespace UpdateCore {

constexpr const char *kRepo = "sloppetier/twitch-multiview";
constexpr const char *kInstalledRecord = "update-installed.json";
constexpr const char *kOldSuffix = ".tmv-old";
constexpr const char *kStagingDir = ".tmv-update";
constexpr const char *kAppImagePath = "$APPIMAGE"; // manifest path of the single AppImage file

// -1 / 0 / 1; "v1.2.10" > "1.2.9"; numeric parts split on . - _ (pre-release text sorts lower)
int compareVersions(const QString &a, const QString &b);

// Release notes: the part for `lang` between `<!-- lang:xx -->` markers (text before the first
// marker is kept as a common header). Without markers, "## English" / "## Русский" headings are
// recognised. Falls back to English, then to the whole text.
QString notesForLanguage(const QString &markdown, const QString &lang);

struct ReleaseInfo {
    QString tag;
    QString version;   // tag without the leading "v"
    QString name;
    QString body;
    QString htmlUrl;
    QDateTime published;
    bool draft = false;
    bool prerelease = false;
    QHash<QString, QString> assetUrls;  // name -> browser_download_url
    QHash<QString, qint64> assetSizes;
};

// GitHub /releases (array) or /releases/latest (object).
QList<ReleaseInfo> parseReleases(const QByteArray &json, QString *error = nullptr);
// Non-draft, non-prerelease releases newer than `current`, newest first.
QList<ReleaseInfo> newerReleases(const QList<ReleaseInfo> &all, const QString &current);
// Markdown with one "## <name>" section per release (newest first), in the UI language.
QString combinedNotes(const QList<ReleaseInfo> &newer, const QString &lang);

struct ManifestFile {
    QString path;          // relative to the app folder ('/' separated), or kAppImagePath
    QString sha256;        // of the uncompressed content, lower-case hex
    qint64 size = 0;
    QString url;           // where to download it
    QString compression;   // "zlib" (qCompress) or "none"
    qint64 downloadSize = 0;
    bool exec = false;
};

struct Manifest {
    QString version;
    QString variant;
    QString streamlinkVersion;  // bundled Streamlink of the full variants ("" = none)
    QList<ManifestFile> files;
    bool valid = false;
};

Manifest parseManifest(const QByteArray &json, QString *error = nullptr);
QByteArray installedRecord(const Manifest &m); // what update-installed.json contains after an update
// Paths listed in an installed record (empty if the file is missing / invalid).
QStringList recordedPaths(const QByteArray &recordJson, QString *variant = nullptr, QString *version = nullptr);

// Only plain relative paths inside the app folder; never the user data folder or the record itself.
bool isSafeRelativePath(const QString &path);

enum class Action { Download, Keep, Remove };
struct PlanItem {
    Action action = Action::Keep;
    ManifestFile file;    // for Remove only `path` is set
};
struct Plan {
    QList<PlanItem> items;
    qint64 downloadBytes = 0;
    qint64 totalBytes = 0;   // uncompressed size of the new version
    int downloads = 0;
    int removals = 0;
    QString error;           // e.g. unsafe path in the manifest
};

// localSha: sha256 of the files that exist locally (path -> hash), previous: paths of the
// installed record. Files only in `previous` are removed; unknown local files are never touched.
Plan makePlan(const Manifest &next, const QHash<QString, QString> &localSha, const QStringList &previous);

QString sha256OfFile(const QString &path);
QByteArray sha256Hex(const QByteArray &data);
QByteArray decompress(const QByteArray &blob, const QString &compression, bool *ok);

// Variant of this installation: "appimage" when running as an AppImage, otherwise the
// "variant" field of <appDir>/update-installed.json; "" = unknown (manual update only).
QString detectVariant(const QString &appDir, bool runningAsAppImage);

// https://api.github.com, or TMV_UPDATE_URL when it points to a loopback address (tests).
QString apiBase();
bool testMode();
// Download URLs must be this repo's GitHub release assets (or loopback in test mode).
bool isAllowedDownloadUrl(const QUrl &url);

// One file to put in place: staged (verified) content -> target path.
struct SwapItem {
    QString target;   // absolute
    QString staged;   // absolute, "" = remove target
    bool exec = false;
};
// Renames each existing target to <target>.tmv-old (allowed on Windows even for a running exe
// or loaded DLL), then moves the staged file in. On any failure everything is rolled back.
bool applySwap(const QList<SwapItem> &items, QString *error);
// Deletes <name>.tmv-old leftovers and a stale staging folder (next start after an update).
int cleanupOldFiles(const QString &dir, bool recursive = true);

} // namespace UpdateCore
