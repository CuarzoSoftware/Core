#ifndef CZ_CZANIMATIONPRIVATE_H
#define CZ_CZANIMATIONPRIVATE_H

#include <CZ/Core/CZAnimation.h>
#include <chrono>

class CZ::CZAnimation::Imp
{
public:
    explicit Imp(bool oneshot) noexcept : oneshot(oneshot) {}

    Float64 value { 0.0 };
    std::chrono::steady_clock::time_point startTime;
    bool isRunning { false };
    bool processed { false }; // In the current CZCore::updateAnimations()
    bool pendingDestroy { false };
    bool oneshot;
};

#endif // CZ_CZANIMATIONPRIVATE_H
