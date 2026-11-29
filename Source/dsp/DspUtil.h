#pragma once

// Small math and helper toolkit shared by every Brownout DSP block (adapted from Glowreel).
// Everything here is header-only, allocation-free and real-time safe.

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace brn
{
constexpr double pi    = 3.14159265358979323846;
constexpr double twoPi = 2.0 * pi;

inline double dbToGain (double db) noexcept { return std::pow (10.0, db * 0.05); }

inline double gainToDb (double g, double floorDb = -120.0) noexcept
{
    return g > 1.0e-7 ? std::max (floorDb, 20.0 * std::log10 (g)) : floorDb;
}

template <typename T>
inline T clampv (T v, T lo, T hi) noexcept { return v < lo ? lo : (v > hi ? hi : v); }

inline double lerp (double a, double b, double t) noexcept { return a + (b - a) * t; }

/** Interpolate two frequencies (or other positive values) on a log scale. */
inline double logLerp (double fa, double fb, double t) noexcept
{
    return fa * std::pow (fb / fa, t);
}

/** Feedback coefficient of a one-pole lag with time constant tau (seconds). */
inline double onePoleCoeff (double tauSeconds, double sampleRate) noexcept
{
    if (tauSeconds <= 0.0 || sampleRate <= 0.0)
        return 0.0;
    return std::exp (-1.0 / (tauSeconds * sampleRate));
}

/** Audio-taper ("A" / log) potentiometer: knob 0..1 -> resistance fraction 0..1.
    'base' sets how logarithmic it is: half rotation gives 1 / (sqrt(base) + 1), so 100 is a
    classic 10 % taper and 20 a gentler 18 % one. */
inline double audioTaper (double knob, double base = 20.0) noexcept
{
    const double k = clampv (knob, 0.0, 1.0);
    if (base <= 1.0001)
        return k;   // linear pot
    return (std::pow (base, k) - 1.0) / (base - 1.0);
}

/** Exponential parameter smoother. */
struct Smoothed
{
    double value = 0.0, target = 0.0, coeff = 0.0;

    void prepare (double rate, double tauSeconds) noexcept { coeff = onePoleCoeff (tauSeconds, rate); }
    void snap (double v) noexcept { value = target = v; }
    void setTarget (double t) noexcept { target = t; }
    double next() noexcept { value = target + (value - target) * coeff; return value; }
};

/** Linear 0..1 ramp used for click-free switching. */
struct Fade
{
    double value = 1.0, target = 1.0, step = 0.001;

    void prepare (double rate, double seconds) noexcept { step = 1.0 / std::max (1.0, seconds * rate); }
    void snap (double v) noexcept { value = target = v; }
    void setTarget (double t) noexcept { target = t; }

    double next() noexcept
    {
        if (value < target)      value = std::min (target, value + step);
        else if (value > target) value = std::max (target, value - step);
        return value;
    }
};

//==============================================================================
// Saturation curves. All have unity slope at 0 and approach +-1.
// hardness 0 -> x / sqrt(1 + x^2)        (gentle, mostly low-order harmonics)
// hardness 1 -> x / (1 + x^4)^(1/4)      (firmer knee, richer upper harmonics)

inline double softSat (double x, double hardness) noexcept
{
    const double x2 = x * x;
    const double s2 = x / std::sqrt (1.0 + x2);
    const double s4 = x / std::sqrt (std::sqrt (1.0 + x2 * x2));
    return s2 + (s4 - s2) * hardness;
}

inline double softSatSlope (double x, double hardness) noexcept
{
    const double x2 = x * x;
    const double q2 = 1.0 + x2;
    const double d2 = 1.0 / (q2 * std::sqrt (q2));                 // (1+x^2)^-3/2
    const double q4 = 1.0 + x2 * x2;
    const double d4 = 1.0 / (q4 * std::sqrt (std::sqrt (q4)));     // (1+x^4)^-5/4
    return d2 + (d4 - d2) * hardness;
}

/** Smooth bounded limiter. */
inline double softLimit (double x, double ceiling) noexcept
{
    return ceiling * softSat (x / ceiling, 0.0);
}
} // namespace brn
