#include "Loop.h"
#include <CZ/Core/CZWeak.h>
#include <CZ/Core/Events/CZCloseEvent.h>
#include <CZ/Core/Events/CZDestroyEvent.h>
#include <functional>
#include <vector>

using namespace CZ;

namespace
{
    struct Object : public CZObject
    {
        using CZObject::notifyDestruction;
        bool event(const CZEvent &e) noexcept override { events++; return onEvent ? onEvent(e) : true; }
        bool eventFilter(const CZEvent &, CZObject &target) noexcept override { filtered++; return onFilter && onFilter(target); }
        std::function<bool(const CZEvent &)> onEvent;
        std::function<bool(CZObject &)> onFilter;
        int events { 0 }, filtered { 0 };
    };

    // CZObject isn't at the beginning of the object
    struct Base { virtual ~Base() {} int value { 5 }; };
    struct SecondBase : public Base, public CZObject {};

    // Used before knowing what it is, as the headers with forward declarations do
    struct Forward;
    struct Holder { CZWeak<Forward> ref; };
    void Copy(const Holder &from, Holder &to) { to = from; }
    struct Forward : public Base, public CZObject {};

    using Events = LoopTest;
}

/* CZWeak */

TEST(Weak, ClearedWhenTheObjectIsDestroyed)
{
    auto object { std::make_unique<Object>() };
    CZWeak<Object> a { object.get() }, b { a }, c;
    c = b;
    EXPECT_EQ(a.get(), object.get());
    EXPECT_EQ(c.get(), object.get());
    EXPECT_EQ(a.count(), 3u);
    object.reset();
    EXPECT_FALSE(a);
    EXPECT_FALSE(b);
    EXPECT_FALSE(c);
    EXPECT_EQ(a.count(), 0u);
}

TEST(Weak, RemovedInAnyOrder)
{
    Object object;
    std::vector<std::unique_ptr<CZWeak<Object>>> refs;

    for (int i = 0; i < 5; i++)
        refs.emplace_back(std::make_unique<CZWeak<Object>>(&object));

    for (size_t i : { 2, 0, 2 }) // Middle, first, last
        refs.erase(refs.begin() + i);

    EXPECT_EQ(refs[0]->count(), 2u);

    for (const auto &ref : refs)
        EXPECT_EQ(ref->get(), &object);
}

TEST(Weak, SelfAssignmentKeepsTheObject)
{
    Object object;
    CZWeak<Object> ref { &object };
    auto &same { ref };
    ref = same;
    EXPECT_EQ(ref.get(), &object);
    EXPECT_EQ(ref.count(), 1u);
}

TEST(Weak, DestroyCallback)
{
    int calls { 0 };
    auto object { std::make_unique<Object>() };
    CZWeak<Object> ref { object.get() }, copy;
    ref.setOnDestroyCallback([&](Object *o) { calls++; EXPECT_EQ(o, object.get()); EXPECT_FALSE(ref); });
    copy = ref; // Callbacks aren't copied
    delete object.get();
    (void)object.release();
    EXPECT_EQ(calls, 1);

    // Not called for objects no longer referenced
    object = std::make_unique<Object>();
    ref.reset(object.get());
    ref.reset();
    object.reset();
    EXPECT_EQ(calls, 1);
}

TEST(Weak, DestroyCallbackThatDestroysTheReference)
{
    auto object { std::make_unique<Object>() };
    auto ref { std::make_unique<CZWeak<Object>>(object.get()) };
    CZWeak<Object> other { object.get() };
    ref->setOnDestroyCallback([&](Object *) { ref.reset(); });
    object.reset();
    EXPECT_FALSE(ref);
    EXPECT_FALSE(other);
}

