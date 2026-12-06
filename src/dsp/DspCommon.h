#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <numbers>

namespace nami::dsp
{
inline constexpr float kPi = std::numbers::pi_v<float>;
inline constexpr float kTwoPi = 2.0f * kPi;

/** Internal processing chunk. Voices and FX never see more than this many
    samples at once, whatever block size the host uses. */
inline constexpr int kMaxChunk = 256;

/** Control-rate period: modulation is evaluated every kControlRate samples
    and gains are ramped linearly in between. */
inline constexpr int kControlRate = 16;

inline constexpr int kMaxVoices = 16;       ///< user polyphony limit
inline constexpr int kVoicePool = 24;       ///< physical voices (extra ones fade out stolen notes)
inline constexpr int kMaxUnison = 16;

inline float midiNoteToHz(float note) noexcept
{
    return 440.0f * std::exp2((note - 69.0f) * (1.0f / 12.0f));
}

inline float semitonesToRatio(float st) noexcept
{
    return std::exp2(st * (1.0f / 12.0f));
}

inline float dbToGain(float db) noexcept
{
    return db <= -100.0f ? 0.0f : std::pow(10.0f, db * 0.05f);
}

/** Equal-power pan, pan in [-1, 1]. */
inline void panGains(float pan, float& l, float& r) noexcept
{
    const float a = (std::clamp(pan, -1.0f, 1.0f) + 1.0f) * (kPi * 0.25f);
    l = std::cos(a) * std::numbers::sqrt2_v<float>;
    r = std::sin(a) * std::numbers::sqrt2_v<float>;
}

/** 4-point, 3rd-order Hermite (Catmull-Rom) interpolation. */
inline float hermite(float xm1, float x0, float x1, float x2, float t) noexcept
{
    const float c1 = 0.5f * (x1 - xm1);
    const float c2 = xm1 - 2.5f * x0 + 2.0f * x1 - 0.5f * x2;
    const float c3 = 0.5f * (x2 - xm1) + 1.5f * (x0 - x1);
    return ((c3 * t + c2) * t + c1) * t + x0;
}

/** Small, fast, allocation-free PRNG (xorshift32) usable on the audio thread. */
struct Random
{
    uint32_t state = 0x9e3779b9u;
    explicit Random(uint32_t seed = 0x9e3779b9u) noexcept : state(seed ? seed : 0x9e3779b9u) {}
    uint32_t nextU32() noexcept
    {
        state ^= state << 13;
        state ^= state >> 17;
        state ^= state << 5;
        return state;
    }
    /** Uniform in [0, 1). */
    float nextFloat() noexcept { return static_cast<float>(nextU32() >> 8) * (1.0f / 16777216.0f); }
    /** Uniform in [-1, 1). */
    float nextBipolar() noexcept { return nextFloat() * 2.0f - 1.0f; }
};

/** Flushes values that became denormal / non-finite to zero (filter states). */
inline float sanitize(float x) noexcept
{
    return (std::isfinite(x) && std::abs(x) > 1.0e-15f) ? x : 0.0f;
}
} // namespace nami::dsp
