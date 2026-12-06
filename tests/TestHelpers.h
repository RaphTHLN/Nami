#pragma once

#include "dsp/DspCommon.h"
#include "dsp/SynthEngine.h"

#include <juce_dsp/juce_dsp.h>

#include <cmath>
#include <vector>

namespace nami::test
{
/** Magnitude spectrum (linear) of `x` using a 4-term Blackman-Harris window
    (side lobes ~ -92 dB). Returns fftSize/2 + 1 bins. */
inline std::vector<float> magnitudeSpectrum(const std::vector<float>& x, int fftOrder)
{
    const int N = 1 << fftOrder;
    std::vector<float> buf(static_cast<size_t>(2 * N), 0.0f);
    for (int i = 0; i < N && i < static_cast<int>(x.size()); ++i)
    {
        const double t = 2.0 * juce::MathConstants<double>::pi * i / (N - 1);
        const double w = 0.35875 - 0.48829 * std::cos(t) + 0.14128 * std::cos(2 * t) - 0.01168 * std::cos(3 * t);
        buf[static_cast<size_t>(i)] = static_cast<float>(x[static_cast<size_t>(i)] * w);
    }
    juce::dsp::FFT fft(fftOrder);
    fft.performFrequencyOnlyForwardTransform(buf.data(), true);
    return { buf.begin(), buf.begin() + N / 2 + 1 };
}

struct AliasReport
{
    float worstSpurDb = -300.0f;  ///< strongest non-harmonic component relative to strongest peak
    float worstSpurHz = 0.0f;
};

/** Measures the strongest component in [lowHz, highHz] that is NOT within
    `guardBins` of a harmonic of f0 — i.e. aliasing (and interpolation noise). */
inline AliasReport analyseAliasing(const std::vector<float>& signal, double sampleRate, double f0, int fftOrder = 16,
                                   double lowHz = 20.0, double highHz = 20000.0, int guardBins = 8)
{
    const auto mag = magnitudeSpectrum(signal, fftOrder);
    const int N = 1 << fftOrder;
    const double binHz = sampleRate / N;

    std::vector<bool> isHarmonic(mag.size(), false);
    for (double h = f0; h < sampleRate * 0.5; h += f0)
    {
        const int centre = static_cast<int>(std::lround(h / binHz));
        for (int b = std::max(0, centre - guardBins); b <= std::min(static_cast<int>(mag.size()) - 1, centre + guardBins); ++b)
            isHarmonic[static_cast<size_t>(b)] = true;
    }

    float peak = 1.0e-30f;
    for (float m : mag)
        peak = std::max(peak, m);

    AliasReport r;
    const int lo = static_cast<int>(lowHz / binHz), hi = std::min(static_cast<int>(highHz / binHz), static_cast<int>(mag.size()) - 1);
    for (int b = lo; b <= hi; ++b)
    {
        if (isHarmonic[static_cast<size_t>(b)])
            continue;
        const float db = 20.0f * std::log10(std::max(mag[static_cast<size_t>(b)], 1.0e-30f) / peak);
        if (db > r.worstSpurDb)
        {
            r.worstSpurDb = db;
            r.worstSpurHz = static_cast<float>(b * binHz);
        }
    }
    return r;
}

inline bool allFinite(const std::vector<float>& x)
{
    for (float v : x)
        if (!std::isfinite(v))
            return false;
    return true;
}

inline double mean(const std::vector<float>& x)
{
    double s = 0.0;
    for (float v : x)
        s += v;
    return x.empty() ? 0.0 : s / static_cast<double>(x.size());
}

inline float peakAbs(const std::vector<float>& x)
{
    float p = 0.0f;
    for (float v : x)
        p = std::max(p, std::abs(v));
    return p;
}

/** Renders `seconds` of engine output in blocks of `blockSize`, with an optional
    callback before each block (to inject notes / change params). */
template <typename BeforeBlock>
inline void renderEngine(dsp::SynthEngine& engine, ParamValues& params, double sampleRate, double seconds,
                         std::vector<float>& left, std::vector<float>& right, BeforeBlock&& before, int blockSize = 128)
{
    const int total = static_cast<int>(seconds * sampleRate);
    left.assign(static_cast<size_t>(total), 0.0f);
    right.assign(static_cast<size_t>(total), 0.0f);
    juce::MidiBuffer midi;
    for (int pos = 0, block = 0; pos < total; pos += blockSize, ++block)
    {
        const int n = std::min(blockSize, total - pos);
        midi.clear();
        before(block, pos, midi);
        engine.process(left.data() + pos, right.data() + pos, n, midi, params);
    }
}
} // namespace nami::test
