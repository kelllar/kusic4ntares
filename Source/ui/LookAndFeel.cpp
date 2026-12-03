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

void LookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height,
                                    float pos, float startAngle, float endAngle,
                                    juce::Slider& slider)
{
    auto bounds = juce::Rectangle<float> ((float) x, (float) y, (float) width, (float) height)
                      .reduced (3.0f);

    const bool labelBelow = (bool) slider.getProperties()["k4_labelBelow"];
    if (labelBelow)
        bounds.removeFromBottom (bounds.getHeight() * 0.19f);
    else
    {
        bounds.removeFromTop (bounds.getHeight() * 0.15f);
        bounds.removeFromBottom (bounds.getHeight() * 0.20f);
    }

    const float size = juce::jmin (bounds.getWidth(), bounds.getHeight());
    if (size <= 6.0f) return;

    auto square = bounds.withSizeKeepingCentre (size, size);
    const float radius = size * 0.5f;
    const float lineW = juce::jmax (2.0f, size * 0.050f);
    const float arcRadius = radius - lineW * 1.35f;
    const float angle = startAngle + pos * (endAngle - startAngle);
    auto centre = square.getCentre();

    // ---- drop shadow -----------------------------------------------------
    g.setColour (juce::Colours::black.withAlpha (0.50f));
    g.fillEllipse (juce::Rectangle<float> (size, size)
                       .withCentre ({ centre.x, centre.y + size * 0.035f })
                       .reduced (1.0f));

    // ---- metal bezel -----------------------------------------------------
    const float bezelR = arcRadius + lineW * 0.95f;
    {
        juce::ColourGradient ring (juce::Colour (0xff4a4e58),
                                   centre.x, centre.y - bezelR,
                                   juce::Colour (0xff16181d),
                                   centre.x, centre.y + bezelR, false);
        g.setGradientFill (ring);
        g.fillEllipse (juce::Rectangle<float> (bezelR * 2.0f, bezelR * 2.0f).withCentre (centre));
    }

    g.setColour (juce::Colour (0xff0a0c10));
    g.fillEllipse (juce::Rectangle<float> (bezelR * 2.0f - lineW * 1.5f,
                                           bezelR * 2.0f - lineW * 1.5f).withCentre (centre));

    // ---- track -----------------------------------------------------------
    juce::Path track;
    track.addCentredArc (centre.x, centre.y, arcRadius, arcRadius, 0.0f,
                         startAngle, endAngle, true);
    g.setColour (juce::Colour (0xff20242b));
    g.strokePath (track, juce::PathStrokeType (lineW, juce::PathStrokeType::curved,
                                               juce::PathStrokeType::rounded));

    // ---- value arc -------------------------------------------------------
    if (pos > 0.002f)
    {
        juce::Path value;
        value.addCentredArc (centre.x, centre.y, arcRadius, arcRadius, 0.0f,
                             startAngle, angle, true);

        g.setColour (accent.withAlpha (0.18f));
        g.strokePath (value, juce::PathStrokeType (lineW * 2.4f, juce::PathStrokeType::curved,
                                                   juce::PathStrokeType::rounded));

        g.setColour (accent);
        g.strokePath (value, juce::PathStrokeType (lineW, juce::PathStrokeType::curved,
                                                   juce::PathStrokeType::rounded));

        g.setColour (juce::Colours::white.withAlpha (0.35f));
        g.strokePath (value, juce::PathStrokeType (lineW * 0.30f, juce::PathStrokeType::curved,
                                                   juce::PathStrokeType::rounded));

        const auto tip = juce::Point<float> (centre.x + std::sin (angle) * arcRadius,
                                             centre.y - std::cos (angle) * arcRadius);
        g.setColour (accent.brighter (0.45f));
        g.fillEllipse (juce::Rectangle<float> (5.0f, 5.0f).withCentre (tip));
    }

    // ---- glossy body -----------------------------------------------------
    const float bodyR = bezelR - lineW * 1.75f;
    {
        juce::ColourGradient body (juce::Colour (0xff43474f),
                                   centre.x - bodyR * 0.30f, centre.y - bodyR * 0.55f,
                                   juce::Colour (0xff0b0d11),
                                   centre.x + bodyR * 0.35f, centre.y + bodyR * 0.85f, true);
        g.setGradientFill (body);
        g.fillEllipse (juce::Rectangle<float> (bodyR * 2.0f, bodyR * 2.0f).withCentre (centre));
    }

    // specular highlight
    {
        auto spec = juce::Rectangle<float> (bodyR * 1.05f, bodyR * 0.62f)
                        .withCentre ({ centre.x - bodyR * 0.18f, centre.y - bodyR * 0.42f });
        juce::ColourGradient shine (juce::Colours::white.withAlpha (0.16f),
                                    spec.getCentreX(), spec.getY(),
                                    juce::Colours::transparentBlack,
                                    spec.getCentreX(), spec.getBottom(), true);
        g.setGradientFill (shine);
        g.fillEllipse (spec);
    }

    g.setColour (juce::Colours::white.withAlpha (0.10f));
    g.drawEllipse (juce::Rectangle<float> (bodyR * 2.0f, bodyR * 2.0f).withCentre (centre), 1.0f);

    g.setColour (juce::Colours::black.withAlpha (0.45f));
    g.drawEllipse (juce::Rectangle<float> (bodyR * 2.0f - 3.0f, bodyR * 2.0f - 3.0f)
                       .withCentre (centre), 1.0f);

    // ---- pointer ---------------------------------------------------------
    const float pointerW = juce::jmax (2.0f, size * 0.028f);
    juce::Path pointer;
    pointer.startNewSubPath (centre.x + std::sin (angle) * bodyR * 0.08f,
                             centre.y - std::cos (angle) * bodyR * 0.08f);
    pointer.lineTo (centre.x + std::sin (angle) * bodyR * 0.88f,
                    centre.y - std::cos (angle) * bodyR * 0.88f);
    g.setColour (juce::Colours::black.withAlpha (0.55f));
    g.strokePath (pointer, juce::PathStrokeType (pointerW + 1.5f, juce::PathStrokeType::curved,
                                                 juce::PathStrokeType::rounded));
    g.setColour (juce::Colours::white.withAlpha (0.96f));
    g.strokePath (pointer, juce::PathStrokeType (pointerW, juce::PathStrokeType::curved,
                                                 juce::PathStrokeType::rounded));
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
    g.setColour (accent);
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
    label.setFont (font::bold (10.0f));
    label.setJustificationType (juce::Justification::centredLeft);
}

