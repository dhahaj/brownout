#include "PluginEditor.h"
#include "Presets.h"
#include "dsp/Amp.h"
#include "gui/Hardware.h"

using namespace brn;
using namespace brn::ui;

namespace
{
    constexpr float kDesignW = (float) BrownoutEditor::designWidth, kDesignH = (float) BrownoutEditor::designHeight;

    const juce::Rectangle<float> kWindow    { 12.0f, 60.0f, 1096.0f, 184.0f };   // the view into the chassis
    const juce::Rectangle<float> kFaceplate { 16.0f, 250.0f, 1088.0f, 278.0f };
    const juce::Rectangle<float> kStrip     { 424.0f, 8.0f, 680.0f, 46.0f };     // the control strip up top
    constexpr float kWindowCorner = 9.0f, kPlateCorner = 8.0f, kStripCorner = 5.0f;

    juce::Path rounded (juce::Rectangle<float> r, float corner)
    {
        juce::Path p;
        p.addRoundedRectangle (r, corner);
        return p;
    }

    /** The edges of a raised part: bright where they face the light, dark where they face away. */
    void bevel (juce::Graphics& g, const juce::Path& outline, float size, float light, float dark)
    {
        juce::Graphics::ScopedSaveState s (g);
        g.reduceClipRegion (outline);
        const juce::PathStrokeType edge (size * 1.6f);
        g.setColour (juce::Colours::white.withAlpha (light));
        g.strokePath (outline, edge, juce::AffineTransform::translation (-hw::lightX * size, -hw::lightY * size));
        g.setColour (juce::Colours::black.withAlpha (dark));
        g.strokePath (outline, edge, juce::AffineTransform::translation (hw::lightX * size, hw::lightY * size));
    }

    /** The inside of an opening: its lip shadows the top and left, and the far walls catch the light. */
    void recessShade (juce::Graphics& g, juce::Rectangle<float> r, float corner, float depth, float alpha)
    {
        juce::Graphics::ScopedSaveState s (g);
        g.reduceClipRegion (rounded (r, corner));
        juce::ColourGradient top (juce::Colours::black.withAlpha (alpha), 0.0f, r.getY(),
                                  juce::Colours::transparentBlack, 0.0f, r.getY() + depth, false);
        g.setGradientFill (top);
        g.fillRect (r.withHeight (depth));
        juce::ColourGradient left (juce::Colours::black.withAlpha (alpha * 0.7f), r.getX(), 0.0f,
                                   juce::Colours::transparentBlack, r.getX() + depth * 0.7f, 0.0f, false);
        g.setGradientFill (left);
        g.fillRect (r.withWidth (depth * 0.7f));
        g.setColour (juce::Colours::white.withAlpha (alpha * 0.16f));
        g.drawRoundedRectangle (r.translated (-1.0f, -1.0f), corner, 1.2f);
    }

    /** The badge lettering: plain monoline capitals built from strokes, so the logo is the same on every system. */
    juce::Path badgeLetters (juce::Point<float> origin, float cap)
    {
        constexpr float pi = juce::MathConstants<float>::pi;
        juce::Path centre;
        float x = 0.0f;
        auto add = [&] (float width, const juce::Path& glyph)
        {
            centre.addPath (glyph, juce::AffineTransform::translation (x, 0.0f));
            x += width + 0.40f;
        };

        juce::Path b;
        b.startNewSubPath (0.0f, 1.0f);
        b.lineTo (0.0f, 0.0f);
        b.lineTo (0.30f, 0.0f);
        b.addCentredArc (0.30f, 0.235f, 0.235f, 0.235f, 0.0f, 0.0f, pi);
        b.lineTo (0.0f, 0.47f);
        b.startNewSubPath (0.0f, 0.47f);
        b.lineTo (0.32f, 0.47f);
        b.addCentredArc (0.32f, 0.735f, 0.265f, 0.265f, 0.0f, 0.0f, pi);
        b.lineTo (0.0f, 1.0f);

        juce::Path r;
        r.startNewSubPath (0.0f, 1.0f);
        r.lineTo (0.0f, 0.0f);
        r.lineTo (0.30f, 0.0f);
        r.addCentredArc (0.30f, 0.25f, 0.25f, 0.25f, 0.0f, 0.0f, pi);
        r.lineTo (0.0f, 0.5f);
        r.startNewSubPath (0.26f, 0.5f);
        r.lineTo (0.58f, 1.0f);

        juce::Path o;
        o.addEllipse (0.0f, 0.0f, 0.80f, 1.0f);

        juce::Path w;
        w.startNewSubPath (0.0f, 0.0f);
        w.lineTo (0.25f, 1.0f);
        w.lineTo (0.52f, 0.30f);
        w.lineTo (0.79f, 1.0f);
        w.lineTo (1.04f, 0.0f);

        juce::Path n;
        n.startNewSubPath (0.0f, 1.0f);
        n.lineTo (0.0f, 0.0f);
        n.lineTo (0.68f, 1.0f);
        n.lineTo (0.68f, 0.0f);

        juce::Path u;
        u.startNewSubPath (0.0f, 0.0f);
        u.lineTo (0.0f, 0.66f);
        u.addCentredArc (0.34f, 0.66f, 0.34f, 0.34f, 0.0f, 1.5f * pi, 0.5f * pi);
        u.lineTo (0.68f, 0.0f);

        juce::Path t;
        t.startNewSubPath (0.0f, 0.0f);
        t.lineTo (0.64f, 0.0f);
        t.startNewSubPath (0.32f, 0.0f);
        t.lineTo (0.32f, 1.0f);

        add (0.585f, b);
        add (0.58f, r);
        add (0.80f, o);
        add (1.04f, w);
        add (0.68f, n);
        add (0.80f, o);
        add (0.68f, u);
        add (0.64f, t);

        juce::Path outline;
        juce::PathStrokeType (0.18f * cap, juce::PathStrokeType::curved, juce::PathStrokeType::butt)
            .createStrokedPath (outline, centre, juce::AffineTransform::scale (cap).translated (origin), 8.0f);
        return outline;
    }

