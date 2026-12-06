#include "dsp/Envelope.h"

#include <algorithm>
#include <cmath>

namespace nami::dsp
{
void Envelope::prepare(double sr) noexcept
{
    sampleRate = sr;
    // ~5 ms one-pole glide toward a changing sustain level (avoids zipper noise).
    sustainCoef = 1.0f - std::exp(-1.0f / (0.005f * static_cast<float>(sr)));
    reset();
}

void Envelope::reset() noexcept
{
    stage = Stage::Idle;
    killing = false;
    level = 0.0f;
}

void Envelope::setParams(const Params& p) noexcept
{
    params = p;
    params.sustain = std::clamp(params.sustain, 0.0f, 1.0f);
    if (killing)
        return;

    switch (stage)
    {
    case Stage::Attack:
        if (segTimeMs != params.attackMs || segCurve != params.attackCurve)
        {
            segTimeMs = params.attackMs;
            segCurve = params.attackCurve;
            updateSegmentRate();
        }
        break;
    case Stage::Decay:
        to = params.sustain;
        if (segTimeMs != params.decayMs || segCurve != params.decayCurve)
        {
            segTimeMs = params.decayMs;
            segCurve = params.decayCurve;
            updateSegmentRate();
        }
        break;
    case Stage::Release:
        if (segTimeMs != params.releaseMs || segCurve != params.releaseCurve)
        {
            segTimeMs = params.releaseMs;
            segCurve = params.releaseCurve;
            updateSegmentRate();
        }
        break;
    default:
        break;
    }
}

void Envelope::noteOn() noexcept
{
    killing = false;
    startSegment(Stage::Attack, level, 1.0f, params.attackMs, params.attackCurve);
}

void Envelope::noteOff() noexcept
{
    if (stage != Stage::Idle && stage != Stage::Release)
        startSegment(Stage::Release, level, 0.0f, params.releaseMs, params.releaseCurve);
}

void Envelope::kill() noexcept
{
    if (stage == Stage::Idle)
        return;
    killing = true;
    startSegment(Stage::Release, level, 0.0f, kKillMs, 0.0f);
}

void Envelope::startSegment(Stage s, float f, float t, float timeMs, float curve) noexcept
{
    stage = s;
    from = f;
    to = t;
    progress = 0.0f;
    segTimeMs = timeMs;
    segCurve = curve;
    updateSegmentRate();
}

void Envelope::updateSegmentRate() noexcept
{
    const float samples = std::max(1.0f, segTimeMs * 0.001f * static_cast<float>(sampleRate));
    delta = 1.0f / samples;
    a = kCurveScale * std::clamp(segCurve, -1.0f, 1.0f);
    if (std::abs(a) > 1.0e-3f)
    {
        expA = std::exp(a);
        expAP = std::exp(a * progress);
        ratio = std::exp(a * delta);
    }
}

void Envelope::advanceStage() noexcept
{
    switch (stage)
    {
    case Stage::Attack:
        level = 1.0f;
        startSegment(Stage::Decay, 1.0f, params.sustain, params.decayMs, params.decayCurve);
        break;
    case Stage::Decay:
        level = params.sustain;
        stage = Stage::Sustain;
        break;
    case Stage::Release:
        level = 0.0f;
        stage = Stage::Idle;
        killing = false;
        break;
    default:
        break;
    }
}

float Envelope::next() noexcept
{
    switch (stage)
    {
    case Stage::Idle:
        return 0.0f;
    case Stage::Sustain:
        level += (params.sustain - level) * sustainCoef;
        return level;
    default:
        break;
    }

    progress += delta;
    if (progress >= 1.0f)
    {
        level = to;
        advanceStage();
        return level;
    }

    float shaped;
    if (std::abs(a) > 1.0e-3f)
    {
        expAP *= ratio;
        shaped = (expAP - 1.0f) / (expA - 1.0f);
    }
    else
    {
        shaped = progress;
    }
    level = from + (to - from) * shaped;
    return level;
}

void Envelope::process(float* out, int numSamples) noexcept
{
    if (stage == Stage::Idle)
    {
        std::fill(out, out + numSamples, 0.0f);
        return;
    }
    for (int i = 0; i < numSamples; ++i)
        out[i] = next();
}
} // namespace nami::dsp
