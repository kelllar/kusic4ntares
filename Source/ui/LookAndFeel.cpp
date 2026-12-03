#include "ui/LookAndFeel.h"

namespace k4ui
{

LookAndFeel::LookAndFeel()
{
    setColour (juce::ResizableWindow::backgroundColourId, colour::background);
    setColour (juce::ComboBox::backgroundColourId, colour::panelLight);
    setColour (juce::ComboBox::textColourId, colour::text);
    setColour (juce::ComboBox::outlineColourId, colour::stroke);
    setColour (juce::ComboBox::arrowColourId, colour::textDim);
    setColour (juce::ComboBox::focusedOutlineColourId, colour::cyan.withAlpha (0.6f));

    setColour (juce::PopupMenu::backgroundColourId, colour::panelLight);
    setColour (juce::PopupMenu::textColourId, colour::text);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, colour::cyan.withAlpha (0.22f));
    setColour (juce::PopupMenu::highlightedTextColourId, colour::text);

    setColour (juce::TextButton::buttonColourId, colour::panelLight);
    setColour (juce::TextButton::textColourOnId, colour::text);
    setColour (juce::TextButton::textColourOffId, colour::text);

    setColour (juce::Slider::textBoxTextColourId, colour::text);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);

    setColour (juce::Label::textColourId, colour::text);

    setColour (juce::ToggleButton::textColourId, colour::text);
    setColour (juce::ToggleButton::tickColourId, colour::cyan);

    setColour (juce::TooltipWindow::backgroundColourId, colour::panelLight);
    setColour (juce::TooltipWindow::textColourId, colour::text);
}

static juce::Colour sliderAccent (const juce::Slider& slider)
{
    const auto v = slider.getProperties()["k4_accent"];
    return v.isVoid() ? colour::primary : juce::Colour ((juce::uint32) (int) v);
}

