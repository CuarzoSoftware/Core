#include <CZ/Core/Utils/CZConfigFile.h>
#include <CZ/Core/Utils/CZFileUtils.h>
#include <CZ/Core/Utils/CZPaths.h>
#include <CZ/Core/Utils/CZStringUtils.h>

using namespace CZ;

bool CZConfigFile::Read(const std::filesystem::path &path, const Entry &entry, Separator separator) noexcept
{
    const auto text { CZFileUtils::Read(path) };

    if (!text)
        return false;

    Parse(*text, entry, separator);
    return true;
}

void CZConfigFile::Parse(std::string_view text, const Entry &entry, Separator separator) noexcept
{
    std::string group;

    while (!text.empty())
    {
        const auto end { text.find('\n') };
        const std::string line { CZStringUtils::Trim(text.substr(0, end)) };
        text.remove_prefix(end == std::string_view::npos ? text.size() : end + 1);

        if (line.empty() || line[0] == '#' || line[0] == ';')
            continue;

        const std::string_view view { line };

        if (line[0] == '[')
        {
            group = CZStringUtils::Trim(view.substr(1, view.find(']') - 1));
            continue;
        }

        const auto eq { separator == Separator::First ? view.find('=') : view.rfind('=') };

        if (eq != std::string_view::npos)
            entry(group, CZStringUtils::Trim(view.substr(0, eq)), CZStringUtils::Trim(view.substr(eq + 1)));
    }
}

std::filesystem::path CZConfigFile::Path(std::string_view app, std::string_view name) noexcept
{
    const auto config { CZPaths::Config() };
    return config.empty() ? config : config / app / name;
}
