#include "TestHelpers.h"
#include "dsp/Lfo.h"
#include "dsp/ModMatrix.h"
#include "dsp/WavetableFactory.h"
#include "plugin/PluginProcessor.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

using namespace nami;
using namespace nami::dsp;
using Catch::Matchers::WithinAbs;

namespace
{
constexpr double sr = 48000.0;

void setSlot(ParamValues& p, int slot, ModSource src, P dest, float amount, ModSource aux = ModSource::None,
             float curve = 0.0f, bool bipolar = false)
{
    p[modParam(slot, ModField::Source)] = static_cast<float>(src);
    p[modParam(slot, ModField::Dest)] = static_cast<float>(modDestinationIndex(dest));
    p[modParam(slot, ModField::Amount)] = amount;
    p[modParam(slot, ModField::Aux)] = static_cast<float>(aux);
    p[modParam(slot, ModField::Curve)] = curve;
    p[modParam(slot, ModField::Bipolar)] = bipolar ? 1.0f : 0.0f;
}

struct Rig
{
    SynthEngine engine;
    ParamValues params;
    WavetablePtr table = WavetableFactory::get(0), sub = WavetableFactory::getSubTable();
    std::array<std::shared_ptr<const LfoTable>, kNumLfos> lfo;

    Rig()
    {
        params.setDefaults();
        engine.prepare(sr, 512);
        engine.setTable(0, table.get());
        engine.setTable(1, table.get());
        engine.setSubTable(sub.get());
        for (int i = 0; i < kNumLfos; ++i)
        {
            lfo[static_cast<size_t>(i)] = LfoTable::render(LfoShape::sawUp());
            engine.setLfoTable(i, lfo[static_cast<size_t>(i)].get());
        }
    }

    void run(int samples, juce::MidiBuffer midi = {})
    {
        std::vector<float> l(static_cast<size_t>(samples)), r(static_cast<size_t>(samples));
        engine.process(l.data(), r.data(), samples, midi, params);
    }
};
} // namespace

TEST_CASE("Matrix adds modulation in the normalised domain", "[mod][matrix]")
{
    ParamValues base;
    base.setDefaults();
    base[P::OscAWtPos] = 0.2f;
    base[P::FilterCutoff] = 1000.0f; // centre of the skewed range => 0.5 normalised
    setSlot(base, 0, ModSource::Macro1, P::OscAWtPos, 0.5f);
    setSlot(base, 1, ModSource::Macro2, P::FilterCutoff, 0.25f);
    setSlot(base, 2, ModSource::Macro2, P::OscAWtPos, 1.0f); // pushes past 1 => clamped

    ModMatrix m;
    m.configure(base);
    REQUIRE(m.getNumActiveSlots() == 3);

    ModSourceValues src {};
    src[static_cast<size_t>(ModSource::Macro1)] = 1.0f;
    ParamValues out;
    m.apply(src, base, out);
    CHECK_THAT(out[P::OscAWtPos], WithinAbs(0.7, 1e-5));
    CHECK_THAT(out[P::FilterCutoff], WithinAbs(1000.0, 1e-2)); // Macro2 still 0

    src[static_cast<size_t>(ModSource::Macro2)] = 1.0f;
    m.apply(src, base, out);
    CHECK_THAT(out[P::OscAWtPos], WithinAbs(1.0, 1e-6));
    CHECK_THAT(out[P::FilterCutoff], WithinAbs(paramRange(P::FilterCutoff).convertFrom0to1(0.75f), 1e-1));
}

TEST_CASE("Matrix curve, aux and bipolar options", "[mod][matrix]")
{
    // Curve: exponent 2^(-2.5c); c = -0.4 => exponent 2 => 0.5 -> 0.25.
    CHECK_THAT(ModMatrix::shapeSource(0.5f, ModSource::Lfo1, std::exp2(1.0f), false), WithinAbs(0.25, 1e-5));
    // Bipolar remaps unipolar 0..1 to -1..1, but leaves natively bipolar sources alone.
    CHECK_THAT(ModMatrix::shapeSource(0.25f, ModSource::Lfo1, 1.0f, true), WithinAbs(-0.5, 1e-6));
    CHECK_THAT(ModMatrix::shapeSource(-0.5f, ModSource::PitchBend, 1.0f, true), WithinAbs(-0.5, 1e-6));

    ParamValues base;
    base.setDefaults();
    base[P::OscAPan] = 0.0f; // normalised 0.5
    setSlot(base, 0, ModSource::Lfo1, P::OscAPan, 1.0f, ModSource::ModWheel);
    ModMatrix m;
    m.configure(base);
    ModSourceValues src {};
    src[static_cast<size_t>(ModSource::Lfo1)] = 0.4f;
    src[static_cast<size_t>(ModSource::ModWheel)] = 0.5f;
    ParamValues out;
    m.apply(src, base, out);
    // pan range -1..1 linear: 0.5 + 0.4*0.5 = 0.7 normalised => 0.4
    CHECK_THAT(out[P::OscAPan], WithinAbs(0.4, 1e-5));
}

