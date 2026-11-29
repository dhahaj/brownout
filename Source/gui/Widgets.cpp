#include "Widgets.h"

namespace brn::ui
{
namespace
{
    float smoothstep (float lo, float hi, float x)
    {
        const float t = juce::jlimit (0.0f, 1.0f, (x - lo) / (hi - lo));
        return t * t * (3.0f - 2.0f * t);
    }

    /** A faceted glass jewel lamp in a chrome bezel. */
    void paintJewel (juce::Graphics& g, juce::Point<float> c, float r, juce::Colour col, float lit)
    {
        if (lit > 0.01f)
        {
            juce::ColourGradient halo (col.withAlpha (0.55f * lit), c.x, c.y, col.withAlpha (0.0f), c.x + r * 2.6f, c.y, true);
            g.setGradientFill (halo);
            g.fillEllipse (juce::Rectangle<float> (r * 5.2f, r * 5.2f).withCentre (c));
        }
        g.setColour (juce::Colour (0xff9a8a74));
        g.fillEllipse (juce::Rectangle<float> (r * 2.5f, r * 2.5f).withCentre (c));
        g.setColour (juce::Colour (0xff2a241f));
        g.fillEllipse (juce::Rectangle<float> (r * 2.2f, r * 2.2f).withCentre (c));

        const auto bright = col.brighter (0.7f).interpolatedWith (col.darker (2.4f), 1.0f - lit);
        const auto deep = col.darker (0.3f).interpolatedWith (col.darker (3.6f), 1.0f - lit);
        juce::ColourGradient jg (bright, c.x - r * 0.3f, c.y - r * 0.4f, deep, c.x + r, c.y + r, true);
        g.setGradientFill (jg);
        g.fillEllipse (juce::Rectangle<float> (r * 2.0f, r * 2.0f).withCentre (c));

        // Facets and a specular highlight
        g.setColour (juce::Colours::black.withAlpha (0.18f));
        for (int i = 0; i < 6; ++i)
        {
            const float a = (float) i / 6.0f * juce::MathConstants<float>::twoPi;
            g.drawLine ({ c, c + juce::Point<float> (std::sin (a), std::cos (a)) * r }, 0.8f);
        }
        g.setColour (juce::Colours::white.withAlpha (0.35f + 0.3f * lit));
        g.fillEllipse (c.x - r * 0.55f, c.y - r * 0.62f, r * 0.5f, r * 0.36f);
    }
} // namespace

//==============================================================================
Knob::Knob (APVTS& state, const juce::String& paramID, const juce::String& captionIn, bool bipolar)
    : caption (captionIn)
{
    slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 80, 16);
    slider.getProperties().set ("bipolar", bipolar);
    // About 300 degrees of travel, like a real pot.
    slider.setRotaryParameters (juce::MathConstants<float>::pi * (7.0f / 6.0f), juce::MathConstants<float>::pi * (17.0f / 6.0f), true);
    slider.setMouseDragSensitivity (240);
    addAndMakeVisible (slider);
    attachment = std::make_unique<APVTS::SliderAttachment> (state, paramID, slider);

    if (auto* p = state.getParameter (paramID))
    {
        slider.setDoubleClickReturnValue (true, p->convertFrom0to1 (p->getDefaultValue()));
        slider.setTooltip (p->getName (64) + "  (double-click to reset)");
    }
}

void Knob::resized()
{
    auto r = getLocalBounds();
    r.removeFromTop (18);
    slider.setBounds (r);
}

void Knob::paint (juce::Graphics& g)
{
    g.setColour (isEnabled() ? colours::cream : colours::creamDim);
    g.setFont (font (12.5f, true));
    g.drawFittedText (caption.toUpperCase(), getLocalBounds().removeFromTop (18), juce::Justification::centred, 1);
}

//==============================================================================
ToggleSwitch::ToggleSwitch (APVTS& state, const juce::String& paramID, const juce::String& captionIn,
                            const juce::String& upLabelIn, const juce::String& downLabelIn, bool onIsUpIn)
    : juce::Button (captionIn), caption (captionIn), upLabel (upLabelIn), downLabel (downLabelIn), onIsUp (onIsUpIn)
{
    setClickingTogglesState (true);
    attachment = std::make_unique<APVTS::ButtonAttachment> (state, paramID, *this);
    if (auto* p = state.getParameter (paramID))
        setTooltip (p->getName (64));
}

