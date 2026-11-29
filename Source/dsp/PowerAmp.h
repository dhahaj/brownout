#pragma once

// The power section: long-tailed-pair phase inverter, a push-pull pair of output valves,
// global negative feedback with Presence and Depth, the output transformer and the power supply.
//
//  * Each output valve follows the 3/2-power (Child-Langmuir) law from cutoff, so a cold bias
//    gives real crossover distortion and a hot bias more class-A behaviour.
//  * The phase inverter drives each valve's grid through a coupling capacitor. Grid current
//    charges it on big peaks, which pushes the valve colder for a while (blocking distortion).
//  * The plate "knee" limits the push-pull current; screen-grid and B+ sag lower that limit while
//    you dig in, the B+ sag (rectifier) more slowly and deeply than the screen.
//  * Negative feedback is solved without a delay: the loop equation is solved per sample with
//    Newton's method, so Presence and Depth (which reduce the feedback at the top and the
//    bottom) behave like the real controls, including how they change the clipping.
//  * The output transformer adds its low-frequency core saturation and its bandwidth limits.
//
// Grid voltages here are normalised to the valve's cutoff voltage (cutoff = -1, grid at the
// cathode = 0) and currents to the current at that point, so one model covers every valve type.

#include "Svf.h"

namespace brn
{
struct PowerTubeType
{
    const char* name;
    double knee;        // 0..1, softness of the plate knee (1 = hard)
    double headroom;    // plate-knee current relative to the current with the grid at the cathode
    double biasCold;    // idle operating point (fraction of the way from cutoff) at Bias 0
    double biasHot;     // ... and at Bias 100 %
    double cathodeBias; // 1 = cathode biased: the bias shifts colder as you play harder
    double sag;         // B+ sag sensitivity
    double screen;      // screen-grid compression near the knee
    double xfmr;        // output transformer low-end saturation
    double conduct;     // grid conduction stiffness
    double imbalance;   // matching of the pair (adds even harmonics)
};

inline constexpr int kNumPowerTubes = 5;

inline const PowerTubeType& powerTube (int index) noexcept
{
    static const PowerTubeType types[kNumPowerTubes] = {
        //  name     knee  head  cold  hot   cath  sag   scrn  xfmr  cond   imbal
        { "EL34",    0.45, 0.92, 0.07, 0.42, 0.0,  1.00, 0.40, 0.35, 260.0, 0.030 },
        { "6L6",     0.80, 1.05, 0.06, 0.38, 0.0,  0.80, 0.25, 0.25, 340.0, 0.020 },
        { "EL84",    0.30, 0.86, 0.20, 0.55, 1.0,  1.15, 0.55, 0.45, 180.0, 0.040 },
        { "6V6",     0.40, 0.86, 0.08, 0.44, 0.0,  1.25, 0.50, 0.50, 220.0, 0.035 },
        { "KT88",    0.95, 1.18, 0.05, 0.34, 0.0,  0.60, 0.15, 0.18, 420.0, 0.015 },
    };
    return types[clampv (index, 0, kNumPowerTubes - 1)];
}

/** Everything the power section needs, already smoothed by the engine. */
struct PowerAmpSettings
{
    // Circuit (from the amp voicing)
    double nfbDb = 8.0;         // global feedback at mid frequencies
    double presenceHz = 2500.0; // where Presence starts to lift
    double depthHz = 90.0;      // where Depth starts to lift
    double piGain = 0.55;       // phase-inverter gain, normalised drive per volt in
    double piHead = 1.6;        // phase-inverter swing limit (normalised)
    double piHard = 0.35;       // phase-inverter clipping knee
    double otHpHz = 25.0, otLpHz = 22000.0;
    double rsPt = 45e3, rgPt = 220e3, ccPt = 22e-9;   // PI output -> grid coupling
    // Valve type (morphed field by field)
    double knee = 0.45, headroom = 0.92, biasCold = 0.07, biasHot = 0.42, cathodeBias = 0.0;
    double sag = 1.0, screen = 0.4, xfmr = 0.35, conduct = 260.0, imbalance = 0.03;
    // Front panel
    double bias = 0.5, presence = 0.5, depth = 0.3;
    double rectifier = 0.0;     // 0 = valve rectifier (saggy), 1 = silicon (stiff)
};

class PowerAmp
{
public:
    void prepare (double fs) noexcept
    {
        sampleRate = fs;
        T = 1.0 / fs;
        inHp.setHighpass (warp (12.0, fs));
        xfLp.setLowpass (warp (90.0, fs));
        reset();
    }

    void reset() noexcept
    {
        inHp.reset(); presShelf.reset(); depthShelf.reset();
        otHp.reset(); otLp.reset(); xfLp.reset();
        vc1 = vc2 = 0.0;
        lastE = prevE = 0.0;
        supplyAvg = 2.0 * idle; supplySag = 1.0;
        screenLoad = 0.0; cathShift = 0.0; cathAvg = 2.0 * idle;
        lastI1 = lastI2 = idle;
        lastY = 0.0;
    }

