#include "Loop.h"
#include <CZ/Core/CZWorker.h>
#include <atomic>
#include <cstdlib>
#include <thread>
#include <vector>

using namespace CZ;
using namespace std::chrono_literals;

namespace
{
    using Worker = LoopTest;
    class WorkerOrder : public LoopTest, public testing::WithParamInterface<CZWorker::Order> {};
}

static void SleepUntil(const std::atomic<bool> &flag)
{
    while (!flag)
        std::this_thread::sleep_for(1ms);
}

TEST_P(WorkerOrder, ThreadsCancelAndRaise)
{
    const auto main { std::this_thread::get_id() };
    std::atomic<bool> go { false }, started { false }, inWorker { false };
    std::vector<int> ran;
    CZWorker worker { { .order = GetParam() } };
    EXPECT_FALSE(worker.threadRunning());

    worker.run([&]() -> CZWorker::Completion
    {
        inWorker = std::this_thread::get_id() != main;
        started = true;
        SleepUntil(go);
        return {};
    });
    SleepUntil(started);
    EXPECT_TRUE(inWorker);
    EXPECT_TRUE(worker.threadRunning());

    std::vector<UInt64> ids;

    for (int i = 0; i < 4; i++)
        ids.emplace_back(worker.run([&, i]() -> CZWorker::Completion
        {
            return [&, i]{ EXPECT_EQ(std::this_thread::get_id(), main); ran.emplace_back(i); };
        }));

    EXPECT_TRUE(worker.cancel(ids[1]));
    EXPECT_FALSE(worker.cancel(ids[1]));
    EXPECT_TRUE(worker.raise(ids[0]));
    go = true;
    ASSERT_TRUE(waitFor([&]{ return ran.size() == 3; }));
    EXPECT_EQ(ran, (GetParam() == CZWorker::Order::OldestFirst ? std::vector { 2, 3, 0 } : std::vector { 0, 3, 2 }));
    EXPECT_FALSE(worker.cancel(ids[0]));
    EXPECT_FALSE(worker.raise(ids[0]));
}

INSTANTIATE_TEST_SUITE_P(Orders, WorkerOrder, testing::Values(CZWorker::Order::OldestFirst, CZWorker::Order::NewestFirst));

TEST_F(Worker, EndsWhenIdleAndStartsAgain)
{
    std::atomic<int> ends { 0 };
    int done { 0 };
    CZWorker worker { { .idleMs = 30, .onThreadEnd = [&]{ ends++; } } };

    for (int i = 1; i <= 3; i++)
    {
        worker.run([&]() -> CZWorker::Completion { return [&]{ done++; }; });
        ASSERT_TRUE(waitFor([&]{ return done == i; }));
        ASSERT_TRUE(waitFor([&]{ return !worker.threadRunning(); }));
        EXPECT_EQ(ends, i);
    }
}

// None is lost
TEST_F(Worker, JobsRacingWithTheEndOfTheThread)
{
    static constexpr int Jobs { 1000 };
    int done { 0 };
    CZWorker worker { { .idleMs = 1, .onThreadEnd = []{ std::this_thread::sleep_for(300us); } } };

    for (int i = 0; i < Jobs; i++)
    {
        worker.run([&]() -> CZWorker::Completion { return [&]{ done++; }; });
        std::this_thread::sleep_for(std::chrono::microseconds(rand() % 2500));
        core->dispatch(0);
    }

    EXPECT_TRUE(waitFor([&]{ return done == Jobs; }));
}

TEST_F(Worker, DestroyedWithPendingJobs)
{
    int done { 0 };
    std::atomic<bool> started { false };
    {
        CZWorker worker;
        worker.run([&]() -> CZWorker::Completion { started = true; std::this_thread::sleep_for(30ms); return [&]{ done++; }; });
        worker.run([&]() -> CZWorker::Completion { return [&]{ done++; }; });
        SleepUntil(started);
    }
    spin(20ms);
    EXPECT_EQ(done, 0);
}

TEST_F(Worker, DestroyedByACompletion)
{
    int done { 0 };
    std::atomic<int> ran { 0 };
    auto worker { std::make_unique<CZWorker>() };

    for (int i = 0; i < 3; i++)
        worker->run([&]() -> CZWorker::Completion { ran++; return [&]{ done++; worker.reset(); }; });

    while (ran < 3)
        std::this_thread::sleep_for(1ms);

    std::this_thread::sleep_for(20ms); // All of them ready at once
    ASSERT_TRUE(waitFor([&]{ return done > 0; }));
    spin(20ms);
    EXPECT_EQ(done, 1);
}

TEST(WorkerWithoutCore, RunsTheJobsInPlace)
{
    int done { 0 };
    CZWorker worker;
    worker.run([&]() -> CZWorker::Completion { return [&]{ done++; }; });
    EXPECT_EQ(done, 1);
}
