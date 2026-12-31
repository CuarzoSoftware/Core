#include <CZ/Core/Utils/CZFileUtils.h>
#include <CZ/Core/CZSpFd.h>
#include <atomic>
#include <cerrno>
#include <chrono>
#include <cstring>
#include <fcntl.h>
#include <poll.h>
#include <sys/stat.h>
#include <unistd.h>

using namespace CZ;
namespace fs = std::filesystem;

bool CZFileUtils::Write(const fs::path &path, std::string_view data) noexcept
{
    return Write(path, data, WriteOptions {});
}

bool CZFileUtils::Write(const fs::path &path, std::string_view data, const WriteOptions &options, std::string *error) noexcept
{
    static std::atomic<UInt32> serial { 0 };
    std::string temporary;

    const auto fail { [&](int code) {
        if (!temporary.empty())
            unlink(temporary.c_str());

        if (error)
            *error = strerror(code);

        return false;
    } };

    if (!path.has_filename())
        return fail(path.empty() ? ENOENT : EISDIR);

    std::error_code ec;

    if (path.has_parent_path())
        fs::create_directories(path.parent_path(), ec); // If it fails, so does open()

    // Its name doesn't depend on the file's: that one may be as long as names can be
    const std::string name { (path.parent_path() / (".cz-" + std::to_string(getpid()) + "-" + std::to_string(serial++) + ".tmp")).string() };
    mode_t mode { options.mode };

    if (struct stat old {}; mode == 0 && stat(path.c_str(), &old) == 0 && S_ISREG(old.st_mode))
        mode = old.st_mode & 07777;

    // Never more open than it has to be, not even for a moment
    CZSpFd fd { open(name.c_str(), O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC | O_NOFOLLOW, mode ? mode & 0600 : 0666) };

    if (fd.get() < 0)
        return fail(errno);

    temporary = name;

    if (mode && fchmod(fd.get(), mode) != 0)
        return fail(errno);

    for (size_t done { 0 }; done < data.size(); )
    {
        const ssize_t n { write(fd.get(), data.data() + done, data.size() - done) };

        if (n > 0)
            done += size_t(n);
        else if (n == 0 || errno != EINTR)
            return fail(n == 0 ? EIO : errno);
    }

    if (options.sync && fsync(fd.get()) != 0)
        return fail(errno);

    // Some file systems only tell now that it couldn't be written
    if (close(fd.release()) != 0 && errno != EINTR)
        return fail(errno);

    if (rename(name.c_str(), path.c_str()) != 0)
        return fail(errno);

    return true;
}

std::optional<std::string> CZFileUtils::Read(const fs::path &path) noexcept
{
    const CZSpFd fd { open(path.c_str(), O_RDONLY | O_CLOEXEC) };

    if (fd.get() < 0)
        return std::nullopt;

    std::string data;

    if (struct stat st {}; fstat(fd.get(), &st) == 0 && S_ISREG(st.st_mode) && st.st_size > 0)
        data.reserve(size_t(st.st_size));

    char buffer[16384];

    while (true)
    {
        const ssize_t n { read(fd.get(), buffer, sizeof(buffer)) };

        if (n > 0)
            data.append(buffer, size_t(n));
        else if (n == 0)
            return data;
        else if (errno != EINTR)
            return std::nullopt;
    }
}

std::string CZFileUtils::ReadAll(int fd, UInt32 timeoutMs, bool *complete) noexcept
{
    using Clock = std::chrono::steady_clock;
    const auto deadline { Clock::now() + std::chrono::milliseconds(timeoutMs) };
    std::string data;
    char buffer[4096];

    if (complete)
        *complete = false;

    while (true)
    {
        const auto left { std::chrono::ceil<std::chrono::milliseconds>(deadline - Clock::now()).count() };

        if (left <= 0)
            return data;

        pollfd p { fd, POLLIN, 0 };
        const int ready { poll(&p, 1, int(left)) };

        if (ready == 0 || (ready < 0 && errno == EINTR))
            continue;

        if (ready < 0)
            return data;

        const ssize_t n { read(fd, buffer, sizeof(buffer)) };

        if (n > 0)
            data.append(buffer, size_t(n));
        else if (n == 0)
        {
            if (complete)
                *complete = true;

            return data;
        }
        else if (errno != EINTR && errno != EAGAIN)
            return data;
    }
}
