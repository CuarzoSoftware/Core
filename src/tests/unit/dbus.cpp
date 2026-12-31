/* Run by Meson in a bus of its own (dbus-run-session). By hand they're skipped, not to use the session's. */

#include "Loop.h"
#include <CZ/Core/CZBus.h>
#include <CZ/Core/CZBusWorker.h>
#include <CZ/Core/CZColorSchemeMonitor.h>
#include <systemd/sd-bus.h>
#include <atomic>
#include <cstdlib>
#include <thread>

using namespace CZ;
using namespace std::chrono_literals;
using Clock = std::chrono::steady_clock;

namespace
{
    class DBus : public LoopTest
    {
    protected:
        void SetUp() override
        {
            if (!getenv("CZ_TESTS_PRIVATE_BUS"))
                GTEST_SKIP() << "Not in a private bus";

            LoopTest::SetUp();
        }
    };

    /// A connection that never answers.
    struct Mute
    {
        Mute() { sd_bus_open_user(&bus); sd_bus_get_unique_name(bus, &name); }
        ~Mute() { sd_bus_flush_close_unref(bus); }
        sd_bus *bus {};
        const char *name {};
    };

    /// The settings portal, in a thread.
    class Portal
    {
    public:
        explicit Portal(UInt32 value) : m_value(value)
        {
            m_thread = std::thread([this]{ loop(); });

            while (!m_ready)
                std::this_thread::sleep_for(1ms);
        }

        ~Portal() { m_quit = true; m_thread.join(); }
        void change(UInt32 value) { m_value = value; m_changed = true; }

    private:
        static int ReadOne(sd_bus_message *m, void *data, sd_bus_error *)
        {
            return sd_bus_reply_method_return(m, "v", "u", UInt32(static_cast<Portal*>(data)->m_value));
        }

        void loop()
        {
            static const sd_bus_vtable vtable[]
            {
                SD_BUS_VTABLE_START(0),
                SD_BUS_METHOD("ReadOne", "ss", "v", ReadOne, SD_BUS_VTABLE_UNPRIVILEGED),
                SD_BUS_VTABLE_END
            };
            static constexpr const char *Path { "/org/freedesktop/portal/desktop" }, *Iface { "org.freedesktop.portal.Settings" };
            sd_bus *bus {};
            sd_bus_open_user(&bus);
            sd_bus_add_object_vtable(bus, nullptr, Path, Iface, vtable, this);
            sd_bus_request_name(bus, "org.freedesktop.portal.Desktop", 0);
            m_ready = true;

            while (!m_quit)
            {
                if (m_changed.exchange(false))
                {
                    sd_bus_emit_signal(bus, Path, Iface, "SettingChanged", "ssv", "org.freedesktop.appearance", "contrast", "u", 1u); // Another one
                    sd_bus_emit_signal(bus, Path, Iface, "SettingChanged", "ssv", "org.freedesktop.appearance", "color-scheme", "u", UInt32(m_value));
                }

                while (sd_bus_process(bus, nullptr) > 0);
                sd_bus_wait(bus, 5000);
            }

            sd_bus_flush_close_unref(bus);
        }

        std::atomic<UInt32> m_value;
        std::atomic<bool> m_ready { false }, m_changed { false }, m_quit { false };
        std::thread m_thread;
    };
}

TEST_F(DBus, SharedWhileInUse)
{
    EXPECT_EQ(CZBus::GetUser(), nullptr);
    auto bus { CZBus::GetOrMakeUser() };
    ASSERT_NE(bus, nullptr);
    EXPECT_EQ(CZBus::GetOrMakeUser(), bus);
    bus.reset();
    EXPECT_EQ(CZBus::GetUser(), nullptr);
    core->dispatch(0);
    EXPECT_NE(CZBus::GetOrMakeUser(), nullptr);
}

TEST_F(DBus, AsyncCallsAnswered)
{
    auto bus { CZBus::GetOrMakeUser() };
    ASSERT_NE(bus, nullptr);
    bool answered { false };
    ASSERT_GE(sd_bus_call_method_async(bus->bus(), nullptr, "org.freedesktop.DBus", "/org/freedesktop/DBus", "org.freedesktop.DBus", "GetId",
        [](sd_bus_message *m, void *data, sd_bus_error *) {
            EXPECT_FALSE(sd_bus_message_is_method_error(m, nullptr));
            *static_cast<bool*>(data) = true;
            return 0;
        }, &answered, ""), 0);
    EXPECT_TRUE(waitFor([&]{ return answered; }));
}

TEST_F(DBus, CallsWithoutAnswerExpire)
{
    auto bus { CZBus::GetOrMakeUser() };
    ASSERT_NE(bus, nullptr);
    core->dispatch(0);
    Mute mute;
    bool expired { false };
    sd_bus_message *call {};
    ASSERT_GE(sd_bus_message_new_method_call(bus->bus(), &call, mute.name, "/", "org.cuarzo.Test", "Ask"), 0);
    const auto start { Clock::now() };
    ASSERT_GE(sd_bus_call_async(bus->bus(), nullptr, call,
        [](sd_bus_message *m, void *data, sd_bus_error *) {
            EXPECT_TRUE(sd_bus_message_is_method_error(m, nullptr));
            *static_cast<bool*>(data) = true;
            return 0;
        }, &expired, 100000), 0);
    sd_bus_message_unref(call);

    // The loop wakes up by itself. The guard is another thread, a timer would wake it up
    std::atomic<bool> done { false };
    std::thread guard { [&]{ for (int i = 0; i < 300 && !done; i++) std::this_thread::sleep_for(10ms); core->unlockLoop(); } };

    while (!expired && Clock::now() - start < 3s)
        core->dispatch(-1);

    const auto elapsed { Clock::now() - start };
    done = true;
    guard.join();
    EXPECT_TRUE(expired);
    EXPECT_GE(elapsed, 95ms);
    EXPECT_LT(elapsed, 2s);
}

