#include "Engine.h"

namespace brn
{
namespace
{
    // Power valve types are morphed field by field, so swapping valves never clicks.
    constexpr int kTubeFields = 10;

    void tubeToFields (const PowerTubeType& t, double* f) noexcept
    {
        f[0] = t.knee;  f[1] = t.headroom;  f[2] = t.biasCold;  f[3] = t.biasHot;  f[4] = t.cathodeBias;
        f[5] = t.sag;   f[6] = t.screen;    f[7] = t.xfmr;      f[8] = t.conduct;  f[9] = t.imbalance;
    }

    PowerTubeType fieldsToTube (const double* f, const char* name) noexcept
    {
        return { name, f[0], f[1], f[2], f[3], f[4], f[5], f[6], f[7], f[8], f[9] };
    }

    bool same (double a, double b) noexcept { return std::abs (a - b) < 1.0e-12; }

    bool sameControls (const AmpControls& a, const AmpControls& b) noexcept
    {
        double fa[kTubeFields], fb[kTubeFields];
        tubeToFields (a.tube, fa);
        tubeToFields (b.tube, fb);
        for (int i = 0; i < kTubeFields; ++i)
            if (! same (fa[i], fb[i]))
                return false;
        return same (a.gain, b.gain) && same (a.bass, b.bass) && same (a.mid, b.mid) && same (a.treble, b.treble)
            && same (a.presence, b.presence) && same (a.depth, b.depth) && same (a.master, b.master)
            && same (a.bias, b.bias) && same (a.bright, b.bright) && same (a.tight, b.tight)
            && same (a.rectifier, b.rectifier);
    }
} // namespace

Engine::Engine()
{
    // Solve the valve tables now, so it never happens on the audio thread.
    TriodeBank::get();
}

Engine::~Engine() = default;

int Engine::oversamplingFactor (double sampleRate, bool hq) noexcept
{
    int f = 1;
    while (sampleRate * f < 170000.0 && f < 16)
        f *= 2;
    return hq ? std::min (16, f * 2) : f;
}

int Engine::latencyFor (bool hq) const noexcept
{
    auto* o = osUnits[hq ? 1 : 0].get();
    return o != nullptr ? (int) std::lround (o->getLatencyInSamples()) : 0;
}

void Engine::prepare (double sampleRate, int maxBlockSize, bool hq)
{
    baseRate = sampleRate > 0.0 ? sampleRate : 48000.0;
    maxBlock = std::max (1, maxBlockSize);

    using OS = juce::dsp::Oversampling<float>;
    for (int q = 0; q < 2; ++q)
    {
        const int factor = oversamplingFactor (baseRate, q == 1);
        size_t stages = 0;
        while ((1 << stages) < factor)
            ++stages;
        osUnits[q] = std::make_unique<OS> (1, stages, OS::filterHalfBandPolyphaseIIR, true, true);
        osUnits[q]->initProcessing ((size_t) maxBlock);
    }

    mono.assign ((size_t) maxBlock, 0.0f);
    const int maxLat = std::max (latencyFor (false), latencyFor (true));
    int size = 1;
    while (size < maxLat + maxBlock + 16)
        size <<= 1;
    for (auto& b : dryBuf)
        b.assign ((size_t) size, 0.0f);
    dryMask = size - 1;
    dryWrite = 0;

    inTrimSm.prepare (baseRate, 0.02);
    outSm.prepare (baseRate, 0.02);
    bypassFade.prepare (baseRate, 0.02);
    duck.prepare (baseRate, 0.008);
    standbyFade.prepare (baseRate, 0.15);

    activeVoicing = amp.getVoicing();
    setupRate (hq);
    reset();
}

void Engine::setupRate (bool hq)
{
    activeHq = hq;
    os = osUnits[hq ? 1 : 0].get();
    osRate = baseRate * (double) os->getOversamplingFactor();
    ctlInterval = juce::jlimit (8, 256, (int) std::lround (osRate / 3000.0));
    const double ctlRate = osRate / ctlInterval;

    amp.prepare (osRate, activeVoicing);
    for (auto* s : { &gainSm, &bassSm, &midSm, &trebleSm, &presenceSm, &depthSm, &masterSm, &biasSm })
        s->prepare (ctlRate, 0.025);
    for (auto* s : { &brightSm, &tightSm, &rectSm })
        s->prepare (ctlRate, 0.03);
    morphCoeff = onePoleCoeff (0.04, ctlRate);
    railDropCoeff = onePoleCoeff (0.07, ctlRate);
    railChargeValve = onePoleCoeff (0.22, ctlRate);     // a valve rectifier takes its time
    railChargeSilicon = onePoleCoeff (0.07, ctlRate);
    heatCoeff = onePoleCoeff (0.6, ctlRate);
    ctlCountdown = 0;
    forceUpdate = true;

    os->reset();
    latency.store (latencyFor (hq));
}

void Engine::reset()
{
    amp.reset();
    for (auto& o : osUnits)
        if (o != nullptr)
            o->reset();
    for (auto& b : dryBuf)
        std::fill (b.begin(), b.end(), 0.0f);
    heat = 0.0;
    ctlCountdown = 0;
    firstBlock = true;
}

int Engine::stockTubeFor (const EngineParams& p) const noexcept
{
    return p.tube <= 0 ? ampVoicing (activeVoicing).stockTube : std::min (kNumPowerTubes - 1, p.tube - 1);
}

void Engine::controlUpdate (const EngineParams& p, bool snap) noexcept
{
    auto st = [snap] (CtlSmooth& s, double target) { return snap ? (s.v = target) : s.step (target); };

    AmpControls c;
    c.gain      = st (gainSm, p.gain);
    c.bass      = st (bassSm, p.bass);
    c.mid       = st (midSm, p.mid);
    c.treble    = st (trebleSm, p.treble);
    c.presence  = st (presenceSm, p.presence);
    c.depth     = st (depthSm, p.depth);
    c.master    = st (masterSm, p.master);
    c.bias      = st (biasSm, p.bias);
    c.bright    = st (brightSm, p.bright ? 1.0 : 0.0);
    c.tight     = st (tightSm, p.tight ? 1.0 : 0.0);
    c.rectifier = st (rectSm, p.silicon ? 1.0 : 0.0);

    const auto& target = powerTube (stockTubeFor (p));
    double tf[kTubeFields];
    tubeToFields (target, tf);
    for (int i = 0; i < kTubeFields; ++i)
    {
        tubeMorph[i] = snap ? tf[i] : tf[i] + (tubeMorph[i] - tf[i]) * morphCoeff;
        if (std::abs (tubeMorph[i] - tf[i]) < 1.0e-9)
            tubeMorph[i] = tf[i];
    }
    c.tube = fieldsToTube (tubeMorph, target.name);

    // The coefficient update is the expensive part, so it only runs while something moves.
    if (snap || forceUpdate || ! sameControls (c, applied))
    {
        amp.update (c);
        applied = c;
        forceUpdate = false;
    }

    // Standby: the B+ collapses when you flip to standby and charges back up when you play.
    const double railTarget = p.standby ? 0.25 : 1.0;
    if (snap)
    {
        rail = railTarget;
    }
    else if (! same (rail, railTarget))
    {
        const double k = railTarget < rail ? railDropCoeff : lerp (railChargeValve, railChargeSilicon, c.rectifier);
        rail = railTarget + (rail - railTarget) * k;
        if (std::abs (rail - railTarget) < 1.0e-6)
            rail = railTarget;
    }
    amp.setRail (rail);

    // Slow average of the plate dissipation, relative to a normal idle, for the editor's glowing
    // plates. Under drive the plate voltage swings down as the current swings up, so the current
    // above idle only counts half; with the B+ gone in standby the plates cool off.
    const auto& pa = amp.powerAmp();
    const double idle = pa.idleCurrent();
    const double dissipation = rail * rail * (idle + 0.5 * (pa.plateCurrent() - idle));
    const double ip = dissipation / std::max (1.0e-3, pa.nominalIdleCurrent());
    heat = snap ? ip : ip + (heat - ip) * heatCoeff;
}

void Engine::process (float* const* io, int numIn, int numOut, int numSamples, const EngineParams& p) noexcept
{
    numIn = juce::jlimit (0, 2, numIn);
    numOut = juce::jlimit (0, 2, numOut);
    if (numSamples <= 0 || numOut == 0 || os == nullptr)
        return;

    if (numSamples > maxBlock)
    {
        const int numCh = std::max (numIn, numOut);
        for (int start = 0; start < numSamples; start += maxBlock)
        {
            float* ptrs[2] = { io[0] + start, numCh > 1 ? io[1] + start : nullptr };
            process (ptrs, numIn, numOut, std::min (maxBlock, numSamples - start), p);
        }
        return;
    }

    // ---- Channel and quality changes: duck the output, swap at a block boundary.
    const int wantVoicing = clampv (p.voicing, 0, kNumVoicings - 1);
    const bool pending = wantVoicing != activeVoicing || p.hq != activeHq;
    auto applySwitch = [&]
    {
        const bool voicingChanged = wantVoicing != activeVoicing;
        activeVoicing = wantVoicing;
        if (p.hq != activeHq)
            setupRate (p.hq);   // prepares the amp at the new rate, with the new channel
        else if (voicingChanged)
            amp.setVoicing (activeVoicing);
        controlUpdate (p, true);
    };

    if (firstBlock)
    {
        if (pending)
            applySwitch();
        duck.snap (1.0);
    }
    else if (pending && duck.value <= 0.0)
    {
        applySwitch();
        duck.setTarget (1.0);
    }
    else
    {
        duck.setTarget (pending ? 0.0 : 1.0);
    }

    // ---- Host-rate targets
    inTrimSm.setTarget (dbToGain (p.inTrimDb));
    outSm.setTarget (dbToGain (p.outGainDb) * outputScale);
    bypassFade.setTarget (p.bypass ? 1.0 : 0.0);
    standbyFade.setTarget (p.standby ? 0.0 : 1.0);
    standbyFade.step = 1.0 / ((p.standby ? 0.15 : 0.03) * baseRate);   // dies away, snaps back

    if (firstBlock)
    {
        inTrimSm.snap (inTrimSm.target);
        outSm.snap (outSm.target);
        bypassFade.snap (bypassFade.target);
        standbyFade.snap (standbyFade.target);
        controlUpdate (p, true);
        ctlCountdown = ctlInterval;
        firstBlock = false;
    }

    // ---- 1. Mono input (an amp has one jack), dry copy for the bypass, input meter
    const int lat = latency.load();
    const float inMix = numIn > 1 ? 0.5f : 1.0f;
    float inPk = 0.0f;
    for (int i = 0; i < numSamples; ++i)
    {
        float s = 0.0f;
        for (int c = 0; c < numIn; ++c)
        {
            const float x = io[c][i];
            dryBuf[c][(size_t) ((dryWrite + i) & dryMask)] = x;
            s += x;
        }
        const float v = (float) (s * inMix * inTrimSm.next());
        inPk = std::max (inPk, std::abs (v));
        mono[(size_t) i] = (float) (v * inputVolts);
    }

    // ---- 2. The amp, oversampled
    float* monoPtr = mono.data();
    juce::dsp::AudioBlock<float> block (&monoPtr, 1, (size_t) numSamples);
    auto up = os->processSamplesUp (block);
    float* x = up.getChannelPointer (0);
    const int nOS = (int) up.getNumSamples();

    const int stages = amp.numStages();
    float stagePk[4] = {}, minSupply = 2.0f, drivePk = 0.0f;
    double sum = 0.0;
    for (int i = 0; i < nOS;)
    {
        if (ctlCountdown <= 0)
        {
            controlUpdate (p, false);
            ctlCountdown = ctlInterval;
            for (int s = 0; s < stages; ++s)
                stagePk[s] = std::max (stagePk[s], (float) amp.stageActivity (s));
            minSupply = std::min (minSupply, (float) amp.powerAmp().supplyLevel());
        }
        const int n = std::min (nOS - i, ctlCountdown);
        for (int k = 0; k < n; ++k, ++i)
        {
            const double y = amp.process ((double) x[i]);
            sum += y;
            drivePk = std::max (drivePk, (float) std::abs (y));
            x[i] = (float) y;
        }
        ctlCountdown -= n;
    }

    if (! std::isfinite (sum))
    {
        // Should never happen; if it ever does, recover instead of hissing NaNs forever.
        std::fill (x, x + nOS, 0.0f);
        amp.reset();
        os->reset();
        drivePk = 0.0f;
    }

    os->processSamplesDown (block);

    // ---- 3. Output level, standby, bypass, every output channel
    float outPk = 0.0f;
    for (int i = 0; i < numSamples; ++i)
    {
        const double wet = (double) mono[(size_t) i] * outSm.next() * standbyFade.next();
        const double bp = bypassFade.next();
        const double dk = duck.next();
        for (int c = 0; c < numOut; ++c)
        {
            const double dry = numIn > 0 ? (double) dryBuf[std::min (c, numIn - 1)][(size_t) ((dryWrite + i - lat) & dryMask)] : 0.0;
            const float out = (float) ((wet + (dry - wet) * bp) * dk);
            io[c][i] = out;
            outPk = std::max (outPk, std::abs (out));
        }
    }
    dryWrite = (dryWrite + numSamples) & dryMask;

    // ---- 4. Meters
    MeterValues::raiseMax (meters.inPeak, inPk);
    MeterValues::raiseMax (meters.outPeak, outPk);
    if (minSupply < 1.5f)
        MeterValues::lowerMin (meters.supply, minSupply);
    for (int s = 0; s < 4; ++s)
        MeterValues::raiseMax (meters.stage[s], s < stages ? stagePk[s] : 0.0f);
    MeterValues::raiseMax (meters.powerDrive, drivePk * (float) standbyFade.value);
    meters.plateHeat.store ((float) heat, std::memory_order_relaxed);
    meters.numStages.store (stages, std::memory_order_relaxed);
}
} // namespace brn
