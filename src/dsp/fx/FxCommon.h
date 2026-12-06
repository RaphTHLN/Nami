#pragma once

#include "dsp/DspCommon.h"
#include "state/ParamSpecs.h"

#include <vector>

namespace nami::dsp::fx
{
struct FxContext
{
    double sampleRate = 48000.0;
    double bpm = 120.0;
};

/** Common interface of the nine effects. process() is in-place, includes the
    effect's own dry/wet mix, and receives at most kMaxChunk samples. */
class Effect
{
public:
    virtual ~Effect() = default;
    virtual void prepare(double sampleRate) = 0; ///< allocates
    virtual void reset() noexcept = 0;
    virtual void process(float* l, float* r, int n, const ParamValues& p, const FxContext& ctx) noexcept = 0;
};

/** Linear per-sample ramp of a block-rate value (dry/wet, gains). */
class Ramp
{
public:
    void reset(float v) noexcept { last = v; }
    /** Fills `out` with n values going from the previous target to `target`. */
    void fill(float target, float* out, int n) noexcept
    {
        const float start = last < -1.0e8f ? target : last;
        const float step = (target - start) / static_cast<float>(n);
        for (int i = 0; i < n; ++i)
            out[i] = start + step * static_cast<float>(i + 1);
        last = target;
    }

private:
    float last = -1.0e9f;
};

/** Applies `wet` (ramped) between the dry copy and the processed signal. */
inline void mixDryWet(const float* dry, float* wetInOut, const float* wetAmount, int n) noexcept
{
    for (int i = 0; i < n; ++i)
        wetInOut[i] = dry[i] + (wetInOut[i] - dry[i]) * wetAmount[i];
}

/** Power-of-two circular delay line with fractional (cubic) reads. */
class DelayLine
{
public:
    void allocate(int maxDelaySamples)
    {
        int size = 1;
        while (size < maxDelaySamples + 4)
            size <<= 1;
        buffer.assign(static_cast<size_t>(size), 0.0f);
        mask = size - 1;
        write = 0;
    }
    void clear() noexcept { std::fill(buffer.begin(), buffer.end(), 0.0f); }
    void push(float x) noexcept
    {
        buffer[static_cast<size_t>(write)] = x;
        write = (write + 1) & mask;
    }
    /** Delay in samples (>= 1). Must be called after push() for the current sample. */
    float read(float delay) const noexcept
    {
        const float pos = static_cast<float>(write) - 1.0f - delay;
        const int i0 = static_cast<int>(std::floor(pos));
        const float t = pos - static_cast<float>(i0);
        auto at = [this](int i) { return buffer[static_cast<size_t>(i & mask)]; };
        return hermite(at(i0 - 1), at(i0), at(i0 + 1), at(i0 + 2), t);
    }
    float readInt(int delay) const noexcept { return buffer[static_cast<size_t>((write - 1 - delay) & mask)]; }
    int capacity() const noexcept { return mask - 3; }

private:
    std::vector<float> buffer;
    int mask = 0;
    int write = 0;
};

/** One-pole low-pass (TPT form). */
class OnePole
{
public:
    void setCutoff(float hz, double sr) noexcept
    {
        const float g = std::tan(kPi * std::clamp(hz, 5.0f, static_cast<float>(sr) * 0.49f) / static_cast<float>(sr));
        G = g / (1.0f + g);
    }
    float lp(float x) noexcept
    {
        const float v = (x - s) * G;
        const float y = v + s;
        s = sanitize(y + v);
        return y;
    }
    float hp(float x) noexcept { return x - lp(x); }
    void reset() noexcept { s = 0.0f; }

private:
    float G = 0.5f, s = 0.0f;
};

/** First-order DC blocker (~10 Hz). */
class DcBlocker
{
public:
    void prepare(double sr) noexcept { R = 1.0f - (kTwoPi * 10.0f / static_cast<float>(sr)); }
    float process(float x) noexcept
    {
        const float y = x - x1 + R * y1;
        x1 = x;
        y1 = sanitize(y);
        return y1;
    }
    void reset() noexcept { x1 = y1 = 0.0f; }

private:
    float R = 0.999f, x1 = 0.0f, y1 = 0.0f;
};

/** Biquad, transposed direct form II, RBJ cookbook designs. */
class Biquad
{
public:
    void setPeak(float hz, float q, float gainDb, double sr) noexcept;
    void setLowShelf(float hz, float gainDb, double sr) noexcept;
    void setHighShelf(float hz, float gainDb, double sr) noexcept;
    float process(float x) noexcept
    {
        const float y = b0 * x + z1;
        z1 = sanitize(b1 * x - a1 * y + z2);
        z2 = sanitize(b2 * x - a2 * y);
        return y;
    }
    void reset() noexcept { z1 = z2 = 0.0f; }

private:
    void set(double b0_, double b1_, double b2_, double a0, double a1_, double a2_) noexcept;
    float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
};
} // namespace nami::dsp::fx
