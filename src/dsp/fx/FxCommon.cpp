#include "dsp/fx/FxCommon.h"

namespace nami::dsp::fx
{
namespace
{
constexpr double kPiD = 3.14159265358979323846;
}

void Biquad::set(double b0_, double b1_, double b2_, double a0, double a1_, double a2_) noexcept
{
    b0 = static_cast<float>(b0_ / a0);
    b1 = static_cast<float>(b1_ / a0);
    b2 = static_cast<float>(b2_ / a0);
    a1 = static_cast<float>(a1_ / a0);
    a2 = static_cast<float>(a2_ / a0);
}

void Biquad::setPeak(float hz, float q, float gainDb, double sr) noexcept
{
    const double A = std::pow(10.0, gainDb / 40.0);
    const double w0 = 2.0 * kPiD * std::clamp(static_cast<double>(hz), 10.0, sr * 0.49) / sr;
    const double alpha = std::sin(w0) / (2.0 * std::max(0.05, static_cast<double>(q)));
    const double c = std::cos(w0);
    set(1 + alpha * A, -2 * c, 1 - alpha * A, 1 + alpha / A, -2 * c, 1 - alpha / A);
}

void Biquad::setLowShelf(float hz, float gainDb, double sr) noexcept
{
    const double A = std::pow(10.0, gainDb / 40.0);
    const double w0 = 2.0 * kPiD * std::clamp(static_cast<double>(hz), 10.0, sr * 0.49) / sr;
    const double c = std::cos(w0), sn = std::sin(w0);
    const double alpha = sn / 2.0 * std::sqrt(2.0); // shelf slope S = 1
    const double sq = 2.0 * std::sqrt(A) * alpha;
    set(A * ((A + 1) - (A - 1) * c + sq), 2 * A * ((A - 1) - (A + 1) * c), A * ((A + 1) - (A - 1) * c - sq),
        (A + 1) + (A - 1) * c + sq, -2 * ((A - 1) + (A + 1) * c), (A + 1) + (A - 1) * c - sq);
}

void Biquad::setHighShelf(float hz, float gainDb, double sr) noexcept
{
    const double A = std::pow(10.0, gainDb / 40.0);
    const double w0 = 2.0 * kPiD * std::clamp(static_cast<double>(hz), 10.0, sr * 0.49) / sr;
    const double c = std::cos(w0), sn = std::sin(w0);
    const double alpha = sn / 2.0 * std::sqrt(2.0);
    const double sq = 2.0 * std::sqrt(A) * alpha;
    set(A * ((A + 1) + (A - 1) * c + sq), -2 * A * ((A - 1) + (A + 1) * c), A * ((A + 1) + (A - 1) * c - sq),
        (A + 1) - (A - 1) * c + sq, 2 * ((A - 1) - (A + 1) * c), (A + 1) - (A - 1) * c - sq);
}
} // namespace nami::dsp::fx
