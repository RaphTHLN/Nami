#pragma once

#include "plugin/PluginProcessor.h"

namespace nami::tools
{
inline void setParam(NamiProcessor& p, const juce::String& id, float plainValue)
{
    if (auto* param = p.getState().getParameter(id))
        param->setValueNotifyingHost(param->convertTo0to1(plainValue));
}

/** A representative sound (moving wavetable, unison, two modulations) and a held
    note, so screenshots show live modulation rings and a playing LFO. */
inline void setUpDemoSound(NamiProcessor& proc)
{
    setParam(proc, "osc_a_table", 6); // Wavefold
    proc.updateWavetables();
    setParam(proc, "osc_a_wt_pos", 0.3f);
    setParam(proc, "osc_a_level", 0.8f);
    setParam(proc, "osc_a_pan", -0.15f);
    setParam(proc, "osc_a_unison", 7);
    setParam(proc, "osc_a_detune", 0.3f);
    setParam(proc, "osc_a_blend", 0.6f);
    setParam(proc, "osc_a_semi", 7);
    setParam(proc, "osc_a_warp_mode", 2); // Bend +
    setParam(proc, "osc_a_warp_amount", 0.4f);
    setParam(proc, "filter_on", 1);
    setParam(proc, "filter_cutoff", 1400.0f);
    setParam(proc, "filter_resonance", 0.45f);
    setParam(proc, "lfo1_rate", 0.7f);
    setParam(proc, "mod1_source", static_cast<float>(ModSource::Lfo1));
    setParam(proc, "mod1_dest", static_cast<float>(modDestinationIndex(P::OscAWtPos)));
    setParam(proc, "mod1_amount", 0.4f);
    setParam(proc, "mod2_source", static_cast<float>(ModSource::Env2));
    setParam(proc, "mod2_dest", static_cast<float>(modDestinationIndex(P::OscADetune)));
    setParam(proc, "mod2_amount", -0.2f);
    setParam(proc, "mod3_source", static_cast<float>(ModSource::Env2));
    setParam(proc, "mod3_dest", static_cast<float>(modDestinationIndex(P::FilterCutoff)));
    setParam(proc, "mod3_amount", 0.3f);

    proc.prepareToPlay(48000.0, 256);
    juce::AudioBuffer<float> buffer(2, 256);
    for (int block = 0; block < 90; ++block)
    {
        juce::MidiBuffer midi;
        if (block == 0)
            midi.addEvent(juce::MidiMessage::noteOn(1, 57, 0.9f), 0);
        proc.processBlock(buffer, midi);
    }
}
} // namespace nami::tools
