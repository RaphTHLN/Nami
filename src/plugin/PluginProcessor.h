#pragma once

#include "dsp/Lfo.h"
#include "dsp/RealtimeHandoff.h"
#include "dsp/SynthEngine.h"
#include "dsp/Wavetable.h"
#include "dsp/fx/FxChain.h"
#include "state/ParamSpecs.h"
#include "state/Preset.h"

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
    double getTailLengthSeconds() const override { return 20.0; } // reverb / delay tails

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

    /** Installs an imported table as an oscillator's "User" table, selects it and
        stores it (base64) in the session state. nullptr clears it. */
    void setUserWavetable(int osc, dsp::WavetablePtr table, bool select = true);

    // ---- Presets (message thread) ---------------------------------------------
    /** Snapshot of the current sound (parameters, LFO shapes, FX order, imported tables). */
    PresetData capturePreset() const;
    /** Loads a preset: every parameter not stored in it goes back to its default. */
    void applyPreset(const PresetData& preset);
    juce::String getCurrentPresetName() const;

    // ---- LFO shapes (message thread) ------------------------------------------
    void setLfoShape(int lfo, const dsp::LfoShape& shape);
    dsp::LfoShape getLfoShape(int lfo) const;

    // ---- FX order (message thread; lock-free hand-off to the audio thread) -----
    void setFxOrder(const dsp::fx::FxOrder& order);
    dsp::fx::FxOrder getFxOrder() const noexcept;

    /** Read-only access for UI feedback (live modulation values are atomics). */
    const dsp::SynthEngine& getEngine() const noexcept { return engine; }

private:
    void timerCallback() override;
    void loadLfoShapesFromState();
    void loadFxOrderFromState();
    void loadUserTablesFromState();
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
    std::vector<float> scratchL, scratchR;
    dsp::fx::FxChain fxChain;
    ParamValues fxValues;
    std::atomic<uint64_t> fxOrderPacked { dsp::fx::packFxOrder(dsp::fx::kDefaultFxOrder) };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(NamiProcessor)
};
} // namespace nami
