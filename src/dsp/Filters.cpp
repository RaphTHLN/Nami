#include "dsp/Filters.h"

namespace nami::dsp
{
namespace
{
inline float prewarp(float cutoffHz, double sampleRate) noexcept
{
    const float fc = std::clamp(cutoffHz, 10.0f, static_cast<float>(sampleRate) * 0.49f);
    return std::tan(kPi * fc / static_cast<float>(sampleRate));
}
} // namespace

// ---------------------------------------------------------------------------
void SvfFilter::setCoefficients(float cutoffHz, float resonance, double sampleRate) noexcept
{
    const float g = prewarp(cutoffHz, sampleRate);
    auto make = [g](float k) {
        Coeffs c;
        c.k = k;
        c.a1 = 1.0f / (1.0f + g * (g + k));
        c.a2 = g * c.a1;
        c.a3 = g * c.a2;
        return c;
    };
    // k = 1/Q: 2 (very damped) down to 0.02 (Q = 50) at full resonance. In the
    // 24 dB modes the second stage keeps Q <= 1 so the peak does not square.
    const float k = 2.0f - 1.98f * std::clamp(resonance, 0.0f, 1.0f);
    c1 = make(k);
    c2 = make(std::max(k, 1.0f));
}

float SvfFilter::process(float x, FilterType type) noexcept
{
    switch (type)
    {
    case FilterType::Lp12: return tick(s[0], c1, x).low;
    case FilterType::Hp12: return tick(s[0], c1, x).high;
    case FilterType::Bp12: return tick(s[0], c1, x).band * c1.k; // unity gain at the peak
    case FilterType::Notch12: { const auto o = tick(s[0], c1, x); return o.low + o.high; }
    case FilterType::Lp24: return tick(s[1], c2, tick(s[0], c1, x).low).low;
    case FilterType::Hp24: return tick(s[1], c2, tick(s[0], c1, x).high).high;
    case FilterType::Bp24: return tick(s[1], c2, tick(s[0], c1, x).band * c1.k).band * c2.k;
    case FilterType::Notch24:
    {
        const auto a = tick(s[0], c1, x);
        const auto b = tick(s[1], c2, a.low + a.high);
        return b.low + b.high;
    }
    default: return x;
    }
}

// ---------------------------------------------------------------------------
void LadderFilter::setCoefficients(float cutoffHz, float resonance, double sampleRate) noexcept
{
    const float g = prewarp(cutoffHz, sampleRate);
    G = g / (1.0f + g);
    const float r = std::clamp(resonance, 0.0f, 1.0f);
    k = 4.0f * r;                 // 4 = self-oscillation threshold
    comp = 1.0f + 0.5f * k;       // partial pass-band compensation (output gain)
}

float LadderFilter::process(float x, bool twoPole) noexcept
{
    // Linear zero-delay solution of the feedback loop: y4 = G^4 u + S, u = x - k y4,
    // then the feedback-summed input goes through a saturator with 6 dB of headroom.
    const float G2 = G * G;
    const float G4 = G2 * G2;
    const float one = 1.0f - G; // = 1/(1+g)
    const float S = (G2 * G * s[0] + G2 * s[1] + G * s[2] + s[3]) * one;
    const float y4est = (G4 * x + S) / (1.0f + k * G4);
    float u = 2.0f * fastTanh(0.5f * (x - k * y4est));

    float y = 0.0f;
    float y2 = 0.0f;
    for (size_t i = 0; i < 4; ++i)
    {
        const float v = (u - s[i]) * G;
        y = v + s[i];
        s[i] = sanitize(y + v);
        u = y;
        if (i == 1)
            y2 = y;
    }
    return (twoPole ? y2 : y) * comp;
}

// ---------------------------------------------------------------------------
void VoiceFilter::prepare(double sr) noexcept
{
    sampleRate = sr;
    reset();
}

void VoiceFilter::reset() noexcept
{
    for (auto& f : svf)
        f.reset();
    for (auto& f : ladder)
        f.reset();
}

void VoiceFilter::process(const Settings& s, float* l, float* r, int n) noexcept
{
    const bool isLadder = s.type == FilterType::Ladder12 || s.type == FilterType::Ladder24;
    if (isLadder)
        for (auto& f : ladder)
            f.setCoefficients(s.cutoffHz, s.resonance, sampleRate);
    else
        for (auto& f : svf)
            f.setCoefficients(s.cutoffHz, s.resonance, sampleRate);

    const float driveGain = dbToGain(24.0f * std::clamp(s.drive, 0.0f, 1.0f));
    const bool driven = s.drive > 1.0e-4f;
    const float makeup = driven ? 1.0f / fastTanh(driveGain) : 1.0f;
    const float wet = std::clamp(s.mix, 0.0f, 1.0f);
    const float dry = 1.0f - wet;
    const bool twoPole = s.type == FilterType::Ladder12;

    float* ch[2] = { l, r };
    for (size_t c = 0; c < 2; ++c)
    {
        float* x = ch[c];
        for (int i = 0; i < n; ++i)
        {
            const float in = x[i];
            const float d = driven ? fastTanh(in * driveGain) * makeup : in;
            const float y = isLadder ? ladder[c].process(d, twoPole) : svf[c].process(d, s.type);
            x[i] = in * dry + y * wet;
        }
    }
}
} // namespace nami::dsp
