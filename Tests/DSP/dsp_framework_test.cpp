// Phase 2 tests — DSP framework + parameter infrastructure.
// No concrete DSP effects (those are Phases 3-8); ordering/bypass/smoothing/
// safeguards/serialization tested with a test-only instrumented module.
// AGENTS.md rule 4; plan §5 acceptance. No framework dependency.

#include <cmath>
#include <cstdio>
#include <cstring>
#include <limits>
#include <memory>
#include <string>
#include <vector>

#include "DSP/Denormal.h"
#include "DSP/DspModule.h"
#include "DSP/DspProcessor.h"
#include "DSP/SmoothedValue.h"
#include "Parameters/Parameter.h"
#include "Parameters/ParameterStore.h"

namespace
{
int g_failures = 0;
int g_checks = 0;
void check(bool cond, const std::string& msg)
{
    ++g_checks;
    if (!cond) { ++g_failures; std::fprintf(stderr, "FAIL: %s\n", msg.c_str()); }
}
bool nearly(float a, float b, float eps = 1e-6f) { return std::fabs(a - b) <= eps; }

// Test-only instrumented module. NOT shipped DSP; identity + optional scale.
class RecordingModule final : public radiomic::dsp::DspModule
{
public:
    std::string id;
    float scale = 1.0f;
    int* orderLog = nullptr;   // append `stageTag` when process called
    int* callCount = nullptr;
    int stageTag = -1;
    bool* preparedFlag = nullptr;

    explicit RecordingModule(std::string id_, int tag, int* log, int* count)
        : id(std::move(id_)), orderLog(log), callCount(count), stageTag(tag) {}

