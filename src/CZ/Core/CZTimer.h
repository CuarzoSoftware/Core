#ifndef CZ_CZTIMER_H
#define CZ_CZTIMER_H

#include <CZ/Core/CZEventSource.h>
#include <sys/timerfd.h>
#include <chrono>
#include <memory>

/**
 * @brief Timer Event Source.
 *
 * This class represents a timer object that can execute a callback function
 * after a specified timeout in milliseconds.
 */
class CZ::CZTimer : public CZObject
{
public:
    /**
     * @brief Callback function type. Called on timeout.
     */
    using Callback = std::function<void(CZTimer*)>;

    /**
     * @brief Constructs a reusable timer.
     *
     * The timer is not started immediately and is not destroyed after finishing.
     * After the callback is triggered, the timer is disabled until start() is called
     * again within or outside the callback.
     *
     * @param callback The callback function to be called when the timer event is triggered.
     */
    CZTimer(const Callback &callback = nullptr) noexcept;

    /**
     * @brief Creates a one-shot timer.
     *
     * This static method creates a one-shot timer that is automatically destroyed after the timeout,
     * except if start() is called from the callback.
     *
     * @param timeoutMs The timeout in milliseconds.
     * @param callback The callback function to be called when the timer event is triggered.
     */
    static void OneShot(UInt32 timeoutMs, const Callback &callback) noexcept;

    /**
     * @brief Destroys the CZTimer object without triggering the callback if running.
     */
    ~CZTimer() noexcept;

    /**
     * @brief Starts the timer.
     *
     * Starts the timer with the specified timeout in milliseconds. If the timer
     * is already running, it will be restarted with the new timeout and the previous callback
     * will not be triggered.
     *
     * @note If no callback was provided, the timer will not start.
     *
     * @param timeoutMs The timeout in milliseconds. Even if passing 0, the callback will be triggered later by the event loop.
     */
    void start(UInt32 timeoutMs) noexcept;

    /**
     * @brief Stops the timer.
     *
     * Stops the timer if it is currently running.
     *
     * @param notifyIfRunning If `true`, the callback will be called if the timer is running.
     */
    void stop(bool notifyIfRunning = false) noexcept;

    /**
     * @brief Sets the callback function.
     *
     * Sets the callback function to be called when the timer event is triggered.
     *
     * @param callback The callback function.
     */
    void setCallback(const Callback &callback) noexcept;

    /**
     * @brief Gets the callback function.
     *
     * Returns the callback function that is set for the timer.
     *
     * @return The callback function.
     */
    const Callback &callback() const noexcept;

    /**
     * @brief Gets the timeout.
     *
     * Returns the timeout value in milliseconds.
     *
     * @return The timeout in milliseconds.
     */
    UInt32 timeoutMs() const noexcept;

    /**
     * @brief Checks if the timer is running.
     *
     * @return `true` if the timer is running, `false` otherwise.
     */
    bool running() const noexcept;

private:
    friend class CZCore;
    CZTimer(bool oneShoot, const Callback &callback, UInt64 timeoutMs) noexcept;
    void init() noexcept;
    class Imp;
    std::unique_ptr<Imp> m_imp;
};
#endif // CZ_CZTIMER_H
