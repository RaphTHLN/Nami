#include "TestHelpers.h"
#include "dsp/RealtimeHandoff.h"
#include "dsp/WavetableFactory.h"
#include "dsp/WavetableOscillator.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

using namespace nami;
using namespace nami::dsp;
using Catch::Matchers::WithinAbs;

namespace
{
/** Highest-energy bin index above `maxHarmonic` in a frame, relative to the peak (dB). */
float energyAboveHarmonicDb(const float* frame, int maxHarmonic)
{
    constexpr int N = Wavetable::kSize;
    std::vector<float> buf(2 * N, 0.0f);
    std::copy(frame, frame + N, buf.begin());
    juce::dsp::FFT fft(Wavetable::kSizeLog2);
    fft.performFrequencyOnlyForwardTransform(buf.data(), true);
    float peak = 1.0e-30f, above = 1.0e-30f;
    for (int k = 1; k <= N / 2; ++k)
    {
        peak = std::max(peak, buf[static_cast<size_t>(k)]);
        if (k > maxHarmonic)
            above = std::max(above, buf[static_cast<size_t>(k)]);
    }
    return 20.0f * std::log10(above / peak);
}

std::vector<float> renderOsc(WavetableOscillator& osc, WavetableOscillator::Settings s, int numSamples)
{
    std::vector<float> l(static_cast<size_t>(numSamples), 0.0f), r(static_cast<size_t>(numSamples), 0.0f);
    for (int pos = 0; pos < numSamples; pos += kControlRate)
        osc.render(s, l.data() + pos, r.data() + pos, nullptr, std::min(kControlRate, numSamples - pos));
    return l;
}
} // namespace

TEST_CASE("Mip levels are band-limited to one octave each", "[dsp][wavetable]")
{
    // A naive (non band-limited) saw: worst case for the builder.
    std::vector<float> saw(Wavetable::kSize);
    for (int i = 0; i < Wavetable::kSize; ++i)
        saw[static_cast<size_t>(i)] = 2.0f * static_cast<float>(i) / Wavetable::kSize - 1.0f;
    auto table = WavetableBuilder::build("saw", saw.data(), 1);
    REQUIRE(table != nullptr);

    for (int mip = 0; mip < Wavetable::kNumMips; ++mip)
    {
        INFO("mip " << mip);
        CHECK(energyAboveHarmonicDb(table->frame(mip, 0), Wavetable::harmonicsInMip(mip)) < -100.0f);
    }
    // Wrap-around padding for the cubic reader.
    const float* f = table->frame(3, 0);
    CHECK(f[-1] == f[Wavetable::kSize - 1]);
    CHECK(f[Wavetable::kSize] == f[0]);
    CHECK(f[Wavetable::kSize + 2] == f[2]);
}

TEST_CASE("Builder output is normalised and DC-free", "[dsp][wavetable]")
{
    std::vector<float> dcSine(Wavetable::kSize);
    for (int i = 0; i < Wavetable::kSize; ++i)
        dcSine[static_cast<size_t>(i)] = 0.5f + 0.25f * std::sin(kTwoPi * static_cast<float>(i) / Wavetable::kSize);
    auto t = WavetableBuilder::build("dc", dcSine.data(), 1);
    std::vector<float> f(t->frame(0, 0), t->frame(0, 0) + Wavetable::kSize);
    CHECK_THAT(test::peakAbs(f), WithinAbs(1.0, 1e-4));
    CHECK(std::abs(test::mean(f)) < 1e-5);
}

TEST_CASE("Audio import slices into 2048-sample frames", "[dsp][wavetable]")
{
    std::vector<float> audio(Wavetable::kSize * 3 + 100, 0.1f);
    auto t = WavetableBuilder::fromAudio("x", audio.data(), static_cast<int>(audio.size()));
    REQUIRE(t != nullptr);
    CHECK(t->getNumFrames() == 3);

    std::vector<float> shortCycle(600);
    for (size_t i = 0; i < shortCycle.size(); ++i)
        shortCycle[i] = std::sin(kTwoPi * static_cast<float>(i) / 600.0f);
    auto s = WavetableBuilder::fromAudio("short", shortCycle.data(), 600);
    REQUIRE(s != nullptr);
    CHECK(s->getNumFrames() == 1);
    CHECK(energyAboveHarmonicDb(s->frame(0, 0), 1) < -40.0f); // still essentially a sine
}

