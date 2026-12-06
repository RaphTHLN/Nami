#pragma once

#include <juce_core/juce_core.h>

#include <memory>
#include <vector>

namespace nami::dsp
{
/** An immutable, band-limited wavetable.

    - Up to kMaxFrames single-cycle frames of kSize samples.
    - kNumMips mip levels: level m keeps harmonics 1 .. (kSize/2 >> m), i.e. one
      table per octave. Level 0 is full bandwidth, level 10 is a pure sine.
    - Every stored frame is padded (one sample before, three after) so that a
      4-point cubic read never needs a modulo.

    Built once on a non-real-time thread (see WavetableBuilder), then shared
    read-only with the audio thread. */
class Wavetable
{
public:
    static constexpr int kSize = 2048;
    static constexpr int kSizeLog2 = 11;
    static constexpr int kMaxFrames = 256;
    static constexpr int kNumMips = 11;
    static constexpr int kPadBefore = 1;
    static constexpr int kStride = kSize + 4;

    Wavetable(juce::String name, int numFrames);

    const juce::String& getName() const noexcept { return name; }
    int getNumFrames() const noexcept { return numFrames; }

    /** Pointer to sample 0 of a frame; indices -1 .. kSize + 2 are valid. */
    const float* frame(int mip, int frameIndex) const noexcept
    {
        return data.data() + (static_cast<size_t>(mip) * static_cast<size_t>(numFrames) + static_cast<size_t>(frameIndex)) * kStride + kPadBefore;
    }

    /** The original (un-filtered, DC removed, normalised) frames, numFrames * kSize
        samples. Kept for display and for embedding into presets. */
    const std::vector<float>& getSourceFrames() const noexcept { return source; }

    /** Highest harmonic present in a mip level. */
    static constexpr int harmonicsInMip(int mip) noexcept { return (kSize / 2) >> mip; }

    /** Chooses the mip level for a phase increment (cycles per sample).
        `maxRatio` is the highest allowed partial frequency as a fraction of the
        sample rate (0.5 = Nyquist; slightly above is fine when the fold-back
        lands above the audible band, see WavetableOscillator). */
    static int mipForIncrement(float increment, float maxRatio) noexcept
    {
        const float harmonicsAllowed = maxRatio / std::max(increment, 1.0e-9f);
        int mip = 0;
        while (mip < kNumMips - 1 && static_cast<float>(harmonicsInMip(mip)) > harmonicsAllowed)
            ++mip;
        return mip;
    }

private:
    friend class WavetableBuilder;
    float* frameMutable(int mip, int frameIndex) noexcept
    {
        return const_cast<float*>(frame(mip, frameIndex));
    }

    juce::String name;
    int numFrames;
    std::vector<float> data;
    std::vector<float> source;
};

using WavetablePtr = std::shared_ptr<const Wavetable>;

/** Turns raw single-cycle frames into a mip-mapped, band-limited Wavetable.
    Allocates: call only from a non-real-time thread. */
class WavetableBuilder
{
public:
    /** `frames` holds numFrames * Wavetable::kSize samples. */
    static WavetablePtr build(const juce::String& name, const float* frames, int numFrames);

    /** Builds from arbitrary audio: slices into kSize frames (max kMaxFrames).
        Inputs shorter than one frame are treated as a single cycle and resampled. */
    static WavetablePtr fromAudio(const juce::String& name, const float* samples, int numSamples);

    /** Loads a .wav / .aiff file and calls fromAudio(); returns nullptr on failure. */
    static WavetablePtr fromFile(const juce::File& file);
};
} // namespace nami::dsp
