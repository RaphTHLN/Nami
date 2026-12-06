#pragma once

#include "dsp/Lfo.h"
#include "dsp/RealtimeHandoff.h"
#include "dsp/SynthEngine.h"
#include "dsp/Wavetable.h"
#include "state/ParamSpecs.h"

#include <juce_audio_processors/juce_audio_processors.h>

namespace nami
{
class NamiProcessor final : public juce::AudioProcessor, private juce::Timer
{
public:
    static constexpr int kNumWavetableOscs = 2;

    NamiProcessor();
    ~NamiProcessor() override;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Nami"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}

    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState& getState() noexcept { return apvts; }

    // ---- Wavetables (message thread) -----------------------------------------
    /** Re-reads the table-selection parameters and publishes changed tables.
        Called by a timer; public so tests / offline renders can force it. */
    void updateWavetables();
    /** Imports a .wav as the "User" table of an oscillator. */
    bool loadUserWavetable(int osc, const juce::File& file);
    dsp::WavetablePtr getCurrentWavetable(int osc) const;

    // ---- LFO shapes (message thread) ------------------------------------------
    void setLfoShape(int lfo, const dsp::LfoShape& shape);
    dsp::LfoShape getLfoShape(int lfo) const;

    /** Read-only access for UI feedback (live modulation values are atomics). */
    const dsp::SynthEngine& getEngine() const noexcept { return engine; }

private:
    void timerCallback() override;
    void loadLfoShapesFromState();
    void publishLfoShape(int lfo);

    juce::AudioProcessorValueTreeState apvts;
    ParamBinding binding;
    ParamValues values;
    dsp::SynthEngine engine;

    struct TableSlot
    {
        dsp::RealtimeHandoff<dsp::Wavetable> handoff;
        dsp::WavetablePtr user;
        int selection = -1;
        const dsp::Wavetable* published = nullptr;
    };
    std::array<TableSlot, kNumWavetableOscs> tableSlots;
    dsp::WavetablePtr subTable; // immutable for the processor's lifetime

    std::array<dsp::LfoShape, kNumLfos> lfoShapes;
    std::array<dsp::RealtimeHandoff<dsp::LfoTable>, kNumLfos> lfoHandoffs;
    juce::CriticalSection tableLock; // message-side table bookkeeping (timer vs host thread)

    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Multiplicative> masterGain;
    std::vector<float> scratchR;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(NamiProcessor)
};
} // namespace nami
