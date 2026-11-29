#include "Widgets.h"
#include "Hardware.h"

namespace brn::ui
{
namespace
{
    float smoothstep (float lo, float hi, float x)
    {
        const float t = juce::jlimit (0.0f, 1.0f, (x - lo) / (hi - lo));
        return t * t * (3.0f - 2.0f * t);
    }

    /** Screen-printed panel lettering. */
    void printCaption (juce::Graphics& g, const juce::String& text, juce::Rectangle<int> area, bool enabled = true)
    {
        g.setColour (enabled ? colours::cream : colours::creamDim);
        g.setFont (font (12.0f, true).withExtraKerningFactor (0.06f));
        g.drawFittedText (text.toUpperCase(), area, juce::Justification::centred, 1);
    }
} // namespace

//==============================================================================
Knob::Knob (APVTS& state, const juce::String& paramID, const juce::String& captionIn, bool bipolar)
    : caption (captionIn)
{
    slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    slider.getProperties().set ("bipolar", bipolar);
    // About 300 degrees of travel, like a real pot.
    slider.setRotaryParameters (juce::MathConstants<float>::pi * (7.0f / 6.0f), juce::MathConstants<float>::pi * (17.0f / 6.0f), true);
    slider.setMouseDragSensitivity (240);
    slider.addMouseListener (this, false);
    slider.onValueChange = [this]
    {
        if (showValue)
            repaint (getLocalBounds().removeFromBottom (16));
    };
    addAndMakeVisible (slider);
    attachment = std::make_unique<APVTS::SliderAttachment> (state, paramID, slider);

    if (auto* p = state.getParameter (paramID))
    {
        slider.setDoubleClickReturnValue (true, p->convertFrom0to1 (p->getDefaultValue()));
        slider.setTooltip (p->getName (64) + "  (double-click to reset)");
    }
}

void Knob::updateHover()
{
    const bool show = slider.isMouseOverOrDragging();
    if (show != showValue)
    {
        showValue = show;
        repaint();
    }
}

void Knob::resized()
{
    auto r = getLocalBounds();
    r.removeFromTop (18);
    r.removeFromBottom (16);
    slider.setBounds (r);
}

void Knob::paint (juce::Graphics& g)
{
    printCaption (g, caption, getLocalBounds().removeFromTop (18), isEnabled());

    if (showValue)
    {
        const auto text = slider.getTextFromValue (slider.getValue());
        const auto area = getLocalBounds().removeFromBottom (16).toFloat();
        g.setFont (font (11.5f, true));
        const float tw = juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), text) + 14.0f;
        const auto tag = area.withSizeKeepingCentre (juce::jmin (area.getWidth(), tw), 15.0f);
        g.setColour (juce::Colours::black.withAlpha (0.6f));
        g.fillRoundedRectangle (tag, 3.0f);
        g.setColour (colours::amber);
        g.drawText (text, tag, juce::Justification::centred, false);
    }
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

void ToggleSwitch::paintButton (juce::Graphics& g, bool highlighted, bool down)
{
    auto r = getLocalBounds().toFloat();
    const bool up = getToggleState() == onIsUp;

    printCaption (g, caption, r.removeFromTop (17.0f).toNearestInt());
    g.setColour (colours::cream.withAlpha (0.8f));
    g.setFont (font (9.5f, true).withExtraKerningFactor (0.05f));
    g.drawFittedText (upLabel, r.removeFromTop (13.0f).toNearestInt(), juce::Justification::centred, 1);
    g.drawFittedText (downLabel, r.removeFromBottom (13.0f).toNearestInt(), juce::Justification::centred, 1);

    // The lever reaches about half the size past the pivot, so keep its tip clear of the labels.
    hw::batToggle (g, r.getCentre(), juce::jmin (r.getWidth(), r.getHeight() * 0.95f), up, highlighted || down);
}

