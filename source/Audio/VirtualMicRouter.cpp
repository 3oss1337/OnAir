#include "VirtualMicRouter.h"

#include <algorithm>
#include <cctype>

namespace radiomic::virtualmic
{

namespace
{
std::string toLower(std::string s)
{
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return s;
}

bool contains(const std::string& lowerHaystack, std::string_view needle)
{
    return lowerHaystack.find(toLower(std::string(needle))) != std::string::npos;
}

std::string replaceFirstCaseInsensitive(const std::string& name, std::string_view from, std::string_view to)
{
    const std::string lower = toLower(name);
    const std::string needle = toLower(std::string(from));
    const auto pos = lower.find(needle);
    if (pos == std::string::npos)
        return name;
    return name.substr(0, pos) + std::string(to) + name.substr(pos + needle.size());
}
}

const std::array<CableFamily, 7>& knownFamilies()
{
    static const std::array<CableFamily, 7> families = {{
        {"CABLE-A Input", "CABLE-A Output", "VB-CABLE A"},
        {"CABLE-B Input", "CABLE-B Output", "VB-CABLE B"},
        {"CABLE Input", "CABLE Output", "VB-CABLE"},
        {"VoiceMeeter VAIO3 Input", "VoiceMeeter VAIO3 Output", "VoiceMeeter VAIO3"},
        {"VoiceMeeter Aux Input", "VoiceMeeter Aux Output", "VoiceMeeter Aux"},
        {"VoiceMeeter Input", "VoiceMeeter Output", "VoiceMeeter"},
        {"Scream", "Scream", "Scream"}
    }};
    return families;
}

DeviceClassification classify(const std::string& outputDeviceName)
{
    DeviceClassification result;
    result.deviceName = outputDeviceName;

    const std::string lower = toLower(outputDeviceName);
    for (const auto& family : knownFamilies())
    {
        if (contains(lower, family.inputFragment))
        {
            result.kind = DeviceKind::VirtualCable;
            result.family = std::string(family.displayName);
            result.peerDeviceName = replaceFirstCaseInsensitive(outputDeviceName, family.inputFragment, family.outputFragment);
            return result;
        }
    }
    return result;
}

bool isLikelyVirtualCable(const std::string& outputDeviceName)
{
    return classify(outputDeviceName).kind == DeviceKind::VirtualCable;
}

std::vector<DeviceClassification> findVirtualCables(const std::vector<std::string>& outputDeviceNames)
{
    std::vector<DeviceClassification> found;
    for (const auto& name : outputDeviceNames)
    {
        auto c = classify(name);
        if (c.kind == DeviceKind::VirtualCable)
            found.push_back(std::move(c));
    }
    return found;
}

std::string guidanceFor(const std::string& selectedOutputDeviceName)
{
    const auto c = classify(selectedOutputDeviceName);
    if (c.kind == DeviceKind::VirtualCable)
        return "Virtual cable detected (" + c.family + "). In other apps select \"" + c.peerDeviceName
               + "\" as the microphone. Enable Monitor output and unmute to feed it.";
    return "Selected output is not a recognized virtual cable. Other apps cannot use it as a microphone. "
           "Install a virtual cable (e.g. VB-CABLE) or use the in-house driver (not implemented).";
}

std::string hintFor(bool virtualMicEnabled, const std::string& selectedOutputDeviceName)
{
    if (!virtualMicEnabled)
        return "Output target: monitor only (headphones/speakers). See docs/virtual-microphone.md.";
    if (selectedOutputDeviceName.empty() || selectedOutputDeviceName == "(none)")
        return "Virtual mic: select a virtual cable device as the output.";
    return guidanceFor(selectedOutputDeviceName);
}

} 
