#ifndef CZ_TESTS_LOOP_H
#define CZ_TESTS_LOOP_H

#include <CZ/Core/CZCore.h>
#include <gtest/gtest.h>
#include <chrono>

/// Fixture with a CZCore of its own.
class LoopTest : public testing::Test
{
protected:
    void SetUp() override
    {
        ASSERT_EQ(CZ::CZCore::Get(), nullptr) << "A previous test leaked its CZCore";
        core = CZ::CZCore::GetOrMake();
        ASSERT_NE(core, nullptr);
    }

    /// Dispatches until @p done returns true, or for too long (false).
    template<class F>
    bool waitFor(F done, std::chrono::milliseconds limit = std::chrono::seconds(10))
    {
        const auto end { std::chrono::steady_clock::now() + limit };

        while (!done())
        {
            if (std::chrono::steady_clock::now() >= end)
                return false;

            core->dispatch(5);
        }

        return true;
    }

    /// Dispatches for @p time, to check that something doesn't happen.
    void spin(std::chrono::milliseconds time)
    {
        const auto end { std::chrono::steady_clock::now() + time };

        while (std::chrono::steady_clock::now() < end)
            core->dispatch(5);
    }

    std::shared_ptr<CZ::CZCore> core;
};

#endif // CZ_TESTS_LOOP_H
