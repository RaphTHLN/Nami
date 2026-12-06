#include "dsp/Voice.h"

namespace nami::dsp
{
namespace
{
bool usesOtherOsc(WarpMode m) noexcept { return m == WarpMode::Fm || m == WarpMode::Rm; }

WarpMode warpOf(const ParamValues& p, P param) noexcept
{
    return static_cast<WarpMode>(std::clamp(p.asInt(param), 0, static_cast<int>(WarpMode::Count) - 1));
}

/** Detune knob (0..1) -> half-spread in semitones; quadratic for fine control near 0. */
float detuneToSemis(float d) noexcept { return d * d; }

LfoMode lfoModeOf(const ParamValues& p, int i) noexcept
{
    return static_cast<LfoMode>(std::clamp(p.asInt(lfoParam(i, LfoField::Mode)), 0, 2));
}
} // namespace

Envelope::Params envelopeParams(const ParamValues& p, int e) noexcept
{
    Envelope::Params r;
    r.attackMs = p[envParam(e, EnvField::Attack)];
    r.decayMs = p[envParam(e, EnvField::Decay)];
    r.sustain = p[envParam(e, EnvField::Sustain)];
    r.releaseMs = p[envParam(e, EnvField::Release)];
    r.attackCurve = p[envParam(e, EnvField::AttackCurve)];
    r.decayCurve = p[envParam(e, EnvField::DecayCurve)];
    r.releaseCurve = p[envParam(e, EnvField::ReleaseCurve)];
    return r;
}

void Voice::prepare(double sr) noexcept
{
    sampleRate = sr;
    for (auto& o : osc)
        o.prepare(sr);
    sub.prepare(sr);
    noise.prepare(sr);
    filter.prepare(sr);
    for (auto& e : envs)
        e.prepare(sr);
    local.setDefaults();
    reset();
}

void Voice::reset() noexcept
{
    for (auto& e : envs)
        e.reset();
    filter.reset();
    killing = false;
    note = -1;
    keyDown = sustained = false;
}

void Voice::startGlide(float fromPitch, float toPitch, float ms) noexcept
{
    glideTo = toPitch;
    if (fromPitch < 0.0f || ms <= 0.0f)
    {
        currentPitch = glideFrom = toPitch;
        glideProgress = 1.0f;
        return;
    }
    glideFrom = fromPitch;
    currentPitch = fromPitch;
    glideProgress = 0.0f;
    glideRate = 1.0f / (ms * 0.001f * static_cast<float>(sampleRate)); // constant-time glide
}

void Voice::updateGlide(int n) noexcept
{
    if (glideProgress >= 1.0f)
        return;
    glideProgress = std::min(1.0f, glideProgress + glideRate * static_cast<float>(n));
    currentPitch = glideFrom + (glideTo - glideFrom) * glideProgress;
}

float Voice::lfoHz(int i, const VoiceContext& ctx) const noexcept
{
    const P rate = lfoParam(i, LfoField::Rate);
    const float baseRate = (*ctx.params)[rate];
    const float modRate = local[rate];
    const bool sync = local.asBool(lfoParam(i, LfoField::Sync));
    const float hz = lfoFrequency(sync, local.asInt(lfoParam(i, LfoField::SyncDiv)), modRate, ctx.bpm);
    // In sync mode, rate modulation scales the tempo-derived frequency.
    return sync && baseRate > 0.0f ? hz * (modRate / baseRate) : hz;
}

void Voice::updateModulation(const VoiceContext& ctx) noexcept
{
    const auto& base = *ctx.params;
    for (int k = 0; k < kNumEnvelopes; ++k)
        sources[static_cast<size_t>(ModSource::Env1) + static_cast<size_t>(k)] = envs[static_cast<size_t>(k)].getLevel();
    for (int k = 0; k < kNumLfos; ++k)
    {
        const bool free = lfoModeOf(base, k) == LfoMode::Free;
        const float phase = free ? ctx.freeLfoPhase[k] : lfos[static_cast<size_t>(k)].getPhase();
        const LfoTable* t = ctx.lfoTables[k];
        sources[static_cast<size_t>(ModSource::Lfo1) + static_cast<size_t>(k)] = t != nullptr ? t->lookup(phase) : 0.0f;
    }
    const int ch = std::clamp(channel, 0, 16);
    sources[static_cast<size_t>(ModSource::Velocity)] = velocity;
    sources[static_cast<size_t>(ModSource::Note)] = static_cast<float>(std::clamp(note, 0, 127)) / 127.0f;
    sources[static_cast<size_t>(ModSource::Aftertouch)] =
        std::max(ctx.channelPressure != nullptr ? ctx.channelPressure[ch] : 0.0f,
                 ctx.polyPressure != nullptr ? ctx.polyPressure[std::clamp(note, 0, 127)] : 0.0f);
    sources[static_cast<size_t>(ModSource::ModWheel)] = ctx.modWheel;
    sources[static_cast<size_t>(ModSource::PitchBend)] = ctx.pitchBend;
    for (int m = 0; m < kNumMacros; ++m)
        sources[static_cast<size_t>(ModSource::Macro1) + static_cast<size_t>(m)] = base[macroParam(m)];
    sources[static_cast<size_t>(ModSource::Random)] = randomValue;
    sources[static_cast<size_t>(ModSource::Slide)] = ctx.channelSlide != nullptr ? ctx.channelSlide[ch] : 0.0f;

    if (ctx.matrix != nullptr)
        ctx.matrix->apply(sources, base, local, &modNorms);
    else
        local = base;
}

void Voice::noteOn(const NoteStart& s, Random& rng, const VoiceContext& ctx) noexcept
{
    note = s.note;
    velocity = s.velocity;
    channel = s.channel;
    order = s.order;
    keyDown = true;
    sustained = false;
    killing = false;
    randomValue = rng.nextFloat();

    for (auto& e : envs)
        e.reset();
    for (int k = 0; k < kNumLfos; ++k)
        lfos[static_cast<size_t>(k)].noteOn((*ctx.params)[lfoParam(k, LfoField::Phase)]);

    // Note-on modulation (e.g. velocity -> attack) must be in place before the envelopes start.
    updateModulation(ctx);
    const auto& p = local;
    for (int k = 0; k < kNumEnvelopes; ++k)
    {
        envs[static_cast<size_t>(k)].setParams(envelopeParams(p, k));
        envs[static_cast<size_t>(k)].noteOn();
    }

    filter.reset();
    filterWasOn = p.asBool(P::FilterOn);
    for (int i = 0; i < 2; ++i)
        osc[static_cast<size_t>(i)].resetPhases(p[kOscParams[i].phase], p[kOscParams[i].phaseRand], rng);
    sub.resetPhases(0.0f, 0.0f, rng);
    noise.reset(rng.nextU32());
    lastNoiseLevel = -1.0f;
    prevMonoA.fill(0.0f);
    startGlide(s.glideFromPitch, static_cast<float>(s.note), s.glideMs);
}

void Voice::changeNote(const NoteStart& s, bool retriggerEnvelope) noexcept
{
    note = s.note;
    velocity = s.velocity;
    channel = s.channel;
    order = s.order;
    keyDown = true;
    sustained = false;
    startGlide(s.glideFromPitch >= 0.0f ? currentPitch : -1.0f, static_cast<float>(s.note), s.glideMs);
    if (retriggerEnvelope || envs[0].isReleasing())
        for (auto& e : envs)
            e.noteOn();
}

void Voice::noteOff() noexcept
{
    keyDown = false;
    sustained = false;
    for (auto& e : envs)
        e.noteOff();
}

void Voice::kill() noexcept
{
    killing = true;
    keyDown = false;
    sustained = false;
    envs[0].kill();
}

void Voice::render(const VoiceContext& ctx, float* outL, float* outR, int n) noexcept
{
    if (!envs[0].isActive())
        return;

    updateModulation(ctx);
    const auto& p = local;
    for (int k = killing ? 1 : 0; k < kNumEnvelopes; ++k)
        envs[static_cast<size_t>(k)].setParams(envelopeParams(p, k));

    const auto zero = [n](Buf& b) { std::fill(b.begin(), b.begin() + n, 0.0f); };
    zero(filtL);
    zero(filtR);
    zero(dirL);
    zero(dirR);

    updateGlide(n);
    const float channelBend = ctx.channelBend != nullptr ? ctx.channelBend[std::clamp(channel, 0, 16)] : 0.0f;
    const float basePitch = currentPitch + ctx.pitchBendSemis + channelBend;
    const float invSr = 1.0f / static_cast<float>(ctx.sampleRate);

    // ---- wavetable oscillators -------------------------------------------------
    WavetableOscillator::Settings st[2];
    bool audible[2], needed[2];
    for (int i = 0; i < 2; ++i)
    {
        const auto& ids = kOscParams[i];
        auto& s = st[i];
        const float pitch = basePitch + 12.0f * p[ids.octave] + p[ids.semi] + p[ids.coarse] + 0.01f * p[ids.fine];
        s.increment = midiNoteToHz(pitch) * invSr;
        s.framePos = p[ids.wtPos];
        s.level = p[ids.level];
        s.pan = p[ids.pan];
        s.unison = p.asInt(ids.unison);
        s.detuneSemis = detuneToSemis(p[ids.detune]);
        s.blend = p[ids.blend];
        s.stereoSpread = p[ids.spread];
        s.warp = warpOf(p, ids.warpMode);
        s.warpAmount = p[ids.warpAmount];
        audible[i] = p.asBool(ids.on) && ctx.tables[i] != nullptr;
    }
    const bool aNeedsB = audible[0] && usesOtherOsc(st[0].warp);
    const bool bNeedsA = audible[1] && usesOtherOsc(st[1].warp);
    needed[0] = audible[0] || bNeedsA;
    needed[1] = audible[1] || aNeedsB;

    auto renderOsc = [&](int i, const float* modSource) {
        if (!needed[i] || ctx.tables[i] == nullptr)
            return;
        auto& s = st[i];
        auto& o = osc[static_cast<size_t>(i)];
        o.setTable(ctx.tables[i]);
        s.modSource = modSource;
        if (!audible[i])
            s.level = 0.0f; // rendered only as a modulation source
        auto& m = mono[static_cast<size_t>(i)];
        std::fill(m.begin(), m.begin() + n, 0.0f);
        const bool toFilter = p.asBool(kOscParams[i].toFilter);
        o.render(s, toFilter ? filtL.data() : dirL.data(), toFilter ? filtR.data() : dirR.data(), m.data(), n);
    };

    if (aNeedsB && bNeedsA)
    {
        // Circular FM/RM: B hears A one control block late.
        renderOsc(1, prevMonoA.data());
        renderOsc(0, mono[1].data());
    }
    else if (aNeedsB)
    {
        renderOsc(1, nullptr);
        renderOsc(0, mono[1].data());
    }
    else
    {
        renderOsc(0, nullptr);
        renderOsc(1, mono[0].data());
    }
    if (needed[0])
        std::copy(mono[0].begin(), mono[0].begin() + n, prevMonoA.begin());

    // ---- sub oscillator --------------------------------------------------------
    if (p.asBool(P::SubOn) && ctx.subTable != nullptr)
    {
        WavetableOscillator::Settings s;
        const float octaves = 1.0f + static_cast<float>(std::clamp(p.asInt(P::SubOctave), 0, 1));
        s.increment = midiNoteToHz(basePitch - 12.0f * octaves) * invSr;
        s.framePos = static_cast<float>(std::clamp(p.asInt(P::SubShape), 0, 3)) / 3.0f;
        s.level = p[P::SubLevel];
        s.pan = p[P::SubPan];
        sub.setTable(ctx.subTable);
        const bool toFilter = p.asBool(P::SubToFilter);
        sub.render(s, toFilter ? filtL.data() : dirL.data(), toFilter ? filtR.data() : dirR.data(), nullptr, n);
    }

    // ---- noise -----------------------------------------------------------------
    if (p.asBool(P::NoiseOn))
    {
        const auto type = static_cast<NoiseType>(std::clamp(p.asInt(P::NoiseType), 0, static_cast<int>(NoiseType::Count) - 1));
        noise.render(type, noiseBuf.data(), n);
        float gl, gr;
        panGains(p[P::NoisePan], gl, gr);
        const float level = p[P::NoiseLevel];
        const float start = lastNoiseLevel < 0.0f ? level : lastNoiseLevel;
        lastNoiseLevel = level;
        const bool toFilter = p.asBool(P::NoiseToFilter);
        float* l = toFilter ? filtL.data() : dirL.data();
        float* r = toFilter ? filtR.data() : dirR.data();
        for (int i = 0; i < n; ++i)
        {
            const float g = (start + (level - start) * static_cast<float>(i + 1) / static_cast<float>(n));
            const float v = noiseBuf[static_cast<size_t>(i)] * g;
            l[i] += v * gl;
            r[i] += v * gr;
        }
    }

    // ---- filter ----------------------------------------------------------------
    const bool filterOn = p.asBool(P::FilterOn);
    if (filterOn)
    {
        if (!filterWasOn)
            filter.reset();
        VoiceFilter::Settings fs;
        fs.type = static_cast<FilterType>(std::clamp(p.asInt(P::FilterType), 0, static_cast<int>(FilterType::Count) - 1));
        const float keyTrack = p[P::FilterKeyTrack] * (basePitch - 60.0f) / 12.0f;
        fs.cutoffHz = p[P::FilterCutoff] * std::exp2(keyTrack);
        fs.resonance = p[P::FilterResonance];
        fs.drive = p[P::FilterDrive];
        fs.mix = p[P::FilterMix];
        filter.process(fs, filtL.data(), filtR.data(), n);
    }
    filterWasOn = filterOn;

    // ---- amplitude envelope & output --------------------------------------------
    envs[0].process(env.data(), n);
    for (int i = 0; i < n; ++i)
    {
        const auto ui = static_cast<size_t>(i);
        outL[i] += (filtL[ui] + dirL[ui]) * env[ui];
        outR[i] += (filtR[ui] + dirR[ui]) * env[ui];
    }

    // ---- advance modulators (control rate) ---------------------------------------
    for (size_t k = 1; k < envs.size(); ++k)
        for (int i = 0; i < n; ++i)
            envs[k].next();
    for (int k = 0; k < kNumLfos; ++k)
    {
        const auto mode = lfoModeOf(p, k);
        if (mode != LfoMode::Free)
            lfos[static_cast<size_t>(k)].advance(lfoHz(k, ctx), n, ctx.sampleRate, mode);
    }

    if (!envs[0].isActive())
        reset();
}
} // namespace nami::dsp
