#include <CZ/Core/CZLog.h>
#include <CZ/Core/Private/CZAnimationPrivate.h>
#include <CZ/Core/Private/CZCorePrivate.h>
#include <CZ/Core/Private/CZObjectPrivate.h>
#include <CZ/Core/Private/CZTimerPrivate.h>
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
    m_imp->loopUnlocker->setState(true);
}

int CZCore::dispatch(int msTimeout) noexcept
{
    updateEventSources();

    if (msTimeout <= -1)
        msTimeout = -1;

    // D-Bus calls without a reply expire even if nothing else wakes us up
    for (const auto &bus : { CZBus::GetUser(), CZBus::GetSystem() })
    {
        if (!bus)
            continue;

        const int timeout { bus->timeoutMS() };

        if (timeout != -1)
            msTimeout = msTimeout == -1 ? timeout : std::min(timeout, msTimeout);
    }

    const auto ret { epoll_wait(m_imp->epollFd, m_imp->epollEvents.data(), m_imp->epollEvents.size(), msTimeout) };

    if (ret == -1)
        return ret;

    CZEventSource *source;

    for (int i = 0; i < ret; i++)
    {
        source = static_cast<CZEventSource*>(m_imp->epollEvents[i].data.ptr);

        if (!source->m_callback || source->m_self.use_count() == 1)
            continue;

        source->m_callback(source->fd(), m_imp->epollEvents[i].events, source);
    }

    CZSafeEventQueue tmp { std::move(m_imp->eventQueue) };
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

    if (object.m_objectImp && !object.m_objectImp->installedEventFilters.empty())
    {
        // Filters may remove or destroy filters (themselves too), or the target
        const std::vector<CZWeak<CZObject>> filters { object.m_objectImp->installedEventFilters.begin(), object.m_objectImp->installedEventFilters.end() };
        const CZWeak<CZObject> target { &object };
        const bool alive { target.get() != nullptr }; // Else it's being destroyed already

        for (const auto &filter : filters)
        {
            if (!filter || !filter->m_objectImp->eventFilterSubscriptions.contains(&object))
                continue;

            if (filter->eventFilter(event, object) || (alive && !target))
                return true;
        }
    }

    return object.event(event);
}

void CZCore::postEvent(std::shared_ptr<CZEvent> event, CZObject &object) noexcept
{
    if (!event) return;
    unlockLoop();
    m_imp->eventQueue.addEvent(event, object);
}

void CZCore::dispatchPostedEvents() noexcept
{
    // Bounded: handlers that always post again go on in the next iteration
    for (int round = 0; round < 8 && !m_imp->eventQueue.empty(); round++)
    {
        CZSafeEventQueue tmp { std::move(m_imp->eventQueue) };
        tmp.dispatch();
    }
}

CZCore::CZCore() noexcept : m_imp(std::make_unique<Imp>())
{
    CZLog(CZInfo, CZLN, "CZCore created");

    m_imp->epollFd = epoll_create1(EPOLL_CLOEXEC);
}