    void update (const PowerAmpSettings& s) noexcept
    {
        set = s;

        // Operating point
        const double u0 = clampv (lerp (s.biasCold, s.biasHot, s.bias), 0.005, 0.95);
        zn0 = u0 - 1.0;
        idle = u0 * std::sqrt (u0);
        inorm = std::min (1.0, s.headroom);

        // Grid network between the phase inverter and each valve
        gLeak = 1.0 / s.rgPt;
        a = 1.0 / (1.0 + s.rsPt * gLeak);
        invA = 1.0 / a;
        kg = s.conduct;
        kgCurrent = s.conduct / s.rsPt;
        kc = T / s.ccPt;

        // Feedback amount: set from the loop gain at the nominal (50 %) bias, so moving the Bias
        // knob changes the loop gain the way it does in a real amp.
        const double uNom = clampv (lerp (s.biasCold, s.biasHot, 0.5), 0.005, 0.95);
        idleNominal = uNom * std::sqrt (uNom);
        const double g0 = s.piGain * a * 2.0 * 1.5 * std::sqrt (uNom) / inorm;
        beta = (dbToGain (s.nfbDb) - 1.0) / std::max (1.0e-6, g0);

        // Presence and Depth take feedback away at the top and the bottom.
        const double p = 0.92 * clampv (s.presence, 0.0, 1.0);
        const double d = 0.92 * clampv (s.depth, 0.0, 1.0);
        presShelf.set (warp (s.presenceHz, sampleRate), 1.0, 1.0 - p);
        depthShelf.set (warp (s.depthHz, sampleRate), 1.0 - d, 1.0);

        // Power supply: a valve rectifier sags deeper and recovers more slowly than silicon.
        const double r = clampv (s.rectifier, 0.0, 1.0);
        sagDepth = s.sag * lerp (0.24, 0.06, r);
        sagAtt = onePoleCoeff (lerp (0.018, 0.006, r), sampleRate);
        sagRel = onePoleCoeff (lerp (0.160, 0.060, r), sampleRate);
        screenAtt = onePoleCoeff (0.002, sampleRate);
        screenRel = onePoleCoeff (0.050, sampleRate);
        cathCoeff = onePoleCoeff (0.025, sampleRate);

        otHp.setHighpass (warp (s.otHpHz, sampleRate));
        otLp.setLowpass (warp (std::min (s.otLpHz, 0.45 * sampleRate), sampleRate), 1.3);
    }

    /** x: phase-inverter input in volts (after the master volume). Returns the output where
        +-1 is the valves' full swing at nominal B+. */
    double process (double x) noexcept
    {
        x = inHp.process (x);

        // Feedback path is affine in the output: fb = H * y + C
        const double hP = presShelf.instantGain(), cP = presShelf.instantOffset();
        const double hD = depthShelf.instantGain(), cD = depthShelf.instantOffset();
        const double H = beta * hD * hP;
        const double C = beta * (hD * cP + cD);
        const double r = x - C;

        // Solve e + H * F(e) = r (F rises monotonically, so this is well behaved). The guess
        // extrapolates the last two solutions, which usually lands within the tolerance at once.
        double e = 2.0 * lastE - prevE;
        Eval ev;
        const double tol = 1.0e-6 * (1.0 + std::abs (r));
        for (int it = 0; it < 6; ++it)
        {
            forward (e, ev);
            const double g = e + H * ev.y - r;
            if (std::abs (g) < tol)
                break;
            e -= g / (1.0 + H * ev.dy);
        }
        prevE = lastE;
        lastE = e;
        const double y = ev.y;

        // Commit the states with the solved values.
        depthShelf.process (presShelf.process (y));
        vc1 += kc * ((ev.z1 - ev.bias) * gLeak + kgCurrent * (ev.z1 > 0.0 ? ev.z1 * ev.z1 : 0.0));
        vc2 += kc * ((ev.z2 - ev.bias) * gLeak + kgCurrent * (ev.z2 > 0.0 ? ev.z2 * ev.z2 : 0.0));

        const double supply = ev.i1 + ev.i2;
        supplyAvg = supply + (supplyAvg - supply) * (supply > supplyAvg ? sagAtt : sagRel);
        supplySag = 1.0 / (1.0 + sagDepth * std::max (0.0, supplyAvg - 2.0 * idle));

        const double load = std::max (0.0, std::abs (ev.x) - 0.65);
        const double scr = load * load;
        screenLoad = scr + (screenLoad - scr) * (scr > screenLoad ? screenAtt : screenRel);

        if (set.cathodeBias > 0.0)
        {
            cathAvg = supply + (cathAvg - supply) * cathCoeff;
            cathShift = set.cathodeBias * clampv ((cathAvg - 2.0 * idle) * 0.3 / std::max (0.05, idle), -0.1, 0.3);
        }
        else
        {
            cathShift = 0.0;
        }
        lastI1 = ev.i1; lastI2 = ev.i2;

        // Output transformer
        double o = y;
        const double low = xfLp.process (o);
        constexpr double xfHead = 0.9;
        o += set.xfmr * (xfHead * softSat (low / xfHead, 0.2) - low);
        o = otHp.process (o);
        o = otLp.process (o);
        lastY = o;
        return o;
    }

