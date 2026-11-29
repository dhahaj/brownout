// Offline test runner for Brownout.
//
// Plays a synthetic guitar and test tones through the real BrownoutProcessor (the same code the
// VST3 runs) and checks that it behaves like an amp: the channels are balanced, the tone stack
// and power section do what their knobs say, switching never clicks, bypass nulls, nothing
// blows up under abuse, state round-trips and the editor paints.
//
//   BrownoutTests [snapshot.png [preset name [snapshot scale, default 1.5]]]
//
// Exit code = number of failed checks.

#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "Presets.h"

#include <iostream>
#include <iomanip>
#include <chrono>
#include <cmath>
#include <functional>
#include <random>

using namespace brn;

namespace
{
int failures = 0, passes = 0;

void check (bool ok, const juce::String& what)
{
    std::cout << (ok ? "  PASS  " : "  FAIL  ") << what << std::endl;
    (ok ? passes : failures)++;
}

void section (const char* name)
{
    std::cout << "\n== " << name << " ==" << std::endl;
}

juce::String fmt (double v, int dp = 2) { return juce::String (v, dp); }

double toDb (double lin) { return 20.0 * std::log10 (std::max (lin, 1.0e-12)); }

void setParam (BrownoutProcessor& p, const char* id, float value)
{
    auto* param = p.apvts.getParameter (id);
    jassert (param != nullptr);
    param->setValueNotifyingHost (param->convertTo0to1 (value));
}

using Settings = std::vector<std::pair<const char*, float>>;

void apply (BrownoutProcessor& p, const Settings& s)
{
    for (const auto& [id, v] : s)
        setParam (p, id, v);
}

bool setLayout (BrownoutProcessor& p, int inCh, int outCh)
{
    auto set = [] (int n) { return n == 1 ? juce::AudioChannelSet::mono() : juce::AudioChannelSet::stereo(); };
    juce::AudioProcessor::BusesLayout layout;
    layout.inputBuses.add (set (inCh));
    layout.outputBuses.add (set (outCh));
    return p.setBusesLayout (layout);
}

std::unique_ptr<BrownoutProcessor> makeProcessor (double sr = 48000.0, int block = 512, int inCh = 2, int outCh = 2,
                                                  const Settings& s = {})
{
    auto p = std::make_unique<BrownoutProcessor>();
    setLayout (*p, inCh, outCh);
    apply (*p, s);
    p->setRateAndBufferSizeDetails (sr, block);
    p->prepareToPlay (sr, block);
    return p;
}

//==============================================================================
// Test signals

/** Simple biquads for the measurements. */
struct Biquad
{
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;

    static Biquad make (bool high, double f, double q, double sr)
    {
        Biquad b;
        const double w = juce::MathConstants<double>::twoPi * f / sr, al = std::sin (w) / (2.0 * q), c = std::cos (w);
        const double a0 = 1.0 + al;
        b.b0 = (high ? (1.0 + c) : (1.0 - c)) * 0.5 / a0;
        b.b1 = (high ? -(1.0 + c) : (1.0 - c)) / a0;
        b.b2 = b.b0;
        b.a1 = -2.0 * c / a0;
        b.a2 = (1.0 - al) / a0;
        return b;
    }

    double process (double x)
    {
        const double y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return y;
    }
};

/** A synthetic guitar DI: Karplus-Strong strings with a pick-ish excitation and a pickup
    resonance. Strums an E chord twice, then plays a short run up the neck. Made at 48 kHz
    and resampled, so it is the same performance at every sample rate. */
std::vector<float> makeGuitar (double sr, double peakDbfs, double seconds = 4.0)
{
    constexpr double base = 48000.0;
    std::vector<double> g48 ((size_t) (seconds * base), 0.0);
    std::mt19937 rng (7);
    std::uniform_real_distribution<double> uni (-1.0, 1.0);

    auto pluck = [&] (double t0, double hz, double amp, double decay, double bright)
    {
        const int n = std::max (2, (int) std::lround (base / hz));
        std::vector<double> buf ((size_t) n);
        double lp = 0.0, mean = 0.0;
        const double c = std::exp (-juce::MathConstants<double>::twoPi * bright / base);
        for (auto& b : buf) { lp = c * lp + (1.0 - c) * uni (rng); b = lp; mean += lp; }
        for (auto& b : buf) b -= mean / n;
        const double fb = std::pow (0.001, 1.0 / (decay * hz));
        size_t idx = 0;
        for (size_t i = (size_t) (t0 * base); i < g48.size(); ++i)
        {
            const double cur = buf[idx], nxt = buf[(idx + 1) % (size_t) n];
            buf[idx] = fb * 0.5 * (cur + nxt);
            g48[i] += amp * cur;
            idx = (idx + 1) % (size_t) n;
        }
    };

    const double chord[6] = { 82.41, 123.47, 164.81, 207.65, 246.94, 329.63 };
    for (int k = 0; k < 2; ++k)
        for (int s = 0; s < 6; ++s)
            pluck (k * 1.0 + s * 0.012, chord[s], 1.0, 2.5, 2500.0);
    const double run[6] = { 329.63, 392.0, 440.0, 493.88, 587.33, 659.25 };
    for (int s = 0; s < 6; ++s)
        pluck (2.1 + s * 0.3, run[s], 1.3, 1.5, 3000.0);

    auto pickup = Biquad::make (false, 4500.0, 1.4, base), dc = Biquad::make (true, 30.0, 0.707, base);
    double peak = 0.0;
    for (auto& v : g48) { v = dc.process (pickup.process (v)); peak = std::max (peak, std::abs (v)); }

    const double gain = juce::Decibels::decibelsToGain (peakDbfs) / peak;
    std::vector<float> out ((size_t) (seconds * sr));
    for (size_t i = 0; i < out.size(); ++i)
    {
        const double pos = (double) i * base / sr;
        const auto k = (size_t) pos;
        const double f = pos - (double) k;
        const double a = k < g48.size() ? g48[k] : 0.0, b = k + 1 < g48.size() ? g48[k + 1] : 0.0;
        out[i] = (float) (gain * (a + (b - a) * f));
    }
    return out;
}

std::vector<float> makeSine (double sr, double hz, double ampDbfs, double seconds)
{
    std::vector<float> s ((size_t) (seconds * sr));
    const double a = juce::Decibels::decibelsToGain (ampDbfs);
    for (size_t i = 0; i < s.size(); ++i)
        s[i] = (float) (a * std::sin (juce::MathConstants<double>::twoPi * hz * (double) i / sr));
    return s;
}

//==============================================================================
// Rendering and measuring

struct Render
{
    std::vector<float> out[2];
    double peak = 0.0, rms = 0.0, cpuSeconds = 0.0, seconds = 0.0;
    bool finite = true, channelsMatch = true;

