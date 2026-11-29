# Brownout

*An all-valve amp head, hand-wired in floating point.*

Brownout is a guitar amp head as a plug-in, and only the head: preamp valves, a passive tone stack, a phase
inverter and a push-pull power section, all running off a power supply that sags when you dig in. There are
no effects and no speaker cabinet. It builds as a **VST3** on Windows, macOS and Linux, as an **AU** on macOS,
and as a standalone app.

![Brownout, playing the Red Plate Special preset](docs/brownout.png)

> **Brownout has no speaker.** Like a real head driving a load box, it sounds fizzy straight into your
> monitors. Put a cabinet impulse response (any IR loader) or a cab simulator after it.

---

## Build it on Windows

**1. Install the tools (once).** Install *Visual Studio 2022* (the free Community edition) or the smaller
*Build Tools for Visual Studio*, and tick the **Desktop development with C++** workload. That workload
includes CMake.

**2. Build.** Open the *x64 Native Tools Command Prompt for VS* (Start menu), go to this folder, and run:

```bat
cmake -B build -A x64
cmake --build build --config Release --target Brownout_VST3
```

The first command downloads JUCE 9.0.6 (about 100 MB) into `build\`. The build takes a few minutes.

**3. Install.** Copy the folder `build\Brownout_artefacts\Release\VST3\Brownout.vst3` into
`C:\Program Files\Common Files\VST3\`. Then rescan plug-ins in your DAW. Brownout appears as **Brownout**
by **Stray Voltage**, filed under Distortion.

Other options:

- To have CMake copy the plug-in for you, add `-DBROWNOUT_COPY_AFTER_BUILD=ON` to the first command and run
  the build from a prompt opened with *Run as administrator*.
- To build the standalone app, use `--target Brownout_Standalone`. The app is written to
  `build\Brownout_artefacts\Release\Standalone\Brownout.exe`. It starts with the input muted so it cannot
  feed back: click **Settings...** in the banner, pick your interface and the input your guitar is on,
  and untick **Mute audio input**. Remember it has no speaker either.
- To build everything, including the tests, leave out `--target ...`.

### No compiler? Let GitHub build it

Push this folder to a GitHub repository. The workflow in `.github/workflows/build.yml` runs on every push. It
builds Brownout for Windows, macOS (Apple Silicon and Intel) and Linux, runs the tests on each platform, and
attaches the plug-ins as zip files. To download them, open the **Actions** tab, select the latest run, and
look under **Artifacts**.

## Build it on macOS

You need the Xcode command line tools and CMake (for example `brew install cmake`).

```sh
cmake -B build -G Xcode -DCMAKE_OSX_ARCHITECTURES="arm64;x86_64"
cmake --build build --config Release
```

Copy `Brownout.vst3` to `~/Library/Audio/Plug-Ins/VST3/` and `Brownout.component` to
`~/Library/Audio/Plug-Ins/Components/`. Both are in `build/Brownout_artefacts/Release/`. macOS quarantines
builds downloaded from GitHub. To clear the flag, run `xattr -dr com.apple.quarantine` on each bundle.

## Build it on Linux

```sh
sudo apt install build-essential cmake ninja-build libasound2-dev libjack-jackd2-dev libfreetype-dev \
  libfontconfig1-dev libx11-dev libxcomposite-dev libxcursor-dev libxext-dev libxi-dev libxinerama-dev \
  libxrandr-dev libxrender-dev libglu1-mesa-dev mesa-common-dev
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
mkdir -p ~/.vst3 && cp -r build/Brownout_artefacts/Release/VST3/Brownout.vst3 ~/.vst3/
```

If you already have a JUCE 9 checkout, add `-DBROWNOUT_JUCE_DIR=/path/to/JUCE` to skip the download. This
works on every platform.

---

## Plugging in

- **One input, like an amp.** Stereo input is summed to mono, and the same signal goes to both outputs.
- **Input level.** 0 dBFS at the plug-in's input counts as 2 V at the amp's input jack, about what a hot
  humbucker gives when you dig in. With a typical Hi-Z instrument input, your guitar peaks somewhere between
  -20 and -6 dBFS, which is where the channels are voiced. If everything sounds too clean or too dirty,
  turn **Input**, not the gain on your interface.
- **Volume.** The factory presets are within 6 dB of each other in loudness. Use **Output** to match your cab
  loader's input.

## How it works

```
in ─ L+R ─ Input ─ [Tight] ─ V1 ─ Gain (+Bright) ─ more triode stages ─ tone stack (Bass, Middle, Treble)
   ─ Master ─ phase inverter ─ two power valves (Bias) ─ output transformer ─ Output ─ out
                               └── negative feedback, with Presence and Depth taking it away ──┘
     all of it running off the B+ supply (Rectifier, Standby), which sags with what you play
