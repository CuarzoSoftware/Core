#include <CZ/Core/CZWorker.h>
#include <CZ/Core/CZEventSource.h>
#include <CZ/Core/CZLog.h>
#include <sys/eventfd.h>
#include <pthread.h>
#include <algorithm>
#include <chrono>
#include <cstring>
#include <condition_variable>
#include <deque>
#include <mutex>
#include <thread>
#include <vector>
#include <system_error>

using namespace CZ;

class CZWorker::Imp
{
public:
    explicit Imp(Options options) noexcept : options(std::move(options)) {}

    struct Pending
    {
        UInt64 id;
        Job job;
    };

    bool startThreadLocked() noexcept;
    void loop() noexcept;
    void dispatch() noexcept;

    Options options;
    std::mutex mutex; // Never held while running a job or a completion
    std::condition_variable cv;
    std::deque<Pending> jobs;
    std::vector<Completion> done;
    std::vector<std::thread> ended; // Returning or returned, to be joined
    std::thread thread;
    bool running { false }; // The thread takes jobs
    bool quit { false };
    UInt64 lastId { 0 };
    std::shared_ptr<CZEventSource> wake; // eventfd: completions ready
    std::shared_ptr<bool> alive { std::make_shared<bool>(true) }; // Main thread only
};

CZWorker::CZWorker() noexcept : CZWorker(Options {}) {}

CZWorker::CZWorker(Options options) noexcept : m_imp(std::make_unique<Imp>(std::move(options)))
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
}

CZWorker::~CZWorker() noexcept
{
    notifyDestruction(); // While its data still exists
    *m_imp->alive = false;
    std::deque<Imp::Pending> jobs;
    std::vector<std::thread> threads;

    {
        std::lock_guard lock { m_imp->mutex };
        m_imp->quit = true;
        jobs.swap(m_imp->jobs);
        threads.swap(m_imp->ended);

        if (m_imp->thread.joinable())
            threads.emplace_back(std::move(m_imp->thread));
    }

    m_imp->cv.notify_one();

    for (auto &thread : threads)
        thread.join();
}

UInt64 CZWorker::run(Job job) noexcept
{
    UInt64 id;

    {
        std::lock_guard lock { m_imp->mutex };
        id = ++m_imp->lastId;

        if (m_imp->wake && (m_imp->running || m_imp->startThreadLocked()))
        {
            m_imp->jobs.push_back({ id, std::move(job) });
            m_imp->cv.notify_one();
            return id;
        }
    }

    // No thread: here
    auto done { job() };

    if (!done)
        return id;

    if (!m_imp->wake)
    {
        done();
        return id;
    }

    {
        std::lock_guard lock { m_imp->mutex };
        m_imp->done.emplace_back(std::move(done));
    }

    eventfd_write(m_imp->wake->fd(), 1);
    return id;
}

bool CZWorker::cancel(UInt64 id) noexcept
{
    Job dropped; // Destroyed after unlocking

    std::lock_guard lock { m_imp->mutex };
    const auto it { std::find_if(m_imp->jobs.begin(), m_imp->jobs.end(), [id](const Imp::Pending &p){ return p.id == id; }) };

    if (it == m_imp->jobs.end())
        return false;

    dropped = std::move(it->job);
    m_imp->jobs.erase(it);
    return true;
}

bool CZWorker::raise(UInt64 id) noexcept
{
    std::lock_guard lock { m_imp->mutex };
    const auto it { std::find_if(m_imp->jobs.begin(), m_imp->jobs.end(), [id](const Imp::Pending &p){ return p.id == id; }) };

    if (it == m_imp->jobs.end())
        return false;

    std::rotate(it, it + 1, m_imp->jobs.end());
    return true;
}

bool CZWorker::threadRunning() const noexcept
{
    std::lock_guard lock { m_imp->mutex };
    return m_imp->running;
}

bool CZWorker::Imp::startThreadLocked() noexcept
{
    // The previous one, if any, just has to return (see loop()): joined later, nothing waits for it here
    if (thread.joinable())
        ended.emplace_back(std::move(thread));

    try
    {
        thread = std::thread([this]{ loop(); });
    }
    catch (const std::system_error &e)
    {
        CZLog(CZError, CZLN, "Can't create a thread: {}", e.what());
        running = false;
        return false;
    }

    running = true;
    return true;
}

void CZWorker::Imp::loop() noexcept
{
    pthread_setname_np(pthread_self(), options.name.substr(0, 15).c_str());
    std::unique_lock lock { mutex };

    while (true)
    {
        const bool any { cv.wait_for(lock, std::chrono::milliseconds(options.idleMs), [this]{ return quit || !jobs.empty(); }) };

        if (!any || quit)
        {
            if (options.onThreadEnd)
            {
                lock.unlock();
                options.onThreadEnd();
                lock.lock();
            }

            // Added meanwhile: it goes on
            if (!quit && !jobs.empty())
                continue;

            // From here the next job starts another thread
            running = false;
            return;
        }

        Job job;

        if (options.order == Order::NewestFirst)
        {
            job = std::move(jobs.back().job);
            jobs.pop_back();
        }
        else
        {
            job = std::move(jobs.front().job);
            jobs.pop_front();
        }

        lock.unlock();
        auto completion { job() };
        job = nullptr; // What it holds is freed here
        lock.lock();

        if (completion && !quit)
        {
            done.emplace_back(std::move(completion));
            eventfd_write(wake->fd(), 1);
        }
        else if (completion)
        {
            // Dropped, without the lock
            lock.unlock();
            completion = nullptr;
            lock.lock();
        }
    }
}

void CZWorker::Imp::dispatch() noexcept
{
    std::vector<Completion> completions;
    std::vector<std::thread> threads;

    {
        std::lock_guard lock { mutex };
        completions.swap(done);
        threads.swap(ended);
    }

    // They ended: another thread was needed since, and did some job
    for (auto &t : threads)
        t.join();

    const auto workerAlive { alive };

    for (auto &f : completions)
    {
        f();
        f = nullptr;

        // Destroyed by it
        if (!*workerAlive)
            return;
    }
}