TEST(Weak, ObjectsWithOtherBases)
{
    auto object { std::make_unique<SecondBase>() };
    SecondBase *raw { object.get() }, *destroyed { nullptr };
    ASSERT_NE(static_cast<void*>(raw), static_cast<void*>(static_cast<CZObject*>(raw)));
    CZWeak<SecondBase> ref { raw };
    CZWeak<CZObject> base { raw };
    ref.setOnDestroyCallback([&](SecondBase *o) { destroyed = o; });
    EXPECT_EQ(ref->value, 5);
    EXPECT_EQ(ref.count(), 2u);
    { CZWeak<SecondBase> copy { ref }; EXPECT_EQ(base.count(), 3u); }
    EXPECT_EQ(base.count(), 2u);
    object.reset();
    EXPECT_FALSE(ref);
    EXPECT_FALSE(base);
    EXPECT_EQ(destroyed, raw);
}

TEST(Weak, ForwardDeclaredClasses)
{
    auto object { std::make_unique<Forward>() };
    Holder a, b;
    a.ref.reset(object.get());
    Copy(a, b);
    EXPECT_EQ(b.ref.get(), object.get());
    EXPECT_EQ(a.ref.count(), 2u);
    object.reset();
    EXPECT_FALSE(a.ref);
    EXPECT_FALSE(b.ref);
}

TEST(Weak, NoNewReferencesOnceDestructionIsNotified)
{
    Object object;
    CZWeak<Object> before { &object };
    int notified { 0 };
    object.onDestroy.subscribe(&object, [&](CZObject*) { notified++; });
    object.notifyDestruction();
    CZWeak<Object> after { &object };
    EXPECT_FALSE(before);
    EXPECT_FALSE(after);
    object.notifyDestruction();
    EXPECT_EQ(notified, 1);
}

/* Events */

TEST_F(Events, SendAcceptsAndReturnsTheResult)
{
    Object object;
    CZCloseEvent e;
    e.ignore();
    EXPECT_TRUE(core->sendEvent(e, object));
    EXPECT_TRUE(e.isAccepted());

    object.onEvent = [](const CZEvent &e) { e.ignore(); return false; };
    EXPECT_FALSE(core->sendEvent(e, object));
    EXPECT_FALSE(e.isAccepted());
}

TEST_F(Events, FiltersGoFirstTheLastInstalledBeforeAll)
{
    Object target, a, b;
    std::vector<char> order;
    a.onFilter = [&](CZObject &) { order.push_back('a'); return false; };
    b.onFilter = [&](CZObject &) { order.push_back('b'); return false; };
    target.installEventFilter(&a);
    target.installEventFilter(&b);
    core->sendEvent(CZCloseEvent(), target);
    EXPECT_EQ(order, (std::vector { 'b', 'a' }));
    EXPECT_EQ(target.events, 1);

    // Again: moved to the front, not duplicated
    order.clear();
    target.installEventFilter(&a);
    core->sendEvent(CZCloseEvent(), target);
    EXPECT_EQ(order, (std::vector { 'a', 'b' }));

    // Stopped
    order.clear();
    a.onFilter = [&](CZObject &) { return true; };
    EXPECT_TRUE(core->sendEvent(CZCloseEvent(), target));
    EXPECT_TRUE(order.empty());
    EXPECT_EQ(target.events, 2);

    target.removeEventFilter(&a);
    target.removeEventFilter(&a);
    core->sendEvent(CZCloseEvent(), target);
    EXPECT_EQ(target.events, 3);
}

TEST_F(Events, FiltersAreRemovedWithEitherObject)
{
    Object target;
    {
        Object filter;
        target.installEventFilter(&filter);
    }
    EXPECT_TRUE(core->sendEvent(CZCloseEvent(), target));
    EXPECT_EQ(target.events, 1);

    Object filter;
    {
        Object other;
        other.installEventFilter(&filter);
    }
    target.installEventFilter(&filter);
    core->sendEvent(CZCloseEvent(), target);
    EXPECT_EQ(filter.filtered, 1);
}

