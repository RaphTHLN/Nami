#include "plugin/PluginProcessor.h"
#include "state/ParamSpecs.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

using namespace nami;

TEST_CASE("Processor instantiates and renders silence without MIDI", "[plugin][smoke]")
{
    NamiProcessor proc;
    proc.setPlayConfigDetails(0, 2, 48000.0, 128);
    proc.prepareToPlay(48000.0, 128);

    juce::AudioBuffer<float> buffer(2, 128);
    juce::MidiBuffer midi;
    for (int i = 0; i < 100; ++i)
    {
        buffer.clear();
        proc.processBlock(buffer, midi);
    }
    REQUIRE(buffer.getMagnitude(0, 128) == 0.0f);
    proc.releaseResources();
}

TEST_CASE("State round-trips through get/setStateInformation", "[plugin][state]")
{
    NamiProcessor a;
    auto* p = a.getState().getParameter(paramSpec(P::MasterVolume).id);
    REQUIRE(p != nullptr);
    p->setValueNotifyingHost(0.25f);

    juce::MemoryBlock blob;
    a.getStateInformation(blob);

    NamiProcessor b;
    b.setStateInformation(blob.getData(), static_cast<int>(blob.getSize()));
    REQUIRE_THAT(b.getState().getParameter(paramSpec(P::MasterVolume).id)->getValue(),
                 Catch::Matchers::WithinAbs(0.25f, 1e-4f));
}

TEST_CASE("Editor can be created and destroyed", "[plugin][ui]")
{
    NamiProcessor proc;
    std::unique_ptr<juce::AudioProcessorEditor> ed(proc.createEditor());
    REQUIRE(ed != nullptr);
    REQUIRE(ed->getWidth() > 0);
}

TEST_CASE("Processor plays a MIDI note end-to-end", "[plugin][smoke]")
{
    NamiProcessor proc;
    proc.setPlayConfigDetails(0, 2, 48000.0, 256);
    proc.prepareToPlay(48000.0, 256);

    juce::AudioBuffer<float> buffer(2, 256);
    juce::MidiBuffer midi;
    float peak = 0.0f;
    for (int i = 0; i < 40; ++i)
    {
        midi.clear();
        if (i == 0)
            midi.addEvent(juce::MidiMessage::noteOn(1, 57, 0.9f), 10);
        buffer.clear();
        proc.processBlock(buffer, midi);
        peak = std::max(peak, buffer.getMagnitude(0, 256));
    }
    REQUIRE(peak > 0.05f);
    REQUIRE(peak < 2.0f);
}

TEST_CASE("Changing the wavetable selection publishes a new table", "[plugin][wavetable]")
{
    NamiProcessor proc;
    auto before = proc.getCurrentWavetable(0);
    auto* param = proc.getState().getParameter(paramSpec(P::OscATable).id);
    param->setValueNotifyingHost(param->convertTo0to1(4.0f)); // FM Growl
    proc.updateWavetables();
    auto after = proc.getCurrentWavetable(0);
    REQUIRE(after != nullptr);
    REQUIRE(after != before);
    REQUIRE(after->getName() == "FM Growl");
}
