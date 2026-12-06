#include "TestHelpers.h"
#include "dsp/fx/DelayReverb.h"
#include "dsp/fx/Distortion.h"
#include "dsp/fx/Dynamics.h"
#include "dsp/fx/FxChain.h"
#include "dsp/fx/ModulationFx.h"
#include "plugin/PluginProcessor.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/generators/catch_generators_range.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

using namespace nami;
using namespace nami::dsp;
using namespace nami::dsp::fx;
using namespace nami::test;
using Catch::Matchers::WithinAbs;

namespace
{
constexpr double sr = 48000.0;

ParamValues fxDefaults()
{
    ParamValues p;
    p.setDefaults();
    return p;
}

/** Runs an effect over stereo buffers in blocks of `block` samples. */
void run(Effect& fx, std::vector<float>& l, std::vector<float>& r, const ParamValues& p, int block = 128,
         double bpm = 120.0)
{
    FxContext ctx { sr, bpm };
    for (size_t pos = 0; pos < l.size(); pos += static_cast<size_t>(block))
    {
        const int n = static_cast<int>(std::min(static_cast<size_t>(block), l.size() - pos));
        fx.process(l.data() + pos, r.data() + pos, n, p, ctx);
    }
}

std::vector<float> sine(double hz, double seconds, float amp = 1.0f)
{
    std::vector<float> x(static_cast<size_t>(seconds * sr));
    for (size_t i = 0; i < x.size(); ++i)
        x[i] = amp * static_cast<float>(std::sin(2.0 * 3.14159265358979 * hz * static_cast<double>(i) / sr));
    return x;
}

float rmsDb(const std::vector<float>& x, size_t from, size_t to)
{
    double e = 0.0;
    for (size_t i = from; i < to; ++i)
        e += static_cast<double>(x[i]) * x[i];
    return static_cast<float>(10.0 * std::log10(e / static_cast<double>(to - from) + 1e-30));
}

std::unique_ptr<Effect> makeEffect(FxType t)
{
    switch (t)
    {
    case FxType::Distortion: return std::make_unique<Distortion>();
    case FxType::Chorus: return std::make_unique<Chorus>();
    case FxType::Phaser: return std::make_unique<Phaser>();
    case FxType::Flanger: return std::make_unique<Flanger>();
    case FxType::Delay: return std::make_unique<Delay>();
    case FxType::Reverb: return std::make_unique<Reverb>();
    case FxType::Compressor: return std::make_unique<Compressor>();
    case FxType::Eq: return std::make_unique<Equalizer>();
    default: return std::make_unique<FilterFx>();
    }
}

/** Parameters owned by an effect (by id prefix). */
std::vector<P> paramsOf(FxType t)
{
    static const char* prefixes[] = { "dist_", "chorus_", "phaser_", "flanger_", "delay_",
                                       "reverb_", "comp_", "eq_", "ffx_" };
    std::vector<P> out;
    for (int i = 0; i < kNumParams; ++i)
        if (paramSpec(i).id.startsWith(prefixes[static_cast<int>(t)]))
            out.push_back(static_cast<P>(i));
    return out;
}
} // namespace

TEST_CASE("FX order packing", "[fx]")
{
    const FxOrder o { 5, 3, 1, 0, 8, 7, 6, 2, 4 };
    CHECK(unpackFxOrder(packFxOrder(o)) == o);
    CHECK(isValidFxOrder(kDefaultFxOrder));
    CHECK_FALSE(isValidFxOrder(FxOrder { 0, 0, 1, 2, 3, 4, 5, 6, 7 }));
    CHECK(unpackFxOrder(0) == kDefaultFxOrder); // invalid -> default
}