//==============================================================================
Toggle::Toggle (APVTS& state, const juce::String& paramID, const juce::String& label, juce::Colour lamp)
{
    setButtonText (label);
    setClickingTogglesState (true);
    setColour (juce::TextButton::buttonOnColourId, lamp);
    attachment = std::make_unique<APVTS::ButtonAttachment> (state, paramID, *this);
    if (auto* p = state.getParameter (paramID))
        setTooltip (p->getName (64));
}

//==============================================================================
RotarySelector::RotarySelector (APVTS& state, const juce::String& paramID, const juce::String& captionIn)
    : caption (captionIn)
{
    auto* choice = dynamic_cast<juce::AudioParameterChoice*> (state.getParameter (paramID));
    jassert (choice != nullptr);
    if (choice == nullptr)
        return;

    legends = choice->choices;
    attachment = std::make_unique<juce::ParameterAttachment> (*choice, [this] (float v)
    {
        current = juce::jlimit (0, juce::jmax (0, legends.size() - 1), juce::roundToInt (v));
        repaint();
    });
    attachment->sendInitialUpdate();
    setRepaintsOnMouseActivity (true);
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

RotarySelector::~RotarySelector() = default;

float RotarySelector::hubRadius() const
{
    return juce::jmin ((float) getWidth() * 0.1f, (float) getHeight() * 0.165f);
}

juce::Point<float> RotarySelector::hub() const
{
    return { (float) getWidth() * 0.5f, (float) getHeight() - hubRadius() * 1.6f };
}

float RotarySelector::angleFor (int index) const
{
    // Half a turn of travel, nine o'clock to three o'clock.
    const int n = legends.size();
    return n <= 1 ? 0.0f : juce::degreesToRadians (-90.0f + 180.0f * (float) index / (float) (n - 1));
}

namespace
{
    juce::Font legendFont() { return font (9.5f, true); }
}

juce::Rectangle<float> RotarySelector::legendBounds (int index) const
{
    // Each legend sits just outside its dot, pushed outwards by its own size so none of them crowd the knob.
    const auto text = legends[index].toUpperCase();
    const float w = juce::GlyphArrangement::getStringWidth (legendFont(), text) + 2.0f, h = 11.0f;
    const float a = angleFor (index);
    const auto anchor = hw::polar (hub(), a, hubRadius() * 2.55f);
    return juce::Rectangle<float> (w, h).withCentre (anchor + juce::Point<float> (std::sin (a) * w * 0.5f, -std::cos (a) * h * 0.5f));
}

void RotarySelector::paint (juce::Graphics& g)
{
    printCaption (g, caption, getLocalBounds().removeFromTop (17));

    const auto c = hub();
    const float hr = hubRadius();
    g.setFont (legendFont());
    for (int i = 0; i < legends.size(); ++i)
    {
        g.setColour (colours::cream.withAlpha (i == current ? 1.0f : 0.8f));
        g.fillEllipse (hw::circle (hw::polar (c, angleFor (i), hr * 2.2f), 1.5f));
        g.drawText (legends[i].toUpperCase(), legendBounds (i), juce::Justification::centred, false);
    }
    hw::pointerKnob (g, c, hr, angleFor (current), isMouseOver (true));
}

void RotarySelector::mouseDown (const juce::MouseEvent&)
{
    dragStart = current;
    dragged = false;
    if (attachment != nullptr)
        attachment->beginGesture();
}

void RotarySelector::mouseDrag (const juce::MouseEvent& e)
{
    if (e.getDistanceFromDragStart() > 3)
        dragged = true;
    if (! dragged || attachment == nullptr || legends.isEmpty())
        return;
    // Up or right turns it clockwise, a notch every 22 pixels.
    const int steps = juce::roundToInt ((float) (e.getDistanceFromDragStartX() - e.getDistanceFromDragStartY()) / 22.0f);
    const int index = juce::jlimit (0, legends.size() - 1, dragStart + steps);
    if (index != current)
        attachment->setValueAsPartOfGesture ((float) index);
}

void RotarySelector::mouseUp (const juce::MouseEvent& e)
{
    if (attachment == nullptr || legends.isEmpty())
        return;
    if (! dragged)
    {
        int target = -1;
        for (int i = 0; i < legends.size(); ++i)
            if (legendBounds (i).expanded (3.0f).contains (e.position))
                target = i;
        if (target < 0 && e.position.getDistanceFrom (hub()) < hubRadius() * 2.2f)
            target = (current + 1) % legends.size();
        if (target >= 0 && target != current)
            attachment->setValueAsPartOfGesture ((float) target);
    }
    attachment->endGesture();
}

void RotarySelector::mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w)
{
    if (attachment == nullptr || legends.isEmpty())
        return;
    wheel += std::abs (w.deltaY) > std::abs (w.deltaX) ? w.deltaY : -w.deltaX;
    if (std::abs (wheel) < 0.12f)
        return;
    const int index = juce::jlimit (0, legends.size() - 1, current + (wheel > 0.0f ? 1 : -1));
    wheel = 0.0f;
    if (index != current)
        attachment->setValueAsCompleteGesture ((float) index);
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

    auto jewelArea = r.removeFromTop (r.getHeight() * 0.64f);
    const float jr = juce::jmin (jewelArea.getWidth(), jewelArea.getHeight()) * 0.3f;
    hw::jewel (g, jewelArea.getCentre(), jr, colours::channel (index), on ? 1.0f : (highlighted ? 0.1f : 0.0f), down);

    g.setColour (colours::cream.withAlpha (0.9f));
    g.setFont (font (12.5f, true).withExtraKerningFactor (0.06f));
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

void ChannelSelector::setDescriptions (const juce::StringArray& lines)
{
    for (int i = 0; i < juce::jmin (lines.size(), lamps.size()); ++i)
        lamps[i]->setTooltip (lines[i]);
}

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
    g.setColour (juce::Colour (0xff060505));
    g.fillRoundedRectangle (r, 2.0f);
    g.setColour (juce::Colours::white.withAlpha (0.1f));
    g.drawRoundedRectangle (r.reduced (0.5f), 2.0f, 0.7f);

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
        hw::led (g, { r.getX() + 2.0f, y, r.getWidth() - 4.0f, segH }, col, lit || held ? 1.0f : 0.0f);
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
    hw::jewel (g, r.getCentre(), juce::jmin (r.getWidth(), r.getHeight()) * 0.17f, colour, lit);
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
        // Plate: dark grey metal, a little lighter where it faces the light. When it overheats it
        // glows cherry red, hottest in the middle.
        const float gapW = pr.getWidth() * 0.18f;
        const auto leftHalf = pr.withWidth ((pr.getWidth() - gapW) * 0.5f);
        const auto rightHalf = pr.withTrimmedLeft ((pr.getWidth() + gapW) * 0.5f);
        for (const auto& half : { leftHalf, rightHalf })
        {
            juce::ColourGradient metal (juce::Colour (0xff4a4946).interpolatedWith (juce::Colour (0xff5a1c14), gl.red), half.getX(), 0.0f,
                                        juce::Colour (0xff2a2928).interpolatedWith (juce::Colour (0xff4a160f), gl.red), half.getRight(), 0.0f, false);
            g.setGradientFill (metal);
            g.fillRect (half);
        }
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
    juce::ColourGradient getter (juce::Colour (0xff6a6e75).withAlpha (0.95f), glass.getCentreX(), glass.getY(),
                                 juce::Colour (0xff5a5d63).withAlpha (0.0f), glass.getCentreX(), glass.getY() + glass.getHeight() * 0.2f, false);
    g.setGradientFill (getter);
    g.fillRoundedRectangle (glass.withHeight (glass.getHeight() * 0.22f), w * 0.45f);

    // Glass envelope: thicker-looking at the edges, with the room reflected down both sides
    juce::Path env;
    env.addRoundedRectangle (glass.getX(), glass.getY(), glass.getWidth(), glass.getHeight(), w * 0.45f, w * 0.45f,
                             true, true, false, false);
    juce::ColourGradient body (juce::Colour (0xffd8e4f0).withAlpha (0.14f), glass.getX(), 0.0f,
                               juce::Colour (0xffd8e4f0).withAlpha (0.14f), glass.getRight(), 0.0f, false);
    body.addColour (0.2, juce::Colour (0xffd8e4f0).withAlpha (0.03f));
    body.addColour (0.8, juce::Colour (0xffd8e4f0).withAlpha (0.03f));
    g.setGradientFill (body);
    g.fillPath (env);
    g.setColour (juce::Colours::white.withAlpha (0.3f));
    g.strokePath (env, juce::PathStrokeType (1.0f));
    g.setColour (juce::Colours::white.withAlpha (0.26f));
    g.fillRoundedRectangle (glass.getX() + w * 0.12f, glass.getY() + glass.getHeight() * 0.18f, w * 0.07f, glass.getHeight() * 0.6f, w * 0.035f);
    g.setColour (juce::Colours::white.withAlpha (0.09f));
    g.fillRoundedRectangle (glass.getRight() - w * 0.17f, glass.getY() + glass.getHeight() * 0.28f, w * 0.04f, glass.getHeight() * 0.45f, w * 0.02f);
    juce::ColourGradient dome (juce::Colours::white.withAlpha (0.28f), glass.getX() + w * 0.36f, glass.getY() + w * 0.16f,
                               juce::Colours::white.withAlpha (0.0f), glass.getX() + w * 0.62f, glass.getY() + w * 0.36f, true);
    g.setGradientFill (dome);
    g.fillEllipse (glass.getX() + w * 0.1f, glass.getY() + 1.0f, w * 0.6f, w * 0.4f);

    // Type printed on the glass
    g.setColour (juce::Colours::white.withAlpha (0.55f));
    g.setFont (font (isPower ? 10.5f : 9.0f, true));
    g.drawFittedText (type, glass.withTrimmedTop (glass.getHeight() * 0.06f).withHeight (13.0f).toNearestInt(),
                      juce::Justification::centred, 1);

    // Bakelite base, sitting in its socket on the chassis
    juce::ColourGradient bakelite (juce::Colour (0xff2c2622), base.getX(), 0.0f, juce::Colour (0xff0b0908), base.getRight(), 0.0f, false);
    bakelite.addColour (0.3, juce::Colour (0xff3d3530));
    g.setGradientFill (bakelite);
    g.fillRoundedRectangle (base.reduced (w * 0.06f, 0.0f), 3.0f);
    auto socket = base.withTrimmedTop (base.getHeight() * 0.7f).expanded (w * 0.08f, 0.0f);
    juce::ColourGradient socketG (juce::Colour (0xff4b423a), socket.getX(), socket.getY(), juce::Colour (0xff1b1714), socket.getX(), socket.getBottom(), false);
    g.setGradientFill (socketG);
    g.fillRoundedRectangle (socket, 1.5f);

    g.setColour (colours::creamDim);
    g.setFont (font (10.0f, true));
    g.drawFittedText (label, labelArea.toNearestInt(), juce::Justification::centred, 1);
}