CZCore::~CZCore() noexcept
{
    std::vector<CZTimer*> oneshotTimers;
    oneshotTimers.reserve(m_imp->timers.size());

    for (size_t i = 0; i < m_imp->timers.size();)
    {
        if (m_imp->timers[i]->m_imp->oneShoot)
        {
            oneshotTimers.emplace_back(m_imp->timers[i]);
            m_imp->timers[i] = m_imp->timers.back();
            m_imp->timers.pop_back();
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

    while (!m_imp->currentEventSources.empty())
    {
        epoll_ctl(m_imp->epollFd, EPOLL_CTL_DEL, m_imp->currentEventSources.back()->fd(), NULL);
        m_imp->currentEventSources.pop_back();
    }

    close(m_imp->epollFd);

    CZLog(CZInfo, CZLN, "CZCore destroyed");
}

bool CZCore::init() noexcept
{
    m_imp->loopUnlocker = CZBooleanEventSource::Make(false, [this](auto) {
        CZSafeEventQueue tmp { std::move(m_imp->eventQueue) };
        tmp.dispatch();
    });

    if (!initTimersSource())
        return false;

    if (!initKeymap())
        return false;

    m_imp->animationsTimer = std::make_unique<CZTimer>();
    m_imp->animationsTimer->setCallback([this](CZTimer*) {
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

    m_imp->timersSource = CZEventSource::Make(fd, EPOLLIN, CZOwn::Own, [this](int, UInt32, auto) {
        updateTimers();
    });

    return true;
}

void CZCore::updateEventSources() noexcept
{
    // If an event source use_count == 1 => the user destroyed it
    for (size_t i = 0; i < m_imp->currentEventSources.size();)
    {
        if (m_imp->currentEventSources[i].use_count() == 1)
        {
            CZLog(CZDebug, CZLN, "Event source destroyed fd: {}", m_imp->currentEventSources[i]->fd());

            /* If the fd was closed by its owner (CZOwn::Borrow) the kernel already removed it, and a source
             * created since may have the same number: deleting it would leave that one deaf. */
            const auto reused = [&](const std::vector<std::shared_ptr<CZEventSource>> &sources)
            {
                for (const auto &source : sources)
                    if (source != m_imp->currentEventSources[i] && source->fd() == m_imp->currentEventSources[i]->fd())
                        return true;
                return false;
            };

            if (!reused(m_imp->pendingEventSources) && !reused(m_imp->currentEventSources))
                epoll_ctl(m_imp->epollFd, EPOLL_CTL_DEL, m_imp->currentEventSources[i]->fd(), NULL);

            m_imp->currentEventSources[i] = m_imp->currentEventSources.back();
            m_imp->currentEventSources.pop_back();
        }
        else
            i++;
    }

    // Add pending sources
    while (!m_imp->pendingEventSources.empty())
    {
        m_imp->currentEventSources.emplace_back(m_imp->pendingEventSources.back());
        m_imp->pendingEventSources.pop_back();
    }

    m_imp->epollEvents.resize(m_imp->currentEventSources.size());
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
    const auto bytesRead { read(m_imp->timersSource->fd(), &expirations, sizeof(expirations)) };
    CZ_UNUSED(bytesRead);

    // Disarm
    constexpr itimerspec timeout { {0, 0}, {0, 0} };
    timerfd_settime(m_imp->timersSource->fd(), 0, &timeout, nullptr);

    for (auto *timer : m_imp->timers)
        timer->m_imp->processed = false;

    Int64 elapsed;

retry:
    m_imp->timersChanged = false;

    for (CZTimer *t : m_imp->timers)
    {
        if (t->m_imp->processed)
            continue;

        t->m_imp->processed = true;

        if (!t->m_imp->running)
            continue;

        elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
                      std::chrono::steady_clock::now() - t->m_imp->beginTime).count();

        if (elapsed < t->timeoutMs())
            continue;

        CZWeak<CZTimer> ref { t };
        t->m_imp->running = false;

        if (t->m_imp->callback)
            t->m_imp->callback(t);

        // Even if the callback created or destroyed other timers
        if (ref && t->m_imp->oneShoot && !t->running())
        {
            delete t;
            goto retry;
        }

        if (!ref || m_imp->timersChanged)
            goto retry;
    }

    scheduleTimer();
}

void CZCore::scheduleTimer() noexcept
{
    auto closest = std::chrono::steady_clock::time_point::max();
    bool foundOne = false;

    for (CZTimer *t : m_imp->timers)
    {
        if (!t->running())
            continue;

        foundOne = true;

        auto exp = t->m_imp->beginTime + std::chrono::milliseconds(t->m_imp->timeoutMs);
        if (exp < closest)
            closest = exp;
    }

    if (!foundOne)
    {
        // optionally disarm timerfd
        itimerspec disarm{};
        timerfd_settime(m_imp->timersSource->fd(), 0, &disarm, nullptr);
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

    if (timerfd_settime(m_imp->timersSource->fd(), 0, &timeout, nullptr) == -1)
    {
        CZLog(CZError, CZLN, "Failed to set timerfd");
        return;
    }
}

void CZCore::updateAnimations() noexcept
{
    bool anyRunning { false };

    for (CZAnimation *a : m_imp->animations)
        a->m_imp->processed = false;

retry:
    m_imp->animationsChanged = false;

    for (CZAnimation *a : m_imp->animations)
    {
        if (a->m_imp->processed)
            continue;

        if (a->m_imp->pendingDestroy)
        {
            delete a;
            goto retry;
        }

        a->m_imp->processed = true;

        if (!a->isRunning())
            continue;

        a->advance();

        if (a->isRunning())
        {
            anyRunning = true;

            a->onUpdate.notify(a);

            if (m_imp->animationsChanged)
                goto retry;
        }
        else
        {
            CZWeak<CZAnimation> ref { a };
            a->pause();

            a->onFinish.notify(a);

            // Now, there may not be another update
            if (ref && a->m_imp->pendingDestroy && !a->isRunning())
            {
                delete a;
                goto retry;
            }

            if (m_imp->animationsChanged)
                goto retry;
        }
    }

    if (anyRunning && m_imp->animationInterval > 0)
        m_imp->animationsTimer->start(m_imp->animationInterval);
}

bool CZCore::hasRunningAnimations() const noexcept
{
    for (CZAnimation *a : m_imp->animations)
        if (a->isRunning())
            return true;
    return false;
}

void CZCore::setAnimationInterval(UInt64 interval) noexcept
{
    if (interval == m_imp->animationInterval)
        return;

    m_imp->animationInterval = interval;

    if (m_imp->animationInterval > 0)
        m_imp->animationsTimer->start(m_imp->animationInterval);
}

void CZCore::setKeymap(std::shared_ptr<CZKeymap> keymap) noexcept
{
    if (keymap == m_imp->keymap)
        return;

    m_imp->keymap = keymap;
    onKeymapChanged.notify();
}

int CZCore::fd() const noexcept
{
    return m_imp->epollFd;
}

UInt64 CZCore::animationInterval() const noexcept
{
    return m_imp->animationInterval;
}

size_t CZCore::animationCount() const noexcept
{
    return m_imp->animations.size();
}

const std::vector<CZAnimation*> &CZCore::animations() const noexcept
{
    return m_imp->animations;
}

std::shared_ptr<CZKeymap> CZCore::keymap() const noexcept
{
    return m_imp->keymap;
}
