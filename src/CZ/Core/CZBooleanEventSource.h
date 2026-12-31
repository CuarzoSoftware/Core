#ifndef CZ_CZBOOLEANEVENTSOURCE_H
#define CZ_CZBOOLEANEVENTSOURCE_H

#include <CZ/Core/CZEventSource.h>
#include <atomic>
#include <memory>

/**
 * @brief A toggleable event source.
 *
 * When enabled, this event source wakes up the main loop. Once processed,
 * it disables itself and the provided callback is triggered. The event source can be re-enabled
 * during the callback or at any later time using `setState()`.
 *
 * Internally, it uses an `eventfd`.
 */
class CZ::CZBooleanEventSource final : public CZObject
{
public:

    /**
     * @brief Callback function type. Called when the event is triggered.
     */
    using Callback = std::function<void(CZBooleanEventSource *source)>;

    /**
     * @brief Creates an CZBooleanEventSource.
     *
     * @param callback The callback function to be triggered (optional).
     * @param enabled Initial state of the event source.
     * @return A shared pointer to the created CZBooleanEventSource, or `nullptr` on failure.
     */
    static std::shared_ptr<CZBooleanEventSource> Make(bool enabled, const Callback &callback) noexcept;

    /**
     * @brief Gets the current state of the event source.
     */
    bool state() const noexcept;

    /**
     * @brief Sets the state of the event source.
     *
     * It can be enabled from any thread.
     */
    void setState(bool enabled) noexcept;

    ~CZBooleanEventSource() noexcept;

private:
    CZBooleanEventSource(bool enabled, const Callback &callback) noexcept;
    std::shared_ptr<CZEventSource> m_source;
    Callback m_callback { nullptr };
    std::atomic<bool> m_state;
};

#endif // CZ_CZBOOLEANEVENTSOURCE_H
