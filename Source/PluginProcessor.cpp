#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "Presets.h"

using namespace brn;

/** Cached raw parameter pointers, read lock-free on the audio thread. */
struct BrownoutProcessor::Raw
{
    explicit Raw (juce::AudioProcessorValueTreeState& s)
    {
        auto get = [&s] (const char* id)
        {
            auto* p = s.getRawParameterValue (id);
            jassert (p != nullptr);
            return p;
        };

        voicing = get (pid::voicing); gain = get (pid::gain); bass = get (pid::bass); mid = get (pid::mid);
        treble = get (pid::treble); presence = get (pid::presence); depth = get (pid::depth); master = get (pid::master);
        bright = get (pid::bright); tight = get (pid::tight); tube = get (pid::tube); rectifier = get (pid::rectifier);
        bias = get (pid::bias); inTrim = get (pid::inTrim); outGain = get (pid::outGain); standby = get (pid::standby);
        hq = get (pid::hq); bypass = get (pid::bypass);
    }

    using P = std::atomic<float>*;
    P voicing, gain, bass, mid, treble, presence, depth, master;
    P bright, tight, tube, rectifier, bias, inTrim, outGain, standby, hq, bypass;
};

//==============================================================================
BrownoutProcessor::BrownoutProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "BROWNOUT", createParameterLayout())
{
    raw = std::make_unique<Raw> (apvts);
}

BrownoutProcessor::~BrownoutProcessor()
{
    cancelPendingUpdate();
}

//==============================================================================
void BrownoutProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    readParameters (params);
    engine.prepare (sampleRate, std::max (16, samplesPerBlock), params.hq);
    const int lat = engine.getLatencySamples();
    reportedLatency.store (lat);
    setLatencySamples (lat);
}

void BrownoutProcessor::releaseResources() {}

void BrownoutProcessor::reset()
{
    engine.reset();
}

bool BrownoutProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto in  = layouts.getMainInputChannelSet();
    const auto out = layouts.getMainOutputChannelSet();
    const auto mono = juce::AudioChannelSet::mono(), stereo = juce::AudioChannelSet::stereo();

    if (out != mono && out != stereo) return false;
    if (in != mono && in != stereo)   return false;
    return ! (in == stereo && out == mono);   // mono->mono, mono->stereo, stereo->stereo
}

juce::AudioProcessorParameter* BrownoutProcessor::getBypassParameter() const
{
    return apvts.getParameter (pid::bypass);
}

void BrownoutProcessor::readParameters (EngineParams& p) const noexcept
{
    const auto& r = *raw;
    auto f = [] (std::atomic<float>* a) { return (double) a->load (std::memory_order_relaxed); };
    auto b = [] (std::atomic<float>* a) { return a->load (std::memory_order_relaxed) >= 0.5f; };
    auto i = [] (std::atomic<float>* a) { return (int) std::lround (a->load (std::memory_order_relaxed)); };

    p.voicing = i (r.voicing);
    p.gain = f (r.gain) / 10.0;          p.bass = f (r.bass) / 10.0;          p.mid = f (r.mid) / 10.0;
    p.treble = f (r.treble) / 10.0;      p.presence = f (r.presence) / 10.0;  p.depth = f (r.depth) / 10.0;
    p.master = f (r.master) / 10.0;
    p.bright = b (r.bright);             p.tight = b (r.tight);
    p.tube = i (r.tube);                 p.silicon = i (r.rectifier) == 1;    p.bias = f (r.bias) / 100.0;
    p.inTrimDb = f (r.inTrim);           p.outGainDb = f (r.outGain);
    p.standby = b (r.standby);           p.hq = b (r.hq);                     p.bypass = b (r.bypass);
}

void BrownoutProcessor::run (juce::AudioBuffer<float>& buffer, bool forceBypass) noexcept
{
    const int numIn  = getTotalNumInputChannels();
    const int numOut = getTotalNumOutputChannels();
    const int n = buffer.getNumSamples();
    if (n == 0 || numOut == 0)
        return;

    readParameters (params);
    if (forceBypass)
        params.bypass = true;

    engine.process (buffer.getArrayOfWritePointers(), std::min (2, numIn), std::min (2, numOut), n, params);

    for (int c = 2; c < buffer.getNumChannels(); ++c)
        buffer.clear (c, 0, n);

    if (engine.getLatencySamples() != reportedLatency.load())
        triggerAsyncUpdate();
}

void BrownoutProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    midi.clear();
    run (buffer, false);
}

void BrownoutProcessor::processBlockBypassed (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    // Hosts that bypass without our parameter still get the latency-aligned dry signal.
    juce::ScopedNoDenormals noDenormals;
    midi.clear();
    run (buffer, true);
}

void BrownoutProcessor::handleAsyncUpdate()
{
    const int lat = engine.getLatencySamples();
    reportedLatency.store (lat);
    setLatencySamples (lat);
}

//==============================================================================
juce::AudioProcessorEditor* BrownoutProcessor::createEditor()
{
    return new BrownoutEditor (*this);
}

//==============================================================================
int BrownoutProcessor::getNumPrograms()
{
    return (int) factoryPresets().size();
}

const juce::String BrownoutProcessor::getProgramName (int index)
{
    const auto& list = factoryPresets();
    return juce::isPositiveAndBelow (index, (int) list.size()) ? juce::String (list[(size_t) index].name) : juce::String();
}

void BrownoutProcessor::resetAllToDefaults()
{
    for (auto* p : getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (p))
            if (rp->getParameterID() != pid::hq && rp->getParameterID() != pid::bypass)
                rp->setValueNotifyingHost (rp->getDefaultValue());
}

void BrownoutProcessor::setCurrentProgram (int index)
{
    const auto& list = factoryPresets();
    if (! juce::isPositiveAndBelow (index, (int) list.size()))
        return;

    currentProgram.store (index);
    resetAllToDefaults();

    for (const auto& [id, value] : list[(size_t) index].values)
        if (auto* p = apvts.getParameter (id))
            p->setValueNotifyingHost (p->convertTo0to1 (value));
}

void BrownoutProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("program", currentProgram.load(), nullptr);
    state.setProperty ("pluginVersion", BROWNOUT_VERSION, nullptr);
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void BrownoutProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto tree = juce::ValueTree::fromXml (*xml);
            currentProgram.store (juce::jlimit (0, getNumPrograms() - 1, (int) tree.getProperty ("program", 0)));
            apvts.replaceState (tree);
        }
}

//==============================================================================
#if ! BROWNOUT_TESTS
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new BrownoutProcessor();
}
#endif