```

Every stage is a model of the circuit rather than a curve: triodes with their cathode bypass and grid
current, a passive tone stack where the knobs interact and lose level like the real thing, a phase inverter
that runs out of headroom, push-pull power valves with real bias and crossover behaviour, screen-grid
compression, a power supply that sags (and recovers) with the current you draw, and an output transformer
that saturates. The valve stages run oversampled at about 170 kHz or more: 4x at 44.1 and 48 kHz, 2x at 88.2
and 96 kHz, none at 192 kHz. HQ doubles that.

### The faceplate

The panel is built like real hardware and drawn entirely in code, lit by one light up and to the left:
chrome bat-handle toggles on hex nuts, knurled knobs with spun brass caps, faceted jewel lamps, a
chicken-head rotary switch, a brushed metal plate held in by four screws, and pebbled vinyl with gold
piping. Hover over a knob to read its exact value, or over a channel lamp to read what the channel is.

| Control | What it does |
|---|---|
| **Preset** `<` `>` | Steps through 16 factory presets. Hover over the menu to read the description of the current one. |
| **HQ** | Doubles the oversampling (8x at 44.1 and 48 kHz). For mixing and rendering. It costs about twice the CPU, and adds no latency at 44.1 and 48 kHz (a few samples at higher rates). |
| **BYPASS** | The dry signal, delayed to line up with the amp, so it is click-free and latency-compensated. |
| **Channel** | Four different circuits, not four gain settings. **Clean**: two stages, tone stack up front, big and stiff. **Chime**: bright, jangly and compressed, breaks up early. **Crunch**: mid-forward crunch, rhythm at low gain and singing leads up top. **Lead**: four cascaded stages and a cold clipper, tight and saturated. |
| **Bright** | A capacitor across the Gain pot lets the treble skip past it. Strongest at low gain, like the real thing. |
| **Tight** | Trims the lows going into the first valve, for faster, firmer palm mutes. |
| **Power Valves** | A rotary switch: click a position to jump to it, click the knob to turn it a notch, or drag or scroll. **Stock** uses the valves the channel was designed around (6L6, EL84, EL34 and 6L6; hover over the switch to see which). Or pick EL34, 6L6, EL84, 6V6 or KT88 for any channel. EL84s run cathode-biased, the others fixed-bias. |
| **Bias** | 0 to 100%. Cold is tight and gritty, with crossover hash on quiet notes. Hot is fat and compressed, and the plates start to glow. |
| **Rectifier** | **Valve** sags and breathes when you dig in. **Silicon** stays stiff and punchy. |
| **Standby** | Takes the B+ away while the heaters stay warm. The amp goes quiet without a pop. Flip it back and the supply charges up again, more slowly with a valve rectifier. |
| **Input** | Input trim, from -18 to +18 dB. See *Plugging in*. |
| **Gain** | How hard the preamp valves are driven. |
| **Bass**, **Middle**, **Treble** | The passive tone stack. The knobs interact, and Middle changes how much the other two can do. |
| **Presence**, **Depth** | Take negative feedback away above and below, which opens up the top or deepens the bottom. |
| **Master** | How hard the power valves are driven. Turn it up for power-amp breakup, compression and sag. |
| **Output** | The final level, from -24 to +24 dB. |

### The view through the back

The top half of the window looks into the chassis, and everything in it shows what the circuit is doing.
The preamp valves light up with each stage's activity, and the power valves glow with the drive. When the
plates dissipate about twice their normal idle (a hot bias, played hard) they glow cherry red. The
rectifier valve works harder as the supply sags, and the transformers rattle when you slam the power
section. The **B+** meter shows the supply voltage: 460 V at rest, dipping into the red **BROWNOUT** zone
when a valve rectifier can't keep up, and diving in standby. The brass logo badge is backlit from the B+ as
well, so its glow dies in standby and flickers when the supply browns out.

### Factory presets

| Preset | Channel | Description |
|---|---|---|
| Init | Crunch | The Crunch channel with every knob at noon. Start here. |
| Glass Slipper | Clean | Sparkly clean with the Bright switch on. Fits every foot. |
| Jazz Cellar | Clean | Warm, round and a little smoky. Bring your own beret. |
| Edge of Reason | Clean | Clean when you are gentle, hairy when you dig in. |
| Sunday Jangle | Chime | Ringing open chords with a bell-like top end. |
| Sag Harbor | Chime | Small valves, a valve rectifier and a lot of squish. Spongy bliss. |
| Low Wattage Blues | Chime | A little amp working much too hard, in the best way. |
| Pub Rock Rumble | Crunch | Three chords, mid-forward crunch and a sticky floor. |
| Brownout Special | Crunch | Our namesake: the B+ sags, the notes squash and the mids sing. |
| Silicon Valley | Crunch | Solid-state rectifier and 6L6s: stiff, punchy and venture-funded. |
| Red Plate Special | Crunch | Big valves biased hot. Watch the plates start to glow. |
| Solder Smoke | Lead | A focused lead that smells faintly of rosin. |
| Tight Chug | Lead | Palm mutes that stop on a dime. |
| Bedroom Hero | Lead | All of the saturation, none of the eviction notices. |
| Neighbour Complaint | Lead | Maximum gain and a wall of power valves. Apologise in advance. |
| Fuse Blower | Lead | Every knob on 10. We accept no responsibility. |

---

## Tests

There are two test programs. Both are built by default, except when cross-compiling.

```sh
cmake --build build --config Release --target BrownoutTests BrownoutHostCheck
build/BrownoutTests_artefacts/Release/BrownoutTests [screenshot.png ["Preset Name" [scale]]]
build/BrownoutHostCheck_artefacts/Release/BrownoutHostCheck build/Brownout_artefacts/Release/VST3/Brownout.vst3
```

**BrownoutTests** plays a synthetic guitar through the real processor offline and makes 90 checks (91 when
it also writes a screenshot):

- every layout (mono, mono to stereo, stereo) at 44.1, 48, 88.2, 96 and 192 kHz, with the same tone and
  level at every rate
- the four channels: their gain structure, their character and their levels
- the tone stack, Bright, Tight, Presence and Depth, measured as frequency responses
- the power section: sag with each rectifier, bias and crossover distortion, every power valve, master breakup
  and the plate glow
- standby without pops, bypass nulling against the delayed input, and silence in giving silence out
- switching channels, valves and HQ while playing, without clicks
- the same output whatever block size the host uses, and safe handling of oversized blocks
- 20 seconds of random automation on every block, after which the amp must sound like new
- state save and load, every factory preset, and the editor (it can also write a screenshot, at 1.5x unless you
  give a scale)

**BrownoutHostCheck** loads the built `.vst3` through JUCE's VST3 hosting code, the same way a DAW does. It
checks scanning, latency reporting, programs, automation, state restore, sample-rate changes and the editor.

On Linux without a display, run both under `xvfb-run -a`.

On the build machine (a cloud Linux CPU at 48 kHz), Brownout uses about 4 to 6% of one core, and about 8% in
HQ. Latency is 6 samples at 44.1 and 48 kHz, 4 samples at 88.2 and 96 kHz, and none at 192 kHz. That's
about 0.13 ms, so you can play through it live.

## Make it yours

- **Names and IDs.** These are in `CMakeLists.txt`: `COMPANY_NAME`, `BUNDLE_ID`, `PLUGIN_MANUFACTURER_CODE`
  (4 characters, at least one uppercase) and `PLUGIN_CODE` (4 characters). Change them *before* you use the
  plug-in in real sessions. DAWs recognise a plug-in by these codes, so changing them later orphans old
  sessions.
- **Version.** Set it in `project(Brownout VERSION ...)`.
- **Look.** The panel hardware (knobs, switches, lamps, screws, vinyl and brushed metal) is drawn in code in
  `Source/gui/Hardware.cpp`, so there are no image files to replace. Colours are in `Source/gui/LookAndFeel.h`.
- **Presets.** Edit `Source/Presets.cpp`. Each preset lists only what differs from the defaults.
- **Channels.** Each channel is one entry in the table in `Source/dsp/Amp.h`: its stages, tone stack parts,
  power section and stock valves. Valve types are in `Source/dsp/PowerAmp.h`.
- **DSP.** The code is in `Source/dsp/`. It is header-only apart from `Engine.cpp`, and nothing on the audio
  thread allocates memory.

## Licence notes

- **JUCE** is dual-licensed under the AGPLv3 and the commercial JUCE 9 licence. Building Brownout for
  yourself is fine. To share or sell builds, either release your Brownout source under the AGPLv3, or get a
  JUCE licence. See [JUCE's licence page](https://juce.com/legal/juce-9-licence/) and its licensing FAQ.
- JUCE includes the VST3 SDK, which has its own licence (listed in JUCE's `JUCE.spdx.json`). VST is a
  trademark of Steinberg Media Technologies GmbH.
- The channels are generic circuit types, not copies of any particular amp. Valve type numbers such as EL34
  and 12AX7 are industry-standard part names.
