









#include <juce_core/juce_core.h>

#include <cmath>
#include <cstdio>
#include <string>

namespace
{

int g_failures = 0;

void check(bool condition, const std::string& message)
{
    if (!condition)
    {
        ++g_failures;
        std::fprintf(stderr, "FAIL: %s\n", message.c_str());
    }
}



bool isCpp20OrLater()
{
#if defined(_MSVC_LANG)
    return _MSVC_LANG >= 202002L;
#else
    return __cplusplus >= 202002L;
#endif
}

long reportedCppStandard()
{
#if defined(_MSVC_LANG)
    return _MSVC_LANG;
#else
    return __cplusplus;
#endif
}

} 

int main()
{
    
    check(isCpp20OrLater(),
          "C++20 not active; reported standard=" + std::to_string(reportedCppStandard()));

    
    constexpr float sampleRate = 48000.0f;
    check(sampleRate > 0.0f, "sample rate positive");

    const double hz = 440.0;
    const double periodSamples = sampleRate / hz;
    check(std::isfinite(periodSamples), "period finite");
    check(periodSamples > 1.0, "period > 1 sample at 48 kHz / 440 Hz");

    
    const juce::String name = "RadioMic";
    check(name.isNotEmpty(), "juce::String linked");

    if (g_failures == 0)
    {
        std::fprintf(stdout, "SMOKE TEST PASSED\n");
        return 0;
    }

    std::fprintf(stderr, "SMOKE TEST FAILED: %d failure(s)\n", g_failures);
    return 1;
}
