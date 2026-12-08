#pragma once
class QProcess;

// Makes sure a streamlink process and everything it spawns dies with the tile / app.
//  * Linux/Unix: child gets its own process group (we kill the whole group) and,
//    on Linux, PR_SET_PDEATHSIG so it dies if the app crashes.
//  * Windows: the child is put into a Job Object with KILL_ON_JOB_CLOSE, so the
//    python.exe started by the streamlink.exe launcher is terminated too.
namespace ProcessGuard {
void prepare(QProcess *p);        // before QProcess::start()
void attach(QProcess *p);         // right after QProcess::start()
void terminateTree(QProcess *p);  // kill the process and its children
}
