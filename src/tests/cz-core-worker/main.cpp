#include <CZ/Core/CZCore.h>
#include <CZ/Core/CZWorker.h>
#include <atomic>
#include <chrono>
#include <cstdlib>
#include <iostream>
#include <thread>
#include <vector>

using namespace CZ;
using namespace std::chrono_literals;

#define CHECK(x) do { if (!(x)) { std::cerr << "FAILED " << __LINE__ << ": " #x << std::endl; exit(1); } } while (0)

template<class F> static void Wait(CZCore &core, F done)
{
    const auto end { std::chrono::steady_clock::now() + 10s };

    while (!done())
    {
        CHECK(std::chrono::steady_clock::now() < end);
        core.dispatch(20);
    }
}

int main()
{
    auto core { CZCore::GetOrMake() };
    const auto main { std::this_thread::get_id() };

    // Order, threads, cancel and raise
    for (auto order : { CZWorker::Order::OldestFirst, CZWorker::Order::NewestFirst })
    {
        CZWorker worker { { .order = order } };
        CHECK(!worker.threadRunning());
        std::atomic<bool> go { false }, started { false };
        std::vector<int> ran;
        worker.run([&]() -> CZWorker::Completion {
            CHECK(std::this_thread::get_id() != main);
            started = true;
            while (!go) std::this_thread::sleep_for(1ms);
            return {};
        });
        while (!started) std::this_thread::sleep_for(1ms);

        std::vector<UInt64> ids;
        for (int i = 0; i < 4; i++)
            ids.emplace_back(worker.run([&, i]() -> CZWorker::Completion {
                return [&, i]{ CHECK(std::this_thread::get_id() == main); ran.emplace_back(i); };
            }));

        CHECK(worker.cancel(ids[1]));
        CHECK(!worker.cancel(ids[1]));
        CHECK(worker.raise(ids[0]));
        go = true;
        Wait(*core, [&]{ return ran.size() == 3; });
        CHECK((ran == (order == CZWorker::Order::OldestFirst ? std::vector { 2, 3, 0 } : std::vector { 0, 3, 2 })));
        CHECK(!worker.cancel(ids[0]) && !worker.raise(ids[0]));
    }

    // Ends when idle, starts again
    {
        std::atomic<int> ends { 0 };
        int done { 0 };
        CZWorker worker { { .idleMs = 30, .onThreadEnd = [&]{ ends++; } } };

        for (int i = 1; i <= 3; i++)
        {
            worker.run([&]() -> CZWorker::Completion { return [&]{ done++; }; });
            Wait(*core, [&]{ return done == i; });
            Wait(*core, [&]{ return !worker.threadRunning(); });
            CHECK(ends == i);
        }
    }

    // Jobs racing with the end of the thread: none lost
    {
        std::atomic<int> ends { 0 };
        int done { 0 };
        CZWorker worker { { .idleMs = 1, .onThreadEnd = [&]{ ends++; std::this_thread::sleep_for(300us); } } };

        for (int i = 1; i <= 2000; i++)
        {
            worker.run([&]() -> CZWorker::Completion { return [&]{ done++; }; });
            std::this_thread::sleep_for(std::chrono::microseconds(rand() % 2500));
            core->dispatch(0);
        }

        Wait(*core, [&]{ return done == 2000; });
        std::cout << "Thread ended " << ends << " times in 2000 jobs" << std::endl;
    }

    // Destroyed with pending jobs, and by a completion
    {
        int done { 0 };
        std::atomic<bool> started { false };
        {
            CZWorker worker;
            worker.run([&]() -> CZWorker::Completion { started = true; std::this_thread::sleep_for(30ms); return [&]{ done++; }; });
            worker.run([&]() -> CZWorker::Completion { return [&]{ done++; }; });
            while (!started) std::this_thread::sleep_for(1ms);
        }
        for (int i = 0; i < 5; i++) core->dispatch(5);
        CHECK(done == 0);

        auto worker { std::make_unique<CZWorker>() };
        for (int i = 0; i < 3; i++)
            worker->run([&]() -> CZWorker::Completion { return [&]{ done++; worker.reset(); }; });
        std::this_thread::sleep_for(30ms);
        Wait(*core, [&]{ return done > 0; });
        for (int i = 0; i < 5; i++) core->dispatch(5);
        CHECK(done == 1);
    }

    std::cout << "OK" << std::endl;
    return 0;
}
