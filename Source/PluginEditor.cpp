#include "PluginEditor.h"
#include "Presets.h"
#include "dsp/Amp.h"

using namespace brn;
using namespace brn::ui;

namespace
{
    const juce::Rectangle<float> kFaceplate { 16.0f, 250.0f, 1088.0f, 278.0f };
    const juce::Rectangle<int> kLogo { 22, 4, 400, 56 };

    juce::Image makeTolex (int w, int h)
    {
        // Pebbled vinyl covering: a dark brown base with a fine random grain.
        juce::Image img (juce::Image::RGB, w, h, false);
        juce::Random rng (1959);
        juce::Image::BitmapData px (img, juce::Image::BitmapData::writeOnly);
        for (int y = 0; y < h; ++y)
            for (int x = 0; x < w; ++x)
            {
                const float n = rng.nextFloat() * 0.5f + rng.nextFloat() * 0.5f;
                const float shade = 0.82f + 0.3f * n + ((x * 7 + y * 13) % 29 == 0 ? 0.12f : 0.0f);
                px.setPixelColour (x, y, colours::tolex.withMultipliedBrightness (shade));
            }
        return img;
    }
} // namespace

//==============================================================================
void BrownoutEditor::Content::resized()
{
    if (! tolex.isValid() || tolex.getWidth() != getWidth() || tolex.getHeight() != getHeight())
        tolex = makeTolex (juce::jmax (1, getWidth()), juce::jmax (1, getHeight()));
}

void BrownoutEditor::Content::paint (juce::Graphics& g)
{
    if (tolex.isValid())
        g.drawImageAt (tolex, 0, 0);
    else
        g.fillAll (colours::tolex);

    // ---- Logo: lit by the B+, so it flickers when the supply browns out.
    {
        const auto area = kLogo.toFloat();
        const auto f = juce::Font (juce::FontOptions (38.0f, juce::Font::bold).withKerningFactor (0.16f));
        const float glow = juce::jlimit (0.0f, 1.0f, logoGlow);
        g.setFont (f);
        const auto textArea = area.withHeight (42.0f).toNearestInt();
        for (int i = 0; i < 8; ++i)
        {
            const float a = (float) i / 8.0f * juce::MathConstants<float>::twoPi;
            g.setColour (colours::glow.withAlpha (0.09f * glow));
            g.drawText ("BROWNOUT", textArea.translated (juce::roundToInt (std::cos (a) * 3.0f), juce::roundToInt (std::sin (a) * 3.0f)),
                        juce::Justification::centredLeft, false);
        }
        const auto lit = colours::cream.interpolatedWith (colours::amber, 0.35f);
        g.setColour (juce::Colour (0xff4a3726).interpolatedWith (lit, 0.25f + 0.75f * glow));
        g.drawText ("BROWNOUT", textArea, juce::Justification::centredLeft, false);

        g.setColour (colours::piping.withAlpha (0.85f));
        g.setFont (juce::Font (juce::FontOptions (10.5f, juce::Font::bold).withKerningFactor (0.16f)));
        g.drawFittedText ("ALL-VALVE AMPLIFIER  /  HAND-WIRED IN FLOATING POINT", area.withTrimmedTop (40.0f).withHeight (14.0f).toNearestInt(),
                          juce::Justification::centredLeft, 1, 0.8f);
    }

    // ---- Window into the chassis
    g.setColour (juce::Colours::black.withAlpha (0.6f));
    g.fillRoundedRectangle (juce::Rectangle<float> (12.0f, 60.0f, 1096.0f, 184.0f), 9.0f);
    g.setColour (colours::piping.withAlpha (0.5f));
    g.drawRoundedRectangle (juce::Rectangle<float> (12.5f, 60.5f, 1095.0f, 183.0f), 9.0f, 1.0f);

    // ---- Faceplate: chocolate anodised panel with gold piping and four screws
    {
        const auto fp = kFaceplate;
        g.setColour (juce::Colours::black.withAlpha (0.5f));
        g.fillRoundedRectangle (fp.translated (0.0f, 3.0f), 8.0f);
        juce::ColourGradient plate (colours::plateHi, fp.getX(), fp.getY(), colours::plate.darker (0.35f), fp.getX(), fp.getBottom(), false);
        g.setGradientFill (plate);
        g.fillRoundedRectangle (fp, 8.0f);

        // Brushed grain
        juce::Random grain (7);
        for (float y = fp.getY() + 3.0f; y < fp.getBottom() - 3.0f; y += 2.0f)
        {
            g.setColour (juce::Colours::white.withAlpha (0.012f + 0.02f * grain.nextFloat()));
            g.drawHorizontalLine ((int) y, fp.getX() + 4.0f, fp.getRight() - 4.0f);
        }

        g.setColour (colours::piping);
        g.drawRoundedRectangle (fp.reduced (1.0f), 8.0f, 2.0f);
        g.setColour (colours::piping.withAlpha (0.35f));
        g.drawRoundedRectangle (fp.reduced (5.0f), 6.0f, 1.0f);

        for (auto p : { juce::Point<float> (fp.getX() + 14.0f, fp.getY() + 14.0f), juce::Point<float> (fp.getRight() - 14.0f, fp.getY() + 14.0f),
                        juce::Point<float> (fp.getX() + 14.0f, fp.getBottom() - 14.0f), juce::Point<float> (fp.getRight() - 14.0f, fp.getBottom() - 14.0f) })
        {
            juce::ColourGradient screw (juce::Colour (0xffd6cfc2), p.x - 4.0f, p.y - 4.0f, juce::Colour (0xff5a534a), p.x + 4.0f, p.y + 4.0f, false);
            g.setGradientFill (screw);
            g.fillEllipse (p.x - 5.0f, p.y - 5.0f, 10.0f, 10.0f);
            g.setColour (juce::Colour (0xff2a2520));
            g.drawLine (p.x - 3.5f, p.y + 1.5f, p.x + 3.5f, p.y - 1.5f, 1.4f);
        }

        // Dividers between the sections
        g.setColour (colours::piping.withAlpha (0.45f));
        g.drawVerticalLine (648, fp.getY() + 14.0f, fp.getY() + 100.0f);
        g.drawHorizontalLine ((int) fp.getY() + 106, fp.getX() + 24.0f, fp.getRight() - 24.0f);
        for (int x : { 125, 577, 803, 925 })
            g.drawVerticalLine (x, fp.getY() + 122.0f, fp.getBottom() - 22.0f);

        // Channel description, in the channel's lamp colour
        g.setColour (lamp.withAlpha (0.9f));
        g.setFont (font (11.5f, true));
        g.drawText (blurb, juce::Rectangle<int> (36, 252 + 92, 600, 14), juce::Justification::centredLeft, true);

        g.setColour (colours::piping.withAlpha (0.7f));
        g.setFont (juce::Font (juce::FontOptions (9.5f, juce::Font::bold).withKerningFactor (0.2f)));
        // Footer of the power group, on the same line as the channel description (clear of the bias readout).
        g.drawText ("POWER SECTION", juce::Rectangle<int> (666, 252 + 92, 150, 14), juce::Justification::centredLeft, false);
    }
}

