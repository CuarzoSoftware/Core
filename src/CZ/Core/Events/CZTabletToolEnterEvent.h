#ifndef CZ_CZTABLETTOOLENTEREVENT_H
#define CZ_CZTABLETTOOLENTEREVENT_H

#include <CZ/Core/Events/CZInputEvent.h>
#include <CZ/Core/CZTabletToolSample.h>
#include <CZ/skia/core/SkPoint.h>

/**
 * @brief A tablet tool (e.g. a pen) is over the target now.
 *
 * @ref pen is its state.
 */
class CZ::CZTabletToolEnterEvent : public CZInputEvent
{
public:
    CZ_EVENT_DECLARE_COPY
    CZTabletToolEnterEvent() noexcept : CZInputEvent(Type::TabletToolEnter) {}
    /** @brief Position of the tool. Can be local to the target or global, depending on the context. */
    mutable SkPoint pos {};
};

#endif // CZ_CZTABLETTOOLENTEREVENT_H
