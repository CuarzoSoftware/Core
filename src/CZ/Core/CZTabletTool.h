#ifndef CZ_CZTABLETTOOL_H
#define CZ_CZTABLETTOOL_H

#include <CZ/Core/CZObject.h>
#include <CZ/Core/CZBitset.h>
#include <memory>

struct libinput_tablet_tool;
struct zwp_tablet_tool_v2;

/**
 * @brief A physical tool used on a graphics tablet, e.g. a pen.
 *
 * Each end of a pen is a tool of its own (e.g. a @ref Pen and an @ref Eraser).
 *
 * The same object is used each time the tool comes near the tablet, so it can be used to remember
 * something for each one (e.g. its brush).
 *
 * @see CZTabletToolSample
 */
class CZ::CZTabletTool : public CZObject
{
public:

    /**
     * @brief Tool types.
     *
     * The values match those of the `BTN_TOOL_*` macros and the Wayland protocol.
     */
    enum Type : UInt32
    {
        Pen      = 0x140, ///< Pen
        Eraser   = 0x141, ///< Eraser
        Brush    = 0x142, ///< Brush
        Pencil   = 0x143, ///< Pencil
        Airbrush = 0x144, ///< Airbrush
        Finger   = 0x145, ///< Finger
        Mouse    = 0x146, ///< Mouse used on the tablet
        Lens     = 0x147  ///< Mouse with a lens, for precision
    };

    /** @brief The axes a tool has, besides its position. */
    enum Capability : UInt8
    {
        Tilt     = static_cast<UInt8>(1) << 0, ///< CZTabletToolSample::tilt
        Pressure = static_cast<UInt8>(1) << 1, ///< CZTabletToolSample::pressure
        Distance = static_cast<UInt8>(1) << 2, ///< CZTabletToolSample::distance
        Rotation = static_cast<UInt8>(1) << 3, ///< CZTabletToolSample::rotation
        Slider   = static_cast<UInt8>(1) << 4, ///< CZTabletToolSample::slider
        Wheel    = static_cast<UInt8>(1) << 5  ///< CZTabletToolSample::wheelDegrees and CZTabletToolSample::wheelClicks
    };

    /** @brief Indicates which member of NativeHandle is valid. */
    enum class NativeHandleType
    {
        None,         ///< No native handle.
        Libinput,     ///< NativeHandle::libinput
        WlTabletTool, ///< NativeHandle::wlTabletTool
        Other         ///< NativeHandle::other
    };

    /** @brief Backend-specific handle of the tool, see NativeHandleType. */
    union NativeHandle
    {
        void *other;                      ///< Handle of another type.
        libinput_tablet_tool *libinput;   ///< libinput tool.
        zwp_tablet_tool_v2 *wlTabletTool; ///< Wayland tool.
    };

    /** @brief Creates a tool with the given properties. */
    static std::shared_ptr<CZTabletTool> Make(Type type = Pen, CZBitset<Capability> caps = 0, UInt64 serial = 0, UInt64 hardwareId = 0,
        NativeHandleType nativeHandleType = NativeHandleType::None, NativeHandle nativeHandle = {}) noexcept
    {
        return std::shared_ptr<CZTabletTool>(new CZTabletTool(type, caps, serial, hardwareId, nativeHandleType, nativeHandle));
    }

    /** @brief What kind of tool it is. */
    Type type;

    /** @brief The axes the tool has. */
    CZBitset<Capability> caps;

    /**
     * @brief Unique serial number of the physical tool, 0 if it doesn't have one.
     *
     * Tools without it can't be told apart from others of the same type, nor recognized on another tablet.
     */
    UInt64 serial;

    /** @brief Vendor-specific identifier of the tool's model, 0 if unknown. */
    UInt64 hardwareId;

    /** @brief Native data structure used by the current input backend. */
    NativeHandle nativeHandle;

    /** @brief Which member of @ref nativeHandle is valid. */
    NativeHandleType nativeHandleType;

private:
    CZTabletTool(Type type, CZBitset<Capability> caps, UInt64 serial, UInt64 hardwareId, NativeHandleType nativeHandleType, NativeHandle nativeHandle) noexcept :
        type(type), caps(caps), serial(serial), hardwareId(hardwareId), nativeHandle(nativeHandle), nativeHandleType(nativeHandleType) {}
};

#endif // CZ_CZTABLETTOOL_H
