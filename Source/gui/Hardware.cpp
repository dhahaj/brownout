#include "Hardware.h"
#include <vector>

namespace brn::ui::hw
{
namespace
{
    constexpr float pi = juce::MathConstants<float>::pi;
    constexpr float twoPi = juce::MathConstants<float>::twoPi;

    juce::Path disc (juce::Point<float> c, float r)
    {
        juce::Path p;
        p.addEllipse (circle (c, r));
        return p;
    }

    juce::Path roundedLine (juce::Point<float> a, juce::Point<float> b)
    {
        juce::Path p;
        p.startNewSubPath (a);
        p.lineTo (b);
        return p;
    }

    void strokeRounded (juce::Graphics& g, const juce::Path& p, float width, const juce::AffineTransform& t = {})
    {
        g.strokePath (p, juce::PathStrokeType (width, juce::PathStrokeType::curved, juce::PathStrokeType::rounded), t);
    }

    /** Box blur of one direction of a w x h field, with the edges held. */
    void boxBlur (std::vector<float>& data, int w, int h, int radius, bool horizontal)
    {
        if (radius <= 0 || w <= 0 || h <= 0)
            return;

        const int n = horizontal ? w : h, lines = horizontal ? h : w;
        const int step = horizontal ? 1 : w;
        const float norm = 1.0f / (float) (2 * radius + 1);
        std::vector<float> line ((size_t) n);

        for (int l = 0; l < lines; ++l)
        {
            float* p = data.data() + (horizontal ? (size_t) l * (size_t) w : (size_t) l);
            auto at = [p, step, n] (int i) { return p[(size_t) (juce::jlimit (0, n - 1, i) * step)]; };

            float sum = 0.0f;
            for (int i = -radius; i <= radius; ++i)
                sum += at (i);
            for (int i = 0; i < n; ++i)
            {
                line[(size_t) i] = sum * norm;
                sum += at (i + radius + 1) - at (i - radius);
            }
            for (int i = 0; i < n; ++i)
                p[(size_t) (i * step)] = line[(size_t) i];
        }
    }

    void normalise (std::vector<float>& data)
    {
        if (data.empty())
            return;
        double mean = 0.0, sq = 0.0;
        for (auto v : data)
            mean += v;
        mean /= (double) data.size();
        for (auto v : data)
            sq += ((double) v - mean) * ((double) v - mean);
        const auto sd = (float) std::sqrt (sq / (double) data.size());
        const auto m = (float) mean;
        const float k = sd > 1.0e-9f ? 1.0f / sd : 0.0f;
        for (auto& v : data)
            v = (v - m) * k;
    }

