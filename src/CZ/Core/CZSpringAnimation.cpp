#include <CZ/Core/CZSpringAnimation.h>
#include <cmath>

using namespace CZ;

class CZSpringAnimation::Imp
{
public:
    Imp(Float64 from, Float64 to, Float64 velocity, Float64 stiffness, Float64 dampingRatio) noexcept :
        v(velocity), b(to), a(from), dampingRatio(dampingRatio)
    {
        setStiffness(stiffness);
    }

    void setStiffness(Float64 stiffness) noexcept
    {
        k = stiffness;
        naturalFreq = std::sqrt(k * 0.01);
    }

    // From value and v
    bool isAtRest() const noexcept;
    void computeNextState(Float64 dt) noexcept;
    void computeUnderdamped(Float64 delta, Float64 dt) noexcept;
    void computeCriticallyDamped(Float64 delta, Float64 dt) noexcept;
    void computeOverdamped(Float64 delta, Float64 dt) noexcept;

    Float64 value { 0.0 }; // Only while in advance()
    Float64 v, k, b, a; // Velocity, stiffness, to, from
    Float64 naturalFreq, dampingRatio;
    std::chrono::steady_clock::time_point lastTime; // Last advance()
};

CZSpringAnimation::CZSpringAnimation(Float64 from, Float64 to, Float64 initialVelocity, Float64 stiffness, Float64 dampingRatio, Callback onUpdate, Callback onFinish) noexcept :
    CZAnimation(onUpdate, onFinish, false),
    m_imp(std::make_unique<Imp>(from, to, initialVelocity, stiffness, dampingRatio))
{
    setValue(from);
}

CZSpringAnimation::~CZSpringAnimation() noexcept
{
    notifyDestruction(); // While its data still exists
}

Float64 CZSpringAnimation::velocity() const noexcept { return m_imp->v; }
Float64 CZSpringAnimation::from() const noexcept { return m_imp->a; }
Float64 CZSpringAnimation::to() const noexcept { return m_imp->b; }
Float64 CZSpringAnimation::dampingRation() const noexcept { return m_imp->dampingRatio; }
Float64 CZSpringAnimation::stiffness() const noexcept { return m_imp->k; }
void CZSpringAnimation::setTo(Float64 value) noexcept { m_imp->b = value; }
void CZSpringAnimation::setFrom(Float64 value) noexcept { m_imp->a = value; }
void CZSpringAnimation::setValue(Float64 value) noexcept { CZAnimation::setValue(value); }
void CZSpringAnimation::setDampingRatio(Float64 ratio) noexcept { m_imp->dampingRatio = ratio; }
void CZSpringAnimation::setStiffness(Float64 stiffness) noexcept { m_imp->setStiffness(stiffness); }
void CZSpringAnimation::setVelocity(Float64 vel) noexcept { m_imp->v = vel; }

void CZSpringAnimation::onStart() noexcept
{
    setValue(m_imp->a);
    m_imp->lastTime = startTime();
}

void CZSpringAnimation::advance() noexcept
{
    // The closed-form solution advances the current state (position, velocity) by the time elapsed
    // since the last step (not since the start: the state is already the result of those steps).
    const auto now { std::chrono::steady_clock::now() };
    const Float64 dt { std::chrono::duration<Float64>(now - m_imp->lastTime).count() };
    m_imp->lastTime = now;
    m_imp->value = value();

    if (dt > 0.0)
        m_imp->computeNextState(dt);

    if (m_imp->isAtRest())
    {
        m_imp->value = m_imp->b;
        m_imp->v = 0;
        finish();
    }

    setValue(m_imp->value);
}

bool CZSpringAnimation::Imp::isAtRest() const noexcept
{
    const Float64 posThresh = 0.001;
    // Barely moving (it would otherwise keep animating long after any visible motion)
    const Float64 velThresh = 0.05;
    return (std::abs(value - b) < posThresh &&
            std::abs(v) < velThresh);
}

void CZSpringAnimation::Imp::computeNextState(Float64 dt) noexcept
{
    Float64 delta = value - b;

    if (dampingRatio < 1)
        computeUnderdamped(delta, dt);
    else if (dampingRatio == 1)
        computeCriticallyDamped(delta, dt);
    else
        computeOverdamped(delta, dt);
}

void CZSpringAnimation::Imp::computeUnderdamped(Float64 delta, Float64 dt) noexcept
{
    Float64 w_d = naturalFreq * std::sqrt(1 - dampingRatio * dampingRatio);

    Float64 A = delta;
    Float64 B = (v + dampingRatio * naturalFreq * delta) / w_d;

    Float64 expTerm = std::exp(-dampingRatio * naturalFreq * dt);

    value = b + expTerm * (A * std::cos(w_d * dt) +
                             B * std::sin(w_d * dt));

    v = expTerm * (
            -naturalFreq * dampingRatio * (A * std::cos(w_d * dt)
                                               + B * std::sin(w_d * dt)) +
            -A * w_d * std::sin(w_d * dt) +
            B * w_d * std::cos(w_d * dt)
            );
}

void CZSpringAnimation::Imp::computeCriticallyDamped(Float64 delta, Float64 dt) noexcept
{
    Float64 A = delta;
    Float64 B = v + naturalFreq * delta;
    Float64 expTerm = std::exp(-naturalFreq * dt);

    value = b + expTerm * (A + B * dt);
    v = expTerm * (B - naturalFreq * (A + B * dt));
}

void CZSpringAnimation::Imp::computeOverdamped(Float64 delta, Float64 dt) noexcept
{
    Float64 d = std::sqrt(dampingRatio * dampingRatio - 1);
    Float64 r1 = -naturalFreq * (dampingRatio - d);
    Float64 r2 = -naturalFreq * (dampingRatio + d);

    Float64 A = (v - r2 * delta) / (r1 - r2);
    Float64 B = delta - A;

    value = b + A * std::exp(r1 * dt) + B * std::exp(r2 * dt);
    v = A * r1 * std::exp(r1 * dt) + B * r2 * std::exp(r2 * dt);
}
