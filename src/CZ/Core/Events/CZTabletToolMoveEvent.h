#ifndef CZ_CZTABLETTOOLMOVEEVENT_H
#define CZ_CZTABLETTOOLMOVEEVENT_H

#include <CZ/Core/Events/CZInputEvent.h>
#include <CZ/Core/CZTabletToolSample.h>
#include <CZ/skia/core/SkPoint.h>

/**
 * @brief A tablet tool (e.g. a pen) moved, or any other of its axes changed (e.g. its pressure).
 *
 * @ref pen is its state, CZTabletToolSample::changedAxes tells what changed.
 */
class CZ::CZTabletToolMoveEvent : public CZInputEvent
{
public:
    CZ_EVENT_DECLARE_COPY
    CZTabletToolMoveEvent() noexcept : CZInputEvent(Type::TabletToolMove) {}
    /** @brief Position of the tool. Can be local to the target or global, depending on the context. */
    mutable SkPoint pos {};
};

#endif // CZ_CZTABLETTOOLMOVEEVENT_H
