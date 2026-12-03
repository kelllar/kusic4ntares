#include "ui/Knob.h"

namespace k4ui
{
namespace
{
    /** Splits "30 ms" into "30" and " ms" so only the number is editable. */
    void splitNumeric (const juce::String& text, juce::String& num, juce::String& unit)
    {
        int i = 0;
        if (i < text.length() && (text[i] == '+' || text[i] == '-')) ++i;

        bool digits = false;
        while (i < text.length()
               && (juce::CharacterFunctions::isDigit (text[i]) || text[i] == '.'))
        {
            if (text[i] != '.') digits = true;
            ++i;
        }

        if (! digits) { num = text; unit = {}; return; }
        num  = text.substring (0, i);
        unit = text.substring (i);
    }
}

Knob::Knob (const juce::String& n, const juce::String& s)
    : name (n), suffix (s)
{
    slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    slider.setRotaryParameters (juce::MathConstants<float>::pi * 1.22f,
                                juce::MathConstants<float>::pi * 2.78f, true);
    slider.setVelocityBasedMode (false);
    slider.setMouseDragSensitivity (210);
    slider.setDoubleClickReturnValue (true, 0.0);
    slider.setTitle (n);
    slider.setDescription (n);
    slider.setAccessible (true);

    // The value text is painted by the Knob, outside the slider's own bounds,
    // so it has to repaint whenever the slider moves.
    slider.onValueChange = [this] { refreshDisplay(); repaint(); };

    addAndMakeVisible (slider);

    // Direct numeric entry: double-click the value to type it.
    slider.setDoubleClickReturnValue (false, 0.0);
    slider.addMouseListener (this, false);

    editor.setVisible (false);
    editor.setJustification (juce::Justification::centred);
    editor.setFont (k4ui::font::value (currentValueSize()));
    editor.setColour (juce::TextEditor::backgroundColourId, juce::Colour (0xff0b1013));
    editor.setColour (juce::TextEditor::textColourId, k4ui::colour::text);
    editor.setColour (juce::TextEditor::outlineColourId, k4ui::colour::primary.withAlpha (0.7f));
    editor.setColour (juce::TextEditor::focusedOutlineColourId, k4ui::colour::primary);
    editor.setColour (juce::TextEditor::highlightColourId, k4ui::colour::primary.withAlpha (0.35f));
    editor.setInputRestrictions (12, "0123456789.-+");
    editor.onReturnKey = [this] { commitValueEdit (true); };
    editor.onEscapeKey = [this] { commitValueEdit (false); };
    editor.onFocusLost = [this] { if (editing) commitValueEdit (true); };
    addChildComponent (editor);
}

void Knob::setValueFormatter (std::function<juce::String (double)> fn)
{
    formatter = std::move (fn);
    refreshDisplay();
    repaint();
}

void Knob::setMetaStyle (bool noArc)
{
    metaStyle = true;
    metaNoArc = noArc;
    slider.getProperties().set ("k4_metaStyle", true);
    slider.getProperties().set ("k4_metaNoArc", metaNoArc);
    slider.getProperties().set ("k4_metaName", name);
    refreshDisplay();
    resized();
    repaint();
}

void Knob::refreshDisplay()
{
    if (arcTransform)
    {
        const float arcPos = juce::jlimit (0.0f, 1.0f, arcTransform (slider.getValue()));
        auto& props = slider.getProperties();
        if (props["k4_arcPos"] != juce::var (arcPos))
        {
            props.set ("k4_arcPos", arcPos);
            slider.repaint();
        }
    }

    if (! metaStyle)
        return;

    juce::String text;
    if (formatter != nullptr)
        text = formatter (slider.getValue());
    else
        text = juce::String (slider.getValue(), 1) + suffix;

    juce::String num, unit;
    splitNumeric (text, num, unit);

    auto setIfChanged = [this] (const char* key, const juce::var& v)
    {
        if (slider.getProperties()[key] != v)
        {
            slider.getProperties().set (key, v);
            slider.repaint();
        }
    };

    setIfChanged ("k4_metaValue", num);
    setIfChanged ("k4_metaUnit", unit);
    setIfChanged ("k4_metaName", name);

    if (arcTransform)
        setIfChanged ("k4_metaPos", juce::jlimit (0.0f, 1.0f, arcTransform (slider.getValue())));

    if (gaugeSource)
        setIfChanged ("k4_metaGauge", juce::jlimit (0.0f, 1.0f, gaugeSource()));
}

void Knob::setAccent (juce::Colour c)
{
    accent = c;
    slider.getProperties().set ("k4_accent", (int) c.getARGB());
    repaint();
}

void Knob::setTooltipText (const juce::String& t)
{
    slider.setTooltip (t);
}

void Knob::setDefaultValue (double v)
{
    defaultValue = v;
}

juce::Rectangle<int> Knob::valueBand() const
{
    const int h = getHeight();
    const int lineH = juce::roundToInt (h * (labelBelow ? 0.19f : bandBottom));
    return valueFirst ? juce::Rectangle<int> (2, 0, getWidth() - 4, lineH)
                      : juce::Rectangle<int> (2, h - lineH, getWidth() - 4, lineH);
}

void Knob::setDialBands (float top, float bottom)
{
    bandTop = juce::jlimit (0.05f, 0.30f, top);
    bandBottom = juce::jlimit (0.05f, 0.30f, bottom);
    slider.getProperties().set ("k4_bandTop", bandTop);
    slider.getProperties().set ("k4_bandBottom", bandBottom);
    resized();
    repaint();
}

void Knob::mouseDown (const juce::MouseEvent& e)
{
    // ⌥-click resets to the parameter default, as in the reference.
    if (e.mods.isAltDown())
    {
        slider.setValue (defaultValue, juce::sendNotificationSync);
        return;
    }

    // ⌘-drag is a fine adjustment: ten times less movement per pixel.
    slider.setMouseDragSensitivity (e.mods.isCommandDown() ? 2100 : 210);
}

void Knob::mouseUp (const juce::MouseEvent&)
{
    slider.setMouseDragSensitivity (210);
}

void Knob::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (valueBand().contains (e.getPosition()))
        beginValueEdit();
    else
        slider.setValue (defaultValue, juce::sendNotificationSync);
}

