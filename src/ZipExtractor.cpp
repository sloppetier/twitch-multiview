#include <QCoreApplication>
#include "ZipExtractor.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>

#include "miniz.h"

namespace {
size_t writeToQFile(void *opaque, mz_uint64 /*ofs*/, const void *buf, size_t n)
{
    auto *f = static_cast<QFile *>(opaque);
    return f->write(static_cast<const char *>(buf), static_cast<qint64>(n)) == static_cast<qint64>(n) ? n : 0;
}
}

bool ZipExtractor::extractAll(const QString &zipPath, const QString &destDir, QString *error)
{
    auto fail = [error](const QString &msg) {
        if (error)
            *error = msg;
        return false;
    };

    // Read through QFile so non-ASCII Windows paths work (miniz uses fopen()).
    QFile in(zipPath);
    if (!in.open(QIODevice::ReadOnly))
        return fail(QCoreApplication::translate("ZipExtractor", "Failed to open the archive: %1").arg(in.errorString()));
    const qint64 size = in.size();
    uchar *mapped = in.map(0, size);
    if (!mapped)
        return fail(QCoreApplication::translate("ZipExtractor", "Failed to read the archive"));

    mz_zip_archive zip;
    memset(&zip, 0, sizeof(zip));
    if (!mz_zip_reader_init_mem(&zip, mapped, static_cast<size_t>(size), 0))
        return fail(QCoreApplication::translate("ZipExtractor", "Corrupted zip archive"));

    const QDir root(destDir);
    const QString rootAbs = QDir::cleanPath(root.absolutePath());
    bool ok = true;
    const mz_uint count = mz_zip_reader_get_num_files(&zip);
    for (mz_uint i = 0; i < count && ok; ++i) {
        mz_zip_archive_file_stat st;
        if (!mz_zip_reader_file_stat(&zip, i, &st)) {
            ok = fail(QCoreApplication::translate("ZipExtractor", "Failed to read entry %1").arg(i));
            break;
        }
        const QString name = QString::fromUtf8(st.m_filename).replace(QLatin1Char('\\'), QLatin1Char('/'));
        const QString target = QDir::cleanPath(rootAbs + QLatin1Char('/') + name);
        if (name.startsWith(QLatin1Char('/')) || name.contains(QLatin1String(":"))
            || !target.startsWith(rootAbs + QLatin1Char('/'))) {
            ok = fail(QCoreApplication::translate("ZipExtractor", "Unsafe path in the archive: %1").arg(name));
            break;
        }
        if (mz_zip_reader_is_file_a_directory(&zip, i)) {
            QDir().mkpath(target);
            continue;
        }
        QDir().mkpath(QFileInfo(target).absolutePath());
        QFile out(target);
        if (!out.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
            ok = fail(QCoreApplication::translate("ZipExtractor", "Failed to create %1: %2").arg(target, out.errorString()));
            break;
        }
        if (!mz_zip_reader_extract_to_callback(&zip, i, writeToQFile, &out, 0)) {
            ok = fail(QCoreApplication::translate("ZipExtractor", "Failed to extract %1").arg(name));
            break;
        }
        out.close();
#ifndef Q_OS_WIN
        // Keep unix exec bits if the archive stores them.
        const mz_uint32 unixMode = (st.m_external_attr >> 16) & 0777;
        if (unixMode & 0111)
            QFile::setPermissions(target, out.permissions() | QFile::ExeOwner | QFile::ExeGroup | QFile::ExeOther);
#endif
    }
    mz_zip_reader_end(&zip);
    in.unmap(mapped);
    return ok;
}
