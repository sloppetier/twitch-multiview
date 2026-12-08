#include "ProcessGuard.h"

#include <QProcess>
#include <QVariant>

#if defined(Q_OS_WIN)
#  include <windows.h>
#elif defined(Q_OS_UNIX)
#  include <csignal>
#  include <unistd.h>
#  if defined(Q_OS_LINUX)
#    include <sys/prctl.h>
#  endif
#endif

namespace {
constexpr const char *kJobProp = "_tmv_job";
}

void ProcessGuard::prepare(QProcess *p)
{
#if defined(Q_OS_UNIX)
    p->setChildProcessModifier([] {
        ::setpgid(0, 0);
#  if defined(Q_OS_LINUX)
        ::prctl(PR_SET_PDEATHSIG, SIGKILL); // SIGTERM is handled by streamlink/ffmpeg and can hang
#  endif
    });
#else
    Q_UNUSED(p);
#endif
}

void ProcessGuard::attach(QProcess *p)
{
#if defined(Q_OS_WIN)
    const qint64 pid = p->processId();
    if (pid <= 0)
        return;
    HANDLE job = CreateJobObjectW(nullptr, nullptr);
    if (!job)
        return;
    JOBOBJECT_EXTENDED_LIMIT_INFORMATION info = {};
    info.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
    SetInformationJobObject(job, JobObjectExtendedLimitInformation, &info, sizeof(info));
    HANDLE proc = OpenProcess(PROCESS_SET_QUOTA | PROCESS_TERMINATE, FALSE, static_cast<DWORD>(pid));
    if (proc) {
        AssignProcessToJobObject(job, proc);
        CloseHandle(proc);
    }
    p->setProperty(kJobProp, QVariant::fromValue(reinterpret_cast<quintptr>(job)));
    QObject::connect(p, &QObject::destroyed, [job] { CloseHandle(job); });
#else
    Q_UNUSED(p);
#endif
}

void ProcessGuard::terminateTree(QProcess *p)
{
    if (!p || p->state() == QProcess::NotRunning)
        return;
#if defined(Q_OS_WIN)
    const quintptr job = p->property(kJobProp).value<quintptr>();
    if (job)
        TerminateJobObject(reinterpret_cast<HANDLE>(job), 1);
#elif defined(Q_OS_UNIX)
    const qint64 pid = p->processId();
    if (pid > 0)
        ::kill(-static_cast<pid_t>(pid), SIGKILL);
#endif
    p->kill();
}