float Knob::currentValueSize() const
{
    // Bounds are screen pixels; font sizes are design pixels. Divide the
    // band by the UI scale so the shared font helper does not scale twice.
    const float ui = juce::jmax (0.01f, k4ui::font::uiScale());
    const float band = (float) getHeight() * (labelBelow ? 0.19f : bandBottom);
    return juce::jmin ((labelBelow ? 14.5f : 11.0f) * textScale, (band / ui) * 0.80f);
}

void Knob::beginValueEdit()
{
    if (editing) return;

    editing = true;
    ++activeEditors();

    juce::String num, unit;
    splitNumeric (formatter != nullptr ? formatter (slider.getValue())
                                       : juce::String (slider.getValue(), 1) + suffix, num, unit);

    editor.setFont (k4ui::font::value (currentValueSize()));

    auto target = numericRect;
    if (target.isEmpty()) target = valueBand();
    editor.setBounds (target.expanded (3, 1));
    editor.setText (num, false);
    editor.setVisible (true);
    editor.toFront (true);
    editor.grabKeyboardFocus();
    editor.selectAll();
}

void Knob::commitValueEdit (bool apply)
{
    if (! editing) return;
    editing = false;
    --activeEditors();

    if (apply)
    {
        const auto text = editor.getText().trim();
        if (text.isNotEmpty())
        {
            double v = text.getDoubleValue();
            if (std::isfinite (v))
            {
                if (entryTransform) v = entryTransform (v);
                slider.setValue (juce::jlimit (slider.getMinimum(),
                                               slider.getMaximum(), v),
                                 juce::sendNotificationSync);
            }
        }
    }

    editor.setVisible (false);
    repaint();
}

void Knob::setLabelBelow (bool shouldBeBelow)
{
    labelBelow = shouldBeBelow;
    slider.getProperties().set ("k4_labelBelow", labelBelow);
    resized();
    repaint();
}

void Knob::resized()
{
    // The slider owns the whole cell, so the name, the value and the body are
    // all draggable. drawRotarySlider reserves room for the text.
    slider.setBounds (getLocalBounds());
}

