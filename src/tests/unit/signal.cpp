#include <CZ/Core/CZObject.h>
#include <gtest/gtest.h>
#include <memory>
#include <string>
#include <vector>

using namespace CZ;

TEST(Signal, NotifiesEveryListenerWithTheArguments)
{
    CZObject owner;
    CZSignal<int, const std::string &> signal;
    std::vector<std::string> got;
    signal.subscribe(&owner, [&](int n, const std::string &s) { got.push_back("a" + std::to_string(n) + s); });
    signal.subscribe(&owner, [&](int n, const std::string &s) { got.push_back("b" + std::to_string(n) + s); });
    signal.notify(1, "x");
    signal.notify(2, "y");
    EXPECT_EQ(got, (std::vector<std::string> { "a1x", "b1x", "a2y", "b2y" }));
}

TEST(Signal, EndsWithItsOwnerItsSignalOrTheListener)
{
    int calls { 0 };
    auto signal { std::make_unique<CZSignal<>>() };
    auto owner { std::make_unique<CZObject>() };
    CZObject other;
    signal->subscribe(owner.get(), [&]{ calls++; });
    auto *listener { signal->subscribe(&other, [&]{ calls += 10; }) };
    signal->subscribe(&other, [&]{ calls += 100; });
    signal->notify();
    EXPECT_EQ(calls, 111);

    owner.reset();
    signal->notify();
    EXPECT_EQ(calls, 221);

    delete listener;
    signal->notify();
    EXPECT_EQ(calls, 321);

    signal.reset(); // Then the owner has nothing left to remove
}

TEST(Signal, SubscribedDuringAnEmission)
{
    CZObject owner;
    CZSignal<> signal;
    int first { 0 }, added { 0 };
    signal.subscribe(&owner, [&]
    {
        if (first++ == 0)
            for (int i = 0; i < 50; i++) // Enough to reallocate the listeners
                signal.subscribe(&owner, [&]{ added++; });
    });
    signal.notify();
    EXPECT_EQ(first, 1);
    EXPECT_EQ(added, 0);
    signal.notify();
    EXPECT_EQ(first, 2);
    EXPECT_EQ(added, 50);
}

TEST(Signal, OwnersDestroyedDuringAnEmission)
{
    CZSignal<> signal;
    std::vector<std::unique_ptr<CZObject>> owners;
    std::vector<int> calls(6, 0);

    for (int i = 0; i < 6; i++)
        owners.emplace_back(std::make_unique<CZObject>());

    for (int i = 0; i < 6; i++)
        signal.subscribe(owners[i].get(), [&, i]
        {
            calls[i]++;

            if (i == 2)
            {
                owners[0].reset(); // Already notified
                owners[4].reset(); // Pending
            }
        });

    signal.notify();
    EXPECT_EQ(calls, (std::vector { 1, 1, 1, 1, 0, 1 })); // Each once, the destroyed one never
}

TEST(Signal, OnDestroy)
{
    CZObject watcher;
    CZObject *destroyed { nullptr };
    auto object { std::make_unique<CZObject>() };
    auto *address { object.get() };
    object->onDestroy.subscribe(&watcher, [&](CZObject *o) { destroyed = o; });
    object.reset();
    EXPECT_EQ(destroyed, address);
}

TEST(Signal, DestroyedDuringAnEmission)
{
    CZObject owner;
    auto signal { std::make_unique<CZSignal<int>>() };
    int calls { 0 };
    signal->subscribe(&owner, [&](int) { calls++; });
    signal->subscribe(&owner, [&](int) { calls += 10; signal.reset(); });
    signal->subscribe(&owner, [&](int) { calls += 100; });
    signal->notify(1);
    EXPECT_EQ(calls, 11);
}

TEST(Signal, DestroyedDuringANestedEmission)
{
    CZObject owner;
    auto signal { std::make_unique<CZSignal<int>>() };
    int calls { 0 };
    signal->subscribe(&owner, [&](int n)
    {
        calls++;

        if (n > 0)
            signal->notify(n - 1);
        else
            signal.reset();
    });
    signal->subscribe(&owner, [&](int) { calls += 100; });
    signal->notify(3);
    EXPECT_EQ(calls, 4);
}

TEST(Signal, ListenersChangedDuringANestedEmission)
{
    CZObject owner;
    CZSignal<int> signal;
    int first { 0 }, added { 0 };
    signal.subscribe(&owner, [&](int n)
    {
        first++;

        if (n > 0)
            signal.notify(n - 1);
        else
            for (int i = 0; i < 50; i++) // Enough to reallocate the listeners, also of the outer emission
                signal.subscribe(&owner, [&](int) { added++; });
    });
    signal.notify(1);
    EXPECT_EQ(first, 2);
    EXPECT_EQ(added, 0);
    signal.notify(1); // The new ones, by the nested emission only
    EXPECT_EQ(first, 4);
    EXPECT_EQ(added, 50);
}
