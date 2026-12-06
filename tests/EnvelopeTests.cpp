#include "dsp/Envelope.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <cmath>

using namespace nami::dsp;
using Catch::Matchers::WithinAbs;

namespace
{
constexpr double sr = 48000.0;
int samplesFor(float ms) { return static_cast<int>(ms * 0.001 * sr); }
} // namespace

TEST_CASE("ADSR follows its stages and timings", "[dsp][envelope]")
{
    Envelope env;
    env.prepare(sr);
    Envelope::Params p;
    p.attackMs = 10.0f;
    p.decayMs = 20.0f;
    p.sustain = 0.5f;
    p.releaseMs = 30.0f;
    p.attackCurve = p.decayCurve = p.releaseCurve = 0.0f; // linear: easy to check
    env.setParams(p);
    env.noteOn();

    for (int i = 0; i < samplesFor(5.0f); ++i)
        env.next();
    CHECK_THAT(env.getLevel(), WithinAbs(0.5, 0.01)); // half-way through a linear attack

    for (int i = 0; i < samplesFor(5.0f) + samplesFor(20.0f) + 2; ++i)
        env.next();
    CHECK(env.getStage() == Envelope::Stage::Sustain);
    CHECK_THAT(env.getLevel(), WithinAbs(0.5, 1e-3));

    env.noteOff();
    CHECK(env.isReleasing());
    for (int i = 0; i < samplesFor(30.0f) + 2; ++i)
        env.next();
    CHECK_FALSE(env.isActive());
    CHECK(env.getLevel() == 0.0f);
}

TEST_CASE("Envelope curves bend segments monotonically", "[dsp][envelope]")
{
    for (float curve : { -1.0f, -0.5f, 0.5f, 1.0f })
    {
        Envelope env;
        env.prepare(sr);
        Envelope::Params p;
        p.attackMs = 50.0f;
        p.attackCurve = curve;
        env.setParams(p);
        env.noteOn();
        float prev = 0.0f, mid = 0.0f;
        for (int i = 0; i < samplesFor(50.0f); ++i)
        {
            const float v = env.next();
            REQUIRE(v >= prev - 1e-6f);
            prev = v;
            if (i == samplesFor(25.0f))
                mid = v;
        }
        INFO("curve " << curve << " mid " << mid);
        if (curve < 0.0f)
            CHECK(mid > 0.6f); // fast start
        else
            CHECK(mid < 0.4f); // slow start
    }
}

TEST_CASE("Retrigger restarts the attack from the current level", "[dsp][envelope]")
{
    Envelope env;
    env.prepare(sr);
    Envelope::Params p;
    p.attackMs = 10.0f;
    p.sustain = 0.3f;
    p.decayMs = 1.0f;
    p.releaseMs = 100.0f;
    env.setParams(p);
    env.noteOn();
    for (int i = 0; i < samplesFor(20.0f); ++i)
        env.next();
    env.noteOff();
    for (int i = 0; i < samplesFor(10.0f); ++i)
        env.next();
    const float before = env.getLevel();
    env.noteOn();
    const float after = env.next();
    CHECK(std::abs(after - before) < 0.01f); // no jump => no click
}

TEST_CASE("Kill fades out within a few milliseconds", "[dsp][envelope]")
{
    Envelope env;
    env.prepare(sr);
    env.setParams({});
    env.noteOn();
    for (int i = 0; i < 1000; ++i)
        env.next();
    env.kill();
    for (int i = 0; i < samplesFor(Envelope::kKillMs) + 2; ++i)
        env.next();
    CHECK_FALSE(env.isActive());
}
