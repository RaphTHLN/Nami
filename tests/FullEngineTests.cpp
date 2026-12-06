#include "TestHelpers.h"
#include "dsp/Noise.h"
#include "dsp/WavetableFactory.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/generators/catch_generators_range.hpp>

using namespace nami;
using namespace nami::dsp;

namespace
{
constexpr double sr = 48000.0;

struct Rig
{
    SynthEngine engine;
    ParamValues params;
    WavetablePtr tableA = WavetableFactory::get(0), tableB = WavetableFactory::get(0);
    WavetablePtr sub = WavetableFactory::getSubTable();

    Rig()
    {
        params.setDefaults();
        params[P::OscAPhaseRand] = 0.0f;
        params[envParam(0, EnvField::Attack)] = 0.0f;
        engine.prepare(sr, 512);
        engine.setTable(0, tableA.get());
        engine.setTable(1, tableB.get());
        engine.setSubTable(sub.get());
    }

    /** Holds one note and returns `seconds` of the left channel (and right in `right`). */
    std::vector<float> play(int note, double seconds, std::vector<float>* right = nullptr)
    {
        std::vector<float> l, r;
        test::renderEngine(engine, params, sr, seconds, l, r, [note](int block, int, juce::MidiBuffer& midi) {
            if (block == 0)
                midi.addEvent(juce::MidiMessage::noteOn(1, note, 1.0f), 0);
        });
        if (right != nullptr)
            *right = r;
        return l;
    }
};

int peakBin(const std::vector<float>& x, int order)
{
    const auto mag = test::magnitudeSpectrum(x, order);
    return static_cast<int>(std::max_element(mag.begin() + 1, mag.end()) - mag.begin());
}
} // namespace

TEST_CASE("Every warp mode is finite, bounded and audible", "[dsp][oscillator][warp]")
{
    const int mode = GENERATE(range(1, static_cast<int>(WarpMode::Count)));
    Rig rig;
    rig.params[P::OscAWarpMode] = static_cast<float>(mode);
    rig.params[P::OscAWarpAmount] = 0.7f;
    rig.params[P::OscAWtPos] = 0.0f; // sine: every warp audibly changes it
    const auto warped = rig.play(57, 0.5);

    Rig plain;
    plain.params[P::OscAWtPos] = 0.0f;
    const auto dry = plain.play(57, 0.5);

    double diff = 0.0;
    for (size_t i = 0; i < warped.size(); ++i)
        diff += std::abs(warped[i] - dry[i]);
    INFO("warp mode " << mode);
    CHECK(test::allFinite(warped));
    CHECK(test::peakAbs(warped) < 4.0f);
    CHECK(test::peakAbs(warped) > 0.05f);
    if (mode != static_cast<int>(WarpMode::Fm) && mode != static_cast<int>(WarpMode::Rm))
        CHECK(diff / static_cast<double>(warped.size()) > 1e-3); // FM/RM need an active B (tested below)
}

TEST_CASE("FM from oscillator B works even when B is muted", "[dsp][oscillator][warp]")
{
    Rig rig;
    rig.params[P::OscAWtPos] = 0.0f;
    rig.params[P::OscAWarpMode] = static_cast<float>(WarpMode::Fm);
    rig.params[P::OscAWarpAmount] = 0.5f;
    rig.params[P::OscBOn] = 0.0f;
    rig.params[P::OscBSemi] = 12.0f;
    const auto withFm = rig.play(57, 1.6);

    Rig ref;
    ref.params[P::OscAWtPos] = 0.0f;
    const auto plain = ref.play(57, 1.6);

    // A pure sine has one dominant partial; FM spreads energy into sidebands.
    auto sidebandRatio = [](const std::vector<float>& x) {
        const std::vector<float> seg(x.begin() + 4800, x.begin() + 4800 + 65536);
        const auto mag = test::magnitudeSpectrum(seg, 16);
        double total = 0.0, peak = 0.0;
        for (float m : mag)
        {
            total += static_cast<double>(m) * m;
            peak = std::max(peak, static_cast<double>(m) * m);
        }
        return peak / total;
    };
    CHECK(sidebandRatio(plain) > 0.15);
    CHECK(sidebandRatio(withFm) < sidebandRatio(plain) * 0.8);
}

