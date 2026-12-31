#include <CZ/Core/Utils/CZRecordFile.h>
#include <CZ/Core/Utils/CZFileUtils.h>

using namespace CZ;

bool CZRecordFile::Read(const std::filesystem::path &path, const Section &section, const Value &value) noexcept
{
    const auto text { CZFileUtils::Read(path) };

    if (!text)
        return false;

    std::string_view rest { *text };

    while (!rest.empty())
    {
        const auto end { rest.find('\n') };
        const std::string_view line { rest.substr(0, end) };
        rest.remove_prefix(end == std::string_view::npos ? rest.size() : end + 1);

        if (line.empty() || line[0] == '#')
            continue;

        if (line[0] == '[' && line.back() == ']')
            section(std::string(line.substr(1, line.size() - 2)));
        else if (const auto equal { line.find('=') }; equal != std::string_view::npos)
            value(std::string(line.substr(0, equal)), Unescape(line.substr(equal + 1)));
    }

    return true;
}

std::string CZRecordFile::Escape(std::string_view value) noexcept
{
    std::string out;
    out.reserve(value.size());

    for (const char c : value)
        if (c == '\\')      out += "\\\\";
        else if (c == '\n') out += "\\n";
        else if (c == '\r') out += "\\r";
        else                out += c;

    return out;
}

std::string CZRecordFile::Unescape(std::string_view text) noexcept
{
    std::string out;
    out.reserve(text.size());

    for (size_t i = 0; i < text.size(); i++)
        if (text[i] == '\\' && i + 1 < text.size())
        {
            const char c { text[++i] };
            out += c == 'n' ? '\n' : c == 'r' ? '\r' : c;
        }
        else
            out += text[i];

    return out;
}
