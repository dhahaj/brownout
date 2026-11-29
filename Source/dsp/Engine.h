#pragma once

// The complete Brownout signal path. An amp head has one input jack, so it runs in mono:
//
//   in (L+R)/2 -> input trim -> volts at the jack -> [oversampled: preamp valves -> tone stack
//   -> master -> phase inverter -> power valves -> output transformer] -> output level
//   -> standby / bypass -> every output channel
//
// The oversampling factor follows the host rate so the amp always runs at about 176-192 kHz
// (4x at 44.1/48 kHz, 2x at 88.2/96 kHz, none at 176.4/192 kHz). HQ doubles it.

#include "Amp.h"

#include <juce_dsp/juce_dsp.h>
#include <atomic>
#include <memory>
#include <vector>

namespace brn
{
struct EngineParams
{
    int voicing = 2;          // 0 Clean, 1 Chime, 2 Crunch, 3 Lead
    int tube = 0;             // 0 = the channel's stock valves, 1.. = powerTube (tube - 1)
    double gain = 0.5, bass = 0.5, mid = 0.5, treble = 0.5, presence = 0.5, depth = 0.3, master = 0.5;
    double bias = 0.5;        // 0 = cold, 1 = hot
    bool bright = false, tight = false, silicon = false;
    double inTrimDb = 0.0, outGainDb = 0.0;
    bool standby = false, bypass = false, hq = false;
};

/** Values the editor polls. Peaks are max-held (and the B+ min-held) until the editor reads them. */
struct MeterValues
{
    std::atomic<float> inPeak { 0.0f }, outPeak { 0.0f };
    std::atomic<float> supply { 1.0f };        // B+ relative to nominal
    std::atomic<float> stage[4] {};            // preamp valve activity, 0 idle .. ~1 full swing
    std::atomic<float> plateHeat { 0.0f };     // power valve plate dissipation, slow, 1 = a normal idle
    std::atomic<float> powerDrive { 0.0f };    // how hard the power valves are driven (0..~1.5)
    std::atomic<int> numStages { 2 };

    static void raiseMax (std::atomic<float>& a, float v) noexcept
    {
        float cur = a.load (std::memory_order_relaxed);
        while (v > cur && ! a.compare_exchange_weak (cur, v, std::memory_order_relaxed)) {}
    }

    static void lowerMin (std::atomic<float>& a, float v) noexcept
    {
        float cur = a.load (std::memory_order_relaxed);
        while (v < cur && ! a.compare_exchange_weak (cur, v, std::memory_order_relaxed)) {}
    }
};

class Engine
{
public:
    /** 0 dBFS at the input is this many volts at the amp's input jack (a hot humbucker peak). */
    static constexpr double inputVolts = 2.0;
    /** The power valves' full swing comes out at this level (-6 dBFS), leaving room for the
        bigger valves and the transformer's overshoot. */
    static constexpr double outputScale = 0.5;

    Engine();
    ~Engine();

    void prepare (double sampleRate, int maxBlockSize, bool hq);
    void reset();

    /** Process in place. Reads 'numIn' channels (1 or 2) and writes the amp to all 'numOut'. */
    void process (float* const* io, int numIn, int numOut, int numSamples, const EngineParams& p) noexcept;

    int getLatencySamples() const noexcept { return latency.load(); }
    int latencyFor (bool hq) const noexcept;

    /** Oversampling ratio used at a host rate (1, 2, 4, 8 or 16). */
    static int oversamplingFactor (double sampleRate, bool hq) noexcept;
    double getOversampledRate() const noexcept { return osRate; }

    MeterValues meters;

private:
    struct CtlSmooth
    {
        double v = 0.0, c = 0.0;
        void prepare (double ctlRate, double tau) noexcept { c = onePoleCoeff (tau, ctlRate); }
        double step (double target) noexcept
        {
            v = target + (v - target) * c;
            if (std::abs (v - target) < 1.0e-7)
                v = target;   // land exactly, so the "nothing changed" check can kick in
            return v;
        }
    };

    void setupRate (bool hq);
    void controlUpdate (const EngineParams& p, bool snap) noexcept;
    int stockTubeFor (const EngineParams& p) const noexcept;

    // Configuration
    double baseRate = 48000.0, osRate = 192000.0;
    int maxBlock = 512, ctlInterval = 64;
    bool activeHq = false, firstBlock = true, forceUpdate = true;
    int activeVoicing = 2;
    std::atomic<int> latency { 0 };

    std::unique_ptr<juce::dsp::Oversampling<float>> osUnits[2];
    juce::dsp::Oversampling<float>* os = nullptr;

    AmpModel amp;
    AmpControls applied;   // what the amp was last updated with

    // Control-rate smoothing (oversampled rate / ctlInterval)
    CtlSmooth gainSm, bassSm, midSm, trebleSm, presenceSm, depthSm, masterSm, biasSm;
    CtlSmooth brightSm, tightSm, rectSm;
    double tubeMorph[10] {};
    double morphCoeff = 0.0;
    double rail = 1.0, railDropCoeff = 0.0, railChargeValve = 0.0, railChargeSilicon = 0.0;
    double heat = 0.0, heatCoeff = 0.0;
    int ctlCountdown = 0;

    // Host-rate smoothing
    Smoothed inTrimSm, outSm;
    Fade bypassFade, duck, standbyFade;

    // Mono working buffer and the dry path (for the latency-aligned bypass)
    std::vector<float> mono;
    std::vector<float> dryBuf[2];
    int dryMask = 0, dryWrite = 0;
};
} // namespace brn
