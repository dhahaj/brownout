#include "LookAndFeel.h"

namespace brn::ui
{
juce::Colour colours::channel (int index)
{
    static const juce::Colour c[] = { juce::Colour (0xff8fd3ff),    // Clean: cool blue
                                      juce::Colour (0xffffd36a),    // Chime: gold
                                      juce::Colour (0xffff9a3c),    // Crunch: amber
                                      juce::Colour (0xffff4a3a) };  // Lead: red
    return c[juce::jlimit (0, 3, index)];
}

juce::Font font (float height, bool bold)
{
    return juce::Font (juce::FontOptions (height, bold ? juce::Font::bold : juce::Font::plain));
}

BrownoutLookAndFeel::BrownoutLookAndFeel()
{
    using namespace colours;
    setColour (juce::ResizableWindow::backgroundColourId, tolex);
    setColour (juce::Label::textColourId, cream);
    setColour (juce::Slider::textBoxTextColourId, creamDim);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::textBoxHighlightColourId, amber.withAlpha (0.35f));
    setColour (juce::Slider::rotarySliderFillColourId, amber);
    setColour (juce::Slider::rotarySliderOutlineColourId, track);
    setColour (juce::ComboBox::backgroundColourId, chassis);
    setColour (juce::ComboBox::textColourId, cream);
    setColour (juce::ComboBox::outlineColourId, outline);
    setColour (juce::ComboBox::arrowColourId, creamDim);
    setColour (juce::PopupMenu::backgroundColourId, plate.darker (0.4f));
    setColour (juce::PopupMenu::textColourId, cream);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, amber.withAlpha (0.3f));
    setColour (juce::PopupMenu::highlightedTextColourId, cream);
    setColour (juce::TextButton::buttonColourId, plateHi);
    setColour (juce::TextButton::buttonOnColourId, amber);
    setColour (juce::TextButton::textColourOffId, cream);
    setColour (juce::TextButton::textColourOnId, ink);
    setColour (juce::TextEditor::backgroundColourId, chassis);
    setColour (juce::TextEditor::textColourId, cream);
    setColour (juce::TextEditor::highlightColourId, amber.withAlpha (0.35f));
    setColour (juce::CaretComponent::caretColourId, amber);
    setColour (juce::TooltipWindow::backgroundColourId, plate.darker (0.5f));
    setColour (juce::TooltipWindow::textColourId, cream);
    setColour (juce::TooltipWindow::outlineColourId, piping.withAlpha (0.6f));
}

void BrownoutLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                                            float startAngle, float endAngle, juce::Slider& s)
{
    const auto bounds = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h);
    const float R = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
    const auto c = bounds.getCentre();
    const bool bipolar = (bool) s.getProperties().getWithDefault ("bipolar", false);
    const bool enabled = s.isEnabled();
    const auto accent = s.findColour (juce::Slider::rotarySliderFillColourId);
    const float angle = startAngle + pos * (endAngle - startAngle);
    auto dir = [] (float a) { return juce::Point<float> (std::sin (a), -std::cos (a)); };

    // The scale is printed on the faceplate: 0 to 10 around a dial, ticks for the trims.
    const auto ink = colours::cream.withAlpha (enabled ? 0.85f : 0.35f);
    g.setColour (ink);
    if (! bipolar)
    {
        g.setFont (font (juce::jlimit (7.5f, 11.5f, R * 0.2f), true));
        const float numR = R * 0.87f;
        for (int i = 0; i <= 10; ++i)
        {
            const float a = startAngle + (float) i / 10.0f * (endAngle - startAngle);
            const auto p = c + dir (a) * numR;
            g.drawText (juce::String (i), juce::Rectangle<float> (R * 0.4f, R * 0.25f).withCentre (p),
                        juce::Justification::centred, false);
        }
    }
    else
    {
        for (int i = 0; i <= 10; ++i)
        {
            const float a = startAngle + (float) i / 10.0f * (endAngle - startAngle);
            const bool major = i == 0 || i == 5 || i == 10;
            g.drawLine ({ c + dir (a) * (R * (major ? 0.78f : 0.83f)), c + dir (a) * (R * 0.95f) }, major ? 1.6f : 1.0f);
        }
    }

    // A faint glow trail shows the setting at a glance.
    {
        const float arcR = R * 0.72f;
        const float from = bipolar ? (startAngle + endAngle) * 0.5f : startAngle;
        if (std::abs (angle - from) > 0.001f)
        {
            juce::Path arc;
            arc.addCentredArc (c.x, c.y, arcR, arcR, 0.0f, juce::jmin (from, angle), juce::jmax (from, angle), true);
            g.setColour (accent.withAlpha (enabled ? 0.75f : 0.25f));
            g.strokePath (arc, juce::PathStrokeType (juce::jmax (1.5f, R * 0.045f), juce::PathStrokeType::curved,
                                                     juce::PathStrokeType::rounded));
        }
    }

    // Knob: drop shadow, knurled skirt, domed cap and a cream pointer line.
    const float skirtR = R * 0.64f, capR = R * 0.47f;
    g.setColour (juce::Colours::black.withAlpha (0.45f));
    g.fillEllipse (c.x - skirtR + R * 0.03f, c.y - skirtR + R * 0.08f, skirtR * 2.0f, skirtR * 2.0f);

    juce::ColourGradient skirt (juce::Colour (0xff3a3632), c.x - skirtR * 0.6f, c.y - skirtR,
                                juce::Colour (0xff060505), c.x + skirtR * 0.5f, c.y + skirtR, false);
    g.setGradientFill (skirt);
    g.fillEllipse (c.x - skirtR, c.y - skirtR, skirtR * 2.0f, skirtR * 2.0f);
    g.setColour (juce::Colours::white.withAlpha (0.07f));
    for (int i = 0; i < 36; ++i)
    {
        const float a = (float) i / 36.0f * juce::MathConstants<float>::twoPi + angle;
        g.drawLine ({ c + dir (a) * (skirtR * 0.82f), c + dir (a) * (skirtR * 0.98f) }, 1.0f);
    }

    juce::ColourGradient cap (juce::Colour (0xff4a4540), c.x - capR * 0.5f, c.y - capR * 0.8f,
                              juce::Colour (0xff100e0c), c.x + capR * 0.4f, c.y + capR, true);
    g.setGradientFill (cap);
    g.fillEllipse (c.x - capR, c.y - capR, capR * 2.0f, capR * 2.0f);
    g.setColour (juce::Colours::black.withAlpha (0.6f));
    g.drawEllipse (c.x - capR, c.y - capR, capR * 2.0f, capR * 2.0f, 1.0f);

    g.setColour (enabled ? colours::cream : colours::creamDim);
    g.drawLine ({ c + dir (angle) * (R * 0.12f), c + dir (angle) * (skirtR * 0.96f) }, juce::jmax (2.0f, R * 0.075f));
}

void BrownoutLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&,
                                                bool highlighted, bool down)
{
    const auto r = b.getLocalBounds().toFloat().reduced (1.0f);
    const float corner = juce::jmin (6.0f, r.getHeight() * 0.5f);
    const auto onColour = b.findColour (juce::TextButton::buttonOnColourId);

    if (b.getToggleState())
    {
        g.setColour (onColour.withAlpha (0.25f));
        g.fillRoundedRectangle (r.expanded (1.0f), corner + 1.0f);
        g.setColour (onColour.withMultipliedBrightness (down ? 0.85f : (highlighted ? 1.08f : 1.0f)));
        g.fillRoundedRectangle (r, corner);
    }
    else
    {
        juce::ColourGradient grad (colours::plateHi.brighter (highlighted ? 0.15f : 0.05f), r.getX(), r.getY(),
                                   colours::plate.darker (down ? 0.5f : 0.3f), r.getX(), r.getBottom(), false);
        g.setGradientFill (grad);
        g.fillRoundedRectangle (r, corner);
        g.setColour (colours::outline.brighter (0.25f));
        g.drawRoundedRectangle (r, corner, 1.0f);
    }
}

void BrownoutLookAndFeel::drawButtonText (juce::Graphics& g, juce::TextButton& b, bool, bool)
{
    g.setFont (getTextButtonFont (b, b.getHeight()));
    g.setColour (b.getToggleState() ? colours::ink : (b.isEnabled() ? colours::cream : colours::creamDim));
    g.drawFittedText (b.getButtonText(), b.getLocalBounds().reduced (4, 0), juce::Justification::centred, 1);
}

juce::Font BrownoutLookAndFeel::getTextButtonFont (juce::TextButton&, int h)
{
    return font (juce::jmin (13.0f, (float) h * 0.52f), true);
}

void BrownoutLookAndFeel::drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& box)
{
    const auto r = juce::Rectangle<float> (0.0f, 0.0f, (float) w, (float) h).reduced (0.5f);
    g.setColour (box.findColour (juce::ComboBox::backgroundColourId));
    g.fillRoundedRectangle (r, 5.0f);
    g.setColour (box.findColour (juce::ComboBox::outlineColourId));
    g.drawRoundedRectangle (r, 5.0f, 1.0f);

    juce::Path arrow;
    const float ax = (float) w - 14.0f, ay = (float) h * 0.5f;
    arrow.addTriangle (ax - 4.0f, ay - 2.0f, ax + 4.0f, ay - 2.0f, ax, ay + 3.0f);
    g.setColour (box.findColour (juce::ComboBox::arrowColourId));
    g.fillPath (arrow);
}

juce::Font BrownoutLookAndFeel::getComboBoxFont (juce::ComboBox& box)
{
    return font (juce::jmin (14.0f, (float) box.getHeight() * 0.55f), true);
}

void BrownoutLookAndFeel::positionComboBoxText (juce::ComboBox& box, juce::Label& label)
{
    label.setBounds (8, 1, box.getWidth() - 26, box.getHeight() - 2);
    label.setFont (getComboBoxFont (box));
    label.setJustificationType (juce::Justification::centredLeft);
}

juce::Font BrownoutLookAndFeel::getPopupMenuFont()
{
    return font (14.0f);
}

juce::Font BrownoutLookAndFeel::getLabelFont (juce::Label& l)
{
    return l.getFont();
}

juce::Label* BrownoutLookAndFeel::createSliderTextBox (juce::Slider& s)
{
    auto* l = LookAndFeel_V4::createSliderTextBox (s);
    l->setFont (font (11.5f));
    l->setColour (juce::Label::textColourId, colours::creamDim);
    l->setColour (juce::Label::backgroundColourId, juce::Colours::transparentBlack);
    l->setColour (juce::Label::outlineColourId, juce::Colours::transparentBlack);
    l->setColour (juce::Label::outlineWhenEditingColourId, colours::outline);
    l->setColour (juce::TextEditor::backgroundColourId, colours::chassis);
    return l;
}

juce::Slider::SliderLayout BrownoutLookAndFeel::getSliderLayout (juce::Slider& s)
{
    auto layout = LookAndFeel_V4::getSliderLayout (s);
    if (s.getSliderStyle() == juce::Slider::RotaryHorizontalVerticalDrag && s.getTextBoxPosition() == juce::Slider::TextBoxBelow)
    {
        auto r = s.getLocalBounds();
        layout.textBoxBounds = r.removeFromBottom (16);
        layout.sliderBounds = r;
    }
    return layout;
}
} // namespace brn::ui
