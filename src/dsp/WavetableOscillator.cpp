#include "dsp/WavetableOscillator.h"

namespace nami::dsp
{
namespace
{
constexpr int kFracBits = 32 - Wavetable::kSizeLog2;               // 21
constexpr uint32_t kFracMask = (1u << kFracBits) - 1u;
constexpr float kFracScale = 1.0f / static_cast<float>(1u << kFracBits);
constexpr float kPhaseScale = 1.0f / 4294967296.0f;                // 2^-32
constexpr float kSizeF = static_cast<float>(Wavetable::kSize);

inline uint32_t toFixed(float cycles) noexcept
{
    return static_cast<uint32_t>(static_cast<int64_t>(static_cast<double>(cycles) * 4294967296.0));
}

/** Read at an integer (fixed-point) phase. */
inline float readFixed(const float* f, uint32_t phase) noexcept
{
    const auto idx = static_cast<int>(phase >> kFracBits);
    const float t = static_cast<float>(phase & kFracMask) * kFracScale;
    return hermite(f[idx - 1], f[idx], f[idx + 1], f[idx + 2], t);
}

/** Read at a float phase in [0, 1]. */
inline float readFloat(const float* f, float p) noexcept
{
    const float pos = std::clamp(p, 0.0f, 1.0f) * kSizeF;
    const int idx = std::min(static_cast<int>(pos), Wavetable::kSize - 1);
    const float t = pos - static_cast<float>(idx);
    return hermite(f[idx - 1], f[idx], f[idx + 1], f[idx + 2], t);
}

inline float frac(float x) noexcept { return x - std::floor(x); }

/** Rational "bend": maps u in [0,1] onto [0,1]; c > 0 concave, -1 < c < 0 convex. */
inline float bend(float u, float c) noexcept { return u * (1.0f + c) / (1.0f + c * u); }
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

WavetableOscillator::WarpCoeffs WavetableOscillator::warpCoeffs(WarpMode mode, float a) noexcept
{
    a = std::clamp(a, 0.0f, 1.0f);
    WarpCoeffs c;
    switch (mode)
    {
    case WarpMode::Sync: c.a = 1.0f + 15.0f * a; break;                // slave ratio
    case WarpMode::BendPlus: c.a = -0.9f * a; break;                   // convex
    case WarpMode::BendMinus: c.a = 9.0f * a; break;                   // concave
    case WarpMode::Pwm:
        c.a = 1.0f - 0.97f * a;                                        // width
        c.b = 1.0f / c.a;
        break;
    case WarpMode::Asym:
        c.a = 0.5f - 0.47f * a;                                        // knee
        c.b = 0.5f / c.a;
        c.c = 0.5f / (1.0f - c.a);
        break;
    case WarpMode::Quantize: c.a = std::exp2(1.0f + (1.0f - a) * 6.0f); break; // levels
    default: c.a = a; break;
    }
    return c;
}

float WavetableOscillator::warpBandwidthFactor(WarpMode mode, float amount) noexcept
{
    const auto c = warpCoeffs(mode, amount);
    switch (mode)
    {
    case WarpMode::Sync: return c.a;
    case WarpMode::BendPlus: return 1.0f / (1.0f + c.a);
    case WarpMode::BendMinus: return 1.0f + c.a;
    case WarpMode::Pwm: return c.b;
    case WarpMode::Asym: return std::max(c.b, c.c);
    case WarpMode::Mirror: return amount > 0.0f ? 2.0f : 1.0f;
    case WarpMode::Fm: return 1.0f + 4.0f * std::clamp(amount, 0.0f, 1.0f);
    default: return 1.0f;
    }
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
        const float g = gains[static_cast<size_t>(u)] * norm;
        out.norm[static_cast<size_t>(u)] = g;
        out.gainL[static_cast<size_t>(u)] = g * gl;
        out.gainR[static_cast<size_t>(u)] = g * gr;
    }
}

template <WarpMode M>
void WavetableOscillator::renderVoice(const Settings& s, const Ramps& r, int mip, uint32_t& phaseRef, uint32_t step,
                                      float gl, float gr, float norm, float* outL, float* outR, float* mono,
                                      int n) const noexcept
{
    const auto c = warpCoeffs(M, s.warpAmount);
    const float amount = std::clamp(s.warpAmount, 0.0f, 1.0f);
    const float* mod = s.modSource;
    uint32_t phase = phaseRef;

    for (int i = 0; i < n; ++i)
    {
        const auto ui = static_cast<size_t>(i);
        const float* fa = table->frame(mip, r.frameIndex[ui]);
        const float ff = r.frameFrac[ui];
        const float* fb = ff > 0.0f ? table->frame(mip, r.frameIndex[ui] + 1) : nullptr;

        auto readAt = [&](float p) {
            float v = readFloat(fa, p);
            if (fb != nullptr)
                v += (readFloat(fb, p) - v) * ff;
            return v;
        };

        float v;
        if constexpr (M == WarpMode::Off || M == WarpMode::Rm || M == WarpMode::Quantize)
        {
            v = readFixed(fa, phase);
            if (fb != nullptr)
                v += (readFixed(fb, phase) - v) * ff;
            if constexpr (M == WarpMode::Rm)
                v *= 1.0f + amount * ((mod != nullptr ? mod[i] : 0.0f) - 1.0f);
            if constexpr (M == WarpMode::Quantize)
                v = std::round(v * c.a) / c.a;
        }
        else
        {
            const float p = static_cast<float>(phase) * kPhaseScale;
            if constexpr (M == WarpMode::Sync)
                v = readAt(frac(p * c.a));
            else if constexpr (M == WarpMode::BendPlus || M == WarpMode::BendMinus)
            {
                const float y = 2.0f * p - 1.0f;
                const float b = bend(std::abs(y), c.a);
                v = readAt(0.5f + 0.5f * (y < 0.0f ? -b : b));
            }
            else if constexpr (M == WarpMode::Pwm)
                v = readAt(p < c.a ? p * c.b : 0.0f);
            else if constexpr (M == WarpMode::Asym)
                v = readAt(p < c.a ? p * c.b : 0.5f + (p - c.a) * c.c);
            else if constexpr (M == WarpMode::Mirror)
            {
                const float m = p < 0.5f ? 2.0f * p : 2.0f - 2.0f * p;
                const float a = readAt(p);
                v = a + (readAt(m) - a) * amount;
            }
            else // Fm (phase modulation by the other oscillator)
                v = readAt(frac(p + 2.0f * amount * (mod != nullptr ? mod[i] : 0.0f)));
        }

        const float g = v * r.gain[ui];
        outL[i] += g * gl;
        outR[i] += g * gr;
        if (mono != nullptr)
            mono[i] += v * norm;
        phase += step;
    }
    phaseRef = phase;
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

    Ramps r;
    const float invN = 1.0f / static_cast<float>(n);
    for (int i = 0; i < n; ++i)
    {
        const float t = static_cast<float>(i + 1) * invN;
        const float fp = std::clamp(posStart + (s.framePos - posStart) * t, 0.0f, 1.0f) * static_cast<float>(lastFrame);
        const int f0 = std::min(static_cast<int>(fp), std::max(lastFrame - 1, 0));
        r.frameIndex[static_cast<size_t>(i)] = f0;
        r.frameFrac[static_cast<size_t>(i)] = lastFrame > 0 ? fp - static_cast<float>(f0) : 0.0f;
        r.gain[static_cast<size_t>(i)] = levelStart + (s.level - levelStart) * t;
    }

    const float bwFactor = warpBandwidthFactor(s.warp, s.warpAmount);

    for (int u = 0; u < U; ++u)
    {
        const auto uu = static_cast<size_t>(u);
        const float inc = s.increment * semitonesToRatio(layout.detune[uu]);
        uint32_t& phase = phases[uu];
        const uint32_t step = toFixed(std::clamp(inc, 0.0f, 0.5f));

        // Above the allowed band even the sine mip would alias: stay silent.
        if (inc <= 0.0f || inc >= maxPartialRatio)
        {
            phase += step * static_cast<uint32_t>(n);
            continue;
        }

        const int mip = Wavetable::mipForIncrement(inc * bwFactor, maxPartialRatio);
        const float gl = layout.gainL[uu], gr = layout.gainR[uu], nm = layout.norm[uu];

        switch (s.warp)
        {
        case WarpMode::Sync: renderVoice<WarpMode::Sync>(s, r, mip, phase, step, gl, gr, nm, outL, outR, mono, n); break;
        case WarpMode::BendPlus: renderVoice<WarpMode::BendPlus>(s, r, mip, phase, step, gl, gr, nm, outL, outR, mono, n); break;
        case WarpMode::BendMinus: renderVoice<WarpMode::BendMinus>(s, r, mip, phase, step, gl, gr, nm, outL, outR, mono, n); break;
        case WarpMode::Pwm: renderVoice<WarpMode::Pwm>(s, r, mip, phase, step, gl, gr, nm, outL, outR, mono, n); break;
        case WarpMode::Asym: renderVoice<WarpMode::Asym>(s, r, mip, phase, step, gl, gr, nm, outL, outR, mono, n); break;
        case WarpMode::Mirror: renderVoice<WarpMode::Mirror>(s, r, mip, phase, step, gl, gr, nm, outL, outR, mono, n); break;
        case WarpMode::Fm: renderVoice<WarpMode::Fm>(s, r, mip, phase, step, gl, gr, nm, outL, outR, mono, n); break;
        case WarpMode::Rm: renderVoice<WarpMode::Rm>(s, r, mip, phase, step, gl, gr, nm, outL, outR, mono, n); break;
        case WarpMode::Quantize: renderVoice<WarpMode::Quantize>(s, r, mip, phase, step, gl, gr, nm, outL, outR, mono, n); break;
        default: renderVoice<WarpMode::Off>(s, r, mip, phase, step, gl, gr, nm, outL, outR, mono, n); break;
        }
    }
}
} // namespace nami::dsp
