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
    VoiceContext ctx;
    ctx.params = &smoothed;
    ctx.tableA = tables[0];
    ctx.sampleRate = sampleRate;

    for (int pos = 0; pos < numSamples;)
    {
        const int n = std::min(kControlRate, numSamples - pos);
        smoothCoef = 1.0f - std::exp(-static_cast<float>(n) / (kSmoothingSeconds * static_cast<float>(sampleRate)));
        smoothParameters();
        ctx.pitchBendSemis = pitchBend * smoothed[P::PitchBendRange];

        for (auto& v : voices)
            if (v.isActive())
                v.render(ctx, outL + pos, outR + pos, n);
        pos += n;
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

void SynthEngine::noteOn(int channel, int note, float velocity) noexcept
{
    if (velocity <= 0.0f)
    {
        noteOff(channel, note);
        return;
    }

    // Same note re-struck: fade the old voice out, start a fresh one.
    for (auto& v : voices)
        if (v.isActive() && !v.isKilling() && v.note == note && v.channel == channel)
            v.kill();

    const int polyphony = std::clamp(target.asInt(P::Polyphony), 1, kMaxVoices);
    int sounding = getNumSoundingNotes();
    while (sounding >= polyphony)
    {
        // Steal: prefer released voices (quietest first), else the oldest held one.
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

    VoiceContext ctx;
    ctx.params = &smoothed;
    ctx.tableA = tables[0];
    ctx.sampleRate = sampleRate;
    allocateVoice()->noteOn(note, velocity, channel, ++noteCounter, rng, ctx);
}

void SynthEngine::noteOff(int channel, int note) noexcept
{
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
    for (auto& v : voices)
        if (v.isActive() && !v.isKilling())
            v.noteOff();
}

void SynthEngine::allSoundOff() noexcept
{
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
    default:
        break;
    }
}
} // namespace nami::dsp