void ValveBay::paintDiodes (juce::Graphics& g, juce::Rectangle<float> r) const
{
    // A plug-in solid-state rectifier: a black puck with four diodes on top.
    auto labelArea = r.removeFromBottom (16.0f);
    auto puck = r.removeFromBottom (r.getWidth() * 0.55f).reduced (r.getWidth() * 0.1f, 0.0f);
    juce::ColourGradient pg (juce::Colour (0xff2c2825), puck.getX(), 0.0f, juce::Colour (0xff0a0908), puck.getRight(), 0.0f, false);
    g.setGradientFill (pg);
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

void ValveBay::paintTransformer (juce::Graphics& g, juce::Rectangle<float> b, const juce::String& name, const juce::String& rating) const
{
    // Open-frame transformer from the side: a stack of laminations in a black steel frame,
    // with the paper-wrapped coil standing out of the middle.
    g.setColour (juce::Colours::black.withAlpha (0.5f));
    g.fillRoundedRectangle (b.translated (4.0f, 5.0f), 4.0f);

    juce::ColourGradient core (juce::Colour (0xff585b60), b.getX(), b.getY(), juce::Colour (0xff1a1b1e), b.getRight(), b.getBottom(), false);
    g.setGradientFill (core);
    g.fillRect (b);
    g.setColour (juce::Colours::black.withAlpha (0.3f));
    for (float x = b.getX() + 1.0f; x < b.getRight(); x += 2.0f)
        g.drawVerticalLine ((int) x, b.getY(), b.getBottom());

    const float fh = b.getHeight() * 0.15f;
    for (const auto& band : { b.withHeight (fh), b.withTrimmedTop (b.getHeight() - fh) })
    {
        juce::ColourGradient frame (juce::Colour (0xff403d3a), band.getX(), band.getY(), juce::Colour (0xff0a0a0a), band.getX(), band.getBottom(), false);
        g.setGradientFill (frame);
        g.fillRect (band);
        g.setColour (juce::Colours::white.withAlpha (0.2f));
        g.drawHorizontalLine ((int) band.getY(), band.getX(), band.getRight());
        for (float bx : { band.getX() + fh * 0.7f, band.getRight() - fh * 0.7f })
        {
            const auto bc = juce::Point<float> (bx, band.getCentreY());
            juce::Path bolt;
            bolt.addPolygon (bc, 6, fh * 0.34f, 0.3f);
            juce::ColourGradient bg (juce::Colour (0xffbab4ab), bc.x - fh * 0.3f, bc.y - fh * 0.3f, juce::Colour (0xff35322e), bc.x + fh * 0.3f, bc.y + fh * 0.3f, false);
            g.setGradientFill (bg);
            g.fillPath (bolt);
        }
    }

    auto coil = b.reduced (b.getWidth() * 0.22f, fh * 0.7f);
    g.setColour (juce::Colours::black.withAlpha (0.45f));
    g.fillRoundedRectangle (coil.translated (2.0f, 3.0f), 3.0f);
    juce::ColourGradient wrap (juce::Colour (0xff2e241c), coil.getX(), 0.0f, juce::Colour (0xff120d0a), coil.getRight(), 0.0f, false);
    wrap.addColour (0.25, juce::Colour (0xff54432f));
    g.setGradientFill (wrap);
    g.fillRoundedRectangle (coil, 3.0f);

    auto sticker = coil.reduced (coil.getWidth() * 0.13f, coil.getHeight() * 0.24f);
    g.setColour (juce::Colour (0xffd8ccae));
    g.fillRect (sticker);
    g.setColour (juce::Colour (0xff2a2018));
    g.setFont (font (9.0f, true));
    g.drawFittedText (name, sticker.removeFromTop (sticker.getHeight() * 0.55f).toNearestInt(), juce::Justification::centredBottom, 1);
    g.setFont (font (7.5f, true));
    g.drawFittedText (rating, sticker.toNearestInt(), juce::Justification::centred, 1);
}

void ValveBay::paintCapacitor (juce::Graphics& g, juce::Rectangle<float> b) const
{
    // An aluminium can capacitor: rolled rim, printed rating running up the side.
    g.setColour (juce::Colours::black.withAlpha (0.5f));
    g.fillRoundedRectangle (b.translated (3.0f, 4.0f), 3.0f);
    juce::ColourGradient al (juce::Colour (0xff5d6064), b.getX(), 0.0f, juce::Colour (0xff222426), b.getRight(), 0.0f, false);
    al.addColour (0.3, juce::Colour (0xffe8ebee));
    al.addColour (0.55, juce::Colour (0xff9ca0a4));
    g.setGradientFill (al);
    g.fillRoundedRectangle (b, 3.0f);
    g.setColour (juce::Colours::black.withAlpha (0.4f));
    g.drawHorizontalLine ((int) (b.getY() + 6.0f), b.getX() + 1.0f, b.getRight() - 1.0f);
    g.setColour (juce::Colours::white.withAlpha (0.35f));
    g.drawHorizontalLine ((int) (b.getY() + 7.0f), b.getX() + 1.0f, b.getRight() - 1.0f);

    juce::Graphics::ScopedSaveState state (g);
    g.addTransform (juce::AffineTransform::rotation (-juce::MathConstants<float>::halfPi, b.getCentreX(), b.getCentreY()));
    g.setColour (juce::Colour (0xff15171a).withAlpha (0.75f));
    g.setFont (font (8.0f, true));
    g.drawText ("50uF  500V", juce::Rectangle<float> (b.getHeight() - 18.0f, b.getWidth()).withCentre (b.getCentre()),
                juce::Justification::centred, false);
}

void ValveBay::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    juce::Path outline;
    outline.addRoundedRectangle (r, 6.0f);
    juce::Graphics::ScopedSaveState clip (g);
    g.reduceClipRegion (outline);

    // Punched steel back panel (drawn once, then reused), darker towards the bottom
    if (! backPanel.isValid())
        backPanel = hw::perforated (getWidth() * 2, getHeight() * 2, 18.0f, 3.4f, juce::Colour (0xff1d1814));
    g.setImageResamplingQuality (juce::Graphics::mediumResamplingQuality);
    g.drawImage (backPanel, r);
    juce::ColourGradient shade (juce::Colours::black.withAlpha (0.1f), 0.0f, r.getY(), juce::Colours::black.withAlpha (0.55f), 0.0f, r.getBottom(), false);
    g.setGradientFill (shade);
    g.fillRect (r);

    // Deck the valves stand on: the top of the chassis, its folded edge catching the light
    auto deck = r.removeFromBottom (30.0f);
    juce::ColourGradient deckG (juce::Colour (0xff4f4943), deck.getX(), deck.getY(), juce::Colour (0xff1d1916), deck.getX(), deck.getBottom(), false);
    g.setGradientFill (deckG);
    g.fillRect (deck);
    g.setColour (juce::Colours::white.withAlpha (0.25f));
    g.drawHorizontalLine ((int) deck.getY(), deck.getX(), deck.getRight());

    const float floorY = deck.getY() + 16.0f;   // labels sit on the deck
    auto valveRect = [&] (float x, float w, float h) { return juce::Rectangle<float> (x, floorY - h, w, h + 16.0f - 2.0f); };

    const juce::String powerType = st.powerType;
    paintValve (g, valveRect (26.0f, 44.0f, 104.0f), v1, false, true, "V1", "12AX7");
    paintValve (g, valveRect (86.0f, 44.0f, 104.0f), v2, false, true, "V2", "12AX7");
    paintValve (g, valveRect (146.0f, 44.0f, 104.0f), inverter, false, true, "PI", "12AX7");
    paintValve (g, valveRect (230.0f, 66.0f, 132.0f), power, true, false, "V4", powerType);
    paintValve (g, valveRect (312.0f, 66.0f, 132.0f), power, true, false, "V5", powerType);
    if (st.silicon)
        paintDiodes (g, valveRect (404.0f, 58.0f, 122.0f));
    else
        paintValve (g, valveRect (404.0f, 58.0f, 122.0f), rect, true, false, "RECT", "GZ34");
    paintCapacitor (g, { 466.0f, floorY - 80.0f, 22.0f, 80.0f });

    // The big iron at the back, humming when you lean on it
    const float hum = juce::jmax (0.0f, power.a - 0.85f) * 2.0f;
    const float jitter = hum > 0.0f ? (rng.nextFloat() - 0.5f) * hum : 0.0f;
    paintTransformer (g, juce::Rectangle<float> (494.0f, floorY - 108.0f, 140.0f, 108.0f).translated (jitter, 0.0f), "OUTPUT", "4 - 8 - 16 OHM");
    paintTransformer (g, juce::Rectangle<float> (648.0f, floorY - 120.0f, 150.0f, 120.0f).translated (jitter, 0.0f), "POWER", "460 V  CT");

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

    // Bakelite case, screwed to the chassis
    juce::ColourGradient bakelite (juce::Colour (0xff3d3935), r.getX(), r.getY(), juce::Colour (0xff070605), r.getX(), r.getBottom(), false);
    g.setGradientFill (bakelite);
    g.fillRoundedRectangle (r, 8.0f);
    g.setColour (juce::Colours::white.withAlpha (0.14f));
    g.drawRoundedRectangle (r.reduced (0.6f), 8.0f, 1.0f);
    hw::screw (g, { r.getX() + 7.0f, r.getCentreY() }, 3.4f, 0.5f);
    hw::screw (g, { r.getRight() - 7.0f, r.getCentreY() }, 3.4f, 1.2f);

    // Lamp-lit meter face
    auto face = r.reduced (14.0f, 9.0f);
    g.setColour (juce::Colour (0xfff1e1bd));
    g.fillRoundedRectangle (face, 4.0f);
    juce::ColourGradient lamp (colours::amber.withAlpha (0.4f), face.getCentreX(), face.getBottom(),
                               juce::Colours::transparentWhite, face.getCentreX(), face.getY(), true);
    g.setGradientFill (lamp);
    g.fillRoundedRectangle (face, 4.0f);

    const auto pivot = juce::Point<float> (face.getCentreX(), face.getBottom() + 18.0f);
    const float radius = face.getHeight() * 0.86f;
    constexpr float vMin = 250.0f, vMax = 500.0f, a0 = -0.78f, a1 = 0.78f;
    auto angleFor = [&] (float v) { return a0 + (a1 - a0) * (juce::jlimit (vMin, vMax, v) - vMin) / (vMax - vMin); };
    auto onArc = [&] (float a, float rad) { return hw::polar (pivot, a, rad); };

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
    g.drawText ("DC VOLTS", face.reduced (8.0f, 6.0f).removeFromBottom (11.0f), juce::Justification::bottomLeft, false);
    auto legend = face.reduced (8.0f, 5.0f).removeFromBottom (30.0f).removeFromRight (70.0f);
    g.setColour (colours::ink);
    g.setFont (font (13.0f, true));
    g.drawText ("B+", legend.removeFromTop (15.0f), juce::Justification::centredRight, false);
    g.setFont (font (10.5f));
    g.drawText (juce::String (juce::roundToInt (volts)) + " V", legend, juce::Justification::centredRight, false);

    // Needle, its shadow on the face, and the cover over its pivot
    const float na = angleFor (volts);
    g.setColour (juce::Colours::black.withAlpha (0.2f));
    g.drawLine ({ pivot.translated (2.0f, 2.0f), onArc (na, radius + 6.0f).translated (2.0f, 2.0f) }, 1.6f);
    g.setColour (juce::Colour (0xff1b1410));
    g.drawLine ({ pivot, onArc (na, radius + 6.0f) }, 1.6f);
    {
        const auto pc = juce::Point<float> (face.getCentreX(), face.getBottom() + 5.0f);
        juce::ColourGradient cover (juce::Colour (0xff45403b), pc.x - 14.0f, pc.y - 22.0f, juce::Colour (0xff060505), pc.x + 14.0f, pc.y, false);
        g.setGradientFill (cover);
        g.fillEllipse (hw::circle (pc, 22.0f));
        g.setColour (juce::Colours::white.withAlpha (0.18f));
        g.drawEllipse (hw::circle (pc, 21.5f), 0.8f);
    }

    // The case shades the top of the face, and the glass catches the room
    juce::ColourGradient inner (juce::Colours::black.withAlpha (0.35f), 0.0f, face.getY(), juce::Colours::transparentBlack, 0.0f, face.getY() + 12.0f, false);
    g.setGradientFill (inner);
    g.fillRect (face.withHeight (12.0f));
    juce::Path glare;
    glare.startNewSubPath (face.getX(), face.getY());
    glare.lineTo (face.getX() + face.getWidth() * 0.55f, face.getY());
    glare.lineTo (face.getX(), face.getY() + face.getHeight() * 0.8f);
    glare.closeSubPath();
    g.setColour (juce::Colours::white.withAlpha (0.07f));
    g.fillPath (glare);
}
} // namespace brn::ui
