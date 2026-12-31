#ifndef CZWEAK_H
#define CZWEAK_H

#include <CZ/Core/CZLockGuard.h>
#include <CZ/Core/Cuarzo.h>
#include <functional>
#include <type_traits>
#include <vector>

/// @cond INTERNAL
// What doesn't depend on T, so that CZObject can use any CZWeak. Part of the ABI, must not change
class CZ::CZWeakBase
{
protected:
    CZWeakBase() noexcept = default;
    ~CZWeakBase() noexcept
    {
        if (m_ptr)
            unlink();
        if (m_onDestroy)
            setOnDestroy(nullptr);
    }
    CZWeakBase(const CZWeakBase &) = delete;
    CZWeakBase &operator=(const CZWeakBase &) = delete;
    void link(void *ptr, const CZObject *object) noexcept; // ptr: the same object, as a T*
    void link(const CZWeakBase &other) noexcept;
    void unlink() noexcept;
    UInt64 refsCount() const noexcept;
    void setOnDestroy(std::function<void(void*)> &&callback) noexcept;
    void *m_ptr { nullptr }; // Always a T*
private:
    friend class CZObject;
    const CZObject *object() const noexcept;
    void objectDestroyed() noexcept;
    UInt32 m_index { 0 };  // In CZObject::m_weakRefs
    Int32 m_offset { 0 };  // From the T to its CZObject, not 0 if T has other bases before it
    std::function<void(void*)> *m_onDestroy { nullptr };
};
/// @endcond

/**
 * @brief Weak reference to an CZObject
 *
 * The CZWeak class template provides a mechanism for creating weak pointer references to subclasses of CZObject.\n
 * It is conceptually similar to `std::weak_ptr` but is specifically tailored for CZObject subclasses, avoiding
 * the pointer indirection and associated performance overhead of the `std::weak_ptr` thread-safe mechanisms.
 *
 * When the object being referenced is destroyed, an optional on destroy callback event is emitted, and get() returns `nullptr`.
 */
template <class T>
class CZ::CZWeak : private CZ::CZWeakBase
{
public:

    /**
     * Callback function type used to handle the `OnDestroy()` event.
     */
    using OnDestroyCallback = std::function<void(T*)>;

    /**
     * @brief Creates an empty CZWeak
     */
    CZWeak() noexcept = default;

    /**
     * @brief Creates a reference for the given CZObject, or initializes an empty CZWeak if `nullptr` is passed.
     *
     * @param object The CZObject to create a reference for, or `nullptr` to initialize an empty CZWeak.
     */
    CZWeak(T *object) noexcept
    {
        static_assert(std::is_base_of<CZObject, T>::value, "CZWeak template error: T must be a subclass of CZObject.");

        if (object)
            link(toVoid(object), static_cast<const CZObject*>(object));
    }

    /**
     * @brief Destructor, removes the CZWeak from the CZObject references.
     */
    ~CZWeak() noexcept = default;

    /**
     * @brief Copy constructor, assigns the CZObject of another CZWeak.
     *
     * @param other The CZWeak object to copy from.
     */
    CZWeak(const CZWeak<T> &other) noexcept : CZWeakBase()
    {
        link(other);
    }

    /**
     * @brief Assignment operator, assigns the CZObject of another CZWeak.
     *
     * @param other The CZWeak object to assign from.
     * @return Reference to the updated CZWeak object.
     */
    CZWeak<T> &operator=(const CZWeak<T> &other) noexcept
    {
        link(other);
        return *this;
    }

    /// Ordering operator (CZWeak vs CZWeak)
    bool operator<(const CZWeak<T>& other) const noexcept {
        return m_ptr < other.m_ptr;
    }

    /**
     * @brief Gets a pointer to the CZObject or `nullptr` if not set or the object has been destroyed.
     *
     * @return Raw pointer to the referenced CZObject.
     */
    T *get() const noexcept
    {
        return static_cast<T*>(m_ptr);
    }

    /**
     * @brief Implicit conversion to raw pointer.
     *
     * Provides access to the underlying raw pointer through an implicit conversion.
     *
     * @return A pointer to the underlying object.
     */
    operator T*() const noexcept
    {
        return static_cast<T*>(m_ptr);
    }

    /**
     * @brief Access underlying object via pointer semantics.
     *
     * Allows accessing members of the underlying object using pointer semantics.
     *
     * @return Pointer to the underlying object.
     */
    T* operator->() const noexcept
    {
        return static_cast<T*>(m_ptr);
    }

    /**
     * @brief Return the number of existing references to the current CZObject.
     *
     * @return The number of existing references to the current CZObject, if no object is set returns 0.
     */
    UInt64 count() const noexcept
    {
        return refsCount();
    }

    /**
     * @brief Replace the reference with another object.
     *
     * @param object The CZObject to set as the new reference, or `nullptr` to unset the reference.
     */
    void reset(T *object = nullptr) noexcept
    {
        static_assert(std::is_base_of<CZObject, T>::value, "CZWeak template error: Type must be a subclass of CZObject.");

        if (object)
            link(toVoid(object), static_cast<const CZObject*>(object));
        else
            unlink();
    }

    /**
     * @brief Set the onDestroy callback function.
     *
     * @note callback functions are not copied across CZWeak instances.
     *
     * @param callback The callback function to be called when the referenced object is destroyed. Passing `nullptr` disables the callback.
     */
    void setOnDestroyCallback(const OnDestroyCallback &callback) noexcept
    {
        if (callback)
            setOnDestroy([callback](void *object) { callback(static_cast<T*>(object)); });
        else
            setOnDestroy(nullptr);
    }

private:
    static void *toVoid(T *object) noexcept { return const_cast<void*>(static_cast<const void*>(object)); }
};

namespace std // Hash specialization
{
    /** @brief Hashes a CZWeak by the referenced object pointer. */
    template <class T>
    struct hash<CZ::CZWeak<T>>
    {
        /** @brief Returns the hash of `w.get()`. */
        std::size_t operator()(const CZ::CZWeak<T> &w) const noexcept
        {
            return std::hash<T*>()(w.get());
        }
    };
}

#endif