void ToggleSwitch::paintButton (juce::Graphics& g, bool highlighted, bool)
{
    auto r = getLocalBounds().toFloat();
    const bool up = getToggleState() == onIsUp;

    g.setColour (colours::cream);
    g.setFont (font (12.0f, true));
    g.drawFittedText (caption.toUpperCase(), r.removeFromTop (17.0f).toNearestInt(), juce::Justification::centred, 1);

    g.setFont (font (10.0f, true));
    const auto upR = r.removeFromTop (13.0f), downR = r.removeFromBottom (13.0f);
    g.setColour (up ? colours::amber : colours::creamDim.withAlpha (0.7f));
    g.drawFittedText (upLabel, upR.toNearestInt(), juce::Justification::centred, 1);
    g.setColour (! up ? colours::amber : colours::creamDim.withAlpha (0.7f));
    g.drawFittedText (downLabel, downR.toNearestInt(), juce::Justification::centred, 1);

    const auto c = r.getCentre();
    const float s = juce::jmin (r.getWidth(), r.getHeight());
    const float nutR = s * 0.2f;

    // Mounting plate and hex nut
    g.setColour (juce::Colours::black.withAlpha (0.35f));
    g.fillEllipse (juce::Rectangle<float> (nutR * 3.0f, nutR * 3.0f).withCentre (c.translated (0.0f, 1.5f)));
    juce::ColourGradient ring (juce::Colour (0xffd9d4cc), c.x - nutR, c.y - nutR, juce::Colour (0xff57514a), c.x + nutR, c.y + nutR, false);
    g.setGradientFill (ring);
    g.fillEllipse (juce::Rectangle<float> (nutR * 2.7f, nutR * 2.7f).withCentre (c));
    juce::Path hex;
    hex.addPolygon (c, 6, nutR * 1.15f, 0.0f);
    juce::ColourGradient hexG (juce::Colour (0xffb8b2a8), c.x, c.y - nutR, juce::Colour (0xff3e3a35), c.x, c.y + nutR, false);
    g.setGradientFill (hexG);
    g.fillPath (hex);

    // Bat handle
    const float len = s * 0.46f, baseW = nutR * 0.95f, tipW = nutR * 0.6f;
    const float dy = up ? -1.0f : 1.0f;
    juce::Path handle;
    handle.startNewSubPath (c.x - baseW * 0.5f, c.y);
    handle.lineTo (c.x - tipW * 0.5f, c.y + dy * len);
    handle.lineTo (c.x + tipW * 0.5f, c.y + dy * len);
    handle.lineTo (c.x + baseW * 0.5f, c.y);
    handle.closeSubPath();
    juce::ColourGradient chrome (juce::Colour (0xff4a4540), c.x - baseW * 0.5f, c.y,
                                 juce::Colour (0xff4a4540), c.x + baseW * 0.5f, c.y, false);
    chrome.addColour (0.35, juce::Colour (0xfff4f0ea));
    chrome.addColour (0.6, juce::Colour (0xff9a948c));
    g.setGradientFill (chrome);
    g.fillPath (handle);
    const auto tip = juce::Point<float> (c.x, c.y + dy * len);
    g.fillEllipse (juce::Rectangle<float> (tipW * 1.25f, tipW * 1.25f).withCentre (tip));
    g.setColour (juce::Colours::white.withAlpha (highlighted ? 0.6f : 0.35f));
    g.fillEllipse (tip.x - tipW * 0.35f, tip.y - tipW * 0.4f, tipW * 0.45f, tipW * 0.3f);
}

//==============================================================================
Toggle::Toggle (APVTS& state, const juce::String& paramID, const juce::String& label, juce::Colour accent)
{
    setButtonText (label);
    setClickingTogglesState (true);
    setColour (juce::TextButton::buttonOnColourId, accent);
    attachment = std::make_unique<APVTS::ButtonAttachment> (state, paramID, *this);
    if (auto* p = state.getParameter (paramID))
        setTooltip (p->getName (64));
}

