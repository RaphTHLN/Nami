#pragma once

#include "dsp/Voice.h"

#include <juce_audio_basics/juce_audio_basics.h>

namespace nami::dsp
{
enum class VoiceMode : int
{
    Poly = 0,
    Mono,
    Legato
};

enum class GlideMode : int
{
    Always = 0,
    LegatoOnly
};

/** The polyphonic synth core: MIDI handling, voice allocation and rendering.

    Real-time safe: no allocation, no lock, no I/O after prepare().
    MIDI is applied sample-accurately by splitting the block at event positions;
    rendering happens in control sub-blocks of kControlRate samples during which
    parameter values are held (gains are ramped inside the oscillators). */
class SynthEngine
{
public:
    void prepare(double sampleRate, int maxBlockSize);
    void reset() noexcept;

    void setTable(int oscIndex, const Wavetable* table) noexcept;
    void setSubTable(const Wavetable* table) noexcept { subTable = table; }
    void setLfoTable(int lfo, const LfoTable* table) noexcept { lfoTables[static_cast<size_t>(std::clamp(lfo, 0, kNumLfos - 1))] = table; }

    struct Transport
    {
        double bpm = 120.0;
        double ppqAtBlockStart = 0.0;
        bool playing = false;
    };
    /** Host tempo / position for this block (tempo-synced LFOs). */
    void setTransport(const Transport& t) noexcept { transport = t; }

    // ---- live feedback for the UI (written once per block, lock-free) ----------
    /** Modulated normalised value of a destination on the newest voice, or -1
        when the destination is not modulated. */
    float getLiveModValue(int destIndex) const noexcept
    {
        return liveDest[static_cast<size_t>(std::clamp(destIndex, 0, kNumModDestinations - 1))].load(std::memory_order_relaxed);
    }
    float getLiveSourceValue(ModSource s) const noexcept
    {
        return liveSource[static_cast<size_t>(s)].load(std::memory_order_relaxed);
    }
    float getLiveLfoPhase(int lfo) const noexcept { return liveLfoPhase[static_cast<size_t>(lfo)].load(std::memory_order_relaxed); }
    /** Parameters for the global effects: the smoothed values plus the matrix
        evaluated once with the sources of the newest voice (or the global
        sources when no voice sounds). Call after process(). */
    void computeFxParams(ParamValues& out) const noexcept { matrix.apply(fxSources, smoothed, out); }

    /** Newest sounding voice, or nullptr (audio thread / tests only). */
    const Voice* getNewestVoice() const noexcept;

    /** Renders numSamples into L / R (overwritten). `targets` are the raw
        parameter values for this block; they are smoothed internally.
        Only MIDI events in [midiSampleOffset, midiSampleOffset + numSamples) are
        consumed, so a host block can be rendered in several pieces. */
    void process(float* outL, float* outR, int numSamples, const juce::MidiBuffer& midi,
                 const ParamValues& targets, int midiSampleOffset = 0) noexcept;

    int getNumActiveVoices() const noexcept;
    int getNumSoundingNotes() const noexcept; ///< active voices that are not being killed
    /** Pitch (MIDI note, fractional during glide) of the newest sounding voice, or -1. */
    float getNewestVoicePitch() const noexcept;

    /** Applies a raw MIDI message immediately (UI keyboard / wheels, audio thread). */
    void handleExternalMidi(const uint8_t* data, int size) noexcept { handleMidiBytes(data, size); }

    // Direct note API (used by tests and by the MIDI parser).
    void noteOn(int channel, int note, float velocity) noexcept;
    void noteOff(int channel, int note) noexcept;
    void allNotesOff() noexcept;
    void allSoundOff() noexcept;

private:
    void handleMidiBytes(const uint8_t* data, int size) noexcept;
    void renderRange(float* outL, float* outR, int numSamples) noexcept;
    void smoothParameters() noexcept;
    void setSustain(bool down) noexcept;
    VoiceContext makeContext() const noexcept;
    void advanceFreeLfos(int n) noexcept;
    void publishLiveValues() noexcept;
    Voice* allocateVoice() noexcept;
    void stealUntilBelow(int polyphony) noexcept;

    void polyNoteOn(int channel, int note, float velocity) noexcept;
    void monoNoteOn(int channel, int note, float velocity) noexcept;
    void monoNoteOff(int channel, int note) noexcept;
    Voice* monoVoice() noexcept;

    VoiceMode voiceMode() const noexcept;
    float glideTimeFor(bool overlapping) const noexcept;

    double sampleRate = 48000.0;
    std::array<Voice, kVoicePool> voices;
    const Wavetable* tables[2] = { nullptr, nullptr };
    const Wavetable* subTable = nullptr;
    std::array<const LfoTable*, kNumLfos> lfoTables {};
    ModMatrix matrix;
    Transport transport;
    int blockSamplePos = 0;
    std::array<float, kNumLfos> freeLfoPhase {};

    std::array<float, 17> channelPressure {};
    std::array<float, 17> channelSlide {};
    std::array<float, 17> channelBend {};
    std::array<float, 128> polyPressure {};

    std::array<std::atomic<float>, kNumModDestinations> liveDest {};
    std::array<std::atomic<float>, kNumModSources> liveSource {};
    std::array<std::atomic<float>, kNumLfos> liveLfoPhase {};
    ModSourceValues fxSources {};

    ParamValues target, smoothed;
    bool smoothedInitialised = false;
    float smoothCoef = 0.1f;

    float pitchBend = 0.0f;     ///< -1..1
    float modWheel = 0.0f;      ///< 0..1
    bool sustainDown = false;
    uint64_t noteCounter = 0;
    float lastNotePitch = -1.0f; ///< for portamento in poly mode
    int keysHeld = 0;
    Random rng { 0x1234567u };

    /** Held keys for mono / legato (last-note priority), fixed capacity. */
    struct HeldNote
    {
        int note, channel;
        float velocity;
    };
    std::array<HeldNote, 32> stack {};
    int stackSize = 0;
    void stackRemove(int channel, int note) noexcept;
};
} // namespace nami::dsp
