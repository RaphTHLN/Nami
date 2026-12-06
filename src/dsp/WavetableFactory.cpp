#include "dsp/WavetableFactory.h"
#include "dsp/DspCommon.h"

#include <juce_dsp/juce_dsp.h>

#include <array>

namespace nami::dsp
{
namespace
{
constexpr int N = Wavetable::kSize;

/** Writes one frame from Fourier-series coefficients:
    x(p) = sum_n a[n] cos(2 pi n p) + b[n] sin(2 pi n p), n = 1 .. a.size()-1. */
class Additive
{
public:
    Additive() : fft(Wavetable::kSizeLog2), buf(2 * N) {}

    void render(const std::vector<float>& a, const std::vector<float>& b, float* out)
    {
        std::fill(buf.begin(), buf.end(), 0.0f);
        const int H = std::min<int>(static_cast<int>(std::max(a.size(), b.size())), N / 2);
        for (int n = 1; n < H; ++n)
        {
            const float an = n < static_cast<int>(a.size()) ? a[static_cast<size_t>(n)] : 0.0f;
            const float bn = n < static_cast<int>(b.size()) ? b[static_cast<size_t>(n)] : 0.0f;
            // X[n] = N/2 (a - i b); X[N-n] = conj(X[n]).
            buf[static_cast<size_t>(2 * n)] = an * 0.5f;
            buf[static_cast<size_t>(2 * n + 1)] = -bn * 0.5f;
            buf[static_cast<size_t>(2 * (N - n))] = an * 0.5f;
            buf[static_cast<size_t>(2 * (N - n) + 1)] = bn * 0.5f;
        }
        fft.performRealOnlyInverseTransform(buf.data());
        std::copy(buf.begin(), buf.begin() + N, out);
    }

private:
    juce::dsp::FFT fft;
    std::vector<float> buf;
};

float frameT(int f, int numFrames)
{
    return numFrames > 1 ? static_cast<float>(f) / static_cast<float>(numFrames - 1) : 0.0f;
}

float phaseAt(int i) { return static_cast<float>(i) / N; }

/** Crossfades between K keyframes of equal-length coefficient vectors. */
std::vector<float> morph(const std::vector<std::vector<float>>& keys, float t)
{
    const float pos = t * static_cast<float>(keys.size() - 1);
    const size_t i0 = std::min(static_cast<size_t>(pos), keys.size() - 2);
    const float fr = pos - static_cast<float>(i0);
    std::vector<float> out(keys[i0].size());
    for (size_t n = 0; n < out.size(); ++n)
        out[n] = keys[i0][n] * (1.0f - fr) + keys[i0 + 1][n] * fr;
    return out;
}

constexpr int H = 512; // harmonics used by additive generators

std::vector<float> sineSeries(int which)
{
    std::vector<float> b(H, 0.0f);
    for (int n = 1; n < H; ++n)
    {
        const float fn = static_cast<float>(n);
        switch (which)
        {
        case 0: b[static_cast<size_t>(n)] = n == 1 ? 1.0f : 0.0f; break;                                   // sine
        case 1: b[static_cast<size_t>(n)] = (n % 2) ? ((((n - 1) / 2) % 2) ? -1.0f : 1.0f) * 8.0f / (kPi * kPi * fn * fn) : 0.0f; break; // triangle
        case 2: b[static_cast<size_t>(n)] = 2.0f / (kPi * fn) * ((n % 2) ? 1.0f : -1.0f); break;           // saw
        default: b[static_cast<size_t>(n)] = (n % 2) ? 4.0f / (kPi * fn) : 0.0f; break;                   // square
        }
    }
    return b;
}

void genBasicShapes(Additive& add, float* out, float t)
{
    static const std::vector<std::vector<float>> keys { sineSeries(0), sineSeries(1), sineSeries(2), sineSeries(3) };
    add.render({}, morph(keys, t), out);
}

void genPwm(Additive& add, float* out, float t)
{
    const float w = 0.5f - t * 0.47f; // duty cycle 50% -> 3%
    std::vector<float> a(H, 0.0f);
    for (int n = 1; n < H; ++n)
        a[static_cast<size_t>(n)] = 2.0f / (kPi * static_cast<float>(n)) * std::sin(kPi * static_cast<float>(n) * w);
    add.render(a, {}, out);
}

void genHarmonicSweep(Additive& add, float* out, float t)
{
    const float count = 1.0f + t * 95.0f;
    std::vector<float> b(H, 0.0f);
    for (int n = 1; n < H; ++n)
    {
        const float fade = std::clamp(count - static_cast<float>(n - 1), 0.0f, 1.0f);
        b[static_cast<size_t>(n)] = fade / std::pow(static_cast<float>(n), 0.8f);
    }
    add.render({}, b, out);
}

void genFormant(Additive& add, float* out, float t)
{
    // F1..F3 (Hz) for a, e, i, o, u; harmonics evaluated for a 110 Hz voice.
    static const float formants[5][3] = { { 730, 1090, 2440 }, { 530, 1840, 2480 }, { 270, 2290, 3010 },
                                          { 570, 840, 2410 },  { 300, 870, 2240 } };
    static const float gains[3] = { 1.0f, 0.5f, 0.25f };
    static const float bws[3] = { 90.0f, 110.0f, 160.0f };
    const float pos = t * 4.0f;
    const int v0 = std::min(static_cast<int>(pos), 3);
    const float fr = pos - static_cast<float>(v0);
    std::vector<float> b(H, 0.0f);
    for (int n = 1; n < H; ++n)
    {
        const float hz = 110.0f * static_cast<float>(n);
        float amp = 0.0f;
        for (int k = 0; k < 3; ++k)
        {
            const float fc = formants[v0][k] * (1.0f - fr) + formants[v0 + 1][k] * fr;
            const float d = (hz - fc) / bws[k];
            amp += gains[k] / (1.0f + d * d);
        }
        b[static_cast<size_t>(n)] = amp / static_cast<float>(n) * 4.0f + 0.02f / static_cast<float>(n);
    }
    add.render({}, b, out);
}

void genFmGrowl(float* out, float t)
{
    const float index = t * 7.0f;
    for (int i = 0; i < N; ++i)
    {
        const float x = kTwoPi * phaseAt(i);
        out[i] = std::sin(x + index * std::sin(2.0f * x) + 0.3f * index * std::sin(3.0f * x));
    }
}

void genSyncSaw(float* out, float t)
{
    const float ratio = 1.0f + t * 7.0f;
    for (int i = 0; i < N; ++i)
    {
        const float s = phaseAt(i) * ratio;
        out[i] = 2.0f * (s - std::floor(s)) - 1.0f;
    }
}

void genWavefold(float* out, float t)
{
    const float drive = 1.0f + t * 9.0f;
    for (int i = 0; i < N; ++i)
    {
        const float s = std::sin(kTwoPi * phaseAt(i)) * drive;
        out[i] = std::sin(s * kPi * 0.5f);
    }
}

void genDigital(float* out, float t)
{
    const float bits = 7.0f - t * 6.0f;                  // 7 bits -> 1 bit
    const float levels = std::exp2(bits);
    const int hold = 1 << static_cast<int>(t * 5.0f);    // sample-and-hold steps
    for (int i = 0; i < N; ++i)
    {
        const int j = (i / hold) * hold;
        const float x = phaseAt(j);
        const float v = 0.6f * std::sin(kTwoPi * x) + 0.4f * (2.0f * x - 1.0f);
        out[i] = std::round(v * levels) / levels;
    }
}

void genSpectral(Additive& add, float* out, float t)
{
    static const auto keys = [] {
        std::vector<std::vector<float>> k;
        Random rng(1234567u);
        for (int key = 0; key < 5; ++key)
        {
            std::vector<float> b(H, 0.0f);
            for (int n = 1; n < 256; ++n)
            {
                const float r = rng.nextFloat();
                b[static_cast<size_t>(n)] = (r * r) / std::sqrt(static_cast<float>(n)) * (rng.nextFloat() < 0.5f ? -1.0f : 1.0f);
            }
            b[1] = 1.0f;
            k.push_back(std::move(b));
        }
        return k;
    }();
    add.render({}, morph(keys, t), out);
}

void genOrgan(Additive& add, float* out, float t)
{
    // Drawbars 8', 4', 2 2/3', 2', 1 3/5', 1 1/3', 1' -> harmonics 1,2,3,4,5,6,8.
    static const int harmonics[7] = { 1, 2, 3, 4, 5, 6, 8 };
    static const float registrations[5][7] = { { 8, 0, 0, 0, 0, 0, 0 }, { 8, 8, 0, 0, 0, 0, 0 }, { 8, 8, 8, 0, 0, 0, 0 },
                                               { 8, 6, 8, 6, 4, 0, 6 }, { 8, 8, 8, 8, 8, 8, 8 } };
    std::vector<std::vector<float>> keys;
    for (const auto& reg : registrations)
    {
        std::vector<float> b(H, 0.0f);
        for (int d = 0; d < 7; ++d)
            b[static_cast<size_t>(harmonics[d])] = reg[d] > 0 ? std::pow(10.0f, (reg[d] - 8.0f) * 3.0f / 20.0f) : 0.0f;
        keys.push_back(std::move(b));
    }
    add.render({}, morph(keys, t), out);
}
} // namespace

juce::StringArray WavetableFactory::getNames()
{
    return { "Basic Shapes", "PWM", "Harmonic Sweep", "Formant", "FM Growl",
             "Sync Saw",     "Wavefold", "Digital",    "Spectral", "Organ" };
}

std::vector<float> WavetableFactory::generateRawFrames(int index, int numFrames)
{
    std::vector<float> frames(static_cast<size_t>(numFrames) * N, 0.0f);
    Additive add;
    for (int f = 0; f < numFrames; ++f)
    {
        float* out = frames.data() + static_cast<size_t>(f) * N;
        const float t = frameT(f, numFrames);
        switch (index)
        {
        case 0: genBasicShapes(add, out, t); break;
        case 1: genPwm(add, out, t); break;
        case 2: genHarmonicSweep(add, out, t); break;
        case 3: genFormant(add, out, t); break;
        case 4: genFmGrowl(out, t); break;
        case 5: genSyncSaw(out, t); break;
        case 6: genWavefold(out, t); break;
        case 7: genDigital(out, t); break;
        case 8: genSpectral(add, out, t); break;
        default: genOrgan(add, out, t); break;
        }
    }
    return frames;
}

WavetablePtr WavetableFactory::getSubTable()
{
    static std::mutex mutex;
    static std::weak_ptr<const Wavetable> cache;
    const std::scoped_lock lock(mutex);
    if (auto existing = cache.lock())
        return existing;

    std::vector<float> frames(4 * N);
    Additive add;
    for (int shape = 0; shape < 4; ++shape)
        add.render({}, sineSeries(shape), frames.data() + static_cast<size_t>(shape) * N);
    auto table = WavetableBuilder::build("Sub", frames.data(), 4);
    cache = table;
    return table;
}

WavetablePtr WavetableFactory::get(int index)
{
    index = std::clamp(index, 0, kNumFactoryTables - 1);
    static std::mutex mutex;
    static std::array<std::weak_ptr<const Wavetable>, kNumFactoryTables> cache;

    const std::scoped_lock lock(mutex);
    if (auto existing = cache[static_cast<size_t>(index)].lock())
        return existing;

    const auto raw = generateRawFrames(index, kFramesPerTable);
    auto table = WavetableBuilder::build(getNames()[index], raw.data(), kFramesPerTable);
    cache[static_cast<size_t>(index)] = table;
    return table;
}
} // namespace nami::dsp
