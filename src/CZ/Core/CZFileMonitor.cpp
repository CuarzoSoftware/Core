#include <CZ/Core/CZFileMonitor.h>
#include <CZ/Core/CZEventSource.h>
#include <CZ/Core/CZLog.h>
#include <CZ/Core/CZTimer.h>
#include <sys/inotify.h>
#include <unistd.h>
#include <cerrno>
#include <cstring>
#include <string>

using namespace CZ;
namespace fs = std::filesystem;

static constexpr UInt32 RetryMs { 3000 };

class CZFileMonitor::Imp
{
public:
    void watch() noexcept;
    void read() noexcept;

    Callback callback;
    std::function<bool(std::string_view)> filter;
    fs::path path, dir;
    std::string name; // Of the file (in dir), empty: a directory
    UInt32 debounceMs { 0 };
    bool directory { false };
    int fd { -1 }, watchId { -1 };
    std::shared_ptr<CZEventSource> source;
    CZTimer debounce, retry;
};

CZFileMonitor::CZFileMonitor(const fs::path &path, const Callback &callback, UInt32 debounceMs) noexcept : m_imp(std::make_unique<Imp>())
{
    std::error_code ec;
    m_imp->callback = callback;
    m_imp->path = path;
    m_imp->debounceMs = debounceMs;
    m_imp->directory = fs::is_directory(path, ec);
    m_imp->dir = m_imp->directory ? path : path.parent_path();

    if (!m_imp->directory)
        m_imp->name = path.filename().string();

    // Nothing to watch (e.g. there's no home)
    if (m_imp->dir.empty())
        return;

    m_imp->debounce.setCallback([this](CZTimer*){
        if (const Callback callback { m_imp->callback })
            callback(this); // May destroy it: nothing after this
    });

    m_imp->retry.setCallback([this](CZTimer*){ m_imp->watch(); });
    m_imp->fd = inotify_init1(IN_NONBLOCK | IN_CLOEXEC);

    if (m_imp->fd < 0)
    {
        CZLog(CZError, CZLN, "inotify_init1 failed: {}", strerror(errno));
        return;
    }

    // Lives as long as the monitor (see CZOwn::Own)
    m_imp->source = CZEventSource::Make(m_imp->fd, EPOLLIN, CZOwn::Own, [this](int, UInt32, CZEventSource*){ m_imp->read(); });

    if (!m_imp->source)
    {
        m_imp->fd = -1;
        return;
    }

    m_imp->watch();
}

CZFileMonitor::~CZFileMonitor() noexcept
{
    notifyDestruction();
}

const fs::path &CZFileMonitor::path() const noexcept { return m_imp->path; }
bool CZFileMonitor::watchesDirectory() const noexcept { return m_imp->directory; }
bool CZFileMonitor::watching() const noexcept { return m_imp->watchId >= 0; }

void CZFileMonitor::setFilter(std::function<bool(std::string_view)> filter) noexcept
{
    m_imp->filter = std::move(filter);
}

void CZFileMonitor::Imp::watch() noexcept
{
    if (fd < 0)
        return;

    std::error_code ec;
    fs::create_directories(dir, ec);

    watchId = inotify_add_watch(fd, dir.c_str(),
        IN_CLOSE_WRITE | IN_MOVED_TO | IN_MOVED_FROM | IN_CREATE | IN_DELETE | IN_ATTRIB | IN_DELETE_SELF | IN_MOVE_SELF);

    if (watchId < 0)
    {
        CZLog(CZWarning, CZLN, "Can't watch {}: {} (retrying)", dir.string(), strerror(errno));
        retry.start(RetryMs);
    }
}

void CZFileMonitor::Imp::read() noexcept
{
    alignas(inotify_event) char buffer[8192];
    bool changed { false }, lost { false };

    while (true)
    {
        const ssize_t n { ::read(fd, buffer, sizeof(buffer)) };

        if (n <= 0)
            break;

        for (ssize_t i = 0; i < n; )
        {
            const auto *e { reinterpret_cast<const inotify_event*>(buffer + i) };
            i += ssize_t(sizeof(inotify_event) + e->len);

            if (e->mask & (IN_IGNORED | IN_DELETE_SELF | IN_MOVE_SELF))
            {
                // The directory went away (or moved): watched again once it's back
                lost = true;
                changed = true;
                continue;
            }

            if (e->mask & IN_Q_OVERFLOW)
            {
                changed = true;
                continue;
            }

            if (name.empty() ? !filter || (e->len > 0 && filter(e->name)) : e->len > 0 && name == e->name)
                changed = true;
        }
    }

    if (lost && watchId >= 0)
    {
        inotify_rm_watch(fd, watchId);
        watchId = -1;
        retry.start(RetryMs);
    }

    if (changed)
        debounce.start(debounceMs);
}
