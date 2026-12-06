#pragma once

#include "state/ParamSpecs.h"

#include <juce_core/juce_core.h>

#include <map>
#include <optional>

namespace nami
{
/** An imported wavetable embedded in a preset / session: the source frames
    (numFrames * 2048 float samples), serialised as base64 float32 little-endian. */
struct EmbeddedWavetable
{
    juce::String name;
    int numFrames = 0;
    std::vector<float> frames;

    juce::String toBase64() const;
    static std::optional<EmbeddedWavetable> fromBase64(const juce::String& name, int numFrames, const juce::String& b64);
    bool operator==(const EmbeddedWavetable&) const = default;
};

/** Everything a preset stores, independent of the processor.

    JSON layout (format 1):
    {
      "format": "nami-preset", "version": 1,
      "name": "...", "author": "...", "category": "Bass", "tags": ["dark", ...],
      "description": "...",
      "params": { "<param id>": <plain value>, ... },   // only values that differ from the default
      "lfoShapes": ["x,y,c;...", ...],                   // 4 entries
      "fxOrder": [0, 8, 7, ...],                         // 9 effect indices
      "wavetables": [ { "osc": 0, "name": "...", "frames": 64, "data": "<base64 float32 LE>" } ]
    }
    Unknown parameter ids are ignored; missing ones load at their default, so
    presets survive parameter additions. */
struct PresetData
{
    static constexpr int kFormatVersion = 1;

    juce::String name, author, category, description;
    juce::StringArray tags;
    std::map<juce::String, float> params; ///< id -> plain value
    std::array<juce::String, kNumLfos> lfoShapes;
    std::vector<int> fxOrder;
    std::array<std::optional<EmbeddedWavetable>, 2> wavetables;

    /** Builds `params` from a full value set, keeping only non-default values. */
    void setParams(const ParamValues& values);
    /** Full value set: defaults overridden by the stored values (clamped to range). */
    ParamValues getParams() const;

    juce::String toJson() const;
    static std::optional<PresetData> fromJson(const juce::String& json);
};

/** Fixed preset categories (the browser filters on these). */
juce::StringArray presetCategories();
} // namespace nami
