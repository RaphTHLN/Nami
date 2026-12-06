#include "dsp/fx/DelayReverb.h"
#include "dsp/Filters.h"
#include "state/ModulationIds.h"

namespace nami::dsp::fx
{
// ---------------------------------------------------------------------------
float Delay::delayMs(const ParamValues& p, double bpm) noexcept
{
    if (!p.asBool(P::DelaySync))
        return p[P::DelayTime];
    const float beats = kSyncDivisionBeats[std::clamp(p.asInt(P::DelayDiv), 0, kNumSyncDivisions - 1)];
    return static_cast<float>(beats * 60000.0 / std::max(bpm, 1.0));
}

void Delay::prepare(double sr)
{
    sampleRate = sr;
    for (auto& d : lines)
        d.allocate(static_cast<int>(kMaxSeconds * sr));
    glideCoef = 1.0f - std::exp(-1.0f / (0.05f * static_cast<float>(sr))); // 50 ms glide
    reset();
}

void Delay::reset() noexcept
{
    for (auto& d : lines)
        d.clear();
    for (auto& f : lp)
        f.reset();
    for (auto& f : hp)
        f.reset();
    currentDelay = -1.0f;
    mixRamp.reset(-1.0e9f);
}

void Delay::process(float* l, float* r, int n, const ParamValues& p, const FxContext& ctx) noexcept
{
    const float maxDelay = static_cast<float>(lines[0].capacity() - 4);
    const float target = std::clamp(delayMs(p, ctx.bpm) * 0.001f * static_cast<float>(sampleRate), 1.0f, maxDelay);
    if (currentDelay < 0.0f)
        currentDelay = target;
    const float feedback = std::clamp(p[P::DelayFeedback], 0.0f, 1.0f);
    const bool pingPong = p.asBool(P::DelayPingPong);
    for (size_t c = 0; c < 2; ++c)
    {
        lp[c].setCutoff(p[P::DelayTone], sampleRate);
        hp[c].setCutoff(60.0f, sampleRate);
    }
    std::copy(l, l + n, dryL.begin());
    std::copy(r, r + n, dryR.begin());
    mixRamp.fill(p[P::DelayMix], mix.data(), n);

    for (int i = 0; i < n; ++i)
    {
        currentDelay += (target - currentDelay) * glideCoef;
        const float tapL = lines[0].read(currentDelay);
        const float tapR = lines[1].read(currentDelay);
        // Feedback path: tone LP, rumble HP, soft saturation (keeps 100 % feedback bounded).
        const float fbL = fastTanh(hp[0].hp(lp[0].lp(tapL)) * feedback);
        const float fbR = fastTanh(hp[1].hp(lp[1].lp(tapR)) * feedback);
        if (pingPong)
        {
            lines[0].push(sanitize(0.5f * (l[i] + r[i]) + fbR));
            lines[1].push(sanitize(fbL));
        }
        else
        {
            lines[0].push(sanitize(l[i] + fbL));
            lines[1].push(sanitize(r[i] + fbR));
        }
        l[i] = tapL;
        r[i] = tapR;
    }
    mixDryWet(dryL.data(), l, mix.data(), n);
    mixDryWet(dryR.data(), r, mix.data(), n);
}

// ---------------------------------------------------------------------------
namespace
{
// Mutually prime-ish base lengths (ms) for the 8 lines and the 4 diffusers.
constexpr float kLineMs[Reverb::kLines] = { 29.7f, 37.1f, 41.1f, 43.7f, 47.9f, 53.3f, 59.1f, 67.9f };
constexpr float kDiffuserMs[4] = { 4.71f, 3.59f, 12.73f, 9.31f };
constexpr float kMaxSizeScale = 2.2f;

/** In-place fast Walsh-Hadamard transform of 8 values, normalised (orthogonal). */
inline void hadamard8(std::array<float, 8>& x) noexcept
{
    for (size_t h = 1; h < 8; h <<= 1)
        for (size_t i = 0; i < 8; i += 2 * h)
            for (size_t j = i; j < i + h; ++j)
            {
                const float a = x[j], b = x[j + h];
                x[j] = a + b;
                x[j + h] = a - b;
            }
    constexpr float norm = 0.35355339059f; // 1/sqrt(8)
    for (auto& v : x)
        v *= norm;
}
} // namespace

void Reverb::prepare(double sr)
{
    sampleRate = sr;
    for (size_t i = 0; i < lines.size(); ++i)
    {
        lines[i].allocate(static_cast<int>((kLineMs[i] * kMaxSizeScale + 2.0f) * 0.001f * static_cast<float>(sr)));
        lfoInc[i] = (0.11f + 0.07f * static_cast<float>(i)) / static_cast<float>(sr); // 0.11 .. 0.6 Hz
    }
    for (size_t i = 0; i < diffusers.size(); ++i)
    {
        diffusers[i].length = std::max(2, static_cast<int>(kDiffuserMs[i] * 0.001f * static_cast<float>(sr)));
        diffusers[i].line.allocate(diffusers[i].length + 2);
    }
    preDelay.allocate(static_cast<int>(0.21 * sr));
    inputLowCut.setCutoff(60.0f, sr);
    for (auto& d : outDc)
        d.prepare(sr);
    reset();
}

void Reverb::reset() noexcept
{
    for (auto& l : lines)
        l.clear();
    for (auto& d : damping)
        d.reset();
    for (auto& d : diffusers)
        d.line.clear();
    preDelay.clear();
    inputLowCut.reset();
    for (auto& d : outDc)
        d.reset();
    state = {};
    for (size_t i = 0; i < lfoPhase.size(); ++i)
        lfoPhase[i] = static_cast<float>(i) / kLines;
    currentSize = -1.0f;
    mixRamp.reset(-1.0e9f);
}

void Reverb::process(float* l, float* r, int n, const ParamValues& p, const FxContext&) noexcept
{
    const float srf = static_cast<float>(sampleRate);
    const float targetSize = 0.3f + std::clamp(p[P::ReverbSize], 0.0f, 1.0f) * (kMaxSizeScale - 0.3f);
    if (currentSize < 0.0f)
        currentSize = targetSize;
    const float t60 = std::max(0.05f, p[P::ReverbDecay]);
    const float dampHz = 20000.0f * std::pow(0.02f, std::clamp(p[P::ReverbDamping], 0.0f, 1.0f)); // 20 kHz .. 400 Hz
    for (auto& d : damping)
        d.setCutoff(dampHz, sampleRate);
    const float pre = std::max(1.0f, p[P::ReverbPreDelay] * 0.001f * srf);
    const float width = std::clamp(p[P::ReverbWidth], 0.0f, 1.0f);
    std::copy(l, l + n, dryL.begin());
    std::copy(r, r + n, dryR.begin());
    mixRamp.fill(p[P::ReverbMix], mix.data(), n);

    std::array<float, kLines> lengths {}, gains {};
    for (int i = 0; i < n; ++i)
    {
        // Size glides slowly (pitch-shift artefacts are preferable to clicks).
        if ((i & (kControlRate - 1)) == 0)
        {
            currentSize += (targetSize - currentSize) * 0.02f;
            for (size_t k = 0; k < kLines; ++k)
            {
                lengths[k] = kLineMs[k] * currentSize * 0.001f * srf;
                gains[k] = std::pow(10.0f, -3.0f * lengths[k] / (t60 * srf)); // -60 dB after t60
            }
        }

        preDelay.push(inputLowCut.hp(0.5f * (l[i] + r[i])));
        float x = preDelay.read(pre);
        for (size_t d = 0; d < diffusers.size(); ++d)
            x = diffusers[d].process(x, 0.6f);
        const float side = 0.5f * (l[i] - r[i]);

        std::array<float, kLines> taps {};
        for (size_t k = 0; k < kLines; ++k)
        {
            lfoPhase[k] += lfoInc[k];
            lfoPhase[k] -= std::floor(lfoPhase[k]);
            const float mod = 0.0004f * srf * std::sin(kTwoPi * lfoPhase[k]); // +-0.4 ms
            taps[k] = damping[k].lp(lines[k].read(std::max(1.0f, lengths[k] + mod))) * gains[k];
        }
        auto mixed = taps;
        hadamard8(mixed);
        for (size_t k = 0; k < kLines; ++k)
        {
            const float in = (k & 1u) ? x - side * 0.5f : x + side * 0.5f;
            lines[k].push(sanitize(mixed[k] + in * 0.5f));
        }

        // Decorrelated outputs from alternating tap signs; width blends towards mono.
        const float outA = taps[0] - taps[2] + taps[4] - taps[6] + taps[1] + taps[5];
        const float outB = taps[1] - taps[3] + taps[5] - taps[7] + taps[2] + taps[6];
        const float mid = 0.5f * (outA + outB), sideOut = 0.5f * (outA - outB) * width;
        l[i] = outDc[0].process((mid + sideOut) * 0.35f);
        r[i] = outDc[1].process((mid - sideOut) * 0.35f);
    }
    mixDryWet(dryL.data(), l, mix.data(), n);
    mixDryWet(dryR.data(), r, mix.data(), n);
}
} // namespace nami::dsp::fx
