#include <CZ/Core/CZFileMonitor.h>
#include <CZ/Core/CZSpFd.h>
#include <CZ/Core/Utils/CZBase64.h>
#include <CZ/Core/Utils/CZFileUtils.h>
#include <CZ/Core/Utils/CZPaths.h>
#include <CZ/Core/Utils/CZProcess.h>
#include <CZ/Core/Utils/CZStringUtils.h>
#include <CZ/Core/Utils/CZRecordFile.h>
#include <gtest/gtest.h>
#include <chrono>
#include <csignal>
#include <sys/resource.h>
#include <sys/stat.h>
#include <thread>
#include <unistd.h>
#include "Loop.h"
#include "TempDir.h"

using namespace CZ;
using namespace std::chrono_literals;
namespace fs = std::filesystem;

/* CZPaths */

TEST(Paths, Defaults)
{
    TempEnv home { "HOME", "/home/x" };
    TempEnv config { "XDG_CONFIG_HOME", nullptr }, data { "XDG_DATA_HOME", "relative" }, state { "XDG_STATE_HOME", "" },
            cache { "XDG_CACHE_HOME", "/c" }, runtime { "XDG_RUNTIME_DIR", nullptr }, dirs { "XDG_DATA_DIRS", nullptr };

    EXPECT_EQ(CZPaths::Home(), "/home/x");
    EXPECT_EQ(CZPaths::Config(), "/home/x/.config");
    EXPECT_EQ(CZPaths::Data(), "/home/x/.local/share");
    EXPECT_EQ(CZPaths::State(), "/home/x/.local/state");
    EXPECT_EQ(CZPaths::Cache(), "/c");
    EXPECT_TRUE(CZPaths::Runtime().empty());
    EXPECT_EQ(CZPaths::DataDirs(), (std::vector<fs::path> { "/home/x/.local/share", "/usr/local/share", "/usr/share" }));
}

TEST(Paths, DataDirs)
{
    TempEnv data { "XDG_DATA_HOME", "/d" }, dirs { "XDG_DATA_DIRS", "/a::b:/a/:/d:/usr/share" };
    EXPECT_EQ(CZPaths::DataDirs(), (std::vector<fs::path> { "/d", "/a", "/usr/share" }));
}

/* CZFileUtils */

static mode_t Mode(const fs::path &path)
{
    struct stat st {};
    EXPECT_EQ(stat(path.c_str(), &st), 0);
    return st.st_mode & 07777;
}

TEST(FileUtils, WriteAndRead)
{
    TempDir dir;
    const auto path { dir.path / "a" / "b.conf" };
    EXPECT_FALSE(CZFileUtils::Read(path));
    ASSERT_TRUE(CZFileUtils::Write(path, "one"));
    EXPECT_EQ(CZFileUtils::Read(path), "one");

    std::string large(3000000, 'x');
    large[5] = '\0';
    ASSERT_TRUE(CZFileUtils::Write(path, large, { .sync = true }));
    EXPECT_EQ(CZFileUtils::Read(path), large);
    ASSERT_TRUE(CZFileUtils::Write(path, ""));
    EXPECT_EQ(CZFileUtils::Read(path), "");

    // Nothing written aside is left
    EXPECT_EQ(std::distance(fs::directory_iterator(path.parent_path()), {}), 1);
}

TEST(FileUtils, Permissions)
{
    TempDir dir;
    const auto path { dir.path / "secret" };
    ASSERT_TRUE(CZFileUtils::Write(path, "1", { .mode = 0600 }));
    EXPECT_EQ(Mode(path), 0600u);
    ASSERT_TRUE(CZFileUtils::Write(path, "2")); // Kept
    EXPECT_EQ(Mode(path), 0600u);
    ASSERT_TRUE(CZFileUtils::Write(path, "3", { .mode = 0644 }));
    EXPECT_EQ(Mode(path), 0644u);
}

TEST(FileUtils, FailureKeepsThePreviousOne)
{
    // A folder with its name
    TempDir dir;
    std::string error;
    fs::create_directories(dir.path / "folder" / "x");
    EXPECT_FALSE(CZFileUtils::Write(dir.path / "folder", "1", {}, &error));
    EXPECT_FALSE(error.empty());
    EXPECT_TRUE(fs::exists(dir.path / "folder" / "x"));
    EXPECT_EQ(std::distance(fs::directory_iterator(dir.path), {}), 1);

    // Its folder can't be made
    ASSERT_TRUE(CZFileUtils::Write(dir.path / "file", "kept"));
    EXPECT_FALSE(CZFileUtils::Write(dir.path / "file" / "y", "1", {}, &error));
    EXPECT_EQ(CZFileUtils::Read(dir.path / "file"), "kept");
    EXPECT_FALSE(CZFileUtils::Write({}, "1"));
    EXPECT_FALSE(CZFileUtils::Read(dir.path));
}

