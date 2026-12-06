#include "TestHelpers.h"
#include "plugin/PluginEditor.h"
#include "ui/components/ModDisplays.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

using namespace nami;
using Catch::Matchers::WithinAbs;

TEST_CASE("Matrix routing: add reuses slots, fills the first empty one, clear frees it", "[ui]")
{
    NamiProcessor proc;
    auto& st = proc.getState();
    const int cutoff = modDestinationIndex(P::FilterCutoff);
    const auto before = ui::routing::slotsFor(st, cutoff).size();

    const int a = ui::routing::add(st, ModSource::Lfo2, cutoff, 0.3f);
    REQUIRE(a >= 0);
    REQUIRE(ui::routing::add(st, ModSource::Lfo2, cutoff) == a); // same pair -> same slot
    REQUIRE_THAT(ui::routing::getParam(st, modParam(a, ModField::Amount)), WithinAbs(0.3, 1e-4));
    REQUIRE(ui::routing::slotsFor(st, cutoff).size() == before + 1);

    ui::routing::clear(st, a);
    REQUIRE(ui::routing::slotsFor(st, cutoff).size() == before);
    REQUIRE(juce::roundToInt(ui::routing::getParam(st, modParam(a, ModField::Source))) == 0);
}

TEST_CASE("Matrix routing: a full matrix refuses new routings", "[ui]")
{
    NamiProcessor proc;
    auto& st = proc.getState();
    for (int s = 0; s < kNumModSlots; ++s)
        ui::routing::add(st, static_cast<ModSource>(1 + s % (kNumModSources - 1)), 1 + s, 0.1f);
    REQUIRE(ui::routing::add(st, ModSource::Velocity, modDestinationIndex(P::FilterDrive)) == -1);
}

TEST_CASE("Filter response model: pass band, stop band and resonance", "[ui]")
{
    using ui::FilterResponse;
    // LP 24 at 1 kHz: ~unity well below, strongly attenuated two octaves above.
    REQUIRE_THAT(FilterResponse::magnitude(1, 50.0f, 1000.0f, 0.0f, 1.0f), WithinAbs(1.0, 0.02));
    REQUIRE(FilterResponse::magnitude(1, 4000.0f, 1000.0f, 0.0f, 1.0f) < 0.01f);
    // HP 12 mirrors it.
    REQUIRE(FilterResponse::magnitude(2, 50.0f, 1000.0f, 0.0f, 1.0f) < 0.01f);
    // Resonance raises the peak at the cutoff.
    REQUIRE(FilterResponse::magnitude(0, 1000.0f, 1000.0f, 0.9f, 1.0f) > 3.0f * FilterResponse::magnitude(0, 1000.0f, 1000.0f, 0.0f, 1.0f));
    // Mix 0 is flat.
    for (int type = 0; type < 10; ++type)
        REQUIRE_THAT(FilterResponse::magnitude(type, 3000.0f, 500.0f, 0.5f, 0.0f), WithinAbs(1.0, 1e-5));
}

TEST_CASE("Envelope display time axis is monotonic and invertible", "[ui]")
{
    using ui::EnvelopeDisplay;
    float last = -1.0f;
    for (float ms : { 0.0f, 1.0f, 10.0f, 100.0f, 1000.0f, 32000.0f })
    {
        const float p = EnvelopeDisplay::timeToPos(ms);
        REQUIRE(p > last);
        REQUIRE(p <= 1.0001f);
        REQUIRE_THAT(EnvelopeDisplay::posToTime(p), WithinAbs(ms, std::max(0.01f, ms * 1e-4f)));
        last = p;
    }
}

TEST_CASE("LFO editor evaluation matches the rendered audio table", "[ui]")
{
    for (const auto& shape : { dsp::LfoShape::sine(), dsp::LfoShape::square(), dsp::LfoShape::sawDown(),
                               dsp::LfoShape::fromString("0,0.2,0.6;0.3,0.9,-0.4;0.7,0.1,0;1,0.2,0") })
    {
        const auto table = dsp::LfoTable::render(shape);
        for (int i = 0; i < 100; ++i)
        {
            const float ph = (static_cast<float>(i) + 0.37f) / 100.0f;
            REQUIRE_THAT(ui::LfoEditor::evaluate(shape, ph), WithinAbs(table->lookup(ph), 2e-3));
        }
    }
}

TEST_CASE("UI MIDI FIFO plays notes from the on-screen keyboard", "[ui]")
{
    NamiProcessor proc;
    proc.prepareToPlay(48000.0, 256);
    juce::AudioBuffer<float> buffer(2, 256);
    juce::MidiBuffer midi;
    proc.pushUiMidi(juce::MidiMessage::noteOn(1, 60, 0.8f));
    float peak = 0.0f;
    for (int b = 0; b < 20; ++b)
    {
        buffer.clear();
        proc.processBlock(buffer, midi);
        peak = std::max(peak, buffer.getMagnitude(0, 256));
    }
    REQUIRE(peak > 0.01f);
    REQUIRE(proc.getOutputPeak(0) > 0.0f);
    REQUIRE(proc.getEngine().getNumActiveVoices() >= 1);
}

TEST_CASE("Editor builds, switches pages, and stores its scale", "[ui]")
{
    NamiProcessor proc;
    std::unique_ptr<NamiEditor> editor(dynamic_cast<NamiEditor*>(proc.createEditor()));
    REQUIRE(editor != nullptr);
    editor->setScale(1.5f);
    REQUIRE(editor->getWidth() == juce::roundToInt(ui::theme::kDesignWidth * 1.5f));
    REQUIRE_THAT(proc.getUiScale(), WithinAbs(1.5, 1e-3));
    for (int page : { 1, 2, 0 })
    {
        editor->setPage(page, false);
        editor->refreshAll();
    }
    editor->setScale(5.0f); // clamped
    REQUIRE(editor->getWidth() == juce::roundToInt(ui::theme::kDesignWidth * ui::theme::kMaxScale));
}
