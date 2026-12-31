#include "Loop.h"
#include <CZ/Core/CZKeymap.h>
#include <CZ/Core/Events/CZKeyboardKeyEvent.h>
#include <linux/input-event-codes.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>

using namespace CZ;

static std::shared_ptr<CZKeymap> Make(const char *layout, const char *variant = "", const char *options = "")
{
    return CZKeymap::MakeServer({ .rules = "evdev", .model = "pc105", .layout = layout, .variant = variant, .options = options });
}

static CZKeyboardKeyEvent Feed(CZKeymap &keymap, UInt32 code, bool pressed)
{
    CZKeyboardKeyEvent e;
    e.code = code;
    e.isPressed = pressed;
    keymap.feed(e);
    return e;
}

static CZKeyboardKeyEvent Press(CZKeymap &keymap, UInt32 code)
{
    const auto e { Feed(keymap, code, true) };
    Feed(keymap, code, false);
    return e;
}

static std::string Text(int fd, size_t size)
{
    std::string text(size, '\0');
    EXPECT_EQ(pread(fd, text.data(), size, 0), ssize_t(size));
    return text;
}

TEST(Keymap, KeysTextAndModifiers)
{
    auto keymap { Make("us") };
    ASSERT_NE(keymap, nullptr);
    EXPECT_FALSE(keymap->isClient());

    auto e { Feed(*keymap, KEY_A, true) };
    EXPECT_EQ(e.symbol, UInt32(XKB_KEY_a));
    EXPECT_EQ(e.utf8, "a");
    EXPECT_TRUE(keymap->pressedKeys().contains(KEY_A));

    // Again without releasing it: ignored
    EXPECT_EQ(Feed(*keymap, KEY_A, true).utf8, "");
    Feed(*keymap, KEY_A, false);
    EXPECT_TRUE(keymap->pressedKeys().empty());
    EXPECT_EQ(Feed(*keymap, KEY_A, false).utf8, "");

    Feed(*keymap, KEY_LEFTSHIFT, true);
    EXPECT_TRUE(keymap->shift());
    EXPECT_NE(keymap->modifiers().depressed, 0u);
    EXPECT_EQ(Press(*keymap, KEY_A).utf8, "A");
    EXPECT_EQ(Press(*keymap, KEY_1).utf8, "!");
    EXPECT_EQ(keymap->baseKeysym(KEY_1), UInt32(XKB_KEY_1));
    EXPECT_EQ(keymap->baseKeysym(KEY_A), UInt32(XKB_KEY_a));
    Feed(*keymap, KEY_LEFTSHIFT, false);
    EXPECT_FALSE(keymap->shift());
    EXPECT_EQ(keymap->modifiers(), CZKeyModifiers {});

    // Locked, not held
    Press(*keymap, KEY_CAPSLOCK);
    EXPECT_NE(keymap->modifiers().locked, 0u);
    EXPECT_FALSE(keymap->shift());
    EXPECT_EQ(Press(*keymap, KEY_A).utf8, "A");

    for (const auto &[code, held] : { std::pair { KEY_LEFTCTRL, &CZKeymap::ctrl }, { KEY_LEFTALT, &CZKeymap::alt }, { KEY_LEFTMETA, &CZKeymap::super } })
    {
        Feed(*keymap, code, true);
        EXPECT_TRUE((keymap.get()->*held)());
        Feed(*keymap, code, false);
        EXPECT_FALSE((keymap.get()->*held)());
    }
}

TEST(Keymap, InvalidLayout)
{
    EXPECT_EQ(Make("not-a-layout"), nullptr);
}

TEST(Keymap, EmojiShortcutKeepsTheLayout)
{
    auto keymap { Make("us,es", "", "grp:win_space_toggle") };
    ASSERT_NE(keymap, nullptr);
    Feed(*keymap, KEY_LEFTCTRL, true);
    Feed(*keymap, KEY_LEFTMETA, true);
    Press(*keymap, KEY_SPACE);
    EXPECT_EQ(keymap->modifiers().group, 0u);
    Feed(*keymap, KEY_LEFTCTRL, false);
    Press(*keymap, KEY_SPACE);
    EXPECT_EQ(keymap->modifiers().group, 1u);
}