//==============================================================================
BrownoutEditor::BrownoutEditor (BrownoutProcessor& p)
    : AudioProcessorEditor (&p),
      proc (p),
      hq (p.apvts, pid::hq, "HQ", colours::cream),
      bypass (p.apvts, pid::bypass, "BYPASS", colours::amber),
      channel (p.apvts, pid::voicing),
      bright (p.apvts, pid::bright, "Bright", "ON", "OFF", true),
      tight (p.apvts, pid::tight, "Tight", "ON", "OFF", true),
      rectifier (p.apvts, pid::rectifier, "Rectifier", "SILICON", "VALVE", true),
      standby (p.apvts, pid::standby, "Standby", "PLAY", "STBY", false),
      valves (p.apvts, pid::tube, "Power Valves"),
      inTrim (p.apvts, pid::inTrim, "Input", true),
      gain (p.apvts, pid::gain, "Gain"),
      bass (p.apvts, pid::bass, "Bass"),
      mid (p.apvts, pid::mid, "Middle"),
      treble (p.apvts, pid::treble, "Treble"),
      presence (p.apvts, pid::presence, "Presence"),
      depth (p.apvts, pid::depth, "Depth"),
      master (p.apvts, pid::master, "Master"),
      bias (p.apvts, pid::bias, "Bias"),
      outGain (p.apvts, pid::outGain, "Output", true),
      pilot (juce::Colour (0xffff3b26))
{
    addAndMakeVisible (content);

    // Header
    for (auto* c : std::initializer_list<juce::Component*> { &prevPreset, &presetBox, &nextPreset, &hq, &bypass })
        content.addAndMakeVisible (c);
    const auto& presets = factoryPresets();
    for (int i = 0; i < (int) presets.size(); ++i)
        presetBox.addItem (presets[(size_t) i].name, i + 1);
    presetBox.onChange = [this]
    {
        const int idx = presetBox.getSelectedId() - 1;
        if (idx >= 0 && idx != proc.getCurrentProgram())
            proc.setCurrentProgram (idx);
        if (idx >= 0)
            presetBox.setTooltip (factoryPresets()[(size_t) idx].blurb);
    };
    prevPreset.onClick = [this]
    {
        const int n = proc.getNumPrograms();
        proc.setCurrentProgram ((proc.getCurrentProgram() + n - 1) % n);
    };
    nextPreset.onClick = [this]
    {
        proc.setCurrentProgram ((proc.getCurrentProgram() + 1) % proc.getNumPrograms());
    };
    prevPreset.setTooltip ("Previous preset");
    nextPreset.setTooltip ("Next preset");
    hq.setTooltip ("HQ: doubles the oversampling. For mixing and rendering; costs about twice the CPU.");
    bypass.setTooltip ("Bypass: the dry signal, delayed to line up with the amp. Click-free.");

    // Chassis
    content.addAndMakeVisible (bay);
    content.addAndMakeVisible (bplus);
    bay.setInterceptsMouseClicks (false, false);
    bplus.setInterceptsMouseClicks (false, false);
    bplus.setTooltip ("B+ supply. Watch it sag when you dig in, more with the valve rectifier.");

    // Faceplate
    for (auto* c : std::initializer_list<juce::Component*> { &channel, &bright, &tight, &rectifier, &standby, &valves,
                                                              &inTrim, &gain, &bass, &mid, &treble, &presence, &depth,
                                                              &master, &bias, &outGain, &inMeter, &outMeter, &pilot })
        content.addAndMakeVisible (c);
    pilot.setInterceptsMouseClicks (false, false);

    bright.setTooltip ("Bright: a cap across the gain pot lets the treble skip past it. Strongest at low gain.");
    tight.setTooltip ("Tight: trims the lows going into the first valve, for faster, firmer palm mutes.");
    rectifier.setTooltip ("Rectifier: a valve rectifier sags and breathes, silicon stays stiff and punchy.");
    standby.setTooltip ("Standby: the heaters stay warm but the B+ goes away. Flip it back and the supply charges up again.");
    valves.box.setTooltip ("Power valves. Stock puts in the ones this channel was designed around.");
    bias.slider.setTooltip ("Bias: cold is tight and gritty with crossover hash; hot is fat and compressed. Hot valves glow red.");
    gain.slider.setTooltip ("Gain: how hard the preamp valves are driven.");
    master.slider.setTooltip ("Master: how hard the power valves are driven. Turn it up for power-amp breakup and sag.");
    presence.slider.setTooltip ("Presence: takes negative feedback away at the top, so the highs open up.");
    depth.slider.setTooltip ("Depth: takes negative feedback away at the bottom, for a deeper low end.");
    inTrim.slider.setTooltip ("Input: matches your DI level to the amp. 0 dBFS = a 2 V hot humbucker peak.");
    outGain.slider.setTooltip ("Output: final level. The amp has no speaker: put a cabinet IR after it.");

    // Set last, so every child (and every slider text box) picks up our colours.
    setLookAndFeel (&lnf);

    // Window: read the saved size first, because setting the limits already triggers resized().
    const double scale = juce::jlimit (0.6, 2.0, (double) p.apvts.state.getProperty ("uiScale", 1.0));
    setResizable (true, true);
    setResizeLimits (designWidth * 3 / 5, designHeight * 3 / 5, designWidth * 2, designHeight * 2);
    getConstrainer()->setFixedAspectRatio ((double) designWidth / designHeight);
    setSize (juce::roundToInt (designWidth * scale), juce::roundToInt (designHeight * scale));
    constructed = true;

    refreshPresetBox();
    refreshChannelInfo (channel.getChannel());
    timerCallback();
    startTimerHz (30);
}