static void drawMetaKnob (juce::Graphics& g, juce::Rectangle<float> area,
                           float pos, float startAngle, float endAngle,
                           juce::Slider& slider)
{
    const auto accent = sliderAccent (slider);
    const float size = juce::jmin (area.getWidth(), area.getHeight());
    if (size <= 20.0f) return;

    const auto posProp = slider.getProperties()["k4_metaPos"];
    const float arcPos = posProp.isVoid() ? pos : (float) (double) posProp;

    auto square = area.withSizeKeepingCentre (size, size);
    const auto c = square.getCentre();
    const float R = size * 0.5f;
    const float faceR = R * 0.625f;
    const bool noArc = (bool) slider.getProperties()["k4_metaNoArc"];

    auto polar = [&] (float r, float a)
    {
        return juce::Point<float> (c.x + std::sin (a) * r,
                                   c.y - std::cos (a) * r);
    };

    // ---- contact shadow + dark outer disc -------------------------------
    g.setColour (juce::Colours::black.withAlpha (0.55f));
    g.fillEllipse (square.translated (0.0f, size * 0.022f).reduced (1.0f));

    juce::ColourGradient disc (juce::Colour (0xff3a3a3e), c.x, c.y - R,
                               juce::Colour (0xff0f0f11), c.x, c.y + R, false);
    g.setGradientFill (disc);
    g.fillEllipse (square);

    g.setColour (juce::Colours::white.withAlpha (0.055f));
    g.drawEllipse (square.reduced (1.0f), 1.0f);

    // ---- tick ring ------------------------------------------------------
    const int ticks = size >= 140.0f ? 72 : 48;
    const float tickOuter = R * 0.965f;
    const float tickInner = R * 0.905f;
    for (int i = 0; i < ticks; ++i)
    {
        const float a = juce::MathConstants<float>::twoPi * (float) i / (float) ticks;
        const bool major = (i % 6) == 0;
        g.setColour (juce::Colour (0xffb8b4c0).withAlpha (major ? 0.34f : 0.20f));
        const auto p1 = polar (tickOuter, a);
        const auto p2 = polar (tickInner, a);
        g.drawLine (p1.x, p1.y, p2.x, p2.y, major ? 1.3f : 0.8f);
    }

    // ---- segmented value arc -------------------------------------------
    if (! noArc)
    {
        const float arcR = R * 0.805f;
        const float thick = juce::jmax (2.0f, R * 0.052f);
        const int segments = 60;
        const float span = endAngle - startAngle;
        const float step = span / (float) segments;
        const float gap = step * 0.42f;

        // dark bed
        for (int i = 0; i < segments; ++i)
        {
            const float a0 = startAngle + step * (float) i + gap * 0.5f;
            const float a1 = a0 + step - gap;
            juce::Path seg;
            seg.addCentredArc (c.x, c.y, arcR, arcR, 0.0f, a0, a1, true);
            g.setColour (juce::Colour (0xff161619));
            g.strokePath (seg, juce::PathStrokeType (thick, juce::PathStrokeType::curved,
                                                     juce::PathStrokeType::butt));
        }

        const int lit = juce::jlimit (0, segments, juce::roundToInt (arcPos * (float) segments));
        for (int i = 0; i < lit; ++i)
        {
            const float a0 = startAngle + step * (float) i + gap * 0.5f;
            const float a1 = a0 + step - gap;
            juce::Path seg;
            seg.addCentredArc (c.x, c.y, arcR, arcR, 0.0f, a0, a1, true);

            g.setColour (accent);
            g.strokePath (seg, juce::PathStrokeType (thick, juce::PathStrokeType::curved,
                                                     juce::PathStrokeType::butt));
        }

        // small end marker
        if (lit > 0)
        {
            const float a = startAngle + span * juce::jlimit (0.0f, 1.0f, arcPos);
            const auto p = polar (arcR, a);
            g.setColour (juce::Colours::white.withAlpha (0.85f));
            g.fillEllipse (juce::Rectangle<float> (thick * 0.55f, thick * 0.55f).withCentre (p));
        }
    }
    else
    {
        // Sustain: a small vertical capsule mark above the value.
        auto icon = juce::Rectangle<float> (faceR * 0.13f, faceR * 0.34f)
                        .withCentre ({ c.x, c.y - faceR * 0.52f });
        g.setColour (juce::Colour (0xffd9d4e2).withAlpha (0.85f));
        g.fillRoundedRectangle (icon, icon.getWidth() * 0.5f);
    }

    // ---- thin live gauge inside the ring --------------------------------
    {
        const auto gaugeProp = slider.getProperties()["k4_metaGauge"];
        if (! gaugeProp.isVoid())
        {
            const float gaugeVal = juce::jlimit (0.0f, 1.0f, (float) (double) gaugeProp);
            const float gaugeR = R * 0.705f;
            const float a0 = -0.62f;
            juce::Path gauge;
            gauge.addCentredArc (c.x, c.y, gaugeR, gaugeR, 0.0f,
                                 a0, a0 + 1.24f * gaugeVal, true);
            g.setColour (juce::Colours::white.withAlpha (0.30f));
            g.strokePath (gauge, juce::PathStrokeType (juce::jmax (1.2f, R * 0.012f),
                                                       juce::PathStrokeType::curved,
                                                       juce::PathStrokeType::rounded));
        }
    }

    // ---- face -----------------------------------------------------------
    juce::ColourGradient face (juce::Colour (0xff26262b), c.x, c.y - faceR,
                               juce::Colour (0xff0c0c0e), c.x, c.y + faceR, false);
    g.setGradientFill (face);
    g.fillEllipse (juce::Rectangle<float> (faceR * 2.0f, faceR * 2.0f).withCentre (c));

    g.setColour (juce::Colours::black.withAlpha (0.55f));
    g.drawEllipse (juce::Rectangle<float> (faceR * 2.0f, faceR * 2.0f).withCentre (c), 1.4f);
    g.setColour (juce::Colours::white.withAlpha (0.06f));
    g.drawEllipse (juce::Rectangle<float> (faceR * 1.94f, faceR * 1.94f).withCentre (c), 1.0f);

    // ---- value and name inside the face --------------------------------
    const auto value = slider.getProperties()["k4_metaValue"].toString();
    const auto unit  = slider.getProperties()["k4_metaUnit"].toString();
    const auto name  = slider.getProperties()["k4_metaName"].toString();

    const float valueSize = faceR * (noArc ? 0.56f : 0.46f);
    const float nameSize  = faceR * (noArc ? 0.22f : 0.18f);

    // Face sizes are screen pixels; the font helpers take design pixels.
    const float ui = juce::jmax (0.01f, font::uiScale());
    auto valueFont = font::value (valueSize / ui);
    auto nameFont  = font::labelTight (nameSize / ui);

    const float vw = valueFont.getStringWidthFloat (value);
    const float uw = unit.isEmpty() ? 0.0f : valueFont.getStringWidthFloat (unit) * 0.72f;
    const float total = vw + uw;
    const float vx = c.x - total * 0.5f;
    const float vy = c.y - faceR * 0.46f;

    g.setColour (juce::Colours::white.withAlpha (0.97f));
    g.setFont (valueFont);
    g.drawText (value, juce::Rectangle<float> (vx, vy, vw + 2.0f, valueSize * 1.25f),
                juce::Justification::centredLeft, false);
    if (unit.isNotEmpty())
        g.drawText (unit, juce::Rectangle<float> (vx + vw, vy + valueSize * 0.16f,
                                                  uw + 2.0f, valueSize * 0.9f),
                    juce::Justification::centredLeft, false);

    g.setColour (juce::Colour (0xffb7b3c2));
    g.setFont (nameFont);
    g.drawFittedText (name, juce::Rectangle<int> (juce::roundToInt (c.x - faceR),
                                                  juce::roundToInt (c.y + faceR * 0.20f),
                                                  juce::roundToInt (faceR * 2.0f),
                                                  juce::roundToInt (nameSize * 1.6f)),
                      juce::Justification::centred, 1);
}

void LookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height,
                                    float pos, float startAngle, float endAngle,
                                    juce::Slider& slider)
{
    if ((bool) slider.getProperties()["k4_metaStyle"])
    {
        drawMetaKnob (g, juce::Rectangle<float> ((float) x, (float) y,
                                                 (float) width, (float) height),
                      pos, startAngle, endAngle, slider);
        return;
    }

    const auto accent = sliderAccent (slider);
    auto bounds = juce::Rectangle<float> ((float) x, (float) y, (float) width, (float) height)
                      .reduced (3.0f);

    const bool labelBelow = (bool) slider.getProperties()["k4_labelBelow"];
    if (labelBelow)
    {
        bounds.removeFromBottom (bounds.getHeight() * 0.19f);
    }
    else
    {
        const float topFrac = (float) (double) slider.getProperties().getWithDefault ("k4_bandTop", 0.15);
        const float botFrac = (float) (double) slider.getProperties().getWithDefault ("k4_bandBottom", 0.20);
        bounds.removeFromTop (bounds.getHeight() * topFrac);
        bounds.removeFromBottom (bounds.getHeight() * botFrac);
    }

    const float size = juce::jmin (bounds.getWidth(), bounds.getHeight());
    if (size <= 6.0f) return;

    auto square = bounds.withSizeKeepingCentre (size, size);
    const float radius = size * 0.5f;

    float arcPos = pos;
    if (const auto p = slider.getProperties()["k4_arcPos"]; ! p.isVoid())
        arcPos = juce::jlimit (0.0f, 1.0f, (float) (double) p);
    const float angle = startAngle + arcPos * (endAngle - startAngle);
    auto centre = square.getCentre();

    const bool bipolar = (bool) slider.getProperties()["k4_bipolar"];
    const float zeroAngle = (startAngle + endAngle) * 0.5f;
    const float arcFrom = (bipolar && arcPos < 0.5f) ? angle : (bipolar ? zeroAngle : startAngle);
    const float arcTo   = (bipolar && arcPos < 0.5f) ? zeroAngle : angle;

    // Proportions measured from the high-resolution reference knob.
    // Small controls use a simplified, slightly larger face and no ticks.
    const bool compact = size < 110.0f;
    const float lineW = juce::jmax (2.0f, size * (compact ? 0.070f : 0.060f));
    const float arcR  = radius * 0.760f;
    const float bodyR = radius * (compact ? 0.585f : 0.555f);

    auto polar = [&] (float r, float a)
    {
        return juce::Point<float> (centre.x + std::sin (a) * r,
                                   centre.y - std::cos (a) * r);
    };

    // ---- contact shadow --------------------------------------------------
    g.setColour (juce::Colours::black.withAlpha (0.40f));
    g.fillEllipse (juce::Rectangle<float> (size, size)
                       .withCentre ({ centre.x, centre.y + size * 0.028f })
                       .reduced (1.0f));

    // ---- dark body and raised outer housing -----------------------------
    {
        juce::ColourGradient body (juce::Colour (0xff20242a),
                                   centre.x, centre.y - radius,
                                   juce::Colour (0xff111419),
                                   centre.x, centre.y + radius, false);
        g.setGradientFill (body);
        g.fillEllipse (juce::Rectangle<float> (radius * 2.0f, radius * 2.0f).withCentre (centre));
    }

    if (compact)
    {
        g.setColour (juce::Colour (0xff4a4e56).withAlpha (0.38f));
        g.drawEllipse (juce::Rectangle<float> (radius * 1.92f, radius * 1.92f).withCentre (centre),
                       juce::jmax (1.0f, radius * 0.045f));
        g.setColour (juce::Colours::white.withAlpha (0.07f));
        g.drawEllipse (juce::Rectangle<float> (radius * 1.97f, radius * 1.97f).withCentre (centre), 1.0f);
    }
    else
    {
        juce::Path band;
        band.addEllipse (juce::Rectangle<float> (radius * 1.96f, radius * 1.96f).withCentre (centre));
        band.addEllipse (juce::Rectangle<float> (radius * 1.82f, radius * 1.82f).withCentre (centre));
        band.setUsingNonZeroWinding (false);

        juce::ColourGradient bandFill (juce::Colour (0xff444951),
                                       centre.x, centre.y - radius,
                                       juce::Colour (0xff24282e),
                                       centre.x, centre.y + radius, false);
        g.setGradientFill (bandFill);
        g.fillPath (band);

        g.setColour (juce::Colours::white.withAlpha (0.09f));
        g.drawEllipse (juce::Rectangle<float> (radius * 1.96f, radius * 1.96f)
                           .withCentre (centre), 1.0f);
        g.setColour (juce::Colours::black.withAlpha (0.62f));
        g.drawEllipse (juce::Rectangle<float> (radius * 1.82f, radius * 1.82f)
                           .withCentre (centre), 1.2f);

        {
            juce::Path sheen;
            sheen.addCentredArc (centre.x, centre.y, radius * 0.895f, radius * 0.895f, 0.0f,
                                 juce::MathConstants<float>::pi * 1.10f,
                                 juce::MathConstants<float>::pi * 1.72f, true);
            g.setColour (juce::Colours::white.withAlpha (0.14f));
            g.strokePath (sheen, juce::PathStrokeType (juce::jmax (1.0f, radius * 0.030f),
                                                        juce::PathStrokeType::curved,
                                                        juce::PathStrokeType::rounded));

            juce::Path shadow;
            shadow.addCentredArc (centre.x, centre.y, radius * 0.895f, radius * 0.895f, 0.0f,
                                  juce::MathConstants<float>::pi * 0.10f,
                                  juce::MathConstants<float>::pi * 0.72f, true);
            g.setColour (juce::Colours::black.withAlpha (0.22f));
            g.strokePath (shadow, juce::PathStrokeType (juce::jmax (1.0f, radius * 0.030f),
                                                         juce::PathStrokeType::curved,
                                                         juce::PathStrokeType::rounded));
        }

        // Four embossed notches in the housing, not floating white ticks.
        const float notchAngles[4] = { 0.0f, juce::MathConstants<float>::halfPi,
                                       juce::MathConstants<float>::pi,
                                       juce::MathConstants<float>::pi * 1.5f };
        for (float a : notchAngles)
        {
            const auto p1 = polar (radius * 1.83f, a);
            const auto p2 = polar (radius * 1.965f, a);
            g.setColour (juce::Colours::black.withAlpha (0.75f));
            g.drawLine (p1.x, p1.y, p2.x, p2.y, juce::jmax (1.2f, radius * 0.050f));
            g.setColour (juce::Colours::white.withAlpha (0.16f));
            g.drawLine (p1.x + 1.2f, p1.y + 1.2f, p2.x + 1.2f, p2.y + 1.2f, 0.9f);

            const auto q1 = polar (radius * 1.925f, a);
            const auto q2 = polar (radius * 1.965f, a);
            g.setColour (juce::Colours::white.withAlpha (0.40f));
            g.drawLine (q1.x, q1.y, q2.x, q2.y, 1.0f);
        }
    }

    // ---- track and value band -------------------------------------------
    juce::Path track;
    track.addCentredArc (centre.x, centre.y, arcR, arcR, 0.0f,
                         startAngle, endAngle, true);
    g.setColour (juce::Colour (0xff1b1f25));
    g.strokePath (track, juce::PathStrokeType (lineW, juce::PathStrokeType::curved,
                                               juce::PathStrokeType::butt));

    if (std::abs (arcTo - arcFrom) > 0.002f)
    {
        juce::Path value;
        value.addCentredArc (centre.x, centre.y, arcR, arcR, 0.0f,
                             arcFrom, arcTo, true);

        // Dark contact shadow under the tube, then a bright upper specular.
        {
            juce::Path shadow = value;
            shadow.applyTransform (juce::AffineTransform::translation (0.0f, size * 0.006f));
            g.setColour (juce::Colours::black.withAlpha (0.34f));
            g.strokePath (shadow, juce::PathStrokeType (lineW * 1.08f,
                                                        juce::PathStrokeType::curved,
                                                        juce::PathStrokeType::butt));
        }

        // Square end at the pointer, rounded cap at the start.
        g.setColour (accent);
        g.strokePath (value, juce::PathStrokeType (lineW, juce::PathStrokeType::curved,
                                                   juce::PathStrokeType::butt));

        const auto startPoint = polar (arcR, bipolar ? zeroAngle : startAngle);
        g.fillEllipse (juce::Rectangle<float> (lineW, lineW).withCentre (startPoint));
    }

    // ---- recessed face ---------------------------------------------------
    {
        juce::ColourGradient body (juce::Colour (0xff3c4149),
                                   centre.x - bodyR * 0.35f, centre.y - bodyR * 0.45f,
                                   juce::Colour (0xff1c2025),
                                   centre.x + bodyR * 0.30f, centre.y + bodyR * 0.70f, true);
        g.setGradientFill (body);
        g.fillEllipse (juce::Rectangle<float> (bodyR * 2.0f, bodyR * 2.0f).withCentre (centre));
    }

    {
        juce::Graphics::ScopedSaveState save (g);
        juce::Path clip;
        clip.addEllipse (juce::Rectangle<float> (bodyR * 2.0f, bodyR * 2.0f).withCentre (centre));
        g.reduceClipRegion (clip);

        juce::ColourGradient shade (juce::Colours::black.withAlpha (0.18f),
                                    centre.x, centre.y - bodyR,
                                    juce::Colours::transparentBlack,
                                    centre.x, centre.y + bodyR * 0.10f, false);
        g.setGradientFill (shade);
        g.fillRect (juce::Rectangle<float> (bodyR * 2.0f, bodyR * 1.10f)
                        .withCentre ({ centre.x, centre.y - bodyR * 0.45f }));
    }

    g.setColour (juce::Colours::black.withAlpha (0.55f));
    g.drawEllipse (juce::Rectangle<float> (bodyR * 2.0f, bodyR * 2.0f).withCentre (centre), 1.2f);

    {
        juce::Path faceRim;
        faceRim.addCentredArc (centre.x, centre.y, bodyR - 0.5f, bodyR - 0.5f, 0.0f,
                               juce::MathConstants<float>::pi * 1.08f,
                               juce::MathConstants<float>::pi * 1.92f, true);
        g.setColour (juce::Colours::white.withAlpha (compact ? 0.035f : 0.055f));
        g.strokePath (faceRim, juce::PathStrokeType (1.0f));
    }

    // ---- small triangular pointer on the face, at the arc end -----------
    {
        const float half = (lineW * 0.42f) / juce::jmax (1.0f, arcR);
        juce::Path pointer;
        pointer.startNewSubPath (polar (bodyR * 0.88f, angle));
        pointer.lineTo (polar (arcR - lineW * 0.82f, angle - half));
        pointer.lineTo (polar (arcR - lineW * 0.82f, angle + half));
        pointer.closeSubPath();

        {
            juce::Path shadow = pointer;
            shadow.applyTransform (juce::AffineTransform::translation (0.0f, size * 0.004f));
            g.setColour (juce::Colours::black.withAlpha (0.35f));
            g.fillPath (shadow);
        }
        g.setColour (accent);
        g.fillPath (pointer);
    }
}

