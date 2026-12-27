#ifndef CZ_CZTABLETPADEVENT_H
#define CZ_CZTABLETPADEVENT_H

#include <CZ/Core/Events/CZInputEvent.h>

/**
 * @brief Base class for the events of a tablet's pad (its buttons, rings, strips and dials).
 *
 * CZInputDevice::padInfo of the @ref device describes the pad.
 */
class CZ::CZTabletPadEvent : public CZInputEvent
{
public:
    /** @brief What moved a ring or a strip. */
    enum Source : UInt32
    {
        Unknown = 0, ///< Unknown
        Finger = 1   ///< A finger
    };

    /** @brief Constructs a pad event of the given type. */
    CZTabletPadEvent(Type type) noexcept : CZInputEvent(type) {}

    /** @brief Index of the group the control belongs to, see CZTabletPadInfo::groups. */
    UInt32 group {};
    /** @brief The current mode of the group. */
    UInt32 mode {};
};

#endif // CZ_CZTABLETPADEVENT_H
