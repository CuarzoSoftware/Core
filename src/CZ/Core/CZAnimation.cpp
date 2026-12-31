#include <CZ/Core/Private/CZCorePrivate.h>
#include <CZ/Core/Private/CZAnimationPrivate.h>
#include <CZ/Core/CZTimer.h>
#include <CZ/Core/CZLog.h>
#include <algorithm>

using namespace CZ;

CZAnimation::CZAnimation(Callback onUpdateCb, Callback onFinishCb, bool oneshot) noexcept :
    m_imp(std::make_unique<Imp>(oneshot))
{
    auto core { CZCore::Get() };
    assert(core && "CZAnimations must be created after a CZCore");
    core->m_imp->animations.push_back(this);

    // Constructor callbacks are kept as a convenience: subscribe them to the signals, owned by the
    // animation itself so they live exactly as long as it does.
    if (onUpdateCb)
        onUpdate.subscribe(this, std::move(onUpdateCb));

    if (onFinishCb)
        onFinish.subscribe(this, std::move(onFinishCb));
}

CZAnimation::~CZAnimation() noexcept
{
    notifyDestruction();

    auto core { CZCore::Get() };

    if (!core)
    {
        CZLog(CZWarning, CZLN, "CZCore destroyed before CZAnimation");
        return;
    }

    auto it { std::find(core->m_imp->animations.begin(), core->m_imp->animations.end(), this) };
    if (it != core->m_imp->animations.end())
    {
        core->m_imp->animationsChanged = true;
        core->m_imp->animations.erase(it);
    }
}

void CZAnimation::start() noexcept
{
    if (isRunning())
        return;

    reset();
}

void CZAnimation::reset() noexcept
{
    m_imp->startTime = std::chrono::steady_clock::now();
    m_imp->isRunning = true;
    onStart();

    auto core { CZCore::Get() };

    if (!core)
    {
        CZLog(CZWarning, CZLN, "CZCore destroyed before CZAnimation");
        return;
    }

    core->m_imp->animationsTimer->start(8);

    onUpdate.notify(this);
}

void CZAnimation::pause() noexcept
{
    m_imp->isRunning = false;
    m_imp->pendingDestroy = m_imp->oneshot;
}

Float64 CZAnimation::value() const noexcept
{
    return m_imp->value;
}

bool CZAnimation::isRunning() const noexcept
{
    return m_imp->isRunning;
}

std::chrono::steady_clock::time_point CZAnimation::startTime() const noexcept
{
    return m_imp->startTime;
}

void CZAnimation::setValue(Float64 value) noexcept
{
    m_imp->value = value;
}

void CZAnimation::finish() noexcept
{
    m_imp->isRunning = false;
}
