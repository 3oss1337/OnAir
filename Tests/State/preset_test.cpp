#include <cmath>
#include <cstdio>
#include <memory>
#include <string>

#include <juce_core/juce_core.h>

#include "DSP/Compressor.h"
#include "DSP/DeEsser.h"
#include "DSP/DownwardExpander.h"
#include "DSP/DspProcessor.h"
#include "DSP/HighPassFilter.h"
#include "DSP/Limiter.h"
#include "DSP/ParametricEQ.h"
#include "Presets/PresetService.h"

namespace
{
int g_failures = 0, g_checks = 0;
void check(bool c, const std::string& m) { ++g_checks; if (!c) { ++g_failures; std::fprintf(stderr, "FAIL: %s\n", m.c_str()); } }
bool nearly(float a, float b, float eps = 1e-3f) { return std::fabs(a - b) <= eps; }

void populate(radiomic::dsp::DspProcessor& chain)
{
    using namespace radiomic::dsp;
    chain.prepare({48000.0, 64, 1});
    chain.setModule(DspProcessor::Stage::HPF, std::make_unique<HighPassFilter>());
    chain.setModule(DspProcessor::Stage::Expander, std::make_unique<DownwardExpander>());
    chain.setModule(DspProcessor::Stage::DeEsser, std::make_unique<DeEsser>());
    chain.setModule(DspProcessor::Stage::EQ, std::make_unique<ParametricEQ>());
    chain.setModule(DspProcessor::Stage::Compressor, std::make_unique<Compressor>());
    chain.setModule(DspProcessor::Stage::Limiter, std::make_unique<Limiter>());
    chain.reset();
}

int countParams(radiomic::dsp::DspProcessor& chain)
{
    int total = 0; for (int s = 0; s < radiomic::dsp::DspProcessor::kNumStages; ++s) { auto* m = chain.module(static_cast<radiomic::dsp::DspProcessor::Stage>(s)); if (m) total += (int)m->parameters().size(); } return total;
}

void testNeutralAndVoicePresets()
{
    radiomic::presets::PresetService svc;

    juce::String neutral = radiomic::presets::PresetService::neutralPresetJson();
    check(neutral.isNotEmpty(), "neutral preset json");
    check(neutral.contains("schemaVersion"), "schema version");
    radiomic::dsp::DspProcessor n; populate(n);
    check(svc.applyPreset(n, neutral), "apply neutral");
    check(nearly(n.getParameter(radiomic::dsp::DspProcessor::Stage::Compressor, "compressor.threshold"), -18.0f, 0.05f), "neutral compressor default");
    check(n.isStageEnabled(radiomic::dsp::DspProcessor::Stage::HPF), "neutral hpf enabled");

    juce::String voice = radiomic::presets::PresetService::conservativeVoicePresetJson();
    radiomic::dsp::DspProcessor v; populate(v);
    check(svc.applyPreset(v, voice), "apply conservative voice");
    check(nearly(v.getParameter(radiomic::dsp::DspProcessor::Stage::HPF, "hpf.cutoff"), 80.0f, 0.05f), "voice hpf 80");
    check(nearly(v.getParameter(radiomic::dsp::DspProcessor::Stage::Compressor, "compressor.threshold"), -18.0f, 0.05f), "voice comp -18");
    check(nearly(v.getParameter(radiomic::dsp::DspProcessor::Stage::Compressor, "compressor.ratio"), 3.0f, 0.05f), "voice ratio 3");
    check(nearly(v.getParameter(radiomic::dsp::DspProcessor::Stage::Limiter, "limiter.ceiling"), -1.0f, 0.05f), "voice limiter -1");
    check(nearly(v.getParameter(radiomic::dsp::DspProcessor::Stage::Expander, "expander.threshold"), -45.0f, 0.05f), "voice expander -45");
}

void testRoundTripAllParamsAndEnable()
{
    radiomic::presets::PresetService svc;
    radiomic::dsp::DspProcessor a; populate(a);
    check(countParams(a) >= 6, "all six modules have params");

    a.setParameter(radiomic::dsp::DspProcessor::Stage::HPF, "hpf.cutoff", 123.0f);
    a.setParameter(radiomic::dsp::DspProcessor::Stage::Compressor, "compressor.threshold", -22.0f);
    a.setParameter(radiomic::dsp::DspProcessor::Stage::EQ, "eq.band2.gain", 5.0f);
    a.setParameter(radiomic::dsp::DspProcessor::Stage::Limiter, "limiter.ceiling", -3.0f);
    a.setStageEnabled(radiomic::dsp::DspProcessor::Stage::DeEsser, false);
    a.setGlobalBypass(true);

    juce::String preset = svc.serializePreset("My Preset", a);
    auto parsed = radiomic::presets::PresetService::parsePreset(preset);
    check(parsed.has_value(), "parse preset");
    check(parsed->name == "My Preset", "name");
    check(parsed->schemaVersion == radiomic::presets::kPresetSchemaVersion, "schema version 1");

    radiomic::dsp::DspProcessor b; populate(b);
    check(svc.applyPreset(b, *parsed), "apply roundtrip");
    check(nearly(b.getParameter(radiomic::dsp::DspProcessor::Stage::HPF, "hpf.cutoff"), 123.0f, 0.05f), "roundtrip hpf.cutoff");
    check(nearly(b.getParameter(radiomic::dsp::DspProcessor::Stage::Compressor, "compressor.threshold"), -22.0f, 0.05f), "roundtrip comp.threshold");
    check(nearly(b.getParameter(radiomic::dsp::DspProcessor::Stage::EQ, "eq.band2.gain"), 5.0f, 0.05f), "roundtrip eq gain");
    check(nearly(b.getParameter(radiomic::dsp::DspProcessor::Stage::Limiter, "limiter.ceiling"), -3.0f, 0.05f), "roundtrip limiter");
    check(!b.isStageEnabled(radiomic::dsp::DspProcessor::Stage::DeEsser), "roundtrip enable=false");
    check(b.isGlobalBypass(), "roundtrip globalBypass");

    juce::String resave = svc.serializePreset("My Preset", b);
    radiomic::dsp::DspProcessor c; populate(c); check(svc.applyPreset(c, resave), "re-apply");
    check(nearly(c.getParameter(radiomic::dsp::DspProcessor::Stage::HPF, "hpf.cutoff"), 123.0f, 0.05f), "re-roundtrip");
}

void testMalformedMissingOutOfRangeUnknownSafe()
{
    radiomic::presets::PresetService svc;
    radiomic::dsp::DspProcessor a; populate(a);
    check(!svc.applyPreset(a, "{ this is not json"), "malformed rejected no crash");
    check(!svc.applyPreset(a, ""), "empty rejected");
    check(!svc.applyPreset(a, "[]"), "non-object rejected");
    check(!svc.applyPreset(a, "{}"), "no state rejected");
    check(!svc.applyPreset(a, "{\"schemaVersion\":1,\"name\":\"x\"}"), "missing state rejected");

    float cur = a.getParameter(radiomic::dsp::DspProcessor::Stage::HPF, "hpf.cutoff");
    check(svc.applyPreset(a, "{\"schemaVersion\":1,\"type\":\"radiomic-preset\",\"state\":{\"schemaVersion\":1,\"stages\":[],\"unknownFuture\":123}}"), "unknown future tolerated");
    check(nearly(a.getParameter(radiomic::dsp::DspProcessor::Stage::HPF, "hpf.cutoff"), cur, 0.05f), "unknown fields no change");

    check(svc.applyPreset(a, "{\"schemaVersion\":999,\"type\":\"radiomic-preset\",\"state\":{\"schemaVersion\":1,\"stages\":[]}}"), "future schemaVersion tolerated");

    juce::String outOfRange = "{\"schemaVersion\":1,\"type\":\"radiomic-preset\",\"state\":{\"schemaVersion\":1,\"stages\":[{\"index\":0,\"id\":\"hpf\",\"enabled\":true,\"present\":true,\"parameters\":{\"hpf.cutoff\":999999}}]}}";
    check(svc.applyPreset(a, outOfRange), "out-of-range applied");
    check(a.getParameter(radiomic::dsp::DspProcessor::Stage::HPF, "hpf.cutoff") < 48000.0f * 0.5f, "out-of-range clamped");

    juce::String badParams = "{\"schemaVersion\":1,\"type\":\"radiomic-preset\",\"state\":{\"schemaVersion\":1,\"stages\":[{\"index\":0,\"id\":\"hpf\",\"parameters\":{\"hpf.cutoff\":\"oops\",\"unknown.id\":5}}]}}";
    check(svc.applyPreset(a, badParams), "bad param types tolerated no crash");

    juce::String huge = "{\"schemaVersion\":1,\"type\":\"radiomic-preset\",\"state\":{\"schemaVersion\":1,\"stages\":[{\"index\":99,\"id\":\"nope\"},{\"index\":0,\"id\":\"hpf\",\"parameters\":{\"hpf.cutoff\":80}}]}}";
    check(svc.applyPreset(a, huge), "unknown stage index tolerated");
    check(nearly(a.getParameter(radiomic::dsp::DspProcessor::Stage::HPF, "hpf.cutoff"), 80.0f, 0.05f), "valid stage still applied");
}

void testSchemaMigrationAndFileOutsideAudio()
{
    radiomic::presets::PresetService svc;
    check(radiomic::presets::PresetService::schemaVersion() == 1, "schema version");
    check(radiomic::presets::kPresetSchemaVersion == 1, "kPresetSchemaVersion");

    juce::String v0 = "{\"schemaVersion\":0,\"type\":\"radiomic-preset\",\"name\":\"old\",\"state\":{\"schemaVersion\":1,\"stages\":[]}}";
    auto parsed = radiomic::presets::PresetService::parsePreset(v0);
    check(parsed.has_value() && parsed->schemaVersion == 0, "older version parsed");
    radiomic::dsp::DspProcessor a; populate(a); check(svc.applyPreset(a, v0), "older schema applied (migration-safe)");

    juce::File tmp = juce::File::createTempFile(".json");
    radiomic::dsp::DspProcessor src; populate(src); src.setParameter(radiomic::dsp::DspProcessor::Stage::HPF, "hpf.cutoff", 150.0f);
    check(svc.saveToFile("Disk", src, tmp), "saveToFile (disk outside audio)");
    radiomic::dsp::DspProcessor dst; populate(dst);
    check(svc.loadFromFile(dst, tmp), "loadFromFile");
    check(nearly(dst.getParameter(radiomic::dsp::DspProcessor::Stage::HPF, "hpf.cutoff"), 150.0f, 0.05f), "file roundtrip");
    check(!svc.loadFromFile(dst, juce::File("definitely-does-not-exist.json")), "missing file safe");
    tmp.deleteFile();
}
} 

int main()
{
    testNeutralAndVoicePresets();
    testRoundTripAllParamsAndEnable();
    testMalformedMissingOutOfRangeUnknownSafe();
    testSchemaMigrationAndFileOutsideAudio();
    if (g_failures == 0) { std::fprintf(stdout, "PRESET TESTS PASSED (%d checks)\n", g_checks); return 0; }
    std::fprintf(stderr, "PRESET TESTS FAILED: %d/%d\n", g_failures, g_checks); return 1;
}
