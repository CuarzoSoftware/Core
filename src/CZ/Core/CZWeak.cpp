#include <CZ/Core/CZObject.h>
#include <CZ/Core/CZWeak.h>

using namespace CZ;

void CZWeakBase::link(void *ptr, const CZObject *object) noexcept
{
    if (m_ptr)
        unlink();

    if (!object || object->m_destroyed)
        return;

    m_ptr = ptr;
    m_offset = static_cast<Int32>(reinterpret_cast<const char*>(object) - static_cast<const char*>(ptr));
    m_index = static_cast<UInt32>(object->m_weakRefs.size());
    object->m_weakRefs.push_back(this);
}

void CZWeakBase::link(const CZWeakBase &other) noexcept
{
    if (this != &other)
        link(other.m_ptr, other.object());
}

void CZWeakBase::unlink() noexcept
{
    if (!m_ptr)
        return;

    // The last one takes its place
    auto &refs { object()->m_weakRefs };
    refs.back()->m_index = m_index;
    refs[m_index] = refs.back();
    refs.pop_back();
    m_ptr = nullptr;
}

UInt64 CZWeakBase::refsCount() const noexcept
{
    return m_ptr ? object()->m_weakRefs.size() : 0;
}

void CZWeakBase::setOnDestroy(std::function<void(void*)> &&callback) noexcept
{
    delete m_onDestroy;
    m_onDestroy = callback ? new std::function<void(void*)>(std::move(callback)) : nullptr;
}

const CZObject *CZWeakBase::object() const noexcept
{
    return m_ptr ? reinterpret_cast<const CZObject*>(static_cast<const char*>(m_ptr) + m_offset) : nullptr;
}

void CZWeakBase::objectDestroyed() noexcept
{
    void *ptr { m_ptr };
    m_ptr = nullptr;

    if (m_onDestroy)
        (*m_onDestroy)(ptr); // May destroy this
}
