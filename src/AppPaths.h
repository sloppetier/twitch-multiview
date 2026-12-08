#pragma once
#include <QString>

// Where the app keeps its data (settings, managed Streamlink copy).
// Portable mode: if a file named "portable.txt" (or a folder "data") exists next to
// the executable, everything is stored in <exe dir>/data. Otherwise the per-user
// ~/.local/share/TwitchMultiview (Linux) or %LOCALAPPDATA%/TwitchMultiview (Windows).
namespace AppPaths {
void init();                 // call once after QApplication is created
bool isPortable();
QString dataDir();           // created on demand
QString streamlinkDir();     // dataDir()/streamlink
}
