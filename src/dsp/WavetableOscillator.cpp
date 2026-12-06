#include "dsp/WavetableOscillator.h"

namespace nami::dsp
{
namespace
{
constexpr float kPhaseToFloat = 1.0f / 4294967296.0f;           // 2^-32
constexpr int kFracBits = 32 - Wavetable::kSizeLog2;               // 21
constexpr uint32_t kFracMask = (1u << kFracBits) - 1u;
constexpr float kFracScale = 1.0f / static_cast<float>(1u << kFracBits);

inline uint32_t toFixed(float cycles) noexcept
{
    return static_cast<uint32_t>(static_cast<int64_t>(static_cast<double>(cycles) * 4294967296.0));
}

inline float readFrame(const float* f, uint32_t phase) noexcept
{
    const auto idx = static_cast<int>(phase >> kFracBits);
    const float t = static_cast<float>(phase & kFracMask) * kFracScale;
    return hermite(f[idx - 1], f[idx], f[idx + 1], f[idx + 2], t);
}
} // namespace

void WavetableOscillator::prepare(double sr) noexcept
{
    sampleRate = sr;
    // Partials may exceed Nyquist as long as their alias folds back above 20 kHz,
    // capped at 0.6 sr so that downstream non-linearities see little ultrasonic content.
    maxPartialRatio = std::clamp(static_cast<float>((sr - 20000.0) / sr), 0.5f, 0.6f);
}

void WavetableOscillator::resetPhases(float phase, float randomAmount, Random& rng) noexcept
{
    const float base = phase - std::floor(phase);
    for (auto& p : phases)
    {
        const float r = base + rng.nextFloat() * std::clamp(randomAmount, 0.0f, 1.0f);
        p = toFixed(r - std::floor(r));
    }
    lastFramePos = -1.0f;
    lastLevel = -1.0f;
}

void WavetableOscillator::computeLayout(const Settings& s, UnisonLayout& out) const noexcept
{
    const int U = std::clamp(s.unison, 1, kMaxUnison);
    float sumSq = 0.0f;
    std::array<float, kMaxUnison> gains {};
    for (int u = 0; u < U; ++u)
    {
        const float x = U > 1 ? 2.0f * static_cast<float>(u) / static_cast<float>(U - 1) - 1.0f : 0.0f;
        out.detune[static_cast<size_t>(u)] = x * s.detuneSemis;
        const bool centre = U <= 2 || std::abs(x) <= 1.0f / static_cast<float>(U - 1) + 1.0e-4f;
        const float g = centre ? 1.0f : std::clamp(s.blend, 0.0f, 1.0f);
        gains[static_cast<size_t>(u)] = g;
        sumSq += g * g;
    }
    const float norm = sumSq > 0.0f ? 1.0f / std::sqrt(sumSq) : 0.0f;
    for (int u = 0; u < U; ++u)
    {
        const float x = U > 1 ? 2.0f * static_cast<float>(u) / static_cast<float>(U - 1) - 1.0f : 0.0f;
        const float side = (u % 2 == 0) ? x : -x;
        float gl, gr;
        panGains(s.pan + s.stereoSpread * side, gl, gr);
        out.gainL[static_cast<size_t>(u)] = gains[static_cast<size_t>(u)] * norm * gl;
        out.gainR[static_cast<size_t>(u)] = gains[static_cast<size_t>(u)] * norm * gr;
    }
}

void WavetableOscillator::render(const Settings& s, float* outL, float* outR, float* mono, int n) noexcept
{
    if (table == nullptr || n <= 0)
        return;

    const int U = std::clamp(s.unison, 1, kMaxUnison);
    UnisonLayout layout;
    computeLayout(s, layout);

    // Per-sample ramps of frame position and level across the sub-block.
    const int lastFrame = table->getNumFrames() - 1;
    const float posStart = lastFramePos < 0.0f ? s.framePos : lastFramePos;
    const float levelStart = lastLevel < 0.0f ? s.level : lastLevel;
    lastFramePos = s.framePos;
    lastLevel = s.level;

    std::array<int, kMaxChunk> frameIndex;
    std::array<float, kMaxChunk> frameFrac, gain;
    const float invN = 1.0f / static_cast<float>(n);
    for (int i = 0; i < n; ++i)
    {
        const float t = static_cast<float>(i + 1) * invN;
        const float fp = std::clamp(posStart + (s.framePos - posStart) * t, 0.0f, 1.0f) * static_cast<float>(lastFrame);
        const int f0 = std::min(static_cast<int>(fp), std::max(lastFrame - 1, 0));
        frameIndex[static_cast<size_t>(i)] = f0;
        frameFrac[static_cast<size_t>(i)] = lastFrame > 0 ? fp - static_cast<float>(f0) : 0.0f;
        gain[static_cast<size_t>(i)] = levelStart + (s.level - levelStart) * t;
    }

    for (int u = 0; u < U; ++u)
    {
        const float inc = s.increment * semitonesToRatio(layout.detune[static_cast<size_t>(u)]);
        uint32_t phase = phases[static_cast<size_t>(u)];
        const uint32_t step = toFixed(std::clamp(inc, 0.0f, 0.5f));

        // Above the allowed band even the sine mip would alias: stay silent.
        if (inc <= 0.0f || inc >= maxPartialRatio)
        {
            phases[static_cast<size_t>(u)] = phase + step * static_cast<uint32_t>(n);
            continue;
        }

        const int mip = Wavetable::mipForIncrement(inc, maxPartialRatio);
        const float gl = layout.gainL[static_cast<size_t>(u)];
        const float gr = layout.gainR[static_cast<size_t>(u)];

        for (int i = 0; i < n; ++i)
        {
            const int f0 = frameIndex[static_cast<size_t>(i)];
            const float ff = frameFrac[static_cast<size_t>(i)];
            const float* fa = table->frame(mip, f0);
            float v = readFrame(fa, phase);
            if (ff > 0.0f)
            {
                const float vb = readFrame(table->frame(mip, f0 + 1), phase);
                v += (vb - v) * ff;
            }
            v *= gain[static_cast<size_t>(i)];
            outL[i] += v * gl;
            outR[i] += v * gr;
            if (mono != nullptr)
                mono[i] += v;
            phase += step;
        }
        phases[static_cast<size_t>(u)] = phase;
    }
    juce::ignoreUnused(kPhaseToFloat);
}
} // namespace nami::dsp
