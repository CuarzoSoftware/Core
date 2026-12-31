#ifndef CZLOGGER_H
#define CZLOGGER_H

#include <CZ/Core/Cuarzo.h>
#include <iostream>
#include <algorithm>
#include <format>
#include <memory>
#include <source_location>
#include <string>
#include <string_view>
#include <array>
/** @brief Source location of the call site, to pass to CZLogger::operator()() so the file and line are printed. */
#define CZLN std::source_location::current()

namespace CZ
{
    /** @brief Log severity levels. A logger prints messages with a level less than or equal to its own. */
    enum CZLogLevel : UInt32
    {
        CZSilent = 0u,  ///< Nothing is printed.
        CZFatal,        ///< Unrecoverable errors.
        CZError,        ///< Errors.
        CZWarning,      ///< Warnings.
        CZInfo,         ///< Informational messages.
        CZDebug,        ///< Debugging messages.
        CZTrace         ///< Very verbose tracing messages.
    };
}

/**
 * @brief Leveled logger with `std::format` style formatting.
 *
 * Messages are printed as `<namespace> <Level>: <context><message>`, to `stderr` for CZFatal and
 * CZError and to `stdout` for the rest. Messages above the logger level are discarded.
 *
 * @code
 * CZLogger log { "MyApp", "MY_APP_LOG_LEVEL" };
 * log(CZInfo, "Loaded {} items", count);
 * log(CZError, CZLN, "Failed to open {}", path); // Also prints the file and line
 * @endcode
 */
class CZ::CZLogger
{
public:
    /**
     * @brief Creates a logger.
     *
     * The level is CZError (errors and fatal errors only) unless @p env is given and that
     * environment variable holds a level number (0 to 6), e.g. `MY_APP_LOG_LEVEL=4` for CZInfo or
     * `MY_APP_LOG_LEVEL=0` for nothing at all.
     *
     * @param ns Namespace printed before each message.
     * @param env Name of the environment variable to read the level from, or `nullptr`.
     */
    CZLogger(const std::string &ns = "", const char *env = nullptr) noexcept;

    /** @brief Copies share the level. There is no move, a logger always can be used. */
    CZLogger(const CZLogger &) noexcept = default;
    CZLogger &operator=(const CZLogger &) noexcept = default;

    /** @brief Namespace printed before each message. */
    const std::string &ns() const noexcept;

    /** @brief Context prefix of the messages (see newWithContext()). */
    const std::string &ctx() const noexcept;

    /** @brief Current log level. */
    CZLogLevel level() const noexcept { return *m_lvl; }

    /** @brief Sets the log level (clamped to the valid range), shared with loggers created by newWithContext(). */
    void setLevel(CZLogLevel level) const noexcept;

    /// Creates a new logger with this context + the appended context (the level is shared)
    [[nodiscard]] CZLogger newWithContext(const std::string &context) const noexcept;

    /** @brief Logs a message formatted with `std::format` if @p level is enabled. */
    template<typename... Args>
    void operator()(CZLogLevel level, std::format_string<Args...> fmt, Args&&... args) const
    {
        if (level <= *m_lvl)
            print(level, std::format(fmt, std::forward<Args>(args)...), nullptr);
    }

    /** @brief Logs a message followed by the @p source location (usually CZLN) if @p level is enabled. */
    template<typename... Args>
    void operator()(CZLogLevel level, std::source_location source, std::format_string<Args...> fmt, Args&&... args) const
    {
        if (level <= *m_lvl)
            print(level, std::format(fmt, std::forward<Args>(args)...), &source);
    }

private:
    class Imp;
    void print(CZLogLevel level, std::string_view message, const std::source_location *source) const;

    // Out of Imp: disabled messages cost only this check, inlined where they are logged. Part of the ABI
    std::shared_ptr<CZLogLevel> m_lvl;
    std::shared_ptr<const Imp> m_imp; // Never changes, so copies share it
};

#endif // CZLOGGER_H