    juce::Rectangle<float> plaqueFor (const juce::Path& letters)
    {
        const auto lb = letters.getBounds();
        return { lb.getX() + 1.0f, lb.getBottom() + 4.0f, lb.getWidth() - 2.0f, 11.0f };
    }

    /** Polished brass letters standing off the vinyl, over a small engraved plaque. */
    void paintBadge (juce::Graphics& g, const juce::Path& letters)
    {
        const auto plaque = plaqueFor (letters);
        const auto plaquePath = rounded (plaque, 2.0f);
        hw::shadow (g, plaquePath, { 1.0f, 1.6f }, 2.5f, 0.75f);
        juce::ColourGradient brass (juce::Colour (0xffe6c482), 0.0f, plaque.getY(), juce::Colour (0xff8f6a33), 0.0f, plaque.getBottom(), false);
        brass.addColour (0.45, juce::Colour (0xffcfa862));
        g.setGradientFill (brass);
        g.fillPath (plaquePath);
        bevel (g, plaquePath, 0.8f, 0.45f, 0.4f);
        for (float x : { plaque.getX() + 5.5f, plaque.getRight() - 5.5f })
        {
            const juce::Point<float> c (x, plaque.getCentreY());
            juce::ColourGradient dome (juce::Colour (0xfffff2cf), c.x - 1.0f, c.y - 1.3f, juce::Colour (0xff6a4d22), c.x + 1.6f, c.y + 1.9f, true);
            g.setGradientFill (dome);
            g.fillEllipse (hw::circle (c, 2.0f));
        }
        juce::GlyphArrangement print;
        const auto textArea = plaque.reduced (12.0f, 0.0f);
        print.addFittedText (font (8.0f, true).withExtraKerningFactor (0.12f), "ALL-VALVE  /  HAND-WIRED IN FLOATING POINT",
                             textArea.getX(), textArea.getY() + 0.5f, textArea.getWidth(), textArea.getHeight(),
                             juce::Justification::centred, 1, 0.8f);
        g.setColour (juce::Colours::white.withAlpha (0.4f));      // the lower lip of each cut catches the light
        print.draw (g, juce::AffineTransform::translation (0.35f, 0.6f));
        g.setColour (juce::Colour (0xff3a2710));
        print.draw (g);

        // The letters, on short pins, so they throw a soft shadow
        const auto lb = letters.getBounds();
        hw::shadow (g, letters, { 2.0f, 2.8f }, 3.5f, 0.8f);
        g.setColour (juce::Colour (0xff3a2710));
        g.fillPath (letters, juce::AffineTransform::translation (0.6f, 1.0f));
        // Polished metal mirrors the room: bright above, a dark horizon, warm floor below
        juce::ColourGradient face (juce::Colour (0xfffff3cc), 0.0f, lb.getY(), juce::Colour (0xffffe39a), 0.0f, lb.getBottom(), false);
        face.addColour (0.30, juce::Colour (0xffe2b45c));
        face.addColour (0.50, juce::Colour (0xff6b4818));
        face.addColour (0.58, juce::Colour (0xff8d6326));
        face.addColour (0.82, juce::Colour (0xffd6a64c));
        hw::raised (g, letters, face, 0.9f, 0.5f, 0.45f);
    }