TEST_F(Events, FilterThatRemovesItself)
{
    Object target, a, b, c;

    for (auto *filter : { &a, &b, &c })
        target.installEventFilter(filter);

    b.onFilter = [&](CZObject &o) { o.removeEventFilter(&b); return false; };
    core->sendEvent(CZCloseEvent(), target);
    core->sendEvent(CZCloseEvent(), target);
    EXPECT_EQ(a.filtered, 2);
    EXPECT_EQ(b.filtered, 1);
    EXPECT_EQ(c.filtered, 2);
    EXPECT_EQ(target.events, 2);
}

TEST_F(Events, FilterThatDestroysTheNextOne)
{
    Object target, first;
    auto next { std::make_unique<Object>() };
    target.installEventFilter(next.get());
    target.installEventFilter(&first);
    first.onFilter = [&](CZObject &) { next.reset(); return false; };
    core->sendEvent(CZCloseEvent(), target);
    EXPECT_EQ(target.events, 1);
}

TEST_F(Events, FilterThatDestroysTheTarget)
{
    auto target { std::make_unique<Object>() };
    Object first, last;
    target->installEventFilter(&last);
    target->installEventFilter(&first);
    first.onFilter = [&](CZObject &) { target.reset(); return false; };
    core->sendEvent(CZCloseEvent(), *target);
    EXPECT_EQ(target, nullptr);
    EXPECT_EQ(last.filtered, 0);
}

TEST_F(Events, PostedOnesArriveInOrderFromTheLoop)
{
    Object object;
    std::vector<UInt32> serials;
    object.onEvent = [&](const CZEvent &e) { serials.push_back(e.serial); return true; };
    auto a { std::make_shared<CZCloseEvent>() }, b { std::make_shared<CZCloseEvent>() };
    core->postEvent(a, object);
    core->postEvent(b, object);
    core->postEvent(nullptr, object);
    EXPECT_TRUE(serials.empty());
    core->dispatch(-1); // Posting wakes it up
    EXPECT_EQ(serials, (std::vector { a->serial, b->serial }));
}

TEST_F(Events, PostedOnesAreDroppedWithTheirObject)
{
    auto object { std::make_unique<Object>() };
    Object other;
    int events { 0 };
    object->onEvent = [&](const CZEvent &) { events++; return true; };
    core->postEvent(std::make_shared<CZCloseEvent>(), *object);
    core->postEvent(std::make_shared<CZCloseEvent>(), other);
    object.reset();
    core->dispatch(0);
    EXPECT_EQ(events, 0);
    EXPECT_EQ(other.events, 1);
}

TEST_F(Events, DestroyEventDeletesTheObject)
{
    auto *object { new Object() };
    CZWeak<Object> ref { object };
    core->postEvent(std::make_shared<CZDestroyEvent>(), *object);
    core->postEvent(std::make_shared<CZCloseEvent>(), *object);
    EXPECT_TRUE(ref);
    core->dispatch(0);
    EXPECT_FALSE(ref);
}

TEST_F(Events, DispatchPostedEventsIsBounded)
{
    Object object;
    object.onEvent = [&](const CZEvent &) { core->postEvent(std::make_shared<CZCloseEvent>(), object); return true; };
    core->postEvent(std::make_shared<CZCloseEvent>(), object);
    core->dispatchPostedEvents();
    EXPECT_GT(object.events, 1); // Also the ones posted meanwhile...
    EXPECT_LT(object.events, 100); // ...but not forever
}

TEST(EventTypes, CopyAndRanges)
{
    CZCloseEvent e;
    e.ignore();
    const auto copy { e.copy() };
    EXPECT_EQ(copy->type(), CZEvent::Type::Close);
    EXPECT_EQ(copy->serial, e.serial);
    EXPECT_FALSE(copy->isAccepted());
    EXPECT_NE(CZCloseEvent().serial, e.serial);
    EXPECT_FALSE(e.isInputEvent());
    EXPECT_TRUE(e.typeIsAnyOf(CZEvent::Type::Destroy, CZEvent::Type::Close));
    EXPECT_FALSE(e.typeIsAnyOf(CZEvent::Type::Destroy));
}
