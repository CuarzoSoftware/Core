#include <CZ/Core/CZLogger.h>
#include <cstdlib>

using namespace CZ;

class CZLogger::Imp
{
public:
    std::string ns;
    std::string ctx;
};

static constexpr std::array<std::string_view, 7> LogLevelString
{
    "Silent",
    "Fatal",
    "Error",
    "Warning",
    "Info",
    "Debug",
    "Trace"
};

static constexpr std::array<std::string_view, 7> LogLevelColor
{
    "",
    "\033[91m", // Fatal   - Bright Red
    "\033[31m", // Error   - Red
    "\033[33m", // Warning - Yellow
    "\033[32m", // Info    - Green
    "\033[36m", // Debug   - Cyan
    "\033[37m"  // Trace   - Light Gray
};

CZLogger::CZLogger(const std::string &ns, const char *env) noexcept :
    m_lvl(std::make_shared<CZLogLevel>(CZError)), // Errors (and fatal ones) only by default
    m_imp(std::make_shared<Imp>(ns, ""))
{
    if (env)
    {
        const char *envLevel { getenv(env) };

        if (envLevel)
            setLevel(static_cast<CZLogLevel>(atoi(envLevel)));
    }
}

const std::string &CZLogger::ns() const noexcept
{
    return m_imp->ns;
}

const std::string &CZLogger::ctx() const noexcept
{
    return m_imp->ctx;
}

void CZLogger::setLevel(CZLogLevel level) const noexcept
{
    *m_lvl = std::clamp<CZLogLevel>(level, CZSilent, CZTrace);
}

CZLogger CZLogger::newWithContext(const std::string &context) const noexcept
{
    CZLogger newLogger { *this };
    newLogger.m_imp = std::make_shared<Imp>(m_imp->ns, m_imp->ctx + "[" + context + "] ");
    return newLogger;
}

void CZLogger::print(CZLogLevel level, std::string_view message, const std::source_location *source) const
{
    if (level > CZTrace)
        return;

    auto &out { level < CZWarning ? std::cerr : std::cout };
    out << LogLevelColor[level] << m_imp->ns << " " << LogLevelString[level] << "\033[0m: " << m_imp->ctx << message;

    if (source)
        out << " " << source->file_name() << "(" << source->line() << ":" << source->column() << ")";

    out << "\n";
}
