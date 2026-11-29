#pragma once

// Preamp valve stages (12AX7 / ECC83 common-cathode triodes).
//
// The static behaviour comes from Norman Koren's triode equations: for each stage the plate
// current along its load line is solved once into a table (in volts and amps, like the real
// circuit). At run time each stage adds the parts that make a valve amp feel alive:
//
//  * the cathode bypass capacitor, a real state variable, so the bass gets less gain than the
//    treble when the cap is small, and heavy, lopsided drive drags the bias around;
//  * grid conduction: positive grid swings are clamped by grid current flowing through the
//    source resistance, and when there is a coupling capacitor in front of the grid that current
//    charges it, shifting the bias colder for a while ("blocking", the squash and splutter of
//    a cranked amp);
//  * the grid's input capacitance (mostly Miller capacitance), which rolls off the treble more
//    when the stage is fed from a high impedance, such as a half-turned volume pot.

#include "Svf.h"
#include <array>
#include <memory>
#include <vector>

namespace brn
{
struct TriodeModel
{
    double mu, ex, kg1, kp, kvb;   // Koren parameters
    double cgp, cgk;               // inter-electrode capacitances (F)
};

inline constexpr TriodeModel k12AX7 { 100.0, 1.4, 1060.0, 600.0, 300.0, 1.7e-12, 1.6e-12 };

/** Koren's triode plate current (A) for a grid-cathode and plate-cathode voltage (V). */
inline double korenIp (const TriodeModel& t, double vgk, double vpk) noexcept
{
    if (vpk <= 0.0)
        return 0.0;
    const double x = t.kp * (1.0 / t.mu + vgk / std::sqrt (t.kvb + vpk * vpk));
    const double sp = x > 30.0 ? x : std::log1p (std::exp (x));
    const double e1 = vpk / t.kp * sp;
    return e1 > 0.0 ? 2.0 * std::pow (e1, t.ex) / t.kg1 : 0.0;
}

/** Plate current of one common-cathode stage along its load line, as a function of the
    grid-to-cathode voltage, plus its slope (transconductance along the load line). */
class TriodeTable
{
public:
    static constexpr int size = 2048;
    static constexpr double vMin = -16.0, vMax = 4.0;

    double vb = 300.0, ra = 100e3, rk = 1.5e3;
    double ip0 = 0.0, vk0 = 0.0, vp0 = 0.0;   // quiescent point (grid at 0 V)
    double gain = 60.0;                        // small-signal voltage gain with the cathode fully bypassed
    double rOut = 38e3;                        // output impedance (plate resistance || plate load)
    double cIn = 100e-12;                      // input capacitance (Miller included)

    void build (const TriodeModel& t, double vbIn, double raIn, double rkIn)
    {
        vb = vbIn; ra = raIn; rk = rkIn;

        // f(i) = i - Ip(...) rises monotonically with i, so plain bisection is safe.
        auto solve = [] (auto&& f, double lo, double hi)
        {
            for (int n = 0; n < 40; ++n)
            {
                const double mid = 0.5 * (lo + hi);
                (f (mid) > 0.0 ? hi : lo) = mid;
            }
            return 0.5 * (lo + hi);
        };

        ip0 = solve ([&] (double i) { return i - korenIp (t, -i * rk, vb - i * (ra + rk)); }, 0.0, vb / (ra + rk));
        vk0 = ip0 * rk;
        vp0 = vb - ip0 * ra;

        const double vbk = vb - vk0;
        step = (vMax - vMin) / (size - 1);
        invStep = 1.0 / step;

        std::vector<double> ipv ((size_t) size);
        double lo = 0.0;
        for (int n = 0; n < size; ++n)
        {
            const double vgk = vMin + n * step;
            // The current only grows with vgk, so the previous solution is a lower bound.
            ipv[(size_t) n] = lo = solve ([&] (double i) { return i - korenIp (t, vgk, vbk - i * ra); }, lo, vbk / ra);
        }
        for (int n = 0; n < size; ++n)
        {
            const int a = std::max (0, n - 1), b = std::min (size - 1, n + 1);
            ipT[(size_t) n] = (float) ipv[(size_t) n];
            gmT[(size_t) n] = (float) ((ipv[(size_t) b] - ipv[(size_t) a]) / ((b - a) * step));
        }

        gain = slope (-vk0) * ra;
        const double dv = 0.25;
        const double gp = (korenIp (t, -vk0, vp0 - vk0 + dv) - korenIp (t, -vk0, vp0 - vk0 - dv)) / (2.0 * dv);
        const double rp = gp > 1.0e-12 ? 1.0 / gp : 1.0e9;
        rOut = rp * ra / (rp + ra);
        cIn = t.cgk + (1.0 + gain) * t.cgp + 8.0e-12;   // plus a little wiring capacitance
    }

