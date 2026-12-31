#ifndef CZ_CZCOREPRIVATE_H
#define CZ_CZCOREPRIVATE_H

#include <CZ/Core/CZCore.h>
#include <CZ/Core/CZTimer.h>
#include <CZ/Core/CZKeymap.h>

class CZ::CZCore::Imp
{
public:
    int epollFd { -1 };
    std::vector<epoll_event> epollEvents;
    std::vector<std::shared_ptr<CZEventSource>> currentEventSources;
    std::vector<std::shared_ptr<CZEventSource>> pendingEventSources;
    std::shared_ptr<CZBooleanEventSource> loopUnlocker;
    CZSafeEventQueue eventQueue;

    std::shared_ptr<CZEventSource> timersSource;
    std::vector<CZTimer*> timers;
    bool timersChanged { false };

    std::vector<CZAnimation*> animations;
    std::unique_ptr<CZTimer> animationsTimer;
    bool animationsChanged { false };
    UInt64 animationInterval { 8 };

    std::shared_ptr<CZKeymap> keymap;
};

#endif // CZ_CZCOREPRIVATE_H
