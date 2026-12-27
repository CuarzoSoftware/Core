#ifndef CZ_CZTABLETTOOLSAMPLE_H
#define CZ_CZTABLETTOOLSAMPLE_H

#include <CZ/Core/CZBitset.h>
#include <CZ/Core/CZTabletTool.h>
#include <CZ/skia/core/SkPoint.h>
#include <memory>

/**
 * @brief The complete state of a tablet tool when an event happened (see CZInputEvent::pen).
 *
 * Every axis has its current value, also those that didn't change. The ones the tool doesn't have
 * (see CZTabletTool::caps) keep their default value.
 */
struct CZ::CZTabletToolSample
{
    /** @brief Axes that may change, see @ref changedAxes. */
    enum Axis : UInt8
    {
        Position = static_cast<UInt8>(1) << 0, ///< The position of the tool.
        Pressure = static_cast<UInt8>(1) << 1, ///< @ref pressure
        Distance = static_cast<UInt8>(1) << 2, ///< @ref distance
        Tilt     = static_cast<UInt8>(1) << 3, ///< @ref tilt
        Rotation = static_cast<UInt8>(1) << 4, ///< @ref rotation
        Slider   = static_cast<UInt8>(1) << 5, ///< @ref slider
        Wheel    = static_cast<UInt8>(1) << 6  ///< @ref wheelDegrees and @ref wheelClicks
    };

    /** @brief The tool, never `nullptr` in the events sent by Cuarzo. */
    std::shared_ptr<CZTabletTool> tool;

    /** @brief The axes that changed since the previous sample. */
    CZBitset<Axis> changedAxes;

    /** @brief Whether the tip is touching the tablet. */
    bool tipDown { false };

    /**
     * @brief Position normalized to the tablet's area, in the range [0, 1].
     *
     * Only known by input backends: clients get the position in the events (e.g. CZTabletToolMoveEvent::pos).
     */
    SkPoint tabletPos { 0.f, 0.f };

    /** @brief Relative motion since the previous sample, for tools used like a mouse. Only known by input backends. */
    SkPoint delta { 0.f, 0.f };

    /** @brief Pressure of the tip, in the range [0, 1]. */
    Float32 pressure { 0.f };

    /** @brief Distance from the tablet, in the range [0, 1] (not in any physical unit). */
    Float32 distance { 0.f };

    /** @brief Tilt along each axis in degrees, 0 if perpendicular to the tablet. Positive towards the right and the bottom. */
    SkPoint tilt { 0.f, 0.f };

    /** @brief Rotation around the tool's own axis in degrees, clockwise from its natural position. */
    Float32 rotation { 0.f };

    /** @brief Position of the slider (e.g. an airbrush's), in the range [-1, 1], 0 if in its natural position. */
    Float32 slider { 0.f };

    /** @brief How much the wheel turned since the previous sample, in degrees. */
    Float32 wheelDegrees { 0.f };

    /** @brief How much the wheel turned since the previous sample, in discrete steps. */
    Int32 wheelClicks { 0 };
};

#endif // CZ_CZTABLETTOOLSAMPLE_H
