#pragma once

#include "dsp/fx/FxCommon.h"

#include <array>
#include <memory>

namespace nami::dsp::fx
{
enum class FxType : int
{
    Distortion = 0,
    Chorus,
    Phaser,
    Flanger,
    Delay,
    Reverb,
    Compressor,
    Eq,
    Filter,
    Count
};

inline constexpr int kNumFx = static_cast<int>(FxType::Count);
using FxOrder = std::array<uint8_t, kNumFx>;

/** Default order: dynamics/colour first, time-based effects last. */
inline constexpr FxOrder kDefaultFxOrder { 0, 8, 7, 1, 2, 3, 4, 5, 6 };

const char* fxName(FxType t) noexcept;
/** The "On" parameter of an effect. */
P fxEnableParam(FxType t) noexcept;

/** Packs/unpacks an order into 4 bits per slot (lock-free transport via an atomic). */
uint64_t packFxOrder(const FxOrder& order) noexcept;
FxOrder unpackFxOrder(uint64_t packed) noexcept;
/** True if `order` is a permutation of 0..kNumFx-1. */
bool isValidFxOrder(const FxOrder& order) noexcept;

/** The nine global effects in a user-defined order. An effect that is switched
    on is reset first, so it never replays a stale tail. */
class FxChain
{
public:
    FxChain();
    ~FxChain();

    void prepare(double sampleRate);
    void reset() noexcept;
    void setOrder(const FxOrder& order) noexcept;
    const FxOrder& getOrder() const noexcept { return order; }

    /** In place, any length (processed internally in kMaxChunk pieces). */
    void process(float* l, float* r, int n, const ParamValues& p, double bpm) noexcept;

    Effect& get(FxType t) noexcept { return *effects[static_cast<size_t>(t)]; }

private:
    std::array<std::unique_ptr<Effect>, kNumFx> effects;
    std::array<bool, kNumFx> wasOn {};
    FxOrder order = kDefaultFxOrder;
    double sampleRate = 48000.0;
};
} // namespace nami::dsp::fx
