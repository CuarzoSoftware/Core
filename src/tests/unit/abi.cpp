#include <CZ/Core/CZBusWorker.h>
#include <CZ/Core/CZCore.h>
#include <CZ/Core/CZLinearAnimation.h>
#include <CZ/Core/CZLogger.h>
#include <CZ/Core/CZSpringAnimation.h>
#include <CZ/Core/CZTimer.h>
#include <CZ/Core/CZWeak.h>
#include <CZ/Core/CZWorker.h>
#include <gtest/gtest.h>

using namespace CZ;

/* The sizes of the classes that users of the library embed, inherit from or create. If one of these fails, everything
 * using cz-core has to be built again: move the new members to the Imp of the class instead. */
#if defined(__LP64__) && defined(__GLIBCXX__)

namespace
{
    struct Derived : public CZObject { UInt8 member; };
}

TEST(ABI, Sizes)
{
    EXPECT_EQ(sizeof(CZSignal<>), 32u);
    EXPECT_EQ(sizeof(CZListener), 48u);
    EXPECT_EQ(sizeof(CZWeak<CZObject>), 24u);
    EXPECT_EQ(sizeof(CZObject), 112u);
    EXPECT_EQ(sizeof(Derived), 120u); // Its members don't use the reserved bytes of CZObject
    EXPECT_EQ(sizeof(CZTimer), 120u);
    EXPECT_EQ(sizeof(CZAnimation), 184u);
    EXPECT_EQ(sizeof(CZLinearAnimation), 192u);
    EXPECT_EQ(sizeof(CZSpringAnimation), 192u);
    EXPECT_EQ(sizeof(CZWorker), 120u);
    EXPECT_EQ(sizeof(CZBusWorker), 120u);
    EXPECT_EQ(sizeof(CZLogger), 32u);
    EXPECT_EQ(sizeof(CZCore), 40u);
}

#endif

TEST(Logger, ContextsShareTheLevelButNotTheText)
{
    CZLogger log { "Test" };
    const auto a { log.newWithContext("a") }, b { a.newWithContext("b") };
    EXPECT_EQ(log.level(), CZError);
    EXPECT_EQ(log.ctx(), "");
    EXPECT_EQ(b.ctx(), "[a] [b] ");
    b.setLevel(CZTrace);
    EXPECT_EQ(log.level(), CZTrace);
    log.setLevel(static_cast<CZLogLevel>(50));
    EXPECT_EQ(a.level(), CZTrace);
    EXPECT_EQ(CZLogger("Other").level(), CZError);
}

TEST(Logger, Output)
{
    CZLogger log { "Test" };
    log.setLevel(CZInfo);
    testing::internal::CaptureStdout();
    testing::internal::CaptureStderr();
    log(CZInfo, "n {}", 1);
    log(CZDebug, "hidden");
    log.newWithContext("ctx")(CZError, CZLN, "{}", "bad");
    std::cout.flush();
    EXPECT_EQ(testing::internal::GetCapturedStdout(), "\033[32mTest Info\033[0m: n 1\n");
    const auto err { testing::internal::GetCapturedStderr() };
    EXPECT_EQ(err.find("\033[31mTest Error\033[0m: [ctx] bad "), 0u);
    EXPECT_NE(err.find("abi.cpp("), std::string::npos);
}
