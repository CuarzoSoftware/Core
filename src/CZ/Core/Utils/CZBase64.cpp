#include <CZ/Core/Utils/CZBase64.h>
#include <algorithm>
#include <array>

using namespace CZ;

static constexpr char StandardChars[] { "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/" };
static constexpr char UrlChars[] { "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_" };

static constexpr std::array<Int8, 256> Values { []{
    std::array<Int8, 256> values {};
    values.fill(-1);

    for (int i = 0; i < 64; i++)
        values[UInt8(StandardChars[i])] = values[UInt8(UrlChars[i])] = Int8(i);

    return values;
}() };

std::string CZBase64::Encode(std::string_view data, Alphabet alphabet, size_t lineLength) noexcept
{
    const char *chars { alphabet == Url ? UrlChars : StandardChars };
    std::string out;
    out.reserve((data.size() + 2) / 3 * 4 + (lineLength ? data.size() * 8 / 3 / std::max<size_t>(lineLength, 4) + 2 : 0));
    size_t line { 0 };

    for (size_t i = 0; i < data.size(); i += 3)
    {
        const size_t left { std::min<size_t>(3, data.size() - i) };
        const UInt32 bits { UInt32(UInt8(data[i])) << 16 | (left > 1 ? UInt32(UInt8(data[i + 1])) << 8 : 0u) | (left > 2 ? UInt32(UInt8(data[i + 2])) : 0u) };

        if (lineLength && line && line + 4 > lineLength)
        {
            out += "\r\n";
            line = 0;
        }

        for (size_t c = 0; c < 4; c++)
            if (c <= left)
                out += chars[bits >> (18 - 6 * c) & 63];
            else if (alphabet == Standard)
                out += '=';

        line += 4;
    }

    return out;
}

std::string CZBase64::Decode(std::string_view text, bool *valid) noexcept
{
    std::string out;
    out.reserve(text.size() * 3 / 4);
    UInt32 bits { 0 };
    int count { 0 };

    if (valid)
        *valid = true;

    for (const char c : text)
    {
        const Int8 value { Values[UInt8(c)] };

        if (value < 0)
        {
            if (valid && (c != '=' || count == 6))
                *valid = false;

            if (c == '=')
                bits = 0, count = 0; // The end (of a piece)

            continue;
        }

        bits = (bits << 6 | UInt32(value)) & 0xFFFFFF;

        if ((count += 6) >= 8)
            out += char(bits >> (count -= 8) & 0xFF);
    }

    // A character on its own isn't even a byte
    if (valid && count == 6)
        *valid = false;

    return out;
}
