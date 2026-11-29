#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "Parameters.h"
#include "dsp/Engine.h"

class BrownoutProcessor : public juce::AudioProcessor,
                          private juce::AsyncUpdater
{
public:
    BrownoutProcessor();
    ~BrownoutProcessor() override;

    //==============================================================================
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    void reset() override;
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void processBlockBypassed (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;
    using AudioProcessor::processBlockBypassed;
    juce::AudioProcessorParameter* getBypassParameter() const override;

    //==============================================================================
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Brownout"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.2; }

    //==============================================================================
    int getNumPrograms() override;
    int getCurrentProgram() override { return currentProgram.load(); }
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    //==============================================================================
    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    //==============================================================================
    juce::AudioProcessorValueTreeState apvts;
    brn::Engine& getEngine() noexcept { return engine; }

    /** Reset every parameter (except HQ) to its default value. */
    void resetAllToDefaults();

private:
    void handleAsyncUpdate() override;
    void readParameters (brn::EngineParams& p) const noexcept;
    void run (juce::AudioBuffer<float>& buffer, bool forceBypass) noexcept;

    struct Raw;
    std::unique_ptr<Raw> raw;

    brn::Engine engine;
    brn::EngineParams params;
    std::atomic<int> currentProgram { 0 };
    std::atomic<int> reportedLatency { -1 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BrownoutProcessor)
};
