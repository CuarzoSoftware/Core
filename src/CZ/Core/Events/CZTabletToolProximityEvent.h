#ifndef CZ_CZTABLETTOOLPROXIMITYEVENT_H
#define CZ_CZTABLETTOOLPROXIMITYEVENT_H

#include <CZ/Core/Events/CZInputEvent.h>
#include <CZ/Core/CZTabletToolSample.h>

/**
 * @brief A tablet tool (e.g. a pen) came near the tablet or was moved away from it.
 *
 * It's about the tablet: CZTabletToolEnterEvent and CZTabletToolLeaveEvent are about what's under the tool.
 *
 * @ref pen is its state.
 */
class CZ::CZTabletToolProximityEvent : public CZInputEvent
{
public:
    CZ_EVENT_DECLARE_COPY
    CZTabletToolProximityEvent() noexcept : CZInputEvent(Type::TabletToolProximity) {}

    /** @brief `true` if it came near the tablet, `false` if it was moved away. */
    bool in {};
};

#endif // CZ_CZTABLETTOOLPROXIMITYEVENT_H