TEST_CASE("Every effect stays finite and bounded under random settings", "[fx][stability]")
{
    const auto type = static_cast<FxType>(GENERATE(range(0, kNumFx)));
    INFO(fxName(type));
    auto fx = makeEffect(type);
    fx->prepare(sr);
    Random rng { 0xBEEFu + static_cast<uint32_t>(type) };
    auto p = fxDefaults();

    std::vector<float> l(static_cast<size_t>(sr * 8)), r(l.size());
    for (size_t i = 0; i < l.size(); ++i)
    {
        l[i] = rng.nextBipolar();
        r[i] = rng.nextBipolar();
    }
    // New random settings every 0.5 s, including extremes (feedback 100 %, max resonance...).
    for (size_t pos = 0; pos < l.size(); pos += static_cast<size_t>(sr / 2))
    {
        for (auto param : paramsOf(type))
        {
            const auto range = paramRange(param);
            const float u = rng.nextFloat();
            p[param] = range.convertFrom0to1(u < 0.2f ? 1.0f : (u < 0.3f ? 0.0f : rng.nextFloat()));
        }
        FxContext ctx { sr, 60.0 + 120.0 * static_cast<double>(rng.nextFloat()) };
        for (size_t k = pos; k < std::min(l.size(), pos + static_cast<size_t>(sr / 2)); k += 128)
        {
            const int n = static_cast<int>(std::min<size_t>(128, l.size() - k));
            fx->process(l.data() + k, r.data() + k, n, p, ctx);
        }
    }
    CHECK(allFinite(l));
    CHECK(allFinite(r));
    const float peak = std::max(peakAbs(l), peakAbs(r));
    INFO("peak " << peak);
    CHECK(peak < 100.0f); // 3 x +18 dB EQ boosts or +24 dB makeup on full-scale noise are legit, blow-ups are not
}

TEST_CASE("Every effect decays to silence without denormals or DC", "[fx][stability]")
{
    const auto type = static_cast<FxType>(GENERATE(range(0, kNumFx)));
    INFO(fxName(type));
    auto fx = makeEffect(type);
    fx->prepare(sr);
    auto p = fxDefaults();
    p[P::ReverbDecay] = 1.0f;
    p[P::DelayFeedback] = 0.5f;

    // 0.2 s of noise, then 12 s of silence.
    std::vector<float> l(static_cast<size_t>(sr * 12.2)), r(l.size());
    Random rng { 99u };
    for (size_t i = 0; i < static_cast<size_t>(sr * 0.2); ++i)
        l[i] = r[i] = rng.nextBipolar();
    run(*fx, l, r, p);
    const size_t tail = l.size() - static_cast<size_t>(sr * 0.5);
    const float tailPeak = std::max(peakAbs({ l.begin() + static_cast<long>(tail), l.end() }),
                                    peakAbs({ r.begin() + static_cast<long>(tail), r.end() }));
    INFO("tail peak " << tailPeak);
    CHECK(tailPeak < 1.0e-4f);
    for (size_t i = tail; i < l.size(); ++i)
        if (l[i] != 0.0f && std::abs(l[i]) < std::numeric_limits<float>::min())
            FAIL("denormal in the tail");
}

TEST_CASE("Mix at zero is a transparent bypass", "[fx]")
{
    const auto type = static_cast<FxType>(GENERATE(range(0, kNumFx)));
    INFO(fxName(type));
    auto fx = makeEffect(type);
    fx->prepare(sr);
    auto p = fxDefaults();
    for (auto param : paramsOf(type))
        if (paramSpec(static_cast<int>(param)).id.endsWith("_mix"))
            p[param] = 0.0f;
    auto l = sine(440.0, 0.5, 0.5f), r = sine(660.0, 0.5, 0.5f);
    const auto dl = l, dr = r;
    run(*fx, l, r, p);
    float worst = 0.0f;
    for (size_t i = 0; i < l.size(); ++i)
        worst = std::max({ worst, std::abs(l[i] - dl[i]), std::abs(r[i] - dr[i]) });
    CHECK(worst < 1.0e-5f);
}

TEST_CASE("Oversampled distortion keeps aliasing low", "[fx][dist][aliasing]")
{
    const auto model = GENERATE(DistModel::Tube, DistModel::SoftClip, DistModel::Diode);
    Distortion d;
    d.prepare(sr);
    auto p = fxDefaults();
    p[P::DistModel] = static_cast<float>(model);
    p[P::DistDrive] = 0.5f; // +18 dB into the shaper
    const double f0 = 3517.0;
    auto l = sine(f0, 2.0, 0.5f), r = l;
    run(d, l, r, p);
    std::vector<float> steady(l.begin() + 24000, l.end());
    const auto rep = analyseAliasing(steady, sr, f0);
    INFO("model " << static_cast<int>(model) << " worst spur " << rep.worstSpurDb << " dB at " << rep.worstSpurHz);
    CHECK(rep.worstSpurDb < -60.0f);
}

