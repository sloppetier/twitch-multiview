#include "UpdateCore.h"

#include <QCryptographicHash>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QHostAddress>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QSet>
#include <QtEndian>
#include <algorithm>

namespace UpdateCore {

// ---------------------------------------------------------------- versions
static void splitVersion(QString v, QList<qint64> *nums, bool *pre)
{
    v = v.trimmed();
    if (v.startsWith(QLatin1Char('v')) || v.startsWith(QLatin1Char('V')))
        v.remove(0, 1);
    *pre = false;
    const QStringList parts = v.split(QRegularExpression(QStringLiteral("[.\\-_+]")), Qt::SkipEmptyParts);
    for (const QString &p : parts) {
        bool ok = false;
        const qint64 n = p.toLongLong(&ok);
        if (!ok) { *pre = true; break; }
        nums->append(n);
    }
}

int compareVersions(const QString &a, const QString &b)
{
    QList<qint64> na, nb;
    bool pa = false, pb = false;
    splitVersion(a, &na, &pa);
    splitVersion(b, &nb, &pb);
    const int n = int(qMax(na.size(), nb.size()));
    for (int i = 0; i < n; ++i) {
        const qint64 x = i < na.size() ? na[i] : 0;
        const qint64 y = i < nb.size() ? nb[i] : 0;
        if (x != y)
            return x < y ? -1 : 1;
    }
    if (pa != pb)
        return pa ? -1 : 1;
    return 0;
}

// ---------------------------------------------------------------- notes
static QString pickSection(const QString &preamble, const QHash<QString, QString> &sections,
                           const QStringList &order, const QString &lang)
{
    QString body;
    if (sections.contains(lang))
        body = sections.value(lang);
    else if (sections.contains(QStringLiteral("en")))
        body = sections.value(QStringLiteral("en"));
    else if (!order.isEmpty())
        body = sections.value(order.first());
    const QString pre = preamble.trimmed();
    return (pre.isEmpty() ? body.trimmed() : pre + QStringLiteral("\n\n") + body.trimmed()).trimmed();
}

QString notesForLanguage(const QString &md, const QString &langIn)
{
    const QString lang = langIn.left(2).toLower();
    // 1) explicit markers
    static const QRegularExpression marker(QStringLiteral("<!--\\s*lang:\\s*([A-Za-z_-]+)\\s*-->"));
    auto it = marker.globalMatch(md);
    if (it.hasNext()) {
        QHash<QString, QString> sections;
        QStringList order;
        QString preamble;
        int lastEnd = -1;
        QString lastLang;
        while (it.hasNext()) {
            const QRegularExpressionMatch m = it.next();
            if (lastEnd < 0)
                preamble = md.left(m.capturedStart());
            else
                sections[lastLang] += md.mid(lastEnd, m.capturedStart() - lastEnd);
            lastLang = m.captured(1).left(2).toLower();
            if (!order.contains(lastLang))
                order << lastLang;
            lastEnd = m.capturedEnd();
        }
        sections[lastLang] += md.mid(lastEnd);
        return pickSection(preamble, sections, order, lang);
    }
    // 2) "## English" / "## Русский" headings (releases before 1.4.0)
    static const QRegularExpression heading(QStringLiteral("^##\\s+(English|Русский)\\s*$"),
                                            QRegularExpression::MultilineOption);
    auto ht = heading.globalMatch(md);
    if (ht.hasNext()) {
        QHash<QString, QString> sections;
        QStringList order;
        QString preamble;
        int lastEnd = -1;
        QString lastLang;
        while (ht.hasNext()) {
            const QRegularExpressionMatch m = ht.next();
            if (lastEnd < 0)
                preamble = md.left(m.capturedStart());
            else
                sections[lastLang] += md.mid(lastEnd, m.capturedStart() - lastEnd);
            lastLang = m.captured(1) == QLatin1String("English") ? QStringLiteral("en") : QStringLiteral("ru");
            order << lastLang;
            lastEnd = m.capturedEnd();
        }
        sections[lastLang] += md.mid(lastEnd);
        return pickSection(preamble, sections, order, lang);
    }
    return md.trimmed();
}

// ---------------------------------------------------------------- releases
QList<ReleaseInfo> parseReleases(const QByteArray &json, QString *error)
{
    QList<ReleaseInfo> out;
    QJsonParseError pe;
    const QJsonDocument doc = QJsonDocument::fromJson(json, &pe);
    QJsonArray arr;
    if (doc.isArray())
        arr = doc.array();
    else if (doc.isObject() && doc.object().contains(QStringLiteral("tag_name")))
        arr.append(doc.object());
    else {
        if (error)
            *error = doc.isObject() ? doc.object().value(QStringLiteral("message")).toString(QStringLiteral("unexpected reply"))
                                    : pe.errorString();
        return out;
    }
    for (const QJsonValue &v : std::as_const(arr)) {
        const QJsonObject o = v.toObject();
        ReleaseInfo r;
        r.tag = o.value(QStringLiteral("tag_name")).toString();
        if (r.tag.isEmpty())
            continue;
        r.version = r.tag.startsWith(QLatin1Char('v')) ? r.tag.mid(1) : r.tag;
        r.name = o.value(QStringLiteral("name")).toString();
        r.body = o.value(QStringLiteral("body")).toString();
        r.htmlUrl = o.value(QStringLiteral("html_url")).toString();
        r.published = QDateTime::fromString(o.value(QStringLiteral("published_at")).toString(), Qt::ISODate);
        r.draft = o.value(QStringLiteral("draft")).toBool();
        r.prerelease = o.value(QStringLiteral("prerelease")).toBool();
        for (const QJsonValue &a : o.value(QStringLiteral("assets")).toArray()) {
            const QJsonObject ao = a.toObject();
            const QString name = ao.value(QStringLiteral("name")).toString();
            r.assetUrls.insert(name, ao.value(QStringLiteral("browser_download_url")).toString());
            r.assetSizes.insert(name, qint64(ao.value(QStringLiteral("size")).toDouble()));
        }
        out << r;
    }
    return out;
}

QList<ReleaseInfo> newerReleases(const QList<ReleaseInfo> &all, const QString &current)
{
    QList<ReleaseInfo> out;
    for (const ReleaseInfo &r : all)
        if (!r.draft && !r.prerelease && compareVersions(r.version, current) > 0)
            out << r;
    std::stable_sort(out.begin(), out.end(), [](const ReleaseInfo &a, const ReleaseInfo &b) {
        return compareVersions(a.version, b.version) > 0;
    });
    return out;
}

QString combinedNotes(const QList<ReleaseInfo> &newer, const QString &lang)
{
    QStringList parts;
    static const QRegularExpression title(QStringLiteral("^#\\s+[^\\n]*\\n?"), QRegularExpression::MultilineOption);
    for (const ReleaseInfo &r : newer) {
        QString notes = notesForLanguage(r.body, lang);
        notes.remove(title); // the release's own "# Title" line; we add our own heading
        const QString head = r.name.isEmpty() ? QStringLiteral("Twitch Multiview %1").arg(r.version) : r.name;
        parts << QStringLiteral("## %1\n\n%2").arg(head, notes.trimmed());
    }
    return parts.join(QStringLiteral("\n\n"));
}

// ---------------------------------------------------------------- manifests
bool isSafeRelativePath(const QString &path)
{
    if (path.isEmpty() || path.contains(QLatin1Char('\\')) || path.contains(QLatin1Char(':'))
        || path.startsWith(QLatin1Char('/')) || path.contains(QChar(0)))
        return false;
    const QStringList segs = path.split(QLatin1Char('/'));
    for (const QString &s : segs)
        if (s.isEmpty() || s == QLatin1String(".") || s == QLatin1String(".."))
            return false;
    if (segs.first().compare(QLatin1String("data"), Qt::CaseInsensitive) == 0
        || segs.first() == QLatin1String(kStagingDir))
        return false;
    if (path.compare(QLatin1String(kInstalledRecord), Qt::CaseInsensitive) == 0
        || path.compare(QLatin1String("portable.txt"), Qt::CaseInsensitive) == 0
        || path.contains(QLatin1String(kOldSuffix)))
        return false;
    return true;
}

static bool isSha256(const QString &s)
{
    static const QRegularExpression re(QStringLiteral("^[0-9a-f]{64}$"));
    return re.match(s).hasMatch();
}

Manifest parseManifest(const QByteArray &json, QString *error)
{
    Manifest m;
    auto fail = [&](const QString &e) { if (error) *error = e; m.valid = false; return m; };
    const QJsonDocument doc = QJsonDocument::fromJson(json);
    if (!doc.isObject())
        return fail(QStringLiteral("manifest is not JSON"));
    const QJsonObject o = doc.object();
    if (o.value(QStringLiteral("format")).toInt() != 1)
        return fail(QStringLiteral("unsupported manifest format"));
    m.version = o.value(QStringLiteral("version")).toString();
    m.variant = o.value(QStringLiteral("variant")).toString();
    m.streamlinkVersion = o.value(QStringLiteral("streamlink")).toString();
    if (m.version.isEmpty() || m.variant.isEmpty())
        return fail(QStringLiteral("manifest without version/variant"));
    QSet<QString> seen;
    for (const QJsonValue &v : o.value(QStringLiteral("files")).toArray()) {
        const QJsonObject f = v.toObject();
        ManifestFile mf;
        mf.path = f.value(QStringLiteral("path")).toString();
        mf.sha256 = f.value(QStringLiteral("sha256")).toString().toLower();
        mf.size = qint64(f.value(QStringLiteral("size")).toDouble(-1));
        mf.url = f.value(QStringLiteral("url")).toString();
        mf.compression = f.value(QStringLiteral("compression")).toString(QStringLiteral("zlib"));
        mf.downloadSize = qint64(f.value(QStringLiteral("download_size")).toDouble(double(mf.size)));
        mf.exec = f.value(QStringLiteral("exec")).toBool();
        const bool appImage = m.variant == QLatin1String("appimage") && mf.path == QLatin1String(kAppImagePath);
        if (!appImage && !isSafeRelativePath(mf.path))
            return fail(QStringLiteral("unsafe path in manifest: %1").arg(mf.path));
        if (!isSha256(mf.sha256) || mf.size < 0 || mf.url.isEmpty()
            || (mf.compression != QLatin1String("zlib") && mf.compression != QLatin1String("none")))
            return fail(QStringLiteral("bad manifest entry: %1").arg(mf.path));
        if (seen.contains(mf.path.toLower()))
            return fail(QStringLiteral("duplicate path in manifest: %1").arg(mf.path));
        seen.insert(mf.path.toLower());
        m.files << mf;
    }
    if (m.files.isEmpty())
        return fail(QStringLiteral("empty manifest"));
    m.valid = true;
    return m;
}

QByteArray installedRecord(const Manifest &m)
{
    QJsonArray files;
    for (const ManifestFile &f : m.files) {
        if (f.path == QLatin1String(kAppImagePath))
            continue;
        QJsonObject o;
        o.insert(QStringLiteral("path"), f.path);
        o.insert(QStringLiteral("sha256"), f.sha256);
        files.append(o);
    }
    QJsonObject root;
    root.insert(QStringLiteral("format"), 1);
    root.insert(QStringLiteral("version"), m.version);
    root.insert(QStringLiteral("variant"), m.variant);
    root.insert(QStringLiteral("files"), files);
    return QJsonDocument(root).toJson(QJsonDocument::Indented);
}

QStringList recordedPaths(const QByteArray &recordJson, QString *variant, QString *version)
{
    QStringList out;
    const QJsonObject o = QJsonDocument::fromJson(recordJson).object();
    if (variant) *variant = o.value(QStringLiteral("variant")).toString();
    if (version) *version = o.value(QStringLiteral("version")).toString();
    for (const QJsonValue &v : o.value(QStringLiteral("files")).toArray()) {
        const QString p = v.toObject().value(QStringLiteral("path")).toString();
        if (!p.isEmpty())
            out << p;
    }
    return out;
}

Plan makePlan(const Manifest &next, const QHash<QString, QString> &localSha, const QStringList &previous)
{
    Plan plan;
    QSet<QString> nextPaths;
    for (const ManifestFile &f : next.files) {
        nextPaths.insert(f.path.toLower());
        PlanItem it;
        it.file = f;
        plan.totalBytes += f.size;
        if (localSha.value(f.path) == f.sha256) {
            it.action = Action::Keep;
        } else {
            it.action = Action::Download;
            plan.downloads++;
            plan.downloadBytes += f.downloadSize > 0 ? f.downloadSize : f.size;
        }
        plan.items << it;
    }
    for (const QString &p : previous) {
        if (nextPaths.contains(p.toLower()))
            continue;
        if (!isSafeRelativePath(p))
            continue; // never remove anything outside the app files
        PlanItem it;
        it.action = Action::Remove;
        it.file.path = p;
        plan.items << it;
        plan.removals++;
    }
    return plan;
}

// ---------------------------------------------------------------- hashing / blobs
QString sha256OfFile(const QString &path)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly))
        return {};
    QCryptographicHash h(QCryptographicHash::Sha256);
    if (!h.addData(&f))
        return {};
    return QString::fromLatin1(h.result().toHex());
}

