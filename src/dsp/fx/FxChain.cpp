#include "dsp/fx/FxChain.h"
#include "dsp/fx/DelayReverb.h"
#include "dsp/fx/Distortion.h"
#include "dsp/fx/Dynamics.h"
#include "dsp/fx/ModulationFx.h"

namespace nami::dsp::fx
{
const char* fxName(FxType t) noexcept
{
    static constexpr const char* names[kNumFx] = { "Distortion", "Chorus", "Phaser", "Flanger", "Delay",
                                                   "Reverb", "Compressor", "EQ", "Filter" };
    return names[std::clamp(static_cast<int>(t), 0, kNumFx - 1)];
}

P fxEnableParam(FxType t) noexcept
{
    static constexpr P params[kNumFx] = { P::DistOn, P::ChorusOn, P::PhaserOn, P::FlangerOn, P::DelayOn,
                                          P::ReverbOn, P::CompOn, P::EqOn, P::FfxOn };
    return params[std::clamp(static_cast<int>(t), 0, kNumFx - 1)];
}

uint64_t packFxOrder(const FxOrder& order) noexcept
{
    uint64_t v = 0;
    for (size_t i = 0; i < order.size(); ++i)
        v |= static_cast<uint64_t>(order[i] & 0xF) << (4 * i);
    return v;
}

FxOrder unpackFxOrder(uint64_t v) noexcept
{
    FxOrder o {};
    for (size_t i = 0; i < o.size(); ++i)
        o[i] = static_cast<uint8_t>((v >> (4 * i)) & 0xF);
    return isValidFxOrder(o) ? o : kDefaultFxOrder;
}

bool isValidFxOrder(const FxOrder& order) noexcept
{
    std::array<bool, kNumFx> seen {};
    for (auto e : order)
    {
        if (e >= kNumFx || seen[e])
            return false;
        seen[e] = true;
    }
    return true;
}

FxChain::FxChain()
{
    effects[static_cast<size_t>(FxType::Distortion)] = std::make_unique<Distortion>();
    effects[static_cast<size_t>(FxType::Chorus)] = std::make_unique<Chorus>();
    effects[static_cast<size_t>(FxType::Phaser)] = std::make_unique<Phaser>();
    effects[static_cast<size_t>(FxType::Flanger)] = std::make_unique<Flanger>();
    effects[static_cast<size_t>(FxType::Delay)] = std::make_unique<Delay>();
    effects[static_cast<size_t>(FxType::Reverb)] = std::make_unique<Reverb>();
    effects[static_cast<size_t>(FxType::Compressor)] = std::make_unique<Compressor>();
    effects[static_cast<size_t>(FxType::Eq)] = std::make_unique<Equalizer>();
    effects[static_cast<size_t>(FxType::Filter)] = std::make_unique<FilterFx>();
}

FxChain::~FxChain() = default;

void FxChain::prepare(double sr)
{
    sampleRate = sr;
    for (auto& e : effects)
        e->prepare(sr);
    wasOn.fill(false);
}

void FxChain::reset() noexcept
{
    for (auto& e : effects)
        e->reset();
}

void FxChain::setOrder(const FxOrder& o) noexcept
{
    if (isValidFxOrder(o))
        order = o;
}

void FxChain::process(float* l, float* r, int n, const ParamValues& p, double bpm) noexcept
{
    FxContext ctx;
    ctx.sampleRate = sampleRate;
    ctx.bpm = bpm;

    for (auto idx : order)
    {
        const auto type = static_cast<FxType>(idx);
        const bool on = p.asBool(fxEnableParam(type));
        if (on && !wasOn[idx])
            effects[idx]->reset();
        wasOn[idx] = on;
        if (!on)
            continue;
        for (int pos = 0; pos < n; pos += kMaxChunk)
            effects[idx]->process(l + pos, r + pos, std::min(kMaxChunk, n - pos), p, ctx);
    }
}
} // namespace nami::dsp::fx
