#ifndef CZSTRINGUTILS_H
#define CZSTRINGUTILS_H

#include <CZ/Core/Cuarzo.h>
#include <string>
#include <string_view>
#include <vector>

/**
 * @brief String helper functions.
 */
class CZ::CZStringUtils
{
public:
    /**
     * @brief Checks if @p extension appears in a space-separated list of extension names
     *        (e.g. the EGL/GL extension strings).
     *
     * @return `false` if not found or if any argument is `nullptr`.
     */
    static bool CheckExtension(const char *extensions, const char *extension) noexcept;

    /**
     * @brief Returns the part of @p string after the last occurrence of any character in @p sub.
     *
     * @return An empty string if no character of @p sub is found.
     */
    static constexpr std::string SubStrAfterLastOf(const std::string &string, const std::string &sub)
    {
        const size_t pos { string.find_last_of(sub) };
        if (pos == std::string::npos)
            return {};

        return string.substr(pos + 1);
    }

    /// @p text without the @p characters (by default, white space) at its start and end.
    static std::string Trim(std::string_view text, std::string_view characters = " \t\r\n") noexcept;

    /// @p text in lowercase, only the letters A to Z: for names, keys and codes. For searching see Fold().
    static std::string Lower(std::string_view text) noexcept;

    /// @p text in uppercase, only the letters a to z.
    static std::string Upper(std::string_view text) noexcept;

    /**
     * @brief The pieces of @p text between each @p separator.
     *
     * @param skipEmpty Without the empty ones (e.g. for the lists of desktop files, which end in `;`).
     * @return At least one unless @p skipEmpty, but none if @p text is empty.
     */
    static std::vector<std::string> Split(std::string_view text, char separator, bool skipEmpty = false) noexcept;

    /**
     * @brief @p text as it's compared when searching: in lowercase and without accents, so "sofia"
     *        finds "Sofía".
     *
     * Covers the Latin letters up to U+017F (Western and Central European languages), and accents
     * written as characters of their own. The rest is kept as it is. @p text is UTF-8.
     */
    static std::string Fold(std::string_view text) noexcept;

    /// Whether @p text is valid UTF-8.
    static bool IsUtf8(std::string_view text) noexcept;

    /**
     * @brief The length in bytes of the UTF-8 character at @p index of @p text, 0 if it isn't valid.
     *
     * @param index Less than the size of @p text.
     */
    static size_t Utf8Length(std::string_view text, size_t index) noexcept;

    /// A new random UUID, in upper case, e.g. "9F0A5A4E-3C1B-4E0B-8C55-2A8A5B1D7E10".
    static std::string MakeUuid() noexcept;

    /// A size as macOS shows it: "1 byte", "820 KB", "24.3 MB", "1.21 GB" (a KB is 1000 bytes).
    static std::string FormatBytes(UInt64 bytes) noexcept;
};

#endif // CZSTRINGUTILS_H
