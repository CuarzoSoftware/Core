#ifndef CZ_CZTABLETPADBUTTONEVENT_H
#define CZ_CZTABLETPADBUTTONEVENT_H

#include <CZ/Core/Events/CZTabletPadEvent.h>

/**
 * @brief A button of a tablet's pad was pressed or released.
 */
class CZ::CZTabletPadButtonEvent : public CZTabletPadEvent
{
public:
    CZ_EVENT_DECLARE_COPY
    CZTabletPadButtonEvent() noexcept : CZTabletPadEvent(Type::TabletPadButton) {}

    /** @brief Index of the button in the pad, from 0 (not a button code). */
    UInt32 button {};
    /** @brief `true` if the button was pressed, `false` if released. */
    bool pressed {};
};

#endif // CZ_CZTABLETPADBUTTONEVENT_H
