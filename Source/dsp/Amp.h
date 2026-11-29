#pragma once

// One complete amp head at the internal (oversampled) rate:
//
//   input -> preamp valve stages (with the gain pot, bright cap and coupling networks between
//   them) -> [cathode follower] -> tone stack -> master volume -> phase inverter -> output valves
//   -> output transformer
//
// The four channels are four different preamp circuits, each with its own tone stack values and
// power-section feedback, described as plain data below. All voltages are in volts.

#include "Triode.h"
#include "ToneStack.h"
#include "PowerAmp.h"
#include <array>
#include <utility>

namespace brn
{
enum class Net
{
    direct,    // grid fed straight from the input jack (through the grid stopper)
    pot,       // coupling cap -> gain pot (with optional bright cap) -> grid
    divider,   // coupling cap -> fixed divider (with optional bright cap) -> grid
    coupled    // coupling cap straight onto the grid, with a grid-leak resistor
};

struct StageDef
{
    Net net = Net::direct;
    double vb = 300.0, ra = 100e3, rk = 1.5e3, ck = 22e-6;   // ck <= 0: unbypassed cathode
    double rStop = 33e3;     // grid stopper
    double cc = 22e-9;       // coupling cap (in front of pot / divider, or at the grid)
    double r1 = 1e6;         // pot track, divider series resistor, or grid leak
    double r2 = 1e6;         // divider shunt resistor
    double cBright = 0.0;    // bright cap across the pot's upper part or the divider's series resistor
};

struct AmpVoicing
{
    const char* name;
    const char* blurb;
    int numStages;
    std::array<StageDef, 4> stages;
    int toneAfter;           // stage whose output feeds the tone stack
    bool cathodeFollower;    // cathode follower between that stage and the tone stack
    ToneStackParts tone;
    double trebleTaper, midTaper, bassTaper;   // audio-taper bases (1 = linear pot)
    double gainTaper;        // audio-taper base of the gain pot
    double brightCap;        // the Bright switch's capacitor across the gain pot
    double postLoss;         // fixed loss after the preamp (mixing resistors and the like)
    double outputTrim;       // evens out the channels' output levels (dB)
    // Power section
    double nfbDb, presenceHz, depthHz, piGain, piHead, otHpHz, otLpHz, rsPt, rgPt, ccPt;
    int stockTube;           // the power valves this circuit was born with (see powerTube())
};

inline constexpr int kNumVoicings = 4;

inline const AmpVoicing& ampVoicing (int index) noexcept
{
    static const AmpVoicing v[kNumVoicings] = {
        // ---- CLEAN: two stages, the tone stack between them, lots of feedback in the power amp.
        { "Clean", "Two stages, tone stack up front, big and stiff. Bright switch shines at low gain.",
          2,
          {{ { Net::direct, 270.0, 100e3, 1.5e3, 25e-6, 68e3, 0.0, 1e6, 1e6, 0.0 },
             { Net::pot,    270.0, 100e3, 1.5e3, 25e-6, 10e3, 47e-9, 1e6, 1e6, 0.0 } }},
          0, false,
          { 250e3, 250e3, 10e3, 100e3, 250e-12, 100e-9, 47e-9 },
          1.0, 1.0, 20.0, 30.0, 120e-12, 0.5, 6.0,
          14.0, 3500.0, 100.0, 0.50, 1.7, 20.0, 25000.0, 50e3, 220e3, 100e-9, 1 },

        // ---- CHIME: gain stage, volume, recovery stage, cathode follower into a bright stack,
        //      very little feedback and (by default) cathode-biased EL84s.
        { "Chime", "Bright, jangly and compressed. Breaks up early and stays sparkly.",
          2,
          {{ { Net::direct, 280.0, 100e3, 1.5e3, 25e-6, 33e3, 0.0, 1e6, 1e6, 0.0 },
             { Net::pot,    280.0, 220e3, 1.8e3, 1.0e-6, 10e3, 4.7e-9, 1e6, 1e6, 0.0 } }},
          1, true,
          { 1e6, 1e6, 10e3, 100e3, 100e-12, 10e-9, 22e-9 },
          1.0, 1.0, 20.0, 30.0, 100e-12, 0.35, -2.5,
          4.0, 2000.0, 120.0, 0.60, 1.4, 45.0, 18000.0, 60e3, 470e3, 47e-9, 2 },

        // ---- CRUNCH: bright-cathode first stage, gain pot with a bright cap, second stage,
        //      cathode follower into the mid-forward stack.
        { "Crunch", "Classic mid-forward crunch. Rhythm at low gain, singing leads up top.",
          2,
          {{ { Net::direct, 300.0, 100e3, 2.7e3, 0.68e-6, 68e3, 0.0, 1e6, 1e6, 0.0 },
             { Net::pot,    300.0, 100e3, 820.0, 2.2e-6, 10e3, 22e-9, 1e6, 1e6, 0.0 } }},
          1, true,
          { 220e3, 1e6, 25e3, 33e3, 470e-12, 22e-9, 22e-9 },
          1.0, 1.0, 20.0, 30.0, 470e-12, 0.35, 1.5,
          8.0, 2200.0, 90.0, 0.55, 1.6, 28.0, 22000.0, 45e3, 220e3, 22e-9, 0 },

        // ---- LEAD: four stages with a cold clipper and small coupling caps for a tight low end.
        { "Lead", "Four cascaded stages and a cold clipper. Tight, saturated, endless sustain.",
          4,
          {{ { Net::direct,  300.0, 100e3, 1.8e3, 1.0e-6, 68e3, 0.0, 1e6, 1e6, 0.0 },
             { Net::pot,     300.0, 100e3, 1.5e3, 1.0e-6, 10e3, 4.7e-9, 1e6, 1e6, 0.0 },
             { Net::divider, 300.0, 100e3, 10e3, 0.0, 10e3, 22e-9, 680e3, 220e3, 470e-12 },
             { Net::divider, 300.0, 100e3, 1.5e3, 0.68e-6, 10e3, 22e-9, 1e6, 470e3, 0.0 } }},
          3, true,
          { 220e3, 1e6, 25e3, 47e3, 470e-12, 22e-9, 22e-9 },
          1.0, 1.0, 20.0, 300.0, 180e-12, 0.25, -2.0,
          9.0, 2500.0, 85.0, 0.55, 1.6, 30.0, 22000.0, 45e3, 220e3, 22e-9, 1 },
    };
    return v[clampv (index, 0, kNumVoicings - 1)];
}

/** Front-panel state, already smoothed by the engine (all knobs 0..1). */
struct AmpControls
{
    double gain = 0.5, bass = 0.5, mid = 0.5, treble = 0.5, presence = 0.5, depth = 0.3, master = 0.4;
    double bias = 0.5, bright = 0.0, tight = 0.0, rectifier = 0.0;
    PowerTubeType tube = powerTube (0);
};

/** The triode tables for every stage of every voicing, built once per process. */
class TriodeBank
{
public:
    static const TriodeBank& get()
    {
        static const TriodeBank bank;
        return bank;
    }