    juce::Colour scaled (juce::Colour c, float k) noexcept
    {
        auto ch = [k] (juce::uint8 v) { return (juce::uint8) juce::jlimit (0, 255, juce::roundToInt ((float) v * k)); };
        return juce::Colour (ch (c.getRed()), ch (c.getGreen()), ch (c.getBlue()));
    }
} // namespace

//==============================================================================
void shadow (juce::Graphics& g, const juce::Path& p, juce::Point<float> offset, float blur, float alpha)
{
    if (alpha <= 0.0f || p.isEmpty())
        return;
    juce::Path s (p);
    s.applyTransform (juce::AffineTransform::translation (offset.x, offset.y));
    juce::DropShadow (juce::Colours::black.withAlpha (juce::jlimit (0.0f, 1.0f, alpha)),
                      juce::jmax (1, juce::roundToInt (blur)), {}).drawForPath (g, s);
}

//==============================================================================
void raised (juce::Graphics& g, const juce::Path& shape, const juce::FillType& face, float rim, float light, float dark)
{
    const auto towardLight = juce::AffineTransform::translation (lightX * rim, lightY * rim);
    const auto awayFromLight = juce::AffineTransform::translation (-lightX * rim, -lightY * rim);
    juce::Graphics::ScopedSaveState s (g);
    g.setFillType (face);
    g.fillPath (shape);
    g.reduceClipRegion (shape);
    g.setColour (juce::Colours::black.withAlpha (dark));       // everything darker...
    g.fillPath (shape);
    g.reduceClipRegion (shape, towardLight);                    // ...except where the far rim is
    g.setFillType (face);
    g.fillPath (shape);
    g.setColour (juce::Colours::white.withAlpha (light));       // everything else lighter...
    g.fillPath (shape);
    g.setFillType (face);                                       // ...except the middle: only the near rim stays lit
    g.fillPath (shape, awayFromLight);
}

//==============================================================================
void screw (juce::Graphics& g, juce::Point<float> c, float r, float recessAngle)
{
    shadow (g, disc (c, r), { r * 0.15f, r * 0.25f }, r * 0.45f, 0.65f);

    // Domed pan head
    juce::ColourGradient head (juce::Colour (0xfff7f4ee), c.x - r * 0.45f, c.y - r * 0.55f,
                               juce::Colour (0xff3b3733), c.x + r * 0.9f, c.y + r * 0.95f, true);
    head.addColour (0.45, juce::Colour (0xffb5afa6));
    g.setGradientFill (head);
    g.fillEllipse (circle (c, r));
    g.setColour (juce::Colours::black.withAlpha (0.5f));
    g.drawEllipse (circle (c, r), juce::jmax (0.5f, r * 0.08f));

    // Cross recess: dark grooves whose far walls catch the light
    for (int i = 0; i < 2; ++i)
    {
        const float a = recessAngle + (float) i * pi * 0.5f;
        const auto d = juce::Point<float> (std::cos (a), std::sin (a)) * (r * 0.58f);
        auto groove = roundedLine (c - d, c + d);
        g.setColour (juce::Colour (0xff23201d));
        g.strokePath (groove, juce::PathStrokeType (r * 0.28f, juce::PathStrokeType::mitered, juce::PathStrokeType::butt));
        g.setColour (juce::Colours::white.withAlpha (0.28f));
        g.strokePath (groove, juce::PathStrokeType (r * 0.07f), juce::AffineTransform::translation (r * 0.07f, r * 0.09f));
    }

    g.setColour (juce::Colours::white.withAlpha (0.7f));
    g.fillEllipse (c.x - r * 0.62f, c.y - r * 0.66f, r * 0.42f, r * 0.26f);
}

//==============================================================================
void hexNut (juce::Graphics& g, juce::Point<float> c, float r, float rotation)
{
    juce::Path outline;
    outline.addPolygon (c, 6, r, rotation);
    shadow (g, outline, { r * 0.12f, r * 0.2f }, r * 0.3f, 0.6f);

    // Six chamfer facets, each shaded by which way it faces
    const float ri = r * 0.78f;
    for (int i = 0; i < 6; ++i)
    {
        const float a0 = rotation + (float) i * twoPi / 6.0f, a1 = a0 + twoPi / 6.0f;
        const float am = 0.5f * (a0 + a1);
        juce::Path facet;
        facet.startNewSubPath (polar (c, a0, r));
        facet.lineTo (polar (c, a1, r));
        facet.lineTo (polar (c, a1, ri));
        facet.lineTo (polar (c, a0, ri));
        facet.closeSubPath();
        const float f = facing (std::sin (am), -std::cos (am));
        g.setColour (juce::Colour (0xff34312d).interpolatedWith (juce::Colour (0xfff7f5f1), std::pow (f, 1.5f)));
        g.fillPath (facet);
    }

    // Flat top face
    juce::Path top;
    top.addPolygon (c, 6, ri, rotation);
    juce::ColourGradient tg (juce::Colour (0xffe4e0d9), c.x - ri, c.y - ri, juce::Colour (0xff77726b), c.x + ri, c.y + ri, false);
    g.setGradientFill (tg);
    g.fillPath (top);
    g.setColour (juce::Colours::black.withAlpha (0.35f));
    g.strokePath (outline, juce::PathStrokeType (0.6f));
}

//==============================================================================
void batToggle (juce::Graphics& g, juce::Point<float> c, float s, bool up, bool hover)
{
    // Washer, nut and threaded bushing
    const float rn = s * 0.25f;
    shadow (g, disc (c, rn * 1.2f), { rn * 0.08f, rn * 0.14f }, rn * 0.2f, 0.5f);
    {
        juce::ColourGradient wg (juce::Colour (0xffd3cec6), c.x - rn, c.y - rn, juce::Colour (0xff45413c), c.x + rn, c.y + rn, false);
        g.setGradientFill (wg);
        g.fillEllipse (circle (c, rn * 1.2f));
        g.setColour (juce::Colours::black.withAlpha (0.4f));
        g.drawEllipse (circle (c, rn * 1.2f), 0.6f);
    }
    hexNut (g, c, rn, 0.13f);

    const float rb = rn * 0.5f;
    {
        juce::ColourGradient bg (juce::Colour (0xfff4f1eb), c.x - rb, c.y - rb, juce::Colour (0xff524d47), c.x + rb, c.y + rb, false);
        g.setGradientFill (bg);
        g.fillEllipse (circle (c, rb));
        g.setColour (juce::Colours::black.withAlpha (0.35f));
        g.drawEllipse (circle (c, rb), 0.6f);
        g.drawEllipse (circle (c, rb * 0.82f), 0.5f);
        juce::ColourGradient hole (juce::Colour (0xff050505), c.x, c.y, juce::Colour (0xff2b2826), c.x + rb * 0.62f, c.y, true);
        g.setGradientFill (hole);
        g.fillEllipse (circle (c, rb * 0.62f));
    }

    // The lever: a chrome shaft that flares into the bat
    const float dir = up ? -1.0f : 1.0f;
    const float L = s * 0.44f, wb = s * 0.085f, wn = s * 0.068f, wt = s * 0.15f, lb = s * 0.18f;
    const float y1 = c.y + dir * (L - lb), y2 = c.y + dir * (L - lb * 0.38f), y3 = c.y + dir * L;

    juce::Path shaft;
    shaft.startNewSubPath (c.x - wb * 0.5f, c.y);
    shaft.lineTo (c.x - wn * 0.5f, y1 + dir);
    shaft.lineTo (c.x + wn * 0.5f, y1 + dir);
    shaft.lineTo (c.x + wb * 0.5f, c.y);
    shaft.closeSubPath();

    juce::Path bat;
    bat.startNewSubPath (c.x - wn * 0.5f, y1);
    bat.quadraticTo (c.x - wt * 0.5f, y1 + dir * lb * 0.2f, c.x - wt * 0.5f, y2);
    bat.quadraticTo (c.x - wt * 0.5f, y3, c.x, y3);
    bat.quadraticTo (c.x + wt * 0.5f, y3, c.x + wt * 0.5f, y2);
    bat.quadraticTo (c.x + wt * 0.5f, y1 + dir * lb * 0.2f, c.x + wn * 0.5f, y1);
    bat.closeSubPath();

    juce::Path lever (shaft);
    lever.addPath (bat);

    // The lever stands off the panel, so its shadow drifts further down and right towards the tip.
    {
        const float H = L * 0.5f, kx = 0.6f * H / L, ky = 0.8f * H / L;
        const float u = up ? 1.0f : -1.0f;
        const juce::AffineTransform cast (1.0f, -kx * u, kx * u * c.y + 0.6f,
                                          0.0f, 1.0f - ky * u, ky * u * c.y + 0.9f);
        juce::Path castShadow (lever);
        castShadow.applyTransform (cast);
        shadow (g, castShadow, {}, s * 0.035f, 0.6f);
    }

    auto chrome = [&c] (float halfWidth)
    {
        juce::ColourGradient cg (juce::Colour (0xff34312e), c.x - halfWidth, 0.0f, juce::Colour (0xff292624), c.x + halfWidth, 0.0f, false);
        cg.addColour (0.16, juce::Colour (0xff8d877f));
        cg.addColour (0.33, juce::Colour (0xfffdfcf9));
        cg.addColour (0.5, juce::Colour (0xffc9c4bc));
        cg.addColour (0.78, juce::Colour (0xff5f5a54));
        return cg;
    };
    g.setGradientFill (chrome (wb * 0.5f));
    g.fillPath (shaft);
    g.setGradientFill (chrome (wt * 0.5f));
    g.fillPath (bat);

    // The rounded end of the bat faces us a little, and catches a glint.
    const auto tip = juce::Point<float> (c.x - wt * 0.14f, y2 + dir * lb * 0.08f);
    juce::ColourGradient glint (juce::Colours::white.withAlpha (hover ? 0.95f : 0.75f), tip.x, tip.y,
                                juce::Colours::white.withAlpha (0.0f), tip.x + wt * 0.42f, tip.y, true);
    g.setGradientFill (glint);
    g.fillEllipse (circle (tip, wt * 0.42f));
}

//==============================================================================
void jewel (juce::Graphics& g, juce::Point<float> c, float r, juce::Colour col, float lit, bool pressed)
{
    lit = juce::jlimit (0.0f, 1.0f, lit);
    const float rb = r * 1.42f;

    if (lit > 0.01f)   // light spilling onto the panel
    {
        juce::ColourGradient spill (col.withAlpha (0.4f * lit), c.x, c.y, col.withAlpha (0.0f), c.x + rb * 1.75f, c.y, true);
        g.setGradientFill (spill);
        g.fillEllipse (circle (c, rb * 1.75f));
    }

    shadow (g, disc (c, rb), { rb * 0.1f, rb * 0.17f }, rb * 0.25f, 0.65f);

    // Chrome bezel: a cone, bright on the top left; its inner slope faces the other way.
    {
        juce::ColourGradient outer (juce::Colour (0xfff9f7f3), c.x - rb * 0.7f, c.y - rb * 0.75f,
                                    juce::Colour (0xff2f2c29), c.x + rb * 0.7f, c.y + rb * 0.8f, false);
        outer.addColour (0.45, juce::Colour (0xffa9a39a));
        g.setGradientFill (outer);
        g.fillEllipse (circle (c, rb));
        juce::ColourGradient inner (juce::Colour (0xff3a3632), c.x - r, c.y - r, juce::Colour (0xffeeeae4), c.x + r, c.y + r, false);
        g.setGradientFill (inner);
        g.fillEllipse (circle (c, r * 1.17f));
        g.setColour (juce::Colours::black.withAlpha (0.55f));
        g.drawEllipse (circle (c, rb - 0.4f), 0.8f);
    }

    // The lens
    const float rl = pressed ? r * 0.96f : r;
    g.setColour (juce::Colour (0xff060505));
    g.fillEllipse (circle (c, rl * 1.04f));

    const auto unlitDeep = col.darker (3.4f), unlitHi = col.darker (1.2f);
    const auto litDeep = col.darker (0.7f), litHi = col.brighter (0.12f);
    auto shade = [&] (float level)
    {
        level = juce::jlimit (0.0f, 1.0f, level);
        const auto off = unlitDeep.interpolatedWith (unlitHi, level * 0.85f);
        const auto on = litDeep.interpolatedWith (litHi, level);
        return off.interpolatedWith (on, lit);
    };

    // Star cut: an octagonal table, eight star facets and eight girdle facets round the rim.
    constexpr int n = 8;
    const float rt = rl * 0.44f, step = twoPi / (float) n;
    juce::Point<float> T[n], G[n];
    for (int i = 0; i < n; ++i)
    {
        T[i] = polar (c, (float) i * step, rt);
        G[i] = polar (c, ((float) i + 0.5f) * step, rl);
    }
    auto fillFacet = [&] (const juce::Path& p, juce::Point<float> centroid, float bias)
    {
        const auto d = centroid - c;
        g.setColour (shade (0.2f + 0.65f * facing (d.x, d.y) + bias));
        g.fillPath (p);
    };
    juce::Path edges;
    for (int i = 0; i < n; ++i)
    {
        const int j = (i + 1) % n;
        juce::Path star;
        star.addTriangle (T[i], T[j], G[i]);
        fillFacet (star, (T[i] + T[j] + G[i]) / 3.0f, 0.12f);

        const float a0 = ((float) i + 0.5f) * step;
        juce::Path girdle;
        girdle.startNewSubPath (T[j]);
        girdle.lineTo (G[i]);
        girdle.addCentredArc (c.x, c.y, rl, rl, 0.0f, a0, a0 + step, false);
        girdle.closeSubPath();
        fillFacet (girdle, (T[j] * 2.0f + G[i] + G[j]) / 4.0f, -0.06f);

        edges.startNewSubPath (T[i]);
        edges.lineTo (G[i]);
        edges.lineTo (T[j]);
    }
    juce::Path table;
    table.addPolygon (c, n, rt, 0.0f);
    g.setColour (shade (0.62f));
    g.fillPath (table);
    edges.addPath (table);

    if (lit > 0.01f)   // the bulb behind the lens
    {
        juce::ColourGradient bulb (col.interpolatedWith (juce::Colours::white, 0.7f).withAlpha (0.9f * lit), c.x, c.y,
                                   col.withAlpha (0.0f), c.x + rl * 0.62f, c.y, true);
        bulb.addColour (0.35, col.brighter (0.3f).withAlpha (0.55f * lit));
        g.setGradientFill (bulb);
        g.fillEllipse (circle (c, rl));
    }

    g.setColour (juce::Colours::white.withAlpha (0.1f + 0.22f * lit));
    g.strokePath (edges, juce::PathStrokeType (0.6f));
    g.setColour (juce::Colours::black.withAlpha (0.6f));
    g.drawEllipse (circle (c, rl), 0.8f);

    // Reflections of the room on the glass
    g.setColour (juce::Colours::white.withAlpha (0.5f));
    g.fillEllipse (c.x - rl * 0.64f, c.y - rl * 0.7f, rl * 0.5f, rl * 0.3f);
    g.setColour (juce::Colours::white.withAlpha (0.9f));
    g.fillEllipse (circle (polar (c, -0.8f, rl * 0.5f), juce::jmax (0.6f, rl * 0.07f)));
}

//==============================================================================
void ampKnob (juce::Graphics& g, juce::Point<float> c, float R, float angle, bool enabled, bool hover)
{
    const float rc = R * 0.6f;
    shadow (g, disc (c, R), { R * 0.07f, R * 0.16f }, R * 0.22f, 0.75f);
    shadow (g, disc (c, R), { 0.0f, R * 0.03f }, R * 0.05f, 0.55f);

    // Knurled skirt: the ridges turn with the knob, the light stays where it is.
    g.setColour (juce::Colour (0xff100f0e));
    g.fillEllipse (circle (c, R));
    constexpr int ridges = 44;
    for (int i = 0; i < ridges; ++i)
    {
        const float a = angle + (float) i * twoPi / (float) ridges;
        const float f = facing (std::sin (a), -std::cos (a));
        juce::Path ridge;
        ridge.addPieSegment (circle (c, R * 0.995f), a - 0.024f, a + 0.024f, 0.8f);
        g.setColour (juce::Colour (0xffc2bbb1).withAlpha (0.04f + 0.55f * f * f * f));
        g.fillPath (ridge);
    }

    // Rounded shoulder, then the flat top of the skirt
    {
        juce::ColourGradient shoulder (juce::Colour (0xff6e6861), c.x - R * 0.55f, c.y - R * 0.62f,
                                       juce::Colour (0xff070606), c.x + R * 0.5f, c.y + R * 0.6f, false);
        g.setGradientFill (shoulder);
        g.fillEllipse (circle (c, R * 0.82f));
        juce::ColourGradient top (juce::Colour (0xff2e2b28), c.x - R * 0.5f, c.y - R * 0.5f,
                                  juce::Colour (0xff0d0c0b), c.x + R * 0.5f, c.y + R * 0.5f, false);
        g.setGradientFill (top);
        g.fillEllipse (circle (c, R * 0.75f));
    }

    // Cream pointer line on the skirt
    g.setColour (enabled ? juce::Colour (0xfff3ead6) : juce::Colour (0xff8a8172));
    strokeRounded (g, roundedLine (polar (c, angle, rc * 1.1f), polar (c, angle, R * 0.77f)), juce::jmax (1.8f, R * 0.075f));

    // Spun brass cap, standing a little proud of the skirt
    shadow (g, disc (c, rc), { rc * 0.05f, rc * 0.1f }, rc * 0.12f, 0.6f);
    const auto dark = juce::Colour (0xff6c5226), light = juce::Colour (0xfffff2cf);
    const float lightAngle = std::atan2 (lightX, -lightY);
    constexpr int wedges = 72;
    for (int i = 0; i < wedges; ++i)
    {
        const float a0 = (float) i * twoPi / (float) wedges, a1 = a0 + twoPi / (float) wedges;
        const float t = std::pow (std::abs (std::cos (0.5f * (a0 + a1) - lightAngle)), 2.2f);
        juce::Path w;
        w.addPieSegment (circle (c, rc), a0 - 0.005f, a1 + 0.005f, 0.0f);
        g.setColour (dark.interpolatedWith (light, 0.16f + 0.84f * t).withMultipliedBrightness (hover ? 1.06f : 1.0f));
        g.fillPath (w);
    }
    for (int i = 1; i < 9; ++i)   // lathe rings
    {
        g.setColour (i % 2 == 0 ? juce::Colours::white.withAlpha (0.07f) : juce::Colours::black.withAlpha (0.08f));
        g.drawEllipse (circle (c, rc * (float) i / 9.0f), 0.7f);
    }
    juce::ColourGradient rim (juce::Colour (0xfffff6dc), c.x - rc, c.y - rc, juce::Colour (0xff3d2e14), c.x + rc, c.y + rc, false);
    g.setGradientFill (rim);
    g.drawEllipse (circle (c, rc - 0.6f), 1.3f);

    // Line engraved across the cap
    {
        const auto line = roundedLine (polar (c, angle, rc * 0.18f), polar (c, angle, rc * 0.9f));
        const float lw = juce::jmax (1.3f, rc * 0.09f);
        g.setColour (juce::Colours::white.withAlpha (0.35f));
        strokeRounded (g, line, lw, juce::AffineTransform::translation (0.5f, 0.6f));
        g.setColour (juce::Colour (0xff1a140b));
        strokeRounded (g, line, lw);
    }

    if (! enabled)
    {
        g.setColour (juce::Colours::black.withAlpha (0.35f));
        g.fillEllipse (circle (c, R));
    }
}

//==============================================================================
void pointerKnob (juce::Graphics& g, juce::Point<float> c, float r, float angle, bool hover)
{
    // A round skirt, and on it the pointer: round at the back, tapering to a beak (drawn pointing up, then turned).
    const auto skirt = disc (c, r * 1.12f);
    shadow (g, skirt, { r * 0.16f, r * 0.26f }, r * 0.3f, 0.75f);

    juce::Path body;
    body.startNewSubPath (-r * 0.92f, 0.0f);
    body.addCentredArc (0.0f, 0.0f, r * 0.92f, r * 0.92f, 0.0f, pi * 1.5f, pi * 0.5f, false);
    body.cubicTo (r * 0.92f, -0.6f * r, 0.36f * r, -1.35f * r, 0.2f * r, -1.86f * r);
    body.quadraticTo (0.0f, -2.12f * r, -0.2f * r, -1.86f * r);
    body.cubicTo (-0.36f * r, -1.35f * r, -r * 0.92f, -0.6f * r, -r * 0.92f, 0.0f);
    body.closeSubPath();
    body.applyTransform (juce::AffineTransform::rotation (angle).translated (c));
    shadow (g, body, { r * 0.14f, r * 0.22f }, r * 0.22f, 0.6f);

    // Glossy black phenolic: dark, with sharp reflections on its rims.
    raised (g, skirt, juce::ColourGradient (juce::Colour (0xff34312e), c.x - r, c.y - r, juce::Colour (0xff080707), c.x + r, c.y + r, false),
            juce::jmax (0.7f, r * 0.09f), 0.45f, 0.6f);
    const auto b = body.getBounds();
    raised (g, body, juce::ColourGradient (juce::Colour (0xff3d3a37), b.getX(), b.getY(), juce::Colour (0xff0b0a0a), b.getRight(), b.getBottom(), false),
            juce::jmax (0.8f, r * 0.11f), hover ? 0.6f : 0.42f, 0.55f);

    // The flat top of the pointer catches a soft sheen
    {
        juce::Graphics::ScopedSaveState s (g);
        g.reduceClipRegion (body);
        juce::ColourGradient sheen (juce::Colours::white.withAlpha (hover ? 0.2f : 0.13f), c.x - r * 0.6f, c.y - r * 0.7f,
                                    juce::Colours::white.withAlpha (0.0f), c.x + r * 0.5f, c.y + r * 0.4f, false);
        g.setGradientFill (sheen);
        g.fillPath (body, juce::AffineTransform::scale (0.78f, 0.78f, c.x, c.y));
    }

    // Cream line inlaid along the pointer
    g.setColour (juce::Colour (0xfff1e6cc));
    strokeRounded (g, roundedLine (polar (c, angle, r * 0.2f), polar (c, angle, r * 1.72f)), juce::jmax (1.4f, r * 0.13f));

    // A point of light on the round back
    juce::ColourGradient glint (juce::Colours::white.withAlpha (0.45f), c.x - r * 0.42f, c.y - r * 0.5f,
                                juce::Colours::white.withAlpha (0.0f), c.x - r * 0.42f + r * 0.38f, c.y - r * 0.5f, true);
    g.setGradientFill (glint);
    g.fillEllipse (circle ({ c.x - r * 0.42f, c.y - r * 0.5f }, r * 0.38f));
}

//==============================================================================
void led (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour col, float lit)
{
    lit = juce::jlimit (0.0f, 1.0f, lit);
    if (lit > 0.01f)
    {
        g.setColour (col.withAlpha (0.25f * lit));
        g.fillRoundedRectangle (r.expanded (1.8f, 1.2f), 2.5f);
    }
    const auto off = col.darker (2.8f);
    juce::ColourGradient lens (off.interpolatedWith (col.interpolatedWith (juce::Colours::white, 0.45f), lit), r.getX(), r.getY(),
                               off.darker (0.3f).interpolatedWith (col, lit), r.getX(), r.getBottom(), false);
    g.setGradientFill (lens);
    g.fillRoundedRectangle (r, 1.2f);
    g.setColour (juce::Colours::white.withAlpha (0.16f + 0.25f * lit));
    g.fillRect (r.getX() + 1.0f, r.getY() + 0.6f, juce::jmax (0.0f, r.getWidth() - 2.0f), 0.8f);
}

//==============================================================================
void buttonCap (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour lamp, bool on, bool down, bool hover)
{
    juce::Path frame;
    frame.addRoundedRectangle (r, 4.0f);
    shadow (g, frame, { 1.0f, 2.0f }, 3.0f, 0.65f);

    juce::ColourGradient bezel (juce::Colour (0xff5a5550), r.getX(), r.getY(), juce::Colour (0xff0b0a09), r.getX(), r.getBottom(), false);
    g.setGradientFill (bezel);
    g.fillPath (frame);

    const auto well = r.reduced (2.5f);
    g.setColour (juce::Colour (0xff040404));
    g.fillRoundedRectangle (well, 3.0f);

    const auto cap = well.reduced (1.5f).translated (0.0f, down ? 1.0f : 0.0f);
    if (on)
    {
        g.setColour (lamp.withAlpha (0.4f));   // light escaping round the cap
        g.fillRoundedRectangle (well, 3.0f);
        juce::ColourGradient glow (lamp.interpolatedWith (juce::Colours::white, 0.5f), cap.getX(), cap.getY(),
                                   lamp.darker (0.25f), cap.getX(), cap.getBottom(), false);
        g.setGradientFill (glow);
    }
    else
    {
        juce::ColourGradient dark (juce::Colour (0xff4a4541).withMultipliedBrightness (hover ? 1.25f : 1.0f), cap.getX(), cap.getY(),
                                   juce::Colour (0xff1c1a18), cap.getX(), cap.getBottom(), false);
        g.setGradientFill (dark);
    }
    g.fillRoundedRectangle (cap, 2.5f);
    g.setColour (juce::Colours::white.withAlpha (on ? 0.5f : 0.2f));
    g.fillRect (cap.getX() + 2.0f, cap.getY() + 0.7f, juce::jmax (0.0f, cap.getWidth() - 4.0f), 0.9f);
}

//==============================================================================
void piping (juce::Graphics& g, juce::Rectangle<float> r, float corner)
{
    juce::Path p;
    p.addRoundedRectangle (r, corner);

    juce::Path cord;
    juce::PathStrokeType (3.4f).createStrokedPath (cord, p);
    shadow (g, cord, { 0.6f, 1.2f }, 1.5f, 0.75f);

    g.setColour (juce::Colour (0xff6e5222));
    g.fillPath (cord);
    g.setColour (juce::Colour (0xffc9a35e));
    g.strokePath (p, juce::PathStrokeType (2.3f));
    g.setColour (juce::Colour (0xfff6e2b0).withAlpha (0.75f));
    g.strokePath (p, juce::PathStrokeType (0.8f), juce::AffineTransform::translation (-0.3f, -0.4f));

    // The twist of the cord
    juce::Path twist;
    const float dashes[] = { 1.0f, 1.8f };
    juce::PathStrokeType (2.8f).createDashedStroke (twist, p, dashes, 2);
    g.setColour (juce::Colour (0xff3e2c10).withAlpha (0.35f));
    g.fillPath (twist);
}

//==============================================================================
juce::Image tolex (int w, int h, juce::Colour base, int grain, juce::int64 seed)
{
    w = juce::jmax (4, w);
    h = juce::jmax (4, h);
    const auto count = (size_t) w * (size_t) h;
    std::vector<float> height (count), mottle (count);
    juce::Random rng (seed);
    for (auto& v : height)
        v = rng.nextFloat();
    for (auto& v : mottle)
        v = rng.nextFloat();

    // Pebbles: blurred noise. Mottle: the same, much larger.
    for (int pass = 0; pass < 2; ++pass)
    {
        boxBlur (height, w, h, grain, true);
        boxBlur (height, w, h, grain, false);
        boxBlur (mottle, w, h, grain * 12, true);
        boxBlur (mottle, w, h, grain * 12, false);
    }
    normalise (height);
    normalise (mottle);

    // Light the height field from the top left, like an emboss.
    // Written pixel by pixel in memory, then handed over as a native image so it draws fast.
    juce::Image img (juce::Image::RGB, w, h, false, juce::SoftwareImageType());
    juce::Image::BitmapData px (img, juce::Image::BitmapData::writeOnly);
    const int d = juce::jmax (1, grain);
    auto H = [&] (int x, int y) { return height[(size_t) juce::jlimit (0, h - 1, y) * (size_t) w + (size_t) juce::jlimit (0, w - 1, x)]; };
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x)
        {
            const float hx = H (x + d, y) - H (x - d, y), hy = H (x, y + d) - H (x, y - d);
            const float lambert = -(hx * lightX + hy * lightY) * 0.11f;
            const float k = 1.0f + juce::jlimit (-0.3f, 0.35f, lambert) + 0.035f * mottle[(size_t) y * (size_t) w + (size_t) x]
                            + 0.03f * (rng.nextFloat() - 0.5f);
            px.setPixelColour (x, y, scaled (base, k));
        }
    return juce::NativeImageType().convert (img);
}

