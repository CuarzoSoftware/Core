#include <CZ/Core/Private/CZObjectPrivate.h>
#include <CZ/Core/CZWeak.h>

using namespace CZ;

CZObject::ObjectImp &CZObject::objectImp() const noexcept
{
    if (!m_objectImp)
        m_objectImp = new ObjectImp();

    return *m_objectImp;
}

void CZObject::installEventFilter(CZObject *monitor) const noexcept
{
    if (!monitor)
        return;

    auto &filters { objectImp().installedEventFilters };
    auto &subscriptions { monitor->objectImp().eventFilterSubscriptions };
    const auto it { subscriptions.find((CZObject*)this) };

    // Already installed, move to front
    if (it != subscriptions.end())
        filters.erase(it->second);

    filters.push_front(monitor);
    subscriptions[(CZObject*)this] = filters.begin();
}

void CZObject::removeEventFilter(CZObject *monitor) const noexcept
{
    if (!monitor || !monitor->m_objectImp)
        return;

    auto &subscriptions { monitor->m_objectImp->eventFilterSubscriptions };
    const auto it { subscriptions.find((CZObject*)this) };

    if (it != subscriptions.end())
    {
        m_objectImp->installedEventFilters.erase(it->second);
        subscriptions.erase(it);
    }
}

void CZObject::destroyLater() noexcept
{
    //TODO: akApp()->postEvent(AKDestroyEvent(), *this);
}

CZObject::~CZObject() noexcept
{
    notifyDestruction();

    if (!m_objectImp)
        return;

    while (!m_objectImp->eventFilterSubscriptions.empty())
        m_objectImp->eventFilterSubscriptions.begin()->first->removeEventFilter(this);

    while (!m_objectImp->installedEventFilters.empty())
        removeEventFilter(m_objectImp->installedEventFilters.back());

    delete m_objectImp;
}

void CZObject::notifyDestruction() noexcept
{
    if (m_destroyed)
        return;

    m_destroyed = true;
    onDestroy.notify(this);

    while (!m_listeners.empty())
        delete m_listeners.back();

    while (!m_weakRefs.empty())
    {
        CZWeakBase *weak { m_weakRefs.back() };
        m_weakRefs.pop_back();
        weak->objectDestroyed();
    }
}
