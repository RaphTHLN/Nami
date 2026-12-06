#include "dsp/Wavetable.h"
#include "dsp/DspCommon.h"

#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_dsp/juce_dsp.h>

namespace nami::dsp
{
Wavetable::Wavetable(juce::String n, int frames)
    : name(std::move(n)), numFrames(std::clamp(frames, 1, kMaxFrames))
{
    data.assign(static_cast<size_t>(kNumMips) * static_cast<size_t>(numFrames) * kStride, 0.0f);
    source.assign(static_cast<size_t>(numFrames) * kSize, 0.0f);
}

WavetablePtr WavetableBuilder::build(const juce::String& name, const float* frames, int numFrames)
{
    constexpr int N = Wavetable::kSize;
    numFrames = std::clamp(numFrames, 1, Wavetable::kMaxFrames);
    auto table = std::make_shared<Wavetable>(name, numFrames);

    juce::dsp::FFT fft(Wavetable::kSizeLog2);
    std::vector<float> spectrum(2 * N), work(2 * N);

    for (int f = 0; f < numFrames; ++f)
    {
        const float* in = frames + static_cast<size_t>(f) * N;
        std::fill(spectrum.begin(), spectrum.end(), 0.0f);
        std::copy(in, in + N, spectrum.begin());
        fft.performRealOnlyForwardTransform(spectrum.data());

        // Remove DC and the Nyquist bin: a wavetable frame must be zero-mean.
        spectrum[0] = spectrum[1] = 0.0f;
        spectrum[static_cast<size_t>(N)] = spectrum[static_cast<size_t>(N) + 1] = 0.0f;

        for (int mip = 0; mip < Wavetable::kNumMips; ++mip)
        {
            const int maxHarmonic = Wavetable::harmonicsInMip(mip);
            std::copy(spectrum.begin(), spectrum.end(), work.begin());
            // Zero every harmonic above the mip's limit. Layout is interleaved complex
            // (bin k at [2k, 2k+1]); clear both the positive bin k and its mirrored
            // negative-frequency bin N-k so the spectrum stays conjugate-symmetric.
            for (int k = maxHarmonic + 1; k <= N / 2; ++k)
            {
                for (int bin : { k, N - k })
                {
                    work[static_cast<size_t>(2 * bin)] = 0.0f;
                    work[static_cast<size_t>(2 * bin + 1)] = 0.0f;
                }
            }

            fft.performRealOnlyInverseTransform(work.data());

            float* dst = table->frameMutable(mip, f);
            std::copy(work.begin(), work.begin() + N, dst);
        }

        // Source copy with DC removed (for display/serialisation).
        float* src = table->source.data() + static_cast<size_t>(f) * N;
        double mean = 0.0;
        for (int i = 0; i < N; ++i)
            mean += in[i];
        mean /= N;
        for (int i = 0; i < N; ++i)
            src[i] = in[i] - static_cast<float>(mean);
    }

    // Normalise the whole table so that the loudest full-band frame peaks at 1.
    float peak = 0.0f;
    for (int f = 0; f < numFrames; ++f)
    {
        const float* p = table->frame(0, f);
        for (int i = 0; i < N; ++i)
            peak = std::max(peak, std::abs(p[i]));
    }
    const float gain = peak > 1.0e-9f ? 1.0f / peak : 0.0f;
    float srcPeak = 0.0f;
    for (float s : table->source)
        srcPeak = std::max(srcPeak, std::abs(s));
    const float srcGain = srcPeak > 1.0e-9f ? 1.0f / srcPeak : 0.0f;
    for (float& s : table->source)
        s *= srcGain;

    // Apply gain and write the wrap-around padding.
    for (int mip = 0; mip < Wavetable::kNumMips; ++mip)
        for (int f = 0; f < numFrames; ++f)
        {
            float* p = table->frameMutable(mip, f);
            for (int i = 0; i < N; ++i)
                p[i] *= gain;
            p[-1] = p[N - 1];
            p[N] = p[0];
            p[N + 1] = p[1];
            p[N + 2] = p[2];
        }

    return table;
}

WavetablePtr WavetableBuilder::fromAudio(const juce::String& name, const float* samples, int numSamples)
{
    constexpr int N = Wavetable::kSize;
    if (samples == nullptr || numSamples <= 1)
        return nullptr;

    std::vector<float> frames;
    int numFrames = 0;

    if (numSamples < N)
    {
        // A single cycle shorter than a frame: resample (cubic, periodic) to N samples.
        frames.resize(N);
        const float ratio = static_cast<float>(numSamples) / N;
        auto at = [&](int i) { return samples[((i % numSamples) + numSamples) % numSamples]; };
        for (int i = 0; i < N; ++i)
        {
            const float pos = static_cast<float>(i) * ratio;
            const int i0 = static_cast<int>(pos);
            frames[static_cast<size_t>(i)] = hermite(at(i0 - 1), at(i0), at(i0 + 1), at(i0 + 2), pos - static_cast<float>(i0));
        }
        numFrames = 1;
    }
    else
    {
        numFrames = std::min(numSamples / N, Wavetable::kMaxFrames);
        frames.assign(samples, samples + static_cast<size_t>(numFrames) * N);
    }

    return build(name, frames.data(), numFrames);
}

WavetablePtr WavetableBuilder::fromFile(const juce::File& file)
{
    juce::AudioFormatManager formats;
    formats.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> reader(formats.createReaderFor(file));
    if (reader == nullptr || reader->lengthInSamples <= 1)
        return nullptr;

    const auto maxSamples = static_cast<juce::int64>(Wavetable::kSize) * Wavetable::kMaxFrames;
    const int len = static_cast<int>(std::min(reader->lengthInSamples, maxSamples));
    juce::AudioBuffer<float> buf(static_cast<int>(reader->numChannels), len);
    reader->read(&buf, 0, len, 0, true, true);

    std::vector<float> mono(static_cast<size_t>(len), 0.0f);
    const float scale = 1.0f / static_cast<float>(buf.getNumChannels());
    for (int ch = 0; ch < buf.getNumChannels(); ++ch)
    {
        const float* d = buf.getReadPointer(ch);
        for (int i = 0; i < len; ++i)
            mono[static_cast<size_t>(i)] += d[i] * scale;
    }
    return fromAudio(file.getFileNameWithoutExtension(), mono.data(), len);
}
} // namespace nami::dsp