TEST_CASE("Sub oscillator plays one and two octaves down", "[dsp][sub]")
{
    for (int octave : { 0, 1 })
    {
        Rig rig;
        rig.params[P::OscAOn] = 0.0f;
        rig.params[P::SubOn] = 1.0f;
        rig.params[P::SubOctave] = static_cast<float>(octave);
        const auto out = rig.play(69, 1.5);
        const std::vector<float> seg(out.begin() + 4800, out.begin() + 4800 + 65536);
        const double hz = peakBin(seg, 16) * sr / 65536.0;
        const double expected = 440.0 / (octave == 0 ? 2.0 : 4.0);
        INFO("octave " << octave << " peak " << hz);
        CHECK(std::abs(hz - expected) < 2.0);
    }
}

TEST_CASE("Noise types are zero-mean and reasonably levelled", "[dsp][noise]")
{
    const int type = GENERATE(range(0, static_cast<int>(NoiseType::Count)));
    NoiseGenerator g;
    g.prepare(sr);
    g.reset(99u);
    std::vector<float> x(static_cast<size_t>(sr * 4));
    for (size_t pos = 0; pos < x.size(); pos += 256)
        g.render(static_cast<NoiseType>(type), x.data() + pos, 256);
    double e = 0.0;
    for (float v : x)
        e += static_cast<double>(v) * v;
    const double rms = std::sqrt(e / static_cast<double>(x.size()));
    INFO("type " << type << " rms " << rms << " mean " << test::mean(x));
    CHECK(test::allFinite(x));
    CHECK(std::abs(test::mean(x)) < 0.03);
    CHECK(rms > 0.02);
    CHECK(rms < 0.8);
}

TEST_CASE("Pink noise falls about 3 dB per octave", "[dsp][noise]")
{
    NoiseGenerator g;
    g.prepare(sr);
    g.reset(5u);
    std::vector<float> x(1 << 18);
    for (size_t pos = 0; pos < x.size(); pos += 256)
        g.render(NoiseType::Pink, x.data() + pos, 256);
    // Average band energy in [f, 2f) for two octaves a decade apart.
    const auto mag = test::magnitudeSpectrum(x, 18);
    const double binHz = sr / (1 << 18);
    auto band = [&](double f) {
        double e = 0.0;
        int n = 0;
        for (int b = static_cast<int>(f / binHz); b < static_cast<int>(2 * f / binHz); ++b, ++n)
            e += static_cast<double>(mag[static_cast<size_t>(b)]) * mag[static_cast<size_t>(b)];
        return e; // total energy in the octave
    };
    const double perOctaveDb = 10.0 * std::log10(band(200.0) / band(6400.0)) / 5.0;
    INFO("slope " << perOctaveDb << " dB/oct (energy per octave band)");
    // Pink = equal energy per octave => ~0 dB difference between whole-octave bands.
    CHECK(std::abs(perOctaveDb) < 1.0);
}

TEST_CASE("Unison spreads voices across the stereo field", "[dsp][unison]")
{
    Rig mono;
    std::vector<float> rMono;
    const auto lMono = mono.play(60, 0.3, &rMono);
    double d0 = 0.0;
    for (size_t i = 0; i < lMono.size(); ++i)
        d0 += std::abs(lMono[i] - rMono[i]);
    CHECK(d0 < 1e-3);

    Rig wide;
    wide.params[P::OscAUnison] = 7.0f;
    wide.params[P::OscASpread] = 1.0f;
    wide.params[P::OscAPhaseRand] = 1.0f;
    std::vector<float> rWide;
    const auto lWide = wide.play(60, 0.3, &rWide);
    double d1 = 0.0;
    for (size_t i = 0; i < lWide.size(); ++i)
        d1 += std::abs(lWide[i] - rWide[i]);
    CHECK(d1 / static_cast<double>(lWide.size()) > 0.02);
    CHECK(test::peakAbs(lWide) < 3.0f);
}

TEST_CASE("16-voice unison at 16 notes stays finite and bounded", "[dsp][unison][stability]")
{
    Rig rig;
    rig.params[P::Polyphony] = 16.0f;
    rig.params[P::OscAUnison] = 16.0f;
    rig.params[P::OscBOn] = 1.0f;
    rig.params[P::OscBUnison] = 16.0f;
    rig.params[P::OscADetune] = 1.0f;
    rig.params[P::OscAPhaseRand] = 1.0f;
    rig.params[P::FilterOn] = 1.0f;
    rig.params[P::FilterResonance] = 0.9f;
    std::vector<float> l, r;
    test::renderEngine(rig.engine, rig.params, sr, 1.0, l, r, [](int block, int, juce::MidiBuffer& midi) {
        if (block == 0)
            for (int n = 0; n < 16; ++n)
                midi.addEvent(juce::MidiMessage::noteOn(1, 30 + n * 5, 1.0f), n);
    });
    double e = 0.0;
    for (float v : l)
        e += static_cast<double>(v) * v;
    const double rms = std::sqrt(e / static_cast<double>(l.size()));
    INFO("peak " << test::peakAbs(l) << " rms " << rms << " mean " << test::mean(l));
    CHECK(test::allFinite(l));
    CHECK(test::peakAbs(l) < 100.0f);          // 16 notes x 2 osc x 16 voices into a resonant filter: no blow-up
    CHECK(std::abs(test::mean(l)) < 0.01 * rms); // no DC build-up
}

