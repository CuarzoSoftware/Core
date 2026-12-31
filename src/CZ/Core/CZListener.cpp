#include <CZ/Core/CZSignal.h>
#include <CZ/Core/CZObject.h>

using namespace CZ;

// Not inline: GCC would warn that the signal keeps the address of a local variable (-Wdangling-pointer)
CZSignalBase::Emission::Emission(CZSignalBase &signal) noexcept :
    signal(signal),
    outer(signal.emission)
{
    signal.emission = this;
}

CZListener::~CZListener()
{
    // A listener may be destroyed while its signal is being emitted (e.g. its owner is deleted
    // from another listener's callback). The removal below swaps/pops the signal's listener vector,
    // so tell notify() to restart its iteration instead of reading an invalidated range.
    signal->listenersChanged();

    signal->listeners[signalLink] = signal->listeners.back();
    signal->listeners[signalLink]->signalLink = signalLink;
    signal->listeners.pop_back();

    object->m_listeners[objectLink] = object->m_listeners.back();
    object->m_listeners[objectLink]->objectLink = objectLink;
    object->m_listeners.pop_back();
}

CZListener::CZListener(CZObject *object, CZSignalBase *signal) noexcept :
    signal(signal),
    object(object)
{
    object->m_listeners.push_back(this);
    objectLink = object->m_listeners.size() - 1;
    signalLink = signal->listeners.size();

    // Subscribing during an emission may reallocate the listener vector: make notify() restart its
    // iteration. The new listener is marked as notified so it doesn't receive the ongoing emission
    // (notify() resets every flag when it starts).
    signal->listenersChanged();
    notified = true;
}
