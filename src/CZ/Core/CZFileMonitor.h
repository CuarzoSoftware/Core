#ifndef CZ_CZFILEMONITOR_H
#define CZ_CZFILEMONITOR_H

#include <CZ/Core/CZObject.h>
#include <filesystem>
#include <functional>
#include <memory>
#include <string_view>

/**
 * @brief Tells when a file, or the files of a directory, changed (inotify).
 *
 * A file is watched through its directory: it may not exist yet, and saving it by replacing it
 * (writing another file, then renaming it over it) is seen too. Its directory is made if missing.
 *
 * Changes are told once they settle (debounced): a file written in several steps, or many files
 * copied at once, call back once.
 *
 * It runs in the CZCore event loop (one must exist).
 *
 * @code
 * CZFileMonitor monitor { configPath, [](CZFileMonitor*){ reload(); } };
 * @endcode
 */
class CZ::CZFileMonitor final : public CZObject
{
public:
    /// Called once changes settle.
    using Callback = std::function<void(CZFileMonitor *monitor)>;

    /**
     * @brief Watches @p path: an existing directory (any file in it changed, was added, removed
     *        or renamed), or else a file (it was written, made, replaced or removed).
     *
     * @param debounceMs How long changes must stop for before calling back.
     */
    CZFileMonitor(const std::filesystem::path &path, const Callback &callback, UInt32 debounceMs = 250) noexcept;

    /// Stops watching (without calling back).
    ~CZFileMonitor() noexcept;

    /// What's watched.
    const std::filesystem::path &path() const noexcept;

    /// It's watching a directory (else a file).
    bool watchesDirectory() const noexcept;

    /// It's watching (false: the system refused, e.g. too many watches; it retries every few seconds).
    bool watching() const noexcept;

    /**
     * @brief Only tells about the files of the directory whose name @p filter accepts (e.g. not the
     *        ones being written). Without one, all of them. Nothing for a file.
     */
    void setFilter(std::function<bool(std::string_view name)> filter) noexcept;

private:
    class Imp;
    std::unique_ptr<Imp> m_imp;
};

#endif // CZ_CZFILEMONITOR_H