    void paintCabinet (juce::Graphics& g, const juce::Image& tolex)
    {
        const juce::Rectangle<float> all (0.0f, 0.0f, kDesignW, kDesignH);
        g.drawImage (tolex, all);
        juce::ColourGradient light (juce::Colours::white.withAlpha (0.045f), 0.0f, 0.0f,
                                    juce::Colours::black.withAlpha (0.28f), all.getRight(), all.getBottom(), false);
        light.addColour (0.4, juce::Colours::transparentBlack);
        g.setGradientFill (light);
        g.fillRect (all);
    }

    void paintWindow (juce::Graphics& g)
    {
        const auto w = kWindow;
        juce::ColourGradient inside (juce::Colour (0xff17120e), 0.0f, w.getY(), juce::Colour (0xff070504), 0.0f, w.getBottom(), false);
        g.setGradientFill (inside);
        g.fillPath (rounded (w, kWindowCorner));
        hw::piping (g, w, kWindowCorner);
    }

    void paintStrip (juce::Graphics& g, const juce::Image& texture)
    {
        const auto r = kStrip;
        const auto outline = rounded (r, kStripCorner);
        hw::shadow (g, outline, { 1.5f, 2.5f }, 5.0f, 0.8f);
        {
            juce::Graphics::ScopedSaveState s (g);
            g.reduceClipRegion (outline);
            g.drawImage (texture, r);
            juce::ColourGradient sheen (juce::Colours::white.withAlpha (0.09f), 0.0f, r.getY(),
                                        juce::Colours::black.withAlpha (0.3f), 0.0f, r.getBottom(), false);
            g.setGradientFill (sheen);
            g.fillRect (r);
        }
        bevel (g, outline, 1.0f, 0.25f, 0.55f);
        hw::screw (g, { r.getX() + 12.0f, r.getCentreY() }, 4.6f, 0.4f);
        hw::screw (g, { r.getRight() - 12.0f, r.getCentreY() }, 4.6f, 1.2f);

        // A printed rule between the preset controls and the switches
        g.setColour (colours::piping.withAlpha (0.35f));
        g.fillRect (juce::Rectangle<float> (851.5f, r.getY() + 11.0f, 1.0f, r.getHeight() - 22.0f));
    }

    void paintFaceplate (juce::Graphics& g, const juce::Image& texture)
    {
        const auto fp = kFaceplate;
        const auto outline = rounded (fp, kPlateCorner);
        {
            juce::Graphics::ScopedSaveState s (g);
            g.reduceClipRegion (outline);
            g.drawImage (texture, fp);
            // One broad reflection of the light, top left, falling away to the bottom right
            juce::ColourGradient sheen (juce::Colours::white.withAlpha (0.08f), fp.getX(), fp.getY(),
                                        juce::Colours::black.withAlpha (0.22f), fp.getRight(), fp.getBottom(), false);
            sheen.addColour (0.45, juce::Colours::transparentBlack);
            g.setGradientFill (sheen);
            g.fillRect (fp);
        }
        // The panel sits a little behind the vinyl
        recessShade (g, fp.reduced (1.5f), kPlateCorner, 12.0f, 0.5f);

        // Screen printing
        g.setColour (colours::piping.withAlpha (0.5f));
        auto vline = [&g] (float x, float y0, float y1) { g.fillRect (juce::Rectangle<float> (x - 0.5f, y0, 1.0f, y1 - y0)); };
        vline (646.0f, 266.0f, 348.0f);
        g.fillRect (juce::Rectangle<float> (40.0f, 357.5f, 1040.0f, 1.0f));
        for (float x : { 127.0f, 579.0f, 806.0f, 926.0f })
            vline (x, 372.0f, 506.0f);

        g.setColour (colours::cream.withAlpha (0.72f));
        g.setFont (font (9.0f, true).withExtraKerningFactor (0.22f));
        g.drawText ("STRAY", juce::Rectangle<float> (1030.0f, 470.0f, 72.0f, 11.0f), juce::Justification::centred, false);
        g.drawText ("VOLTAGE", juce::Rectangle<float> (1030.0f, 481.0f, 72.0f, 11.0f), juce::Justification::centred, false);

        // Four screws hold the panel in
        const float in = 11.0f;
        hw::screw (g, { fp.getX() + in, fp.getY() + in }, 5.0f, 0.3f);
        hw::screw (g, { fp.getRight() - in, fp.getY() + in }, 5.0f, 1.9f);
        hw::screw (g, { fp.getX() + in, fp.getBottom() - in }, 5.0f, 1.1f);
        hw::screw (g, { fp.getRight() - in, fp.getBottom() - in }, 5.0f, 2.6f);

        hw::piping (g, fp, kPlateCorner);
    }
} // namespace

