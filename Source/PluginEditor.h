#pragma once

#include <JuceHeader.h>
#include "PluginProcessor.h"
#include "ui/LookAndFeel.h"
#include "ui/Knob.h"
#include "ui/PitchScope.h"
#include "ui/NoteKeyboard.h"
#include "ui/HoldButton.h"
#include "ui/Orb.h"
#include "ui/MetaKeyboard.h"
#include "ui/MetaControls.h"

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

    /** Runs one editor timer tick synchronously (used by the self-test). */
    void tickForTest() { tick(); }

    // ---- interface selection --------------------------------------------
    // 0 = ARTIST, 1 = PRO, 2 = META (first slice).
    int getUiMode() const noexcept { return uiMode; }
    void setUiMode (int mode);

    // ---- HOLD ------------------------------------------------------------
    // The reference freezes the pitch display and the detected-pitch readout
    // while the word HOLD is held down; it is a momentary display hold, not an
    // audio freeze and not a parameter.
    bool isHolding() const noexcept { return holdActive; }
    double displayedCents() const noexcept { return holdActive ? heldCents : displayCents; }
    k4::EngineTelemetry displayTelemetry() const;
    k4ui::HoldButton& getHoldButton() noexcept { return holdButton; }
    k4ui::Knob& getRetuneKnobForTest() noexcept { return retuneKnob; }
    k4ui::Knob& getTransposeKnobForTest() noexcept { return transposeKnob; }
    k4ui::Knob& getVibratoKnobForTest() noexcept { return vibratoKnob; }
    juce::TextButton& getNoteSwapForTest() noexcept { return noteSwap; }
    juce::Slider& getMetaReferenceForTest() noexcept { return metaReference; }
    bool isShowingInputNotes() const noexcept { return showInputNotes; }

    // ---- Meta controls (self-test hooks) ---------------------------------
    k4ui::MetaKeyboard& getMetaKeyboardForTest() noexcept { return metaKeyboard; }
    k4ui::ChoiceSegments& getStabilizerForTest() noexcept { return stabilizerSegments; }
    k4ui::BoolSwitch& getLowLatencyForTest() noexcept { return lowLatencySwitch; }
    juce::TextButton& getMetaMajorHoldForTest() noexcept { return metaMajorHold; }
    juce::TextButton& getMetaMinorHoldForTest() noexcept { return metaMinorHold; }

private:
    void timerCallback() override;
    void tick();
    void refreshPresetBox();
    void showSavePresetDialog();
    void savePresetWithName (const juce::String& name);
    void showSecondary (int mode);   // 0 = note grid, 1 = scope, 2 = more
    void setEngine (bool meta, bool restoreValues = true);
    void applyTuneMode (bool restoreValues = false);
    void paintBackground (juce::Graphics&);
    void paintCentreMeter (juce::Graphics&, juce::Point<float> centre, float radius);
    void paintArtist (juce::Graphics&);
    void resizedArtist();
    void paintMeta (juce::Graphics&);
    void resizedMeta();
    void updateUiVisibility();

    Kusic4ntaresAudioProcessor& processor;
    k4ui::LookAndFeel lnf;

    k4ui::PitchScope scope;
    k4ui::NoteKeyboard keyboard;
    k4ui::HoldButton holdButton;

    // ---- MetaTune editor -------------------------------------------------
    k4ui::Orb orb;
    k4ui::Knob metaSpeedKnob   { "Speed", " ms" };
    k4ui::Knob metaAmountKnob  { "Amount", "%" };
    k4ui::Knob metaSustainKnob { "Sustain", "%" };
    k4ui::ChoiceSegments stabilizerSegments { processor, pid::noteStabilizer,
                                              { "None", "Short", "Mid", "Long" } };
    k4ui::BoolSwitch lowLatencySwitch { processor, pid::lowLatency, "Low Latency" };
    k4ui::HeatStrip heatInput, heatOutput;
    k4ui::NoteHistory noteHistory, noteHistoryInput;
    int lastHistoryNote = -1, lastInputHistoryNote = -1;
    bool showInputNotes = false;
    juce::Slider metaReference;
    juce::TextButton heatEye { "Eye" }, noteEye { "Eye" }, heatSwap { "Swap" }, noteSwap { "Swap" };
    bool showHeat = true, showNotes = true;
    std::array<std::uint32_t, 3> metaMaskSignature { 0, 0, 0 };
    int metaKeySignature = -1, metaScaleSignature = -1;
    juce::TextButton metaNoteBtn { "Note" }, metaMajorBtn { "Major" }, metaMinorBtn { "Minor" };
    juce::TextButton metaMajorHold { "Hold" }, metaMinorHold { "Hold" };
    k4ui::MetaKeyboard metaKeyboard { processor };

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
    k4ui::Knob referenceKnob  { "Reference", " Hz" };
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

    int uiMode = 1;
    int interfaceBeforeMeta = 1;   // layout to return to when MetaTune is left
    juce::ComboBox interfaceBox, engineBox;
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
    juce::TextButton scopeTab { "SCOPE" };
    juce::TextButton latchButton { "LATCH" };
    juce::TextButton momentaryButton { "MOMENTARY" };
    juce::TextButton moreTab { "ADVANCED" };

    juce::TextButton bypassButton { "BYPASS" };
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
    double savedMetaSpeed = 30.0;
    bool lastHardLock = false;
    double savedAutoSpeed = 30.0;
    int lastTuneMode = -1;
    bool syncingEngine = false;   // guard: engine change is moving the screen
    bool updatingRetune = false;
    bool meterPrimed = false;
    bool holdActive = false;
    k4::EngineTelemetry heldTelemetry;
    double heldCents = 0.0;
    juce::String statusBeforeHold;
    void setHold (bool shouldHold);

    // ---- undo / redo ------------------------------------------------------
    std::vector<juce::MemoryBlock> undoStack, redoStack;
    juce::MemoryBlock lastSnapshot;
    juce::uint32 pendingSince = 0;
    juce::uint32 lastUndoPoll = 0;
    void captureSnapshot();
    void undo();
    void redo();

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Kusic4ntaresAudioProcessorEditor)
};