//==============================================================================
Choice::Choice (APVTS& state, const juce::String& paramID, const juce::String& captionIn)
    : caption (captionIn)
{
    if (auto* p = dynamic_cast<juce::AudioParameterChoice*> (state.getParameter (paramID)))
        box.addItemList (p->choices, 1);
    addAndMakeVisible (box);
    attachment = std::make_unique<APVTS::ComboBoxAttachment> (state, paramID, box);
}

void Choice::resized()
{
    auto r = getLocalBounds();
    if (caption.isNotEmpty())
        r.removeFromTop (18);
    box.setBounds (r);
}

void Choice::paint (juce::Graphics& g)
{
    if (caption.isEmpty())
        return;
    g.setColour (colours::cream);
    g.setFont (font (12.0f, true));
    g.drawFittedText (caption.toUpperCase(), getLocalBounds().removeFromTop (18), juce::Justification::centred, 1);
}

//==============================================================================
ChannelSelector::Lamp::Lamp (const juce::String& name, int indexIn)
    : juce::Button (name), index (indexIn)
{
}

void ChannelSelector::Lamp::paintButton (juce::Graphics& g, bool highlighted, bool down)
{
    auto r = getLocalBounds().toFloat().reduced (2.0f);
    const bool on = getToggleState();
    const auto col = colours::channel (index);

    auto jewel = r.removeFromTop (r.getHeight() * 0.62f);
    const float jr = juce::jmin (jewel.getWidth(), jewel.getHeight()) * 0.26f;
    paintJewel (g, jewel.getCentre(), jr * (down ? 0.95f : 1.0f), col, on ? 1.0f : (highlighted ? 0.18f : 0.0f));

    g.setColour (on ? colours::cream : (highlighted ? colours::cream.withAlpha (0.85f) : colours::creamDim));
    g.setFont (font (13.5f, true));
    g.drawFittedText (getName().toUpperCase(), r.toNearestInt(), juce::Justification::centred, 1);
}

ChannelSelector::ChannelSelector (APVTS& state, const juce::String& paramID)
{
    auto* param = state.getParameter (paramID);
    auto* choice = dynamic_cast<juce::AudioParameterChoice*> (param);
    jassert (choice != nullptr);
    if (choice == nullptr)
        return;

    for (int i = 0; i < choice->choices.size(); ++i)
    {
        auto* l = lamps.add (new Lamp (choice->choices[i], i));
        l->setTooltip ("Channel: " + choice->choices[i]);
        l->onClick = [this, i]
        {
            if (attachment != nullptr)
                attachment->setValueAsCompleteGesture ((float) i);
        };
        addAndMakeVisible (l);
    }

    attachment = std::make_unique<juce::ParameterAttachment> (*choice, [this] (float v)
    {
        current = juce::roundToInt (v);
        for (auto* l : lamps)
            l->setToggleState (l->index == current, juce::dontSendNotification);
    });
    attachment->sendInitialUpdate();
}

ChannelSelector::~ChannelSelector() = default;

void ChannelSelector::resized()
{
    auto r = getLocalBounds();
    const int w = lamps.isEmpty() ? 0 : r.getWidth() / lamps.size();
    for (auto* l : lamps)
        l->setBounds (r.removeFromLeft (w));
}

//==============================================================================
void LedMeter::push (float peak)
{
    level = juce::jmax (peak, level * 0.8f);
    if (peak >= hold)
    {
        hold = peak;
        holdTicks = 40;
    }
    else if (--holdTicks <= 0)
    {
        hold *= 0.92f;
    }
    repaint();
}

