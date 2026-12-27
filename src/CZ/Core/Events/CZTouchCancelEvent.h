#ifndef CZ_CZTOUCHCANCELEVENT_H
#define CZ_CZTOUCHCANCELEVENT_H

#include <CZ/Core/Events/CZInputEvent.h>

/**
 * @brief The current touch session was cancelled (all active touch points are no longer valid, or only one, see id).
 */
class CZ::CZTouchCancelEvent : public CZInputEvent
{
public:
    CZ_EVENT_DECLARE_COPY
    CZTouchCancelEvent() noexcept : CZInputEvent(Type::TouchCancel) {};
    /** @brief The only touch point cancelled, or -1 if all of them are (always in those of the input devices). */
    Int32 id { -1 };
};

#endif // CZ_CZTOUCHCANCELEVENT_H
