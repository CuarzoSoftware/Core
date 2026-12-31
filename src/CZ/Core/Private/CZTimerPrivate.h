#ifndef CZ_CZTIMERPRIVATE_H
#define CZ_CZTIMERPRIVATE_H

#include <CZ/Core/CZTimer.h>
#include <chrono>

class CZ::CZTimer::Imp
{
public:
    Imp(const Callback &callback, bool oneShoot) noexcept : callback(callback), oneShoot(oneShoot) {}

    Callback callback;
    std::chrono::steady_clock::time_point beginTime;
    UInt32 timeoutMs { 0 };
    bool processed { false }; // In the current CZCore::updateTimers()
    bool running { false };
    bool oneShoot;
};

#endif // CZ_CZTIMERPRIVATE_H
