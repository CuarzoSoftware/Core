#include <CZ/Core/CZLog.h>
#include <CZ/Core/CZCore.h>
#include <CZ/Core/CZTimer.h>
#include <CZ/Core/CZAnimation.h>
#include <CZ/Core/CZLockGuard.h>
#include <CZ/Core/CZKeymap.h>
#include <CZ/Core/CZBus.h>
#include <CZ/Core/Events/CZEvent.h>
#include <sys/timerfd.h>
#include <unistd.h>

using namespace CZ;

static std::weak_ptr<CZCore> s_core;

std::shared_ptr<CZ::CZCore> CZCore::GetOrMake() noexcept
{
    auto core { s_core.lock() };

    if (core)
        return core;

    s_core = core = std::shared_ptr<CZCore>(new CZCore());

    if (!core->init())
        return {};

    return core;
}

std::shared_ptr<CZCore> CZCore::Get() noexcept
{
    return s_core.lock();
}

void CZCore::unlockLoop() noexcept
{
    m_loopUnlocker->setState(true);
}

int CZCore::dispatch(int msTimeout) noexcept
{
    updateEventSources();

    if (msTimeout <= -1)
        msTimeout = -1;
    else if (msTimeout > 0)
    {
        if (auto bus = CZBus::GetUser())
        {
            auto timeout { bus->timeoutMS() };
            if (timeout != -1)
                msTimeout = std::min(timeout, msTimeout);
        }

        if (auto bus = CZBus::GetSystem())
        {
            auto timeout { bus->timeoutMS() };
            if (timeout != -1)
                msTimeout = std::min(timeout, msTimeout);
        }
    }

    const auto ret { epoll_wait(m_epollFd, m_epollEvents.data(), m_epollEvents.size(), msTimeout) };

    if (ret == -1)
        return ret;

    CZEventSource *source;

    for (int i = 0; i < ret; i++)
    {
        source = static_cast<CZEventSource*>(m_epollEvents[i].data.ptr);

        if (!source->m_callback || source->m_self.use_count() == 1)
            continue;

        source->m_callback(source->fd(), m_epollEvents[i].events, source);
    }

    CZSafeEventQueue tmp { std::move(m_eventQueue) };
    tmp.dispatch();

    // Messages a blocking D-Bus call left queued (nothing would wake us up for them).
    if (auto bus = CZBus::GetUser())
        bus->processQueued();

    if (auto bus = CZBus::GetSystem())
        bus->processQueued();

    return ret;
}

bool CZCore::sendEvent(const CZEvent &event, CZObject &object) noexcept
{
    event.accept();

    if (event.type() == CZEvent::Type::Destroy)
    {
        delete &object;
        return true;
    }

    for (CZObject *filter : object.m_installedEventFilters)
        if (filter->eventFilter(event, object))
            return true;

    return object.event(event);
}

void CZCore::postEvent(std::shared_ptr<CZEvent> event, CZObject &object) noexcept
{
    if (!event) return;
    unlockLoop();
    m_eventQueue.addEvent(event, object);
}

void CZCore::dispatchPostedEvents() noexcept
{
    // Bounded: handlers that always post again go on in the next iteration
    for (int round = 0; round < 8 && !m_eventQueue.empty(); round++)
    {
        CZSafeEventQueue tmp { std::move(m_eventQueue) };
        tmp.dispatch();
    }
}

CZCore::CZCore() noexcept
{
    CZLog(CZInfo, CZLN, "CZCore created");

    m_epollFd = epoll_create1(EPOLL_CLOEXEC);
}

CZCore::~CZCore() noexcept
{
    std::vector<CZTimer*> oneshotTimers;
    oneshotTimers.reserve(m_timers.size());

    for (size_t i = 0; i < m_timers.size();)
    {
        if (m_timers[i]->m_oneShoot)
        {
            oneshotTimers.emplace_back(m_timers[i]);
            m_timers[i] = m_timers.back();
            m_timers.pop_back();
            continue;
        }
        else
            i++;
    }

    while (!oneshotTimers.empty())
    {
        delete oneshotTimers.back();
        oneshotTimers.pop_back();
    }

    updateEventSources();

    while (!m_currentEventSources.empty())
    {
        epoll_ctl(m_epollFd, EPOLL_CTL_DEL, m_currentEventSources.back()->fd(), NULL);
        m_currentEventSources.pop_back();
    }

    close(m_epollFd);

    CZLog(CZInfo, CZLN, "CZCore destroyed");
}

