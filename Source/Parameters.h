#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

namespace brn
{
/** Stable parameter IDs. Never rename these once presets and sessions exist. */
namespace pid
{
    inline constexpr const char* voicing   = "voicing";
    inline constexpr const char* gain      = "gain";
    inline constexpr const char* bass      = "bass";
    inline constexpr const char* mid       = "mid";
    inline constexpr const char* treble    = "treble";
    inline constexpr const char* presence  = "presence";
    inline constexpr const char* depth     = "depth";
    inline constexpr const char* master    = "master";
    inline constexpr const char* bright    = "bright";
    inline constexpr const char* tight     = "tight";
    inline constexpr const char* tube      = "tube";
    inline constexpr const char* rectifier = "rectifier";
    inline constexpr const char* bias      = "bias";
    inline constexpr const char* inTrim    = "inTrim";
    inline constexpr const char* outGain   = "outGain";
    inline constexpr const char* standby   = "standby";
    inline constexpr const char* hq        = "hq";
    inline constexpr const char* bypass    = "bypass";
} // namespace pid

/** Channel names, in parameter order. */
juce::StringArray voicingNames();
/** "Stock" followed by the power valve types, in parameter order. */
juce::StringArray tubeNames();

juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();
} // namespace brn