void LookAndFeel::drawToggleButton (juce::Graphics& g, juce::ToggleButton& button,
                                    bool highlighted, bool down)
{
    auto r = button.getLocalBounds().toFloat().reduced (1.0f);
    const bool on = button.getToggleState();

    auto pill = r.removeFromRight (juce::jmin (34.0f, r.getWidth() * 0.5f))
                    .withSizeKeepingCentre (juce::jmin (34.0f, r.getWidth() * 0.5f), 18.0f);

    auto textArea = r;

    g.setColour (on ? colour::cyan.withAlpha (0.85f) : colour::panelLight.brighter (0.1f));
    g.fillRoundedRectangle (pill, 9.0f);

    g.setColour (on ? colour::background : colour::stroke.brighter (0.2f));
    g.drawRoundedRectangle (pill, 9.0f, 1.0f);

    const float knobX = on ? pill.getRight() - 9.0f : pill.getX() + 9.0f;
    g.setColour (on ? colour::background : colour::textDim);
    g.fillEllipse (juce::Rectangle<float> (12.0f, 12.0f)
                       .withCentre ({ knobX, pill.getCentreY() }));

    if (button.getButtonText().isNotEmpty())
    {
        g.setColour (on ? colour::text : (highlighted ? colour::text.brighter (0.1f) : colour::textDim));
        g.setFont (font::label (9.5f));
        g.drawFittedText (button.getButtonText().toUpperCase(), textArea.toNearestInt(),
                          juce::Justification::centredRight, 1);
    }
}

void LookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& button,
                                        const juce::Colour&,
                                        bool highlighted, bool down)
{
    auto r = button.getLocalBounds().toFloat().reduced (0.5f);
    auto base = colour::panelLight;

    if (button.getToggleState())
        base = accent.withAlpha (0.20f);
    else if (down)
        base = base.brighter (0.12f);
    else if (highlighted)
        base = base.brighter (0.06f);

    juce::ColourGradient bev (base.brighter (0.14f), r.getX(), r.getY(),
                              base.darker (0.16f), r.getX(), r.getBottom(), false);
    g.setGradientFill (bev);
    g.fillRoundedRectangle (r, 5.0f);

    g.setColour (juce::Colours::white.withAlpha (0.09f));
    g.drawRoundedRectangle (r.reduced (0.5f), 5.0f, 1.0f);
    g.setColour (juce::Colours::black.withAlpha (0.45f));
    g.drawLine (r.getX() + 4.0f, r.getBottom() - 0.5f, r.getRight() - 4.0f, r.getBottom() - 0.5f, 1.0f);

    g.setColour (button.getToggleState() ? accent.withAlpha (0.75f) : colour::stroke);
    g.drawRoundedRectangle (r, 5.0f, 1.0f);
}

void LookAndFeel::drawButtonText (juce::Graphics& g, juce::TextButton& button,
                                  bool, bool)
{
    g.setFont (font::bold (10.0f));
    g.setColour (button.getToggleState() ? colour::text : colour::textDim);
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
    return font::bold (10.0f);
}

juce::Font LookAndFeel::getPopupMenuFont() { return font::bold (13.0f); }

juce::Font LookAndFeel::getTextButtonFont (juce::TextButton&, int h)
{
    return font::bold (10.0f);
}

} // namespace k4ui