    const TriodeTable* table (int voicing, int stage) const noexcept
    {
        return tables[(size_t) index[(size_t) clampv (voicing, 0, kNumVoicings - 1)][(size_t) clampv (stage, 0, 3)]].get();
    }

private:
    TriodeBank()
    {
        for (int v = 0; v < kNumVoicings; ++v)
        {
            const auto& def = ampVoicing (v);
            for (int s = 0; s < 4; ++s)
            {
                const auto& st = def.stages[(size_t) std::min (s, def.numStages - 1)];
                int found = -1;
                auto close = [] (double x, double y) { return std::abs (x - y) <= 1.0e-9 * std::abs (y); };
                for (int k = 0; k < (int) tables.size(); ++k)
                {
                    const auto& t = *tables[(size_t) k];
                    if (close (t.vb, st.vb) && close (t.ra, st.ra) && close (t.rk, st.rk))
                        found = k;
                }
                if (found < 0)
                {
                    auto t = std::make_unique<TriodeTable>();
                    t->build (k12AX7, st.vb, st.ra, st.rk);
                    tables.push_back (std::move (t));
                    found = (int) tables.size() - 1;
                }
                index[(size_t) v][(size_t) s] = found;
            }
        }
    }

    std::vector<std::unique_ptr<TriodeTable>> tables;
    std::array<std::array<int, 4>, kNumVoicings> index {};
};

class AmpModel
{
public:
    /** Input source impedance (guitar pickup and cable), used by the first grid. */
    static constexpr double kSourceZ = 10e3;