// The biggest file allowed is smaller than what's written, as with a full disk
TEST(FileUtils, FullDisk)
{
    TempDir dir;
    const auto path { dir.path / "x" };
    ASSERT_TRUE(CZFileUtils::Write(path, "kept"));

    const auto write { [&]{
        signal(SIGXFSZ, SIG_IGN);
        const rlimit limit { 1000, 1000 };
        setrlimit(RLIMIT_FSIZE, &limit);
        _exit(CZFileUtils::Write(path, std::string(5000, 'x')) ? 1 : 0);
    } };
    EXPECT_EXIT(write(), testing::ExitedWithCode(0), "");

    EXPECT_EQ(CZFileUtils::Read(path), "kept");
    EXPECT_EQ(std::distance(fs::directory_iterator(dir.path), {}), 1);
}

TEST(FileUtils, ReadAll)
{
    int fds[2];
    ASSERT_EQ(pipe(fds), 0);
    CZSpFd in { fds[0] };
    const std::string text(200000, 'y');
    std::thread writer { [&]{
        CZSpFd out { fds[1] };
        size_t done { 0 };

        while (done < text.size())
            done += size_t(std::max<ssize_t>(0, write(out.get(), text.data() + done, text.size() - done)));
    } };

    bool complete { false };
    EXPECT_EQ(CZFileUtils::ReadAll(in.get(), 5000, &complete), text);
    EXPECT_TRUE(complete);
    writer.join();

    // Who never closes it
    ASSERT_EQ(pipe(fds), 0);
    CZSpFd in2 { fds[0] }, out2 { fds[1] };
    ASSERT_EQ(write(out2.get(), "ab", 2), 2);
    const auto start { std::chrono::steady_clock::now() };
    EXPECT_EQ(CZFileUtils::ReadAll(in2.get(), 50, &complete), "ab");
    EXPECT_FALSE(complete);
    EXPECT_LT(std::chrono::steady_clock::now() - start, 2s);
}

/* CZStringUtils */

TEST(StringUtils, TrimAndCase)
{
    EXPECT_EQ(CZStringUtils::Trim(" \t a b\r\n"), "a b");
    EXPECT_EQ(CZStringUtils::Trim(" \n"), "");
    EXPECT_EQ(CZStringUtils::Trim("\"x\"", "\""), "x");
    EXPECT_EQ(CZStringUtils::Lower("ABCxyz É[@"), "abcxyz É[@");
    EXPECT_EQ(CZStringUtils::Upper("abcXYZ é{`"), "ABCXYZ é{`");
}

TEST(StringUtils, Split)
{
    using List = std::vector<std::string>;
    EXPECT_EQ(CZStringUtils::Split("a,b", ','), (List { "a", "b" }));
    EXPECT_EQ(CZStringUtils::Split(",a,,", ','), (List { "", "a", "", "" }));
    EXPECT_EQ(CZStringUtils::Split("a", ','), (List { "a" }));
    EXPECT_TRUE(CZStringUtils::Split("", ',').empty());
    EXPECT_EQ(CZStringUtils::Split(";a;;b;", ';', true), (List { "a", "b" }));
    EXPECT_TRUE(CZStringUtils::Split(";", ';', true).empty());
}

TEST(StringUtils, Fold)
{
    EXPECT_EQ(CZStringUtils::Fold("Sofía ÑANDÚ Çelik"), "sofia nandu celik");
    EXPECT_EQ(CZStringUtils::Fold("Łódź Žižek ŐŰ"), "lodz zizek ou");
    EXPECT_EQ(CZStringUtils::Fold("e\u0301A"), "ea"); // An accent on its own
    EXPECT_EQ(CZStringUtils::Fold("日本 Ж"), "日本 Ж");
    EXPECT_EQ(CZStringUtils::Fold("a\xC3"), "a\xC3"); // Cut
}

TEST(StringUtils, Utf8)
{
    EXPECT_TRUE(CZStringUtils::IsUtf8("aé日😀"));
    EXPECT_FALSE(CZStringUtils::IsUtf8("\xE9 latin"));
    EXPECT_FALSE(CZStringUtils::IsUtf8("\xC0\xAF"));         // Longer than needed
    EXPECT_FALSE(CZStringUtils::IsUtf8("\xE0\x80\xAF"));
    EXPECT_FALSE(CZStringUtils::IsUtf8("\xED\xA0\x80"));     // A surrogate
    EXPECT_FALSE(CZStringUtils::IsUtf8("\xF4\x90\x80\x80")); // After the last one
    EXPECT_FALSE(CZStringUtils::IsUtf8("\xE6\x97"));         // Cut
    EXPECT_EQ(CZStringUtils::Utf8Length("aé日😀", 1), 2u);
    EXPECT_EQ(CZStringUtils::Utf8Length("aé日😀", 6), 4u);
}

