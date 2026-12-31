#include <CZ/Core/CZDoubleClick.h>
#include <CZ/Core/CZLockGuard.h>
#include <CZ/Core/CZLogger.h>
#include <CZ/Core/CZMouseSettings.h>
#include <CZ/Core/CZSharedMemory.h>
#include <CZ/Core/CZSpFd.h>
#include <CZ/Core/Utils/CZProcess.h>
#include <gtest/gtest.h>
#include <chrono>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <sys/eventfd.h>
#include <thread>

using namespace CZ;
using namespace std::chrono_literals;
namespace fs = std::filesystem;

namespace
{
    struct TempDir
    {
        TempDir()
        {
            std::string name { fs::temp_directory_path() / "cz-core-test-XXXXXX" };
            path = mkdtemp(name.data());
        }

        ~TempDir() { fs::remove_all(path); }
        fs::path path;
    };
}

static bool IsOpen(int fd) { return fcntl(fd, F_GETFD) != -1; }

/* CZSpFd */

TEST(SpFd, OwnsTheDescriptor)
{
    const int raw { eventfd(0, EFD_CLOEXEC) };
    {
        CZSpFd a { raw };
        CZSpFd b { std::move(a) };
        EXPECT_EQ(a.get(), -1);
        EXPECT_EQ(b.get(), raw);
        const CZSpFd copy { b.dup() };
        EXPECT_NE(copy.get(), raw);
        EXPECT_TRUE(fcntl(copy.get(), F_GETFD) & FD_CLOEXEC);
        b.reset(raw); // The same one
        EXPECT_TRUE(IsOpen(raw));
        a = std::move(b);
    }
    EXPECT_FALSE(IsOpen(raw));

    CZSpFd c { eventfd(0, EFD_CLOEXEC) };
    const int old { c.get() };
    c = CZSpFd { eventfd(0, EFD_CLOEXEC) };
    EXPECT_FALSE(IsOpen(old));
    const int released { c.release() };
    EXPECT_FALSE(c.close());
    EXPECT_TRUE(IsOpen(released));
    close(released);
    EXPECT_EQ(CZSpFd().dup().get(), -1);
}

/* CZSharedMemory */

TEST(SharedMemory, MappedAndRemoved)
{
    auto shm { CZSharedMemory::Make(100) };
    ASSERT_NE(shm, nullptr);
    EXPECT_EQ(shm->size(), 100u);
    strcpy(static_cast<char*>(shm->map()), "hello");

    const std::string name { shm->name() };
    const CZSpFd other { shm_open(name.c_str(), O_RDONLY | O_CLOEXEC, 0) };
    ASSERT_GE(other.get(), 0);
    char text[6] {};
    EXPECT_EQ(pread(other.get(), text, 5, 0), 5);
    EXPECT_STREQ(text, "hello");

    ASSERT_TRUE(shm->resize(100000));
    EXPECT_EQ(shm->size(), 100000u);
    EXPECT_STREQ(static_cast<char*>(shm->map()), "hello");
    static_cast<char*>(shm->map())[99999] = 1;

    shm.reset();
    EXPECT_LT(shm_open(name.c_str(), O_RDONLY | O_CLOEXEC, 0), 0);
}

TEST(SharedMemory, FailedResizeKeepsIt)
{
    auto shm { CZSharedMemory::Make(100) };
    ASSERT_NE(shm, nullptr);
    strcpy(static_cast<char*>(shm->map()), "hello");
    EXPECT_FALSE(shm->resize(SIZE_MAX / 2 + 10));
    EXPECT_FALSE(shm->resize(0));
    EXPECT_EQ(shm->size(), 100u);
    EXPECT_NE(msync(shm->map(), 100, MS_ASYNC), -1) << "Not mapped";
}

TEST(SharedMemory, ImpossibleOnesFailRightAway)
{
    const auto start { std::chrono::steady_clock::now() };
    EXPECT_EQ(CZSharedMemory::Make(0), nullptr);
    EXPECT_EQ(CZSharedMemory::Make(SIZE_MAX / 2 + 10), nullptr);
    EXPECT_LT(std::chrono::steady_clock::now() - start, 1s);
}

/* CZLogger */

