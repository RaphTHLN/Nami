#pragma once

#include "dsp/Voice.h"

#include <juce_audio_basics/juce_audio_basics.h>

namespace nami::dsp
{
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

    /** Renders numSamples into L / R (overwritten). `targets` are the raw
        parameter values for this block; they are smoothed internally.
        Only MIDI events in [midiSampleOffset, midiSampleOffset + numSamples) are
        consumed, so a host block can be rendered in several pieces. */
    void process(float* outL, float* outR, int numSamples, const juce::MidiBuffer& midi,
                 const ParamValues& targets, int midiSampleOffset = 0) noexcept;

    int getNumActiveVoices() const noexcept;
    int getNumSoundingNotes() const noexcept; ///< active voices that are not being killed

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
    Voice* allocateVoice() noexcept;

    double sampleRate = 48000.0;
    std::array<Voice, kVoicePool> voices;
    const Wavetable* tables[2] = { nullptr, nullptr };

    ParamValues target, smoothed;
    bool smoothedInitialised = false;
    float smoothCoef = 0.1f;

    float pitchBend = 0.0f;     ///< -1..1
    float modWheel = 0.0f;      ///< 0..1
    bool sustainDown = false;
    uint64_t noteCounter = 0;
    Random rng { 0x1234567u };
};
} // namespace nami::dsp
