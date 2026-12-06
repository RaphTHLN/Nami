#include "dsp/Voice.h"

namespace nami::dsp
{
void Voice::prepare(double sr) noexcept
{
    sampleRate = sr;
    oscA.prepare(sr);
    ampEnv.prepare(sr);
    reset();
}

void Voice::reset() noexcept
{
    ampEnv.reset();
    killing = false;
    note = -1;
    keyDown = sustained = false;
}

Envelope::Params Voice::envParams(const ParamValues& p) const noexcept
{
    Envelope::Params e;
    e.attackMs = p[P::Env1Attack];
    e.decayMs = p[P::Env1Decay];
    e.sustain = p[P::Env1Sustain];
    e.releaseMs = p[P::Env1Release];
    e.attackCurve = p[P::Env1AttackCurve];
    e.decayCurve = p[P::Env1DecayCurve];
    e.releaseCurve = p[P::Env1ReleaseCurve];
    return e;
}

void Voice::noteOn(int n, float vel, int ch, uint64_t ord, Random& rng, const VoiceContext& ctx) noexcept
{
    const auto& p = *ctx.params;
    note = n;
    velocity = vel;
    channel = ch;
    order = ord;
    keyDown = true;
    sustained = false;
    killing = false;

    ampEnv.reset();
    ampEnv.setParams(envParams(p));
    ampEnv.noteOn();
    oscA.resetPhases(p[P::OscAPhase], p[P::OscAPhaseRand], rng);
}

void Voice::noteOff() noexcept
{
    keyDown = false;
    sustained = false;
    ampEnv.noteOff();
}

void Voice::kill() noexcept
{
    killing = true;
    keyDown = false;
    sustained = false;
    ampEnv.kill();
}

void Voice::render(const VoiceContext& ctx, float* outL, float* outR, int n) noexcept
{
    if (!ampEnv.isActive())
        return;

    const auto& p = *ctx.params;
    if (!killing)
        ampEnv.setParams(envParams(p));

    std::fill(bufL.begin(), bufL.begin() + n, 0.0f);
    std::fill(bufR.begin(), bufR.begin() + n, 0.0f);

    if (p.asBool(P::OscAOn) && ctx.tableA != nullptr)
    {
        oscA.setTable(ctx.tableA);
        const float pitch = static_cast<float>(note) + ctx.pitchBendSemis + 12.0f * p[P::OscAOctave]
                            + p[P::OscASemi] + p[P::OscACoarse] + 0.01f * p[P::OscAFine];
        WavetableOscillator::Settings s;
        s.increment = midiNoteToHz(pitch) / static_cast<float>(ctx.sampleRate);
        s.framePos = p[P::OscAWtPos];
        s.level = p[P::OscALevel];
        s.pan = p[P::OscAPan];
        oscA.render(s, bufL.data(), bufR.data(), nullptr, n);
    }

    ampEnv.process(env.data(), n);
    for (int i = 0; i < n; ++i)
    {
        outL[i] += bufL[static_cast<size_t>(i)] * env[static_cast<size_t>(i)];
        outR[i] += bufR[static_cast<size_t>(i)] * env[static_cast<size_t>(i)];
    }

    if (!ampEnv.isActive())
        reset();
}
} // namespace nami::dsp
