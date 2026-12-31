#include "Loop.h"
#include <CZ/Core/CZBooleanEventSource.h>
#include <CZ/Core/CZEventSource.h>
#include <atomic>
#include <fcntl.h>
#include <sys/eventfd.h>
#include <thread>
#include <unistd.h>

using namespace CZ;
using namespace std::chrono_literals;
using Clock = std::chrono::steady_clock;

namespace { using Loop = LoopTest; }

static bool IsOpen(int fd) { return fcntl(fd, F_GETFD) != -1; }

TEST(Core, SharedWhileInUse)
{
    EXPECT_EQ(CZCore::Get(), nullptr);
    auto a { CZCore::GetOrMake() };
    EXPECT_EQ(CZCore::GetOrMake(), a);
    EXPECT_EQ(CZCore::Get(), a);
    a.reset();
    EXPECT_EQ(CZCore::Get(), nullptr);
    EXPECT_NE(CZCore::GetOrMake(), nullptr); // And again
}

TEST(Core, SourcesNeedIt)
{
    const int fd { eventfd(0, EFD_CLOEXEC) };
    EXPECT_EQ(CZEventSource::Make(fd, EPOLLIN, CZOwn::Own, [](int, UInt32, CZEventSource*) {}), nullptr);
    EXPECT_FALSE(IsOpen(fd));
    EXPECT_EQ(CZBooleanEventSource::Make(true, [](auto) {}), nullptr);
}

TEST(Core, SourcesOutliveIt)
{
    auto core { CZCore::GetOrMake() };
    const int fd { eventfd(0, EFD_CLOEXEC) };
    auto source { CZEventSource::Make(fd, EPOLLIN, CZOwn::Own, [](int, UInt32, CZEventSource*) {}) };
    core->dispatch(0);
    core.reset();
    source->setEvents(EPOLLIN | EPOLLOUT);
    EXPECT_TRUE(IsOpen(fd));
    source.reset();
    EXPECT_FALSE(IsOpen(fd));
}

TEST_F(Loop, SourceCallback)
{
    const int fd { eventfd(0, EFD_CLOEXEC | EFD_NONBLOCK) };
    int calls { 0 };
    auto source { CZEventSource::Make(fd, EPOLLIN, CZOwn::Own, [&](int f, UInt32 events, CZEventSource *s)
    {
        calls++;
        EXPECT_EQ(f, fd);
        EXPECT_EQ(s->fd(), fd);
        EXPECT_TRUE(events & EPOLLIN);
        eventfd_t v;
        eventfd_read(f, &v);
    }) };
    ASSERT_NE(source, nullptr);
    core->dispatch(0);
    EXPECT_EQ(calls, 0);
    eventfd_write(fd, 1);
    core->dispatch(-1);
    core->dispatch(0);
    EXPECT_EQ(calls, 1);

    // Paused and resumed
    source->setEvents(EPOLLERR);
    eventfd_write(fd, 1);
    core->dispatch(0);
    EXPECT_EQ(calls, 1);
    source->setEvents(EPOLLIN);
    core->dispatch(0);
    EXPECT_EQ(calls, 2);
}

TEST_F(Loop, InvalidSources)
{
    const auto callback { [](int, UInt32, CZEventSource*) {} };
    EXPECT_EQ(CZEventSource::Make(-1, EPOLLIN, CZOwn::Own, callback), nullptr);

    int fd { eventfd(0, EFD_CLOEXEC) };
    EXPECT_EQ(CZEventSource::Make(fd, 0, CZOwn::Own, callback), nullptr);
    EXPECT_FALSE(IsOpen(fd));

    fd = eventfd(0, EFD_CLOEXEC);
    EXPECT_EQ(CZEventSource::Make(fd, EPOLLIN, CZOwn::Borrow, nullptr), nullptr);
    EXPECT_TRUE(IsOpen(fd));
    close(fd);
}

