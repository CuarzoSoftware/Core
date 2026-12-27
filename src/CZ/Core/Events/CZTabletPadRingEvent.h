#ifndef CZ_CZTABLETPADRINGEVENT_H
#define CZ_CZTABLETPADRINGEVENT_H

#include <CZ/Core/Events/CZTabletPadEvent.h>

/**
 * @brief A ring of a tablet's pad was touched.
 */
class CZ::CZTabletPadRingEvent : public CZTabletPadEvent
{
public:
    CZ_EVENT_DECLARE_COPY
    CZTabletPadRingEvent() noexcept : CZTabletPadEvent(Type::TabletPadRing) {}

    /** @brief Index of the ring in the pad. */
    UInt32 ring {};
    /** @brief Absolute position in degrees, clockwise from the top (in the tablet's natural orientation). Not valid if @ref stopped. */
    Float32 degrees {};
    /** @brief The finger was lifted. */
    bool stopped {};
    /** @brief What moved it. */
    Source source { Unknown };
};

#endif // CZ_CZTABLETPADRINGEVENT_H
