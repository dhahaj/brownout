#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

/** Panel hardware drawn in code: screws, nuts, toggle switches, jewel lamps, knobs, push buttons and
    the vinyl and brushed metal they sit on.

    Everything is lit by one light, up and to the left, so raised parts are bright on their top-left
    edges and cast soft shadows down and to the right, and recesses do the opposite. */
namespace brn::ui::hw
{
/** Direction towards the light, on the panel (a unit vector; y points down). */
inline constexpr float lightX = -0.6f, lightY = -0.8f;

/** How squarely a surface whose outward direction is (nx, ny) faces the light: 0 (away) to 1 (towards). */
inline float facing (float nx, float ny) noexcept
{
    const float len = std::sqrt (nx * nx + ny * ny);
    return len > 1.0e-6f ? 0.5f + 0.5f * (nx * lightX + ny * lightY) / len : 0.5f;
}

/** The point at 'radius' from 'centre', at 'angle' radians clockwise from 12 o'clock. */
inline juce::Point<float> polar (juce::Point<float> centre, float angle, float radius) noexcept
{
    return centre + juce::Point<float> (std::sin (angle), -std::cos (angle)) * radius;
}

inline juce::Rectangle<float> circle (juce::Point<float> centre, float radius) noexcept
{
    return { centre.x - radius, centre.y - radius, 2.0f * radius, 2.0f * radius };
}

/** A blurred shadow of a shape, offset away from the light. */
void shadow (juce::Graphics&, const juce::Path&, juce::Point<float> offset, float blur, float alpha);

/** Fills a raised shape with 'face', then lights its rims: brighter on the edges that face the light, darker on
    the ones that face away. Built from offset copies of the shape, so overlapping outlines (stroked lettering)
    leave no seams. 'rim' is the width of the edges. */
void raised (juce::Graphics&, const juce::Path& shape, const juce::FillType& face, float rim, float light, float dark);

/** A pan-head cross-recess screw. */
void screw (juce::Graphics&, juce::Point<float> centre, float radius, float recessAngle);

/** A hex nut seen face on, with chamfered edges. 'radius' is to the corners. */
void hexNut (juce::Graphics&, juce::Point<float> centre, float radius, float rotation);

/** A chrome bat-handle toggle switch on its nut and bushing. 'size' is the height the lever sweeps. */
void batToggle (juce::Graphics&, juce::Point<float> pivot, float size, bool up, bool hover);

/** A faceted glass jewel lamp in a chrome bezel. 'lit' runs from 0 (off) to 1 (on). */
void jewel (juce::Graphics&, juce::Point<float> centre, float lensRadius, juce::Colour, float lit, bool pressed = false);

/** An amp knob: knurled black skirt, spun brass cap and a cream pointer. 'radius' is the skirt's. */
void ampKnob (juce::Graphics&, juce::Point<float> centre, float radius, float angle, bool enabled, bool hover);

/** A black pointer knob for rotary switches ("chicken head"). */
void pointerKnob (juce::Graphics&, juce::Point<float> centre, float hubRadius, float angle, bool hover);

/** One rectangular LED. */
void led (juce::Graphics&, juce::Rectangle<float>, juce::Colour, float lit);

/** A push button in a black bezel. Latching buttons light their cap in 'lamp' when on. */
void buttonCap (juce::Graphics&, juce::Rectangle<float>, juce::Colour lamp, bool on, bool down, bool hover);

/** Gold piping cord around a panel edge. */
void piping (juce::Graphics&, juce::Rectangle<float>, float corner);

/** Pebbled vinyl covering. 'grain' sets the pebble size in pixels. */
juce::Image tolex (int width, int height, juce::Colour base, int grain, juce::int64 seed);

/** Brushed metal, grain running left to right. */
juce::Image brushed (int width, int height, juce::Colour base, juce::int64 seed);

/** Punched steel sheet with a staggered grid of holes. */
juce::Image perforated (int width, int height, float pitch, float holeRadius, juce::Colour base);
} // namespace brn::ui::hw