QByteArray sha256Hex(const QByteArray &data)
{
    return QCryptographicHash::hash(data, QCryptographicHash::Sha256).toHex();
}

QByteArray decompress(const QByteArray &blob, const QString &compression, bool *ok)
{
    *ok = false;
    if (compression == QLatin1String("none")) {
        *ok = true;
        return blob;
    }
    if (blob.size() < 4)
        return {};
    const quint32 expected = qFromBigEndian<quint32>(reinterpret_cast<const uchar *>(blob.constData()));
    const QByteArray out = qUncompress(blob);
    *ok = quint32(out.size()) == expected;
    return out;
}

// ---------------------------------------------------------------- environment
QString detectVariant(const QString &appDir, bool runningAsAppImage)
{
    if (runningAsAppImage)
        return QStringLiteral("appimage");
    QFile f(appDir + QLatin1Char('/') + QLatin1String(kInstalledRecord));
    if (!f.open(QIODevice::ReadOnly))
        return {};
    QString variant;
    recordedPaths(f.readAll(), &variant);
    return variant;
}

static bool isLoopback(const QUrl &u)
{
    const QString h = u.host();
    if (h == QLatin1String("localhost"))
        return true;
    QHostAddress a;
    return a.setAddress(h) && a.isLoopback();
}

QString apiBase()
{
    const QUrl o(qEnvironmentVariable("TMV_UPDATE_URL"));
    if (o.isValid() && !o.host().isEmpty() && isLoopback(o)) {
        QString s = o.toString();
        while (s.endsWith(QLatin1Char('/')))
            s.chop(1);
        return s;
    }
    return QStringLiteral("https://api.github.com");
}

