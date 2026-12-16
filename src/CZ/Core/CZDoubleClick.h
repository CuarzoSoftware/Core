#ifndef CZ_CZDOUBLECLICK_H
#define CZ_CZDOUBLECLICK_H

#include <CZ/Core/CZMouseSettings.h>
#include <CZ/Core/CZTime.h>

/**
 * @brief Tells double clicks apart, with the interval the user chose (CZMouseSettings::DoubleClickMs()).
 *
 * Keep one per thing that can be clicked, and call press() once per press (or per click):
 *
 * @code
 * if (m_doubleClick.press())
 *     open();
 * @endcode
 */
class CZ::CZDoubleClick
{
public:
    /**
     * @brief Registers a press, returning whether it's the second one of a double click.
     *
     * A third press is the first of the next double click.
     */
    bool press() noexcept
    {
        const UInt64 now { CZTime::Ms() };
        const bool twice { m_lastMs != 0 && now - m_lastMs < CZMouseSettings::DoubleClickMs() };
        m_lastMs = twice ? 0 : now;
        return twice;
    }

    /** @brief Forgets the last press (e.g. it started a drag). */
    void reset() noexcept { m_lastMs = 0; }

private:
    UInt64 m_lastMs { 0 };
};

#endif // CZ_CZDOUBLECLICK_H