    double cpuPercent() const { return 100.0 * cpuSeconds / std::max (1.0e-9, seconds); }
};

/** Runs 'left' (and 'right', or 'left' again) through the processor in blocks of random size up to
    maxBlock, like a real host. perBlock runs before each block with the block's first sample index.
    Peak and RMS are measured after 'settle' seconds. */
Render render (BrownoutProcessor& p, const std::vector<float>& left, double sr, double settle = 1.0, int maxBlock = 512,
               bool varyBlocks = true, std::function<void (int64_t)> perBlock = {}, const std::vector<float>* right = nullptr,
               bool useBypassedCall = false)
{
    const int numIn = p.getTotalNumInputChannels(), numOut = p.getTotalNumOutputChannels();
    juce::AudioBuffer<float> buffer (std::max (numIn, numOut), maxBlock);
    juce::MidiBuffer midi;
    juce::Random sizes (99);

    Render r;
    for (int c = 0; c < numOut; ++c)
        r.out[c].resize (left.size());
    const auto total = (int64_t) left.size();
    const auto settleSamples = (int64_t) (settle * sr);
    double sq = 0.0;
    int64_t measured = 0;

    const auto t0 = std::chrono::steady_clock::now();
    for (int64_t done = 0; done < total;)
    {
        int n = varyBlocks ? 1 + sizes.nextInt (maxBlock) : maxBlock;
        n = (int) std::min<int64_t> (n, total - done);
        if (perBlock)
            perBlock (done);

        buffer.setSize (buffer.getNumChannels(), n, false, false, true);
        for (int c = 0; c < numIn; ++c)
        {
            const auto& src = (c == 1 && right != nullptr) ? *right : left;
            for (int i = 0; i < n; ++i)
                buffer.setSample (c, i, src[(size_t) (done + i)]);
        }
        for (int c = numIn; c < buffer.getNumChannels(); ++c)
            buffer.clear (c, 0, n);

        if (useBypassedCall)
            p.processBlockBypassed (buffer, midi);
        else
            p.processBlock (buffer, midi);

        for (int i = 0; i < n; ++i)
        {
            const auto idx = done + i;
            for (int c = 0; c < numOut; ++c)
            {
                const float y = buffer.getSample (c, i);
                r.out[c][(size_t) idx] = y;
                if (! std::isfinite (y)) r.finite = false;
                if (idx >= settleSamples)
                {
                    r.peak = std::max (r.peak, (double) std::abs (y));
                    sq += (double) y * y / numOut;
                }
            }
            if (numOut > 1 && right == nullptr && std::abs (buffer.getSample (0, i) - buffer.getSample (1, i)) > 0.0f)
                r.channelsMatch = false;
            if (idx >= settleSamples)
                ++measured;
        }
        done += n;
    }
    r.cpuSeconds = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
    r.seconds = (double) total / sr;
    r.rms = std::sqrt (sq / (double) std::max<int64_t> (1, measured));
    return r;
}

/** Loudness through a rough speaker-cabinet band-pass (90 Hz to 4.5 kHz), since nobody listens
    to an amp head without a cabinet. dBFS RMS from 'from' seconds on. */
double cabRmsDb (const std::vector<float>& y, double sr, double from = 0.0)
{
    auto h = Biquad::make (true, 90.0, 0.707, sr), l1 = Biquad::make (false, 4500.0, 0.54, sr), l2 = Biquad::make (false, 4500.0, 1.31, sr);
    double sq = 0.0;
    int64_t n = 0;
    for (size_t i = 0; i < y.size(); ++i)
    {
        const double o = l2.process (l1.process (h.process (y[i])));
        if ((double) i >= from * sr) { sq += o * o; ++n; }
    }
    return 10.0 * std::log10 (sq / (double) std::max<int64_t> (1, n) + 1.0e-30);
}

struct Tone { double fundDb = -200.0, thd = 0.0, dc = 0.0; };

/** Fundamental level (dBFS) and THD of a steady tone, over whole cycles after 'from' seconds. */
Tone analyseTone (const std::vector<float>& y, double sr, double hz, double from)
{
    const auto start = (size_t) (from * sr);
    const auto len = (size_t) (std::floor ((double) (y.size() - start) * hz / sr) * sr / hz);
    double re = 0.0, im = 0.0, sq = 0.0, dc = 0.0;
    for (size_t i = start; i < start + len; ++i)
    {
        const double v = y[i], ph = juce::MathConstants<double>::twoPi * hz * (double) (i - start) / sr;
        re += v * std::cos (ph);
        im += v * std::sin (ph);
        sq += v * v;
        dc += v;
    }
    Tone t;
    const double n = (double) std::max<size_t> (1, len);
    dc /= n;
    const double fund = 2.0 * std::sqrt (re * re + im * im) / n;
    const double fp = 0.5 * fund * fund, total = sq / n - dc * dc;
    t.fundDb = toDb (fund);
    t.thd = fp > 1.0e-24 ? std::sqrt (std::max (0.0, total - fp) / fp) : 0.0;
    t.dc = dc;
    return t;
}

/** Plays a sine through a fresh processor with the given settings and analyses it. */
Tone toneThrough (const Settings& s, double hz, double ampDbfs, double sr = 48000.0)
{
    auto p = makeProcessor (sr, 512, 2, 2, s);
    const auto sig = makeSine (sr, hz, ampDbfs, 1.2);
    const auto r = render (*p, sig, sr, 0.6);
    return analyseTone (r.out[0], sr, hz, 0.6);
}

/** Output must be the input delayed by exactly the reported latency, channel by channel. */
double bypassNullError (BrownoutProcessor& p, double sr, bool useBypassedCall)
{
    const auto left = makeGuitar (sr, -12.0, 2.0);
    auto right = makeSine (sr, 440.0, -20.0, 2.0);
    const auto r = render (p, left, sr, 0.0, 256, true, {}, &right, useBypassedCall);
    const int lat = p.getLatencySamples();
    double worst = 0.0;
    for (size_t i = (size_t) (0.5 * sr); i < left.size(); ++i)
    {
        const auto j = (int64_t) i - lat;
        if (j < 0)
            continue;
        worst = std::max (worst, (double) std::abs (r.out[0][i] - left[(size_t) j]));
        worst = std::max (worst, (double) std::abs (r.out[1][i] - right[(size_t) j]));
    }
    return worst;
}
} // namespace