//==============================================================================
BrownoutEditor::Content::Content()
{
    setOpaque (true);
    letters = badgeLetters ({ 28.0f, 8.5f }, 29.0f);
    logoArea = letters.getBounds().getUnion (plaqueFor (letters)).expanded (18.0f).getSmallestIntegerContainer()
                   .getIntersection ({ 0, 0, designWidth, (int) kWindow.getY() - 3 });
}

void BrownoutEditor::Content::render (float pixelsPerUnit)
{
    renderedScale = pixelsPerUnit;
    if (! tolex.isValid())
    {
        tolex = hw::tolex (designWidth * 2, designHeight * 2, colours::tolex, 2, 1959);
        plate = hw::brushed ((int) kFaceplate.getWidth() * 2, (int) kFaceplate.getHeight() * 2, colours::plate.brighter (0.08f), 7);
        strip = hw::brushed ((int) kStrip.getWidth() * 2, (int) kStrip.getHeight() * 2, juce::Colour (0xff2a2622), 11);
    }

    background = juce::Image (juce::Image::RGB, juce::jmax (1, juce::roundToInt (kDesignW * pixelsPerUnit)),
                              juce::jmax (1, juce::roundToInt (kDesignH * pixelsPerUnit)), false);
    {
        juce::Graphics g (background);
        g.addTransform (juce::AffineTransform::scale ((float) background.getWidth() / kDesignW, (float) background.getHeight() / kDesignH));
        g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
        paintCabinet (g, tolex);
        paintWindow (g);
        paintFaceplate (g, plate);
        paintStrip (g, strip);
    }

    // The badge and its backlight are separate layers, because the light browns out with the supply.
    const auto area = logoArea.toFloat();
    const int lw = juce::jmax (1, juce::roundToInt (area.getWidth() * pixelsPerUnit));
    const int lh = juce::jmax (1, juce::roundToInt (area.getHeight() * pixelsPerUnit));
    const auto toLayer = juce::AffineTransform::translation (-area.getX(), -area.getY())
                             .scaled ((float) lw / area.getWidth(), (float) lh / area.getHeight());
    halo = juce::Image (juce::Image::ARGB, lw, lh, true);
    {
        juce::Graphics g (halo);
        g.addTransform (toLayer);
        juce::DropShadow (colours::glow.withAlpha (0.8f), 14, {}).drawForPath (g, letters);
        juce::DropShadow (colours::amber.withAlpha (0.6f), 4, {}).drawForPath (g, letters);
    }
    badge = juce::Image (juce::Image::ARGB, lw, lh, true);
    {
        juce::Graphics g (badge);
        g.addTransform (toLayer);
        paintBadge (g, letters);
    }
}

void BrownoutEditor::Content::paint (juce::Graphics& g)
{
    // Render for the real pixel density, so the cached panels stay sharp at any window size or screen scale.
    // While the window is being resized, stretch the last render and redo it once the size settles.
    const float density = juce::jlimit (0.5f, 6.0f, g.getInternalContext().getPhysicalPixelScaleFactor());
    const bool stale = ! background.isValid() || std::abs (density - renderedScale) > 0.005f * renderedScale;
    if (stale && (! background.isValid() || renderNow))
        render (density);
    else if (stale)
        startTimer (200);
    renderNow = false;

    g.setImageResamplingQuality (juce::Graphics::mediumResamplingQuality);
    g.drawImage (background, getLocalBounds().toFloat());
    g.setOpacity (juce::jlimit (0.0f, 1.0f, logoGlow));
    g.drawImage (halo, logoArea.toFloat());
    g.setOpacity (1.0f);
    g.drawImage (badge, logoArea.toFloat());
}

void BrownoutEditor::Content::timerCallback()
{
    stopTimer();
    renderNow = true;
    repaint();
}

void BrownoutEditor::Content::paintOverChildren (juce::Graphics& g)
{
    // The lip of the opening shadows the top of everything inside the chassis.
    recessShade (g, kWindow.reduced (1.5f), kWindowCorner, 16.0f, 0.6f);
}

