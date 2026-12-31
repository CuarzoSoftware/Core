#include <CZ/Core/CZBusWorker.h>
#include <CZ/Core/CZEventSource.h>
#include <CZ/Core/CZLog.h>
#include <CZ/Core/CZWeak.h>
#include <systemd/sd-bus.h>
#include <sys/eventfd.h>
#include <condition_variable>
#include <cstring>
#include <deque>
#include <mutex>
#include <thread>
#include <vector>

using namespace CZ;

class CZBusWorker::Imp
{
public:
    Imp(CZBusWorker &worker, Bus type, UInt32 timeoutMs) noexcept : worker(worker), type(type), timeoutMs(timeoutMs) {}

    void loop() noexcept;
    void dispatch() noexcept;

    CZBusWorker &worker;
    Bus type;
    UInt32 timeoutMs;
    std::mutex mutex;
    std::condition_variable cv;
    std::deque<Job> jobs;
    std::vector<std::function<void()>> done;
    bool quit { false };
    std::shared_ptr<CZEventSource> wake; // eventfd: completions ready
    std::thread thread;
};

CZBusWorker::CZBusWorker(Bus bus, UInt32 timeoutMs) noexcept :
    m_imp(std::make_unique<Imp>(*this, bus, timeoutMs))
{
    const int fd { eventfd(0, EFD_CLOEXEC | EFD_NONBLOCK) };

    if (fd < 0)
    {
        CZLog(CZError, CZLN, "eventfd failed: {}", strerror(errno));
        return;
    }

    m_imp->wake = CZEventSource::Make(fd, EPOLLIN, CZOwn::Own, [this](int fd, UInt32, CZEventSource*) {
        eventfd_t v;
        eventfd_read(fd, &v);
        m_imp->dispatch();
    });

    m_imp->thread = std::thread([this]{ m_imp->loop(); });
}

CZBusWorker::~CZBusWorker() noexcept
{
    notifyDestruction(); // While its data still exists

    {
        std::lock_guard lock { m_imp->mutex };
        m_imp->quit = true;
        m_imp->jobs.clear();
    }

    m_imp->cv.notify_one();

    if (m_imp->thread.joinable())
        m_imp->thread.join();
}

void CZBusWorker::run(Job job) noexcept
{
    if (!m_imp->wake)
    {
        if (auto done { job(nullptr) })
            done();
        return;
    }

    {
        std::lock_guard lock { m_imp->mutex };
        m_imp->jobs.emplace_back(std::move(job));
    }

    m_imp->cv.notify_one();
}

void CZBusWorker::Imp::loop() noexcept
{
    sd_bus *bus {};

    if ((type == System ? sd_bus_open_system(&bus) : sd_bus_open_user(&bus)) < 0)
        bus = nullptr;
    else
        sd_bus_set_method_call_timeout(bus, UInt64(timeoutMs) * 1000);

    while (true)
    {
        Job job;

        {
            std::unique_lock lock { mutex };
            cv.wait(lock, [this]{ return quit || !jobs.empty(); });

            if (quit)
                break;

            job = std::move(jobs.front());
            jobs.pop_front();
        }

        auto completion { job(bus) };

        if (!completion)
            continue;

        {
            std::lock_guard lock { mutex };

            if (quit)
                break;

            done.emplace_back(std::move(completion));
        }

        eventfd_write(wake->fd(), 1);
    }

    sd_bus_flush_close_unref(bus);
}

void CZBusWorker::Imp::dispatch() noexcept
{
    std::vector<std::function<void()>> completions;

    {
        std::lock_guard lock { mutex };
        completions.swap(done);
    }

    const CZWeak<CZBusWorker> ref { &worker };

    for (auto &f : completions)
    {
        f();

        // Destroyed by it
        if (!ref)
            return;
    }
}
