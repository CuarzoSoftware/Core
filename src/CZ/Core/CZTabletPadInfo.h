#ifndef CZ_CZTABLETPADINFO_H
#define CZ_CZTABLETPADINFO_H

#include <CZ/Core/Cuarzo.h>
#include <vector>

/**
 * @brief The buttons, rings, strips and dials of a tablet's pad (see CZInputDevice::padInfo).
 *
 * Each of them belongs to one group. They're identified by their index in the whole pad, not in the group.
 */
struct CZ::CZTabletPadInfo
{
    /**
     * @brief Set of controls that change mode together.
     *
     * With modes, a single control can have many actions, e.g. a ring that zooms or scrolls.
     */
    struct Group
    {
        std::vector<UInt32> buttons; ///< Indices of its buttons.
        std::vector<UInt32> rings;   ///< Indices of its rings.
        std::vector<UInt32> strips;  ///< Indices of its strips.
        std::vector<UInt32> dials;   ///< Indices of its dials.
        UInt32 modes { 1 };          ///< Number of modes (1: it has no others to switch to).
    };

    /** @brief Number of buttons in the pad. */
    UInt32 buttonCount { 0 };

    /** @brief The groups, at least one in a valid pad. */
    std::vector<Group> groups;
};

#endif // CZ_CZTABLETPADINFO_H
