#ifndef CZ_CZTABLETTOOLLEAVEEVENT_H
#define CZ_CZTABLETTOOLLEAVEEVENT_H

#include <CZ/Core/Events/CZInputEvent.h>
#include <CZ/Core/CZTabletToolSample.h>

/**
 * @brief A tablet tool (e.g. a pen) isn't over the target anymore, or was moved away from the tablet.
 *
 * @ref pen is its state.
 */
class CZ::CZTabletToolLeaveEvent : public CZInputEvent
{
public:
    CZ_EVENT_DECLARE_COPY
    CZTabletToolLeaveEvent() noexcept : CZInputEvent(Type::TabletToolLeave) {}
};

#endif // CZ_CZTABLETTOOLLEAVEEVENT_H