void LedMeter::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat();
    g.setColour (colours::chassis);
    g.fillRoundedRectangle (r, 2.5f);

    constexpr int segments = 14;
    const float gap = 1.5f;
    const float segH = (r.getHeight() - 4.0f - gap * (segments - 1)) / segments;
    const float db = juce::Decibels::gainToDecibels (level, -60.0f);
    const float holdDb = juce::Decibels::gainToDecibels (hold, -60.0f);
    for (int i = 0; i < segments; ++i)
    {
        // Segment i covers -42 dBFS up to +3 dBFS, 3 dB a step (top one is "over")
        const float segDb = -42.0f + 3.0f * (float) (i + 1);
        const auto col = segDb > 0.0f ? colours::meterHigh : (segDb > -9.0f ? colours::meterMid : colours::meterLow);
        const bool lit = db >= segDb - 3.0f;
        const bool held = std::abs (holdDb - (segDb - 1.5f)) <= 1.5f;
        const float y = r.getBottom() - 2.0f - (float) (i + 1) * segH - (float) i * gap;
        g.setColour (lit || held ? col : col.withAlpha (0.12f));
        g.fillRoundedRectangle (r.getX() + 2.0f, y, r.getWidth() - 4.0f, segH, 1.0f);
    }
}

//==============================================================================
void JewelLamp::setLit (float amount)
{
    if (std::abs (amount - lit) > 0.005f)
    {
        lit = amount;
        repaint();
    }
}

void JewelLamp::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat();
    paintJewel (g, r.getCentre(), juce::jmin (r.getWidth(), r.getHeight()) * 0.2f, colour, lit);
}

//==============================================================================
void ValveBay::setState (const BayState& s)
{
    st = s;
    auto approach = [] (float& v, float target, float attack, float release)
    {
        v += (target - v) * (target > v ? attack : release);
    };

    // In standby the heaters stay lit (that is the point of standby); only the plates go quiet.
    const float act0 = juce::jlimit (0.0f, 1.0f, s.stage[0]), act1 = juce::jlimit (0.0f, 1.0f, s.stage[1]);
    const float act2 = juce::jlimit (0.0f, 1.0f, s.stage[2]), act3 = juce::jlimit (0.0f, 1.0f, s.stage[3]);
    approach (v1.a, act0, 0.55f, 0.12f);
    approach (v1.b, act1, 0.55f, 0.12f);
    // V2 holds stages 3 and 4, or the cathode follower that drives the tone stack.
    approach (v2.a, s.numStages > 2 ? act2 : 0.0f, 0.55f, 0.12f);
    approach (v2.b, s.numStages > 3 ? act3 : act1 * 0.5f, 0.55f, 0.12f);
    const float drive = juce::jlimit (0.0f, 1.0f, s.drive);
    approach (inverter.a, drive * 0.8f, 0.5f, 0.1f);
    inverter.b = inverter.a;
    approach (power.a, drive, 0.5f, 0.08f);
    power.b = power.a;
    // Red plating starts at about twice the normal idle dissipation: a hot bias alone gives a hint
    // of it, a hot bias played hard gives the full glow. (Cathode-biased EL84s look after themselves.)
    approach (power.red, smoothstep (1.8f, 2.8f, s.heat), 0.05f, 0.03f);
    approach (rect.a, s.silicon ? 0.0f : juce::jlimit (0.0f, 1.0f, (1.0f - s.supply) * 5.0f), 0.4f, 0.1f);
    rect.b = rect.a;

    for (auto* gl : { &v1, &v2, &inverter, &power })
        gl->heater = 1.0f;
    approach (rect.heater, s.silicon ? 0.0f : 1.0f, 0.1f, 0.1f);
    repaint();
}

