#ifndef CZ_CZBATTERY_H
#define CZ_CZBATTERY_H

#include <CZ/Core/Cuarzo.h>
#include <string>

/**
 * @brief The computer's battery, and the icon that shows how it is.
 *
 * Read() asks the kernel directly, for programs that can't or don't want to depend on UPower (e.g.
 * the lock screen): poll it. Those that use UPower get its changes with CZ::SVStatus (cz-services).
 */
struct CZ::CZBattery
{
    /// What it's doing (like UPower's states).
    enum State
    {
        Discharging,
        Charging,
        Full,     ///< On AC, fully charged
        PluggedIn ///< On AC, not charging (e.g. because of a charge threshold)
    };

    /// The laptop's batteries (not devices', e.g. a mouse's), combined. @ref present is false without one.
    static CZBattery Read() noexcept;

    /**
     * @brief The symbolic icon of a battery at @p percent: `battery-level-{0..100}[-charging|-charged|-plugged-in]-symbolic`.
     */
    static std::string IconName(double percent, State state) noexcept;

    bool present { false };         ///< There's a battery
    int percent { 0 };              ///< How charged it is, 0 to 100
    State state { Discharging };    ///< What it's doing

    /// The symbolic icon that shows how it is, see IconName().
    std::string iconName() const noexcept { return IconName(percent, state); }
};

#endif // CZ_CZBATTERY_H
