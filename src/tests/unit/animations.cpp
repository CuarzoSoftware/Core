#include "Loop.h"
#include <CZ/Core/CZCubicBezier.h>
#include <CZ/Core/CZEase.h>
#include <CZ/Core/CZLinearAnimation.h>
#include <CZ/Core/CZSpringAnimation.h>
#include <CZ/Core/CZWeak.h>
#include <cmath>

using namespace CZ;
using namespace std::chrono_literals;

namespace { using Animations = LoopTest; }

TEST_F(Animations, LinearGoesFrom0To1)
{
    std::vector<Float64> values;
    int finished { 0 };
    CZLinearAnimation anim { 200, [&](CZAnimation *a) { values.push_back(a->value()); }, [&](CZAnimation *a) { finished++; EXPECT_EQ(a->value(), 1.0); } };
    EXPECT_FALSE(anim.isRunning());
    EXPECT_FALSE(core->hasRunningAnimations());
    anim.start();
    EXPECT_TRUE(core->hasRunningAnimations());
    anim.setDuration(1); // Ignored while running
    EXPECT_EQ(anim.duration(), 200u);
    EXPECT_TRUE(waitFor([&]{ return finished > 0; }));
    EXPECT_FALSE(anim.isRunning());
    ASSERT_GT(values.size(), 2u);
    EXPECT_EQ(values.front(), 0.0);
    EXPECT_TRUE(std::is_sorted(values.begin(), values.end()));
    EXPECT_LT(values.back(), 1.0);
    spin(30ms);
    EXPECT_EQ(finished, 1);

    // Reusable, also without duration
    anim.setDuration(0);
    anim.start();
    EXPECT_EQ(anim.value(), 0.0);
    EXPECT_TRUE(waitFor([&]{ return finished == 2; }));
}

TEST_F(Animations, PauseDoesNotFinish)
{
    int finished { 0 };
    CZLinearAnimation anim { 200, nullptr, [&](CZAnimation*) { finished++; } };
    anim.start();
    core->dispatch(20);
    anim.pause();
    const auto value { anim.value() };
    spin(250ms);
    EXPECT_EQ(finished, 0);
    EXPECT_EQ(anim.value(), value);
}

TEST_F(Animations, ManualUpdates)
{
    core->setAnimationInterval(0);
    CZLinearAnimation anim { 1000u };
    anim.start();
    spin(20ms);
    const auto value { anim.value() };
    spin(30ms);
    EXPECT_EQ(anim.value(), value); // Nothing advances it
    core->updateAnimations();
    EXPECT_GT(anim.value(), value);
}

TEST_F(Animations, OneShotsAreDestroyedOnceFinished)
{
    auto captured { std::make_shared<int>(0) };
    CZWeak<CZAnimation> ref;
    CZLinearAnimation::OneShot(10, [&](CZAnimation *a) { ref = a; }, [captured](CZAnimation*) { (*captured)++; });
    EXPECT_TRUE(ref);
    EXPECT_TRUE(waitFor([&]{ return *captured == 1; }));
    spin(40ms);
    EXPECT_FALSE(ref);
    EXPECT_EQ(captured.use_count(), 1);
    EXPECT_EQ(core->animationCount(), 0u);
}

TEST_F(Animations, OneShotsAreDestroyedOncePaused)
{
    CZWeak<CZAnimation> ref;
    CZLinearAnimation::OneShot(1000, [&](CZAnimation *a) { ref = a; if (a->value() > 0.0) a->pause(); });
    EXPECT_TRUE(waitFor([&]{ return !ref; }, 1s));
}

TEST_F(Animations, DestroyedByCallbacks)
{
    std::vector<std::unique_ptr<CZLinearAnimation>> anims;
    int finished { 0 };

    for (int i = 0; i < 4; i++)
        anims.emplace_back(std::make_unique<CZLinearAnimation>(10, nullptr, [&, i](CZAnimation*)
        {
            finished++;

            for (int j = 0; j < 4; j++)
                if (j != i)
                    anims[j].reset();
        }));

    for (auto &anim : anims)
        anim->start();

    spin(60ms);
    EXPECT_EQ(finished, 1);
    EXPECT_EQ(core->animationCount(), 1u);
}