//==============================================================================
BrownoutEditor::BrownoutEditor (BrownoutProcessor& p)
    : AudioProcessorEditor (&p),
      proc (p),
      hq (p.apvts, pid::hq, "HQ", colours::amber),
      bypass (p.apvts, pid::bypass, "BYPASS", juce::Colour (0xffff4a3a)),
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

    // Control strip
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
    bplus.setTooltip ("B+ supply. Watch it sag when you dig in, more with the valve rectifier.");

    // Faceplate
    for (auto* c : std::initializer_list<juce::Component*> { &channel, &bright, &tight, &rectifier, &standby, &valves,
                                                              &inTrim, &gain, &bass, &mid, &treble, &presence, &depth,
                                                              &master, &bias, &outGain, &inMeter, &outMeter, &pilot })
        content.addAndMakeVisible (c);
    pilot.setInterceptsMouseClicks (false, false);

    juce::StringArray descriptions;
    for (int i = 0; i < 4; ++i)
        descriptions.add (juce::String (ampVoicing (i).name) + ": " + ampVoicing (i).blurb);
    channel.setDescriptions (descriptions);

    bright.setTooltip ("Bright: a cap across the gain pot lets the treble skip past it. Strongest at low gain.");
    tight.setTooltip ("Tight: trims the lows going into the first valve, for faster, firmer palm mutes.");
    rectifier.setTooltip ("Rectifier: a valve rectifier sags and breathes, silicon stays stiff and punchy.");
    standby.setTooltip ("Standby: the heaters stay warm but the B+ goes away. Flip it back and the supply charges up again.");
    bias.slider.setTooltip ("Bias: cold is tight and gritty with crossover hash; hot is fat and compressed. Hot valves glow red.");
    gain.slider.setTooltip ("Gain: how hard the preamp valves are driven.");
    master.slider.setTooltip ("Master: how hard the power valves are driven. Turn it up for power-amp breakup and sag.");
    presence.slider.setTooltip ("Presence: takes negative feedback away at the top, so the highs open up.");
    depth.slider.setTooltip ("Depth: takes negative feedback away at the bottom, for a deeper low end.");
    inTrim.slider.setTooltip ("Input: matches your DI level to the amp. 0 dBFS = a 2 V hot humbucker peak.");
    outGain.slider.setTooltip ("Output: final level. The amp has no speaker: put a cabinet IR after it.");

    // Set last, so every child picks up our look.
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

    // Control strip
    prevPreset.setBounds (448, 17, 28, 28);
    presetBox.setBounds (482, 14, 320, 34);
    nextPreset.setBounds (808, 17, 28, 28);
    hq.setBounds (868, 17, 68, 28);
    bypass.setBounds (946, 17, 134, 28);

    // Chassis
    bay.setBounds (18, 66, 820, 174);
    bplus.setBounds (846, 66, 258, 174);

    // Faceplate, top row
    channel.setBounds (34, 260, 440, 84);
    bright.setBounds (492, 256, 66, 100);
    tight.setBounds (566, 256, 66, 100);
    valves.setBounds (660, 256, 160, 100);
    bias.setBounds (828, 256, 86, 100);
    rectifier.setBounds (922, 256, 82, 100);
    standby.setBounds (1012, 256, 78, 100);

    // Faceplate, knob row
    inTrim.setBounds (28, 382, 82, 112);
    inMeter.setBounds (112, 398, 9, 82);
    const int knobY = 362, knobW = 106, knobH = 150;
    gain.setBounds (136, knobY, knobW, knobH);
    bass.setBounds (246, knobY, knobW, knobH);
    mid.setBounds (356, knobY, knobW, knobH);
    treble.setBounds (466, knobY, knobW, knobH);
    presence.setBounds (586, knobY, knobW, knobH);
    depth.setBounds (694, knobY, knobW, knobH);
    master.setBounds (812, knobY, knobW, knobH);
    outGain.setBounds (934, 382, 84, 112);
    outMeter.setBounds (1020, 398, 9, 82);
    pilot.setBounds (1034, 398, 64, 64);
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
    valves.setTooltip ("Power valves. Stock fits the ones the " + juce::String (v.name) + " channel was built around: "
                       + juce::String (powerTube (v.stockTube).name) + ".");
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

    // The badge is backlit from the B+: dark in standby, flickering when the supply sags hard.
    logoTarget = isStandby ? 0.08f : juce::jlimit (0.25f, 1.0f, 0.4f + 0.6f * (supplyShown - 0.78f) / 0.17f);
    if (! isStandby && supplyShown < 0.9f && flicker.nextFloat() < 0.35f)
        logoTarget *= 0.55f + 0.35f * flicker.nextFloat();
    const float next = content.logoGlow + (logoTarget - content.logoGlow) * 0.35f;
    if (std::abs (next - content.logoGlow) > 0.003f)
    {
        content.logoGlow = next;
        content.repaint (content.logoArea);
    }
}
