#ifndef CZ_CZTABLETPADMODEEVENT_H
#define CZ_CZTABLETPADMODEEVENT_H

#include <CZ/Core/Events/CZTabletPadEvent.h>

/**
 * @brief A group of a tablet's pad switched to another mode.
 *
 * @ref mode is the new one.
 */
class CZ::CZTabletPadModeEvent : public CZTabletPadEvent
{
public:
    CZ_EVENT_DECLARE_COPY
    CZTabletPadModeEvent() noexcept : CZTabletPadEvent(Type::TabletPadMode) {}
};

#endif // CZ_CZTABLETPADMODEEVENT_H