    void prepare (double fs, int voicingIndex) noexcept
    {
        sampleRate = fs;
        masterCoeff = onePoleCoeff (0.0007, fs);
        inHp.setHighpass (warp (20.0, fs));
        tone.prepare (fs);
        power.prepare (fs);
        for (auto& g : grids)
            g.prepare (fs);
        setVoicing (voicingIndex);
    }

    /** Switch circuits. Call while the output is muted: the states start from rest. */
    void setVoicing (int index) noexcept
    {
        voicing = clampv (index, 0, kNumVoicings - 1);
        def = &ampVoicing (voicing);
        const auto& bank = TriodeBank::get();
        for (int s = 0; s < def->numStages; ++s)
        {
            stages[(size_t) s].prepare (bank.table (voicing, s), sampleRate);
            stages[(size_t) s].setBypass (def->stages[(size_t) s].ck);
        }
        trimGain = dbToGain (def->outputTrim);
        configured = false;
        reset();
    }

    int getVoicing() const noexcept { return voicing; }

    void reset() noexcept
    {
        inHp.reset();
        for (int s = 0; s < 4; ++s)
        {
            grids[(size_t) s].reset();
            netHp[(size_t) s].reset();
            netShelf[(size_t) s].reset();
            if (s < def->numStages)
                stages[(size_t) s].reset();
        }
        tone.reset();
        power.reset();
    }

    /** Recompute everything that depends on the controls (call at control rate). */
    void update (const AmpControls& c) noexcept
    {
        const auto& bank = TriodeBank::get();
        const double tightHz = logLerp (20.0, 160.0, c.tight);
        inHp.setHighpass (warp (tightHz, sampleRate));

        double prevROut = kSourceZ;
        for (int s = 0; s < def->numStages; ++s)
        {
            const auto& st = def->stages[(size_t) s];
            const auto* tbl = bank.table (voicing, s);
            auto& grid = grids[(size_t) s];

            if (s == 0)
            {
                // Tight: a smaller cathode bypass cap on the first stage gives the lows less gain.
                const double ck = st.ck > 0.0 ? st.ck * std::pow (std::min (1.0, 0.47e-6 / st.ck), c.tight) : 0.0;
                stages[0].setBypass (ck);
            }

            switch (st.net)
            {
                case Net::direct:
                    grid.configure (prevROut + st.rStop, st.r1, 0.0, tbl->cIn);
                    break;

                case Net::coupled:
                    grid.configure (prevROut + st.rStop, st.r1, st.cc, tbl->cIn);
                    break;

                case Net::pot:
                case Net::divider:
                {
                    double frac, rTotal, cb;
                    if (st.net == Net::pot)
                    {
                        frac = std::max (1.0e-4, audioTaper (c.gain, def->gainTaper));
                        rTotal = st.r1;
                        cb = def->brightCap * c.bright + st.cBright;
                    }
                    else
                    {
                        frac = st.r2 / (st.r1 + st.r2);
                        rTotal = st.r1 + st.r2;
                        cb = st.cBright;
                    }
                    const double rHigh = (1.0 - frac) * rTotal, rLow = frac * rTotal;
                    const double rTh = rHigh * rLow / std::max (1.0, rHigh + rLow);

                    netHp[(size_t) s].setHighpass (warp (1.0 / (twoPi * st.cc * (rTotal + prevROut)), sampleRate));
                    // H = frac (1 + s Rhigh Cb) / (1 + s Rth Cb): a shelf from 'frac' up to 1.
                    if (cb > 1.0e-14 && rTh > 1.0)
                        netShelf[(size_t) s].set (warp (1.0 / (twoPi * rTh * cb), sampleRate), frac, 1.0);
                    else
                        netShelf[(size_t) s].set (warp (1000.0, sampleRate), frac, frac);

                    grid.configure (rTh + prevROut * frac * frac + st.rStop, 1.0e9, 0.0, tbl->cIn);
                    break;
                }
            }
            prevROut = tbl->rOut;
            if (s == def->toneAfter && def->cathodeFollower)
                prevROut = 600.0;
        }

        tone.set (def->tone, audioTaper (c.treble, def->trebleTaper), audioTaper (c.mid, def->midTaper),
                  audioTaper (c.bass, def->bassTaper));

        masterTarget = def->postLoss * audioTaper (c.master, 100.0);
        if (! configured)
            masterGain = masterTarget;

        PowerAmpSettings ps;
        ps.nfbDb = def->nfbDb; ps.presenceHz = def->presenceHz; ps.depthHz = def->depthHz;
        ps.piGain = def->piGain; ps.piHead = def->piHead; ps.otHpHz = def->otHpHz; ps.otLpHz = def->otLpHz;
        ps.rsPt = def->rsPt; ps.rgPt = def->rgPt; ps.ccPt = def->ccPt;
        ps.knee = c.tube.knee; ps.headroom = c.tube.headroom; ps.biasCold = c.tube.biasCold; ps.biasHot = c.tube.biasHot;
        ps.cathodeBias = c.tube.cathodeBias; ps.sag = c.tube.sag; ps.screen = c.tube.screen; ps.xfmr = c.tube.xfmr;
        ps.conduct = c.tube.conduct; ps.imbalance = c.tube.imbalance;
        ps.bias = c.bias; ps.presence = c.presence; ps.depth = c.depth; ps.rectifier = c.rectifier;
        power.update (ps);
        configured = true;
    }

