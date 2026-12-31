#ifndef CZBASE64_H
#define CZBASE64_H

#include <CZ/Core/Cuarzo.h>
#include <string>
#include <string_view>

/**
 * @brief Binary data as text (RFC 4648).
 */
class CZ::CZBase64
{
public:
    /// Which characters are used.
    enum Alphabet
    {
        Standard, ///< With `+`, `/` and the `=` at the end
        Url       ///< With `-` and `_`, without the `=`: for addresses and file names
    };

    /**
     * @brief @p data as text.
     *
     * @param lineLength If it isn't 0, lines (ended in "\r\n") never have more characters, as emails need.
     */
    static std::string Encode(std::string_view data, Alphabet alphabet = Standard, size_t lineLength = 0) noexcept;

    /**
     * @brief The data @p text has, written with either alphabet.
     *
     * Other characters (e.g. line ends) are skipped. After a `=` it goes on with another piece, as in
     * the emails of programs that join several.
     *
     * @param valid If it isn't nullptr, whether there was nothing but the characters of an alphabet and `=`.
     */
    static std::string Decode(std::string_view text, bool *valid = nullptr) noexcept;
};

#endif // CZBASE64_H
