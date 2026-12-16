#ifndef CZ_CZCUBICBEZIER_H
#define CZ_CZCUBICBEZIER_H

#include <CZ/Core/Cuarzo.h>
#include <cmath>

/**
 * @brief CSS / Core Animation style timing function: cubic-bezier(x1, y1, x2, y2).
 *
 * For curves CZEase doesn't have, or given by a design. Maps a linear progress t in [0, 1] to the eased progress, solving x(s) = t for the curve
 * parameter s (Newton-Raphson with a bisection fallback) and returning y(s).
 */
class CZ::CZCubicBezier
{
public:
    /// The curve from (0, 0) to (1, 1) with the control points (@p x1, @p y1) and (@p x2, @p y2).
    constexpr CZCubicBezier(Float64 x1, Float64 y1, Float64 x2, Float64 y2) noexcept :
        m_cx(3.0 * x1), m_bx(3.0 * (x2 - x1) - 3.0 * x1), m_ax(1.0 - 3.0 * x1 - (3.0 * (x2 - x1) - 3.0 * x1)),
        m_cy(3.0 * y1), m_by(3.0 * (y2 - y1) - 3.0 * y1), m_ay(1.0 - 3.0 * y1 - (3.0 * (y2 - y1) - 3.0 * y1)) {}

    /// The eased progress at @p t (0 to 1).
    Float64 operator()(Float64 t) const noexcept
    {
        if (t <= 0.0) return 0.0;
        if (t >= 1.0) return 1.0;
        return sampleY(solveX(t));
    }

private:
    Float64 sampleX(Float64 s) const noexcept { return ((m_ax * s + m_bx) * s + m_cx) * s; }
    Float64 sampleY(Float64 s) const noexcept { return ((m_ay * s + m_by) * s + m_cy) * s; }
    Float64 sampleDX(Float64 s) const noexcept { return (3.0 * m_ax * s + 2.0 * m_bx) * s + m_cx; }

    Float64 solveX(Float64 x) const noexcept
    {
        Float64 s { x };

        for (int i = 0; i < 8; i++)
        {
            const Float64 err { sampleX(s) - x };
            if (std::fabs(err) < 1e-7) return s;
            const Float64 d { sampleDX(s) };
            if (std::fabs(d) < 1e-6) break;
            s -= err / d;
        }

        Float64 lo { 0.0 }, hi { 1.0 };
        s = x;

        while (lo < hi)
        {
            const Float64 v { sampleX(s) };
            if (std::fabs(v - x) < 1e-7) return s;
            if (x > v) lo = s; else hi = s;
            if (hi - lo < 1e-9) break;
            s = (lo + hi) * 0.5;
        }

        return s;
    }

    Float64 m_cx, m_bx, m_ax, m_cy, m_by, m_ay;
};

#endif // CZ_CZCUBICBEZIER_H