TEST(Logger, LevelsAndContext)
{
    setenv("CZ_TEST_LEVEL", "4", 1);
    CZLogger log { "Test", "CZ_TEST_LEVEL" };
    EXPECT_EQ(log.level(), CZInfo);
    EXPECT_EQ(CZLogger("Test").level(), CZError);

    const auto child { log.newWithContext("A").newWithContext("B") };
    testing::internal::CaptureStdout();
    child(CZInfo, "n {}", 5);
    child(CZDebug, "hidden");
    const auto out { testing::internal::GetCapturedStdout() };
    EXPECT_NE(out.find("[A] [B] n 5"), std::string::npos) << out;
    EXPECT_EQ(out.find("hidden"), std::string::npos);

    testing::internal::CaptureStderr();
    log.setLevel(CZError); // Shared with the child
    child(CZError, CZLN, "bad");
    child(CZWarning, "hidden");
    log.setLevel(CZSilent);
    child(CZFatal, "hidden");
    const auto err { testing::internal::GetCapturedStderr() };
    EXPECT_NE(err.find("bad"), std::string::npos);
    EXPECT_NE(err.find("system.cpp"), std::string::npos);
    EXPECT_EQ(err.find("hidden"), std::string::npos);

    log.setLevel(CZLogLevel(50));
    EXPECT_EQ(log.level(), CZTrace);
}

/* CZLockGuard */

TEST(LockGuard, ReentrantAndExclusive)
{
    int counter { 0 };
    std::vector<std::thread> threads;

    for (int i = 0; i < 4; i++)
        threads.emplace_back([&]
        {
            for (int j = 0; j < 20000; j++)
            {
                CZLockGuard outer;
                { CZLockGuard inner; }
                counter++; // Still locked
            }
        });

    for (auto &thread : threads)
        thread.join();

    EXPECT_EQ(counter, 80000);
    EXPECT_FALSE(CZLockGuard::Unlock());
}

/* CZMouseSettings */

TEST(MouseSettings, FollowsTheFile)
{
    TempDir dir;
    setenv("XDG_CONFIG_HOME", dir.path.c_str(), 1); // Read once, by the first call
    const auto file { dir.path / "cz-crystals" / "mouse.conf" };
    fs::create_directory(file.parent_path());
    int64_t seconds { 1000 };

    const auto write { [&](const char *text)
    {
        std::ofstream { file } << text;
        const timespec times[2] { { ++seconds, 0 }, { seconds, 0 } };
        utimensat(AT_FDCWD, file.c_str(), times, 0);
    } };

    EXPECT_EQ(CZMouseSettings::DoubleClickMs(), CZMouseSettings::DefaultDoubleClickMs);
    write("Speed=3\nDoubleClickMs=700\n");
    EXPECT_EQ(CZMouseSettings::DoubleClickMs(), 700u);
    write("DoubleClickMs=1\n");
    EXPECT_EQ(CZMouseSettings::DoubleClickMs(), 100u);
    write("DoubleClickMs=99999\n");
    EXPECT_EQ(CZMouseSettings::DoubleClickMs(), 5000u);

    CZDoubleClick click;
    EXPECT_FALSE(click.press());
    EXPECT_TRUE(click.press());
    EXPECT_FALSE(click.press()); // The first of the next one
    click.reset();
    EXPECT_FALSE(click.press());

    fs::remove(file);
    EXPECT_EQ(CZMouseSettings::DoubleClickMs(), CZMouseSettings::DefaultDoubleClickMs);
}

/* CZProcess */

TEST(Process, SpawnDetached)
{
    EXPECT_FALSE(CZProcess::SpawnDetached({}));
    EXPECT_FALSE(CZProcess::SpawnDetached({ "" }));

    TempDir dir;
    const auto out { dir.path / "out" };
    const CZSpFd inherited { eventfd(0, 0) }; // Without CLOEXEC
    setenv("CZ_TEST_KEPT", "kept", 1);
    setenv("CZ_TEST_VAR", "old", 1);
    ASSERT_TRUE(CZProcess::SpawnDetached({ "sh", "-c",
        "{ echo \"$CZ_TEST_KEPT $CZ_TEST_VAR $1\"; [ -e /proc/self/fd/" + std::to_string(inherited.get()) + " ] && echo leaked; echo end; } > \"$0.tmp\"; mv \"$0.tmp\" \"$0\"",
        out.string(), "a b" }, { "CZ_TEST_VAR=new", "invalid" }));

    for (int i = 0; i < 1000 && !fs::exists(out); i++)
        std::this_thread::sleep_for(5ms);

    std::ifstream file { out };
    const std::string text { std::istreambuf_iterator<char>(file), {} };
    EXPECT_EQ(text, "kept new a b\nend\n");
}