TEST(StringUtils, FormatBytes)
{
    EXPECT_EQ(CZStringUtils::FormatBytes(0), "0 bytes");
    EXPECT_EQ(CZStringUtils::FormatBytes(1), "1 byte");
    EXPECT_EQ(CZStringUtils::FormatBytes(999), "999 bytes");
    EXPECT_EQ(CZStringUtils::FormatBytes(1000), "1 KB");
    EXPECT_EQ(CZStringUtils::FormatBytes(820400), "820 KB");
    EXPECT_EQ(CZStringUtils::FormatBytes(999600), "1 MB");
    EXPECT_EQ(CZStringUtils::FormatBytes(24300000), "24.3 MB");
    EXPECT_EQ(CZStringUtils::FormatBytes(100000000), "100 MB");
    EXPECT_EQ(CZStringUtils::FormatBytes(999960000), "1 GB");
    EXPECT_EQ(CZStringUtils::FormatBytes(1210000000), "1.21 GB");
    EXPECT_EQ(CZStringUtils::FormatBytes(1500000000000), "1.5 TB");
    EXPECT_EQ(CZStringUtils::FormatBytes(UINT64_MAX), "18.45 EB");
}

/* CZBase64 */

TEST(Base64, BothWays)
{
    const std::pair<const char*, const char*> known[] { { "", "" }, { "f", "Zg==" }, { "fo", "Zm8=" }, { "foo", "Zm9v" }, { "foob", "Zm9vYg==" } };

    for (const auto &[plain, encoded] : known)
    {
        bool valid { false };
        EXPECT_EQ(CZBase64::Encode(plain), encoded);
        EXPECT_EQ(CZBase64::Decode(encoded, &valid), plain);
        EXPECT_TRUE(valid);
    }

    std::string all;
    for (int i = 0; i < 1000; i++) all += char(i * 7);
    EXPECT_EQ(CZBase64::Decode(CZBase64::Encode(all)), all);
    EXPECT_EQ(CZBase64::Decode(CZBase64::Encode(all, CZBase64::Alphabet::Url)), all);
    EXPECT_EQ(CZBase64::Decode(CZBase64::Encode(all, CZBase64::Alphabet::Standard, 76)), all);
    EXPECT_EQ(CZBase64::Encode("\xfb\xff"), "+/8=");
    EXPECT_EQ(CZBase64::Encode("\xfb\xff", CZBase64::Alphabet::Url), "-_8");
}

TEST(Base64, Invalid)
{
    bool valid { true };
    EXPECT_EQ(CZBase64::Decode("Zm9v*Zm9v", &valid), "foofoo");
    EXPECT_FALSE(valid);
    CZBase64::Decode("Zm9vY", &valid); // One left
    EXPECT_FALSE(valid);
}

/* CZProcess */

TEST(ProcessRun, Output)
{
    const auto r { CZProcess::Run({ "sh", "-c", "echo $X; echo no >&2; cat; exit 3" }, { "X=hello" }) };
    EXPECT_EQ(r.output, "hello\n");
    EXPECT_EQ(r.status, 3);
    EXPECT_FALSE(r.ok());
    EXPECT_TRUE(CZProcess::Run({ "true" }).ok());
    EXPECT_EQ(CZProcess::Run({ "cz-this-does-not-exist" }).status, -1);
    EXPECT_EQ(CZProcess::Run({}).status, -1);
    EXPECT_EQ(CZProcess::Run({ "sh", "-c", "kill -9 $$" }).status, -1);
    EXPECT_EQ(CZProcess::Run({ "head", "-c", "300000", "/dev/zero" }).output.size(), 300000u);
}

TEST(ProcessRun, Timeout)
{
    const auto start { std::chrono::steady_clock::now() };
    EXPECT_EQ(CZProcess::Run({ "sh", "-c", "echo a; sleep 20" }, {}, 100).status, -1);       // Its output open
    EXPECT_EQ(CZProcess::Run({ "sh", "-c", "exec >&-; sleep 20" }, {}, 100).status, -1);     // Closed
    EXPECT_LT(std::chrono::steady_clock::now() - start, 5s);
    EXPECT_TRUE(CZProcess::Run({ "sh", "-c", "exec >&-; sleep 0.05" }, {}, 5000).ok());
}

