#include "ParameterStore.h"

#include <cmath>
#include <utility>

namespace radiomic::parameters
{

ParameterStore::ParameterStore(std::vector<ParameterDef> definitions)
    : defs_(std::move(definitions))
{
    values_.reserve(defs_.size());
    for (const auto& d : defs_)
    {
        auto a = std::make_unique<std::atomic<float>>(d.clamp(d.defaultValue));
        values_.push_back(std::move(a));
    }
}

std::size_t ParameterStore::indexOf(std::string_view id) const noexcept
{
    for (std::size_t i = 0; i < defs_.size(); ++i)
    {
        if (defs_[i].id == id)
            return i;
    }
    return defs_.size(); // npos
}

const ParameterDef* ParameterStore::find(std::string_view id) const noexcept
{
    const std::size_t i = indexOf(id);
    return i < defs_.size() ? &defs_[i] : nullptr;
}

bool ParameterStore::setParameter(std::string_view id, float value) noexcept
{
    const std::size_t i = indexOf(id);
    if (i >= defs_.size())
        return false;                 // unknown id
    if (!std::isfinite(value))
        return false;                 // reject non-finite; no change

    const float clamped = defs_[i].clamp(value);

    // seqlock write (single writer; readers retry).
    seq_.fetch_add(1, std::memory_order_release);
    values_[i]->store(clamped, std::memory_order_relaxed);
    seq_.fetch_add(1, std::memory_order_release);
    revision_.fetch_add(1, std::memory_order_acq_rel);
    return true;
}

float ParameterStore::getParameter(std::string_view id, float fallback) const noexcept
{
    const std::size_t i = indexOf(id);
    if (i >= defs_.size())
        return fallback;
    return values_[i]->load(std::memory_order_relaxed);
}

float ParameterStore::valueAt(std::size_t index) const noexcept
{
    if (index >= values_.size())
        return 0.0f;
    return values_[index]->load(std::memory_order_relaxed);
}

void ParameterStore::resetToDefaults() noexcept
{
    for (std::size_t i = 0; i < defs_.size(); ++i)
    {
        seq_.fetch_add(1, std::memory_order_release);
        values_[i]->store(defs_[i].clamp(defs_[i].defaultValue), std::memory_order_relaxed);
        seq_.fetch_add(1, std::memory_order_release);
        revision_.fetch_add(1, std::memory_order_acq_rel);
    }
}

std::vector<ParameterValue> ParameterStore::snapshot() const
{
    std::vector<ParameterValue> out;
    out.reserve(defs_.size());

    // seqlock read: read seq before + after; retry on concurrent write.
    // bounded retries for safety.
    for (int attempt = 0; attempt < 16; ++attempt)
    {
        const std::uint32_t s1 = seq_.load(std::memory_order_acquire);
        if (s1 & 1u)
            continue; // writer active

        out.clear();
        for (std::size_t i = 0; i < defs_.size(); ++i)
            out.push_back({defs_[i].id, values_[i]->load(std::memory_order_relaxed)});

        const std::uint32_t s2 = seq_.load(std::memory_order_acquire);
        if (s1 == s2)
            return out; // coherent
    }

    // Fallback: last-read values (no crash); not strictly coherent.
    out.clear();
    for (std::size_t i = 0; i < defs_.size(); ++i)
        out.push_back({defs_[i].id, values_[i]->load(std::memory_order_relaxed)});
    return out;
}

juce::String ParameterStore::saveToJson() const
{
    juce::DynamicObject::Ptr root = new juce::DynamicObject();
    root->setProperty("schemaVersion", kParameterSchemaVersion);

    juce::DynamicObject::Ptr params = new juce::DynamicObject();
    for (std::size_t i = 0; i < defs_.size(); ++i)
    {
        const float v = values_[i]->load(std::memory_order_relaxed);
        params->setProperty(juce::Identifier(defs_[i].id), static_cast<double>(v));
    }
    root->setProperty("parameters", juce::var(params.get()));

    return juce::JSON::toString(juce::var(root.get()), /*allOnOneLine*/ false);
}

bool ParameterStore::loadFromJson(const juce::String& jsonText)
{
    juce::var root;
    const juce::Result result = juce::JSON::parse(jsonText, root);
    if (result.failed() || !root.isObject())
        return false; // malformed -> no change; caller keeps defaults/current

    // schema version + migration path.
    int version = kParameterSchemaVersion;
    if (root.hasProperty("schemaVersion"))
    {
        const juce::var v = root["schemaVersion"];
        if (v.isInt() || v.isInt64() || v.isDouble())
            version = static_cast<int>(v);
    }
    // Migration: unknown future versions are tolerated; known fields applied
    // where valid; unknown fields ignored. `version` recorded for migration.
    (void) version;

    const juce::var paramsVar = root["parameters"];
    if (!paramsVar.isObject())
    {
        // Also tolerate a flat object of id->value (forward-compatible).
        // If nothing usable, report false but don't crash.
    }

    auto applyFromObject = [this](const juce::DynamicObject* obj) -> bool
    {
        if (obj == nullptr)
            return false;
        bool any = false;
        for (const auto& prop : obj->getProperties())
        {
            const juce::var& val = prop.value;
            if (!(val.isDouble() || val.isInt() || val.isInt64() || val.isBool()))
                continue; // ignore unknown/non-numeric fields
            const std::string id = prop.name.toString().toStdString();
            const float numeric = static_cast<float>(static_cast<double>(val));
            if (!std::isfinite(numeric))
                continue; // reject non-finite
            if (setParameter(id, numeric))
                any = true; // unknown ids ignored safely
        }
        return any;
    };

    bool appliedAny = false;
    if (const auto* p = paramsVar.getDynamicObject())
        appliedAny = applyFromObject(p);

    // Flat fallback: apply numeric props on root excluding schemaVersion.
    if (!appliedAny)
    {
        if (const auto* rootObj = root.getDynamicObject())
        {
            juce::NamedValueSet filtered = rootObj->getProperties();
            filtered.remove(juce::Identifier("schemaVersion"));
            filtered.remove(juce::Identifier("parameters"));
            juce::DynamicObject::Ptr tmp = new juce::DynamicObject();
            for (const auto& prop : filtered)
                tmp->setProperty(prop.name, prop.value);
            appliedAny = applyFromObject(tmp.get());
        }
    }

    return appliedAny;
}

} // namespace radiomic::parameters