bool CZCore::init() noexcept
{
    m_loopUnlocker = CZBooleanEventSource::Make(false, [this](auto) {
        CZSafeEventQueue tmp { std::move(m_eventQueue) };
        tmp.dispatch();
    });

    if (!initTimersSource())
        return false;

    if (!initKeymap())
        return false;

    m_animationsTimer = std::make_unique<CZTimer>();
    m_animationsTimer->setCallback([this](CZTimer*) {
        updateAnimations();
    });
    return true;
}

bool CZCore::initKeymap() noexcept
{
    auto keymap { CZKeymap::MakeServer({}) };

    if (!keymap)
    {
        unsetenv("XKB_DEFAULT_RULES");
        unsetenv("XKB_DEFAULT_MODEL");
        unsetenv("XKB_DEFAULT_LAYOUT");
        unsetenv("XKB_DEFAULT_VARIANT");
        unsetenv("XKB_DEFAULT_OPTIONS");
        keymap = CZKeymap::MakeServer({});
    }

    if (!keymap)
    {
        CZLog(CZFatal, CZLN, "Failed to create a default keymap");
        return false;
    }

    setKeymap(keymap);
    return true;
}

bool CZCore::initTimersSource() noexcept
{
    /* Non-blocking: the read in updateTimers() can race against a timerfd_settime from
     * another thread (see the note there) and must not stall the loop */
    auto fd { timerfd_create(CLOCK_MONOTONIC, TFD_CLOEXEC | TFD_NONBLOCK) };

    if (fd < 0)
    {
        CZLog(CZFatal, CZLN, "Failed to create timerfd");
        return false;
    }

    m_timersSource = CZEventSource::Make(fd, EPOLLIN, CZOwn::Own, [this](int, UInt32, auto) {
        updateTimers();
    });

    return true;
}

void CZCore::updateEventSources() noexcept
{
    // If an event source use_count == 1 => the user destroyed it
    for (size_t i = 0; i < m_currentEventSources.size();)
    {
        if (m_currentEventSources[i].use_count() == 1)
        {
            CZLog(CZDebug, CZLN, "Event source destroyed fd: {}", m_currentEventSources[i]->fd());

            /* If the fd was closed by its owner (CZOwn::Borrow) the kernel already removed it, and a source
             * created since may have the same number: deleting it would leave that one deaf. */
            const auto reused = [&](const std::vector<std::shared_ptr<CZEventSource>> &sources)
            {
                for (const auto &source : sources)
                    if (source != m_currentEventSources[i] && source->fd() == m_currentEventSources[i]->fd())
                        return true;
                return false;
            };

            if (!reused(m_pendingEventSources) && !reused(m_currentEventSources))
                epoll_ctl(m_epollFd, EPOLL_CTL_DEL, m_currentEventSources[i]->fd(), NULL);

            m_currentEventSources[i] = m_currentEventSources.back();
            m_currentEventSources.pop_back();
        }
        else
            i++;
    }

    // Add pending sources
    while (!m_pendingEventSources.empty())
    {
        m_currentEventSources.emplace_back(m_pendingEventSources.back());
        m_pendingEventSources.pop_back();
    }

    m_epollEvents.resize(m_currentEventSources.size());
}