//==============================================================================
int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    std::cout << std::fixed << std::setprecision (2);
    std::cout << "Brownout offline tests" << std::endl;

    const double sr = 48000.0;
    const auto guitar = makeGuitar (sr, -12.0);

    //--------------------------------------------------------------------------
    section ("Basics");
    {
        auto p = makeProcessor();
        check (p->getParameters().size() == 18, "parameter count is 18 (got " + juce::String (p->getParameters().size()) + ")");
        check (p->getNumPrograms() == (int) factoryPresets().size() && p->getNumPrograms() >= 16,
               juce::String (p->getNumPrograms()) + " factory presets");

        juce::StringArray ids;
        bool unique = true;
        for (auto* param : p->getParameters())
            if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (param))
            {
                unique &= ! ids.contains (rp->getParameterID());
                ids.add (rp->getParameterID());
            }
        check (unique, "parameter IDs are unique");

        bool allNamed = true;
        for (int i = 0; i < p->getNumPrograms(); ++i)
            allNamed &= p->getProgramName (i).isNotEmpty();
        check (allNamed, "every preset has a name");

        auto* bp = dynamic_cast<juce::RangedAudioParameter*> (p->getBypassParameter());
        check (bp != nullptr && bp->getParameterID() == pid::bypass, "the host bypass is our own click-free bypass");

        check (p->getLatencySamples() > 0 && p->getLatencySamples() < 32,
               "latency at 48 kHz is tiny: " + juce::String (p->getLatencySamples()) + " samples (low-latency IIR oversampling)");
    }

    //--------------------------------------------------------------------------
    section ("Sample rates and layouts (defaults, guitar peaking at -12 dBFS)");
    {
        double ref = 0.0;
        bool rateIndependent = true, first = true;
        juce::String rates;
        for (double rate : { 48000.0, 44100.0, 88200.0, 96000.0, 192000.0 })
        {
            const auto sig = makeGuitar (rate, -12.0);
            for (auto [inCh, outCh] : { std::pair<int, int> { 2, 2 }, { 1, 2 }, { 1, 1 } })
            {
                auto p = makeProcessor (rate, 512, inCh, outCh);
                const auto r = render (*p, sig, rate, 0.2);
                const double loud = cabRmsDb (r.out[0], rate, 0.2);
                const int factor = (int) std::lround (p->getEngine().getOversampledRate() / rate);
                check (r.finite && r.peak < 0.9 && loud > -45.0 && (outCh == 1 || r.channelsMatch),
                       juce::String ((int) rate) + " Hz, " + juce::String (inCh) + "->" + juce::String (outCh) + ": "
                           + juce::String (factor) + "x, latency " + juce::String (p->getLatencySamples()) + ", peak "
                           + fmt (toDb (r.peak)) + " dBFS, loudness " + fmt (loud) + " dB");
                if (inCh == 2 && outCh == 2)
                {
                    if (first) ref = loud;
                    first = false;
                    rateIndependent &= std::abs (loud - ref) < 1.0;
                    rates << (rates.isEmpty() ? "" : ", ") << juce::String ((int) rate) << ": " << fmt (loud - ref) << " dB";
                }
            }
        }
        check (rateIndependent, "sounds the same at every host rate (" + rates + ")");

        auto p = makeProcessor();
        check (! setLayout (*p, 2, 1), "stereo->mono layout is rejected");
    }

    //--------------------------------------------------------------------------
    section ("Channels");
    {
        double level[4] {}, mean = 0.0;
        for (int ch = 0; ch < 4; ++ch)
        {
            auto p = makeProcessor (sr, 512, 2, 2, { { pid::voicing, (float) ch } });
            const auto r = render (*p, guitar, sr, 0.2);
            level[ch] = cabRmsDb (r.out[0], sr, 0.2);
            mean += level[ch] / 4.0;
            check (r.finite && r.peak < 0.9, juce::String (ampVoicing (ch).name).paddedRight (' ', 7) + " at default settings: peak "
                                                 + fmt (toDb (r.peak)) + " dBFS, loudness " + fmt (level[ch]) + " dB");
        }
        bool balanced = true;
        for (double l : level)
            balanced &= std::abs (l - mean) < 6.0;
        check (balanced, "channels are level-matched within 6 dB of each other at the same knob settings");

        // Gain: more knob, more distortion, on every channel.
        for (int ch = 0; ch < 4; ++ch)
        {
            juce::String report;
            double last = -1.0;
            bool rising = true;
            for (float g : { 1.0f, 4.0f, 7.0f, 10.0f })
            {
                const auto t = toneThrough ({ { pid::voicing, (float) ch }, { pid::gain, g }, { pid::master, 3.0f } }, 220.0, -24.0);
                rising &= t.thd >= last * 0.9;
                last = t.thd;
                report << (report.isEmpty() ? "" : ", ") << fmt (100.0 * t.thd, 1) << "%";
            }
            check (rising, juce::String (ampVoicing (ch).name).paddedRight (' ', 7) + " THD rises with gain 1/4/7/10: " + report);
        }

        const auto clean = toneThrough ({ { pid::voicing, 0.0f } }, 220.0, -24.0);
        const auto crunch = toneThrough ({ { pid::voicing, 2.0f } }, 220.0, -24.0);
        const auto lead = toneThrough ({ { pid::voicing, 3.0f } }, 220.0, -24.0);
        check (clean.thd < crunch.thd && crunch.thd < lead.thd,
               "Clean < Crunch < Lead in distortion at noon (" + fmt (100 * clean.thd, 1) + "%, " + fmt (100 * crunch.thd, 1)
                   + "%, " + fmt (100 * lead.thd, 1) + "%)");
    }

    //--------------------------------------------------------------------------
    section ("Tone stack and feedback controls (Clean channel, low gain)");
    {
        const Settings base { { pid::voicing, 0.0f }, { pid::gain, 2.0f }, { pid::master, 3.0f } };
        auto with = [&] (std::initializer_list<std::pair<const char*, float>> extra)
        {
            Settings s = base;
            for (const auto& e : extra) s.push_back (e);
            return s;
        };
        auto diff = [&] (const char* id, float lo, float hi, double hz, std::initializer_list<std::pair<const char*, float>> extra = {})
        {
            auto a = with (extra), b = with (extra);
            a.push_back ({ id, lo });
            b.push_back ({ id, hi });
            return toneThrough (b, hz, -30.0).fundDb - toneThrough (a, hz, -30.0).fundDb;
        };

        const double bassD = diff (pid::bass, 0.0f, 10.0f, 80.0);
        check (bassD > 8.0, "Bass 0 -> 10 lifts 80 Hz by " + fmt (bassD) + " dB");
        const double trebleD = diff (pid::treble, 0.0f, 10.0f, 5000.0);
        check (trebleD > 8.0, "Treble 0 -> 10 lifts 5 kHz by " + fmt (trebleD) + " dB");
        const double midD = diff (pid::mid, 0.0f, 10.0f, 600.0);
        check (midD > 4.0, "Middle 0 -> 10 lifts 600 Hz by " + fmt (midD) + " dB");

        // The knobs interact: where the Middle sits changes what the Bass knob does.
        const double bassMidDown = diff (pid::bass, 0.0f, 10.0f, 80.0, { { pid::mid, 0.0f } });
        check (std::abs (bassMidDown - bassD) > 1.0, "the tone knobs interact like the passive stack they are (Bass range "
                                                         + fmt (bassD) + " dB at Middle 5, " + fmt (bassMidDown) + " dB at Middle 0)");

        const double presD = diff (pid::presence, 0.0f, 10.0f, 6000.0);
        check (presD > 3.0, "Presence 0 -> 10 lifts 6 kHz by " + fmt (presD) + " dB");
        const double depthD = diff (pid::depth, 0.0f, 10.0f, 60.0);
        check (depthD > 3.0, "Depth 0 -> 10 lifts 60 Hz by " + fmt (depthD) + " dB");

        const double brightD = diff (pid::bright, 0.0f, 1.0f, 5000.0);
        check (brightD > 3.0, "Bright switch lifts 5 kHz by " + fmt (brightD) + " dB at low gain");
        const double brightHigh = diff (pid::bright, 0.0f, 1.0f, 5000.0, { { pid::gain, 10.0f } });
        check (brightHigh < brightD, "and does less with the gain up (" + fmt (brightHigh) + " dB), as a bright cap should");

        const double tightD = diff (pid::tight, 0.0f, 1.0f, 60.0);
        check (tightD < -3.0, "Tight switch trims 60 Hz by " + fmt (-tightD) + " dB");
    }

    //--------------------------------------------------------------------------
    section ("Power section");
    {
        auto sagOf = [&] (float rect)
        {
            auto p = makeProcessor (sr, 512, 2, 2, { { pid::voicing, 2.0f }, { pid::master, 10.0f }, { pid::rectifier, rect } });
            p->getEngine().meters.supply.store (2.0f);
            const auto sig = makeGuitar (sr, -6.0);
            render (*p, sig, sr, 0.5);
            return (double) p->getEngine().meters.supply.load();
        };
        const double valveSag = sagOf (0.0f), siliconSag = sagOf (1.0f);
        check (valveSag < 0.95 && valveSag < siliconSag - 0.03,
               "a cranked chord sags the B+ to " + fmt (100 * valveSag, 1) + "% with the valve rectifier, "
                   + fmt (100 * siliconSag, 1) + "% with silicon");

        auto heatAt = [&] (float bias)
        {
            auto p = makeProcessor (sr, 512, 2, 2, { { pid::bias, bias } });
            render (*p, std::vector<float> ((size_t) sr, 0.0f), sr);
            return (double) p->getEngine().meters.plateHeat.load();
        };
        const double cold = heatAt (0.0f), hot = heatAt (100.0f), normal = heatAt (50.0f);
        check (hot > 2.5 * cold && std::abs (normal - 1.0) < 0.1,
               "Bias 0 -> 100 takes the idle plate dissipation from " + fmt (cold, 2) + "x to " + fmt (hot, 2) + "x normal (" + fmt (normal, 2) + "x at 50%)");

        auto presetHeat = [&] (const juce::String& name, bool inStandby)
        {
            auto p = makeProcessor (sr);
            for (int i = 0; i < p->getNumPrograms(); ++i)
                if (p->getProgramName (i) == name)
                    p->setCurrentProgram (i);
            if (inStandby)
                apply (*p, { { pid::standby, 1.0f } });
            render (*p, makeGuitar (sr, -6.0, 2.0), sr);
            return (double) p->getEngine().meters.plateHeat.load();
        };
        const double redPlate = presetHeat ("Red Plate Special", false), init = presetHeat ("Init", false);
        const double resting = presetHeat ("Red Plate Special", true);
        check (redPlate > 2.3 && init < 1.5 && resting < 0.5,
               "plates run hot in Red Plate Special (" + fmt (redPlate, 2) + "x), normal in Init (" + fmt (init, 2)
                   + "x) and cool off in standby (" + fmt (resting, 2) + "x)");

        const auto coldTone = toneThrough ({ { pid::voicing, 0.0f }, { pid::gain, 3.0f }, { pid::master, 10.0f }, { pid::bias, 0.0f } }, 220.0, -30.0);
        const auto hotTone = toneThrough ({ { pid::voicing, 0.0f }, { pid::gain, 3.0f }, { pid::master, 10.0f }, { pid::bias, 100.0f } }, 220.0, -30.0);
        check (coldTone.thd > 1.5 * hotTone.thd,
               "a cold bias adds crossover distortion to quiet notes (" + fmt (100 * coldTone.thd, 2) + "% vs " + fmt (100 * hotTone.thd, 2) + "% hot)");

        juce::String report;
        bool allFine = true, allDifferent = true;
        const auto el34 = toneThrough ({ { pid::tube, 1.0f }, { pid::master, 8.0f } }, 220.0, -20.0);
        for (int t = 1; t <= 5; ++t)
        {
            const auto tone = toneThrough ({ { pid::tube, (float) t }, { pid::master, 8.0f } }, 220.0, -20.0);
            allFine &= std::isfinite (tone.fundDb) && tone.fundDb < 0.0;
            if (t != 1)
                allDifferent &= std::abs (tone.thd - el34.thd) > 0.002 || std::abs (tone.fundDb - el34.fundDb) > 0.2;
            report << (report.isEmpty() ? "" : ", ") << powerTube (t - 1).name << " " << fmt (100 * tone.thd, 1) << "%";
        }
        check (allFine && allDifferent, "every power valve has its own character at Master 8 (THD " + report + ")");

        const auto m2 = toneThrough ({ { pid::voicing, 0.0f }, { pid::master, 2.0f } }, 220.0, -12.0);
        const auto m10 = toneThrough ({ { pid::voicing, 0.0f }, { pid::master, 10.0f } }, 220.0, -12.0);
        check (m10.thd > 3.0 * m2.thd, "Master 2 -> 10 brings in power-amp breakup on Clean (THD " + fmt (100 * m2.thd, 1) + "% -> "
                                           + fmt (100 * m10.thd, 1) + "%)");
    }

    //--------------------------------------------------------------------------
    section ("Standby");
    {
        auto p = makeProcessor();
        const auto sig = makeGuitar (sr, -12.0, 6.0);
        const auto r = render (*p, sig, sr, 0.0, 512, true, [&] (int64_t at)
        {
            setParam (*p, pid::standby, (at >= (int64_t) (1.0 * sr) && at < (int64_t) (2.0 * sr)) ? 1.0f : 0.0f);
        });
        auto ref = makeProcessor();
        const auto rr = render (*ref, sig, sr, 0.0);

        double standbyPeak = 0.0, returnPeak = 0.0, refPeak = 0.0;
        for (size_t i = 0; i < sig.size(); ++i)
        {
            const double t = (double) i / sr;
            if (t > 1.5 && t < 2.0) standbyPeak = std::max (standbyPeak, (double) std::abs (r.out[0][i]));
            if (t > 2.0 && t < 3.0)
            {
                returnPeak = std::max (returnPeak, (double) std::abs (r.out[0][i]));
                refPeak = std::max (refPeak, (double) std::abs (rr.out[0][i]));
            }
        }
        check (r.finite && toDb (standbyPeak) < -80.0, "standby goes silent within half a second (" + fmt (toDb (standbyPeak)) + " dBFS)");
        check (returnPeak < refPeak * 1.06, "coming back from standby does not pop (peak " + fmt (toDb (returnPeak)) + " vs "
                                                + fmt (toDb (refPeak)) + " dBFS without the standby)");

        std::vector<float> a (r.out[0].begin() + (long) (4.0 * sr), r.out[0].end()), b (rr.out[0].begin() + (long) (4.0 * sr), rr.out[0].end());
        const double back = cabRmsDb (a, sr) - cabRmsDb (b, sr);
        check (std::abs (back) < 1.0, "and two seconds later it sounds like it never left (" + fmt (back) + " dB)");
    }

    //--------------------------------------------------------------------------
    section ("Bypass and silence");
    {
        auto p = makeProcessor (sr, 512, 2, 2, { { pid::bypass, 1.0f } });
        const double err = bypassNullError (*p, sr, false);
        check (err < 1.0e-6, "Bypass nulls against the latency-delayed input, left and right (max error " + juce::String (err, 9) + ")");
    }
    {
        auto p = makeProcessor();
        const double err = bypassNullError (*p, sr, true);
        check (err < 1.0e-6, "a host that bypasses without our parameter gets the same aligned dry signal (max error " + juce::String (err, 9) + ")");
    }
    {
        for (const auto& [name, s] : { std::pair<const char*, Settings> { "defaults", {} },
                                       { "Lead, everything on 10", { { pid::voicing, 3.0f }, { pid::gain, 10.0f }, { pid::master, 10.0f },
                                                                    { pid::treble, 10.0f }, { pid::presence, 10.0f }, { pid::bias, 100.0f } } } })
        {
            auto p = makeProcessor (sr, 512, 2, 2, s);
            const auto r = render (*p, std::vector<float> ((size_t) (3.0 * sr), 0.0f), sr, 2.0);
            check (r.finite && toDb (r.peak) < -100.0, juce::String ("silence in, silence out (") + name + "): " + fmt (toDb (r.peak)) + " dBFS");
        }
    }
    {
        auto p = makeProcessor();
        std::vector<float> sig = makeSine (sr, 220.0, -20.0, 3.0);
        for (auto& v : sig) v += 0.25f;   // a big DC offset riding on the input
        const auto r = render (*p, sig, sr, 1.5);
        const auto t = analyseTone (r.out[0], sr, 220.0, 1.5);
        check (std::abs (t.dc) < 1.0e-4, "no DC at the output, even with DC at the input (" + juce::String (t.dc, 7) + ")");
    }

    //--------------------------------------------------------------------------
    section ("Switching while playing");
    {
        auto p = makeProcessor();
        const auto sig = makeGuitar (sr, -6.0, 8.0);
        const auto r = render (*p, sig, sr, 0.2, 512, true, [&] (int64_t at)
        {
            setParam (*p, pid::voicing, (float) ((at / (int64_t) (0.35 * sr)) % 4));
        });
        check (r.finite && r.peak < 1.0, "flipping channels every 350 ms: finite, peak " + fmt (toDb (r.peak)) + " dBFS");
    }
    {
        auto p = makeProcessor();
        const int normalLat = p->getLatencySamples();
        const auto sig = makeGuitar (sr, -12.0, 4.0);
        const auto r = render (*p, sig, sr, 0.2, 512, true, [&] (int64_t at)
        {
            setParam (*p, pid::hq, ((at / (int64_t) (0.5 * sr)) % 2) == 1 ? 1.0f : 0.0f);
        });
        setParam (*p, pid::hq, 1.0f);
        render (*p, makeGuitar (sr, -12.0, 0.5), sr);
        juce::MessageManager::getInstance()->runDispatchLoopUntil (50);
        const int hqLat = p->getLatencySamples();
        const int factor = (int) std::lround (p->getEngine().getOversampledRate() / sr);
        check (r.finite && r.peak < 1.0 && factor == 8 && hqLat == p->getEngine().getLatencySamples(),
               "toggling HQ while playing stays clean (peak " + fmt (toDb (r.peak)) + " dBFS), switches 4x -> " + juce::String (factor)
                   + "x and reports latency " + juce::String (normalLat) + " -> " + juce::String (hqLat) + " samples");
    }
    {
        auto p = makeProcessor();
        const auto sig = makeGuitar (sr, -12.0, 6.0);
        const auto r = render (*p, sig, sr, 0.2, 512, true, [&] (int64_t at)
        {
            const auto step = at / (int64_t) (0.4 * sr);
            setParam (*p, pid::tube, (float) (step % 6));
            setParam (*p, pid::rectifier, (float) ((step / 2) % 2));
            setParam (*p, pid::bright, (float) (step % 2));
            setParam (*p, pid::tight, (float) ((step / 3) % 2));
        });
        check (r.finite && r.peak < 1.0, "swapping valves, rectifier, Bright and Tight while playing: finite, peak " + fmt (toDb (r.peak)) + " dBFS");
    }

    //--------------------------------------------------------------------------
    section ("Block sizes");
    {
        auto a = makeProcessor (sr, 512), b = makeProcessor (sr, 512);
        const auto ra = render (*a, guitar, sr, 0.0, 512, false);
        const auto rb = render (*b, guitar, sr, 0.0, 37, true);
        double worst = 0.0;
        for (size_t i = 0; i < guitar.size(); ++i)
            worst = std::max (worst, (double) std::abs (ra.out[0][i] - rb.out[0][i]));
        check (worst < 1.0e-4, "the sound does not depend on the host's block size (1 to 37 vs 512: max diff " + juce::String (worst, 7) + ")");
    }
    {
        auto p = makeProcessor (sr, 256);
        juce::AudioBuffer<float> big (2, 4096);
        juce::MidiBuffer midi;
        for (int i = 0; i < 4096; ++i)
            for (int c = 0; c < 2; ++c)
                big.setSample (c, i, guitar[(size_t) i]);
        p->processBlock (big, midi);
        bool fin = true;
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < 4096; ++i)
                fin &= std::isfinite (big.getSample (c, i));
        check (fin, "a block larger than the announced maximum is split safely");
    }

    //--------------------------------------------------------------------------
    section ("Torture");
    {
        auto p = makeProcessor (44100.0, 1024);
        juce::Random rng (7);
        const auto sig = makeGuitar (44100.0, -6.0, 20.0);
        auto params = p->getParameters();
        const auto r = render (*p, sig, 44100.0, 0.5, 1024, true, [&] (int64_t)
        {
            for (int k = 0; k < 4; ++k)
            {
                auto* param = params[rng.nextInt (params.size())];
                if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (param))
                    if (rp->getParameterID() != pid::hq)
                        rp->setValueNotifyingHost (rng.nextFloat());
            }
        });
        // Input +18 dB, every knob on 10 and Output +24 dB is legitimately very loud, so the bound
        // only catches a runaway; the recovery checks below catch stuck state.
        check (r.finite && r.peak < 1.0e3, "20 s of random automation on every block: finite, peak " + fmt (toDb (r.peak)) + " dBFS");

        p->setCurrentProgram (0);
        const auto music = makeGuitar (44100.0, -12.0, 4.0);
        const auto after = render (*p, music, 44100.0, 1.0);
        auto fresh = makeProcessor (44100.0, 1024);
        const auto ref = render (*fresh, music, 44100.0, 1.0);
        const double dA = cabRmsDb (after.out[0], 44100.0, 1.0), dR = cabRmsDb (ref.out[0], 44100.0, 1.0);
        check (after.finite && std::abs (dA - dR) < 0.5, "back on Init afterwards, it sounds like new (" + fmt (dA) + " dB vs " + fmt (dR) + " dB)");

        const auto tail = render (*p, std::vector<float> ((size_t) (3.0 * 44100.0), 0.0f), 44100.0, 2.0);
        check (tail.finite && toDb (tail.peak) < -100.0, "and it decays to silence (" + fmt (toDb (tail.peak)) + " dBFS)");
    }
    {
        // Worst case on purpose: everything at maximum, a full-scale square wave in.
        auto p = makeProcessor (sr, 512, 2, 2, { { pid::voicing, 3.0f }, { pid::gain, 10.0f }, { pid::bass, 10.0f }, { pid::mid, 10.0f },
                                                 { pid::treble, 10.0f }, { pid::presence, 10.0f }, { pid::depth, 10.0f }, { pid::master, 10.0f },
                                                 { pid::tube, 5.0f }, { pid::bias, 100.0f }, { pid::bright, 1.0f }, { pid::inTrim, 18.0f } });
        std::vector<float> sq ((size_t) (5.0 * sr));
        for (size_t i = 0; i < sq.size(); ++i)
            sq[i] = std::fmod ((double) i * 55.0 / sr, 1.0) < 0.5 ? 1.0f : -1.0f;
        const auto r = render (*p, sq, sr);
        check (r.finite && r.peak < 2.0, "everything maxed with a full-scale square: finite, peak " + fmt (toDb (r.peak)) + " dBFS");
    }

    //--------------------------------------------------------------------------
    section ("State");
    {
        auto a = makeProcessor();
        a->setCurrentProgram (7);
        setParam (*a, pid::gain, 6.3f);
        setParam (*a, pid::tube, 4.0f);
        setParam (*a, pid::bias, 77.0f);
        setParam (*a, pid::standby, 1.0f);

        juce::MemoryBlock blob;
        a->getStateInformation (blob);

        auto b = makeProcessor();
        b->setStateInformation (blob.getData(), (int) blob.getSize());

        bool same = true;
        juce::String firstDiff;
        for (auto* param : a->getParameters())
            if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (param))
            {
                auto* other = b->apvts.getParameter (rp->getParameterID());
                if (other == nullptr || std::abs (other->getValue() - rp->getValue()) > 1.0e-5f)
                {
                    same = false;
                    if (firstDiff.isEmpty()) firstDiff = rp->getParameterID();
                }
            }
        check (same, "every parameter survives a save/load round trip" + (firstDiff.isEmpty() ? juce::String() : " (first diff: " + firstDiff + ")"));
        check (b->getCurrentProgram() == 7, "selected preset survives the round trip");

        b->setStateInformation ("garbage", 7);
        check (std::abs (b->apvts.getRawParameterValue (pid::gain)->load() - 6.3f) < 0.01f, "garbage state data is ignored");
    }
    {
        auto p = makeProcessor();
        p->setCurrentProgram (5);
        setParam (*p, pid::gain, 1.0f);
        p->setCurrentProgram (0);
        bool defaults = true;
        for (auto* param : p->getParameters())
            if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (param))
                defaults &= std::abs (rp->getValue() - rp->getDefaultValue()) < 1.0e-5f;
        check (defaults, "the Init preset restores every default");
    }

    //--------------------------------------------------------------------------
    section ("Factory presets (guitar peaking at -12 dBFS, 48 kHz, loudness within 6 dB of Init)");
    {
        double worstCpu = 0.0, initLoud = 0.0;
        for (int i = 0; i < (int) factoryPresets().size(); ++i)
        {
            auto p = std::make_unique<BrownoutProcessor>();
            setLayout (*p, 2, 2);
            p->setCurrentProgram (i);
            p->setRateAndBufferSizeDetails (sr, 512);
            p->prepareToPlay (sr, 512);
            const auto r = render (*p, guitar, sr, 0.2);
            const double loud = cabRmsDb (r.out[0], sr, 0.2);
            worstCpu = std::max (worstCpu, r.cpuPercent());
            if (i == 0)
                initLoud = loud;
            // Presets stay within 6 dB of Init, so browsing them does not ambush anyone.
            check (r.finite && r.peak < 1.0 && std::abs (loud - initLoud) < 6.0,
                   juce::String (factoryPresets()[(size_t) i].name).paddedRight (' ', 22) + " peak " + fmt (toDb (r.peak)).paddedLeft (' ', 6)
                       + " dBFS, loudness " + fmt (loud).paddedLeft (' ', 6) + " dB, cpu " + fmt (r.cpuPercent(), 1) + "%");
        }
        std::cout << "  (worst preset CPU: " << worstCpu << "% of one core, real time = 100%)" << std::endl;

        auto p = makeProcessor (sr, 512, 2, 2, { { pid::hq, 1.0f } });
        const auto r = render (*p, guitar, sr, 0.2);
        check (r.finite, "HQ mode at 48 kHz: " + juce::String ((int) std::lround (p->getEngine().getOversampledRate() / sr)) + "x, latency "
                             + juce::String (p->getLatencySamples()) + " samples, cpu " + fmt (r.cpuPercent(), 1) + "%");
    }

    //--------------------------------------------------------------------------
    section ("Editor");
    {
        auto p = makeProcessor();
        const juce::String snapshotPreset = argc > 2 ? juce::String (argv[2]) : juce::String ("Brownout Special");
        for (int i = 0; i < p->getNumPrograms(); ++i)
            if (p->getProgramName (i) == snapshotPreset)
                p->setCurrentProgram (i);

        std::unique_ptr<juce::AudioProcessorEditor> editor (p->createEditorAndMakeActive());
        check (editor != nullptr, "editor opens");

        if (editor != nullptr)
        {
            check (editor->getWidth() == BrownoutEditor::designWidth && editor->getHeight() == BrownoutEditor::designHeight,
                   "editor opens at its design size (" + juce::String (editor->getWidth()) + "x" + juce::String (editor->getHeight()) + ")");

            // Play a chord into it and let the editor's timer run, so the valves, meters and B+ show real values.
            const auto loud = makeGuitar (sr, -6.0, 3.0);
            juce::AudioBuffer<float> buffer (2, 1600);
            juce::MidiBuffer midi;
            for (int frame = 0; frame < 45; ++frame)
            {
                for (int i = 0; i < 1600; ++i)
                    for (int c = 0; c < 2; ++c)
                        buffer.setSample (c, i, loud[(size_t) (frame * 1600 + i) % loud.size()]);
                p->processBlock (buffer, midi);
               #if JUCE_MODAL_LOOPS_PERMITTED
                juce::MessageManager::getInstance()->runDispatchLoopUntil (33);
               #endif
            }

            editor->setSize (BrownoutEditor::designWidth * 3 / 2, BrownoutEditor::designHeight * 3 / 2);
            check (std::abs (editor->getWidth() * BrownoutEditor::designHeight - editor->getHeight() * BrownoutEditor::designWidth) < 2000,
                   "editor resizes with a fixed aspect ratio (" + juce::String (editor->getWidth()) + "x" + juce::String (editor->getHeight()) + ")");
            editor->setSize (BrownoutEditor::designWidth, BrownoutEditor::designHeight);

            // The first paint renders the vinyl, panels and printing for this pixel density; later ones reuse them.
            const float snapshotScale = argc > 3 ? juce::jlimit (0.5f, 4.0f, (float) juce::String (argv[3]).getDoubleValue()) : 1.5f;
            const auto t0 = juce::Time::getMillisecondCounterHiRes();
            const auto image = editor->createComponentSnapshot (editor->getLocalBounds(), true, snapshotScale);
            const auto t1 = juce::Time::getMillisecondCounterHiRes();
            const auto again = editor->createComponentSnapshot (editor->getLocalBounds(), true, snapshotScale);
            const auto t2 = juce::Time::getMillisecondCounterHiRes();
            check (image.isValid() && again.isValid(), "editor paints to an image at " + fmt (snapshotScale, 1) + "x (first paint "
                       + juce::String (juce::roundToInt (t1 - t0)) + " ms, then " + juce::String (juce::roundToInt (t2 - t1)) + " ms)");

            if (argc > 1)
            {
                juce::File out = juce::File::getCurrentWorkingDirectory().getChildFile (argv[1]);
                out.deleteFile();
                juce::FileOutputStream stream (out);
                juce::PNGImageFormat png;
                check (stream.openedOk() && png.writeImageToStream (image, stream), "snapshot written to " + out.getFullPathName());
            }

            p->editorBeingDeleted (editor.get());
            editor.reset();
        }
    }

    std::cout << "\n" << passes << " passed, " << failures << " failed" << std::endl;
    return failures;
}
