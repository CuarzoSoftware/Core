#include <CZ/Core/CZWorker.h>
#include <CZ/Core/CZEventSource.h>
#include <CZ/Core/CZLog.h>
#include <sys/eventfd.h>
#include <pthread.h>
#include <algorithm>
#include <chrono>
#include <cstring>
#include <system_error>

using namespace CZ;

CZWorker::CZWorker(Options options) noexcept : m_options(std::move(options))
{
    const int fd { eventfd(0, EFD_CLOEXEC | EFD_NONBLOCK) };

    if (fd < 0)
    {
        CZLog(CZError, CZLN, "eventfd failed: {}", strerror(errno));
        return;
    }

    m_wake = CZEventSource::Make(fd, EPOLLIN, CZOwn::Own, [this](int fd, UInt32, CZEventSource*) {
        eventfd_t v;
        eventfd_read(fd, &v);
        dispatch();
    });
}

CZWorker::~CZWorker() noexcept
{
    *m_alive = false;
    std::deque<Pending> jobs;
    std::vector<std::thread> threads;

    {
        std::lock_guard lock { m_mutex };
        m_quit = true;
        jobs.swap(m_jobs);
        threads.swap(m_ended);

        if (m_thread.joinable())
            threads.emplace_back(std::move(m_thread));
    }

    m_cv.notify_one();

    for (auto &thread : threads)
        thread.join();
}

UInt64 CZWorker::run(Job job) noexcept
{
    UInt64 id;

    {
        std::lock_guard lock { m_mutex };
        id = ++m_lastId;

        if (m_wake && (m_running || startThreadLocked()))
        {
            m_jobs.push_back({ id, std::move(job) });
            m_cv.notify_one();
            return id;
        }
    }

    // No thread: here
    auto done { job() };

    if (!done)
        return id;

    if (!m_wake)
    {
        done();
        return id;
    }

    {
        std::lock_guard lock { m_mutex };
        m_done.emplace_back(std::move(done));
    }

    eventfd_write(m_wake->fd(), 1);
    return id;
}

bool CZWorker::cancel(UInt64 id) noexcept
{
    Job dropped; // Destroyed after unlocking

    std::lock_guard lock { m_mutex };
    const auto it { std::find_if(m_jobs.begin(), m_jobs.end(), [id](const Pending &p){ return p.id == id; }) };

    if (it == m_jobs.end())
        return false;

    dropped = std::move(it->job);
    m_jobs.erase(it);
    return true;
}

bool CZWorker::raise(UInt64 id) noexcept
{
    std::lock_guard lock { m_mutex };
    const auto it { std::find_if(m_jobs.begin(), m_jobs.end(), [id](const Pending &p){ return p.id == id; }) };

    if (it == m_jobs.end())
        return false;

    std::rotate(it, it + 1, m_jobs.end());
    return true;
}

bool CZWorker::threadRunning() const noexcept
{
    std::lock_guard lock { m_mutex };
    return m_running;
}

bool CZWorker::startThreadLocked() noexcept
{
    // The previous one, if any, just has to return (see loop()): joined later, nothing waits for it here
    if (m_thread.joinable())
        m_ended.emplace_back(std::move(m_thread));

    try
    {
        m_thread = std::thread([this]{ loop(); });
    }
    catch (const std::system_error &e)
    {
        CZLog(CZError, CZLN, "Can't create a thread: {}", e.what());
        m_running = false;
        return false;
    }

    m_running = true;
    return true;
}

void CZWorker::loop() noexcept
{
    pthread_setname_np(pthread_self(), m_options.name.substr(0, 15).c_str());
    std::unique_lock lock { m_mutex };

    while (true)
    {
        const bool any { m_cv.wait_for(lock, std::chrono::milliseconds(m_options.idleMs), [this]{ return m_quit || !m_jobs.empty(); }) };

        if (!any || m_quit)
        {
            if (m_options.onThreadEnd)
            {
                lock.unlock();
                m_options.onThreadEnd();
                lock.lock();
            }

            // Added meanwhile: it goes on
            if (!m_quit && !m_jobs.empty())
                continue;

            // From here the next job starts another thread
            m_running = false;
            return;
        }

        Job job;

        if (m_options.order == Order::NewestFirst)
        {
            job = std::move(m_jobs.back().job);
            m_jobs.pop_back();
        }
        else
        {
            job = std::move(m_jobs.front().job);
            m_jobs.pop_front();
        }

        lock.unlock();
        auto done { job() };
        job = nullptr; // What it holds is freed here
        lock.lock();

        if (done && !m_quit)
        {
            m_done.emplace_back(std::move(done));
            eventfd_write(m_wake->fd(), 1);
        }
        else if (done)
        {
            // Dropped, without the lock
            lock.unlock();
            done = nullptr;
            lock.lock();
        }
    }
}

void CZWorker::dispatch() noexcept
{
    std::vector<Completion> done;
    std::vector<std::thread> ended;

    {
        std::lock_guard lock { m_mutex };
        done.swap(m_done);
        ended.swap(m_ended);
    }

    // They ended: another thread was needed since, and did some job
    for (auto &thread : ended)
        thread.join();

    const auto alive { m_alive };

    for (auto &f : done)
    {
        f();
        f = nullptr;

        // Destroyed by it
        if (!*alive)
            return;
    }
}
