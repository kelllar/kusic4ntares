#pragma once

#include <JuceHeader.h>
#include "KeyFinderProcessor.h"
#include "ui/LookAndFeel.h"
#include "ui/Theme.h"
#include "ui/Knob.h"

//==============================================================================
class KeyFinderEditor : public juce::AudioProcessorEditor,
                        private juce::Timer
{
public:
    explicit KeyFinderEditor (KeyFinderProcessor&);
    ~KeyFinderEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void applyLockedKey();
    void copyKeyToClipboard();

    KeyFinderProcessor& processor;
    k4ui::LookAndFeel lnf;

    juce::ComboBox keyBox, modeBox;
    juce::TextButton lockButton { "LOCK" };
    juce::TextButton copyButton { "COPY" };
    juce::TextButton resetButton { "RESET" };
    juce::TextButton sendButton { "SEND TO PITCH" };
    k4ui::Knob referenceKnob { "Reference", " Hz" };

    juce::OwnedArray<juce::AudioProcessorValueTreeState::ComboBoxAttachment> comboAttachments;
    juce::OwnedArray<juce::AudioProcessorValueTreeState::ButtonAttachment> buttonAttachments;
    juce::OwnedArray<juce::AudioProcessorValueTreeState::SliderAttachment> sliderAttachments;

    juce::TooltipWindow tooltipWindow { this, 650 };

    k4::KeyDetector::Result result;
    bool updatingCombos = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (KeyFinderEditor)
};
