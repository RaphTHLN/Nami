#include "dsp/SynthEngine.h"

namespace nami::dsp
{
namespace
{
constexpr float kSmoothingSeconds = 0.015f;
}

void SynthEngine::prepare(double sr, int /*maxBlockSize*/)
{
    sampleRate = sr;
    for (auto& v : voices)
        v.prepare(sr);
    smoothedInitialised = false;
    reset();
}

void SynthEngine::reset() noexcept
{
    for (auto& v : voices)
        v.reset();
    pitchBend = 0.0f;
    modWheel = 0.0f;
    sustainDown = false;
    stackSize = 0;
    lastNotePitch = -1.0f;
    channelPressure.fill(0.0f);
    channelSlide.fill(0.0f);
    channelBend.fill(0.0f);
    polyPressure.fill(0.0f);
    freeLfoPhase.fill(0.0f);
    for (auto& d : liveDest)
        d.store(-1.0f, std::memory_order_relaxed);
}

const Voice* SynthEngine::getNewestVoice() const noexcept
{
    const Voice* newest = nullptr;
    for (const auto& v : voices)
        if (v.isActive() && !v.isKilling() && (newest == nullptr || v.order > newest->order))
            newest = &v;
    return newest;
}

void SynthEngine::advanceFreeLfos(int n) noexcept
{
    const double sr = sampleRate;
    for (int k = 0; k < kNumLfos; ++k)
    {
        const bool sync = smoothed.asBool(lfoParam(k, LfoField::Sync));
        const int div = smoothed.asInt(lfoParam(k, LfoField::SyncDiv));
        if (sync && transport.playing)
        {
            // Lock free-running synced LFOs to the host's musical position.
            const double ppq = transport.ppqAtBlockStart + static_cast<double>(blockSamplePos) * transport.bpm / (60.0 * sr);
            const double beats = kSyncDivisionBeats[std::clamp(div, 0, kNumSyncDivisions - 1)];
            const double ph = ppq / beats + smoothed[lfoParam(k, LfoField::Phase)];
            freeLfoPhase[static_cast<size_t>(k)] = static_cast<float>(ph - std::floor(ph));
        }
        else
        {
            const float hz = lfoFrequency(sync, div, smoothed[lfoParam(k, LfoField::Rate)], transport.bpm);
            float& ph = freeLfoPhase[static_cast<size_t>(k)];
            ph += hz * static_cast<float>(n) / static_cast<float>(sr);
            ph -= std::floor(ph);
        }
    }
}

void SynthEngine::publishLiveValues() noexcept
{
    const Voice* v = getNewestVoice();
    for (int d = 0; d < kNumModDestinations; ++d)
    {
        const float value = (v != nullptr && matrix.touches(d)) ? v->getModulatedNorms()[static_cast<size_t>(d)] : -1.0f;
        liveDest[static_cast<size_t>(d)].store(value, std::memory_order_relaxed);
    }
    for (int s = 0; s < kNumModSources; ++s)
    {
        float value = 0.0f;
        if (v != nullptr)
            value = v->getSourceValues()[static_cast<size_t>(s)];
        else if (s == static_cast<int>(ModSource::ModWheel))
            value = modWheel;
        else if (s == static_cast<int>(ModSource::PitchBend))
            value = pitchBend;
        else if (s >= static_cast<int>(ModSource::Macro1) && s <= static_cast<int>(ModSource::Macro4))
            value = smoothed[macroParam(s - static_cast<int>(ModSource::Macro1))];
        else if (s >= static_cast<int>(ModSource::Lfo1) && s <= static_cast<int>(ModSource::Lfo4))
        {
            const int k = s - static_cast<int>(ModSource::Lfo1);
            const bool free = smoothed.asInt(lfoParam(k, LfoField::Mode)) == static_cast<int>(LfoMode::Free);
            const auto* t = lfoTables[static_cast<size_t>(k)];
            if (free && t != nullptr)
                value = t->lookup(freeLfoPhase[static_cast<size_t>(k)]);
        }
        fxSources[static_cast<size_t>(s)] = value;
        liveSource[static_cast<size_t>(s)].store(value, std::memory_order_relaxed);
    }
    for (int k = 0; k < kNumLfos; ++k)
    {
        const bool free = smoothed.asInt(lfoParam(k, LfoField::Mode)) == static_cast<int>(LfoMode::Free);
        // Free LFOs always run; Trig / Env LFOs only exist inside a voice (-1 = idle).
        liveLfoPhase[static_cast<size_t>(k)].store(free ? freeLfoPhase[static_cast<size_t>(k)] : (v != nullptr ? v->getLfoPhase(k) : -1.0f),
                                                   std::memory_order_relaxed);
    }
}

void SynthEngine::setTable(int oscIndex, const Wavetable* table) noexcept
{
    tables[std::clamp(oscIndex, 0, 1)] = table;
}

int SynthEngine::getNumActiveVoices() const noexcept
{
    int n = 0;
    for (const auto& v : voices)
        n += v.isActive() ? 1 : 0;
    return n;
}

int SynthEngine::getNumSoundingNotes() const noexcept
{
    int n = 0;
    for (const auto& v : voices)
        n += (v.isActive() && !v.isKilling()) ? 1 : 0;
    return n;
}

float SynthEngine::getNewestVoicePitch() const noexcept
{
    const Voice* newest = nullptr;
    for (const auto& v : voices)
        if (v.isActive() && !v.isKilling() && (newest == nullptr || v.order > newest->order))
            newest = &v;
    return newest != nullptr ? newest->getCurrentPitch() : -1.0f;
}

VoiceContext SynthEngine::makeContext() const noexcept
{
    VoiceContext ctx;
    ctx.params = &smoothed;
    ctx.matrix = &matrix;
    ctx.tables[0] = tables[0];
    ctx.tables[1] = tables[1];
    ctx.subTable = subTable;
    for (int k = 0; k < kNumLfos; ++k)
    {
        ctx.lfoTables[k] = lfoTables[static_cast<size_t>(k)];
        ctx.freeLfoPhase[k] = freeLfoPhase[static_cast<size_t>(k)];
    }
    ctx.sampleRate = sampleRate;
    ctx.pitchBend = pitchBend;
    ctx.pitchBendSemis = pitchBend * smoothed[P::PitchBendRange];
    ctx.modWheel = modWheel;
    ctx.channelPressure = channelPressure.data();
    ctx.polyPressure = polyPressure.data();
    ctx.channelBend = channelBend.data();
    ctx.channelSlide = channelSlide.data();
    ctx.bpm = transport.bpm;
    return ctx;
}

VoiceMode SynthEngine::voiceMode() const noexcept
{
    return static_cast<VoiceMode>(std::clamp(target.asInt(P::VoiceMode), 0, 2));
}

float SynthEngine::glideTimeFor(bool overlapping) const noexcept
{
    const float t = target[P::GlideTime];
    if (t <= 0.0f)
        return 0.0f;
    if (static_cast<GlideMode>(target.asInt(P::GlideMode)) == GlideMode::LegatoOnly && !overlapping)
        return 0.0f;
    return t;
}

void SynthEngine::process(float* outL, float* outR, int numSamples, const juce::MidiBuffer& midi,
                          const ParamValues& targets, int midiSampleOffset) noexcept
{
    std::fill(outL, outL + numSamples, 0.0f);
    std::fill(outR, outR + numSamples, 0.0f);

    target = targets;
    if (!smoothedInitialised)
    {
        smoothed = target;
        smoothedInitialised = true;
    }
    matrix.configure(target);
    blockSamplePos = 0;

    int pos = 0;
    for (auto it = midi.findNextSamplePosition(midiSampleOffset); it != midi.cend(); ++it)
    {
        const auto meta = *it;
        if (meta.samplePosition >= midiSampleOffset + numSamples)
            break;
        const int eventPos = std::clamp(meta.samplePosition - midiSampleOffset, 0, numSamples);
        if (eventPos > pos)
        {
            renderRange(outL + pos, outR + pos, eventPos - pos);
            pos = eventPos;
        }
        handleMidiBytes(meta.data, meta.numBytes);
    }
    if (pos < numSamples)
        renderRange(outL + pos, outR + pos, numSamples - pos);
    publishLiveValues();
}

void SynthEngine::smoothParameters() noexcept
{
    for (int i = 0; i < kNumParams; ++i)
    {
        auto& s = smoothed.v[static_cast<size_t>(i)];
        const float t = target.v[static_cast<size_t>(i)];
        if (paramSpec(i).kind != ParamKind::Float)
        {
            s = t;
            continue;
        }
        s += (t - s) * smoothCoef;
        if (std::abs(t - s) < 1.0e-6f * (1.0f + std::abs(t)))
            s = t;
    }
}

void SynthEngine::renderRange(float* outL, float* outR, int numSamples) noexcept
{
    for (int pos = 0; pos < numSamples;)
    {
        const int n = std::min(kControlRate, numSamples - pos);
        smoothCoef = 1.0f - std::exp(-static_cast<float>(n) / (kSmoothingSeconds * static_cast<float>(sampleRate)));
        smoothParameters();
        advanceFreeLfos(n);
        const auto ctx = makeContext();

        for (auto& v : voices)
            if (v.isActive())
                v.render(ctx, outL + pos, outR + pos, n);
        pos += n;
        blockSamplePos += n;
    }
}

Voice* SynthEngine::allocateVoice() noexcept
{
    for (auto& v : voices)
        if (!v.isActive())
            return &v;

    // Pool exhausted (only fading voices left): hard-reuse the quietest one.
    Voice* best = &voices[0];
    for (auto& v : voices)
        if (v.getLevel() < best->getLevel())
            best = &v;
    best->reset();
    return best;
}

void SynthEngine::stealUntilBelow(int polyphony) noexcept
{
    int sounding = getNumSoundingNotes();
    while (sounding >= polyphony)
    {
        // Prefer released voices (quietest first), else the oldest held one.
        Voice* victim = nullptr;
        for (auto& v : voices)
        {
            if (!v.isActive() || v.isKilling())
                continue;
            if (victim == nullptr)
            {
                victim = &v;
                continue;
            }
            const bool vRel = v.isReleasing(), bestRel = victim->isReleasing();
            if (vRel != bestRel)
            {
                if (vRel)
                    victim = &v;
            }
            else if (vRel ? v.getLevel() < victim->getLevel() : v.order < victim->order)
            {
                victim = &v;
            }
        }
        if (victim == nullptr)
            break;
        victim->kill();
        --sounding;
    }
}

void SynthEngine::stackRemove(int channel, int note) noexcept
{
    int w = 0;
    for (int r = 0; r < stackSize; ++r)
        if (!(stack[static_cast<size_t>(r)].note == note && stack[static_cast<size_t>(r)].channel == channel))
            stack[static_cast<size_t>(w++)] = stack[static_cast<size_t>(r)];
    stackSize = w;
}

void SynthEngine::noteOn(int channel, int note, float velocity) noexcept
{
    if (velocity <= 0.0f)
    {
        noteOff(channel, note);
        return;
    }
    if (voiceMode() == VoiceMode::Poly)
        polyNoteOn(channel, note, velocity);
    else
        monoNoteOn(channel, note, velocity);
}

void SynthEngine::polyNoteOn(int channel, int note, float velocity) noexcept
{
    const bool overlapping = stackSize > 0;
    stackRemove(channel, note);
    if (stackSize == static_cast<int>(stack.size()))
        stackRemove(stack[0].channel, stack[0].note);
    stack[static_cast<size_t>(stackSize++)] = { note, channel, velocity };

    // Same note re-struck: fade the old voice out, start a fresh one.
    for (auto& v : voices)
        if (v.isActive() && !v.isKilling() && v.note == note && v.channel == channel)
            v.kill();

    stealUntilBelow(std::clamp(target.asInt(P::Polyphony), 1, kMaxVoices));

    NoteStart s;
    s.note = note;
    s.velocity = velocity;
    s.channel = channel;
    s.order = ++noteCounter;
    s.glideMs = glideTimeFor(overlapping);
    s.glideFromPitch = s.glideMs > 0.0f ? lastNotePitch : -1.0f;
    allocateVoice()->noteOn(s, rng, makeContext());
    lastNotePitch = static_cast<float>(note);
}

Voice* SynthEngine::monoVoice() noexcept
{
    Voice* newest = nullptr;
    for (auto& v : voices)
        if (v.isActive() && !v.isKilling() && (newest == nullptr || v.order > newest->order))
            newest = &v;
    return newest;
}

void SynthEngine::monoNoteOn(int channel, int note, float velocity) noexcept
{
    const bool overlapping = stackSize > 0;
    stackRemove(channel, note);
    if (stackSize == static_cast<int>(stack.size()))
        stackRemove(stack[0].channel, stack[0].note);
    stack[static_cast<size_t>(stackSize++)] = { note, channel, velocity };

    NoteStart s;
    s.note = note;
    s.velocity = velocity;
    s.channel = channel;
    s.order = ++noteCounter;
    s.glideMs = glideTimeFor(overlapping);

    if (Voice* v = monoVoice())
    {
        // Only one voice may sound in mono modes: fade any leftovers (e.g. after a mode switch).
        for (auto& other : voices)
            if (&other != v && other.isActive() && !other.isKilling())
                other.kill();
        s.glideFromPitch = s.glideMs > 0.0f ? v->getCurrentPitch() : -1.0f;
        const bool retrigger = voiceMode() == VoiceMode::Mono || !overlapping;
        v->changeNote(s, retrigger);
    }
    else
    {
        s.glideFromPitch = s.glideMs > 0.0f ? lastNotePitch : -1.0f;
        allocateVoice()->noteOn(s, rng, makeContext());
    }
    lastNotePitch = static_cast<float>(note);
}

void SynthEngine::monoNoteOff(int channel, int note) noexcept
{
    stackRemove(channel, note);
    Voice* v = monoVoice();
    if (v == nullptr || v->note != note || v->channel != channel)
        return;

    if (stackSize > 0)
    {
        // Fall back to the most recent key still held, legato (no retrigger).
        const auto& top = stack[static_cast<size_t>(stackSize - 1)];
        NoteStart s;
        s.note = top.note;
        s.velocity = top.velocity;
        s.channel = top.channel;
        s.order = ++noteCounter;
        s.glideMs = glideTimeFor(true);
        s.glideFromPitch = s.glideMs > 0.0f ? v->getCurrentPitch() : -1.0f;
        v->changeNote(s, false);
        lastNotePitch = static_cast<float>(top.note);
    }
    else if (sustainDown)
    {
        v->keyDown = false;
        v->sustained = true;
    }
    else
    {
        v->noteOff();
    }
}

void SynthEngine::noteOff(int channel, int note) noexcept
{
    if (voiceMode() != VoiceMode::Poly)
    {
        monoNoteOff(channel, note);
        return;
    }

    stackRemove(channel, note);
    for (auto& v : voices)
    {
        if (!v.isActive() || v.isKilling() || !v.keyDown || v.note != note || v.channel != channel)
            continue;
        if (sustainDown)
        {
            v.keyDown = false;
            v.sustained = true;
        }
        else
        {
            v.noteOff();
        }
    }
}

void SynthEngine::setSustain(bool down) noexcept
{
    sustainDown = down;
    if (!down)
        for (auto& v : voices)
            if (v.isActive() && v.sustained)
                v.noteOff();
}

void SynthEngine::allNotesOff() noexcept
{
    sustainDown = false;
    stackSize = 0;
    for (auto& v : voices)
        if (v.isActive() && !v.isKilling())
            v.noteOff();
}

void SynthEngine::allSoundOff() noexcept
{
    stackSize = 0;
    for (auto& v : voices)
        if (v.isActive())
            v.kill();
}

void SynthEngine::handleMidiBytes(const uint8_t* d, int size) noexcept
{
    if (size < 1 || d[0] < 0x80 || d[0] >= 0xF0)
        return;
    const int status = d[0] & 0xF0;
    const int channel = (d[0] & 0x0F) + 1;
    const int d1 = size > 1 ? d[1] & 0x7F : 0;
    const int d2 = size > 2 ? d[2] & 0x7F : 0;

    switch (status)
    {
    case 0x90:
        noteOn(channel, d1, static_cast<float>(d2) / 127.0f);
        break;
    case 0x80:
        noteOff(channel, d1);
        break;
    case 0xB0:
        switch (d1)
        {
        case 1: modWheel = static_cast<float>(d2) / 127.0f; break;
        case 74: channelSlide[static_cast<size_t>(channel)] = static_cast<float>(d2) / 127.0f; break;
        case 64: setSustain(d2 >= 64); break;
        case 120: allSoundOff(); break;
        case 121: pitchBend = 0.0f; modWheel = 0.0f; setSustain(false); break;
        case 123: allNotesOff(); break;
        default: break;
        }
        break;
    case 0xE0:
        pitchBend = std::clamp(static_cast<float>((d1 | (d2 << 7)) - 8192) / 8192.0f, -1.0f, 1.0f);
        break;
    case 0xD0:
        channelPressure[static_cast<size_t>(channel)] = static_cast<float>(d1) / 127.0f;
        break;
    case 0xA0:
        polyPressure[static_cast<size_t>(d1)] = static_cast<float>(d2) / 127.0f;
        break;
    default:
        break;
    }
}
} // namespace nami::dsp
