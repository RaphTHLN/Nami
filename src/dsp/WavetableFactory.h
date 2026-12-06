#pragma once

#include "dsp/Wavetable.h"

#include <mutex>

namespace nami::dsp
{
/** The ten procedurally generated factory wavetables.
    Tables are built lazily on first request (non-real-time) and cached with weak
    references so that several plugin instances share the same memory. */
class WavetableFactory
{
public:
    static constexpr int kNumFactoryTables = 10;
    static constexpr int kFramesPerTable = 64;

    static juce::StringArray getNames();

    /** Thread-safe, allocates: never call from the audio thread. */
    static WavetablePtr get(int index);

    /** 4-frame band-limited table for the sub oscillator: sine, triangle, saw, square. */
    static WavetablePtr getSubTable();

    /** Generates the raw frames (numFrames * kSize samples) without mip-mapping. */
    static std::vector<float> generateRawFrames(int index, int numFrames = kFramesPerTable);
};
} // namespace nami::dsp