void ValveBay::paintValve (juce::Graphics& g, juce::Rectangle<float> r, const Glow& gl, bool isPower, bool dual,
                           const juce::String& label, const juce::String& type) const
{
    const float w = r.getWidth();
    auto labelArea = r.removeFromBottom (16.0f);
    auto base = r.removeFromBottom (w * (isPower ? 0.24f : 0.3f));
    auto glass = r;

    // The heater lights up the chassis around the valve.
    const float act = juce::jmax (gl.a, gl.b);
    const float halo = juce::jlimit (0.0f, 1.0f, gl.heater * 0.3f + 0.7f * act);
    if (halo > 0.01f)
    {
        const auto hc = glass.getCentre().translated (0.0f, glass.getHeight() * 0.12f);
        const auto hcol = colours::glow.interpolatedWith (colours::hot, gl.red);
        juce::ColourGradient hg (hcol.withAlpha (0.32f * halo), hc.x, hc.y, hcol.withAlpha (0.0f), hc.x + w * 1.3f, hc.y, true);
        g.setGradientFill (hg);
        g.fillEllipse (juce::Rectangle<float> (w * 2.6f, glass.getHeight() * 1.2f).withCentre (hc));
    }

    // Plate structures with the heater glowing between them
    auto inner = glass.reduced (w * 0.17f, 0.0f).withTrimmedTop (glass.getHeight() * 0.22f).withTrimmedBottom (glass.getHeight() * 0.1f);
    auto paintPlate = [&] (juce::Rectangle<float> pr, float activity)
    {
        const float hot = juce::jlimit (0.0f, 1.0f, 0.35f * gl.heater + 0.75f * activity);
        // Filament glow through the gap
        juce::ColourGradient fil (colours::glow.withAlpha (0.95f * hot), pr.getCentreX(), pr.getCentreY(),
                                  colours::glow.withAlpha (0.0f), pr.getCentreX() + pr.getWidth() * 0.6f, pr.getCentreY(), true);
        g.setGradientFill (fil);
        g.fillRect (pr.expanded (pr.getWidth() * 0.15f, 0.0f));
        // Plate: dark grey metal. When it overheats it glows cherry red, hottest in the middle.
        const float gapW = pr.getWidth() * 0.18f;
        const auto leftHalf = pr.withWidth ((pr.getWidth() - gapW) * 0.5f);
        const auto rightHalf = pr.withTrimmedLeft ((pr.getWidth() + gapW) * 0.5f);
        g.setColour (juce::Colour (0xff3b3a38).interpolatedWith (juce::Colour (0xff5a1c14), gl.red));
        g.fillRect (leftHalf);
        g.fillRect (rightHalf);
        if (gl.red > 0.01f)
        {
            const auto c = pr.getCentre();
            juce::ColourGradient cherry (juce::Colour (0xffff7a45).withAlpha (gl.red), c.x, c.y,
                                         juce::Colour (0xffb0241a).withAlpha (0.0f), c.x + pr.getWidth() * 0.72f, c.y, true);
            cherry.addColour (0.5, juce::Colour (0xffd8341f).withAlpha (0.9f * gl.red));
            g.setFillType (juce::FillType (cherry).transformed (juce::AffineTransform::scale (1.0f, 1.5f, c.x, c.y)));
            g.fillRect (leftHalf);
            g.fillRect (rightHalf);
        }
        g.setColour (juce::Colours::black.withAlpha (0.35f));
        for (int i = 1; i < 4; ++i)
        {
            const float y = pr.getY() + pr.getHeight() * (float) i / 4.0f;
            g.drawLine (pr.getX(), y, pr.getRight(), y, 0.8f);
        }
        // Filament line
        g.setColour (colours::amber.withAlpha (0.25f + 0.75f * hot));
        g.fillRect (pr.getCentreX() - 0.75f, pr.getY() + 2.0f, 1.5f, juce::jmax (0.0f, pr.getHeight() - 4.0f));
    };
    if (dual)
    {
        const float gap = inner.getWidth() * 0.12f;
        const float plateW = (inner.getWidth() - gap) * 0.5f;
        paintPlate (inner.withWidth (plateW), gl.a);
        paintPlate (inner.withTrimmedLeft (plateW + gap), gl.b);
    }
    else
    {
        paintPlate (inner, gl.a);
    }

    // Mica spacer and getter flash at the top of the glass
    g.setColour (juce::Colour (0xffbfb6a6).withAlpha (0.5f));
    g.fillRect (inner.getX() - 2.0f, inner.getY() - 4.0f, inner.getWidth() + 4.0f, 2.0f);
    juce::ColourGradient getter (juce::Colour (0xff5a5d63).withAlpha (0.9f), glass.getCentreX(), glass.getY(),
                                 juce::Colour (0xff5a5d63).withAlpha (0.0f), glass.getCentreX(), glass.getY() + glass.getHeight() * 0.2f, false);
    g.setGradientFill (getter);
    g.fillRoundedRectangle (glass.withHeight (glass.getHeight() * 0.22f), w * 0.45f);

    // Glass envelope with a reflection
    juce::Path env;
    env.addRoundedRectangle (glass.getX(), glass.getY(), glass.getWidth(), glass.getHeight(), w * 0.45f, w * 0.45f,
                             true, true, false, false);
    g.setColour (juce::Colour (0xffd8e4f0).withAlpha (0.08f));
    g.fillPath (env);
    g.setColour (juce::Colours::white.withAlpha (0.28f));
    g.strokePath (env, juce::PathStrokeType (1.0f));
    g.setColour (juce::Colours::white.withAlpha (0.22f));
    g.fillRoundedRectangle (glass.getX() + w * 0.12f, glass.getY() + glass.getHeight() * 0.18f, w * 0.07f, glass.getHeight() * 0.6f, w * 0.035f);

    // Type printed on the glass
    g.setColour (juce::Colours::white.withAlpha (0.55f));
    g.setFont (font (isPower ? 10.5f : 9.0f, true));
    g.drawFittedText (type, glass.withTrimmedTop (glass.getHeight() * 0.06f).withHeight (13.0f).toNearestInt(),
                      juce::Justification::centred, 1);

    // Bakelite base and socket
    g.setColour (juce::Colour (0xff1a1512));
    g.fillRoundedRectangle (base.reduced (w * 0.06f, 0.0f), 3.0f);
    g.setColour (juce::Colour (0xff3a2f27));
    g.fillRect (base.withTrimmedTop (base.getHeight() * 0.72f).expanded (w * 0.06f, 0.0f));

    g.setColour (colours::creamDim);
    g.setFont (font (10.0f, true));
    g.drawFittedText (label, labelArea.toNearestInt(), juce::Justification::centred, 1);
}

