#include <CZ/Core/Utils/CZPaths.h>
#include <CZ/Core/Utils/CZStringUtils.h>
#include <algorithm>
#include <cstdlib>
#include <pwd.h>
#include <unistd.h>

using namespace CZ;
namespace fs = std::filesystem;

static fs::path Absolute(const char *variable) noexcept
{
    const char *value { getenv(variable) };
    return value && value[0] == '/' ? fs::path(value) : fs::path();
}

static fs::path InHome(const char *variable, const char *fallback) noexcept
{
    if (fs::path path { Absolute(variable) }; !path.empty())
        return path;

    const fs::path home { CZPaths::Home() };
    return home.empty() ? fs::path() : home / fallback;
}

fs::path CZPaths::Home() noexcept
{
    if (fs::path home { Absolute("HOME") }; !home.empty())
        return home;

    // Reentrant: it may be called from any thread
    passwd entry {}, *found {};
    char buffer[4096];

    if (getpwuid_r(getuid(), &entry, buffer, sizeof(buffer), &found) == 0 && found && found->pw_dir && found->pw_dir[0] == '/')
        return found->pw_dir;

    return {};
}

fs::path CZPaths::Config() noexcept { return InHome("XDG_CONFIG_HOME", ".config"); }
fs::path CZPaths::Data() noexcept { return InHome("XDG_DATA_HOME", ".local/share"); }
fs::path CZPaths::State() noexcept { return InHome("XDG_STATE_HOME", ".local/state"); }
fs::path CZPaths::Cache() noexcept { return InHome("XDG_CACHE_HOME", ".cache"); }
fs::path CZPaths::Runtime() noexcept { return Absolute("XDG_RUNTIME_DIR"); }

std::vector<fs::path> CZPaths::DataDirs() noexcept
{
    std::vector<fs::path> dirs;
    const auto add { [&dirs](fs::path dir) {
        // Without the last '/', so the same one isn't there twice
        if (dir = dir.lexically_normal(); !dir.has_filename() && dir.has_relative_path())
            dir = dir.parent_path();

        if (dir.is_absolute() && std::find(dirs.begin(), dirs.end(), dir) == dirs.end())
            dirs.push_back(std::move(dir));
    } };

    add(Data());
    const char *list { getenv("XDG_DATA_DIRS") };

    for (const std::string &dir : CZStringUtils::Split(list && list[0] ? list : "/usr/local/share:/usr/share", ':'))
        add(dir);

    return dirs;
}