BrownoutEditor::~BrownoutEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void BrownoutEditor::paint (juce::Graphics& g)
{
    g.fillAll (colours::tolex);
}

void BrownoutEditor::resized()
{
    const float scale = (float) getWidth() / (float) designWidth;
    content.setBounds (0, 0, designWidth, designHeight);
    content.setTransform (juce::AffineTransform::scale (scale));
    if (constructed)
        proc.apvts.state.setProperty ("uiScale", scale, nullptr);

    // Header
    prevPreset.setBounds (430, 15, 30, 28);
    presetBox.setBounds (464, 15, 300, 28);
    nextPreset.setBounds (768, 15, 30, 28);
    hq.setBounds (918, 15, 64, 28);
    bypass.setBounds (990, 15, 110, 28);

    // Chassis
    bay.setBounds (18, 66, 820, 174);
    bplus.setBounds (846, 66, 258, 174);

    // Faceplate, top row
    channel.setBounds (34, 262, 440, 80);
    bright.setBounds (492, 258, 66, 94);
    tight.setBounds (566, 258, 66, 94);
    valves.setBounds (664, 280, 150, 48);
    bias.setBounds (828, 256, 86, 100);
    rectifier.setBounds (922, 258, 82, 94);
    standby.setBounds (1012, 258, 78, 94);

    // Faceplate, knob row
    inTrim.setBounds (32, 382, 84, 112);
    inMeter.setBounds (110, 398, 9, 82);
    const int knobY = 362, knobW = 106, knobH = 150;
    gain.setBounds (136, knobY, knobW, knobH);
    bass.setBounds (246, knobY, knobW, knobH);
    mid.setBounds (356, knobY, knobW, knobH);
    treble.setBounds (466, knobY, knobW, knobH);
    presence.setBounds (586, knobY, knobW, knobH);
    depth.setBounds (694, knobY, knobW, knobH);
    master.setBounds (812, knobY, knobW, knobH);
    outGain.setBounds (934, 382, 84, 112);
    outMeter.setBounds (1018, 398, 9, 82);
    pilot.setBounds (1040, 404, 52, 52);
}