TEST(ProcessRun, Find)
{
    TempDir dir;
    CZFileUtils::Write(dir.path / "tool", "#!/bin/sh\n", { .mode = 0755 });
    CZFileUtils::Write(dir.path / "text", "", { .mode = 0644 });
    fs::create_directory(dir.path / "folder");
    TempEnv path { "PATH", ("/nowhere:" + dir.path.string()).c_str() };
    EXPECT_EQ(CZProcess::Find("tool"), (dir.path / "tool").string());
    EXPECT_EQ(CZProcess::Find((dir.path / "tool").string()), (dir.path / "tool").string());
    EXPECT_EQ(CZProcess::Find("text"), "");
    EXPECT_EQ(CZProcess::Find("folder"), "");
    EXPECT_EQ(CZProcess::Find(""), "");
}

/* CZFileMonitor */

namespace { using FileMonitor = LoopTest; }

TEST_F(FileMonitor, File)
{
    TempDir dir;
    const auto path { dir.path / "new" / "x.conf" };
    int calls { 0 };
    CZFileMonitor monitor { path, [&](CZFileMonitor *m){ EXPECT_EQ(m->path(), path); calls++; }, 20 };
    EXPECT_TRUE(monitor.watching()); // Its folder was made
    EXPECT_FALSE(monitor.watchesDirectory());

    // Many changes in a row: once
    for (int i = 0; i < 5; i++)
        ASSERT_TRUE(CZFileUtils::Write(path, std::to_string(i)));

    EXPECT_TRUE(waitFor([&]{ return calls > 0; }));
    spin(80ms);
    EXPECT_EQ(calls, 1);

    CZFileUtils::Write(dir.path / "new" / "other.conf", "1");
    spin(80ms);
    EXPECT_EQ(calls, 1);

    fs::remove(path);
    EXPECT_TRUE(waitFor([&]{ return calls == 2; }));
}

TEST_F(FileMonitor, Directory)
{
    TempDir dir;
    int calls { 0 };
    CZFileMonitor monitor { dir.path, [&](CZFileMonitor*){ calls++; }, 10 };
    EXPECT_TRUE(monitor.watchesDirectory());
    monitor.setFilter([](std::string_view name){ return !name.ends_with(".part"); });
    CZFileUtils::Write(dir.path / "a.part", "1");
    // What's written aside has another name
    monitor.setFilter([](std::string_view name){ return !name.ends_with(".part") && !name.ends_with(".tmp"); });
    spin(60ms);
    EXPECT_EQ(calls, 0);
    CZFileUtils::Write(dir.path / "a", "1");
    EXPECT_TRUE(waitFor([&]{ return calls == 1; }));
}

TEST_F(FileMonitor, DestroyedInItsCallback)
{
    TempDir dir;
    std::unique_ptr<CZFileMonitor> monitor;
    bool called { false };
    monitor = std::make_unique<CZFileMonitor>(dir.path / "x", [&](CZFileMonitor*){ called = true; monitor.reset(); }, 0);
    CZFileUtils::Write(dir.path / "x", "1");
    EXPECT_TRUE(waitFor([&]{ return called; }));
    EXPECT_FALSE(monitor);
}

TEST(StringUtils, MakeUuid)
{
    const std::string a { CZStringUtils::MakeUuid() }, b { CZStringUtils::MakeUuid() };
    ASSERT_EQ(a.size(), 36u);
    EXPECT_NE(a, b);
    EXPECT_EQ(a[14], '4');
    EXPECT_EQ(CZStringUtils::Split(a, '-').size(), 5u);
    EXPECT_EQ(a.find_first_not_of("0123456789ABCDEF-"), std::string::npos);
}

TEST(RecordFile, KeepsValuesAsTheyAre)
{
    TempDir dir;
    const std::string odd { " a=b\\n\r\n[c]\\ " };
    ASSERT_TRUE(CZFileUtils::Write(dir.path / "f", "# Comment\n[one]\nkey=" + CZRecordFile::Escape(odd) + "\nkey=2\n\n[one]\n[two]\nempty="));

    std::string read;
    std::vector<std::string> values;
    EXPECT_TRUE(CZRecordFile::Read(dir.path / "f", [&](const std::string &section){ read += "[" + section + "]"; },
        [&](const std::string &key, const std::string &value){ read += key; values.push_back(value); }));
    EXPECT_EQ(read, "[one]keykey[one][two]empty");
    EXPECT_EQ(values, (std::vector<std::string> { odd, "2", "" }));
    EXPECT_FALSE(CZRecordFile::Read(dir.path / "none", [](const std::string &){}, [](const std::string &, const std::string &){}));
}
