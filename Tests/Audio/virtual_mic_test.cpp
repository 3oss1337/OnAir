#include <cstdio>
#include <string>
#include <vector>

#include "Audio/VirtualMicRouter.h"

namespace
{
int g_failures = 0, g_checks = 0;
void check(bool c, const std::string& m) { ++g_checks; if (!c) { ++g_failures; std::fprintf(stderr, "FAIL: %s\n", m.c_str()); } }
bool containsText(const std::string& hay, const std::string& needle) { return hay.find(needle) != std::string::npos; }

void testClassifyKnownCables()
{
    using namespace radiomic::virtualmic;

    auto vb = classify("CABLE Input (VB-Audio Virtual Cable)");
    check(vb.kind == DeviceKind::VirtualCable, "VB-CABLE classified");
    check(vb.family == "VB-CABLE", "VB-CABLE family");
    check(vb.peerDeviceName == "CABLE Output (VB-Audio Virtual Cable)", "VB-CABLE peer");

    auto vbA = classify("CABLE-A Input (VB-Audio Virtual Cable A)");
    check(vbA.kind == DeviceKind::VirtualCable && vbA.peerDeviceName == "CABLE-A Output (VB-Audio Virtual Cable A)", "VB-CABLE A peer");

    auto vm = classify("VoiceMeeter Aux Input (VB-Audio VoiceMeeter AUX)");
    check(vm.kind == DeviceKind::VirtualCable && vm.peerDeviceName == "VoiceMeeter Aux Output (VB-Audio VoiceMeeter AUX)", "VoiceMeeter Aux peer");

    auto vmMain = classify("VoiceMeeter Input (VB-Audio VoiceMeeter VAIO)");
    check(vmMain.kind == DeviceKind::VirtualCable && vmMain.peerDeviceName == "VoiceMeeter Output (VB-Audio VoiceMeeter VAIO)", "VoiceMeeter peer");

    auto scream = classify("Scream (WDM)");
    check(scream.kind == DeviceKind::VirtualCable, "Scream classified");
    check(scream.peerDeviceName == "Scream (WDM)", "Scream peer is same name");
}

void testClassifyCaseInsensitiveAndUnknown()
{
    using namespace radiomic::virtualmic;
    check(classify("cable input").kind == DeviceKind::VirtualCable, "case-insensitive");
    check(classify("Speakers (Realtek High Definition Audio)").kind == DeviceKind::Unknown, "physical speakers unknown");
    check(classify("Headphones (2- USB Audio)").kind == DeviceKind::Unknown, "headphones unknown");
    check(classify("").kind == DeviceKind::Unknown, "empty unknown");
    check(!isLikelyVirtualCable("Speakers"), "speakers not cable");
    check(isLikelyVirtualCable("CABLE Input"), "CABLE Input is cable");
}

void testFindVirtualCables()
{
    using namespace radiomic::virtualmic;
    std::vector<std::string> devices = {"Speakers (Realtek)", "CABLE Input (VB-Audio Virtual Cable)", "Headphones", "VoiceMeeter Input"};
    auto found = findVirtualCables(devices);
    check(found.size() == 2, "finds two cables");
    check(found[0].family == "VB-CABLE", "first cable family");
    check(found[1].family == "VoiceMeeter", "second cable family");
    check(findVirtualCables({}).empty(), "empty list");
    check(findVirtualCables({"Speakers"}).empty(), "no cables");
}

void testGuidanceAndHint()
{
    using namespace radiomic::virtualmic;
    const std::string g = guidanceFor("CABLE Input (VB-Audio Virtual Cable)");
    check(containsText(g, "CABLE Output"), "guidance names peer mic");
    check(containsText(g, "Monitor output"), "guidance mentions monitor output");

    const std::string gu = guidanceFor("Speakers (Realtek)");
    check(containsText(gu, "not a recognized virtual cable"), "unknown guidance warns");
    check(containsText(gu, "not implemented"), "unknown guidance mentions driver status");

    const std::string hOff = hintFor(false, "CABLE Input");
    check(containsText(hOff, "monitor only"), "hint off = monitor only");

    const std::string hNone = hintFor(true, "(none)");
    check(containsText(hNone, "select a virtual cable"), "hint none asks selection");

    const std::string hOn = hintFor(true, "CABLE Input (VB-Audio Virtual Cable)");
    check(containsText(hOn, "CABLE Output"), "hint on names peer");

    const std::string hWarn = hintFor(true, "Speakers (Realtek)");
    check(containsText(hWarn, "not a recognized virtual cable"), "hint warns non-cable");
}

void testNoAutoSelectionSemantics()
{
    using namespace radiomic::virtualmic;
    const auto families = knownFamilies();
    check(families.size() == 7, "seven known families");
    for (const auto& f : families)
    {
        check(!f.inputFragment.empty() && !f.outputFragment.empty() && !f.displayName.empty(), "family fields non-empty");
    }
}
}

int main()
{
    testClassifyKnownCables();
    testClassifyCaseInsensitiveAndUnknown();
    testFindVirtualCables();
    testGuidanceAndHint();
    testNoAutoSelectionSemantics();
    if (g_failures == 0) { std::fprintf(stdout, "VIRTUAL MIC TESTS PASSED (%d checks)\n", g_checks); return 0; }
    std::fprintf(stderr, "VIRTUAL MIC TESTS FAILED: %d/%d\n", g_failures, g_checks);
    return 1;
}