TEST_F(Loop, RefusedByEpollClosedOnce)
{
    // Files can't be polled
    char name[] { "/tmp/cz-core-test-XXXXXX" };
    const int fd { mkstemp(name) };
    ASSERT_GE(fd, 0);
    unlink(name);
    EXPECT_EQ(CZEventSource::Make(fd, EPOLLIN, CZOwn::Own, [](int, UInt32, CZEventSource*) {}), nullptr);
    EXPECT_FALSE(IsOpen(fd));
}

TEST_F(Loop, DestroyedSourcesAreNotCalled)
{
    std::shared_ptr<CZEventSource> a, b;
    int calls { 0 };

    // Both ready in the same iteration: the first one called destroys the other
    a = CZEventSource::Make(eventfd(1, EFD_CLOEXEC), EPOLLIN, CZOwn::Own, [&](int, UInt32, CZEventSource*) { calls++; b.reset(); });
    b = CZEventSource::Make(eventfd(1, EFD_CLOEXEC), EPOLLIN, CZOwn::Own, [&](int, UInt32, CZEventSource*) { calls++; a.reset(); });
    core->dispatch(0);
    EXPECT_EQ(calls, 1);
    a.reset();
    b.reset();
    core->dispatch(0);
    EXPECT_EQ(calls, 1);
}

TEST_F(Loop, ReusedFdNumberStaysRegistered)
{
    const int fd { eventfd(0, EFD_CLOEXEC) };
    auto old { CZEventSource::Make(fd, EPOLLIN, CZOwn::Borrow, [](int, UInt32, CZEventSource*) {}) };
    core->dispatch(0);
    old.reset();
    close(fd);

    const int fresh { eventfd(1, EFD_CLOEXEC) };
    ASSERT_EQ(fresh, fd);
    int calls { 0 };
    auto source { CZEventSource::Make(fresh, EPOLLIN, CZOwn::Own, [&](int, UInt32, CZEventSource*) { calls++; }) };
    core->dispatch(0);
    core->dispatch(0);
    EXPECT_EQ(calls, 2);
}

TEST_F(Loop, BooleanSource)
{
    int calls { 0 };
    bool again { true };
    auto source { CZBooleanEventSource::Make(true, [&](CZBooleanEventSource *s)
    {
        calls++;
        EXPECT_FALSE(s->state());

        if (std::exchange(again, false))
            s->setState(true);
    }) };
    core->dispatch(0);
    EXPECT_EQ(calls, 1);
    core->dispatch(0);
    core->dispatch(0);
    EXPECT_EQ(calls, 2);

    source->setState(true);
    source->setState(true);
    source->setState(false);
    core->dispatch(0);
    EXPECT_EQ(calls, 2);
}

TEST_F(Loop, Timeout)
{
    core->dispatch(0);
    const auto start { Clock::now() };
    core->dispatch(40);
    EXPECT_GE(Clock::now() - start, 35ms);
}

TEST_F(Loop, UnlockedFromAnotherThread)
{
    std::thread thread { [this]{ std::this_thread::sleep_for(30ms); core->unlockLoop(); } };
    EXPECT_GT(core->dispatch(5000), 0);
    thread.join();
}

// The loop is locked and unlocked at the same time: it must never stop waking up
TEST_F(Loop, UnlockedWhileWakingUp)
{
    std::atomic<bool> quit { false };
    std::vector<std::thread> threads;

    for (int i = 0; i < 4; i++)
        threads.emplace_back([&]{ while (!quit) core->unlockLoop(); });

    const auto end { Clock::now() + 1s };
    bool stuck { false };

    while (!stuck && Clock::now() < end)
        stuck = core->dispatch(1000) <= 0;

    quit = true;

    for (auto &thread : threads)
        thread.join();

    EXPECT_FALSE(stuck);
    core->dispatch(0);
    core->unlockLoop();
    EXPECT_GT(core->dispatch(1000), 0);
}
