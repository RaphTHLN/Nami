#pragma once

namespace nami::dsp
{
/** ADSR envelope with an adjustable curve ("tension") per segment.

    Curve c in [-1, 1]: 0 = linear, < 0 = fast-then-slow (analogue RC feel),
    > 0 = slow-then-fast. A segment of progress p in [0,1] follows
        s(p) = (e^(a p) - 1) / (e^a - 1),   a = kCurveScale * c
    computed recursively (one multiply per sample, no exp() in the loop).

    Attack always restarts from the current level (no click on retrigger);
    release starts from wherever the envelope is. */
class Envelope
{
public:
    enum class Stage
    {
        Idle,
        Attack,
        Decay,
        Sustain,
        Release
    };

    struct Params
    {
        float attackMs = 1.0f, decayMs = 1000.0f, sustain = 1.0f, releaseMs = 15.0f;
        float attackCurve = 0.0f, decayCurve = -0.6f, releaseCurve = -0.6f;
    };

    static constexpr float kCurveScale = 7.0f;
    static constexpr float kKillMs = 3.0f;

    void prepare(double sampleRate) noexcept;
    /** Can be called at any time (control rate); in-flight segments adapt. */
    void setParams(const Params& p) noexcept;

    void noteOn() noexcept;
    void noteOff() noexcept;
    /** Fast linear fade to zero (voice stealing / all-sound-off). */
    void kill() noexcept;
    void reset() noexcept;

    float next() noexcept;
    void process(float* out, int numSamples) noexcept;

    Stage getStage() const noexcept { return stage; }
    bool isActive() const noexcept { return stage != Stage::Idle; }
    bool isReleasing() const noexcept { return stage == Stage::Release; }
    float getLevel() const noexcept { return level; }

private:
    void startSegment(Stage s, float from, float to, float timeMs, float curve) noexcept;
    void updateSegmentRate() noexcept;
    void advanceStage() noexcept;

    double sampleRate = 48000.0;
    Params params;
    Stage stage = Stage::Idle;
    bool killing = false;

    float level = 0.0f;
    // current segment
    float from = 0.0f, to = 0.0f;
    float progress = 0.0f, delta = 1.0f;
    float segTimeMs = 0.0f, segCurve = 0.0f;
    float a = 0.0f, expA = 1.0f, expAP = 1.0f, ratio = 1.0f; // recursive exponential state
    float sustainCoef = 0.0f;
};
} // namespace nami::dsp
