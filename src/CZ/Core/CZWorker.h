#ifndef CZ_CZWORKER_H
#define CZ_CZWORKER_H

#include <CZ/Core/CZObject.h>
#include <condition_variable>
#include <deque>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

/**
 * @brief Runs blocking work (reading files, decoding...) off the main thread.
 *
 * A single background thread runs the jobs one at a time. It's started by the first job and ends
 * after a while without any (see Options::idleMs), until the next one. A job returns what to do next
 * on the main thread (e.g. show what it loaded), run from the CZCore event loop.
 *
 * @code
 * CZWorker worker;
 *
 * worker.run([path]() -> CZWorker::Completion {
 *     auto text { readFile(path) };                    // Worker thread
 *     return [text = std::move(text)]{ show(text); };  // Main thread
 * });
 * @endcode
 *
 * Jobs run on another thread: they must not touch the owner's state (copy what they need), their
 * completions may. Destroying the worker waits for the running job and drops the pending ones and
 * their completions.
 *
 * Its methods must be called from the thread of the CZCore.
 */
class CZ::CZWorker final : public CZObject
{
public:
    /// What to do on the main thread once a job is done (may be empty).
    using Completion = std::function<void()>;

    /// The work (worker thread), returning its completion.
    using Job = std::function<Completion()>;

    /// Which pending job runs next.
    enum class Order
    {
        OldestFirst, ///< In the order they were added
        NewestFirst  ///< The last one added (or raised) first, e.g. what just came into view
    };

    struct Options
    {
        /// The thread ends after this time without jobs.
        UInt32 idleMs { 30000 };

        Order order { Order::OldestFirst };

        /// Name of the thread (e.g. in debuggers), at most 15 characters.
        std::string name { "cz-worker" };

        /// Called on the worker thread right before it ends: frees what the jobs keep in it. If a job
        /// is added meanwhile the thread goes on, so jobs must be able to make it again.
        std::function<void()> onThreadEnd {};
    };

    /// Doesn't start the thread (see run()). A CZCore must exist.
    CZWorker() noexcept : CZWorker(Options {}) {}
    explicit CZWorker(Options options) noexcept;
    ~CZWorker() noexcept;

    /**
     * @brief Adds a job, starting the thread if it isn't running.
     *
     * If threads can't be created the job runs here, its completion still from the event loop.
     *
     * @return Its id, for cancel() and raise().
     */
    UInt64 run(Job job) noexcept;

    /**
     * @brief Drops a job that didn't start yet.
     *
     * @return `false` if it's running or done (its completion will run, or did).
     */
    bool cancel(UInt64 id) noexcept;

    /**
     * @brief Makes a pending job the last one added (with Order::NewestFirst, the next to run).
     *
     * @return `false` if it already started.
     */
    bool raise(UInt64 id) noexcept;

    /// Whether the thread exists (running a job, or waiting for one).
    bool threadRunning() const noexcept;

private:
    struct Pending
    {
        UInt64 id;
        Job job;
    };

    bool startThreadLocked() noexcept;
    void loop() noexcept;
    void dispatch() noexcept;

    Options m_options;
    mutable std::mutex m_mutex; // Never held while running a job or a completion
    std::condition_variable m_cv;
    std::deque<Pending> m_jobs;
    std::vector<Completion> m_done;
    std::vector<std::thread> m_ended; // Returning or returned, to be joined
    std::thread m_thread;
    bool m_running { false }; // The thread takes jobs
    bool m_quit { false };
    UInt64 m_lastId { 0 };
    std::shared_ptr<CZEventSource> m_wake; // eventfd: completions ready
    std::shared_ptr<bool> m_alive { std::make_shared<bool>(true) }; // Main thread only
};

#endif // CZ_CZWORKER_H
