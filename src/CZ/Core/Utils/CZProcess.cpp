#include <CZ/Core/Utils/CZProcess.h>
#include <CZ/Core/Utils/CZStringUtils.h>
#include <CZ/Core/CZSpFd.h>
#include <condition_variable>
#include <deque>
#include <mutex>
#include <thread>
#include <algorithm>
#include <cerrno>
#include <chrono>
#include <csignal>
#include <cstring>
#include <spawn.h>
#include <fcntl.h>
#include <poll.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <sys/resource.h>
#include <unistd.h>

extern char **environ;

using namespace CZ;

namespace
{
    struct Command
    {
        std::vector<std::string> args, env;
    };

    // Never destroyed (the thread may still be waiting when the process exits)
    struct Spawner
    {
        std::mutex mutex;
        std::condition_variable cv;
        std::deque<Command> queue;
    };

    Spawner *s_spawner {};
    std::once_flag s_once;

    // Returns the pid, or -1. With @p output, that's its standard one, and it has no input nor errors
    pid_t Spawn(const std::vector<std::string> &args, const std::vector<std::string> &env, int output = -1) noexcept
    {
        std::vector<char*> argv;
        argv.reserve(args.size() + 1);

        for (const auto &a : args)
            argv.push_back(const_cast<char*>(a.c_str()));

        argv.push_back(nullptr);

        // The caller's environment, but for the variables set here
        std::vector<char*> envp;

        for (char **e = environ; *e; e++)
            if (std::none_of(env.begin(), env.end(), [e](const std::string &v){ return strncmp(*e, v.c_str(), v.find('=') + 1) == 0; }))
                envp.push_back(*e);

        for (const auto &v : env)
            envp.push_back(const_cast<char*>(v.c_str()));

        envp.push_back(nullptr);

        posix_spawnattr_t attr;
        posix_spawnattr_init(&attr);
        posix_spawnattr_setflags(&attr, POSIX_SPAWN_SETSID | POSIX_SPAWN_SETSIGMASK | POSIX_SPAWN_SETSIGDEF);

        sigset_t none, all;
        sigemptyset(&none);
        sigfillset(&all);
        posix_spawnattr_setsigmask(&attr, &none);
        posix_spawnattr_setsigdefault(&attr, &all);

        posix_spawn_file_actions_t actions;
        posix_spawn_file_actions_init(&actions);

        if (output >= 0)
        {
            posix_spawn_file_actions_adddup2(&actions, output, STDOUT_FILENO);
            posix_spawn_file_actions_addopen(&actions, STDIN_FILENO, "/dev/null", O_RDONLY, 0);
            posix_spawn_file_actions_addopen(&actions, STDERR_FILENO, "/dev/null", O_WRONLY, 0);
        }

        posix_spawn_file_actions_addclosefrom_np(&actions, 3);

        pid_t pid;
        const int ret { posix_spawnp(&pid, argv[0], &actions, &attr, argv.data(), envp.data()) };
        posix_spawn_file_actions_destroy(&actions);
        posix_spawnattr_destroy(&attr);
        return ret == 0 ? pid : -1;
    }

    void Run(const Command &command) noexcept
    {
        // Through setsid -f (util-linux): it forks the program and exits right away, so the program is
        // reparented to init and only setsid has to be reaped here.
        std::vector<std::string> viaSetsid { "setsid", "-f" };
        viaSetsid.insert(viaSetsid.end(), command.args.begin(), command.args.end());

        if (const pid_t pid { Spawn(viaSetsid, command.env) }; pid > 0)
        {
            waitpid(pid, nullptr, 0);
            return;
        }

        // No setsid: started directly, reaped by its own thread once it exits
        if (const pid_t pid { Spawn(command.args, command.env) }; pid > 0)
            std::thread([pid]{ waitpid(pid, nullptr, 0); }).detach();
    }

    void Loop() noexcept
    {
        // Apps get the normal priority, even if the process runs with a higher one (e.g. the desktop
        // shell, see cuarzo-session): they inherit this thread's (raising the nice level is allowed)
        if (getpriority(PRIO_PROCESS, 0) < 0)
            setpriority(PRIO_PROCESS, 0, 0);

        while (true)
        {
            Command command;

            {
                std::unique_lock lock { s_spawner->mutex };
                s_spawner->cv.wait(lock, []{ return !s_spawner->queue.empty(); });
                command = std::move(s_spawner->queue.front());
                s_spawner->queue.pop_front();
            }

            Run(command);
        }
    }
}

