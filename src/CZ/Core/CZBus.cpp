#include <CZ/Core/CZEventSource.h>
#include <CZ/Core/CZBus.h>
#include <CZ/Core/CZLog.h>
#include <systemd/sd-bus.h>
#include <algorithm>
#include <climits>
#include <cstring>
#include <ctime>

using namespace CZ;

static std::weak_ptr<CZBus> s_system;
static std::weak_ptr<CZBus> s_user;

std::shared_ptr<CZBus> CZBus::GetOrMakeSystem() noexcept
{
    if (auto bus = s_system.lock())
        return bus;

    sd_bus *bus {};
    int r;

    r = sd_bus_open_system(&bus);

    if (r < 0)
    {
        CZLog(CZError, CZLN, "Failed to connect to system bus: {}", strerror(-r));
        return {};
    }

    auto eventSource { CZEventSource::Make(
        sd_bus_get_fd(bus),
        sd_bus_get_events(bus),
        CZOwn::Borrow,
        [bus](auto, auto, CZEventSource *source){
            int r;

            while ((r = sd_bus_process(bus, NULL)) > 0);

            if (r < 0)
                CZLog(CZError, CZLN, "sd_bus_process failed: {}", strerror(-r));

            source->setEvents(sd_bus_get_events(bus));
        })
    };

    if (!eventSource)
    {
        sd_bus_unref(bus);
        return {};
    }

    auto instance { std::shared_ptr<CZBus>(new CZBus(bus, Type::System, eventSource)) };
    s_system = instance;
    return instance;
}

std::shared_ptr<CZBus> CZBus::GetSystem() noexcept
{
    return s_system.lock();
}

std::shared_ptr<CZBus> CZBus::GetOrMakeUser() noexcept
{
    if (auto bus = s_user.lock())
        return bus;

    sd_bus *bus {};
    int r;

    r = sd_bus_open_user(&bus);

    if (r < 0)
    {
        CZLog(CZError, CZLN, "Failed to connect to user bus: {}", strerror(-r));
        return {};
    }

    auto eventSource { CZEventSource::Make(
        sd_bus_get_fd(bus),
        sd_bus_get_events(bus),
        CZOwn::Borrow,
        [bus](auto, auto, CZEventSource *source){
            int r;

            while ((r = sd_bus_process(bus, NULL)) > 0);

            if (r < 0)
                CZLog(CZError, CZLN, "sd_bus_process failed: {}", strerror(-r));

            source->setEvents(sd_bus_get_events(bus));
        })
    };

    if (!eventSource)
    {
        sd_bus_unref(bus);
        return {};
    }

    auto instance { std::shared_ptr<CZBus>(new CZBus(bus, Type::User, eventSource)) };
    s_user = instance;
    return instance;
}

CZBus::CZBus(sd_bus *bus, Type type, std::shared_ptr<CZEventSource> eventSource) noexcept :
    m_bus(bus), m_type(type), m_eventSource(eventSource) {}

std::shared_ptr<CZBus> CZBus::GetUser() noexcept
{
    return s_user.lock();
}

// The clock of sd_bus_get_timeout()
static UInt64 MonotonicUsec() noexcept
{
    timespec ts {};
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return UInt64(ts.tv_sec) * 1000000 + UInt64(ts.tv_nsec) / 1000;
}

int CZBus::timeoutMS() const noexcept
{
    UInt64 timeout { UINT64_MAX };

    // Fails after a disconnection
    if (sd_bus_get_timeout(m_bus, &timeout) < 0)
        return -1;

    if (timeout == UINT64_MAX)
        return -1;

    // An absolute time, except 0 (messages are waiting in the read queue)
    const UInt64 now { MonotonicUsec() };

    if (timeout <= now)
        return 0;

    return int(std::min<UInt64>((timeout - now + 999) / 1000, INT_MAX));
}

CZBus::~CZBus() noexcept
{
    sd_bus_unref(m_bus);
}

void CZBus::processQueued() noexcept
{
    // Due: messages are waiting in the read queue (zero), or a call got no reply in time
    UInt64 usec { UINT64_MAX };

    if (sd_bus_get_timeout(m_bus, &usec) < 0 || usec > MonotonicUsec())
        return;

    int r;

    while ((r = sd_bus_process(m_bus, NULL)) > 0);

    if (r < 0)
        CZLog(CZError, CZLN, "sd_bus_process failed: {}", strerror(-r));

    if (m_eventSource)
        m_eventSource->setEvents(sd_bus_get_events(m_bus));
}

std::shared_ptr<CZEventSource> CZBus::eventSource() const noexcept
{
    return m_eventSource;
}

sd_bus *CZBus::bus() const noexcept
{
    return m_bus;
}
