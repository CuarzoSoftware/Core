#include "Loop.h"
#include <CZ/Core/CZTimer.h>
#include <CZ/Core/CZWeak.h>
#include <vector>

using namespace CZ;
using namespace std::chrono_literals;
using Clock = std::chrono::steady_clock;

namespace { using Timers = LoopTest; }

TEST_F(Timers, FireOnceInOrderAndNeverEarly)
{
    std::vector<int> order;
    const auto start { Clock::now() };
    CZTimer a { [&](CZTimer *t) { order.push_back(60); EXPECT_FALSE(t->running()); EXPECT_GE(Clock::now() - start, 60ms); } };
    CZTimer b { [&](CZTimer*) { order.push_back(20); EXPECT_GE(Clock::now() - start, 20ms); } };
    CZTimer c { [&](CZTimer*) { order.push_back(0); } };
    a.start(60);
    b.start(20);
    c.start(0);
    EXPECT_TRUE(order.empty()); // Not even with 0
    EXPECT_TRUE(a.running());
    EXPECT_EQ(a.timeoutMs(), 60u);
    EXPECT_TRUE(waitFor([&]{ return order.size() == 3; }));
    spin(30ms);
    EXPECT_EQ(order, (std::vector { 0, 20, 60 }));
}

TEST_F(Timers, WakeUpTheLoop)
{
    bool fired { false };
    CZTimer timer { [&](CZTimer*) { fired = true; } };
    timer.start(20);

    while (!fired)
        core->dispatch(-1);
}

TEST_F(Timers, RestartAndStop)
{
    int calls { 0 };
    CZTimer timer { [&](CZTimer*) { calls++; } };
    timer.start(10);
    timer.start(1000);
    spin(40ms);
    EXPECT_EQ(calls, 0);
    timer.start(10);
    timer.stop();
    EXPECT_FALSE(timer.running());
    spin(40ms);
    EXPECT_EQ(calls, 0);

    timer.start(1000);
    timer.stop(true);
    EXPECT_EQ(calls, 1);
    timer.stop(true); // Not running
    EXPECT_EQ(calls, 1);
}

TEST_F(Timers, RestartedByTheirCallback)
{
    int calls { 0 };
    CZTimer timer { [&](CZTimer *t) { if (++calls < 5) t->start(1); } };
    timer.start(1);
    EXPECT_TRUE(waitFor([&]{ return calls == 5; }));
    spin(20ms);
    EXPECT_EQ(calls, 5);
}

TEST_F(Timers, WithoutCallbackDoNotStart)
{
    CZTimer timer;
    timer.start(0);
    EXPECT_FALSE(timer.running());

    // Removed while running
    timer.setCallback([](CZTimer*) { FAIL(); });
    timer.start(0);
    timer.setCallback(nullptr);
    spin(20ms);
    EXPECT_FALSE(timer.running());
}

TEST_F(Timers, DestroyedByAnotherCallback)
{
    int calls { 0 };
    std::vector<std::unique_ptr<CZTimer>> timers;

    for (int i = 0; i < 5; i++)
        timers.emplace_back(std::make_unique<CZTimer>([&, i](CZTimer*)
        {
            calls++;

            for (int j = 0; j < 5; j++)
                if (j != i)
                    timers[j].reset();
        }));

    for (auto &timer : timers)
        timer->start(5);

    spin(40ms);
    EXPECT_EQ(calls, 1);
}

TEST_F(Timers, OneShotsAreDestroyed)
{
    CZWeak<CZTimer> ref;
    int calls { 0 };
    CZTimer::OneShot(1, [&](CZTimer *t) { calls++; ref = t; });
    EXPECT_TRUE(waitFor([&]{ return calls == 1; }));
    EXPECT_FALSE(ref);

    // Unless restarted
    CZTimer::OneShot(1, [&](CZTimer *t) { ref = t; if (++calls == 2) t->start(1); });
    EXPECT_TRUE(waitFor([&]{ return calls == 2; }));
    EXPECT_TRUE(ref);
    EXPECT_TRUE(waitFor([&]{ return calls == 3; }));
    EXPECT_FALSE(ref);

    CZTimer::OneShot(1, nullptr);
    core->dispatch(0);
}

// What the callback captures must be released too
TEST_F(Timers, OneShotsThatMakeTimersAreDestroyed)
{
    auto captured { std::make_shared<int>(0) };
    CZWeak<CZTimer> ref;
    CZTimer::OneShot(1, [&ref, captured](CZTimer *t) { ref = t; CZTimer other; (*captured)++; });
    EXPECT_TRUE(waitFor([&]{ return *captured == 1; }));
    spin(20ms);
    EXPECT_FALSE(ref);
    EXPECT_EQ(captured.use_count(), 1);
}

TEST(TimersWithoutCore, OutliveIt)
{
    auto captured { std::make_shared<int>(0) };
    auto core { CZCore::GetOrMake() };
    CZTimer timer { [](CZTimer*) {} };
    timer.start(1000);
    CZTimer::OneShot(1000, [captured](CZTimer*) {});
    core.reset();
    EXPECT_EQ(captured.use_count(), 1); // One-shots go with it
    timer.stop();
    timer.start(1);
}
