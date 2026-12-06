#include "plugin/PluginProcessor.h"
#include "state/ParamIds.h"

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
    auto* p = a.getState().getParameter(ids::masterVolume);
    REQUIRE(p != nullptr);
    p->setValueNotifyingHost(0.25f);

    juce::MemoryBlock blob;
    a.getStateInformation(blob);

    NamiProcessor b;
    b.setStateInformation(blob.getData(), static_cast<int>(blob.getSize()));
    REQUIRE_THAT(b.getState().getParameter(ids::masterVolume)->getValue(),
                 Catch::Matchers::WithinAbs(0.25f, 1e-4f));
}

TEST_CASE("Editor can be created and destroyed", "[plugin][ui]")
{
    NamiProcessor proc;
    std::unique_ptr<juce::AudioProcessorEditor> ed(proc.createEditor());
    REQUIRE(ed != nullptr);
    REQUIRE(ed->getWidth() > 0);
}