bool testMode()
{
    return apiBase() != QLatin1String("https://api.github.com");
}

bool isAllowedDownloadUrl(const QUrl &url)
{
    if (testMode() && isLoopback(url) && (url.scheme() == QLatin1String("http") || url.scheme() == QLatin1String("https")))
        return true;
    return url.scheme() == QLatin1String("https") && url.host() == QLatin1String("github.com")
        && url.path().startsWith(QStringLiteral("/%1/releases/download/").arg(QLatin1String(kRepo)));
}

// ---------------------------------------------------------------- swap
bool applySwap(const QList<SwapItem> &items, QString *error)
{
    struct Done { QString target, old; bool placed = false; };
    QList<Done> done;
    auto rollback = [&] {
        for (int i = int(done.size()) - 1; i >= 0; --i) {
            const Done &d = done[i];
            if (d.placed)
                QFile::remove(d.target);
            if (!d.old.isEmpty())
                QFile::rename(d.old, d.target);
        }
    };
    for (const SwapItem &it : items) {
        Done d;
        d.target = it.target;
        if (QFileInfo::exists(it.target) || QFileInfo(it.target).isSymLink()) {
            QString old = it.target + QLatin1String(kOldSuffix);
            for (int n = 2; QFileInfo::exists(old) && !QFile::remove(old); ++n)
                old = it.target + QLatin1String(kOldSuffix) + QString::number(n); // an older one is still in use
            if (!QFile::rename(it.target, old)) {
                if (error) *error = QStringLiteral("cannot move %1 aside").arg(QDir::toNativeSeparators(it.target));
                rollback();
                return false;
            }
            d.old = old;
        }
        done << d;
        if (it.staged.isEmpty())
            continue; // removal: the file stays as .tmv-old until cleanup
        QDir().mkpath(QFileInfo(it.target).absolutePath());
        if (!QFile::rename(it.staged, it.target)) {
            if (error) *error = QStringLiteral("cannot put %1 in place").arg(QDir::toNativeSeparators(it.target));
            rollback();
            return false;
        }
        done.last().placed = true;
        QFile::Permissions p = QFile::ReadOwner | QFile::WriteOwner | QFile::ReadGroup | QFile::ReadOther;
        if (it.exec)
            p |= QFile::ExeOwner | QFile::ExeGroup | QFile::ExeOther;
        QFile::setPermissions(it.target, p);
    }
    for (const Done &d : std::as_const(done))
        if (!d.old.isEmpty())
            QFile::remove(d.old); // fails on Windows for files in use: removed at the next start
    return true;
}

int cleanupOldFiles(const QString &dir, bool recursive)
{
    int n = 0;
    QDirIterator it(dir, {QStringLiteral("*") + QLatin1String(kOldSuffix) + QStringLiteral("*"), QStringLiteral(".*.tmv-new")},
                    QDir::Files | QDir::Hidden | QDir::System,
                    recursive ? QDirIterator::Subdirectories : QDirIterator::NoIteratorFlags);
    const QString dataPrefix = QDir(dir).absoluteFilePath(QStringLiteral("data")) + QLatin1Char('/');
    while (it.hasNext()) {
        const QString f = it.next();
        if (f.startsWith(dataPrefix))
            continue; // never touch the user data folder
        if (QFile::remove(f))
            ++n;
    }
    QDir staging(QDir(dir).absoluteFilePath(QLatin1String(kStagingDir)));
    if (recursive && staging.exists())
        staging.removeRecursively();
    return n;
}

} // namespace UpdateCore