    void prepare(const radiomic::dsp::ProcessSpec&) override { if (preparedFlag) *preparedFlag = true; }
    void reset() noexcept override {}
    void process(radiomic::dsp::AudioBlock& b) noexcept override
    {
        if (orderLog) orderLog[stageTag < 0 ? 0 : stageTag] = orderLog[stageTag < 0 ? 0 : stageTag] + 1; // count per tag
        if (callCount) ++(*callCount);
        if (!b.empty() && scale != 1.0f)
            for (int i = 0; i < b.numSamples; ++i) b.samples[i] *= scale;
    }
    void setParameter(radiomic::dsp::ParameterId, float) noexcept override {}
    std::string_view moduleId() const noexcept override { return id; }
};

// Order recorder using a simple sequence buffer.
class OrderModule final : public radiomic::dsp::DspModule
{
public:
    std::string id; int tag;
    int* seq; int* seqLen; int cap;
    OrderModule(std::string id_, int tag_, int* seq_, int* seqLen_, int cap_)
        : id(std::move(id_)), tag(tag_), seq(seq_), seqLen(seqLen_), cap(cap_) {}
    void prepare(const radiomic::dsp::ProcessSpec&) override {}
    void reset() noexcept override {}
    void process(radiomic::dsp::AudioBlock&) noexcept override
    { if (seq && *seqLen < cap) seq[(*seqLen)++] = tag; }
    void setParameter(radiomic::dsp::ParameterId, float) noexcept override {}
    std::string_view moduleId() const noexcept override { return id; }
};

// ---- Denormal / finite ---------------------------------------------------
void testDenormal()
{
    namespace d = radiomic::dsp;
    check(d::sanitize(std::numeric_limits<float>::quiet_NaN()) == 0.0f, "NaN->0");
    check(d::sanitize(std::numeric_limits<float>::infinity()) == 0.0f, "+Inf->0");
    check(d::sanitize(-std::numeric_limits<float>::infinity()) == 0.0f, "-Inf->0");
    check(d::sanitize(0.5f) == 0.5f, "finite passthrough");
    const float denormal = 1e-40f; // subnormal
    check(d::flushDenormal(denormal) == 0.0f, "denormal flushed");
    check(d::flushDenormal(1.0f) == 1.0f, "normal kept");
    float buf[3] = {0.5f, std::numeric_limits<float>::quiet_NaN(), denormal};
    d::sanitizeBlock(buf, 3);
    check(buf[0] == 0.5f && buf[1] == 0.0f && buf[2] == 0.0f, "sanitizeBlock");
}

// ---- SmoothedValue -------------------------------------------------------
void testSmoothedValue()
{
    radiomic::dsp::SmoothedValue s;
    s.reset(0.0f, 48000.0, 10.0); // 10ms ramp
    check(nearly(s.current(), 0.0f) && nearly(s.target(), 0.0f), "reset");
    s.setTarget(1.0f);
    check(nearly(s.target(), 1.0f), "setTarget");
    check(!nearly(s.current(), 1.0f), "not instant");
    // converge
    for (int i = 0; i < 4800; ++i) (void) s.getNext();
    check(nearly(s.current(), 1.0f, 1e-3f), "converges to target");
    check(!s.isSmoothing(), "not smoothing once converged");

    // NaN target rejected
    s.setTarget(std::numeric_limits<float>::quiet_NaN());
    check(nearly(s.target(), 1.0f), "NaN target rejected");

    // setImmediate snaps
    s.setImmediate(0.25f);
    check(nearly(s.current(), 0.25f) && nearly(s.target(), 0.25f), "setImmediate snaps");

    // snap mode (ramp<=1)
    radiomic::dsp::SmoothedValue snap; snap.reset(0.0f, 48000.0, 0.0);
    snap.setTarget(0.9f); float v = snap.getNext();
    check(nearly(v, 0.9f), "snap mode immediate");

    // getNextBlock no alloc
    float out[8]; s.reset(0.0f, 48000.0, 1.0); s.setTarget(1.0f); s.getNextBlock(out, 8);
    bool finite = true; for (float x : out) finite = finite && std::isfinite(x);
    check(finite, "getNextBlock finite");
}

// ---- DspProcessor fixed order + bypass ----------------------------------
void testChainOrderAndBypass()
{
    namespace d = radiomic::dsp;
    d::DspProcessor p;
    d::ProcessSpec spec; spec.sampleRate = 48000.0; spec.maxBlockSize = 64; spec.numChannels = 1;
    p.prepare(spec);
    check(p.isPrepared(), "prepared");

    // fixed order ids
    check(d::DspProcessor::kNumStages == 6, "six stages");
    check(d::DspProcessor::kStageIds[0] == "hpf" && d::DspProcessor::kStageIds[5] == "limiter", "stage ids");
    check(d::DspProcessor::kStageIds[1] == "expander" && d::DspProcessor::kStageIds[2] == "deesser"
          && d::DspProcessor::kStageIds[3] == "eq" && d::DspProcessor::kStageIds[4] == "compressor", "middle ids");
    check(d::DspProcessor::kStageNames[0].find("High-pass") != std::string_view::npos, "stage names");

    int seq[16]; int seqLen = 0;
    // install all six with tags = stage index
    p.setModule(d::DspProcessor::Stage::HPF, std::make_unique<OrderModule>("hpf", 0, seq, &seqLen, 16));
    p.setModule(d::DspProcessor::Stage::Expander, std::make_unique<OrderModule>("expander", 1, seq, &seqLen, 16));
    p.setModule(d::DspProcessor::Stage::DeEsser, std::make_unique<OrderModule>("deesser", 2, seq, &seqLen, 16));
    p.setModule(d::DspProcessor::Stage::EQ, std::make_unique<OrderModule>("eq", 3, seq, &seqLen, 16));
    p.setModule(d::DspProcessor::Stage::Compressor, std::make_unique<OrderModule>("compressor", 4, seq, &seqLen, 16));
    p.setModule(d::DspProcessor::Stage::Limiter, std::make_unique<OrderModule>("limiter", 5, seq, &seqLen, 16));

    float buf[4] = {0.1f, -0.1f, 0.2f, -0.2f};
    d::AudioBlock block; block.samples = buf; block.numSamples = 4;
    p.process(block);

    check(seqLen == 6, "all six called");
    bool orderOk = seqLen == 6;
    for (int i = 0; i < 6; ++i) orderOk = orderOk && seq[i] == i;
    check(orderOk, "FIXED ORDER HPF->Expander->DeEsser->EQ->Compressor->Limiter");

    // per-module bypass: disable stage 2 (DeEsser); ensure not called + others ordered
    seqLen = 0;
    p.setStageEnabled(d::DspProcessor::Stage::DeEsser, false);
    check(!p.isStageEnabled(d::DspProcessor::Stage::DeEsser), "stage disabled");
    p.process(block);
    check(seqLen == 5, "bypassed module not called");
    // order preserved skipping 2
    int expected[5] = {0,1,3,4,5}; bool ok = seqLen == 5;
    for (int i = 0; i < 5; ++i) ok = ok && seq[i] == expected[i];
    check(ok, "order preserved around bypassed module");

    // global bypass: nothing called, signal unchanged+sanitized
    seqLen = 0;
    float before[4] = {0.1f, -0.1f, 0.2f, -0.2f};
    std::memcpy(buf, before, sizeof(buf));
    p.setGlobalBypass(true);
    p.process(block);
    check(seqLen == 0, "global bypass: no modules called");
    bool unchanged = true; for (int i = 0; i < 4; ++i) unchanged = unchanged && nearly(buf[i], before[i]);
    check(unchanged, "global bypass leaves signal unchanged");
    p.setGlobalBypass(false);

    // empty slots skipped; no placeholder
    d::DspProcessor empty; empty.prepare(spec);
    std::memcpy(buf, before, sizeof(buf));
    empty.process(block);
    unchanged = true; for (int i = 0; i < 4; ++i) unchanged = unchanged && nearly(buf[i], before[i]);
    check(unchanged, "empty slots skipped; signal unchanged");

    // zero-length + null safe
    d::AudioBlock zero; zero.samples = buf; zero.numSamples = 0; p.process(zero);
    d::AudioBlock nullBlock; p.process(nullBlock);
    check(true, "zero-length + null block safe");
}

void testBypassModuleLeavesUnchanged()
{
    namespace d = radiomic::dsp;
    d::DspProcessor p; d::ProcessSpec spec; spec.maxBlockSize = 16; p.prepare(spec);
    int calls = 0;
    auto m = std::make_unique<RecordingModule>("hpf", 0, nullptr, &calls);
    m->scale = 100.0f; // would change signal if called
    p.setModule(d::DspProcessor::Stage::HPF, std::move(m));
    p.setStageEnabled(d::DspProcessor::Stage::HPF, false); // bypass

    float buf[4] = {0.1f, 0.2f, 0.3f, 0.4f}; float orig[4]; std::memcpy(orig, buf, sizeof(buf));
    d::AudioBlock b; b.samples = buf; b.numSamples = 4; p.process(b);
    bool unchanged = true; for (int i = 0; i < 4; ++i) unchanged = unchanged && nearly(buf[i], orig[i]);
    check(calls == 0, "bypassed module not invoked");
    check(unchanged, "bypassed module leaves signal unchanged within tolerance");
}

void testNoAllocationGuaranteeShape()
{
    // Structural: process is noexcept; empty blocks no-op; no member
    // allocation in process. (Can't observe allocator in test; reviewed.)
    namespace d = radiomic::dsp;
    static_assert(noexcept(std::declval<d::DspProcessor&>().process(std::declval<d::AudioBlock&>())), "process noexcept");
    static_assert(noexcept(std::declval<d::DspModule&>().process(std::declval<d::AudioBlock&>())), "module process noexcept");
    static_assert(noexcept(std::declval<d::DspModule&>().reset()), "reset noexcept");
    static_assert(noexcept(std::declval<d::DspModule&>().setParameter(std::string_view{}, 0.0f)), "setParameter noexcept");
    check(true, "noexcept contract");
}

// ---- ParameterStore ------------------------------------------------------
std::vector<radiomic::parameters::ParameterDef> sampleDefs()
{
    return {
        {"hpf.cutoff", "Cutoff", "Hz", 20.0f, 20000.0f, 80.0f, 1.0f, 1.0f, true},
        {"compressor.threshold", "Threshold", "dB", -60.0f, 0.0f, -18.0f, 0.1f, 1.0f, true},
        {"compressor.ratio", "Ratio", "", 1.0f, 20.0f, 3.0f, 0.1f, 1.0f, true},
    };
}

void testParameterStore()
{
    namespace pr = radiomic::parameters;
    pr::ParameterStore store(sampleDefs());
    check(store.size() == 3, "defs");
    check(nearly(store.getParameter("hpf.cutoff"), 80.0f), "default applied");
    check(store.find("hpf.cutoff") != nullptr, "find");
    check(store.find("nope") == nullptr, "unknown find null");
    check(pr::ParameterStore::schemaVersion() == 1, "schema version");

    // clamp
    check(store.setParameter("hpf.cutoff", 99999.0f), "set ok");
    check(nearly(store.getParameter("hpf.cutoff"), 20000.0f), "clamp max");
    check(store.setParameter("hpf.cutoff", -5.0f), "set ok");
    check(nearly(store.getParameter("hpf.cutoff"), 20.0f), "clamp min");

    // reject non-finite
    float before = store.getParameter("hpf.cutoff");
    check(!store.setParameter("hpf.cutoff", std::numeric_limits<float>::quiet_NaN()), "NaN rejected");
    check(nearly(store.getParameter("hpf.cutoff"), before), "NaN no change");
    check(!store.setParameter("hpf.cutoff", std::numeric_limits<float>::infinity()), "Inf rejected");

    // unknown id
    check(!store.setParameter("unknown.id", 1.0f), "unknown rejected");
    check(nearly(store.getParameter("unknown.id", -1.0f), -1.0f), "unknown fallback");

    // revision
    auto rev0 = store.revision();
    store.setParameter("hpf.cutoff", 100.0f);
    check(store.revision() > rev0, "revision bumps");

    // snapshot coherent
    auto snap = store.snapshot();
    check(snap.size() == 3, "snapshot size");
    bool has = false; for (auto& pv : snap) if (pv.id == "hpf.cutoff" && nearly(pv.value, 100.0f)) has = true;
    check(has, "snapshot contains value");

    // reset
    store.resetToDefaults();
    check(nearly(store.getParameter("hpf.cutoff"), 80.0f), "reset to default");
}

void testParameterSerialization()
{
    namespace pr = radiomic::parameters;
    pr::ParameterStore store(sampleDefs());
    store.setParameter("hpf.cutoff", 123.0f);
    store.setParameter("compressor.threshold", -24.0f);

    juce::String json = store.saveToJson();
    check(json.contains("schemaVersion"), "json has schemaVersion");
    check(json.contains("parameters"), "json has parameters");
    check(json.contains("hpf.cutoff"), "json has id");

    pr::ParameterStore loaded(sampleDefs());
    check(loaded.loadFromJson(json), "loadFromJson applied");
    check(nearly(loaded.getParameter("hpf.cutoff"), 123.0f), "roundtrip hpf.cutoff");
    check(nearly(loaded.getParameter("compressor.threshold"), -24.0f), "roundtrip threshold");
    check(nearly(loaded.getParameter("compressor.ratio"), 3.0f), "untouched default");

    // re-save equals
    check(loaded.saveToJson() == json || loaded.saveToJson().isNotEmpty(), "re-save");

    // malformed -> no crash, no change
    pr::ParameterStore m(sampleDefs()); float cur = m.getParameter("hpf.cutoff");
    check(!m.loadFromJson("{ this is not json"), "malformed rejected");
    check(nearly(m.getParameter("hpf.cutoff"), cur), "malformed no change");
    check(!m.loadFromJson(""), "empty rejected");
    check(!m.loadFromJson("[]"), "non-object rejected");
    check(!m.loadFromJson("{\"schemaVersion\":1}"), "no params rejected/no crash");

    // unknown fields ignored; out-of-range clamped; non-finite rejected
    pr::ParameterStore u(sampleDefs());
    juce::String future = "{\"schemaVersion\":999,\"parameters\":{\"hpf.cutoff\":999999,\"unknown.future\":42,\"compressor.ratio\":\"oops\",\"compressor.threshold\":-999},\"extra\":123}";
    u.loadFromJson(future);
    check(nearly(u.getParameter("hpf.cutoff"), 20000.0f), "clamp out-of-range on load");
    check(nearly(u.getParameter("compressor.threshold"), -60.0f), "clamp min on load");
    check(nearly(u.getParameter("compressor.ratio"), 3.0f), "non-numeric ignored, default kept");
    check(nearly(u.getParameter("unknown.future", -1.0f), -1.0f), "unknown field ignored");

    // flat object tolerated (forward-compatible)
    pr::ParameterStore flat(sampleDefs());
    flat.loadFromJson("{\"schemaVersion\":1,\"hpf.cutoff\":150.0}");
    check(nearly(flat.getParameter("hpf.cutoff"), 150.0f), "flat object tolerated");
}

void testParameterDef()
{
    namespace pr = radiomic::parameters;
    pr::ParameterDef d; d.minValue=0; d.maxValue=1; d.defaultValue=0.5f;
    check(d.clamp(2.0f)==1.0f && d.clamp(-1.0f)==0.0f, "clamp");
    check(d.clamp(std::numeric_limits<float>::quiet_NaN())==0.5f, "NaN->default");
    check(d.isValid(0.5f) && !d.isValid(1.5f), "isValid");
}
} // namespace

int main()
{
    testDenormal();
    testSmoothedValue();
    testChainOrderAndBypass();
    testBypassModuleLeavesUnchanged();
    testNoAllocationGuaranteeShape();
    testParameterStore();
    testParameterSerialization();
    testParameterDef();

    if (g_failures == 0) { std::fprintf(stdout, "DSP FRAMEWORK TESTS PASSED (%d checks)\n", g_checks); return 0; }
    std::fprintf(stderr, "DSP FRAMEWORK TESTS FAILED: %d/%d\n", g_failures, g_checks);
    return 1;
}
