#ifndef CZ_CZTABLETPADDIALEVENT_H
#define CZ_CZTABLETPADDIALEVENT_H

#include <CZ/Core/Events/CZTabletPadEvent.h>

/**
 * @brief A dial of a tablet's pad was turned.
 */
class CZ::CZTabletPadDialEvent : public CZTabletPadEvent
{
public:
    CZ_EVENT_DECLARE_COPY
    CZTabletPadDialEvent() noexcept : CZTabletPadEvent(Type::TabletPadDial) {}

    /** @brief Index of the dial in the pad. */
    UInt32 dial {};
    /** @brief How much it turned, 120 per step (less in high resolution dials). The sign is the direction, like a wheel's. */
    Int32 delta120 {};
};

#endif // CZ_CZTABLETPADDIALEVENT_H
