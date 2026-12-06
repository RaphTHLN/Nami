#pragma once

#include "state/ModulationIds.h"

#include <array>

namespace nami::dsp
{
/** Values of every modulation source for one voice, at control rate. */
using ModSourceValues = std::array<float, kNumModSources>;

/** The 32-slot modulation matrix.

    Semantics (same as most modern synths): every slot adds
        amount * curve(source) * aux
    to its destination in the *normalised* (0..1, host) domain of the parameter,
    so a full amount sweeps the whole knob range whatever its unit or skew. The
    sum is clamped to 0..1 and converted back to a plain value.

    configure() compiles the active slots once per block; apply() then only
    touches the destinations actually modulated. */
class ModMatrix
{
public:
    struct Slot
    {
        ModSource source = ModSource::None;
        ModSource aux = ModSource::None;
        P dest = P::Count;
        int destIndex = 0;
        P amountParam = P::Count;
        float curve = 0.0f;
        float exponent = 1.0f;
        bool bipolar = false;
    };

    void configure(const ParamValues& params) noexcept;

    /** out = base + modulation. `out` may alias nothing; `base` is read for
        unmodulated values and for the (smoothed) slot amounts. If `normOut` is
        given, it receives the modulated normalised value per destination index. */
    void apply(const ModSourceValues& sources, const ParamValues& base, ParamValues& out,
               std::array<float, kNumModDestinations>* normOut = nullptr) const noexcept;

    int getNumActiveSlots() const noexcept { return numActive; }
    bool touches(int destIndex) const noexcept
    {
        for (int t = 0; t < numTouched; ++t)
            if (touched[static_cast<size_t>(t)] == destIndex)
                return true;
        return false;
    }
    const Slot& getSlot(int i) const noexcept { return slots[static_cast<size_t>(i)]; }

    /** Applies a slot's curve and polarity to a raw source value. */
    static float shapeSource(float value, ModSource source, float exponent, bool bipolar) noexcept;

private:
    std::array<Slot, kNumModSlots> slots {};
    int numActive = 0;
    std::array<int, kNumModSlots> touched {}; ///< distinct destination indices
    int numTouched = 0;
};
} // namespace nami::dsp