void ValveBay::paintDiodes (juce::Graphics& g, juce::Rectangle<float> r, float) const
{
    // A plug-in solid-state rectifier: a black puck with four diodes on top.
    auto labelArea = r.removeFromBottom (16.0f);
    auto puck = r.removeFromBottom (r.getWidth() * 0.55f).reduced (r.getWidth() * 0.1f, 0.0f);
    g.setColour (juce::Colour (0xff141210));
    g.fillRoundedRectangle (puck, 4.0f);
    g.setColour (juce::Colour (0xff3a2f27));
    g.drawRoundedRectangle (puck, 4.0f, 1.0f);
    for (int i = 0; i < 4; ++i)
    {
        const float dx = puck.getX() + puck.getWidth() * (0.14f + 0.22f * (float) i);
        auto d = juce::Rectangle<float> (dx, puck.getY() - puck.getHeight() * 0.55f, puck.getWidth() * 0.12f, puck.getHeight() * 0.55f);
        g.setColour (juce::Colour (0xff222222));
        g.fillRoundedRectangle (d, 2.0f);
        g.setColour (juce::Colour (0xffc9c9c9));
        g.fillRect (d.withTrimmedTop (d.getHeight() * 0.7f).withHeight (2.0f));
    }
    g.setColour (colours::creamDim);
    g.setFont (font (10.0f, true));
    g.drawFittedText ("SILICON", labelArea.toNearestInt(), juce::Justification::centred, 1);
}