void CZCore::updateTimers() noexcept
{
    /* Clears the expiration that woke the loop up. The fd can legitimately have none: starting
     * or stopping a timer from another thread (e.g. Louvre render threads during initializeGL/
     * resizeGL/mode changes) re-arms the fd via timerfd_settime between the epoll wake-up and
     * this read, clearing the pending expiration. The fd is non-blocking so the read then just
     * fails with EAGAIN — with a blocking fd this stalled the entire main loop until the next
     * expiration (e.g. freezing the compositor when a shortcut switched the output mode). */
    UInt64 expirations;
    const auto bytesRead { read(m_timersSource->fd(), &expirations, sizeof(expirations)) };
    CZ_UNUSED(bytesRead);

    // Disarm
    constexpr itimerspec timeout { {0, 0}, {0, 0} };
    timerfd_settime(m_timersSource->fd(), 0, &timeout, nullptr);

    for (auto *timer : m_timers)
        timer->m_processed = false;

    Int64 elapsed;

retry:
    m_timersChanged = false;

    for (CZTimer *t : m_timers)
    {
        if (t->m_processed)
            continue;

        t->m_processed = true;

        if (!t->m_running)
            continue;

        elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
                      std::chrono::steady_clock::now() - t->m_beginTime).count();

        if (elapsed < t->timeoutMs())
            continue;

        CZWeak<CZTimer> ref { t };
        t->m_running = false;
        t->m_callback(t);

        if (!ref || m_timersChanged)
            goto retry;

        if (t->m_oneShoot && !t->running())
        {
            delete t;
            goto retry;
        }
    }

    scheduleTimer();
}

void CZCore::scheduleTimer() noexcept
{
    auto closest = std::chrono::steady_clock::time_point::max();
    bool foundOne = false;

    for (CZTimer *t : m_timers)
    {
        if (!t->running())
            continue;

        foundOne = true;

        auto exp = t->m_beginTime + std::chrono::milliseconds(t->m_timeoutMs);
        if (exp < closest)
            closest = exp;
    }

    if (!foundOne)
    {
        // optionally disarm timerfd
        itimerspec disarm{};
        timerfd_settime(m_timersSource->fd(), 0, &disarm, nullptr);
        return;
    }

    auto diff = closest - std::chrono::steady_clock::now();
    if (diff < std::chrono::nanoseconds(1))
        diff = std::chrono::nanoseconds(1);

    itimerspec timeout{};
    timeout.it_interval = {0, 0};
    timeout.it_value.tv_sec =
        std::chrono::duration_cast<std::chrono::seconds>(diff).count();
    timeout.it_value.tv_nsec =
        std::chrono::duration_cast<std::chrono::nanoseconds>(
            diff % std::chrono::seconds(1)
            ).count();

    if (timerfd_settime(m_timersSource->fd(), 0, &timeout, nullptr) == -1)
    {
        CZLog(CZError, CZLN, "Failed to set timerfd");
        return;
    }
}

void CZCore::updateAnimations() noexcept
{
    bool anyRunning { false };

    for (CZAnimation *a : m_animations)
        a->m_processed = false;

retry:
    m_animationsChanged = false;

    for (CZAnimation *a : m_animations)
    {
        if (a->m_processed)
            continue;

        if (a->m_pendingDestroy)
        {
            delete a;
            goto retry;
        }

        a->m_processed = true;

        if (!a->isRunning())
            continue;

        a->advance();

        if (a->isRunning())
        {
            anyRunning = true;

            a->onUpdate.notify(a);

            if (m_animationsChanged)
                goto retry;
        }
        else
        {
            a->pause();

            a->onFinish.notify(a);

            if (m_animationsChanged)
                goto retry;
        }
    }

    if (anyRunning && m_animationInterval > 0)
        m_animationsTimer->start(m_animationInterval);
}

bool CZCore::hasRunningAnimations() const noexcept
{
    for (CZAnimation *a : m_animations)
        if (a->isRunning())
            return true;
    return false;
}

void CZCore::setAnimationInterval(UInt64 interval) noexcept
{
    if (interval == m_animationInterval)
        return;

    m_animationInterval = interval;

    if (m_animationInterval > 0)
        m_animationsTimer->start(m_animationInterval);
}

void CZCore::setKeymap(std::shared_ptr<CZKeymap> keymap) noexcept
{
    if (keymap == m_keymap)
        return;

    m_keymap = keymap;
    onKeymapChanged.notify();
}