juce::Image brushed (int w, int h, juce::Colour base, juce::int64 seed)
{
    w = juce::jmax (4, w);
    h = juce::jmax (4, h);
    const auto count = (size_t) w * (size_t) h;
    std::vector<float> grain (count);
    juce::Random rng (seed);
    for (auto& v : grain)
        v = rng.nextFloat();

    const int streak = juce::jmax (2, w / 90);
    boxBlur (grain, w, h, streak, true);
    boxBlur (grain, w, h, streak, true);
    normalise (grain);

    // Written pixel by pixel in memory, then handed over as a native image so it draws fast.
    juce::Image img (juce::Image::RGB, w, h, false, juce::SoftwareImageType());
    juce::Image::BitmapData px (img, juce::Image::BitmapData::writeOnly);
    float rowDrift = 0.0f;
    for (int y = 0; y < h; ++y)
    {
        rowDrift = 0.85f * rowDrift + 0.15f * (rng.nextFloat() - 0.5f);
        for (int x = 0; x < w; ++x)
        {
            const float k = 1.0f + 0.04f * grain[(size_t) y * (size_t) w + (size_t) x] + 0.08f * rowDrift
                            + 0.02f * (rng.nextFloat() - 0.5f);
            px.setPixelColour (x, y, scaled (base, k));
        }
    }
    return juce::NativeImageType().convert (img);
}

juce::Image perforated (int w, int h, float pitch, float hole, juce::Colour base)
{
    juce::Image img (juce::Image::RGB, juce::jmax (4, w), juce::jmax (4, h), false);
    juce::Graphics g (img);
    g.fillAll (base);
    int row = 0;
    for (float y = pitch * 0.6f; y < (float) h + pitch; y += pitch * 0.866f, ++row)
        for (float x = (row % 2 == 0 ? pitch * 0.5f : pitch); x < (float) w + pitch; x += pitch)
        {
            // Each hole: a dark well whose lower lip catches the light.
            g.setColour (base.brighter (0.6f));
            g.fillEllipse (circle ({ x + hole * 0.18f, y + hole * 0.24f }, hole));
            g.setColour (juce::Colour (0xff020202));
            g.fillEllipse (circle ({ x, y }, hole));
        }
    return img;
}
} // namespace brn::ui::hw
