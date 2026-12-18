/*
 * SPDX-FileCopyrightText: 2006-2021 Istituto Italiano di Tecnologia (IIT)
 * SPDX-FileCopyrightText: 2006-2010 RobotCub Consortium
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include <yarp/run/impl/RunProcManager.h>
#include <yarp/run/impl/RunCheckpoints.h>
#include <yarp/run/impl/RunEvents.h>

#include <yarp/os/Network.h>
#include <yarp/os/RpcClient.h>
#include <yarp/os/Semaphore.h>
#include <yarp/os/Time.h>

#include <yarp/os/impl/PlatformSysWait.h>

#include <cstring>

#define WAIT() { RUNLOG("<<<mutex.lock()") mutex.lock(); RUNLOG(">>>mutex.lock()") }
#define POST() { RUNLOG("<<<mutex.unlock()") mutex.unlock(); RUNLOG(">>>mutex.unlock()") }

#if defined(_WIN32)
    #include <process.h>

    #define SIGKILL 9
    static bool KILL(HANDLE handle)
    {
        BOOL bRet=TerminateProcess(handle, 0);

        fprintf(stderr, "brutally terminated by TerminateProcess\n");

        return bRet?true:false;
    }
    static bool TERMINATE(PID pid);
    #define CLOSE(h) CloseHandle(h)
    static VOID CALLBACK processExited(PVOID context, BOOLEAN)
    {
        SetEvent(static_cast<HANDLE>(context));
    }
#else // LINUX
    #include <yarp/os/impl/PlatformSignal.h>
    #include <unistd.h>
    #include <fcntl.h>

    int CLOSE(int h)
    {
        int ret=(close(h)==0);
        return ret;
    }

    int SIGNAL(int pid, int signum)
    {
        int ret=!yarp::os::impl::kill(pid, signum);
        return ret;
    }
#endif // LINUX

#if !defined(_WIN32)
ZombieHunterThread::~ZombieHunterThread()
{
    stop();
    if (pipe_sync[0] >= 0) { close(pipe_sync[0]); }
    if (pipe_sync[1] >= 0) { close(pipe_sync[1]); }
}

bool ZombieHunterThread::threadInit()
{
    if (yarp::run::impl::pipe(pipe_sync) != 0) {
        return false;
    }
    return fcntl(pipe_sync[0], F_SETFD, FD_CLOEXEC) != -1 &&
           fcntl(pipe_sync[1], F_SETFD, FD_CLOEXEC) != -1 &&
           fcntl(pipe_sync[1], F_SETFL, O_NONBLOCK) != -1;
}

void ZombieHunterThread::onStop()
{
    sigchldHandler();
}

void ZombieHunterThread::sigchldHandler()
{
    const int savedErrno = errno;
    const char wake = 0;
    // If the pipe is full, a wakeup is already pending. Never block a signal
    // handler, and preserve the interrupted code's errno.
    const auto ignored = write(pipe_sync[1], &wake, 1);
    YARP_UNUSED(ignored);
    errno = savedErrno;
}

void ZombieHunterThread::run()
{
    char wake[64];
    while (!isStopping()) {
        if (read(pipe_sync[0], wake, sizeof(wake)) <= 0) {
            if (errno == EINTR) { continue; }
            break;
        }
        while (!isStopping()) {
            int status = 0;
            PID pid;
            {
                // A child cannot be reaped until its parent has registered all
                // command/helper PIDs, even if it exits immediately after fork.
                std::lock_guard<std::mutex> lock(yarp::run::impl::processCreationMutex());
                pid = yarp::os::impl::waitpid(-1, &status, WNOHANG);
            }
            if (pid > 0) {
                if (WIFEXITED(status) || WIFSIGNALED(status)) {
                    yarp::run::Run::CleanZombie(pid, status);
                }
            } else if (pid < 0 && errno == EINTR) {
                continue;
            } else {
                break;
            }
        }
    }
}
#endif

YarpRunProcInfo::YarpRunProcInfo(std::string& alias, std::string& on, PID pidCmd, HANDLE handleCmd, bool hold)
{
    mAlias=alias;
    mOn=on;
    mPidCmd=pidCmd;
    mCleanCmd=false;
    mHandleCmd=handleCmd;
    mHold=hold;
}

YarpRunProcInfo::~YarpRunProcInfo()
{
#if defined(_WIN32)
    if (mWaitHandle) {
        UnregisterWaitEx(mWaitHandle, INVALID_HANDLE_VALUE);
    }
    if (mHandleCmd) {
        CloseHandle(mHandleCmd);
    }
#endif
}

yarp::os::Bottle YarpRunProcInfo::exitEvent(const std::string& reason, std::int64_t status) const
{
    using yarp::run::impl::addEventField;
    using yarp::os::Value;
    yarp::os::Bottle event;
    addEventField(event, "event", Value("exited"));
    addEventField(event, "tag", Value(mAlias));
    addEventField(event, "launch_id", Value(mLaunchId));
    addEventField(event, "pid", static_cast<std::int64_t>(mPidCmd));
    addEventField(event, "reason", Value(reason));
    addEventField(event, "status", status);
    return event;
}

bool YarpRunProcInfo::Signal(int signum)
{
#if defined(_WIN32)
    if (signum==SIGKILL)
    {
        if (mHandleCmd)
        {
            bool ret=KILL(mHandleCmd);
            return ret;
        }
    }
    else
    {
        if (mPidCmd)
        {
            bool ret=TERMINATE(mPidCmd);
            return ret;
        }
    }
#else
    if (mPidCmd && !mHold)
    {
        bool ret=SIGNAL(mPidCmd, signum);
        return ret;
    }
#endif

    return true;
}

bool YarpRunProcInfo::IsActive()
{
    if (!mPidCmd)
    {
        return false;
    }
#if defined(_WIN32)
    DWORD status;
    RUNLOG("<<<GetExitCodeProcess(mHandleCmd, &status)")
    bool ret=(::GetExitCodeProcess(mHandleCmd, &status) && status==STILL_ACTIVE);
    RUNLOG(">>>GetExitCodeProcess(mHandleCmd, &status)")
    return ret;
#else
    bool ret=!yarp::os::impl::kill(mPidCmd, 0);
    return ret;
#endif
}

bool YarpRunProcInfo::Clean()
{
#if !defined(_WIN32)
    if (!mCleanCmd && yarp::os::impl::waitpid(mPidCmd, nullptr, WNOHANG) == mPidCmd)
    {
        fprintf(stderr, "CLEANUP cmd %d\n", mPidCmd);
        mCleanCmd=true;
    }

    return mCleanCmd;
#else
    return true;
#endif
}

YarpRunInfoVector::YarpRunInfoVector()
{
#if defined(_WIN32)
    changed = CreateEvent(nullptr, FALSE, FALSE, nullptr);
#endif
    m_nProcesses=0;
    m_pStdioMate = nullptr;
    for (auto & i : m_apList)
    {
        i = nullptr;
    }
}

YarpRunInfoVector::~YarpRunInfoVector()
{
#if defined(_WIN32)
    stopWatching();
#endif
    WAIT()

    for (auto & i : m_apList)
    {
        if (i)
        {
            delete i;
            i = nullptr;
        }
    }

#if defined(_WIN32)
    CloseHandle(changed);
#endif

    POST()
}

bool YarpRunInfoVector::Add(YarpRunProcInfo *process)
{
    WAIT()

    if (m_nProcesses>=MAX_PROCESSES)
    {
        fprintf(stderr, "ERROR: maximum process limit reached\n");
        POST()
        return false;
    }

#if defined(_WIN32)
    if (!RegisterWaitForSingleObject(&process->mWaitHandle, process->mHandleCmd,
                                     processExited, changed, INFINITE, WT_EXECUTEONLYONCE)) {
        POST()
        return false;
    }
#endif
    m_apList[m_nProcesses++]=process;
#if defined(_WIN32)
    if (!watcher.joinable()) {
        stopping = false;
        watcher = std::thread([this] { watchProcesses(); });
    }
    SetEvent(changed);
#endif

    POST()
    return true;
}

void YarpRunInfoVector::setExitSink(ExitSink sink)
{
    std::lock_guard<std::mutex> lock(mutex);
    exitSink = std::move(sink);
}

int YarpRunInfoVector::Signal(std::string& alias, int signum)
{
    std::lock_guard<std::mutex> lock(mutex);
    int count = 0;
    for (int i = 0; i < m_nProcesses; ++i) {
        if (m_apList[i] && m_apList[i]->Match(alias)) {
            m_apList[i]->Signal(signum);
            ++count;
        }
    }
    return count;
}

int YarpRunInfoVector::Killall(int signum)
{
    std::lock_guard<std::mutex> lock(mutex);
    int count = 0;
    for (int i = 0; i < m_nProcesses; ++i) {
        if (m_apList[i] && m_apList[i]->IsActive()) {
            m_apList[i]->Signal(signum);
            ++count;
        }
    }
    return count;
}

#if defined(_WIN32)
void YarpRunInfoVector::stopWatching()
{
    stopping = true;
    SetEvent(changed);
    if (watcher.joinable()) { watcher.join(); }
}

void YarpRunInfoVector::watchProcesses()
{
    while (WaitForSingleObject(changed, INFINITE) == WAIT_OBJECT_0 && !stopping) {
        std::vector<std::pair<YarpRunProcInfo*, yarp::os::Bottle>> exited;
        ExitSink sink;
        {
            std::lock_guard<std::mutex> lock(mutex);
            sink = exitSink;
            for (int i = 0; i < m_nProcesses; ++i) {
                auto* process = m_apList[i];
                if (process && WaitForSingleObject(process->mHandleCmd, 0) == WAIT_OBJECT_0) {
                    DWORD status = 0;
                    const bool known = GetExitCodeProcess(process->mHandleCmd, &status) != 0;
                    exited.emplace_back(process, process->exitEvent(known ? "exit" : "unknown", status));
                    m_apList[i] = nullptr;
                }
            }
            Pack();
        }
        for (auto& entry : exited) {
            if (sink) { sink(std::move(entry.second)); }
            entry.first->Clean();
            delete entry.first;
        }
    }
}

#else

bool YarpRunInfoVector::CleanZombie(int zombie, int status)
{
    bool bFound=false;

    YarpRunProcInfo *pZombie = nullptr;
    yarp::os::Bottle event;
    ExitSink sink;

    WAIT()
    sink = exitSink;

    for (int i=0; i<m_nProcesses; ++i)
    {
        if (m_apList[i] && m_apList[i]->mPidCmd == zombie && sink) {
            const bool signaled = WIFSIGNALED(status);
            event = m_apList[i]->exitEvent(signaled ? "signal" : "exit",
                                          signaled ? WTERMSIG(status) : WEXITSTATUS(status));
            if (signaled) {
                const char* name = yarp::os::impl::signalName(WTERMSIG(status));
                if (*name) {
                    yarp::run::impl::addEventField(event, "signal_name", yarp::os::Value(name));
                }
            }
        }
        if (m_apList[i] && m_apList[i]->Clean(zombie, pZombie))
        {
            bFound=true;
            if (pZombie) {
                m_apList[i] = nullptr;
            }
            break;
        }
    }

    Pack();

    POST()

    if (event.size() && sink) {
        sink(std::move(event));
    }
    if (pZombie)
    {
        pZombie->finalize();
        delete pZombie;
    }

    return bFound;
}
#endif

yarp::os::Bottle YarpRunInfoVector::PS()
{
    WAIT()

    yarp::os::Bottle ps, line, grp;

    for (int i = 0; i < m_nProcesses; ++i) {
        if (m_apList[i]) {
            line.clear();

            grp.clear();
            grp.addString("pid");
            grp.addInt32(m_apList[i]->mPidCmd);
            line.addList() = grp;

            grp.clear();
            grp.addString("tag");
            grp.addString(m_apList[i]->mAlias.c_str());
            line.addList() = grp;

            grp.clear();
            grp.addString("status");
            grp.addString(m_apList[i]->IsActive() ? "running" : "zombie");
            line.addList() = grp;

            grp.clear();
            grp.addString("cmd");
            grp.addString(m_apList[i]->mCmd.c_str());
            line.addList() = grp;

            grp.clear();
            grp.addString("env");
            grp.addString(m_apList[i]->mEnv.c_str());
            line.addList() = grp;

            yarp::run::impl::addEventField(line, "launch_id", yarp::os::Value(m_apList[i]->mLaunchId));
            ps.addList() = line;
        }
    }

    POST()

    return ps;
}

bool YarpRunInfoVector::IsRunning(std::string &alias)
{
    WAIT()

    for (int i=0; i<m_nProcesses; ++i)
    {
        if (m_apList[i] && m_apList[i]->Match(alias))
        {
            if (m_apList[i]->IsActive())
            {
                POST()
                return true;
            }
            else
            {
                POST()
                return false;
            }
        }
    }

    POST()

    return false;
}

void YarpRunInfoVector::Pack()
{
    int tot=0;

    for (int i=0; i<m_nProcesses; ++i)
    {
        if (m_apList[i])
        {
            m_apList[tot++]=m_apList[i];
        }
    }

    for (int i=tot; i<m_nProcesses; ++i)
    {
        m_apList[i]=nullptr;
    }

    m_nProcesses=tot;
}

YarpRunCmdWithStdioInfo::YarpRunCmdWithStdioInfo(std::string& alias,
                                                 std::string& on,
                                                 std::string& stdio,
                                                 PID pidCmd,
                                                 PID pidStdout,
                                                 FDESC readFromPipeCmdToStdout,
                                                 FDESC writeToPipeCmdToStdout,
                                                 HANDLE handleCmd,
                                                 bool hold)
                                                 :
YarpRunProcInfo(alias, on, pidCmd, handleCmd, hold)
{
    mPidStdin=0;
    mPidStdout=pidStdout;
    mStdio=stdio;
    mStdioUUID="";
    mStdioVector = nullptr;

    mReadFromPipeStdinToCmd = 0;
    mWriteToPipeStdinToCmd = 0;
    mReadFromPipeCmdToStdout=readFromPipeCmdToStdout;
    mWriteToPipeCmdToStdout=writeToPipeCmdToStdout;

    mKillingCmd=false;
    mKillingStdio=false;
    mKillingStdin=false;
    mKillingStdout=false;

    mCleanStdin=true;
    mCleanStdout=false;
}

YarpRunCmdWithStdioInfo::YarpRunCmdWithStdioInfo(std::string& alias,
                                                 std::string& on,
                                                 std::string& stdio,
                                                 PID pidCmd,
                                                 std::string& stdioUUID,
                                                 YarpRunInfoVector* stdioVector,
                                                 PID pidStdin,
                                                 PID pidStdout,
                                                 FDESC readFromPipeStdinToCmd,
                                                 FDESC writeToPipeStdinToCmd,
                                                 FDESC readFromPipeCmdToStdout,
                                                 FDESC writeToPipeCmdToStdout,
                                                 HANDLE handleCmd,
                                                 bool hold)
                                                 :
YarpRunProcInfo(alias, on, pidCmd, handleCmd, hold)
{
    mPidStdin=pidStdin;
    mPidStdout=pidStdout;
    mStdio=stdio;
    mStdioUUID=stdioUUID;

    mStdioVector=stdioVector;

    mReadFromPipeStdinToCmd=readFromPipeStdinToCmd;
    mWriteToPipeStdinToCmd=writeToPipeStdinToCmd;
    mReadFromPipeCmdToStdout=readFromPipeCmdToStdout;
    mWriteToPipeCmdToStdout=writeToPipeCmdToStdout;

    mKillingCmd=false;
    mKillingStdio=false;
    mKillingStdin=false;
    mKillingStdout=false;

    mCleanStdin=false;
    mCleanStdout=false;
}

bool YarpRunCmdWithStdioInfo::Clean()
{
#if defined(_WIN32)
    if (mPidCmd)
    {
        mPidCmd=0;

        if (mWriteToPipeStdinToCmd)   CLOSE(mWriteToPipeStdinToCmd);
        if (mReadFromPipeStdinToCmd)  CLOSE(mReadFromPipeStdinToCmd);
        if (mWriteToPipeCmdToStdout)  CLOSE(mWriteToPipeCmdToStdout);
        if (mReadFromPipeCmdToStdout) CLOSE(mReadFromPipeCmdToStdout);

        mWriteToPipeStdinToCmd=0;
        mReadFromPipeStdinToCmd=0;
        mWriteToPipeCmdToStdout=0;
        mReadFromPipeCmdToStdout=0;

        if (mPidStdin)  TERMINATE(mPidStdin);

        if (mPidStdout) TERMINATE(mPidStdout);

        TerminateStdio();
    }

    return false;

#else

    if (!mCleanCmd && yarp::os::impl::waitpid(mPidCmd, nullptr, WNOHANG) == mPidCmd)
    {
        fprintf(stderr, "CLEANUP cmd %d\n", mPidCmd);
        mCleanCmd=true;
    }

    if (!mCleanStdin && yarp::os::impl::waitpid(mPidStdin, nullptr, WNOHANG) == mPidStdin)
    {
        fprintf(stderr, "CLEANUP stdin %d\n", mPidStdin);
        mCleanStdin=true;
    }

    if (!mCleanStdout && yarp::os::impl::waitpid(mPidStdout, nullptr, WNOHANG) == mPidStdout)
    {
        fprintf(stderr, "CLEANUP stdout %d\n", mPidStdout);
        mCleanStdout=true;
    }

    if (!(mCleanCmd || mCleanStdin || mCleanStdout))
    {
        return false;
    }

    if (!mKillingStdio)
    {
        mKillingStdio=true;

        if (mWriteToPipeStdinToCmd) {
            CLOSE(mWriteToPipeStdinToCmd);
        }
        if (mReadFromPipeStdinToCmd) {
            CLOSE(mReadFromPipeStdinToCmd);
        }
        if (mWriteToPipeCmdToStdout) {
            CLOSE(mWriteToPipeCmdToStdout);
        }
        if (mReadFromPipeCmdToStdout) {
            CLOSE(mReadFromPipeCmdToStdout);
        }

        mWriteToPipeStdinToCmd=0;
        mReadFromPipeStdinToCmd=0;
        mWriteToPipeCmdToStdout=0;
        mReadFromPipeCmdToStdout=0;
    }

    if (!mCleanCmd && !mKillingCmd)
    {
        yarp::os::impl::kill(mPidCmd, SIGTERM);
        mKillingCmd=true;
    }

    if (!mCleanStdin && !mKillingStdin)
    {
        yarp::os::impl::kill(mPidStdin, SIGTERM);
        mKillingStdin=true;
    }

    if (!mCleanStdout && !mKillingStdout)
    {
        yarp::os::impl::kill(mPidStdout, SIGTERM);
        mKillingStdout=true;
    }

    if (mCleanCmd && mCleanStdin && mCleanStdout)
    {
        return true;
    }

    return false;
#endif
}

void YarpRunCmdWithStdioInfo::TerminateStdio()
{
    if (!mStdioVector) {
        return;
    }

    if (mOn==mStdio)
    {
        mStdioVector->Signal(mAlias, SIGTERM);
    }
    else
    {
        yarp::os::Bottle msg;
        msg.fromString(std::string("(killstdio ")+mAlias+")");
        yarp::run::Run::sendMsg(msg, mStdio);
    }
}

////////////////////////////////////
////////////////////////////////////
////////////////////////////////////

#if defined(_WIN32)

#define TA_FAILED        0
#define TA_SUCCESS_CLEAN 1
#define TA_SUCCESS_KILL  2

class TerminateParams
{
public:
    TerminateParams(DWORD id)
    {
        nWin=0;
        dwID=id;
    }

    ~TerminateParams(){}

    int nWin;
    DWORD dwID;
};

BOOL CALLBACK TerminateAppEnum(HWND hwnd, LPARAM lParam)
{
    TerminateParams* params=(TerminateParams*)lParam;

    DWORD dwID;
    GetWindowThreadProcessId(hwnd, &dwID) ;

    if (dwID==params->dwID)
    {
        params->nWin++;
        PostMessage(hwnd, WM_CLOSE, 0, 0);
    }

    return TRUE;
}

/*----------------------------------------------------------------
Purpose:
Shut down a 32-Bit Process

Parameters:
dwPID
Process ID of the process to shut down.
----------------------------------------------------------------*/
bool TERMINATE(PID dwPID)
{
    HANDLE hProc;

    // If we can't open the process with PROCESS_TERMINATE rights,
    // then we give up immediately.
    hProc=OpenProcess(SYNCHRONIZE|PROCESS_TERMINATE, FALSE, dwPID);

    if (hProc == nullptr)
    {
        return false;
    }

    // TerminateAppEnum() posts WM_CLOSE to all windows whose PID
    // matches your process's.

    TerminateParams params(dwPID);

    EnumWindows((WNDENUMPROC)TerminateAppEnum, (LPARAM)&params);

    if (params.nWin)
    {
        fprintf(stderr, "%d terminated by WM_CLOSE (sending anyway CTRL_C_EVENT/CTRL_BREAK_EVENT)\n", dwPID);
    }
    else
    {
        //GenerateConsoleCtrlEvent(CTRL_C_EVENT, dwPID);
        //GenerateConsoleCtrlEvent(CTRL_BREAK_EVENT, dwPID);
        fprintf(stderr, "%d terminated by CTRL_C_EVENT/CTRL_BREAK_EVENT\n", dwPID);
    }

    GenerateConsoleCtrlEvent(CTRL_C_EVENT, dwPID);
    GenerateConsoleCtrlEvent(CTRL_BREAK_EVENT, dwPID);

    CloseHandle(hProc);

    return true;
}

#endif