void Knob::paint (juce::Graphics& g)
{
    if (metaStyle)
    {
        refreshDisplay();
        return;
    }

    if (arcTransform)
        refreshDisplay();

    auto b = getLocalBounds();

    juce::String text;
    if (formatter != nullptr)
        text = formatter (slider.getValue());
    else
        text = juce::String (slider.getValue(), 1) + suffix;

    const auto metaStyleText = valueFirst;
    const auto nameText = metaStyleText ? name : name.toUpperCase();
    const float ui = juce::jmax (0.01f, k4ui::font::uiScale());

    if (labelBelow)
    {
        auto line = b.removeFromBottom (juce::roundToInt (getHeight() * 0.19f));

        const float lineH = (float) line.getHeight();
        const float nameSize  = juce::jmin (13.5f * textScale, (lineH / ui) * 0.78f);
        const float valueSize = juce::jmin (14.5f * textScale, (lineH / ui) * 0.82f);
        const float gap = juce::jmax (4.0f, getWidth() * 0.02f);

        auto nameFont  = k4ui::font::label (nameSize);
        auto valueFont = k4ui::font::value (valueSize);

        juce::String num, unit;
        splitNumeric (text, num, unit);

        float wn = nameFont.getStringWidthFloat (nameText);
        const float wnum = valueFont.getStringWidthFloat (num);
        const float wunit = valueFont.getStringWidthFloat (unit);

        // Pro keeps a fixed digit box; Artist packs the value next to its name.
        const float numBox = labelPill ? juce::jmax (wnum, 18.0f) : wnum;
        const float pad = labelPill ? 6.0f : 0.0f;
        const float maxW = juce::jmax (12.0f, (float) getWidth() - 4.0f);
        const float fixed = gap + numBox + wunit;
        float contentW = wn + fixed;

        // Keep the line off the capsule's rounded ends: shrink the name (the
        // only elastic part) until text + padding fits the knob.
        if (labelPill && contentW > maxW - 2.0f * pad)
        {
            const float room = juce::jmax (6.0f, maxW - 2.0f * pad - fixed);
            const float fit = juce::jlimit (0.5f, 1.0f, room / juce::jmax (1.0f, wn));
            nameFont = k4ui::font::label (nameSize * fit);
            wn = nameFont.getStringWidthFloat (nameText);
            contentW = wn + fixed;
        }

        const float x = line.getCentreX() - contentW * 0.5f;

        if (labelPill)
        {
            // The capsule hugs its text instead of running under the caps.
            const float pw = juce::jmin (maxW, contentW + 2.0f * pad);
            auto pill = juce::Rectangle<float> (line.getCentreX() - pw * 0.5f,
                                                line.getY() + 1.0f,
                                                pw, line.getHeight() - 2.0f);
            g.setColour (juce::Colour (0xff07080b).withAlpha (0.55f));
            g.fillRoundedRectangle (pill, pill.getHeight() * 0.5f);
            g.setColour (juce::Colours::white.withAlpha (0.05f));
            g.drawRoundedRectangle (pill, pill.getHeight() * 0.5f, 1.0f);
        }

        g.setColour (k4ui::colour::textDim);
        g.setFont (nameFont);
        g.drawText (nameText, (int) x, line.getY(),
                    (int) std::ceil (wn) + 1, line.getHeight(),
                    juce::Justification::centredLeft, false);

        numericRect = { (int) (x + wn + gap + (numBox - wnum)), line.getY(),
                        (int) std::ceil (wnum) + 2, line.getHeight() };

        g.setColour (accent);
        g.setFont (valueFont);
        if (! editing)
            g.drawText (num, numericRect, juce::Justification::centredLeft, false);

        if (unit.isNotEmpty())
            g.drawText (unit, (int) (x + wn + gap + numBox), line.getY(),
                        (int) std::ceil (wunit) + 2, line.getHeight(),
                        juce::Justification::centredLeft, false);
        return;
    }

    // MetaTune knobs show the value above the dial and the name below it,
    // with type sized from the knob so the number reads at a glance.
    const bool metaStyle = valueFirst;
    const float nameBandH  = (float) juce::roundToInt (getHeight() * bandTop);
    const float valueBandH = (float) juce::roundToInt (getHeight() * bandBottom);
    const float nameSize  = metaStyle ? juce::jlimit (8.0f, 16.0f, getWidth() * 0.062f)
                                      : juce::jmin (13.5f * textScale, (nameBandH / ui) * 0.82f);
    const float valueSize = metaStyle ? juce::jlimit (10.0f, 34.0f, getWidth() * 0.135f)
                                      : juce::jmin (14.5f * textScale, (valueBandH / ui) * 0.80f);

    auto nameBand  = b.removeFromTop (juce::roundToInt (getHeight() * bandTop));
    auto valueArea = getLocalBounds().removeFromBottom (juce::roundToInt (getHeight() * bandBottom));
    auto valueLine = metaStyle ? nameBand : valueArea;
    auto nameLine  = metaStyle ? valueArea : getLocalBounds().removeFromTop (
                                        juce::roundToInt (getHeight() * bandTop));

    juce::String num, unit;
    splitNumeric (text, num, unit);

    auto valueFont = k4ui::font::value (valueSize);
    g.setFont (valueFont);
    const float wnum = valueFont.getStringWidthFloat (num);
    const float wunit = valueFont.getStringWidthFloat (unit);
    const int x = juce::roundToInt (valueLine.getCentreX() - (wnum + wunit) * 0.5f);

    numericRect = { x, valueLine.getY(), (int) std::ceil (wnum) + 2, valueLine.getHeight() };

    g.setColour (metaStyle ? k4ui::colour::text : accent.withAlpha (0.92f));
    if (! editing)
        g.drawText (num, numericRect, juce::Justification::centredLeft, false);

    if (unit.isNotEmpty())
        g.drawText (unit, numericRect.getRight(), valueLine.getY(),
                    (int) std::ceil (wunit) + 2, valueLine.getHeight(),
                    juce::Justification::centredLeft, false);

    g.setColour (k4ui::colour::textDim);
    g.setFont (k4ui::font::labelTight (nameSize));
    g.drawFittedText (nameText, nameLine, juce::Justification::centred, 1);
}

} // namespace k4ui
