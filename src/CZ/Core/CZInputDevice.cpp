#include <CZ/Core/CZInputDevice.h>

using namespace CZ;

std::shared_ptr<CZInputDevice> CZInputDevice::Make(CZBitset<Capability> caps, const std::string &name,
    UInt32 vendorId, UInt32 productId, NativeHandleType nativeHandleType, NativeHandle nativeHandle) noexcept
{
    return std::shared_ptr<CZInputDevice>(new CZInputDevice(caps, name, vendorId, productId, nativeHandleType, nativeHandle));
}

CZInputDevice::CZInputDevice(CZBitset<Capability> caps, const std::string &name, UInt32 vendorId, UInt32 productId, NativeHandleType nativeHandleType, NativeHandle nativeHandle) noexcept :
    caps(caps), name(name), productId(productId), vendorId(vendorId), nativeHandle(nativeHandle), nativeHandleType(nativeHandleType) {}

CZInputDevice::~CZInputDevice() noexcept = default;
