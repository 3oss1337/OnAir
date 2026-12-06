// Phase 1 tests — pure pass-through + input conditioning + metering +
// AudioEngine real-time-safe callback behavior. No physical audio device
// required. (Hardware path + real-time verification are manual; see log.)
//
// AGENTS.md rule 4: test independently. No test framework dependency.

#include <cmath>
#include <cstdio>
#include <cstring>
#include <limits>
#include <string>
#include <vector>

#include "Audio/AudioEngine.h"
#include "Audio/InputConditioning.h"
#include "Audio/MeteringService.h"
#include "Audio/PassThrough.h"

namespace
{
int g_failures = 0;
int g_checks = 0;

void check(bool cond, const std::string& msg)
{
    ++g_checks;
    if (!cond)
    {
        ++g_failures;
        std::fprintf(stderr, "FAIL: %s\n", msg.c_str());
    }
}

bool nearly(float a, float b, float eps = 1e-6f) { return std::fabs(a - b) <= eps; }
bool nearlyD(double a, double b, double eps = 1e-6) { return std::fabs(a - b) <= eps; }

// ---- toFinite / input conditioning --------------------------------------
void testFiniteGuard()
{
    check(radiomic::toFinite(0.5f) == 0.5f, "finite passthrough");
    check(radiomic::toFinite(std::numeric_limits<float>::quiet_NaN()) == 0.0f, "NaN -> 0");
    check(radiomic::toFinite(std::numeric_limits<float>::infinity()) == 0.0f, "+Inf -> 0");
    check(radiomic::toFinite(-std::numeric_limits<float>::infinity()) == 0.0f, "-Inf -> 0");
}

void testInputConditioning()
{
    // Two channels, 2 samples each.
    float ch0[2] = {1.0f, 2.0f};
    float ch1[2] = {3.0f, 4.0f};
    const float* in[2] = {ch0, ch1};

    radiomic::InputSelection sel;
    sel.inputChannel = 0;
    check(nearly(radiomic::extractMonoSample(in, 2, 0, sel), 1.0f), "channel select 0 sample0");
    check(nearly(radiomic::extractMonoSample(in, 2, 1, sel), 2.0f), "channel select 0 sample1");

    sel.inputChannel = 1;
    check(nearly(radiomic::extractMonoSample(in, 2, 0, sel), 3.0f), "channel select 1 sample0");

    sel.inputChannel = 99; // out of range -> fall back to channel 0, no OOB
    check(nearly(radiomic::extractMonoSample(in, 2, 0, sel), 1.0f), "invalid channel falls back to 0");

    // mix all to mono (average)
    sel.mixAllInputsToMono = true;
    check(nearly(radiomic::extractMonoSample(in, 2, 0, sel), 2.0f), "mix mono avg sample0 (1+3)/2");
    check(nearly(radiomic::extractMonoSample(in, 2, 1, sel), 3.0f), "mix mono avg sample1 (2+4)/2");

    // null channel + null array safe
    const float* inNull[2] = {nullptr, ch1};
    sel.mixAllInputsToMono = false;
    sel.inputChannel = 0;
    check(nearly(radiomic::extractMonoSample(inNull, 2, 0, sel), 0.0f), "null channel -> 0; no OOB");
    check(nearly(radiomic::extractMonoSample(nullptr, 2, 0, sel), 0.0f), "null array -> 0");
    check(nearly(radiomic::extractMonoSample(in, 0, 0, sel), 0.0f), "numInputChannels<=0 -> 0");

    // non-finite input guard
    float nanCh[1] = {std::numeric_limits<float>::quiet_NaN()};
    const float* inNan[1] = {nanCh};
    check(radiomic::extractMonoSample(inNan, 1, 0, sel) == 0.0f, "NaN input -> 0");
}

// ---- renderMonoPassThrough ----------------------------------------------
void testPassThroughSilenceWhenNotMonitoring()
{
    float inCh[4] = {0.5f, -0.5f, 0.25f, -0.25f};
    const float* in[1] = {inCh};
    float outL[4]; float outR[4];
    for (int i = 0; i < 4; ++i) { outL[i] = 999.0f; outR[i] = 999.0f; } // poison
    float* out[2] = {outL, outR};

    radiomic::PassThroughConfig cfg; // monitoring=false, masterMute=true default
    auto m = radiomic::renderMonoPassThrough(in, 1, out, 2, 4, cfg);

    for (int i = 0; i < 4; ++i)
    {
        check(outL[i] == 0.0f && outR[i] == 0.0f, "outputs silenced when not monitoring; poison cleared");
    }
    check(m.outPeak == 0.0f && m.outSumSq == 0.0, "no output when not monitoring");
    check(nearly(m.inPeak, 0.5f), "input metered even when output silent");
    check(m.count == 4, "count = numSamples");
    check(nearlyD(m.inSumSq, (0.25 + 0.25 + 0.0625 + 0.0625)), "input sumSq");
}

void testPassThroughCopiesWhenMonitoringAndUnmuted()
{
    float inCh[3] = {0.1f, -0.2f, 0.3f};
    const float* in[1] = {inCh};
    float outL[3] = {0,0,0}; float outR[3] = {0,0,0};
    float* out[2] = {outL, outR};

    radiomic::PassThroughConfig cfg;
    cfg.monitoringEnabled = true;
    cfg.masterMute = false;
    cfg.masterGain = 1.0f;
    auto m = radiomic::renderMonoPassThrough(in, 1, out, 2, 3, cfg);

    for (int i = 0; i < 3; ++i)
    {
        check(nearly(outL[i], inCh[i]) && nearly(outR[i], inCh[i]), "mono copied to all outputs");
    }
    check(nearly(m.outPeak, 0.3f), "output peak");
    check(nearlyD(m.outSumSq, (0.01 + 0.04 + 0.09)), "output sumSq");
}

void testMasterMuteSilencesEvenIfMonitoring()
{
    float inCh[2] = {0.4f, -0.4f};
    const float* in[1] = {inCh};
    float out[2] = {9,9}; float* o[1] = {out};
    radiomic::PassThroughConfig cfg; cfg.monitoringEnabled = true; cfg.masterMute = true;
    radiomic::renderMonoPassThrough(in, 1, o, 1, 2, cfg);
    check(out[0] == 0.0f && out[1] == 0.0f, "master mute silences output");
}

void testMasterGainAndCeilingClamp()
{
    float inCh[1] = {0.5f};
    const float* in[1] = {inCh};
    float out[1] = {0}; float* o[1] = {out};

    radiomic::PassThroughConfig cfg; cfg.monitoringEnabled = true; cfg.masterMute = false;
    cfg.masterGain = 1.0f; cfg.outputCeiling = 1.0f;
    radiomic::renderMonoPassThrough(in, 1, o, 1, 1, cfg);
    check(nearly(out[0], 0.5f), "unity gain");

    cfg.masterGain = 4.0f; // 0.5*4=2 -> clamp to ceiling 1
    radiomic::renderMonoPassThrough(in, 1, o, 1, 1, cfg);
    check(out[0] <= 1.0f + 1e-6f, "conservative output ceiling clamp");

    // invalid gain/ceiling sanitized
    cfg.masterGain = std::numeric_limits<float>::quiet_NaN();
    cfg.outputCeiling = -5.0f; // clamped to 0 -> silence
    radiomic::renderMonoPassThrough(in, 1, o, 1, 1, cfg);
    check(std::isfinite(out[0]), "NaN gain sanitized");
}

void testZeroLengthAndNullSafety()
{
    float inCh[4] = {1,2,3,4}; const float* in[1] = {inCh};
    float out[4] = {9,9,9,9}; float* o[1] = {out};
    radiomic::PassThroughConfig cfg; cfg.monitoringEnabled = true; cfg.masterMute = false;

    auto m0 = radiomic::renderMonoPassThrough(in, 1, o, 1, 0, cfg); // zero-length
    check(m0.count == 0, "zero-length: count 0");
    // zero-length: outputs cleared for n==0? renderer clears only numSamples>0.
    // For n==0 nothing written; acceptable (no samples). No crash is the req.
    (void)m0;

    // numSamples<0 guard is at engine layer; pure fn called with 0 here.
    // null outputs + null inputs safe:
    auto mN = radiomic::renderMonoPassThrough(nullptr, 0, nullptr, 0, 8, cfg);
    check(mN.count == 8, "null in/out arrays safe; count still tracked");
    check(std::isfinite(mN.inPeak) && std::isfinite(mN.outPeak), "finite meters with nulls");
}

void testOutputNonFiniteAndPoisonCleared()
{
    float inCh[2] = {0.5f, 0.5f}; const float* in[1] = {inCh};
    float out[2]; out[0] = std::numeric_limits<float>::quiet_NaN(); out[1] = std::numeric_limits<float>::infinity();
    float* o[1] = {out};
    radiomic::PassThroughConfig cfg; cfg.monitoringEnabled = true; cfg.masterMute = false;
    radiomic::renderMonoPassThrough(in, 1, o, 1, 2, cfg);
    check(std::isfinite(out[0]) && std::isfinite(out[1]), "output never non-finite; poisoned outputs overwritten");
}

// ---- Metering ------------------------------------------------------------
void testMetering()
{
    radiomic::AtomicMeter meter;
    check(meter.peak() == 0.0f && meter.rms() == 0.0f, "meter starts at 0");
    meter.publishPeak(0.8f); meter.publishRms(0.3f);
    check(nearly(meter.peak(), 0.8f) && nearly(meter.rms(), 0.3f), "meter publishes");
    meter.publishPeak(-1.0f); // sanitize negative -> 0
    check(meter.peak() == 0.0f, "negative peak sanitized");
    meter.publishPeak(std::numeric_limits<float>::quiet_NaN());
    check(meter.peak() == 0.0f, "NaN peak sanitized");
    meter.reset();
    check(meter.peak() == 0.0f && meter.rms() == 0.0f, "meter reset");
}

// ---- AudioEngine real-time-safe callback (no device) --------------------
void testAudioEngineCallback()
{
    radiomic::AudioEngine engine;

    // safe defaults
    check(!engine.isMonitoringEnabled(), "monitoring default OFF");
    check(engine.isMasterMute(), "master mute default ON (safe)");

    // invalid param sanitization
    engine.setMasterGain(std::numeric_limits<float>::quiet_NaN());
    check(std::isfinite(engine.masterGain()), "NaN masterGain rejected");
    engine.setMasterGain(1000.0f);
    check(engine.masterGain() <= radiomic::kMaxMasterGain + 1e-6f, "masterGain clamped to max");
    engine.setOutputCeiling(99.0f);
    check(engine.outputCeiling() <= radiomic::kMaxOutputCeiling + 1e-6f, "ceiling clamped");
    engine.setInputChannel(-5);
    // inputChannel stored clamped >=0; tested indirectly via callback.

    engine.audioDeviceAboutToStart(nullptr); // safe with null device

    const int n = 4;
    float inCh[n] = {0.2f, -0.2f, 0.2f, -0.2f};
    const float* in[1] = {inCh};
    float outL[n] = {}; float outR[n] = {};
    float* out[2] = {outL, outR};

    // not monitoring -> silence
    engine.audioDeviceIOCallbackWithContext(in, 1, out, 2, n, {});
    bool silent = true;
    for (int i = 0; i < n; ++i) silent = silent && outL[i] == 0.0f && outR[i] == 0.0f;
    check(silent, "engine silence when not monitoring");

    // monitoring + unmute -> copy (reset gain/ceiling contaminated above)
    engine.setMonitoringEnabled(true);
    engine.setMasterMute(false);
    engine.setMasterGain(1.0f);
    engine.setOutputCeiling(1.0f);
    engine.audioDeviceIOCallbackWithContext(in, 1, out, 2, n, {});
    check(nearly(outL[0], 0.2f) && nearly(outR[1], -0.2f), "engine copy when monitoring+unmuted");

    // zero-length + null safety in real-time path (must not crash)
    engine.audioDeviceIOCallbackWithContext(in, 1, out, 2, 0, {});
    engine.audioDeviceIOCallbackWithContext(nullptr, 0, nullptr, 0, 16, {});

    // negative numSamples guard
    engine.audioDeviceIOCallbackWithContext(in, 1, out, 2, -3, {});

    // metering + diagnostics populated
    auto inMet = engine.inputMeter();
    check(std::isfinite(inMet.peak) && std::isfinite(inMet.rms), "input meter finite");
    auto d = engine.diagnostics();
    check(d.callbackCount >= 1, "callback count tracked");
    check(std::isfinite(d.lastCallbackDurationUs) && std::isfinite(d.maxCallbackDurationUs), "callback duration finite");

    // global bypass plumbing present (no DSP in Phase 1)
    engine.setGlobalBypass(true); check(engine.isGlobalBypass(), "global bypass plumbing");
    engine.setGlobalBypass(false); check(!engine.isGlobalBypass(), "global bypass clear");

    engine.audioDeviceStopped();
    check(!engine.diagnostics().running, "stopped -> not running");

    engine.audioDeviceError("test error"); // no throw, no block
    check(engine.diagnostics().audioDeviceErrorCount >= 1, "device error counted");

    engine.reset();
    check(engine.diagnostics().callbackCount == 0, "reset clears diagnostics");
}
} // namespace

int main()
{
    testFiniteGuard();
    testInputConditioning();
    testPassThroughSilenceWhenNotMonitoring();
    testPassThroughCopiesWhenMonitoringAndUnmuted();
    testMasterMuteSilencesEvenIfMonitoring();
    testMasterGainAndCeilingClamp();
    testZeroLengthAndNullSafety();
    testOutputNonFiniteAndPoisonCleared();
    testMetering();
    testAudioEngineCallback();

    if (g_failures == 0)
    {
        std::fprintf(stdout, "PASSTHROUGH TESTS PASSED (%d checks)\n", g_checks);
        return 0;
    }
    std::fprintf(stderr, "PASSTHROUGH TESTS FAILED: %d/%d failed\n", g_failures, g_checks);
    return 1;
}
