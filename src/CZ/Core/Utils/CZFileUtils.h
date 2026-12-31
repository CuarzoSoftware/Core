#ifndef CZFILEUTILS_H
#define CZFILEUTILS_H

#include <CZ/Core/Cuarzo.h>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <sys/types.h>

/**
 * @brief Reading and writing whole files.
 */
class CZ::CZFileUtils
{
public:
    /// How Write() writes a file.
    struct WriteOptions
    {
        /// Its permissions. 0: the ones of the file it replaces, or the usual ones if it's new.
        mode_t mode { 0 };

        /// Waits until it's in the disk, so not even a power cut loses it. Slow: for documents, not settings.
        bool sync { false };
    };

    /**
     * @brief Replaces the content of a file (or makes it, and its folder) at once.
     *
     * It's written aside, in the same folder, and then renamed over it: whoever reads or watches it
     * never sees half of it, and if something fails (e.g. the disk is full) the previous one is kept.
     *
     * The file written aside is hidden, and its name ends in `.tmp`. Can be called from any thread.
     *
     * @param error If it isn't nullptr, why it failed, e.g. "No space left on device".
     * @return false if it couldn't be written.
     */
    static bool Write(const std::filesystem::path &path, std::string_view data, const WriteOptions &options, std::string *error = nullptr) noexcept;
    /// @overload
    static bool Write(const std::filesystem::path &path, std::string_view data) noexcept;

    /// What's in a file, std::nullopt if it can't be read.
    static std::optional<std::string> Read(const std::filesystem::path &path) noexcept;

    /**
     * @brief Reads what another process writes in @p fd (e.g. a pipe) until it closes it.
     *
     * Blocks at most @p timeoutMs in total. It doesn't close @p fd.
     *
     * @param complete If it isn't nullptr, whether everything was read (false: time ran out, or it failed).
     */
    static std::string ReadAll(int fd, UInt32 timeoutMs, bool *complete = nullptr) noexcept;
};

#endif // CZFILEUTILS_H