TEST(Keymap, DeadKeys)
{
    setenv("LC_ALL", "en_US.UTF-8", 1);
    auto keymap { Make("us", "intl") };
    unsetenv("LC_ALL");
    ASSERT_NE(keymap, nullptr);

    if (!keymap->composeState())
        GTEST_SKIP() << "No compose tables";

    auto e { Press(*keymap, KEY_APOSTROPHE) };
    EXPECT_EQ(e.composeStatus, XKB_COMPOSE_COMPOSING);
    EXPECT_EQ(e.utf8, "");
    e = Press(*keymap, KEY_E);
    EXPECT_EQ(e.composeStatus, XKB_COMPOSE_COMPOSED);
    EXPECT_EQ(e.utf8, "é");
    EXPECT_EQ(Press(*keymap, KEY_E).utf8, "e");
}

TEST(Keymap, SharedWithClients)
{
    auto server { Make("us") };
    ASSERT_NE(server, nullptr);

    // Null terminated (Wayland's xkb_v1 format), as clients take it for a string
    const std::string text { Text(server->fd(), server->size()) };
    EXPECT_EQ(text.back(), '\0');
    EXPECT_EQ(text.find('\0'), text.size() - 1);
    // They can't change it
    EXPECT_EQ(mmap(nullptr, server->size(), PROT_READ | PROT_WRITE, MAP_SHARED, server->fd(), 0), MAP_FAILED);

    auto client { CZKeymap::MakeClient(server->fd(), server->size()) };
    ASSERT_NE(client, nullptr);
    EXPECT_TRUE(client->isClient());
    EXPECT_EQ(client->fd(), -1);

    // Only the server changes its modifiers
    Feed(*client, KEY_LEFTSHIFT, true);
    EXPECT_FALSE(client->shift());
    Feed(*server, KEY_LEFTSHIFT, true);
    const auto &mods { server->modifiers() };
    client->updateModifiers(mods.depressed, mods.latched, mods.locked, mods.group);
    EXPECT_TRUE(client->shift());
    EXPECT_EQ(Press(*client, KEY_A).utf8, "A");
    server->updateModifiers(0, 0, 0, 0);
    EXPECT_TRUE(server->shift());
}

// Filling its pages to the last byte: what follows isn't the client's
TEST(Keymap, ClientWithoutNullTerminator)
{
    auto server { Make("us") };
    ASSERT_NE(server, nullptr);
    const size_t page { size_t(sysconf(_SC_PAGESIZE)) };
    std::string text { Text(server->fd(), server->size()).c_str() };
    text.resize((text.size() / page + 1) * page, '\n');
    const int fd { memfd_create("keymap", MFD_CLOEXEC) };
    ASSERT_EQ(write(fd, text.data(), text.size()), ssize_t(text.size()));

    // Garbage after it, where the next maps go
    char *area { static_cast<char*>(mmap(nullptr, text.size() + page, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0)) };
    memset(area, '#', text.size() + page);
    memset(area + text.size(), '}', page);
    munmap(area, text.size());

    auto client { CZKeymap::MakeClient(fd, text.size()) };
    EXPECT_NE(client, nullptr);
    munmap(area + text.size(), page);
    EXPECT_EQ(CZKeymap::MakeClient(-1, 10), nullptr);
    EXPECT_EQ(ftruncate(fd, 0), 0);
    EXPECT_EQ(write(fd, "nonsense", 8), 8);
    close(fd);
}

TEST(Keymap, RepeatInfo)
{
    auto keymap { Make("us") };
    ASSERT_NE(keymap, nullptr);
    CZObject owner;
    int changes { 0 };
    keymap->onRepeatInfoChanged.subscribe(&owner, [&]{ changes++; });
    keymap->setRepeatInfo(keymap->repeatDelayMs(), keymap->repeatRateMs());
    EXPECT_EQ(changes, 0);
    keymap->setRepeatInfo(-5, -5);
    EXPECT_EQ(changes, 1);
    EXPECT_EQ(keymap->repeatDelayMs(), 0);
    EXPECT_EQ(keymap->repeatRateMs(), 0);
}

using CoreKeymap = LoopTest;

TEST_F(CoreKeymap, CurrentOne)
{
    ASSERT_NE(core->keymap(), nullptr); // A default one
    CZObject owner;
    int changes { 0 };
    core->onKeymapChanged.subscribe(&owner, [&]{ changes++; });
    core->setKeymap(core->keymap());
    EXPECT_EQ(changes, 0);
    core->setKeymap(Make("us"));
    EXPECT_EQ(changes, 1);
    EXPECT_FALSE(CZKeymap::CtrlHeld());
    Feed(*core->keymap(), KEY_LEFTCTRL, true);
    EXPECT_TRUE(CZKeymap::CtrlHeld());
}
