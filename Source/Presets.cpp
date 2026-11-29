#include "Presets.h"
#include "Parameters.h"

namespace brn
{
// Channel:   0 Clean, 1 Chime, 2 Crunch, 3 Lead
// Valves:    0 Stock, 1 EL34, 2 6L6, 3 EL84, 4 6V6, 5 KT88
// Rectifier: 0 Valve, 1 Silicon

const std::vector<Preset>& factoryPresets()
{
    using namespace pid;
    static const std::vector<Preset> presets {
        { "Init", "The Crunch channel with every knob at noon. Start here.", {} },

        { "Glass Slipper", "Sparkly clean with the Bright switch on. Fits every foot.",
          { { voicing, 0 }, { gain, 4.5f }, { bass, 5.5f }, { mid, 4.0f }, { treble, 6.5f }, { bright, 1 },
            { presence, 5.0f }, { master, 4.5f }, { outGain, 3.0f } } },

        { "Jazz Cellar", "Warm, round and a little smoky. Bring your own beret.",
          { { voicing, 0 }, { gain, 4.0f }, { bass, 6.5f }, { mid, 5.5f }, { treble, 3.5f }, { presence, 3.0f },
            { master, 5.0f }, { outGain, 10.0f } } },

        { "Edge of Reason", "Clean when you are gentle, hairy when you dig in.",
          { { voicing, 0 }, { gain, 7.0f }, { bass, 5.0f }, { mid, 6.0f }, { treble, 6.0f }, { master, 6.5f },
            { outGain, -5.0f } } },

        { "Sunday Jangle", "Ringing open chords with a bell-like top end.",
          { { voicing, 1 }, { gain, 3.5f }, { bass, 4.5f }, { mid, 5.0f }, { treble, 6.5f }, { presence, 4.0f },
            { master, 5.0f }, { outGain, 2.0f } } },

        { "Sag Harbor", "Small valves, a valve rectifier and a lot of squish. Spongy bliss.",
          { { voicing, 1 }, { tube, 4 }, { gain, 5.5f }, { mid, 6.0f }, { master, 7.5f }, { bias, 40.0f },
            { outGain, -4.0f } } },

        { "Low Wattage Blues", "A little amp working much too hard, in the best way.",
          { { voicing, 1 }, { tube, 4 }, { gain, 6.0f }, { bass, 5.0f }, { mid, 6.5f }, { treble, 5.0f },
            { master, 6.0f } } },

        { "Pub Rock Rumble", "Three chords, mid-forward crunch and a sticky floor.",
          { { voicing, 2 }, { gain, 4.5f }, { bass, 5.0f }, { mid, 6.5f }, { treble, 6.0f }, { presence, 5.5f },
            { master, 6.0f } } },

        { "Brownout Special", "Our namesake: the B+ sags, the notes squash and the mids sing.",
          { { voicing, 2 }, { gain, 7.5f }, { bass, 5.5f }, { mid, 7.0f }, { treble, 6.0f }, { presence, 6.0f },
            { depth, 4.0f }, { master, 7.0f }, { bias, 40.0f }, { outGain, -9.0f } } },

        { "Silicon Valley", "Solid-state rectifier and 6L6s: stiff, punchy and venture-funded.",
          { { voicing, 2 }, { tube, 2 }, { rectifier, 1 }, { tight, 1 }, { gain, 5.5f }, { mid, 5.5f },
            { treble, 6.0f }, { master, 6.0f }, { bias, 55.0f } } },

        { "Red Plate Special", "Big valves biased hot. Watch the plates start to glow.",
          { { voicing, 2 }, { tube, 5 }, { bias, 90.0f }, { gain, 6.0f }, { mid, 6.0f }, { presence, 6.0f },
            { master, 8.5f }, { outGain, -9.0f } } },

        { "Solder Smoke", "A focused lead that smells faintly of rosin.",
          { { voicing, 3 }, { tight, 1 }, { gain, 6.0f }, { bass, 5.0f }, { mid, 6.0f }, { treble, 6.0f },
            { presence, 6.0f }, { depth, 4.0f }, { master, 5.0f } } },

        { "Tight Chug", "Palm mutes that stop on a dime.",
          { { voicing, 3 }, { tight, 1 }, { rectifier, 1 }, { gain, 7.0f }, { bass, 4.5f }, { mid, 4.0f },
            { treble, 6.5f }, { presence, 6.0f }, { depth, 6.0f }, { master, 5.0f } } },

        { "Bedroom Hero", "All of the saturation, none of the eviction notices.",
          { { voicing, 3 }, { gain, 7.5f }, { mid, 5.5f }, { depth, 5.0f }, { master, 2.5f }, { outGain, 8.0f } } },

        { "Neighbour Complaint", "Maximum gain and a wall of power valves. Apologise in advance.",
          { { voicing, 3 }, { gain, 9.0f }, { bass, 6.0f }, { mid, 4.0f }, { treble, 7.0f }, { presence, 7.0f },
            { depth, 6.0f }, { master, 7.5f }, { outGain, -8.0f } } },

        { "Fuse Blower", "Every knob on 10. We accept no responsibility.",
          { { voicing, 2 }, { gain, 10.0f }, { bass, 10.0f }, { mid, 10.0f }, { treble, 10.0f }, { presence, 10.0f },
            { depth, 10.0f }, { master, 10.0f }, { outGain, -12.0f } } },
    };
    return presets;
}
} // namespace brn
