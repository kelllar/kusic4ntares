#pragma once

#include <JuceHeader.h>
#include "ui/Theme.h"

namespace k4ui
{

/** A labelled rotary control with a name above and a live value below. */
class Knob : public juce::Component
{
public:
    Knob (const juce::String& name, const juce::String& suffix = {});

    juce::Slider& getSlider() noexcept { return slider; }
    bool isEditingValue() const noexcept { return editing; }
    static bool anyEditing() noexcept { return activeEditors() > 0; }

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;

    void setValueFormatter (std::function<juce::String (double)> fn);
    void setAccent (juce::Colour c);
    void setTooltipText (const juce::String& t);
    void setDefaultValue (double v);

    /** Converts a typed display value into the slider's own units. */
    void setEntryTransform (std::function<double (double)> fn) { entryTransform = std::move (fn); }

    /** Auto-Tune style: name and value on one line under the knob. */
    void setLabelBelow (bool shouldBeBelow);

    /** MetaTune style: value above the dial, name below. */
    void setValueFirst (bool v) { valueFirst = v; repaint(); }

    /** MetaTune dial: value and name inside the face, tick ring, segmented arc. */
    void setMetaStyle (bool noArc = false);

    /** Draw the name/value capsule behind the below-dial label. */
    void setLabelPill (bool shouldDraw) { labelPill = shouldDraw; repaint(); }

    /** Re-reads the current value into the dial's internal text. */
    void refreshDisplay();

    /** Maps the slider value to the dial's 0..1 arc fraction. */
    void setArcTransform (std::function<float (double)> fn) { arcTransform = std::move (fn); refreshDisplay(); }

    /** Bipolar knobs centre the arc at zero and sweep left/right. */
    void setBipolar (bool shouldBeBipolar)
    {
        bipolar = shouldBeBipolar;
        slider.getProperties().set ("k4_bipolar", bipolar);
        repaint();
    }

    /** Optional thin gauge arc drawn inside a Meta dial. */
    void setMetaGauge (std::function<float()> fn) { gaugeSource = std::move (fn); refreshDisplay(); }

    /** Scales the name and value type together with the control. */
    void setTextScale (float s) { textScale = s; repaint(); }

    /** Fractions of the cell reserved for the name and the value. Larger dials
        need tighter bands; the text uses the same fractions as the dial. */
    void setDialBands (float top, float bottom);

private:
    juce::Rectangle<int> valueBand() const;
    float currentValueSize() const;
    juce::Rectangle<int> numericRect;
    static int& activeEditors() { static int n = 0; return n; }
    void beginValueEdit();
    void commitValueEdit (bool apply);
    bool editing = false;

    juce::String name, suffix;
    juce::Slider slider;
    juce::TextEditor editor;
    std::function<juce::String (double)> formatter;
    juce::Colour accent { k4ui::colour::cyan };
    bool labelBelow = false;
    bool valueFirst = false;
    bool metaStyle = false;
    bool labelPill = true;
    bool metaNoArc = false;
    bool bipolar = false;
    float textScale = 1.0f;
    float bandTop = 0.15f, bandBottom = 0.20f;
    double defaultValue = 0.0;
    std::function<double (double)> entryTransform;
    std::function<float (double)> arcTransform;
    std::function<float()> gaugeSource;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Knob)
};

} // namespace k4ui
