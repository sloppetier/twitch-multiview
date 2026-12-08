#pragma once
#include <QString>

// Minimal zip extraction on top of the bundled single-file miniz library.
// Works the same on Windows and Linux, no external tools needed.
namespace ZipExtractor {
// Extracts every entry of zipPath into destDir. Rejects absolute paths and "..".
// Returns true on success, otherwise fills *error.
bool extractAll(const QString &zipPath, const QString &destDir, QString *error);
}
