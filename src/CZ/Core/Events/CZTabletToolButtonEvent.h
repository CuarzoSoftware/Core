#ifndef CZ_CZTABLETTOOLBUTTONEVENT_H
#define CZ_CZTABLETTOOLBUTTONEVENT_H

#include <CZ/Core/Events/CZInputEvent.h>
#include <CZ/Core/CZTabletToolSample.h>
#include <linux/input-event-codes.h>

/**
 * @brief A button of a tablet tool (e.g. a pen) was pressed or released.
 *
 * The tip isn't a button, see CZTabletToolTipEvent.
 *
 * @ref pen is its state.
 */
class CZ::CZTabletToolButtonEvent : public CZInputEvent
{
public:
    CZ_EVENT_DECLARE_COPY
    CZTabletToolButtonEvent() noexcept : CZInputEvent(Type::TabletToolButton) {}

    /** @brief The button code (e.g. `BTN_STYLUS`), see `<linux/input-event-codes.h>`. */
    UInt32 button { BTN_STYLUS };
    /** @brief `true` if the button was pressed, `false` if released. */
    bool pressed {};

    /**
     * @brief The button of a pointer that does the same as @p toolButton, for what doesn't handle tablets.
     *
     * The first one of a pen is the right button and the second one the middle button. Those of a
     * mouse used on the tablet are the same ones.
     */
    static constexpr UInt32 PointerButton(UInt32 toolButton) noexcept
    {
        switch (toolButton)
        {
        case BTN_STYLUS:
            return BTN_RIGHT;
        case BTN_STYLUS2:
            return BTN_MIDDLE;
        case BTN_STYLUS3:
            return BTN_SIDE;
        default:
            return toolButton;
        }
    }
};

#endif // CZ_CZTABLETTOOLBUTTONEVENT_H