TEST_F(Animations, DestroyedByItsOwnCallbacks)
{
    CZObject owner;
    int finished { 0 }, updated { 0 };
    auto a { std::make_unique<CZLinearAnimation>(10u) }, b { std::make_unique<CZLinearAnimation>(1000u) };
    a->onFinish.subscribe(&owner, [&](CZAnimation*) { finished++; a.reset(); });
    a->start();
    b->start();
    b->onUpdate.subscribe(&owner, [&](CZAnimation*) { updated++; b.reset(); });
    EXPECT_TRUE(waitFor([&]{ return !a && !b; }));
    spin(30ms);
    EXPECT_EQ(finished, 1);
    EXPECT_EQ(updated, 1);
    EXPECT_EQ(core->animationCount(), 0u);
}

TEST_F(Animations, UsableWhileNotifyingTheirDestruction)
{
    CZObject owner;
    UInt32 duration { 0 };
    Float64 to { 0.0 };
    {
        CZLinearAnimation linear { 25u };
        CZSpringAnimation spring { 0.0, 7.0 };
        linear.onDestroy.subscribe(&owner, [&](CZObject *o) { duration = static_cast<CZLinearAnimation*>(o)->duration(); });
        spring.onDestroy.subscribe(&owner, [&](CZObject *o) { to = static_cast<CZSpringAnimation*>(o)->to(); });
    }
    EXPECT_EQ(duration, 25u);
    EXPECT_EQ(to, 7.0);
}

class Springs : public LoopTest, public testing::WithParamInterface<Float64> {};

TEST_P(Springs, ComeToRestAtTheTarget)
{
    int finished { 0 };
    CZSpringAnimation spring { 10.0, 50.0, 0.0, 400000.0, GetParam(), [&](CZAnimation *a) { EXPECT_TRUE(std::isfinite(a->value())); }, [&](CZAnimation*) { finished++; } };
    EXPECT_EQ(spring.value(), 10.0);
    spring.start();
    EXPECT_TRUE(waitFor([&]{ return finished == 1; }));
    EXPECT_EQ(spring.value(), 50.0);
    EXPECT_EQ(spring.velocity(), 0.0);

    // Redirected midway
    spring.start();
    core->dispatch(20);
    spring.setTo(-5.0);
    EXPECT_TRUE(waitFor([&]{ return finished == 2; }));
    EXPECT_EQ(spring.value(), -5.0);
}

INSTANTIATE_TEST_SUITE_P(DampingRatios, Springs, testing::Values(CZSpringAnimation::DampingRatioHighBouncy, CZSpringAnimation::DampingRatioLowBouncy, CZSpringAnimation::DampingRatioNoBouncy, 1.5));

TEST(Easing, StartsAt0AndEndsAt1)
{
#define EASE(name) { #name, [](Float64 t) { return CZEase::name(t); } }
    const std::pair<const char*, Float64(*)(Float64)> functions[]
    {
        EASE(InQuad), EASE(OutQuad), EASE(InOutQuad), EASE(InCubic), EASE(OutCubic), EASE(InOutCubic),
        EASE(InQuart), EASE(OutQuart), EASE(InOutQuart), EASE(InQuint), EASE(OutQuint), EASE(InOutQuint),
        EASE(InBack), EASE(OutBack), EASE(InOutBack), EASE(InBounce), EASE(OutBounce), EASE(InOutBounce),
        EASE(InSine), EASE(OutSine), EASE(InOutSine), EASE(InExpo), EASE(OutExpo), EASE(InOutExpo),
        EASE(InCirc), EASE(OutCirc), EASE(InOutCirc), EASE(InElastic), EASE(OutElastic), EASE(InOutElastic)
    };
#undef EASE

    for (const auto &[name, ease] : functions)
    {
        SCOPED_TRACE(name);
        EXPECT_NEAR(ease(0.0), 0.0, 1e-9);
        EXPECT_NEAR(ease(1.0), 1.0, 1e-9);
        Float64 last { ease(0.0) };

        for (int i = 1; i <= 1000; i++) // No jumps
        {
            const Float64 value { ease(i / 1000.0) };
            ASSERT_NEAR(value, last, 0.05) << "at " << i / 1000.0;
            last = value;
        }
    }
}

TEST(Easing, CubicBezier)
{
    const CZCubicBezier linear { 0.0, 0.0, 1.0, 1.0 }, ease { 0.25, 0.1, 0.25, 1.0 }, steep { 1.0, 0.0, 0.0, 1.0 };
    EXPECT_NEAR(ease(0.5), 0.8024, 1e-3); // CSS "ease"
    EXPECT_NEAR(steep(0.5), 0.5, 1e-3);
    EXPECT_EQ(ease(-1.0), 0.0);
    EXPECT_EQ(ease(2.0), 1.0);

    for (Float64 t = 0.0; t <= 1.0; t += 0.01)
        EXPECT_NEAR(linear(t), t, 1e-6);
}