void BrownoutEditor::refreshPresetBox()
{
    const int prog = proc.getCurrentProgram();
    if (prog != lastProgram)
    {
        lastProgram = prog;
        presetBox.setSelectedId (prog + 1, juce::dontSendNotification);
        presetBox.setTooltip (factoryPresets()[(size_t) juce::jlimit (0, (int) factoryPresets().size() - 1, prog)].blurb);
    }
}

void BrownoutEditor::refreshChannelInfo (int ch)
{
    lastChannel = ch;
    const auto& v = ampVoicing (ch);
    content.blurb = juce::String (v.name).toUpperCase() + ":  " + v.blurb;
    content.lamp = colours::channel (ch);
    // The first entry follows the channel: "Stock (EL34)" and so on. Read the selection before renaming,
    // because a ComboBox only reports an item as selected while the shown text still matches it.
    const bool stockShown = valves.box.getSelectedId() == 1;
    valves.box.changeItemText (1, "Stock (" + juce::String (powerTube (v.stockTube).name) + ")");
    if (stockShown)
        valves.box.setSelectedId (1, juce::dontSendNotification);
    content.repaint (16, 330, 1088, 30);
}

void BrownoutEditor::timerCallback()
{
    auto& m = proc.getEngine().meters;
    auto& s = proc.apvts;

    refreshPresetBox();
    if (channel.getChannel() != lastChannel)
        refreshChannelInfo (channel.getChannel());

    inMeter.push (m.inPeak.exchange (0.0f));
    outMeter.push (m.outPeak.exchange (0.0f));

    const float supply = m.supply.exchange (2.0f);
    if (supply < 1.5f)
        supplyShown = supply;
    bplus.setSupply (supplyShown);

    const bool isStandby = s.getRawParameterValue (pid::standby)->load() > 0.5f;
    const bool silicon = s.getRawParameterValue (pid::rectifier)->load() > 0.5f;
    const int tubeChoice = (int) s.getRawParameterValue (pid::tube)->load();
    const int ch = channel.getChannel();
    const int tubeIndex = tubeChoice <= 0 ? ampVoicing (ch).stockTube : tubeChoice - 1;

    BayState bs;
    for (int i = 0; i < 4; ++i)
        bs.stage[(size_t) i] = m.stage[i].exchange (0.0f);
    bs.numStages = m.numStages.load();
    bs.drive = m.powerDrive.exchange (0.0f);
    bs.heat = m.plateHeat.load();
    bs.supply = supplyShown;
    bs.standby = isStandby;
    bs.silicon = silicon;
    bs.powerType = powerTube (tubeIndex).name;
    bay.setState (bs);

    pilot.setLit (isStandby ? 0.12f : 1.0f);

    // The logo runs off the B+: dim in standby, flickering when the supply sags hard.
    logoTarget = isStandby ? 0.1f : juce::jlimit (0.25f, 1.0f, 0.4f + 0.6f * (supplyShown - 0.78f) / 0.17f);
    if (! isStandby && supplyShown < 0.9f && flicker.nextFloat() < 0.35f)
        logoTarget *= 0.55f + 0.35f * flicker.nextFloat();
    const float next = content.logoGlow + (logoTarget - content.logoGlow) * 0.35f;
    if (std::abs (next - content.logoGlow) > 0.003f)
    {
        content.logoGlow = next;
        content.repaint (kLogo.expanded (6));
    }
}