    /** Scales the whole supply, for the standby switch (1 = normal, lower while the filter
        capacitors charge or discharge). */
    void setRail (double r) noexcept { rail = clampv (r, 0.05, 1.0); }

    /** B+ relative to nominal (1 = no sag). */
    double supplyLevel() const noexcept { return supplySag * rail; }
    /** Average plate current of the pair relative to the full-power peak (for the editor). */
    double plateCurrent() const noexcept { return 0.5 * (lastI1 + lastI2); }
    /** Idle current at the current bias (fraction of the peak current). */
    double idleCurrent() const noexcept { return idle; }
    /** Idle current at the nominal (50 %) bias: a normal, healthy idle for this valve type. */
    double nominalIdleCurrent() const noexcept { return idleNominal; }

private:
    struct Eval
    {
        double y = 0, dy = 0, x = 0, z1 = 0, z2 = 0, i1 = 0, i2 = 0, bias = 0;
    };

    /** Grid voltage (relative to the cathode, normalised) for a source voltage w, and its slope. */
    void grid (double w, double bias, double& z, double& dz) const noexcept
    {
        z = bias + a * w;
        dz = a;
        if (z > 0.0)
        {
            const double q = w + bias * invA;
            const double root = std::sqrt (invA * invA + 4.0 * kg * q);
            z = 2.0 * q / (invA + root);
            dz = 1.0 / (invA + 2.0 * kg * z);
        }
    }

    void forward (double e, Eval& ev) const noexcept
    {
        const double sp = supplySag * rail;
        const double head = set.piHead * std::sqrt (sp);
        const double pin = set.piGain * e / head;
        const double dPi = head * softSat (pin, set.piHard);
        const double dPiDe = set.piGain * softSatSlope (pin, set.piHard);

        const double bias = zn0 - cathShift;
        const double scr = std::max (0.55, 1.0 - set.screen * screenLoad);
        const double kPush = 1.0 + set.imbalance, kPull = 1.0 - set.imbalance;

        double z1, dz1, z2, dz2;
        grid (dPi * kPush - vc1, bias, z1, dz1);
        grid (-dPi * kPull - vc2, bias, z2, dz2);

        const double u1 = std::max (0.0, 1.0 + z1), u2 = std::max (0.0, 1.0 + z2);
        const double s1 = std::sqrt (u1), s2 = std::sqrt (u2);
        const double i1 = scr * u1 * s1, i2 = scr * u2 * s2;
        const double di1 = scr * 1.5 * s1, di2 = scr * 1.5 * s2;

        const double idiff = i1 - i2;
        const double dIdiff = di1 * dz1 * kPush + di2 * dz2 * kPull;

        const double ik = set.headroom * sp;
        const double xk = idiff / ik;
        const double sat = softSat (xk, set.knee);
        const double dsat = softSatSlope (xk, set.knee);

        ev.y = ik * sat / inorm;
        ev.dy = dsat * dIdiff * dPiDe / inorm;
        ev.x = xk;
        ev.z1 = z1; ev.z2 = z2;
        ev.i1 = i1; ev.i2 = i2;
        ev.bias = bias;
    }

    PowerAmpSettings set;
    double sampleRate = 192000.0, T = 1.0 / 192000.0;
    double zn0 = -0.8, idle = 0.09, idleNominal = 0.09, inorm = 1.0;
    double gLeak = 1.0 / 220e3, a = 0.83, invA = 1.2, kg = 260.0, kgCurrent = 0.0, kc = 0.0;
    double beta = 1.0;
    double sagDepth = 0.2, sagAtt = 0.0, sagRel = 0.0, screenAtt = 0.0, screenRel = 0.0, cathCoeff = 0.0;

    double vc1 = 0.0, vc2 = 0.0, lastE = 0.0, prevE = 0.0, rail = 1.0;
    double supplyAvg = 0.0, supplySag = 1.0, screenLoad = 0.0, cathShift = 0.0, cathAvg = 0.0;
    double lastI1 = 0.0, lastI2 = 0.0, lastY = 0.0;

    OnePole inHp, presShelf, depthShelf, otHp, xfLp;
    Svf otLp;
};
} // namespace brn