void LookAndFeel::drawLinearSlider (juce::Graphics& g, int x, int y, int width, int height,
                                    float sliderPos, float, float,
                                    juce::Slider::SliderStyle style, juce::Slider& slider)
{
    if (style != juce::Slider::LinearHorizontal)
    {
        LookAndFeel_V4::drawLinearSlider (g, x, y, width, height, sliderPos,
                                          sliderPos, sliderPos, style, slider);
        return;
    }

    auto r = juce::Rectangle<float> ((float) x, (float) y, (float) width, (float) height);
    auto track = r.withSizeKeepingCentre (r.getWidth(), 4.0f);

    g.setColour (colour::stroke);
    g.fillRoundedRectangle (track, 2.0f);

    auto filled = track.withWidth (juce::jmax (0.0f, sliderPos - (float) x));
    const auto accentProp = slider.getProperties()["k4_accent"];
    g.setColour (accentProp.isVoid()
                     ? accent
                     : juce::Colour ((juce::uint32) (int) accentProp));
    g.fillRoundedRectangle (filled, 2.0f);

    g.setColour (colour::text);
    g.fillEllipse (juce::Rectangle<float> (10.0f, 10.0f)
                       .withCentre ({ sliderPos, r.getCentreY() }));
}

void LookAndFeel::drawComboBox (juce::Graphics& g, int width, int height, bool,
                                int, int, int, int, juce::ComboBox& box)
{
    auto r = juce::Rectangle<float> (0.0f, 0.0f, (float) width, (float) height).reduced (0.5f);

    g.setColour (colour::panelLight);
    g.fillRoundedRectangle (r, 5.0f);

    g.setColour (box.isMouseOver() ? colour::stroke.brighter (0.35f) : colour::stroke);
    g.drawRoundedRectangle (r, 5.0f, 1.0f);

    // chevron
    auto arrow = juce::Rectangle<float> ((float) width - 18.0f, 0.0f, 12.0f, (float) height);
    juce::Path p;
    const float cx = arrow.getCentreX();
    const float cy = arrow.getCentreY();
    p.startNewSubPath (cx - 4.0f, cy - 2.0f);
    p.lineTo (cx, cy + 2.5f);
    p.lineTo (cx + 4.0f, cy - 2.0f);
    g.setColour (colour::textDim);
    g.strokePath (p, juce::PathStrokeType (1.4f, juce::PathStrokeType::curved,
                                           juce::PathStrokeType::rounded));
}

