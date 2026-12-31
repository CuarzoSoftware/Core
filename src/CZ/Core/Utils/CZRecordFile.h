#ifndef CZ_CZRECORDFILE_H
#define CZ_CZRECORDFILE_H

#include <CZ/Core/Cuarzo.h>
#include <filesystem>
#include <functional>
#include <string>
#include <string_view>

/**
 * @brief Files with an app's data as text: a `[section]` line starts each record, then come its `key=value` lines.
 *
 * Many records may have the same section, and a record many values with the same key. Unlike in CZConfigFile, values
 * are kept exactly as they are, also with line breaks: write them with Escape(). Empty lines, and those starting with
 * `#`, are skipped.
 *
 * @code
 * std::string out;
 *
 * for (const Note &note : notes)
 *     out += "[note]\ntext=" + CZRecordFile::Escape(note.text) + "\n";
 *
 * CZFileUtils::Write(path, out);
 *
 * CZRecordFile::Read(path, [&](const std::string &){ notes.emplace_back(); }, [&](const std::string &key, const std::string &value) {
 *     if (key == "text" && !notes.empty())
 *         notes.back().text = value;
 * });
 * @endcode
 */
class CZ::CZRecordFile
{
public:
    /// Called when a record starts.
    using Section = std::function<void(const std::string &section)>;

    /// Called for each value, after its record's Section (or before any, if the file starts with values).
    using Value = std::function<void(const std::string &key, const std::string &value)>;

    /// @return false if it can't be read (e.g. it doesn't exist).
    static bool Read(const std::filesystem::path &path, const Section &section, const Value &value) noexcept;

    /// @p value in one line, to be written.
    static std::string Escape(std::string_view value) noexcept;

    /// The value Escape() made @p text from.
    static std::string Unescape(std::string_view text) noexcept;
};

#endif // CZ_CZRECORDFILE_H
