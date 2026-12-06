// Phase 0 smoke test.
//
// Verifies the test target builds, links, runs, and reports results, and
// that C++20 is active. Real DSP unit tests are added per phase
// (docs/plan.md: "Add tests with each DSP feature; do not defer all tests
// until the end."). AGENTS.md rule 4: test every DSP module independently.
//
// Output goes to stdout/stderr so CTest `--output-on-failure` can capture it
// on every platform (juce::Logger::outputDebugString is not captured).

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

// C++20 detection that works on MSVC (where `__cplusplus` is 199711L unless
// `/Zc:__cplusplus` is passed; `_MSVC_LANG` always reflects the real mode).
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

} // namespace

int main()
{
    // --- Toolchain sanity -------------------------------------------------
    check(isCpp20OrLater(),
          "C++20 not active; reported standard=" + std::to_string(reportedCppStandard()));

    // --- Trivial deterministic math sanity (no DSP claimed yet) -----------
    constexpr float sampleRate = 48000.0f;
    check(sampleRate > 0.0f, "sample rate positive");

    const double hz = 440.0;
    const double periodSamples = sampleRate / hz;
    check(std::isfinite(periodSamples), "period finite");
    check(periodSamples > 1.0, "period > 1 sample at 48 kHz / 440 Hz");

    // --- JUCE linkage sanity ---------------------------------------------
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