// Anything else isn't a variable
static void OnlyVariables(std::vector<std::string> &env) noexcept
{
    std::erase_if(env, [](const std::string &v){ return v.find('=') == std::string::npos || v.starts_with('='); });
}

bool CZProcess::SpawnDetached(std::vector<std::string> argv, std::vector<std::string> env) noexcept
{
    if (argv.empty() || argv[0].empty())
        return false;

    OnlyVariables(env);

    std::call_once(s_once, []{
        s_spawner = new Spawner();
        std::thread(Loop).detach();
    });

    {
        std::lock_guard lock { s_spawner->mutex };
        s_spawner->queue.push_back({ std::move(argv), std::move(env) });
    }

    s_spawner->cv.notify_one();
    return true;
}

CZProcess::Result CZProcess::Run(const std::vector<std::string> &argv, const std::vector<std::string> &env, UInt32 timeoutMs) noexcept
{
    using Clock = std::chrono::steady_clock;
    Result result;
    int fds[2];

    if (argv.empty() || argv[0].empty() || pipe2(fds, O_CLOEXEC) != 0)
        return result;

    const auto deadline { Clock::now() + std::chrono::milliseconds(timeoutMs) };
    const auto left { [&]{ return std::max<Int64>(0, std::chrono::ceil<std::chrono::milliseconds>(deadline - Clock::now()).count()); } };

    CZSpFd in { fds[0] }, out { fds[1] };

    // Closed standard descriptors: the pipe took their numbers, which the program's ones replace
    if (out.get() <= STDERR_FILENO)
        out = CZSpFd { fcntl(out.get(), F_DUPFD_CLOEXEC, STDERR_FILENO + 1) };

    if (out.get() < 0)
        return result;

    std::vector<std::string> variables { env };
    OnlyVariables(variables);
    const pid_t pid { Spawn(argv, variables, out.get()) };
    out.close();

    if (pid <= 0)
        return result;

    bool late { false };
    char buffer[4096];

    while (true)
    {
        pollfd p { in.get(), POLLIN, 0 };
        const int ready { poll(&p, 1, timeoutMs ? int(std::min<Int64>(left(), INT32_MAX)) : -1) };

        if (ready < 0 && errno == EINTR)
            continue;

        if (ready == 0)
        {
            late = true;
            break;
        }

        const ssize_t n { ready < 0 ? 0 : read(in.get(), buffer, sizeof(buffer)) };

        if (n > 0)
            result.output.append(buffer, size_t(n));
        else if (n == 0 || errno != EINTR)
            break;
    }

    int status { 0 };
    pid_t waited { 0 };

    // It may close its output and go on
    while (timeoutMs && !late && (waited = waitpid(pid, &status, WNOHANG)) == 0)
    {
        if (left() == 0)
            late = true;
        else
            usleep(1000);
    }

    if (late)
        kill(-pid, SIGKILL); // And what it started: it has its own session

    if (waited == 0)
        do waited = waitpid(pid, &status, 0); while (waited < 0 && errno == EINTR);

    if (!late && waited == pid && WIFEXITED(status))
        result.status = WEXITSTATUS(status);

    return result;
}

std::string CZProcess::Find(const std::string &program) noexcept
{
    const auto runs { [](const std::string &path){
        struct stat st {};
        return stat(path.c_str(), &st) == 0 && S_ISREG(st.st_mode) && access(path.c_str(), X_OK) == 0;
    } };

    if (program.empty())
        return {};

    // As the shell: a path isn't searched
    if (program.find('/') != std::string::npos)
        return runs(program) ? program : std::string();

    const char *path { getenv("PATH") };

    for (const std::string &dir : CZStringUtils::Split(path ? path : "/usr/local/bin:/usr/bin:/bin", ':'))
        if (const std::string file { (dir.empty() ? "." : dir) + "/" + program }; runs(file))
            return file;

    return {};
}
