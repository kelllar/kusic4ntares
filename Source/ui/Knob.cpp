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
    slider.onValueChange = [this] { repaint(); };

    addAndMakeVisible (slider);

    // Direct numeric entry: double-click the value to type it.
    slider.setDoubleClickReturnValue (false, 0.0);
    slider.addMouseListener (this, false);

    editor.setVisible (false);
    editor.setJustification (juce::Justification::centred);
    editor.setFont (k4ui::font::value (10.0f));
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
    repaint();
}

void Knob::setAccent (juce::Colour c)
{
    accent = c;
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
    const int lineH = juce::roundToInt (h * (labelBelow ? 0.19f : 0.22f));
    return { 2, h - lineH, getWidth() - 4, lineH };
}

void Knob::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (valueBand().contains (e.getPosition()))
        beginValueEdit();
    else
        slider.setValue (defaultValue, juce::sendNotificationSync);
}

void Knob::beginValueEdit()
{
    if (editing) return;

    editing = true;
    ++activeEditors();

    juce::String num, unit;
    splitNumeric (formatter != nullptr ? formatter (slider.getValue())
                                       : juce::String (slider.getValue(), 1) + suffix, num, unit);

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
    auto b = getLocalBounds();

    juce::String text;
    if (formatter != nullptr)
        text = formatter (slider.getValue());
    else
        text = juce::String (slider.getValue(), 1) + suffix;

    const auto nameText = name.toUpperCase();

    if (labelBelow)
    {
        auto line = b.removeFromBottom (juce::roundToInt (getHeight() * 0.19f));

        const float nameSize  = 9.5f;
        const float valueSize = 11.0f;
        const float gap = juce::jmax (4.0f, getWidth() * 0.02f);

        auto nameFont  = k4ui::font::label (nameSize);
        auto valueFont = k4ui::font::value (valueSize);

        juce::String num, unit;
        splitNumeric (text, num, unit);

        const float wn = nameFont.getStringWidthFloat (nameText);
        const float wnum = valueFont.getStringWidthFloat (num);
        const float wunit = valueFont.getStringWidthFloat (unit);

        // reserve a fixed box for the digits and right-align inside it
        const float numBox = juce::jmax (wnum, 24.0f);
        const float x = line.getCentreX() - (wn + gap + numBox + wunit) * 0.5f;

        // fixed-width capsule: the box never changes size with the value
        auto pill = juce::Rectangle<float> (2.0f, line.getY() + 1.0f,
                                            (float) getWidth() - 4.0f,
                                            line.getHeight() - 2.0f);
        g.setColour (juce::Colour (0xff07080b).withAlpha (0.55f));
        g.fillRoundedRectangle (pill, pill.getHeight() * 0.5f);
        g.setColour (juce::Colours::white.withAlpha (0.05f));
        g.drawRoundedRectangle (pill, pill.getHeight() * 0.5f, 1.0f);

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

    g.setColour (k4ui::colour::textDim);
    g.setFont (k4ui::font::label (8.5f));
    g.drawFittedText (nameText, b.removeFromTop (juce::roundToInt (getHeight() * 0.17f)),
                      juce::Justification::centred, 1);

    auto valueArea = getLocalBounds().removeFromBottom (juce::roundToInt (getHeight() * 0.22f));
    juce::String num, unit;
    splitNumeric (text, num, unit);

    auto valueFont = k4ui::font::value (10.0f);
    g.setFont (valueFont);
    const float wnum = valueFont.getStringWidthFloat (num);
    const float wunit = valueFont.getStringWidthFloat (unit);
    const int x = juce::roundToInt (valueArea.getCentreX() - (wnum + wunit) * 0.5f);

    numericRect = { x, valueArea.getY(), (int) std::ceil (wnum) + 2, valueArea.getHeight() };

    g.setColour (accent.withAlpha (0.92f));
    if (! editing)
        g.drawText (num, numericRect, juce::Justification::centredLeft, false);

    if (unit.isNotEmpty())
        g.drawText (unit, numericRect.getRight(), valueArea.getY(),
                    (int) std::ceil (wunit) + 2, valueArea.getHeight(),
                    juce::Justification::centredLeft, false);
}

} // namespace k4ui
