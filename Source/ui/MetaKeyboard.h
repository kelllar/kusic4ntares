#pragma once

#include <JuceHeader.h>
#include "PluginProcessor.h"
#include "ui/Theme.h"

namespace k4ui
{

/** MetaTune's one-octave note selector.

    Twelve large keys, labels at the top, violet tint. A click toggles that
    pitch class (Octave Sync); Hold latches change the key instead.
*/
class MetaKeyboard : public juce::Component,
                     public juce::SettableTooltipClient
{
public:
    explicit MetaKeyboard (Kusic4ntaresAudioProcessor&);

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;

    std::function<void (int pitchClass)> onKeyClicked;

    void setAccent (juce::Colour c) { accent = c; repaint(); }
    void setTargetNote (int midiNote);

private:
    int keyAt (juce::Point<int>) const;
    juce::Rectangle<float> whiteKeyRect (int whiteIndex) const;
    juce::Rectangle<float> blackKeyRect (int blackIndex) const;

    Kusic4ntaresAudioProcessor& processor;
    juce::Colour accent { k4ui::colour::metaAccent };
    int targetPc = -1;
    int hoveredPc = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MetaKeyboard)
};

} // namespace k4ui