TEST_CASE("LFO tables render drawn shapes", "[mod][lfo]")
{
    const auto tri = LfoTable::render(LfoShape::triangle());
    CHECK_THAT(tri->lookup(0.0f), WithinAbs(0.0, 1e-4));
    CHECK_THAT(tri->lookup(0.25f), WithinAbs(0.5, 1e-3));
    CHECK_THAT(tri->lookup(0.5f), WithinAbs(1.0, 1e-3));

    const auto sine = LfoTable::render(LfoShape::sine());
    float worst = 0.0f;
    for (int i = 0; i < 1000; ++i)
    {
        const float ph = static_cast<float>(i) / 1000.0f;
        worst = std::max(worst, std::abs(sine->lookup(ph) - (0.5f + 0.5f * std::sin(kTwoPi * ph))));
    }
    INFO("worst sine error " << worst);
    CHECK(worst < 0.03f);

    auto shape = LfoShape::sine();
    shape.points[1].curve = 0.33f;
    CHECK(LfoShape::fromString(shape.toString()) == shape);
}

TEST_CASE("Tempo sync divisions", "[mod][lfo]")
{
    CHECK_THAT(lfoFrequency(true, 7, 0.0f, 120.0), WithinAbs(2.0, 1e-5));       // 1/4 at 120 bpm
    CHECK_THAT(lfoFrequency(true, 3, 0.0f, 120.0), WithinAbs(0.5, 1e-5));       // 1 bar
    CHECK_THAT(lfoFrequency(true, 12, 0.0f, 120.0), WithinAbs(6.0, 1e-4));      // 1/8 T
    CHECK_THAT(lfoFrequency(false, 7, 3.3f, 120.0), WithinAbs(3.3, 1e-6));
}

TEST_CASE("Envelope 2 sweeps the filter cutoff per voice", "[mod][engine]")
{
    Rig rig;
    rig.params[P::FilterOn] = 1.0f;
    rig.params[P::FilterCutoff] = 200.0f;
    rig.params[envParam(1, EnvField::Attack)] = 0.0f;
    rig.params[envParam(1, EnvField::Decay)] = 100.0f;
    rig.params[envParam(1, EnvField::Sustain)] = 0.0f;
    setSlot(rig.params, 0, ModSource::Env2, P::FilterCutoff, 0.6f);

    juce::MidiBuffer midi;
    midi.addEvent(juce::MidiMessage::noteOn(1, 60, 1.0f), 0);
    rig.run(240, midi); // 5 ms
    const float early = rig.engine.getNewestVoice()->getModulatedParams()[P::FilterCutoff];
    rig.run(24000); // +500 ms
    const float late = rig.engine.getNewestVoice()->getModulatedParams()[P::FilterCutoff];
    INFO("early " << early << " late " << late);
    CHECK(early > 2000.0f);
    CHECK_THAT(late, WithinAbs(200.0, 1.0));
}

TEST_CASE("Velocity and aftertouch are per-note sources", "[mod][engine]")
{
    Rig rig;
    setSlot(rig.params, 0, ModSource::Velocity, P::OscAWtPos, 1.0f);
    setSlot(rig.params, 1, ModSource::Aftertouch, P::OscBWtPos, 1.0f);
    juce::MidiBuffer midi;
    midi.addEvent(juce::MidiMessage::noteOn(1, 60, 0.25f), 0);
    rig.run(64, midi);
    CHECK_THAT(rig.engine.getNewestVoice()->getModulatedParams()[P::OscAWtPos], WithinAbs(0.25, 0.01));

    midi.clear();
    midi.addEvent(juce::MidiMessage::aftertouchChange(1, 60, 64), 0);
    rig.run(64, midi);
    CHECK_THAT(rig.engine.getNewestVoice()->getModulatedParams()[P::OscBWtPos], WithinAbs(64.0 / 127.0, 0.01));
}

