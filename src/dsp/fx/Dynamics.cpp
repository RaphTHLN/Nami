#include "dsp/fx/Dynamics.h"

namespace nami::dsp::fx
{
namespace
{
inline float toDb(float x) noexcept { return 20.0f * std::log10(std::max(x, 1.0e-6f)); }
inline float timeCoef(float ms, double sr) noexcept
{
    return 1.0f - std::exp(-1.0f / (std::max(ms, 0.01f) * 0.001f * static_cast<float>(sr)));
}
constexpr float kOttUpRatio = 3.0f;
constexpr float kOttDownRatio = 20.0f;
constexpr float kOttMaxBoostDb = 24.0f;
} // namespace

float compressorGainDb(float x, float t, float ratio, float knee) noexcept
{
    const float over = x - t;
    const float slope = 1.0f / std::max(ratio, 1.0f) - 1.0f; // <= 0
    if (2.0f * over < -knee)
        return 0.0f;
    if (2.0f * std::abs(over) <= knee)
    {
        const float k = over + 0.5f * knee;
        return slope * k * k / (2.0f * knee);
    }
    return slope * over;
}

void Compressor::prepare(double sr)
{
    sampleRate = sr;
    const juce::dsp::ProcessSpec spec { sr, static_cast<juce::uint32>(kMaxChunk), 2 };
    for (auto* f : { &lp1, &hp1, &lp2, &hp2, &ap2 })
        f->prepare(spec);
    lp1.setType(juce::dsp::LinkwitzRileyFilterType::lowpass);
    hp1.setType(juce::dsp::LinkwitzRileyFilterType::highpass);
    lp2.setType(juce::dsp::LinkwitzRileyFilterType::lowpass);
    hp2.setType(juce::dsp::LinkwitzRileyFilterType::highpass);
    ap2.setType(juce::dsp::LinkwitzRileyFilterType::allpass);
    lp1.setCutoffFrequency(88.3f);
    hp1.setCutoffFrequency(88.3f);
    for (auto* f : { &lp2, &hp2, &ap2 })
        f->setCutoffFrequency(2500.0f);
    reset();
}

void Compressor::reset() noexcept
{
    for (auto* f : { &lp1, &hp1, &lp2, &hp2, &ap2 })
        f->reset();
    single = {};
    bands = {};
    lastGrDb = 0.0f;
    mixRamp.reset(-1.0e9f);
}

float Compressor::processSingle(float l, float r, float thresh, float ratio, float atk, float rel) noexcept
{
    const float level = std::max(std::abs(l), std::abs(r));
    const float target = compressorGainDb(toDb(level), thresh, ratio, 6.0f);
    single.gainDb += (target - single.gainDb) * (target < single.gainDb ? atk : rel);
    single.gainDb = sanitize(single.gainDb);
    return single.gainDb;
}

void Compressor::process(float* l, float* r, int n, const ParamValues& p, const FxContext&) noexcept
{
    const bool ott = p.asInt(P::CompMode) == 1;
    const float thresh = p[P::CompThreshold];
    const float ratio = p[P::CompRatio];
    const float atk = timeCoef(p[P::CompAttack], sampleRate);
    const float rel = timeCoef(p[P::CompRelease], sampleRate);
    const float makeup = dbToGain(p[P::CompMakeup]);
    const float depth = std::clamp(p[P::CompDepth], 0.0f, 1.0f);
    std::copy(l, l + n, dryL.begin());
    std::copy(r, r + n, dryR.begin());
    mixRamp.fill(p[P::CompMix], mix.data(), n);

    if (!ott)
    {
        for (int i = 0; i < n; ++i)
        {
            const float g = dbToGain(processSingle(l[i], r[i], thresh, ratio, atk, rel)) * makeup;
            l[i] *= g;
            r[i] *= g;
        }
        lastGrDb = single.gainDb;
    }
    else
    {
        // OTT-style: downward above `thresh`, upward below `thresh - 24 dB`.
        const float upThresh = thresh - 24.0f;
        const float detAtk = timeCoef(3.0f, sampleRate), detRel = timeCoef(80.0f, sampleRate);
        float* io[2] = { l, r };
        for (int i = 0; i < n; ++i)
        {
            std::array<std::array<float, 2>, 3> split {};
            for (int c = 0; c < 2; ++c)
            {
                const float x = io[c][i];
                const float lo = ap2.processSample(c, lp1.processSample(c, x)); // phase-matched low band
                const float rest = hp1.processSample(c, x);
                split[0][static_cast<size_t>(c)] = lo;
                split[1][static_cast<size_t>(c)] = lp2.processSample(c, rest);
                split[2][static_cast<size_t>(c)] = hp2.processSample(c, rest);
            }
            float outL = 0.0f, outR = 0.0f;
            for (size_t b = 0; b < 3; ++b)
            {
                auto& band = bands[b];
                const float peak = std::max(std::abs(split[b][0]), std::abs(split[b][1]));
                band.env += (peak - band.env) * (peak > band.env ? detAtk : detRel);
                band.env = sanitize(band.env);
                const float db = toDb(band.env);
                float target = compressorGainDb(db, thresh, kOttDownRatio, 6.0f);
                if (db < upThresh && db > -90.0f) // upward, gated near silence
                    target += std::min((upThresh - db) * (1.0f - 1.0f / kOttUpRatio), kOttMaxBoostDb);
                target *= depth;
                band.gainDb += (target - band.gainDb) * (target < band.gainDb ? atk : rel);
                const float g = dbToGain(band.gainDb);
                outL += split[b][0] * g;
                outR += split[b][1] * g;
            }
            l[i] = outL * makeup;
            r[i] = outR * makeup;
        }
        lastGrDb = bands[1].gainDb;
    }
    mixDryWet(dryL.data(), l, mix.data(), n);
    mixDryWet(dryR.data(), r, mix.data(), n);
}

// ---------------------------------------------------------------------------
void Equalizer::prepare(double sr)
{
    sampleRate = sr;
    reset();
}

void Equalizer::reset() noexcept
{
    for (auto* set : { &low, &mid, &high })
        for (auto& b : *set)
            b.reset();
    lastSettings.fill(-1.0e9f);
    mixRamp.reset(-1.0e9f);
}

void Equalizer::process(float* l, float* r, int n, const ParamValues& p, const FxContext&) noexcept
{
    const std::array<float, 6> s { p[P::EqLowGain], p[P::EqLowFreq], p[P::EqMidGain],
                                   p[P::EqMidFreq] * 1000.0f + p[P::EqMidQ], p[P::EqHighGain], p[P::EqHighFreq] };
    if (s != lastSettings)
    {
        for (auto& b : low)
            b.setLowShelf(p[P::EqLowFreq], p[P::EqLowGain], sampleRate);
        for (auto& b : mid)
            b.setPeak(p[P::EqMidFreq], p[P::EqMidQ], p[P::EqMidGain], sampleRate);
        for (auto& b : high)
            b.setHighShelf(p[P::EqHighFreq], p[P::EqHighGain], sampleRate);
        lastSettings = s;
    }
    std::copy(l, l + n, dryL.begin());
    std::copy(r, r + n, dryR.begin());
    mixRamp.fill(p[P::EqMix], mix.data(), n);
    float* io[2] = { l, r };
    for (size_t c = 0; c < 2; ++c)
        for (int i = 0; i < n; ++i)
            io[c][i] = high[c].process(mid[c].process(low[c].process(io[c][i])));
    mixDryWet(dryL.data(), l, mix.data(), n);
    mixDryWet(dryR.data(), r, mix.data(), n);
}

// ---------------------------------------------------------------------------
void FilterFx::prepare(double sr)
{
    filter.prepare(sr);
}

void FilterFx::reset() noexcept
{
    filter.reset();
}

void FilterFx::process(float* l, float* r, int n, const ParamValues& p, const FxContext&) noexcept
{
    VoiceFilter::Settings s;
    s.type = static_cast<FilterType>(std::clamp(p.asInt(P::FfxType), 0, static_cast<int>(FilterType::Count) - 1));
    s.cutoffHz = p[P::FfxCutoff];
    s.resonance = p[P::FfxResonance];
    s.drive = p[P::FfxDrive];
    s.mix = p[P::FfxMix];
    for (int pos = 0; pos < n; pos += kControlRate)
        filter.process(s, l + pos, r + pos, std::min(kControlRate, n - pos));
}
} // namespace nami::dsp::fx