void ValveBay::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();

    // Chassis: dark steel, lit from below by whatever is glowing
    juce::ColourGradient bg (juce::Colour (0xff17130f), r.getX(), r.getY(), juce::Colour (0xff0a0807), r.getX(), r.getBottom(), false);
    g.setGradientFill (bg);
    g.fillRoundedRectangle (r, 6.0f);

    // Perforated back panel
    g.setColour (juce::Colours::black.withAlpha (0.55f));
    for (float y = r.getY() + 10.0f; y < r.getBottom() - 34.0f; y += 9.0f)
        for (float x = r.getX() + 10.0f + (std::fmod (y, 18.0f) < 9.0f ? 0.0f : 4.5f); x < r.getRight() - 8.0f; x += 9.0f)
            g.fillEllipse (x, y, 3.5f, 3.5f);

    // Deck the valves stand on
    auto deck = r.removeFromBottom (30.0f);
    juce::ColourGradient deckG (juce::Colour (0xff4a443d), deck.getX(), deck.getY(), juce::Colour (0xff25211d), deck.getX(), deck.getBottom(), false);
    g.setGradientFill (deckG);
    g.fillRect (deck);

    const float floorY = deck.getY() + 16.0f;   // labels sit on the deck
    auto valveRect = [&] (float x, float w, float h) { return juce::Rectangle<float> (x, floorY - h, w, h + 16.0f - 2.0f); };

    const juce::String powerType = st.powerType;
    paintValve (g, valveRect (26.0f, 44.0f, 104.0f), v1, false, true, "V1", "12AX7");
    paintValve (g, valveRect (86.0f, 44.0f, 104.0f), v2, false, true, "V2", "12AX7");
    paintValve (g, valveRect (146.0f, 44.0f, 104.0f), inverter, false, true, "PI", "12AX7");
    paintValve (g, valveRect (230.0f, 66.0f, 132.0f), power, true, false, "V4", powerType);
    paintValve (g, valveRect (312.0f, 66.0f, 132.0f), power, true, false, "V5", powerType);
    if (st.silicon)
        paintDiodes (g, valveRect (404.0f, 58.0f, 122.0f), 1.0f);
    else
        paintValve (g, valveRect (404.0f, 58.0f, 122.0f), rect, true, false, "RECT", "GZ34");

    // Transformers: the big iron at the back, humming when you lean on it
    const float hum = juce::jmax (0.0f, power.a - 0.85f) * 2.0f;
    const auto jitter = juce::Point<float> (hum > 0.0f ? (rng.nextFloat() - 0.5f) * hum : 0.0f, 0.0f);
    auto iron = [&] (juce::Rectangle<float> b, const juce::String& name)
    {
        b = b.translated (jitter.x, jitter.y);
        juce::ColourGradient ig (juce::Colour (0xff2a2826), b.getX(), b.getY(), juce::Colour (0xff0c0b0a), b.getRight(), b.getBottom(), false);
        g.setGradientFill (ig);
        g.fillRoundedRectangle (b, 4.0f);
        g.setColour (juce::Colours::white.withAlpha (0.08f));
        for (int i = 1; i < 6; ++i)
            g.drawHorizontalLine ((int) (b.getY() + b.getHeight() * (float) i / 6.0f), b.getX() + 6.0f, b.getRight() - 6.0f);
        g.setColour (juce::Colour (0xff6b645b));
        g.drawRoundedRectangle (b, 4.0f, 1.0f);
        for (auto px : { b.getX() + 8.0f, b.getRight() - 14.0f })
            for (auto py : { b.getY() + 8.0f, b.getBottom() - 14.0f })
                g.fillEllipse (px, py, 6.0f, 6.0f);
        g.setColour (colours::creamDim.withAlpha (0.8f));
        g.setFont (font (10.0f, true));
        g.drawFittedText (name, b.reduced (14.0f).toNearestInt(), juce::Justification::centred, 2);
    };
    iron ({ 494.0f, floorY - 108.0f, 140.0f, 108.0f }, "OUTPUT\nTRANSFORMER");
    iron ({ 648.0f, floorY - 120.0f, 150.0f, 120.0f }, "POWER\nTRANSFORMER");

    // Silk-screen on the deck
    g.setColour (colours::creamDim.withAlpha (0.55f));
    g.setFont (font (9.5f, true));
    g.drawText (st.standby ? "STANDBY: HEATERS ON, B+ OFF" : "DANGER: HIGH VOLTAGE (SIMULATED)",
                deck.withTrimmedTop (17.0f).withTrimmedRight (14.0f).toNearestInt(), juce::Justification::centredRight, false);
}

//==============================================================================
void BPlusMeter::setSupply (float relative)
{
    const float target = nominalVolts * juce::jlimit (0.0f, 1.2f, relative);
    const float k = target < volts ? 0.45f : 0.22f;   // the needle dives quickly and climbs back more slowly
    const float next = volts + (target - volts) * k;
    if (std::abs (next - volts) > 0.05f)
    {
        volts = next;
        repaint();
    }
}

