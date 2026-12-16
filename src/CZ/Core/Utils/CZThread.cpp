#include <CZ/Core/Utils/CZThread.h>
#include <CZ/Core/CZLog.h>
#include <systemd/sd-bus.h>
#include <sys/resource.h>
#include <algorithm>
#include <cerrno>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <string>
#include <thread>
#include <vector>
#include <unistd.h>

using namespace CZ;

static int NiceLevel() noexcept
{
    const char *env { getenv("CUARZO_NICE") };
    return env && *env ? std::clamp(atoi(env), -20, 0) : -11;
}

// Whether it's already that high (or doesn't exist anymore)
static bool HasPriority(pid_t tid, int nice) noexcept
{
    errno = 0;
    const int current { getpriority(PRIO_PROCESS, id_t(tid)) };
    return errno != 0 || current <= nice;
}

// Mesa's driver threads, named "<program>:gdrv<n>"
static void AddDriverThreads(std::vector<pid_t> &tids)
{
    std::error_code ec;

    for (std::filesystem::directory_iterator it { "/proc/self/task", ec }, end; !ec && it != end; it.increment(ec))
    {
        std::string name;
        std::ifstream(it->path() / "comm") >> name;

        if (name.find(":gdrv") != std::string::npos)
            tids.push_back(pid_t(atoi(it->path().filename().c_str())));
    }
}

static void Request(pid_t tid, int nice)
{
    // One at a time: the driver's threads aren't requested twice
    static std::mutex &mutex { *new std::mutex };
    std::lock_guard lock { mutex };

    std::vector<pid_t> tids { tid };
    AddDriverThreads(tids);
    sd_bus *bus {};

    for (const pid_t t : tids)
    {
        if (HasPriority(t, nice) || setpriority(PRIO_PROCESS, id_t(t), nice) == 0)
            continue;

        if (!bus)
        {
            if (const int r { sd_bus_open_system(&bus) }; r < 0)
            {
                CZLog(CZDebug, CZLN, "No high priority for thread {}: {}", t, strerror(-r));
                return;
            }

            sd_bus_set_method_call_timeout(bus, 5000000);
        }

        sd_bus_error error SD_BUS_ERROR_NULL;

        if (const int r { sd_bus_call_method(bus, "org.freedesktop.RealtimeKit1", "/org/freedesktop/RealtimeKit1",
                "org.freedesktop.RealtimeKit1", "MakeThreadHighPriority", &error, nullptr, "ti", uint64_t(t), int32_t(nice)) }; r < 0)
            CZLog(CZDebug, CZLN, "No high priority for thread {}: {}", t, error.message ? error.message : strerror(-r));

        sd_bus_error_free(&error);
    }

    sd_bus_flush_close_unref(bus);
}

void CZThread::RequestHighPriority() noexcept
{
    const int nice { NiceLevel() };

    if (nice >= 0)
        return;

    try
    {
        std::thread([tid = gettid(), nice]{
            try { Request(tid, nice); } catch (...) {}
        }).detach();
    }
    catch (...) {}
}