TEST_CASE("Routing: sources can bypass the filter", "[dsp][filter][routing]")
{
    Rig through;
    through.params[P::FilterOn] = 1.0f;
    through.params[P::FilterType] = static_cast<float>(FilterType::Lp24);
    through.params[P::FilterCutoff] = 20.0f;
    const auto filtered = through.play(81, 0.3);

    Rig bypass = Rig();
    bypass.params[P::FilterOn] = 1.0f;
    bypass.params[P::FilterType] = static_cast<float>(FilterType::Lp24);
    bypass.params[P::FilterCutoff] = 20.0f;
    bypass.params[P::OscAToFilter] = 0.0f;
    const auto direct = bypass.play(81, 0.3);

    const std::vector<float> a(filtered.begin() + 4800, filtered.end()), b(direct.begin() + 4800, direct.end());
    CHECK(test::peakAbs(a) < 0.01f);
    CHECK(test::peakAbs(b) > 0.2f);
}

TEST_CASE("Mono mode keeps a single voice and returns to held notes", "[dsp][voices][mono]")
{
    Rig rig;
    rig.params[P::VoiceMode] = 1.0f; // Mono
    std::vector<float> l(256), r(256);
    juce::MidiBuffer midi;
    midi.addEvent(juce::MidiMessage::noteOn(1, 60, 1.0f), 0);
    midi.addEvent(juce::MidiMessage::noteOn(1, 64, 1.0f), 10);
    midi.addEvent(juce::MidiMessage::noteOn(1, 67, 1.0f), 20);
    rig.engine.process(l.data(), r.data(), 256, midi, rig.params);
    CHECK(rig.engine.getNumSoundingNotes() == 1);
    CHECK(rig.engine.getNewestVoicePitch() == 67.0f);

    midi.clear();
    midi.addEvent(juce::MidiMessage::noteOff(1, 67), 0);
    rig.engine.process(l.data(), r.data(), 256, midi, rig.params);
    CHECK(rig.engine.getNumSoundingNotes() == 1);
    CHECK(rig.engine.getNewestVoicePitch() == 64.0f);
}

TEST_CASE("Legato glide moves pitch over the glide time", "[dsp][voices][glide]")
{
    Rig rig;
    rig.params[P::VoiceMode] = 2.0f;   // Legato
    rig.params[P::GlideTime] = 100.0f; // ms
    rig.params[P::GlideMode] = 1.0f;   // legato only
    std::vector<float> l(4096), r(4096);
    juce::MidiBuffer midi;
    midi.addEvent(juce::MidiMessage::noteOn(1, 60, 1.0f), 0);
    rig.engine.process(l.data(), r.data(), 480, midi, rig.params);
    CHECK(rig.engine.getNewestVoicePitch() == 60.0f); // first note: no glide

    midi.clear();
    midi.addEvent(juce::MidiMessage::noteOn(1, 72, 1.0f), 0);
    rig.engine.process(l.data(), r.data(), 2400, midi, rig.params); // 50 ms
    const float mid = rig.engine.getNewestVoicePitch();
    CHECK(mid > 63.0f);
    CHECK(mid < 69.0f);

    midi.clear();
    rig.engine.process(l.data(), r.data(), 3360, midi, rig.params); // +70 ms
    CHECK(rig.engine.getNewestVoicePitch() == 72.0f);
}

TEST_CASE("Legato-only glide does not glide between detached notes", "[dsp][voices][glide]")
{
    Rig rig;
    rig.params[P::GlideTime] = 200.0f;
    rig.params[P::GlideMode] = 1.0f;
    std::vector<float> l(256), r(256);
    juce::MidiBuffer midi;
    midi.addEvent(juce::MidiMessage::noteOn(1, 48, 1.0f), 0);
    midi.addEvent(juce::MidiMessage::noteOff(1, 48), 100);
    midi.addEvent(juce::MidiMessage::noteOn(1, 60, 1.0f), 200);
    rig.engine.process(l.data(), r.data(), 256, midi, rig.params);
    CHECK(rig.engine.getNewestVoicePitch() == 60.0f);
}
