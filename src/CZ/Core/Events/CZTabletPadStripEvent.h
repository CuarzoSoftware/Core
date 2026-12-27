#ifndef CZ_CZTABLETPADSTRIPEVENT_H
#define CZ_CZTABLETPADSTRIPEVENT_H

#include <CZ/Core/Events/CZTabletPadEvent.h>

/**
 * @brief A strip of a tablet's pad was touched.
 */
class CZ::CZTabletPadStripEvent : public CZTabletPadEvent
{
public:
    CZ_EVENT_DECLARE_COPY
    CZTabletPadStripEvent() noexcept : CZTabletPadEvent(Type::TabletPadStrip) {}

    /** @brief Index of the strip in the pad. */
    UInt32 strip {};
    /** @brief Absolute position in the range [0, 1], from the top or the left. Not valid if @ref stopped. */
    Float32 pos {};
    /** @brief The finger was lifted. */
    bool stopped {};
    /** @brief What moved it. */
    Source source { Unknown };
};

#endif // CZ_CZTABLETPADSTRIPEVENT_H