    void eval (double vgk, double& ip, double& gm) const noexcept
    {
        const double x = clampv ((vgk - vMin) * invStep, 0.0, (double) size - 1.001);
        const int i = (int) x;
        const double f = x - (double) i;
        ip = ipT[(size_t) i] + f * (ipT[(size_t) i + 1] - ipT[(size_t) i]);
        gm = gmT[(size_t) i] + f * (gmT[(size_t) i + 1] - gmT[(size_t) i]);
    }

    double current (double vgk) const noexcept
    {
        const double x = clampv ((vgk - vMin) * invStep, 0.0, (double) size - 1.001);
        const int i = (int) x;
        const double f = x - (double) i;
        return ipT[(size_t) i] + f * (ipT[(size_t) i + 1] - ipT[(size_t) i]);
    }

    double slope (double vgk) const noexcept
    {
        double ip, gm;
        eval (vgk, ip, gm);
        return gm;
    }

private:
    double step = 0.01, invStep = 100.0;
    std::array<float, size> ipT {}, gmT {};
};

//==============================================================================
/** Grid input network: source (with series resistance) -> optional coupling capacitor ->
    grid node with grid-leak resistor and grid conduction to the cathode. */
class GridInput
{
public:
    /** Grid current law: Ig = kGrid * Vgk^2 for Vgk > 0 (about 1 kOhm at +1 V, like Koren's RGI). */
    static constexpr double kGrid = 5.0e-4;

    void prepare (double fs) noexcept
    {
        sampleRate = fs;
        T = 1.0 / fs;
        reset();
    }

    void reset() noexcept { vc = 0.0; miller.reset(); }

    /** rSeries: source + grid-stopper resistance. rLeak: grid-leak resistor.
        cc: coupling capacitor at the grid (0 = none, DC-coupled). cIn: grid input capacitance. */
    void configure (double rSeries, double rLeak, double cc, double cIn) noexcept
    {
        rs = std::max (1.0, rSeries);
        gLeak = 1.0 / std::max (1.0, rLeak);
        a = 1.0 / (1.0 + rs * gLeak);
        invA = 1.0 / a;
        A = rs * kGrid;
        kc = cc > 0.0 ? T / cc : 0.0;
        miller.setLowpass (warp (1.0 / (twoPi * rs * cIn), sampleRate));
    }

    /** u: open-circuit source voltage. vk: the stage's cathode voltage. Returns the grid voltage. */
    double process (double u, double vk) noexcept
    {
        const double w = miller.process (u) - vc;
        double vg = a * w;
        double ig = 0.0;
        if (vg > vk)
        {
            // (z + vk) / a + rs * kGrid * z^2 = w, with z = vg - vk > 0
            const double q = w - vk * invA;
            const double z = 2.0 * q / (invA + std::sqrt (invA * invA + 4.0 * A * q));
            vg = vk + z;
            ig = kGrid * z * z;
        }
        if (kc > 0.0)
            vc += kc * (vg * gLeak + ig);
        return vg;
    }

    double capVoltage() const noexcept { return vc; }

private:
    double sampleRate = 192000.0, T = 1.0 / 192000.0;
    double rs = 38e3, gLeak = 1.0e-6, a = 1.0, invA = 1.0, A = 0.0, kc = 0.0;
    double vc = 0.0;
    OnePole miller;
};

//==============================================================================
/** One common-cathode triode with a dynamic cathode. Input: grid voltage (to ground). Output:
    the open-circuit AC plate voltage (quiescent level removed). */
class TriodeStage
{
public:
    void prepare (const TriodeTable* t, double fs) noexcept
    {
        table = t;
        T = 1.0 / fs;
        gk = 1.0 / t->rk;
        reset();
    }

    void reset() noexcept
    {
        vk = table->vk0;
        lastIp = table->ip0;
    }

    /** Cathode bypass capacitor in farads; 0 or less = unbypassed. */
    void setBypass (double ck) noexcept { kC = ck > 0.0 ? T / ck : 1.0e9; }

    double process (double vg) noexcept
    {
        double ip, gm;
        table->eval (vg - vk, ip, gm);
        // Backward-Euler step of Ck dVk/dt = Ip(Vg - Vk) - Vk / Rk (one Newton iteration).
        vk += kC * (ip - vk * gk) / (1.0 + kC * (gm + gk));
        lastIp = table->current (vg - vk);
        return -(lastIp - table->ip0) * table->ra;
    }

    double cathode() const noexcept { return vk; }
    /** 0 at idle, about 1 at full plate swing (for the editor's valve glow). */
    double activity() const noexcept { return std::abs (lastIp - table->ip0) / std::max (1.0e-9, table->ip0); }

private:
    const TriodeTable* table = nullptr;
    double T = 1.0 / 192000.0, gk = 1.0 / 1500.0, kC = 0.0;
    double vk = 0.0, lastIp = 0.0;
};
} // namespace brn