void LookAndFeel::positionComboBoxText (juce::ComboBox& box, juce::Label& label)
{
    label.setBounds (10, 0, box.getWidth() - 26, box.getHeight());
    label.setFont (font::bold (10.5f));
    label.setJustificationType (juce::Justification::centredLeft);
}

void LookAndFeel::drawToggleButton (juce::Graphics& g, juce::ToggleButton& button,
                                    bool highlighted, bool down)
{
    auto r = button.getLocalBounds().toFloat().reduced (1.0f);
    const bool on = button.getToggleState();
    const bool enabled = button.isEnabled();

    // Measure before mutating r: evaluating removeFromRight first would halve
    // the remaining width again when the track size is computed.
    const float trackW = juce::jmin (34.0f, r.getWidth() * 0.5f);
    auto pill = r.removeFromRight (trackW).withSizeKeepingCentre (trackW, 18.0f);

    auto textArea = r;

    g.setColour (on ? colour::cyan.withAlpha (enabled ? 0.85f : 0.35f)
                    : colour::panelLight.brighter (enabled ? 0.1f : 0.0f));
    g.fillRoundedRectangle (pill, 9.0f);

    g.setColour (on ? colour::background : colour::stroke.brighter (0.2f));
    g.drawRoundedRectangle (pill, 9.0f, 1.0f);

    const float knobX = on ? pill.getRight() - 9.0f : pill.getX() + 9.0f;
    g.setColour (on ? colour::background : colour::textDim);
    g.fillEllipse (juce::Rectangle<float> (12.0f, 12.0f)
                       .withCentre ({ knobX, pill.getCentreY() }));

    if (button.getButtonText().isNotEmpty())
    {
        g.setColour (! enabled ? colour::textFaint.withAlpha (0.55f)
                               : on ? colour::text
                                    : (highlighted ? colour::text.brighter (0.1f) : colour::textDim));
        g.setFont (font::label (10.0f));
        g.drawFittedText (button.getButtonText().toUpperCase(), textArea.toNearestInt(),
                          juce::Justification::centredRight, 1);
    }
}

