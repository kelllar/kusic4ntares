#pragma once

#include <JuceHeader.h>
#include "PluginProcessor.h"
#include "ui/LookAndFeel.h"
#include "ui/Knob.h"
#include "ui/PitchScope.h"
#include "ui/NoteKeyboard.h"

class Kusic4ntaresAudioProcessorEditor : public juce::AudioProcessorEditor,
                                         public juce::KeyListener,
                                         private juce::Timer
{
public:
    explicit Kusic4ntaresAudioProcessorEditor (Kusic4ntaresAudioProcessor&);
    ~Kusic4ntaresAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    bool keyPressed (const juce::KeyPress&) override;
    bool keyPressed (const juce::KeyPress&, juce::Component*) override;
    void parentHierarchyChanged() override;

    /** Used by the offscreen renderer to capture the secondary tabs. */
    void setSecondaryTab (int mode) { showSecondary (mode); }

private:
    void timerCallback() override;
    void refreshPresetBox();
    void showSavePresetDialog();
    void savePresetWithName (const juce::String& name);
    void showSecondary (int mode);   // 0 = note grid, 1 = scope, 2 = more
    void applyTuneMode();

    Kusic4ntaresAudioProcessor& processor;
    k4ui::LookAndFeel lnf;

    k4ui::PitchScope scope;
    k4ui::NoteKeyboard keyboard;

    // Tuning
    k4ui::Knob retuneKnob     { "Retune Speed", " ms" };
    k4ui::Knob humanizeKnob   { "Humanize", "%" };
    k4ui::Knob flexKnob       { "Flex-Tune", "%" };
    k4ui::Knob strengthKnob   { "Amount", "%" };
    k4ui::Knob inputKnob      { "Input", " dB" };
    k4ui::Knob outputKnob     { "Output", " dB" };

    // Character
    k4ui::Knob transposeKnob  { "Transpose", " st" };
    k4ui::Knob formantKnob    { "Formant", " st" };
    k4ui::Knob vibratoKnob    { "Natural Vibrato", "%" };

    // Input
    k4ui::Knob referenceKnob  { "Detune", " Hz" };
    k4ui::Knob trackingKnob   { "Tracking", "%" };

    // Key & scale
    k4ui::Knob customLowKnob  { "Low Limit", " Hz" };
    k4ui::Knob customHighKnob { "High Limit", " Hz" };

    // Vibrato FX
    k4ui::Knob vibRateKnob      { "Rate", " Hz" };
    k4ui::Knob vibDepthKnob     { "Pitch Amt", " ct" };
    k4ui::Knob vibDelayKnob     { "Onset Delay", " ms" };
    k4ui::Knob vibAttackKnob    { "Onset Rate", " ms" };
    k4ui::Knob vibVariationKnob { "Variation", "%" };
    k4ui::Knob vibAmpKnob       { "Amplitude Amt", "%" };
    k4ui::Knob vibTimbreKnob    { "Formant Amt", "%" };

    // Harmony
    k4ui::Knob harmony1Knob { "Interval 1", " st" };
    k4ui::Knob harmony2Knob { "Interval 2", " st" };
    k4ui::Knob harmonyLevelKnob { "Level", "%" };

    juce::ComboBox presetBox, keyBox, scaleBox, rangeBox, shapeBox, latencyBox;
    juce::Slider throatSlider;
    juce::TextButton saveButton { "SAVE" };
    juce::TextButton prevPreset { "<" };
    juce::TextButton nextPreset { ">" };
    juce::TextButton autoRangeButton { "AUTO" };
    juce::TextButton undoButton { "UNDO" };
    juce::TextButton redoButton { "REDO" };
    juce::TextButton abButton { "A/B" };
    juce::TextButton resetButton { "RESET" };
    juce::TextButton favButton { "FAV" };
    juce::TextButton drawButton { "DRAW" };
    juce::TextButton clearCurveButton { "CLR" };
    juce::TextButton setMajorBtn { "SET MAJOR" };
    juce::TextButton setMinorBtn { "SET MINOR" };
    juce::TextButton setAllBtn { "SET ALL" };
    juce::TextButton bypassAllBtn { "BYPASS ALL" };
    juce::TextButton removeAllBtn { "REMOVE ALL" };
    juce::TextButton targetNotesBtn { "TARGET NOTES" };
    juce::TextButton learnScaleBtn { "LEARN SCALE" };
    juce::TextButton gridTab { "EDIT" };
    juce::TextButton scopeTab { "SCOPE" };
    juce::TextButton latchButton { "LATCH" };
    juce::TextButton momentaryButton { "MOMENTARY" };
    juce::TextButton moreTab { "ADVANCED" };

    juce::TextButton bypassButton { "BYPASS" };
    juce::TextButton autoTuneBtn { "AUTO-TUNE" };
    juce::TextButton metaBtn { "META" };
    juce::ToggleButton vibPreserveButton { "PRESERVE" };
    juce::TextButton midiButton { "MIDI" };
    juce::ToggleButton vibFxButton { "ON" };
    juce::TextButton classicButton { "CLASSIC" };
    juce::TextButton formatButton { "FORMAT" };
    juce::TextButton linkButton { "LINK" };
    juce::TextButton forceButton { "FORCE" };
    juce::TextButton octaveSyncButton { "ALL OCTAVES" };
    juce::TextButton harmonyOnButton { "HARMONY" };
    juce::TextButton harmonyTwoButton { "2 VOICES" };

    juce::OwnedArray<juce::AudioProcessorValueTreeState::SliderAttachment> sliderAttachments;
    juce::OwnedArray<juce::AudioProcessorValueTreeState::ComboBoxAttachment> comboAttachments;
    juce::OwnedArray<juce::AudioProcessorValueTreeState::ButtonAttachment> buttonAttachments;

    juce::TooltipWindow tooltipWindow { this, 650 };
    juce::String statusText { "READY" };
    juce::Time autoDetectStart;
    double latencyMs = 0.0;
    int viewMode = 0;
    bool momentary = false;
    bool lastVoiced = false;
    int lastTargetNote = -1;
    double lastCents = 1.0e9;
    double displayCents = 0.0;
    double savedMetaSpeed = 0.0;
    int lastTuneMode = -1;
    bool updatingRetune = false;
    bool meterPrimed = false;

    // ---- undo / redo ------------------------------------------------------
    std::vector<juce::MemoryBlock> undoStack, redoStack;
    juce::MemoryBlock lastSnapshot;
    juce::uint32 pendingSince = 0;
    void captureSnapshot();
    void undo();
    void redo();

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Kusic4ntaresAudioProcessorEditor)
};