TEST_CASE("Distortion shapes are odd/bounded as expected", "[fx][dist]")
{
    for (auto m : { DistModel::SoftClip, DistModel::HardClip, DistModel::Fold })
        CHECK_THAT(Distortion::shape(m, 0.3f), WithinAbs(-Distortion::shape(m, -0.3f), 1e-6));
    CHECK(std::abs(Distortion::shape(DistModel::HardClip, 10.0f)) <= 1.0f);
    CHECK(std::abs(Distortion::shape(DistModel::SoftClip, 100.0f)) <= 1.01f);
    CHECK(Distortion::shape(DistModel::Tube, 0.0f) == 0.0f);
}

TEST_CASE("Synced delay echoes on the beat, ping-pong alternates sides", "[fx][delay]")
{
    Delay d;
    d.prepare(sr);
    auto p = fxDefaults();
    p[P::DelaySync] = 1.0f;
    p[P::DelayDiv] = 7.0f; // 1/4 -> 500 ms at 120 bpm
    p[P::DelayFeedback] = 0.5f;
    p[P::DelayMix] = 1.0f;
    p[P::DelayTone] = 20000.0f;
    p[P::DelayPingPong] = 1.0f;
    std::vector<float> l(static_cast<size_t>(sr * 1.6)), r(l.size());
    l[0] = r[0] = 1.0f;
    run(d, l, r, p);
    auto argmax = [](const std::vector<float>& x, size_t from, size_t to) {
        size_t best = from;
        for (size_t i = from; i < to; ++i)
            if (std::abs(x[i]) > std::abs(x[best]))
                best = i;
        return best;
    };
    const size_t first = argmax(l, 100, 36000);
    CHECK(std::abs(static_cast<long>(first) - 24000) <= 2);
    CHECK(peakAbs({ r.begin() + 100, r.begin() + 36000 }) < 1.0e-3f);     // first echo left only
    const size_t second = argmax(r, 36000, 60000);
    CHECK(std::abs(static_cast<long>(second) - 48000) <= 2);              // second echo right
    CHECK_THAT(Delay::delayMs(p, 90.0), WithinAbs(666.667, 0.01));
}

TEST_CASE("Reverb decay follows the decay time and is stereo", "[fx][reverb]")
{
    Reverb rv;
    rv.prepare(sr);
    auto p = fxDefaults();
    p[P::ReverbMix] = 1.0f;
    p[P::ReverbDecay] = 1.0f;
    p[P::ReverbPreDelay] = 0.0f;
    p[P::ReverbDamping] = 0.0f;
    std::vector<float> l(static_cast<size_t>(sr * 2.5)), r(l.size());
    Random rng { 7u };
    for (size_t i = 0; i < 480; ++i)
        l[i] = r[i] = rng.nextBipolar();
    run(rv, l, r, p);
    const float early = rmsDb(l, static_cast<size_t>(sr * 0.15), static_cast<size_t>(sr * 0.25));
    const float late = rmsDb(l, static_cast<size_t>(sr * 1.15), static_cast<size_t>(sr * 1.25));
    INFO("drop over 1 s: " << early - late << " dB");
    CHECK(early - late > 45.0f);
    CHECK(early - late < 75.0f);

    double corr = 0, el = 0, er = 0;
    for (size_t i = static_cast<size_t>(sr * 0.1); i < static_cast<size_t>(sr * 0.5); ++i)
    {
        corr += static_cast<double>(l[i]) * r[i];
        el += static_cast<double>(l[i]) * l[i];
        er += static_cast<double>(r[i]) * r[i];
    }
    const double rho = corr / std::sqrt(el * er);
    INFO("L/R correlation " << rho);
    CHECK(std::abs(rho) < 0.7);
}

TEST_CASE("Compressor follows its static curve", "[fx][comp]")
{
    CHECK(compressorGainDb(-40.0f, -20.0f, 4.0f, 6.0f) == 0.0f);
    CHECK_THAT(compressorGainDb(0.0f, -20.0f, 4.0f, 6.0f), WithinAbs(-15.0, 1e-4));

    Compressor c;
    c.prepare(sr);
    auto p = fxDefaults();
    p[P::CompThreshold] = -20.0f;
    p[P::CompRatio] = 4.0f;
    auto l = sine(1000.0, 1.0, 1.0f), r = l; // peak 0 dBFS
    run(c, l, r, p);
    // Peak detector: steady state ~ -15 dB of gain => peak ~0.178
    const float peak = peakAbs({ l.begin() + 36000, l.end() });
    INFO("peak " << peak);
    CHECK_THAT(peak, WithinAbs(0.178, 0.02));
}

