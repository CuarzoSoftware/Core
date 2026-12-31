#ifndef CZPATHS_H
#define CZPATHS_H

#include <CZ/Core/Cuarzo.h>
#include <filesystem>
#include <vector>

/**
 * @brief The user's folders, as the XDG Base Directory specification defines them.
 *
 * The environment is read each time. As the specification says, variables with relative paths are
 * ignored. None of the folders is created.
 *
 * @code
 * const auto file { CZPaths::Config() / "my-app" / "settings.conf" };
 * @endcode
 */
class CZ::CZPaths
{
public:
    /// `$HOME`, else the one of the user's account. Empty if there's none.
    static std::filesystem::path Home() noexcept;

    /// `$XDG_CONFIG_HOME`, by default `~/.config`. Empty without a home.
    static std::filesystem::path Config() noexcept;

    /// `$XDG_DATA_HOME`, by default `~/.local/share`. Empty without a home.
    static std::filesystem::path Data() noexcept;

    /// `$XDG_STATE_HOME`, by default `~/.local/state`. Empty without a home.
    static std::filesystem::path State() noexcept;

    /// `$XDG_CACHE_HOME`, by default `~/.cache`. Empty without a home.
    static std::filesystem::path Cache() noexcept;

    /// `$XDG_RUNTIME_DIR`. Empty if it isn't set: there's no default.
    static std::filesystem::path Runtime() noexcept;

    /**
     * @brief Where programs' data is looked for: Data(), then `$XDG_DATA_DIRS` (by default
     *        `/usr/local/share` and `/usr/share`), without repeated ones.
     */
    static std::vector<std::filesystem::path> DataDirs() noexcept;
};

#endif // CZPATHS_H
