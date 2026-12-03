#pragma once

#include <JuceHeader.h>
#include "KeyFinderProcessor.h"
#include "ui/LookAndFeel.h"
#include "ui/Theme.h"
#include "ui/Knob.h"

//==============================================================================
class KeyFinderEditor : public juce::AudioProcessorEditor,
                        public juce::FileDragAndDropTarget,
                        private juce::Timer
{
public:
    explicit KeyFinderEditor (KeyFinderProcessor&);
    ~KeyFinderEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    bool isInterestedInFileDrag (const juce::StringArray& files) override;
    void fileDragEnter (const juce::StringArray& files, int x, int y) override;
    void fileDragExit (const juce::StringArray& files) override;
    void filesDropped (const juce::StringArray& files, int x, int y) override;

private:
    void timerCallback() override;
    void applyLockedKey();
    void copyKeyToClipboard();
    void openFileChooser();
    void syncFromResult();
    void refreshBpmButtons();
    void paintKeyCard (juce::Graphics&, juce::Rectangle<int>);
    void paintBpmCard (juce::Graphics&, juce::Rectangle<int>);
    void paintChroma (juce::Graphics&, juce::Rectangle<int>);
    void paintFileStrip (juce::Graphics&, juce::Rectangle<int>);

    KeyFinderProcessor& processor;
    k4ui::LookAndFeel lnf;

    juce::ComboBox keyBox, modeBox;
    juce::TextButton lockButton { "LOCK" };
    juce::TextButton copyButton { "COPY" };
    juce::TextButton resetButton { "RESET" };
    juce::TextButton sendButton { "SEND TO AUTO-TUNE" };
    juce::TextButton loadButton { "LOAD FILE" };
    juce::TextButton liveButton { "LIVE" };
    juce::TextButton halfButton { "1/2" };
    juce::TextButton onePointFiveButton { "1.5x" };
    juce::TextButton doubleButton { "2x" };
    k4ui::Knob referenceKnob { "Reference", " Hz" };

    std::unique_ptr<juce::FileChooser> chooser;

    juce::OwnedArray<juce::AudioProcessorValueTreeState::ComboBoxAttachment> comboAttachments;
    juce::OwnedArray<juce::AudioProcessorValueTreeState::ButtonAttachment> buttonAttachments;
    juce::OwnedArray<juce::AudioProcessorValueTreeState::SliderAttachment> sliderAttachments;

    juce::TooltipWindow tooltipWindow { this, 650 };

    k4::KeyDetector::Result result;
    bool updatingCombos = false;
    bool applyingLock = false;
    bool dragHighlight = false;

    // repaint only when the picture actually changes
    int   lastRoot = -1;
    bool  lastMinor = false;
    bool  lastReady = false;
    bool  lastLocked = false;
    int   lastBpmShown = -1;
    int   lastConfShown = -1;
    int   lastProgressShown = -1;
    int   errorTicks = 0;
    juce::String lastStatus, lastSource, lastTransfer;
    float lastChroma[12] = {};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (KeyFinderEditor)
};
