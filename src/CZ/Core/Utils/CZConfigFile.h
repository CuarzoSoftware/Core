#ifndef CZCONFIGFILE_H
#define CZCONFIGFILE_H

#include <CZ/Core/Cuarzo.h>
#include <algorithm>
#include <charconv>
#include <filesystem>
#include <functional>
#include <string>
#include <string_view>

/**
 * @brief Reads the settings files of Cuarzo's programs: lines with `Key=value`, in `[Group]`s.
 *
 * Empty lines, and those starting with `#` or `;`, are skipped. The space around groups, keys and
 * values doesn't count. To write them, see CZFileUtils::Write().
 *
 * @code
 * CZConfigFile::Read(CZConfigFile::Path("my-app", "settings.conf"), [&](std::string_view group, std::string_view key, const std::string &value) {
 *     if (key == "ShowToolbar")
 *         showToolbar = CZConfigFile::Bool(value);
 * });
 * @endcode
 */
class CZ::CZConfigFile
{
public:
    /// Called for each value, in order. @p group is empty before the first one.
    using Entry = std::function<void(std::string_view group, std::string_view key, const std::string &value)>;

    /// Which `=` of a line separates the key from the value, if there are many.
    enum class Separator
    {
        First,
        Last ///< For keys that may have it
    };

    /// @return false if it can't be read (e.g. it doesn't exist).
    static bool Read(const std::filesystem::path &path, const Entry &entry, Separator separator = Separator::First) noexcept;

    /// As Read(), but the content is @p text.
    static void Parse(std::string_view text, const Entry &entry, Separator separator = Separator::First) noexcept;

    /// The file @p name of the folder @p app in CZPaths::Config(). Empty without a home.
    static std::filesystem::path Path(std::string_view app, std::string_view name) noexcept;

    /// Whether @p value is `true`, `1` or `yes`.
    static bool Bool(std::string_view value) noexcept { return value == "true" || value == "1" || value == "yes"; }

    /// `true` or `false`.
    static const char *Text(bool value) noexcept { return value ? "true" : "false"; }

    /**
     * @brief The number @p value starts with, between @p min and @p max.
     *
     * Decimals are always written with a point, whatever the locale is.
     *
     * @param fallback Returned if it isn't a number.
     */
    template<class T>
    static T Number(std::string_view value, T min, T max, T fallback) noexcept
    {
        if (value.starts_with('+'))
            value.remove_prefix(1);

        T number {};
        const auto result { std::from_chars(value.data(), value.data() + value.size(), number) };

        if (result.ec != std::errc() || number != number)
            return fallback;

        return std::clamp(number, min, max);
    }
};

#endif // CZCONFIGFILE_H