TEST_CASE("Trig LFOs restart per voice, free LFOs are shared", "[mod][lfo][engine]")
{
    for (bool freeMode : { false, true })
    {
        Rig rig;
        rig.params[lfoParam(0, LfoField::Mode)] = freeMode ? 2.0f : 0.0f;
        rig.params[lfoParam(0, LfoField::Rate)] = 1.0f;
        setSlot(rig.params, 0, ModSource::Lfo1, P::OscAWtPos, 1.0f);

        juce::MidiBuffer midi;
        midi.addEvent(juce::MidiMessage::noteOn(1, 60, 1.0f), 0);
        rig.run(4800, midi); // 100 ms
        midi.clear();
        midi.addEvent(juce::MidiMessage::noteOn(1, 64, 1.0f), 0);
        rig.run(64, midi);

        // Newest voice (note 64) vs the source value published for the UI.
        const float lfoNew = rig.engine.getNewestVoice()->getSourceValues()[static_cast<size_t>(ModSource::Lfo1)];
        INFO("free " << freeMode << " lfo " << lfoNew);
        if (freeMode)
            CHECK(lfoNew > 0.09f); // shared phase ~0.1 (saw up at 1 Hz after 100 ms)
        else
            CHECK(lfoNew < 0.01f); // retriggered at note-on
    }
}

TEST_CASE("Env-mode LFO runs one cycle then holds", "[mod][lfo]")
{
    LfoRuntime l;
    l.noteOn(0.0f);
    for (int i = 0; i < 100; ++i)
        l.advance(10.0f, 480, sr, LfoMode::Env); // 1 s at 10 Hz
    CHECK(l.getPhase() == 1.0f);
}

TEST_CASE("Free synced LFO locks to the host position", "[mod][lfo][sync]")
{
    Rig rig;
    rig.params[lfoParam(0, LfoField::Mode)] = 2.0f;
    rig.params[lfoParam(0, LfoField::Sync)] = 1.0f;
    rig.params[lfoParam(0, LfoField::SyncDiv)] = 3.0f; // 1 bar = 4 beats
    SynthEngine::Transport t;
    t.bpm = 120.0;
    t.ppqAtBlockStart = 6.0; // 1.5 bars in
    t.playing = true;
    rig.engine.setTransport(t);
    rig.run(16);
    CHECK_THAT(rig.engine.getLiveLfoPhase(0), WithinAbs(0.5, 0.01));
}

TEST_CASE("Live modulation values are published for the UI", "[mod][ui]")
{
    Rig rig;
    rig.params[macroParam(0)] = 1.0f;
    setSlot(rig.params, 0, ModSource::Macro1, P::OscAWtPos, 0.3f);
    juce::MidiBuffer midi;
    midi.addEvent(juce::MidiMessage::noteOn(1, 60, 1.0f), 0);
    rig.run(128, midi);
    CHECK_THAT(rig.engine.getLiveModValue(modDestinationIndex(P::OscAWtPos)), WithinAbs(0.3, 1e-3));
    CHECK(rig.engine.getLiveModValue(modDestinationIndex(P::OscBWtPos)) == -1.0f);
    CHECK_THAT(rig.engine.getLiveSourceValue(ModSource::Macro1), WithinAbs(1.0, 1e-4));
}

TEST_CASE("Modulating envelope times from velocity works at note-on", "[mod][engine]")
{
    Rig rig;
    rig.params[envParam(0, EnvField::Attack)] = 0.0f;
    setSlot(rig.params, 0, ModSource::Velocity, envParam(0, EnvField::Attack), 0.5f);
    juce::MidiBuffer midi;
    midi.addEvent(juce::MidiMessage::noteOn(1, 60, 1.0f), 0);
    rig.run(64, midi);
    CHECK(rig.engine.getNewestVoice()->getModulatedParams()[envParam(0, EnvField::Attack)] > 100.0f);
    CHECK(rig.engine.getNewestVoice()->getLevel() < 0.05f); // slow attack actually applied
}

TEST_CASE("LFO shapes are saved with the plugin state", "[mod][lfo][state]")
{
    NamiProcessor a;
    auto shape = LfoShape::square();
    shape.points[1].y = 0.8f;
    a.setLfoShape(2, shape);
    juce::MemoryBlock blob;
    a.getStateInformation(blob);

    NamiProcessor b;
    b.setStateInformation(blob.getData(), static_cast<int>(blob.getSize()));
    auto expected = shape;
    expected.sanitise();
    CHECK(b.getLfoShape(2) == expected);
}