static juce::Colour buttonAccent (const juce::Button& button)
{
    const auto v = button.getProperties()["k4_accent"];
    return v.isVoid() ? colour::primary : juce::Colour ((juce::uint32) (int) v);
}

void LookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& button,
                                        const juce::Colour&,
                                        bool highlighted, bool down)
{
    auto r = button.getLocalBounds().toFloat().reduced (0.5f);
    auto base = colour::panelLight;

    if (! button.isEnabled())
    {
        g.setColour (colour::panel.darker (0.10f));
        g.fillRoundedRectangle (r, 5.0f);
        g.setColour (colour::stroke.withAlpha (0.45f));
        g.drawRoundedRectangle (r, 5.0f, 1.0f);
        return;
    }

    const auto fillProp = button.getProperties()["k4_fill"];
    const float toggleFill = fillProp.isVoid() ? 0.20f
                                               : (float) (double) fillProp;

    if (button.getToggleState())
        base = buttonAccent (button).withAlpha (toggleFill);
    else if (down)
        base = base.brighter (0.12f);
    else if (highlighted)
        base = base.brighter (0.14f);

    if (button.getToggleState())
    {
        // Soft accent halo + a thin top light: enough to read as "on"
        // without turning every button into a lamp.
        g.setColour (buttonAccent (button).withAlpha (0.10f));
        g.drawRoundedRectangle (r.expanded (1.5f), 6.0f, 2.0f);
    }

    juce::ColourGradient bev (base.brighter (0.14f), r.getX(), r.getY(),
                              base.darker (0.16f), r.getX(), r.getBottom(), false);
    g.setGradientFill (bev);
    g.fillRoundedRectangle (r, 5.0f);

    if (button.getToggleState())
    {
        g.setColour (buttonAccent (button).withAlpha (0.30f));
        g.drawLine (r.getX() + 5.0f, r.getY() + 1.0f,
                    r.getRight() - 5.0f, r.getY() + 1.0f, 1.0f);
    }

    g.setColour (juce::Colours::white.withAlpha (0.09f));
    g.drawRoundedRectangle (r.reduced (0.5f), 5.0f, 1.0f);
    g.setColour (juce::Colours::black.withAlpha (0.45f));
    g.drawLine (r.getX() + 4.0f, r.getBottom() - 0.5f, r.getRight() - 4.0f, r.getBottom() - 0.5f, 1.0f);

    g.setColour (button.getToggleState() ? buttonAccent (button).withAlpha (0.75f) : colour::stroke);
    g.drawRoundedRectangle (r, 5.0f, 1.0f);
}

