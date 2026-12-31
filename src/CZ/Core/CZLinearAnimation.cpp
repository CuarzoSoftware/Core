#include <CZ/Core/CZLinearAnimation.h>

using namespace CZ;

class CZLinearAnimation::Imp
{
public:
    explicit Imp(UInt32 duration) noexcept : duration(duration) {}

    UInt32 duration; // Milliseconds
};

CZLinearAnimation::CZLinearAnimation(UInt32 durationMs, Callback onUpdate, Callback onFinish) noexcept :
    CZAnimation(onUpdate, onFinish, false),
    m_imp(std::make_unique<Imp>(durationMs))
{}

CZLinearAnimation::CZLinearAnimation(bool oneshot, UInt32 durationMs, Callback onUpdate, Callback onFinish) noexcept :
    CZAnimation(onUpdate, onFinish, oneshot),
    m_imp(std::make_unique<Imp>(durationMs))
{}

CZLinearAnimation::~CZLinearAnimation() noexcept
{
    notifyDestruction(); // While its data still exists
}

void CZLinearAnimation::setDuration(UInt32 durationMs) noexcept
{
    if (!isRunning())
        m_imp->duration = durationMs;
}

UInt32 CZLinearAnimation::duration() const noexcept
{
    return m_imp->duration;
}

void CZLinearAnimation::OneShot(UInt32 durationMs, Callback onUpdate, Callback onFinish) noexcept
{
    CZLinearAnimation *anim { new CZLinearAnimation(true, durationMs, onUpdate, onFinish) };
    anim->start();
}

void CZLinearAnimation::onStart() noexcept
{
    setValue(0.0);
}

void CZLinearAnimation::advance() noexcept
{
    Int64 elapsed  { std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - startTime()).count() };
    Int64 duration { static_cast<Int64>(m_imp->duration) };

    if (elapsed >= duration)
    {
        finish();
        setValue(1.0);
    }
    else
        setValue(static_cast<Float64>(elapsed)/static_cast<Float64>(duration));
}
