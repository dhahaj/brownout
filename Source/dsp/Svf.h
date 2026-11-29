#pragma once

// Topology-preserving (trapezoidal) filters, adapted from Glowreel. They stay stable and
// click-free while their coefficients are being modulated, which is what makes every
// Brownout control safe to automate.

#include "DspUtil.h"
#include <complex>

namespace brn
{
using cplx = std::complex<double>;

/** Pre-warped analog frequency for the bilinear/TPT filters. */
inline double warp (double hz, double sampleRate) noexcept
{
    const double f = clampv (hz, 1.0, 0.475 * sampleRate);
    return std::tan (pi * f / sampleRate);
}

/** Andrew Simper style linear trapezoidal SVF (low-pass / high-pass outputs). */
struct Svf
{
    double a1 = 1.0, a2 = 0.0, a3 = 0.0, k = 1.41421356237, g = 0.1;
    double m0 = 1.0, m1 = 0.0, m2 = 0.0;
    double ic1 = 0.0, ic2 = 0.0;

    void reset() noexcept { ic1 = ic2 = 0.0; }

    void setPoles (double gIn, double damping) noexcept
    {
        g  = gIn;
        k  = damping;
        a1 = 1.0 / (1.0 + g * (g + k));
        a2 = g * a1;
        a3 = g * a2;
    }

    void setLowpass (double gIn, double damping) noexcept  { setPoles (gIn, damping); m0 = 0.0; m1 = 0.0;      m2 = 1.0; }
    void setHighpass (double gIn, double damping) noexcept { setPoles (gIn, damping); m0 = 1.0; m1 = -damping; m2 = -1.0; }

    double process (double x) noexcept
    {
        const double v3 = x - ic2;
        const double v1 = a1 * ic1 + a2 * v3;
        const double v2 = ic2 + a2 * ic1 + a3 * v3;
        ic1 = 2.0 * v1 - ic1;
        ic2 = 2.0 * v2 - ic2;
        return m0 * x + m1 * v1 + m2 * v2;
    }
};

/** First-order TPT section: out = lowGain * LP + highGain * HP. */
struct OnePole
{
    double G = 0.0, s = 0.0, lowGain = 1.0, highGain = 0.0, g = 0.1;

    void reset() noexcept { s = 0.0; }

    void set (double gIn, double lowG, double highG) noexcept
    {
        g = gIn;
        G = gIn / (1.0 + gIn);
        lowGain = lowG;
        highGain = highG;
    }

    void setLowpass (double gIn) noexcept  { set (gIn, 1.0, 0.0); }
    void setHighpass (double gIn) noexcept { set (gIn, 0.0, 1.0); }

    double process (double x) noexcept
    {
        const double v  = (x - s) * G;
        const double lp = v + s;
        s = lp + v;
        return lowGain * lp + highGain * (x - lp);
    }

    /** The output is affine in the input: out = instantGain() * x + instantOffset().
        Used to solve delay-free feedback loops. */
    double instantGain() const noexcept   { return lowGain * G + highGain * (1.0 - G); }
    double instantOffset() const noexcept { return (lowGain - highGain) * (1.0 - G) * s; }

    cplx response (double w) const noexcept
    {
        const cplx sN (0.0, w / g);
        return (lowGain + highGain * sN) / (sN + 1.0);
    }
};
} // namespace brn
