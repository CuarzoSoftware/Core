#ifndef CZ_CZINPUTEVENT_H
#define CZ_CZINPUTEVENT_H

#include <CZ/Core/Events/CZEvent.h>
#include <memory>
#include <optional>

/**
 * @brief Base class for pointer, keyboard, touch and tablet events.
 */
class CZ::CZInputEvent : public CZEvent
{
public:
    /** @brief Constructs an input event of the given type. */
    CZInputEvent(Type type) noexcept : CZEvent(type){}
    /** @brief Timestamp in milliseconds (CZTime::Ms() at creation, or the input device's timestamp). */
    UInt32 ms { CZTime::Ms() };
    /** @brief Timestamp in microseconds (CZTime::Us() at creation, or the input device's timestamp). */
    UInt64 us { CZTime::Us() };
    /** @brief The input device that generated the event, if known. */
    std::shared_ptr<CZInputDevice> device;
    /**
     * @brief The state of the tablet tool (e.g. a pen) that generated the event, see CZTabletToolSample.
     *
     * Set in tablet tool events and in the pointer events made from them, `nullptr` in any other.
     */
    std::shared_ptr<const CZTabletToolSample> pen;
    /**
     * @brief The touch point (e.g. a finger) that generated the event, see CZTouchDownEvent::id.
     *
     * Only set in the pointer events made from a touch point (or from several: the first one). Touch events
     * have an id of their own.
     */
    std::optional<Int32> touchId;
};

#endif // CZ_CZINPUTEVENT_H
