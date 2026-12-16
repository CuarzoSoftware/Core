#ifndef CZTHREAD_H
#define CZTHREAD_H

#include <CZ/Core/Cuarzo.h>

/**
 * @brief Scheduling of threads.
 */
class CZ::CZThread
{
public:
    /**
     * @brief Asks for a high CPU priority for the calling thread, e.g. one that renders a screen.
     *
     * It's a nice level, not a realtime priority: set directly if the user is allowed to, else
     * granted by RealtimeKit (if it's running), which only takes 25 threads per user. Threads created
     * later by this one don't inherit it in that case.
     *
     * The threads where the graphics driver runs the GL commands (Mesa's `gdrv`) get it too, if
     * they exist already: call this once the thread has its context (again is fine).
     *
     * It returns right away: the request is made from another thread. Nothing happens if it's denied.
     *
     * The level is -11, or the one in the `CUARZO_NICE` environment variable (0 disables it).
     */
    static void RequestHighPriority() noexcept;
};

#endif // CZTHREAD_H
