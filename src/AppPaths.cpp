#include "AppPaths.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QSettings>
#include <QStandardPaths>

namespace {
bool g_portable = false;
QString g_dataDir;
}

void AppPaths::init()
{
    const QString appDir = QCoreApplication::applicationDirPath();
    // AppImage mounts are read-only, never treat them as portable.
    const bool insideAppImage = !qEnvironmentVariableIsEmpty("APPIMAGE");
    g_portable = !insideAppImage
        && (QFileInfo::exists(appDir + QStringLiteral("/portable.txt"))
            || QFileInfo(appDir + QStringLiteral("/data")).isDir());

    if (g_portable)
        g_dataDir = appDir + QStringLiteral("/data");
    else
        // ~/.local/share/TwitchMultiview  |  %LOCALAPPDATA%/TwitchMultiview
        g_dataDir = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation)
            + QLatin1Char('/') + QCoreApplication::applicationName();
    QDir().mkpath(g_dataDir);

    // INI everywhere (no Windows registry); in portable mode it lives in data/.
    QSettings::setDefaultFormat(QSettings::IniFormat);
    if (g_portable)
        QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, g_dataDir);
}

bool AppPaths::isPortable() { return g_portable; }

QString AppPaths::dataDir()
{
    QDir().mkpath(g_dataDir);
    return g_dataDir;
}

QString AppPaths::streamlinkDir() { return dataDir() + QStringLiteral("/streamlink"); }
