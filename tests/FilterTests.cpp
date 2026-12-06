#include "TestHelpers.h"
#include "dsp/Filters.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/generators/catch_generators_range.hpp>

using namespace nami;
using namespace nami::dsp;

namespace
{
constexpr double sr = 48000.0;

/** Steady-state gain (dB) of the filter for a sine at `hz`. */
float gainAt(FilterType type, float cutoff, float reso, float hz)
{
    VoiceFilter f;
    f.prepare(sr);
    VoiceFilter::Settings s;
    s.type = type;
    s.cutoffHz = cutoff;
    s.resonance = reso;
    const int total = 48000;
    std::vector<float> l(static_cast<size_t>(total)), r(static_cast<size_t>(total));
    for (int i = 0; i < total; ++i)
        l[static_cast<size_t>(i)] = r[static_cast<size_t>(i)] = std::sin(kTwoPi * hz * static_cast<float>(i) / static_cast<float>(sr));
    for (int pos = 0; pos < total; pos += kControlRate)
        f.process(s, l.data() + pos, r.data() + pos, kControlRate);
    double e = 0.0;
    for (int i = total / 2; i < total; ++i)
        e += static_cast<double>(l[static_cast<size_t>(i)]) * l[static_cast<size_t>(i)];
    const double rms = std::sqrt(e / (total / 2));
    return static_cast<float>(20.0 * std::log10(std::max(rms, 1e-12) / std::sqrt(0.5)));
}
} // namespace

TEST_CASE("SVF responses have the expected shape", "[dsp][filter]")
{
    // Low-pass
    CHECK(std::abs(gainAt(FilterType::Lp12, 1000.0f, 0.0f, 100.0f)) < 0.5f);
    CHECK(gainAt(FilterType::Lp12, 1000.0f, 0.0f, 8000.0f) < -30.0f);
    CHECK(gainAt(FilterType::Lp24, 1000.0f, 0.0f, 8000.0f) < -65.0f);
    // High-pass
    CHECK(gainAt(FilterType::Hp12, 1000.0f, 0.0f, 100.0f) < -35.0f);
    CHECK(std::abs(gainAt(FilterType::Hp24, 1000.0f, 0.0f, 10000.0f)) < 0.5f);
    // Band-pass: unity at centre, attenuated away from it
    CHECK(std::abs(gainAt(FilterType::Bp12, 1000.0f, 0.5f, 1000.0f)) < 0.5f);
    CHECK(gainAt(FilterType::Bp24, 1000.0f, 0.5f, 100.0f) < -30.0f);
    // Notch: deep at the centre, flat away from it
    CHECK(gainAt(FilterType::Notch12, 1000.0f, 0.0f, 1000.0f) < -40.0f);
    CHECK(std::abs(gainAt(FilterType::Notch24, 1000.0f, 0.0f, 100.0f)) < 1.0f);
    // Resonance makes a peak at cutoff
    CHECK(gainAt(FilterType::Lp12, 1000.0f, 0.9f, 1000.0f) > 12.0f);
}

TEST_CASE("Ladder low-pass slopes and resonance", "[dsp][filter][ladder]")
{
    CHECK(std::abs(gainAt(FilterType::Ladder24, 2000.0f, 0.0f, 100.0f)) < 1.0f);
    CHECK(gainAt(FilterType::Ladder24, 1000.0f, 0.0f, 8000.0f) < -60.0f);
    CHECK(gainAt(FilterType::Ladder12, 1000.0f, 0.0f, 8000.0f) < -30.0f);
    CHECK(gainAt(FilterType::Ladder24, 1000.0f, 0.8f, 1000.0f) > gainAt(FilterType::Ladder24, 1000.0f, 0.0f, 1000.0f) + 6.0f);
}

TEST_CASE("Filters stay stable under audio-rate modulation at max resonance", "[dsp][filter][stability]")
{
    const auto type = static_cast<FilterType>(GENERATE(range(0, static_cast<int>(FilterType::Count))));
    VoiceFilter f;
    f.prepare(sr);
    Random rng(42);
    std::vector<float> l(kControlRate), r(kControlRate);
    float peak = 0.0f;
    bool finite = true;
    for (int block = 0; block < 30000; ++block) // 10 s
    {
        VoiceFilter::Settings s;
        s.type = type;
        s.cutoffHz = 20.0f * std::pow(1000.0f, rng.nextFloat()); // 20 Hz .. 20 kHz, jumping every block
        s.resonance = 1.0f;
        s.drive = rng.nextFloat();
        for (int i = 0; i < kControlRate; ++i)
            l[static_cast<size_t>(i)] = r[static_cast<size_t>(i)] = rng.nextBipolar() * (block % 1000 < 500 ? 1.0f : 0.0f);
        f.process(s, l.data(), r.data(), kControlRate);
        for (float v : l)
        {
            finite = finite && std::isfinite(v);
            peak = std::max(peak, std::abs(v));
        }
    }
    INFO("type " << static_cast<int>(type) << " peak " << peak);
    CHECK(finite);
    CHECK(peak < 200.0f);
}

TEST_CASE("Filter output decays to exact silence (no denormal tails)", "[dsp][filter][denormals]")
{
    VoiceFilter f;
    f.prepare(sr);
    VoiceFilter::Settings s;
    s.type = FilterType::Ladder24;
    s.resonance = 0.7f;
    std::vector<float> l(kControlRate, 0.0f), r(kControlRate, 0.0f);
    l[0] = r[0] = 1.0f;
    f.process(s, l.data(), r.data(), kControlRate);
    for (int block = 0; block < 6000; ++block) // 2 s of silence
    {
        std::fill(l.begin(), l.end(), 0.0f);
        std::fill(r.begin(), r.end(), 0.0f);
        f.process(s, l.data(), r.data(), kControlRate);
    }
    for (float v : l)
        CHECK((v == 0.0f || std::abs(v) > std::numeric_limits<float>::min()));
}