TEST_CASE("OTT lifts quiet signals and tames loud ones", "[fx][comp][ott]")
{
    auto measure = [](float amp) {
        Compressor c;
        c.prepare(sr);
        auto p = fxDefaults();
        p[P::CompMode] = 1.0f;
        p[P::CompDepth] = 1.0f;
        p[P::CompThreshold] = -18.0f;
        auto l = sine(800.0, 1.0, amp), r = l;
        run(c, l, r, p);
        return rmsDb(l, 36000, 48000) - 20.0f * std::log10(amp / std::sqrt(2.0f));
    };
    const float quietGain = measure(0.003f); // ~ -50 dBFS
    const float loudGain = measure(1.0f);
    INFO("quiet " << quietGain << " dB, loud " << loudGain << " dB");
    CHECK(quietGain > 6.0f);
    CHECK(loudGain < -6.0f);
}

TEST_CASE("OTT crossover is transparent at zero depth", "[fx][comp][ott]")
{
    Compressor c;
    c.prepare(sr);
    auto p = fxDefaults();
    p[P::CompMode] = 1.0f;
    p[P::CompDepth] = 0.0f;
    for (double hz : { 60.0, 1000.0, 8000.0 })
    {
        c.reset();
        auto l = sine(hz, 0.5, 0.5f), r = l;
        run(c, l, r, p);
        const float gain = rmsDb(l, 12000, 24000) - rmsDb(sine(hz, 0.5, 0.5f), 12000, 24000);
        INFO(hz << " Hz gain " << gain);
        CHECK(std::abs(gain) < 0.1f);
    }
}

TEST_CASE("EQ bands apply their gain", "[fx][eq]")
{
    auto gainAt = [](double hz, const ParamValues& p) {
        Equalizer eq;
        eq.prepare(sr);
        auto l = sine(hz, 0.5, 0.25f), r = l;
        run(eq, l, r, p);
        return rmsDb(l, 12000, 24000) - rmsDb(sine(hz, 0.5, 0.25f), 12000, 24000);
    };
    auto p = fxDefaults();
    p[P::EqLowGain] = 12.0f;
    p[P::EqLowFreq] = 200.0f;
    p[P::EqMidGain] = -9.0f;
    p[P::EqMidFreq] = 2000.0f;
    p[P::EqHighGain] = 6.0f;
    p[P::EqHighFreq] = 10000.0f;
    CHECK_THAT(gainAt(30.0, p), WithinAbs(12.0, 0.5));
    CHECK_THAT(gainAt(2000.0, p), WithinAbs(-9.0, 0.5));
    CHECK_THAT(gainAt(19000.0, p), WithinAbs(6.0, 0.7));
}

TEST_CASE("Modulation effects actually modulate", "[fx]")
{
    for (auto type : { FxType::Chorus, FxType::Flanger, FxType::Phaser })
    {
        INFO(fxName(type));
        auto fx = makeEffect(type);
        fx->prepare(sr);
        auto p = fxDefaults();
        p[P::ChorusMix] = p[P::FlangerMix] = p[P::PhaserMix] = 1.0f;
        p[P::ChorusRate] = p[P::FlangerRate] = p[P::PhaserRate] = 2.0f;
        Random rng { 3u };
        std::vector<float> l(static_cast<size_t>(sr)), r(l.size());
        for (size_t i = 0; i < l.size(); ++i)
            l[i] = r[i] = rng.nextBipolar() * 0.3f;
        run(*fx, l, r, p);
        // Notches move: the short-term spectrum differs between the two LFO halves (comb / notch positions).
        const auto a = magnitudeSpectrum({ l.begin() + 12000, l.begin() + 12000 + 4096 }, 12);
        const auto b = magnitudeSpectrum({ l.begin() + 24000, l.begin() + 24000 + 4096 }, 12);
        double diff = 0, tot = 0;
        for (size_t k = 10; k < a.size(); ++k)
        {
            diff += std::abs(a[k] - b[k]);
            tot += a[k];
        }
        CHECK(diff / tot > 0.1);
        CHECK(std::abs(mean(l)) < 0.01);
    }
}

