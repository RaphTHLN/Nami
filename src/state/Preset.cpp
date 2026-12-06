#include "state/Preset.h"

namespace nami
{
juce::StringArray presetCategories()
{
    return { "Bass", "Lead", "Pad", "Pluck", "Keys", "FX", "Sequence", "Other" };
}

// ---------------------------------------------------------------------------
juce::String EmbeddedWavetable::toBase64() const
{
    juce::MemoryBlock block(frames.size() * sizeof(float));
    auto* out = static_cast<uint32_t*>(block.getData());
    for (size_t i = 0; i < frames.size(); ++i)
    {
        uint32_t bits;
        std::memcpy(&bits, &frames[i], sizeof bits);
        out[i] = juce::ByteOrder::swapIfBigEndian(bits);
    }
    return juce::Base64::toBase64(block.getData(), block.getSize());
}

std::optional<EmbeddedWavetable> EmbeddedWavetable::fromBase64(const juce::String& name, int numFrames,
                                                               const juce::String& b64)
{
    constexpr int kFrameSize = 2048;
    if (numFrames < 1 || numFrames > 256)
        return std::nullopt;
    juce::MemoryOutputStream stream;
    if (!juce::Base64::convertFromBase64(stream, b64))
        return std::nullopt;
    const size_t expected = static_cast<size_t>(numFrames) * kFrameSize;
    if (stream.getDataSize() != expected * sizeof(float))
        return std::nullopt;

    EmbeddedWavetable t;
    t.name = name;
    t.numFrames = numFrames;
    t.frames.resize(expected);
    const auto* in = static_cast<const uint32_t*>(stream.getData());
    for (size_t i = 0; i < expected; ++i)
    {
        const uint32_t bits = juce::ByteOrder::swapIfBigEndian(in[i]);
        float f;
        std::memcpy(&f, &bits, sizeof f);
        t.frames[i] = std::isfinite(f) ? std::clamp(f, -4.0f, 4.0f) : 0.0f;
    }
    return t;
}

// ---------------------------------------------------------------------------
void PresetData::setParams(const ParamValues& values)
{
    params.clear();
    for (int i = 0; i < kNumParams; ++i)
    {
        const auto& spec = paramSpec(i);
        const float v = values.v[static_cast<size_t>(i)];
        if (std::abs(v - spec.def) > 1.0e-6f * (1.0f + std::abs(spec.def)))
            params[spec.id] = v;
    }
}

ParamValues PresetData::getParams() const
{
    ParamValues out;
    out.setDefaults();
    for (const auto& [id, value] : params)
    {
        const auto p = paramFromId(id);
        if (p == P::Count || !std::isfinite(value))
            continue;
        const auto& spec = paramSpec(p);
        float v = std::clamp(value, spec.min, spec.max);
        if (spec.kind != ParamKind::Float)
            v = std::round(v);
        out[p] = v;
    }
    return out;
}

juce::String PresetData::toJson() const
{
    auto* root = new juce::DynamicObject();
    root->setProperty("format", "nami-preset");
    root->setProperty("version", kFormatVersion);
    root->setProperty("name", name);
    root->setProperty("author", author);
    root->setProperty("category", category);
    root->setProperty("description", description);
    juce::Array<juce::var> tagArray;
    for (const auto& t : tags)
        tagArray.add(t);
    root->setProperty("tags", tagArray);

    auto* paramObj = new juce::DynamicObject();
    for (const auto& [id, value] : params)
        paramObj->setProperty(juce::Identifier(id), value);
    root->setProperty("params", juce::var(paramObj));

    juce::Array<juce::var> lfo;
    for (const auto& s : lfoShapes)
        lfo.add(s);
    root->setProperty("lfoShapes", lfo);

    juce::Array<juce::var> order;
    for (int o : fxOrder)
        order.add(o);
    root->setProperty("fxOrder", order);

    juce::Array<juce::var> tables;
    for (size_t osc = 0; osc < wavetables.size(); ++osc)
        if (wavetables[osc].has_value())
        {
            auto* t = new juce::DynamicObject();
            t->setProperty("osc", static_cast<int>(osc));
            t->setProperty("name", wavetables[osc]->name);
            t->setProperty("frames", wavetables[osc]->numFrames);
            t->setProperty("data", wavetables[osc]->toBase64());
            tables.add(juce::var(t));
        }
    root->setProperty("wavetables", tables);

    return juce::JSON::toString(juce::var(root), false);
}

std::optional<PresetData> PresetData::fromJson(const juce::String& json)
{
    const auto root = juce::JSON::parse(json);
    if (!root.isObject() || root["format"].toString() != "nami-preset")
        return std::nullopt;
    if (static_cast<int>(root["version"]) > kFormatVersion)
        return std::nullopt; // written by a newer Nami

    PresetData d;
    d.name = root["name"].toString();
    d.author = root["author"].toString();
    d.category = root["category"].toString();
    d.description = root["description"].toString();
    if (const auto* tags = root["tags"].getArray())
        for (const auto& t : *tags)
            d.tags.add(t.toString());

    if (const auto* obj = root["params"].getDynamicObject())
        for (const auto& prop : obj->getProperties())
            d.params[prop.name.toString()] = static_cast<float>(static_cast<double>(prop.value));

    if (const auto* lfo = root["lfoShapes"].getArray())
        for (int i = 0; i < std::min(lfo->size(), kNumLfos); ++i)
            d.lfoShapes[static_cast<size_t>(i)] = (*lfo)[i].toString();

    if (const auto* order = root["fxOrder"].getArray())
        for (const auto& o : *order)
            d.fxOrder.push_back(static_cast<int>(o));

    if (const auto* tables = root["wavetables"].getArray())
        for (const auto& t : *tables)
        {
            const int osc = static_cast<int>(t["osc"]);
            if (osc < 0 || osc >= static_cast<int>(d.wavetables.size()))
                continue;
            d.wavetables[static_cast<size_t>(osc)] =
                EmbeddedWavetable::fromBase64(t["name"].toString(), static_cast<int>(t["frames"]), t["data"].toString());
        }
    if (d.name.isEmpty())
        d.name = "Untitled";
    return d;
}
} // namespace nami
