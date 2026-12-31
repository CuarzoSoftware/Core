#include <CZ/Core/CZLog.h>
#include <CZ/Core/Private/CZCorePrivate.h>
#include <CZ/Core/Private/CZTimerPrivate.h>
#include <CZ/Core/CZWeak.h>
#include <CZ/Core/Utils/CZVectorUtils.h>

using namespace CZ;

CZTimer::CZTimer(const Callback &callback) noexcept :
    m_imp(std::make_unique<Imp>(callback, false))
{
    init();
}

void CZTimer::OneShot(UInt32 timeoutMs, const Callback &callback) noexcept
{
    if (!callback)
        return;

    new CZTimer(true, callback, timeoutMs);
}

CZTimer::~CZTimer() noexcept
{
    notifyDestruction(); // While its data still exists

    auto core { CZCore::Get() };
    if (!core) return;

    core->m_imp->timersChanged = true;
    CZVectorUtils::RemoveOneUnordered(core->m_imp->timers, this);
}

void CZTimer::start(UInt32 timeoutMs) noexcept
{
    auto core { CZCore::Get() };

    if (!core)
    {
        CZLog(CZError, CZLN, "CZTimer started without a CZCore");
        return;
    }

    m_imp->timeoutMs = timeoutMs;

    if (!m_imp->callback)
        return;

    m_imp->running = true;
    m_imp->beginTime = std::chrono::steady_clock::now();
    core->scheduleTimer();
}

void CZTimer::stop(bool notifyIfRunning) noexcept
{
    if (!m_imp->running)
        return;

    m_imp->running = false;

    auto core { CZCore::Get() };

    CZWeak<CZTimer> ref { this };

    if (notifyIfRunning && m_imp->callback)
        m_imp->callback(this);

    if (ref && !m_imp->running && m_imp->oneShoot)
        delete this;

    if (core)
        core->scheduleTimer();
}

void CZTimer::setCallback(const Callback &callback) noexcept
{
    m_imp->callback = callback;
}

const CZTimer::Callback &CZTimer::callback() const noexcept
{
    return m_imp->callback;
}

UInt32 CZTimer::timeoutMs() const noexcept
{
    return m_imp->timeoutMs;
}

bool CZTimer::running() const noexcept
{
    return m_imp->running;
}

CZTimer::CZTimer(bool oneShoot, const Callback &callback, UInt64 timeoutMs) noexcept :
    m_imp(std::make_unique<Imp>(callback, oneShoot))
{
    init();
    start(timeoutMs);
}

void CZTimer::init() noexcept
{
    auto core { CZCore::Get() };

    if (!core)
    {
        CZLog(CZError, CZLN, "CZTimer created without a CZCore");
        return;
    }

    core->m_imp->timers.emplace_back(this);
    core->m_imp->timersChanged = true;
}