void LookAndFeel::drawButtonText (juce::Graphics& g, juce::TextButton& button,
                                  bool highlighted, bool)
{
    const auto fillProp = button.getProperties()["k4_fill"];
    const bool solid = button.getToggleState() && ! fillProp.isVoid()
                        && (double) fillProp >= 0.45;

    g.setFont (font::bold (10.5f));
    g.setColour (! button.isEnabled() ? colour::textFaint.withAlpha (0.55f)
                                      : (button.getToggleState() || highlighted ? colour::text
                                                                                : (solid ? colour::text
                                                                                         : colour::textDim)));
    g.drawFittedText (button.getButtonText(), button.getLocalBounds().reduced (4),
                      juce::Justification::centred, 1);
}

void LookAndFeel::drawPopupMenuBackground (juce::Graphics& g, int width, int height)
{
    g.fillAll (colour::panelLight);
    g.setColour (colour::stroke);
    g.drawRect (0, 0, width, height, 1);
}

juce::Font LookAndFeel::getComboBoxFont (juce::ComboBox& box)
{
    return font::bold (10.5f);
}

juce::Font LookAndFeel::getPopupMenuFont() { return font::bold (13.0f); }

juce::Font LookAndFeel::getTextButtonFont (juce::TextButton&, int h)
{
    return font::bold (10.5f);
}

} // namespace k4ui
