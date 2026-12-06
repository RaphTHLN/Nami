#include "TestHelpers.h"
#include "dsp/WavetableFactory.h"

#include <catch2/catch_test_macros.hpp>

using namespace nami;
using namespace nami::dsp;

namespace
{
constexpr double sr = 48000.0;

struct EngineFixture
{
    SynthEngine engine;
    ParamValues params;
    WavetablePtr table = WavetableFactory::get(0);
    WavetablePtr subTable = WavetableFactory::getSubTable();

    EngineFixture()
    {
        params.setDefaults();
        engine.prepare(sr, 512);
        engine.setTable(0, table.get());
        engine.setTable(1, table.get());
        engine.setSubTable(subTable.get());
    }
};
} // namespace

TEST_CASE("A note produces sound and decays to silence after release", "[dsp][engine]")
{
    EngineFixture f;
    f.params[envParam(0, EnvField::Release)] = 50.0f;
    std::vector<float> l, r;
    test::renderEngine(f.engine, f.params, sr, 1.0, l, r, [](int block, int, juce::MidiBuffer& midi) {
        if (block == 0)
            midi.addEvent(juce::MidiMessage::noteOn(1, 60, 0.8f), 0);
        if (block == 150)
            midi.addEvent(juce::MidiMessage::noteOff(1, 60), 0);
    });
    const std::vector<float> held(l.begin() + 1000, l.begin() + 18000);
    const std::vector<float> tail(l.end() - 4800, l.end());
    CHECK(test::peakAbs(held) > 0.1f);
    CHECK(test::peakAbs(tail) == 0.0f);
    CHECK(f.engine.getNumActiveVoices() == 0);
}

TEST_CASE("MIDI is sample-accurate inside a block", "[dsp][engine][midi]")
{
    EngineFixture f;
    f.params[envParam(0, EnvField::Attack)] = 0.0f;
    f.params[P::OscAPhase] = 0.25f; // start at the peak of the waveform: non-zero first sample
    f.params[P::OscAPhaseRand] = 0.0f;
    f.params[P::OscAWtPos] = 0.0f;  // sine
    std::vector<float> l(512, 0.0f), r(512, 0.0f);
    juce::MidiBuffer midi;
    midi.addEvent(juce::MidiMessage::noteOn(1, 69, 1.0f), 100);
    f.engine.process(l.data(), r.data(), 512, midi, f.params);

    int first = -1;
    for (int i = 0; i < 512; ++i)
        if (std::abs(l[static_cast<size_t>(i)]) > 1e-6f)
        {
            first = i;
            break;
        }
    CHECK(first == 100);
}

TEST_CASE("Polyphony limit and voice stealing", "[dsp][engine][voices]")
{
    EngineFixture f;
    f.params[P::Polyphony] = 4.0f;
    std::vector<float> l(256), r(256);
    juce::MidiBuffer midi;
    for (int n = 0; n < 6; ++n)
        midi.addEvent(juce::MidiMessage::noteOn(1, 60 + n, 0.8f), n * 10);
    f.engine.process(l.data(), r.data(), 256, midi, f.params);
    CHECK(f.engine.getNumSoundingNotes() == 4);
    CHECK(f.engine.getNumActiveVoices() <= kVoicePool);

    // Stolen voices finish their fade within a few ms.
    midi.clear();
    for (int i = 0; i < 10; ++i)
        f.engine.process(l.data(), r.data(), 256, midi, f.params);
    CHECK(f.engine.getNumActiveVoices() == 4);
}

TEST_CASE("Sustain pedal holds notes until released", "[dsp][engine][midi]")
{
    EngineFixture f;
    f.params[envParam(0, EnvField::Release)] = 1.0f;
    std::vector<float> l(256), r(256);
    juce::MidiBuffer midi;
    midi.addEvent(juce::MidiMessage::controllerEvent(1, 64, 127), 0);
    midi.addEvent(juce::MidiMessage::noteOn(1, 60, 0.8f), 1);
    midi.addEvent(juce::MidiMessage::noteOff(1, 60), 50);
    f.engine.process(l.data(), r.data(), 256, midi, f.params);
    CHECK(f.engine.getNumSoundingNotes() == 1);

    midi.clear();
    midi.addEvent(juce::MidiMessage::controllerEvent(1, 64, 0), 0);
    for (int i = 0; i < 4; ++i)
    {
        f.engine.process(l.data(), r.data(), 256, midi, f.params);
        midi.clear();
    }
    CHECK(f.engine.getNumActiveVoices() == 0);
}

TEST_CASE("Dense chords stay finite, bounded and DC-free", "[dsp][engine][stability]")
{
    EngineFixture f;
    f.params[P::Polyphony] = 16.0f;
    f.params[P::OscAWtPos] = 0.5f;
    std::vector<float> l, r;
    test::renderEngine(f.engine, f.params, sr, 2.0, l, r, [&](int block, int, juce::MidiBuffer& midi) {
        if (block == 0)
            for (int n = 0; n < 8; ++n)
                midi.addEvent(juce::MidiMessage::noteOn(1, 36 + n * 7, 1.0f), n);
        // sweep the wavetable position and bend while playing
        f.params[P::OscAWtPos] = 0.5f + 0.5f * std::sin(static_cast<float>(block) * 0.05f);
        if (block % 50 == 0)
            midi.addEvent(juce::MidiMessage::pitchWheel(1, 8192 + (block % 100 == 0 ? 4000 : -4000)), 0);
    });
    CHECK(test::allFinite(l));
    CHECK(test::allFinite(r));
    CHECK(test::peakAbs(l) < 8.0f);
    CHECK(std::abs(test::mean(l)) < 2e-3);
    CHECK(std::abs(test::mean(r)) < 2e-3);
}

TEST_CASE("Engine output through MIDI is alias-free at a high note", "[dsp][engine][aliasing]")
{
    EngineFixture f;
    f.params[P::OscAWtPos] = 2.0f / 3.0f; // saw
    f.params[envParam(0, EnvField::Attack)] = 0.0f;
    f.params[P::OscAPhaseRand] = 0.0f;
    std::vector<float> l, r;
    test::renderEngine(f.engine, f.params, sr, 1.6, l, r, [](int block, int, juce::MidiBuffer& midi) {
        if (block == 0)
            midi.addEvent(juce::MidiMessage::noteOn(1, 100, 1.0f), 0);
    });
    const std::vector<float> steady(l.begin() + 4800, l.begin() + 4800 + (1 << 16));
    const auto rep = test::analyseAliasing(steady, sr, midiNoteToHz(100.0f));
    INFO("worst spur " << rep.worstSpurDb << " dB at " << rep.worstSpurHz << " Hz");
    CHECK(rep.worstSpurDb < -90.0f);
}