void BPlusMeter::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (2.0f);

    // Lamp-lit meter face
    g.setColour (juce::Colour (0xff0d0a08));
    g.fillRoundedRectangle (r, 7.0f);
    auto face = r.reduced (8.0f);
    g.setColour (juce::Colour (0xfff1e1bd));
    g.fillRoundedRectangle (face, 5.0f);
    juce::ColourGradient lamp (colours::amber.withAlpha (0.4f), face.getCentreX(), face.getBottom(),
                               juce::Colours::transparentWhite, face.getCentreX(), face.getY(), true);
    g.setGradientFill (lamp);
    g.fillRoundedRectangle (face, 5.0f);

    const auto pivot = juce::Point<float> (face.getCentreX(), face.getBottom() + 18.0f);
    const float radius = face.getHeight() * 0.86f;
    constexpr float vMin = 250.0f, vMax = 500.0f, a0 = -0.78f, a1 = 0.78f;
    auto angleFor = [&] (float v) { return a0 + (a1 - a0) * (juce::jlimit (vMin, vMax, v) - vMin) / (vMax - vMin); };
    auto onArc = [&] (float a, float rad) { return pivot + juce::Point<float> (std::sin (a), -std::cos (a)) * rad; };

    juce::Graphics::ScopedSaveState clip (g);
    g.reduceClipRegion (face.toNearestInt());

    // Red zone: the brownout
    {
        juce::Path zone;
        zone.addCentredArc (pivot.x, pivot.y, radius - 6.0f, radius - 6.0f, 0.0f, angleFor (vMin), angleFor (330.0f), true);
        g.setColour (juce::Colour (0xffc8321e));
        g.strokePath (zone, juce::PathStrokeType (7.0f));
    }
    juce::Path arc;
    arc.addCentredArc (pivot.x, pivot.y, radius, radius, 0.0f, a0, a1, true);
    g.setColour (colours::ink);
    g.strokePath (arc, juce::PathStrokeType (1.4f));

    g.setFont (font (10.5f, true));
    for (int v = 250; v <= 500; v += 25)
    {
        const float a = angleFor ((float) v);
        const bool major = v % 50 == 0;
        g.drawLine ({ onArc (a, radius), onArc (a, radius + (major ? 9.0f : 5.0f)) }, major ? 1.5f : 1.0f);
        if (major)
            g.drawText (juce::String (v), juce::Rectangle<float> (34.0f, 14.0f).withCentre (onArc (a, radius + 18.0f)),
                        juce::Justification::centred, false);
    }

    // Red-zone legend, set along the arc like a printed meter scale.
    {
        const float la = angleFor (290.0f);
        const auto c = onArc (la, radius - 19.0f);
        juce::Graphics::ScopedSaveState rotated (g);
        g.addTransform (juce::AffineTransform::rotation (la, c.x, c.y));
        g.setColour (juce::Colour (0xffa0281a));
        g.setFont (font (9.0f, true));
        g.drawText ("BROWNOUT", juce::Rectangle<float> (70.0f, 12.0f).withCentre (c), juce::Justification::centred, false);
    }

    // Legends sit in the bottom corners, where the needle never reaches (it lives between 250 V and 460 V).
    g.setColour (colours::ink.withAlpha (0.55f));
    g.setFont (font (8.5f, true));
    g.drawText ("DC VOLTS", face.reduced (10.0f, 7.0f).removeFromBottom (11.0f), juce::Justification::bottomLeft, false);
    auto legend = face.reduced (10.0f, 6.0f).removeFromBottom (30.0f).removeFromRight (70.0f);
    g.setColour (colours::ink);
    g.setFont (font (13.0f, true));
    g.drawText ("B+", legend.removeFromTop (15.0f), juce::Justification::centredRight, false);
    g.setFont (font (10.5f));
    g.drawText (juce::String (juce::roundToInt (volts)) + " V", legend, juce::Justification::centredRight, false);

    // Needle
    const float na = angleFor (volts);
    g.setColour (juce::Colours::black.withAlpha (0.2f));
    g.drawLine ({ pivot.translated (2.0f, 2.0f), onArc (na, radius + 6.0f).translated (2.0f, 2.0f) }, 1.6f);
    g.setColour (juce::Colour (0xff1b1410));
    g.drawLine ({ pivot, onArc (na, radius + 6.0f) }, 1.6f);
}
} // namespace brn::ui
