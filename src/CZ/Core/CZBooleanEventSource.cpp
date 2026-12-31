#include <CZ/Core/CZBooleanEventSource.h>
#include <CZ/Core/CZCore.h>
#include <CZ/Core/CZLog.h>
#include <sys/eventfd.h>

using namespace CZ;

std::shared_ptr<CZBooleanEventSource> CZBooleanEventSource::Make(bool enabled, const Callback &callback) noexcept
{
    auto core { CZCore::Get() };

    if (!core)
    {
        CZLog(CZError, CZLN, "Missing CZCore");
        return {};
    }

    const int fd { eventfd(enabled ? 1 : 0, EFD_CLOEXEC) };

    if (fd < 0)
    {
        CZLog(CZError, CZLN, "eventfd failed");
        return {};
    }

    auto instance { std::shared_ptr<CZBooleanEventSource>(new CZBooleanEventSource(enabled, callback)) };
    auto *ptr { instance.get() };

    instance->m_source = CZEventSource::Make(fd, EPOLLIN, CZOwn::Own, [ptr](int, UInt32, auto) {
        ptr->setState(false);
        if (ptr->m_callback)
            ptr->m_callback(ptr);
    });

    if (!instance->m_source)
    {
        CZLog(CZError, CZLN, "Failed to create CZEventSource");
        return {};
    }

    return instance;
}

void CZBooleanEventSource::setState(bool enabled) noexcept
{
    if (enabled)
    {
        if (!m_state.exchange(true))
            eventfd_write(m_source->fd(), 1);
    }
    else if (m_state)
    {
        /* Read before changing the state. The other way around, another thread could enable it in between:
         * the read would take its write too, leaving it enabled but never waking up the loop again. */
        eventfd_t value;
        eventfd_read(m_source->fd(), &value);
        m_state.exchange(false);
    }
}

bool CZBooleanEventSource::state() const noexcept
{
    return m_state;
}

CZBooleanEventSource::CZBooleanEventSource(bool enabled, const Callback &callback) noexcept :
    m_callback(callback), m_state(enabled) {}

CZBooleanEventSource::~CZBooleanEventSource() noexcept = default;