    /** x: input in volts at the jack. Returns the power-amp output (+-1 = full swing). */
    double process (double x) noexcept
    {
        x = inHp.process (x);
        for (int s = 0; s < def->numStages; ++s)
        {
            const auto& st = def->stages[(size_t) s];
            auto& stage = stages[(size_t) s];
            double u = x;
            if (st.net == Net::pot || st.net == Net::divider)
                u = netShelf[(size_t) s].process (netHp[(size_t) s].process (u));
            x = stage.process (grids[(size_t) s].process (u, stage.cathode()));

            if (s == def->toneAfter)
            {
                if (def->cathodeFollower)
                    x = cathodeFollower (x);
                x = tone.process (x);
            }
        }
        masterGain = masterTarget + (masterGain - masterTarget) * masterCoeff;
        preOut = x * masterGain;
        return power.process (preOut) * trimGain;
    }

    void setRail (double r) noexcept { power.setRail (r); }

    int numStages() const noexcept { return def->numStages; }
    double stageActivity (int s) const noexcept { return s < def->numStages ? stages[(size_t) s].activity() : 0.0; }
    const PowerAmp& powerAmp() const noexcept { return power; }

private:
    /** The follower tracks its grid until the valve runs out of plate voltage on big positive
        swings, which rounds those peaks off. */
    static double cathodeFollower (double x) noexcept
    {
        constexpr double knee = 45.0, room = 35.0;
        if (x <= knee)
            return 0.98 * x;
        const double over = x - knee;
        return 0.98 * (knee + over / (1.0 + over / room));
    }

    double sampleRate = 192000.0;
    int voicing = 2;
    const AmpVoicing* def = &ampVoicing (2);
    bool configured = false;

    OnePole inHp;
    std::array<GridInput, 4> grids;
    std::array<TriodeStage, 4> stages;
    std::array<OnePole, 4> netHp, netShelf;
    ToneStack tone;
    PowerAmp power;
    double masterGain = 0.1, masterTarget = 0.1, masterCoeff = 0.0, preOut = 0.0, trimGain = 1.0;
};
} // namespace brn
