#ifndef CZ_CZTABLETTOOLTIPEVENT_H
#define CZ_CZTABLETTOOLTIPEVENT_H

#include <CZ/Core/Events/CZInputEvent.h>
#include <CZ/Core/CZTabletToolSample.h>

/**
 * @brief The tip of a tablet tool (e.g. a pen) touched the tablet or was lifted.
 *
 * @ref pen is its state.
 */
class CZ::CZTabletToolTipEvent : public CZInputEvent
{
public:
    CZ_EVENT_DECLARE_COPY
    CZTabletToolTipEvent() noexcept : CZInputEvent(Type::TabletToolTip) {}

    /** @brief `true` if it touched the tablet, `false` if it was lifted. */
    bool down {};
};

#endif // CZ_CZTABLETTOOLTIPEVENT_H
