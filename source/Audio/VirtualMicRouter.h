#pragma once

#include <array>
#include <string>
#include <string_view>
#include <vector>

namespace radiomic::virtualmic
{

enum class DeviceKind
{
    Unknown,
    VirtualCable
};

struct CableFamily
{
    std::string_view inputFragment;
    std::string_view outputFragment;
    std::string_view displayName;
};

struct DeviceClassification
{
    std::string deviceName;
    DeviceKind kind = DeviceKind::Unknown;
    std::string family;
    std::string peerDeviceName;
};

[[nodiscard]] const std::array<CableFamily, 7>& knownFamilies();
[[nodiscard]] DeviceClassification classify(const std::string& outputDeviceName);
[[nodiscard]] bool isLikelyVirtualCable(const std::string& outputDeviceName);
[[nodiscard]] std::vector<DeviceClassification> findVirtualCables(const std::vector<std::string>& outputDeviceNames);
[[nodiscard]] std::string guidanceFor(const std::string& selectedOutputDeviceName);
[[nodiscard]] std::string hintFor(bool virtualMicEnabled, const std::string& selectedOutputDeviceName);

} 
