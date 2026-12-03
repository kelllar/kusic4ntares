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

    void setValueFormatter (std::function<juce::String (double)> fn);
    void setAccent (juce::Colour c);
    void setTooltipText (const juce::String& t);
    void setDefaultValue (double v);

    /** Converts a typed display value into the slider's own units. */
    void setEntryTransform (std::function<double (double)> fn) { entryTransform = std::move (fn); }

    /** Auto-Tune style: name and value on one line under the knob. */
    void setLabelBelow (bool shouldBeBelow);

private:
    juce::Rectangle<int> valueBand() const;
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
    double defaultValue = 0.0;
    std::function<double (double)> entryTransform;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Knob)
};

} // namespace k4ui
