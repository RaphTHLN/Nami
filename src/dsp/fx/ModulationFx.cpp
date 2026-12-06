#include "dsp/fx/ModulationFx.h"

namespace nami::dsp::fx
{
namespace
{
inline float triangle(float ph) noexcept
{
    ph -= std::floor(ph);
    return ph < 0.5f ? 4.0f * ph - 1.0f : 3.0f - 4.0f * ph; // -1..1
}
inline float wrap(float ph) noexcept { return ph - std::floor(ph); }
} // namespace

// ---------------------------------------------------------------------------
void Chorus::prepare(double sr)
{
    sampleRate = sr;
    for (auto& d : lines)
        d.allocate(static_cast<int>(0.06 * sr)); // 30 ms base + 30 ms depth headroom
    reset();
}

void Chorus::reset() noexcept
{
    for (auto& d : lines)
        d.clear();
    fb = {};
    phase = 0.0f;
    mixRamp.reset(-1.0e9f);
}

void Chorus::process(float* l, float* r, int n, const ParamValues& p, const FxContext&) noexcept
{
    const float srf = static_cast<float>(sampleRate);
    const float inc = p[P::ChorusRate] / srf;
    const float base = p[P::ChorusDelay] * 0.001f * srf;
    const float depth = std::clamp(p[P::ChorusDepth], 0.0f, 1.0f) * 0.006f * srf; // up to +-6 ms
    const float feedback = std::clamp(p[P::ChorusFeedback], 0.0f, 0.9f);
    std::copy(l, l + n, dryL.begin());
    std::copy(r, r + n, dryR.begin());
    mixRamp.fill(p[P::ChorusMix], mix.data(), n);

    float* io[2] = { l, r };
    for (int i = 0; i < n; ++i)
    {
        for (size_t c = 0; c < 2; ++c)
        {
            const float x = io[c][i];
            lines[c].push(x + fb[c] * feedback);
            const float off = c == 0 ? 0.0f : 0.25f;
            const float m1 = std::sin(kTwoPi * wrap(phase + off));
            const float m2 = std::sin(kTwoPi * wrap(phase + off + 0.5f));
            const float d1 = std::max(1.0f, base + depth * m1);
            const float d2 = std::max(1.0f, base * 1.3f + depth * m2);
            const float y = 0.5f * (lines[c].read(d1) + lines[c].read(d2));
            fb[c] = sanitize(y);
            io[c][i] = y;
        }
        phase = wrap(phase + inc);
    }
    mixDryWet(dryL.data(), l, mix.data(), n);
    mixDryWet(dryR.data(), r, mix.data(), n);
}

// ---------------------------------------------------------------------------
void Flanger::prepare(double sr)
{
    sampleRate = sr;
    for (auto& d : lines)
        d.allocate(static_cast<int>(0.012 * sr));
    reset();
}

void Flanger::reset() noexcept
{
    for (auto& d : lines)
        d.clear();
    fb = {};
    phase = 0.0f;
    mixRamp.reset(-1.0e9f);
}

void Flanger::process(float* l, float* r, int n, const ParamValues& p, const FxContext&) noexcept
{
    const float srf = static_cast<float>(sampleRate);
    const float inc = p[P::FlangerRate] / srf;
    const float minD = 0.0003f * srf;                                                  // 0.3 ms
    const float range = std::clamp(p[P::FlangerDepth], 0.0f, 1.0f) * 0.0067f * srf;   // up to 7 ms
    const float feedback = std::clamp(p[P::FlangerFeedback], -0.95f, 0.95f);
    std::copy(l, l + n, dryL.begin());
    std::copy(r, r + n, dryR.begin());
    mixRamp.fill(p[P::FlangerMix], mix.data(), n);

    float* io[2] = { l, r };
    for (int i = 0; i < n; ++i)
    {
        for (size_t c = 0; c < 2; ++c)
        {
            const float lfo = 0.5f * (1.0f + triangle(phase + (c == 0 ? 0.0f : 0.25f)));
            lines[c].push(io[c][i] + fb[c] * feedback);
            const float y = lines[c].read(minD + range * lfo);
            fb[c] = sanitize(y);
            io[c][i] = y;
        }
        phase = wrap(phase + inc);
    }
    // Flanging comes from summing dry and delayed signals: mix 1 = 50/50.
    for (int i = 0; i < n; ++i)
    {
        const float m = mix[static_cast<size_t>(i)];
        l[i] = dryL[static_cast<size_t>(i)] * (1.0f - 0.5f * m) + l[i] * 0.5f * m;
        r[i] = dryR[static_cast<size_t>(i)] * (1.0f - 0.5f * m) + r[i] * 0.5f * m;
    }
}

// ---------------------------------------------------------------------------
void Phaser::prepare(double sr)
{
    sampleRate = sr;
    reset();
}

void Phaser::reset() noexcept
{
    ch = {};
    phase = 0.0f;
    mixRamp.reset(-1.0e9f);
}

void Phaser::process(float* l, float* r, int n, const ParamValues& p, const FxContext&) noexcept
{
    static constexpr int kStages[] = { 4, 6, 8, 12 };
    const int stages = kStages[std::clamp(p.asInt(P::PhaserStages), 0, 3)];
    const float srf = static_cast<float>(sampleRate);
    const float inc = p[P::PhaserRate] / srf;
    const float centre = p[P::PhaserFreq];
    const float octaves = std::clamp(p[P::PhaserDepth], 0.0f, 1.0f) * 3.0f;
    const float feedback = std::clamp(p[P::PhaserFeedback], -0.95f, 0.95f);
    mixRamp.fill(p[P::PhaserMix], mix.data(), n);

    float* io[2] = { l, r };
    for (int start = 0; start < n; start += kControlRate)
    {
        const int len = std::min(kControlRate, n - start);
        for (size_t c = 0; c < 2; ++c)
        {
            // Coefficient per control block (stereo: right LFO 90 deg ahead).
            const float lfo = std::sin(kTwoPi * wrap(phase + (c == 0 ? 0.0f : 0.25f)));
            const float hz = std::clamp(centre * std::exp2(octaves * lfo), 20.0f, srf * 0.45f);
            const float t = std::tan(kPi * hz / srf);
            const float a = (t - 1.0f) / (t + 1.0f);
            auto& st = ch[c];
            for (int i = start; i < start + len; ++i)
            {
                const float dry = io[c][i];
                float x = dry + st.fb * feedback;
                for (size_t s = 0; s < static_cast<size_t>(stages); ++s)
                {
                    const float y = a * x + st.x1[s] - a * st.y1[s];
                    st.x1[s] = x;
                    st.y1[s] = sanitize(y);
                    x = y;
                }
                st.fb = sanitize(x);
                const float m = mix[static_cast<size_t>(i)];
                io[c][i] = dry * (1.0f - 0.5f * m) + x * 0.5f * m;
            }
        }
        phase = wrap(phase + inc * static_cast<float>(len));
    }
}
} // namespace nami::dsp::fx