TEST_CASE("Chain honours enable flags and order", "[fx][chain]")
{
    FxChain chain;
    chain.prepare(sr);
    auto p = fxDefaults();
    std::vector<float> l = sine(440.0, 0.1, 0.5f), r = l;
    const auto dry = l;
    chain.process(l.data(), r.data(), static_cast<int>(l.size()), p, 120.0);
    CHECK(l == dry); // everything off by default

    // Order matters: hard clip then -12 dB EQ vs -12 dB EQ then hard clip.
    p[P::DistOn] = 1.0f;
    p[P::DistModel] = static_cast<float>(DistModel::HardClip);
    p[P::DistDrive] = 0.0f;
    p[P::EqOn] = 1.0f;
    p[P::EqLowGain] = p[P::EqMidGain] = p[P::EqHighGain] = 0.0f;
    auto render = [&](const FxOrder& order) {
        FxChain c;
        c.prepare(sr);
        c.setOrder(order);
        auto x = sine(440.0, 0.2, 0.5f), y = x;
        auto q = p;
        q[P::DistDrive] = 0.5f;
        q[P::EqMidGain] = -12.0f;
        q[P::EqMidFreq] = 440.0f;
        q[P::EqMidQ] = 0.3f;
        c.process(x.data(), y.data(), static_cast<int>(x.size()), q, 120.0);
        return peakAbs({ x.begin() + 4800, x.end() });
    };
    const float distFirst = render({ 0, 7, 1, 2, 3, 4, 5, 6, 8 });
    const float eqFirst = render({ 7, 0, 1, 2, 3, 4, 5, 6, 8 });
    INFO("dist->eq " << distFirst << " eq->dist " << eqFirst);
    CHECK(std::abs(distFirst - eqFirst) > 0.02f);
}

TEST_CASE("FX parameters are modulation destinations", "[fx][mod]")
{
    SynthEngine engine;
    engine.prepare(sr, 256);
    auto p = fxDefaults();
    p[P::ReverbMix] = 0.1f;
    p[macroParam(1)] = 1.0f;
    p[modParam(0, ModField::Source)] = static_cast<float>(ModSource::Macro2);
    p[modParam(0, ModField::Dest)] = static_cast<float>(modDestinationIndex(P::ReverbMix));
    p[modParam(0, ModField::Amount)] = 0.5f;
    std::vector<float> l(256), r(256);
    engine.process(l.data(), r.data(), 256, {}, p); // no voice: global sources drive the FX
    ParamValues fxp;
    engine.computeFxParams(fxp);
    CHECK_THAT(fxp[P::ReverbMix], WithinAbs(0.6, 1e-4));
}

TEST_CASE("Processor persists the FX order and runs effects", "[fx][state]")
{
    NamiProcessor a;
    const FxOrder o { 5, 4, 3, 2, 1, 0, 8, 7, 6 };
    a.setFxOrder(o);
    juce::MemoryBlock blob;
    a.getStateInformation(blob);
    NamiProcessor b;
    b.setStateInformation(blob.getData(), static_cast<int>(blob.getSize()));
    CHECK(b.getFxOrder() == o);

    // Delay tail is audible after a note is released and voices are gone.
    b.getState().getParameter("delay_on")->setValueNotifyingHost(1.0f);
    b.getState().getParameter("delay_mix")->setValueNotifyingHost(1.0f);
    b.prepareToPlay(sr, 512);
    juce::AudioBuffer<float> buf(2, 512);
    juce::MidiBuffer midi;
    midi.addEvent(juce::MidiMessage::noteOn(1, 60, 1.0f), 0);
    midi.addEvent(juce::MidiMessage::noteOff(1, 60), 256);
    b.processBlock(buf, midi);
    float tail = 0.0f;
    for (int k = 0; k < 100; ++k) // ~1 s; the 3/16 echo lands at 375 ms
    {
        midi.clear();
        b.processBlock(buf, midi);
        if (k > 10)
            tail = std::max(tail, buf.getMagnitude(0, 512));
    }
    CHECK(b.getEngine().getNumActiveVoices() == 0);
    CHECK(tail > 1.0e-3f);
}
