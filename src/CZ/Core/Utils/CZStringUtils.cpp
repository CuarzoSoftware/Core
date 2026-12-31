#include <CZ/Core/Utils/CZStringUtils.h>
#include <random>
#include <cstdio>
#include <cstring>
#include <iterator>

using namespace CZ;

bool CZStringUtils::CheckExtension(const char *extensions, const char *extension) noexcept
{
    if (!extensions || !extension)
        return false;

    size_t extlen = strlen(extension);
    const char *end = extensions + strlen(extensions);

    while (extensions < end)
    {
        if (*extensions == ' ')
        {
            extensions++;
            continue;
        }

        size_t n = strcspn(extensions, " ");

        if (n == extlen && strncmp(extension, extensions, n) == 0)
            return true;

        extensions += n;
    }

    return false;
}

std::string CZStringUtils::Trim(std::string_view text, std::string_view characters) noexcept
{
    const auto from { text.find_first_not_of(characters) };
    return from == std::string_view::npos ? std::string() : std::string(text.substr(from, text.find_last_not_of(characters) - from + 1));
}

std::string CZStringUtils::Lower(std::string_view text) noexcept
{
    std::string out { text };

    for (char &c : out)
        if (c >= 'A' && c <= 'Z')
            c = char(c + ('a' - 'A'));

    return out;
}

std::string CZStringUtils::Upper(std::string_view text) noexcept
{
    std::string out { text };

    for (char &c : out)
        if (c >= 'a' && c <= 'z')
            c = char(c - ('a' - 'A'));

    return out;
}

std::vector<std::string> CZStringUtils::Split(std::string_view text, char separator, bool skipEmpty) noexcept
{
    std::vector<std::string> out;

    if (text.empty())
        return out;

    while (true)
    {
        const auto end { text.find(separator) };

        if (end != 0 && !text.empty())
            out.emplace_back(text.substr(0, end));
        else if (!skipEmpty)
            out.emplace_back();

        if (end == std::string_view::npos)
            return out;

        text.remove_prefix(end + 1);
    }
}

std::string CZStringUtils::Fold(std::string_view text) noexcept
{
    // U+00C0 to U+017F, without their accents
    static constexpr std::string_view plain {
        "aaaaaaaceeeeiiiidnooooo*ouuuuytsaaaaaaaceeeeiiiidnooooo/ouuuuyty"
        "aaaaaaccccccccddddeeeeeeeeeegggggggghhhhiiiiiiiiiiiijjkkklllllll"
        "lllnnnnnnnnnoooooooorrrrrrssssssssttttttuuuuuuuuuuuuwwyyyzzzzzzs" };
    static_assert(plain.size() == 0x180 - 0xC0);

    std::string out;
    out.reserve(text.size());

    for (size_t i = 0; i < text.size(); i++)
    {
        const UInt8 c { UInt8(text[i]) };
        const bool more { i + 1 < text.size() };

        if (c < 0x80)
            out += char(c >= 'A' && c <= 'Z' ? c + 32 : c);
        else if (c >= 0xC3 && c <= 0xC5 && more)
            out += plain[(UInt32(c & 0x1F) << 6 | (UInt8(text[++i]) & 0x3F)) - 0xC0];
        else if (more && (c == 0xCC || (c == 0xCD && UInt8(text[i + 1]) < 0xB0)))
            i++; // An accent on its own (U+0300 to U+036F), after its letter
        else
            out += char(c);
    }

    return out;
}

size_t CZStringUtils::Utf8Length(std::string_view text, size_t index) noexcept
{
    const UInt8 c { UInt8(text[index]) };

    if (c < 0x80)
        return 1;

    const size_t n { c >= 0xF0 && c < 0xF5 ? 4u : c >= 0xE0 && c < 0xF0 ? 3u : c >= 0xC2 && c < 0xE0 ? 2u : 0u };

    if (n == 0 || index + n > text.size())
        return 0;

    for (size_t k = 1; k < n; k++)
        if ((UInt8(text[index + k]) & 0xC0) != 0x80)
            return 0;

    // Longer than needed, surrogates, and those after U+10FFFF
    const UInt8 second { UInt8(text[index + 1]) };
    return (c == 0xE0 && second < 0xA0) || (c == 0xED && second >= 0xA0) || (c == 0xF0 && second < 0x90) || (c == 0xF4 && second >= 0x90) ? 0 : n;
}

bool CZStringUtils::IsUtf8(std::string_view text) noexcept
{
    for (size_t i = 0; i < text.size(); )
        if (const size_t n { Utf8Length(text, i) })
            i += n;
        else
            return false;

    return true;
}

std::string CZStringUtils::FormatBytes(UInt64 bytes) noexcept
{
    static constexpr const char *units[] { "KB", "MB", "GB", "TB", "PB", "EB" };

    if (bytes < 1000)
        return std::to_string(bytes) + (bytes == 1 ? " byte" : " bytes");

    double value { double(bytes) / 1000. };
    size_t unit { 0 };

    // Decimals: none for KB, one for MB, two from GB on. What would be rounded to 1000 is 1 of the next one
    while (value >= (unit == 0 ? 999.5 : unit == 1 ? 999.95 : 999.995) && unit + 1 < std::size(units))
    {
        value /= 1000.;
        unit++;
    }

    char text[32];
    snprintf(text, sizeof(text), "%.*f", int(unit < 2 ? unit : 2), value);
    std::string out { text };

    // 2.0 is 2. The separator may be another character, but never a digit
    if (unit > 0)
    {
        while (out.back() == '0')
            out.pop_back();

        if (out.back() < '0' || out.back() > '9')
            out.pop_back();
    }

    return out + " " + units[unit];
}

std::string CZStringUtils::MakeUuid() noexcept
{
    static constexpr char hex[] { "0123456789ABCDEF" };
    std::random_device random;
    std::string uuid;

    for (int i = 0; i < 16; i++)
    {
        auto byte { static_cast<unsigned char>(random()) };

        if (i == 6)
            byte = (byte & 0x0F) | 0x40; // Version 4: random
        else if (i == 8)
            byte = (byte & 0x3F) | 0x80;

        if (i == 4 || i == 6 || i == 8 || i == 10)
            uuid += '-';

        uuid += hex[byte >> 4];
        uuid += hex[byte & 15];
    }

    return uuid;
}