TEST_CASE("All factory tables build and are sane", "[dsp][wavetable][factory]")
{
    const auto names = WavetableFactory::getNames();
    REQUIRE(names.size() == WavetableFactory::kNumFactoryTables);
    for (int i = 0; i < WavetableFactory::kNumFactoryTables; ++i)
    {
        INFO(names[i]);
        auto t = WavetableFactory::get(i);
        REQUIRE(t != nullptr);
        CHECK(t->getNumFrames() == WavetableFactory::kFramesPerTable);
        for (int f : { 0, t->getNumFrames() / 2, t->getNumFrames() - 1 })
        {
            std::vector<float> fr(t->frame(0, f), t->frame(0, f) + Wavetable::kSize);
            CHECK(test::allFinite(fr));
            CHECK(test::peakAbs(fr) <= 1.0001f);
            CHECK(test::peakAbs(fr) > 0.05f);
            CHECK(std::abs(test::mean(fr)) < 1e-4);
        }
        CHECK(WavetableFactory::get(i) == t); // cached
    }
}

TEST_CASE("Oscillator output is alias-free across the keyboard", "[dsp][oscillator][aliasing]")
{
    constexpr double sr = 48000.0;
    auto table = WavetableFactory::get(0); // Basic Shapes, saw frame at 2/3
    WavetableOscillator osc;
    osc.prepare(sr);
    osc.setTable(table.get());
    Random rng(1);
    osc.resetPhases(0.0f, 0.0f, rng);

    const int note = GENERATE(36, 60, 72, 84, 96, 103, 108, 115);
    WavetableOscillator::Settings s;
    s.increment = midiNoteToHz(static_cast<float>(note)) / static_cast<float>(sr);
    s.framePos = 2.0f / 3.0f;

    const auto out = renderOsc(osc, s, 1 << 16);
    const auto report = test::analyseAliasing(out, sr, midiNoteToHz(static_cast<float>(note)));
    INFO("note " << note << ": worst spur " << report.worstSpurDb << " dB at " << report.worstSpurHz << " Hz");
    CHECK(report.worstSpurDb < -90.0f);
}

TEST_CASE("Aliasing analysis detects a naive saw (test sensitivity)", "[dsp][aliasing]")
{
    constexpr double sr = 48000.0;
    const double f0 = midiNoteToHz(96);
    std::vector<float> naive(1 << 16);
    double ph = 0.0;
    for (auto& v : naive)
    {
        v = static_cast<float>(2.0 * ph - 1.0);
        ph += f0 / sr;
        ph -= std::floor(ph);
    }
    const auto r = test::analyseAliasing(naive, sr, f0);
    INFO("naive worst spur " << r.worstSpurDb);
    CHECK(r.worstSpurDb > -40.0f);
}

TEST_CASE("Unison voices stay alias-free and centred", "[dsp][oscillator][unison]")
{
    constexpr double sr = 48000.0;
    auto table = WavetableFactory::get(0);
    WavetableOscillator osc;
    osc.prepare(sr);
    osc.setTable(table.get());
    Random rng(7);
    osc.resetPhases(0.0f, 1.0f, rng);

    WavetableOscillator::Settings s;
    s.increment = midiNoteToHz(84.0f) / static_cast<float>(sr);
    s.framePos = 2.0f / 3.0f;
    s.unison = 7;
    s.detuneSemis = 0.3f;
    const auto out = renderOsc(osc, s, 48000);
    CHECK(test::allFinite(out));
    CHECK(std::abs(test::mean(out)) < 1e-3);
    CHECK(test::peakAbs(out) < 3.0f);
}

TEST_CASE("RealtimeHandoff frees old objects only after acknowledgement", "[dsp][realtime]")
{
    RealtimeHandoff<int> h;
    h.publish(std::make_shared<const int>(1));
    CHECK(*h.acquire() == 1);
    h.publish(std::make_shared<const int>(2));
    h.publish(std::make_shared<const int>(3));
    h.collectGarbage();
    CHECK(h.numRetainedForTesting() == 3); // audio still acknowledges generation 1
    CHECK(*h.acquire() == 3);
    h.collectGarbage();
    CHECK(h.numRetainedForTesting() == 1);
    CHECK(*h.get() == 3);
}