TEST_F(DBus, MessagesQueuedByBlockingCalls)
{
    auto bus { CZBus::GetOrMakeUser() };
    ASSERT_NE(bus, nullptr);
    int signals { 0 };
    ASSERT_GE(sd_bus_match_signal(bus->bus(), nullptr, nullptr, "/test", "org.cuarzo.Test", "Ping",
        [](sd_bus_message*, void *data, sd_bus_error*) { ++*static_cast<int*>(data); return 0; }, &signals), 0);
    core->dispatch(0);

    Mute other;
    sd_bus_emit_signal(other.bus, "/test", "org.cuarzo.Test", "Ping", "");
    sd_bus_flush(other.bus);
    // The answer comes after the signal, which gets queued
    sd_bus_call_method(other.bus, "org.freedesktop.DBus", "/org/freedesktop/DBus", "org.freedesktop.DBus", "GetId", nullptr, nullptr, "");
    sd_bus_call_method(bus->bus(), "org.freedesktop.DBus", "/org/freedesktop/DBus", "org.freedesktop.DBus", "GetId", nullptr, nullptr, "");
    EXPECT_EQ(signals, 0);
    core->dispatch(1000);
    EXPECT_EQ(signals, 1);
}

TEST_F(DBus, ColorScheme)
{
    Portal portal { 1 };
    auto monitor { CZColorSchemeMonitor::GetOrMake() };
    ASSERT_NE(monitor, nullptr);
    EXPECT_EQ(CZColorSchemeMonitor::GetOrMake(), monitor);
    EXPECT_TRUE(monitor->known());
    EXPECT_EQ(monitor->colorScheme(), CZColorScheme::Dark);

    CZObject owner;
    std::vector<CZColorScheme> changes;
    monitor->onChanged.subscribe(&owner, [&](CZColorScheme scheme) { changes.push_back(scheme); });
    portal.change(2);
    EXPECT_TRUE(waitFor([&]{ return !changes.empty(); }));
    portal.change(0); // No preference: light too
    spin(50ms);
    portal.change(1);
    EXPECT_TRUE(waitFor([&]{ return changes.size() > 1; }));
    EXPECT_EQ(changes, (std::vector { CZColorScheme::Light, CZColorScheme::Dark }));
}

TEST_F(DBus, ColorSchemeWithoutPortal)
{
    auto monitor { CZColorSchemeMonitor::GetOrMake() };
    ASSERT_NE(monitor, nullptr);
    spin(30ms);
    EXPECT_FALSE(monitor->known());
    EXPECT_EQ(monitor->colorScheme(), CZColorScheme::Light);
}

TEST_F(DBus, WorkerJobs)
{
    const auto main { std::this_thread::get_id() };
    std::vector<int> done;
    CZBusWorker worker { CZBusWorker::User };

    for (int i = 0; i < 3; i++)
        worker.run([&, i](sd_bus *bus) -> std::function<void()>
        {
            const bool ok { bus && std::this_thread::get_id() != main &&
                sd_bus_call_method(bus, "org.freedesktop.DBus", "/org/freedesktop/DBus", "org.freedesktop.DBus", "GetId", nullptr, nullptr, "") >= 0 };
            return [&, i, ok]{ EXPECT_TRUE(ok); EXPECT_EQ(std::this_thread::get_id(), main); done.push_back(i); };
        });

    EXPECT_TRUE(waitFor([&]{ return done.size() == 3; }));
    EXPECT_EQ(done, (std::vector { 0, 1, 2 }));
}

TEST_F(DBus, WorkerCallsExpire)
{
    Mute mute;
    bool done { false };
    const std::string name { mute.name };
    CZBusWorker worker { CZBusWorker::User, 100 };
    worker.run([&](sd_bus *bus) -> std::function<void()>
    {
        const int ret { sd_bus_call_method(bus, name.c_str(), "/", "org.cuarzo.Test", "Ask", nullptr, nullptr, "") };
        return [&, ret]{ done = true; EXPECT_LT(ret, 0); };
    });
    EXPECT_TRUE(waitFor([&]{ return done; }, 3s));
}

TEST_F(DBus, WorkerDestroyedByACompletion)
{
    int done { 0 };
    std::atomic<int> ran { 0 };
    auto worker { std::make_unique<CZBusWorker>(CZBusWorker::User) };

    for (int i = 0; i < 3; i++)
        worker->run([&](sd_bus*) -> std::function<void()> { ran++; return [&]{ done++; worker.reset(); }; });

    while (ran < 3)
        std::this_thread::sleep_for(1ms);

    std::this_thread::sleep_for(20ms); // All of them ready at once
    ASSERT_TRUE(waitFor([&]{ return done > 0; }));
    spin(20ms);
    EXPECT_EQ(done, 1);
}
