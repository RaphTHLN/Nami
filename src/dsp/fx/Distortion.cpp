#include "dsp/fx/Distortion.h"
#include "dsp/Filters.h"

namespace nami::dsp::fx
{
float Distortion::shape(DistModel model, float x) noexcept
{
    switch (model)
    {
    case DistModel::Tube: // asymmetric: even harmonics (the DC it creates is blocked afterwards)
        return fastTanh(x + 0.25f) - fastTanh(0.25f);
    case DistModel::SoftClip:
        return fastTanh(x);
    case DistModel::HardClip:
        return std::clamp(x, -1.0f, 1.0f);
    case DistModel::Diode: // soft on the positive side, harder knee on the negative side
        return x >= 0.0f ? 1.0f - std::exp(-x) : -0.6f * (1.0f - std::exp(1.6f * x));
    case DistModel::Fold: // sine wavefolder
        return std::sin(x * (kPi * 0.5f));
    default:
        return x;
    }
}

void Distortion::prepare(double sr)
{
    sampleRate = sr;
    oversampling = std::make_unique<juce::dsp::Oversampling<float>>(
        2, 2, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, false);
    oversampling->initProcessing(static_cast<size_t>(kMaxChunk));
    for (auto& d : dc)
        d.prepare(sr);
    reset();
}

void Distortion::reset() noexcept
{
    if (oversampling != nullptr)
        oversampling->reset();
    for (auto& t : tone)
        t.reset();
    for (auto& d : dc)
        d.reset();
    held = {};
    holdCounter = 0.0f;
    mixRamp.reset(-1.0e9f);
}

void Distortion::process(float* l, float* r, int n, const ParamValues& p, const FxContext&) noexcept
{
    const auto model = static_cast<DistModel>(std::clamp(p.asInt(P::DistModel), 0, static_cast<int>(DistModel::Count) - 1));
    const float drive = std::clamp(p[P::DistDrive], 0.0f, 1.0f);
    std::copy(l, l + n, dryL.begin());
    std::copy(r, r + n, dryR.begin());
    mixRamp.fill(p[P::DistMix], mix.data(), n);

    if (model == DistModel::Crush)
    {
        const float levels = std::exp2(16.0f - drive * 14.5f); // 16 bits -> 1.5 bits
        for (int i = 0; i < n; ++i)
        {
            l[i] = std::round(l[i] * levels) / levels;
            r[i] = std::round(r[i] * levels) / levels;
        }
    }
    else if (model == DistModel::Downsample)
    {
        const float factor = 1.0f + drive * drive * 63.0f; // hold up to 64 samples
        for (int i = 0; i < n; ++i)
        {
            holdCounter -= 1.0f;
            if (holdCounter <= 0.0f)
            {
                holdCounter += factor;
                held = { l[i], r[i] };
            }
            l[i] = held[0];
            r[i] = held[1];
        }
    }
    else
    {
        const float gain = dbToGain(36.0f * drive);
        const float makeup = 1.0f / std::sqrt(gain);
        float* chans[2] = { l, r };
        juce::dsp::AudioBlock<float> block(chans, 2, static_cast<size_t>(n));
        auto up = oversampling->processSamplesUp(block);
        for (size_t c = 0; c < up.getNumChannels(); ++c)
        {
            float* x = up.getChannelPointer(c);
            for (size_t i = 0; i < up.getNumSamples(); ++i)
                x[i] = shape(model, x[i] * gain) * makeup;
        }
        oversampling->processSamplesDown(block);
    }

    const float toneHz = p[P::DistTone];
    const bool useTone = toneHz < 19500.0f;
    for (size_t c = 0; c < 2; ++c)
    {
        tone[c].setCutoff(toneHz, sampleRate);
        float* x = c == 0 ? l : r;
        for (int i = 0; i < n; ++i)
        {
            float y = dc[c].process(x[i]);
            if (useTone)
                y = tone[c].lp(y);
            x[i] = y;
        }
    }
    mixDryWet(dryL.data(), l, mix.data(), n);
    mixDryWet(dryR.data(), r, mix.data(), n);
}
} // namespace nami::dsp::fx
