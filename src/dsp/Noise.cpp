#include "dsp/Noise.h"

namespace nami::dsp
{
void NoiseGenerator::prepare(double sr) noexcept
{
    sampleRate = sr;
    // ~0.25 ms click decay regardless of sample rate.
    crackleDecay = std::exp(-1.0f / (0.00025f * static_cast<float>(sr)));
    dcR = 1.0f - kTwoPi * 20.0f / static_cast<float>(sr);
}

void NoiseGenerator::reset(uint32_t seed) noexcept
{
    rng = Random(seed);
    b0 = b1 = b2 = b3 = b4 = b5 = b6 = 0.0f;
    brown = crackleEnv = hissLp = held = dcX1 = dcY1 = 0.0f;
    holdCounter = 0;
}

void NoiseGenerator::render(NoiseType type, float* out, int n) noexcept
{
    switch (type)
    {
    case NoiseType::White:
        for (int i = 0; i < n; ++i)
            out[i] = rng.nextBipolar() * 0.6f;
        break;

    case NoiseType::Pink: // Paul Kellet's refined pink filter (-3 dB/oct within 0.05 dB).
        for (int i = 0; i < n; ++i)
        {
            const float w = rng.nextBipolar();
            b0 = 0.99886f * b0 + w * 0.0555179f;
            b1 = 0.99332f * b1 + w * 0.0750759f;
            b2 = 0.96900f * b2 + w * 0.1538520f;
            b3 = 0.86650f * b3 + w * 0.3104856f;
            b4 = 0.55000f * b4 + w * 0.5329522f;
            b5 = -0.7616f * b5 - w * 0.0168980f;
            const float pink = (b0 + b1 + b2 + b3 + b4 + b5 + b6 + w * 0.5362f) * 0.15f;
            b6 = w * 0.115926f;
            dcY1 = sanitize(pink - dcX1 + dcR * dcY1);
            dcX1 = pink;
            out[i] = dcY1;
        }
        break;

    case NoiseType::Brown: // leaky integrator of white noise (-6 dB/oct)
        for (int i = 0; i < n; ++i)
        {
            brown = (brown + 0.02f * rng.nextBipolar()) * (1.0f / 1.02f);
            out[i] = brown * 3.5f;
        }
        break;

    case NoiseType::Crackle: // sparse random clicks over a soft hiss
    {
        const float clickProb = 30.0f / static_cast<float>(sampleRate); // ~30 clicks / s
        for (int i = 0; i < n; ++i)
        {
            if (rng.nextFloat() < clickProb)
            {
                crackleEnv = 0.3f + 0.7f * rng.nextFloat();
                crackleSign = rng.nextFloat() < 0.5f ? -1.0f : 1.0f;
            }
            hissLp += (rng.nextBipolar() - hissLp) * 0.25f;
            out[i] = crackleEnv * crackleSign * (0.6f + 0.4f * rng.nextBipolar()) + hissLp * 0.04f;
            crackleEnv *= crackleDecay;
        }
        break;
    }

    case NoiseType::Digital: // random sample & hold, 4-bit
    default:
        for (int i = 0; i < n; ++i)
        {
            if (--holdCounter <= 0)
            {
                held = std::round(rng.nextBipolar() * 8.0f) / 8.0f * 0.6f;
                holdCounter = 4 + static_cast<int>(rng.nextU32() % 24u);
            }
            out[i] = held;
        }
        break;
    }
}
} // namespace nami::dsp
