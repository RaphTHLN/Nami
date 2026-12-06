#include "dsp/ModMatrix.h"

#include <cmath>

namespace nami::dsp
{
void ModMatrix::configure(const ParamValues& p) noexcept
{
    numActive = 0;
    numTouched = 0;
    for (int s = 0; s < kNumModSlots; ++s)
    {
        const int src = p.asInt(modParam(s, ModField::Source));
        const int dst = p.asInt(modParam(s, ModField::Dest));
        if (src <= 0 || src >= kNumModSources || dst <= 0 || dst >= kNumModDestinations)
            continue;

        Slot& slot = slots[static_cast<size_t>(numActive++)];
        slot.source = static_cast<ModSource>(src);
        const int aux = p.asInt(modParam(s, ModField::Aux));
        slot.aux = (aux > 0 && aux < kNumModSources) ? static_cast<ModSource>(aux) : ModSource::None;
        slot.destIndex = dst;
        slot.dest = kModDestinations[dst];
        slot.amountParam = modParam(s, ModField::Amount);
        slot.curve = p[modParam(s, ModField::Curve)];
        // curve > 0: fast rise (exponent < 1); curve < 0: slow rise (exponent > 1).
        slot.exponent = std::exp2(-2.5f * std::clamp(slot.curve, -1.0f, 1.0f));
        slot.bipolar = p.asBool(modParam(s, ModField::Bipolar));

        bool seen = false;
        for (int t = 0; t < numTouched; ++t)
            seen = seen || touched[static_cast<size_t>(t)] == dst;
        if (!seen)
            touched[static_cast<size_t>(numTouched++)] = dst;
    }
}

float ModMatrix::shapeSource(float v, ModSource source, float exponent, bool bipolar) noexcept
{
    const bool nativeBipolar = isBipolarSource(source);
    if (!nativeBipolar)
        v = std::clamp(v, 0.0f, 1.0f);
    if (std::abs(exponent - 1.0f) > 1.0e-4f)
        v = std::copysign(std::pow(std::abs(v), exponent), v);
    if (bipolar && !nativeBipolar)
        v = 2.0f * v - 1.0f;
    return v;
}

void ModMatrix::apply(const ModSourceValues& sources, const ParamValues& base, ParamValues& out,
                      std::array<float, kNumModDestinations>* normOut) const noexcept
{
    out = base;
    if (numTouched == 0)
        return;

    std::array<float, kNumModDestinations> offset {};
    for (int i = 0; i < numActive; ++i)
    {
        const Slot& s = slots[static_cast<size_t>(i)];
        const float amount = base[s.amountParam];
        if (amount == 0.0f)
            continue;
        float v = shapeSource(sources[static_cast<size_t>(s.source)], s.source, s.exponent, s.bipolar);
        if (s.aux != ModSource::None)
            v *= sources[static_cast<size_t>(s.aux)];
        offset[static_cast<size_t>(s.destIndex)] += amount * v;
    }

    for (int t = 0; t < numTouched; ++t)
    {
        const int d = touched[static_cast<size_t>(t)];
        const P dest = kModDestinations[d];
        const auto& range = paramRange(dest);
        const float norm = std::clamp(range.convertTo0to1(base[dest]) + offset[static_cast<size_t>(d)], 0.0f, 1.0f);
        out[dest] = range.convertFrom0to1(norm);
        if (normOut != nullptr)
            (*normOut)[static_cast<size_t>(d)] = norm;
    }
}
} // namespace nami::dsp
