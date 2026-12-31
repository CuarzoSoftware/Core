#include <CZ/Core/CZTabletTool.h>

using namespace CZ;

std::shared_ptr<CZTabletTool> CZTabletTool::Make(Type type, CZBitset<Capability> caps, UInt64 serial, UInt64 hardwareId,
    NativeHandleType nativeHandleType, NativeHandle nativeHandle) noexcept
{
    return std::shared_ptr<CZTabletTool>(new CZTabletTool(type, caps, serial, hardwareId, nativeHandleType, nativeHandle));
}

CZTabletTool::CZTabletTool(Type type, CZBitset<Capability> caps, UInt64 serial, UInt64 hardwareId, NativeHandleType nativeHandleType, NativeHandle nativeHandle) noexcept :
    type(type), caps(caps), serial(serial), hardwareId(hardwareId), nativeHandle(nativeHandle), nativeHandleType(nativeHandleType) {}

CZTabletTool::~CZTabletTool() noexcept = default;
