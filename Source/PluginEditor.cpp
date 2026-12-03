#include "PluginEditor.h"

using namespace juce;

namespace
{
    constexpr float designWidth  = 1280.0f;
    constexpr float designHeight = 1000.0f;

    const char* const kNoteNames[12] = { "C","C#","D","D#","E","F","F#","G","G#","A","A#","B" };
}

//==============================================================================
Kusic4ntaresAudioProcessorEditor::Kusic4ntaresAudioProcessorEditor (Kusic4ntaresAudioProcessor& p)
    : AudioProcessorEditor (&p), processor (p), scope (p), keyboard (p)
{
    setLookAndFeel (&lnf);

    addAndMakeVisible (scope);
    addAndMakeVisible (keyboard);

    // ---- knobs -----------------------------------------------------------
    struct KnobSpec
    {
        k4ui::Knob* knob;
        const char* id;
        std::function<String (double)> format;
        const char* tip;
        bool attach = true;
    };

    const std::vector<KnobSpec> specs =
    {
        { &retuneKnob, pid::retune,
          [this] (double sliderValue)
          {
              const double v = 100.0 - sliderValue;
              const bool meta = processor.apvts.getRawParameterValue (pid::tuneMode)->load() > 0.5f;
              if (! meta) return String (juce::jmax (0.0, v), 0);
              if (v < 0.0) return String (v, 0);
              return (v > 0.0 ? "+" : "") + String (v, 0);
          },
          "Retune Speed. Auto-Tune: 0-100. Meta: down to -3 for hard lock.", false },
        { &humanizeKnob, pid::humanize, [] (double v) { return String (v, 0); },
          "Slows the retune on the sustained part of long notes." },
        { &flexKnob, pid::flex, [] (double v) { return String (v, 0); },
          "Leaves a zone around each note untouched." },
        { &strengthKnob, pid::strength, [] (double v) { return String (v, 0) + "%"; },
          "Blend between the original pitch and full correction." },
        { &inputKnob, pid::inputGain,
          [] (double v) { return (v > 0 ? "+" : "") + String (v, 1) + " dB"; },
          "Input trim before the detector." },
        { &outputKnob, pid::output,
          [] (double v) { return (v > 0 ? "+" : "") + String (v, 1) + " dB"; },
          "Output level after the mix." },
        { &transposeKnob, pid::transpose,
          [] (double v) { return (v > 0 ? "+" : "") + String (v, 0) + " st"; },
          "Shift the corrected vocal by up to 12 semitones." },
        { &formantKnob, pid::formant,
          [] (double v) { return (v > 0 ? "+" : "") + String (v, 0) + " st"; },
          "Shift the resonant structure independently of the pitch." },
        { &vibratoKnob, pid::vibratoAmount,
          [] (double v) { return (v > 0 ? "+" : "") + String (v, 0); },
          "Cut or boost the singer's own vibrato." },
        { &referenceKnob, pid::referenceHz,
          [] (double v) { return String (v, 1); },
          "Reference tuning for A4 (415-466 Hz)." },
        { &trackingKnob, pid::tracking, [] (double v) { return String (v, 0); },
          "How choosy the pitch detector is." },
        { &customLowKnob, pid::customMinHz, [] (double v) { return String (v, 0); },
          "Lowest note the detector accepts in Custom range." },
        { &customHighKnob, pid::customMaxHz, [] (double v) { return String (v, 0); },
          "Highest note the detector accepts in Custom range." },
        { &vibRateKnob, pid::vibFxRate, [] (double v) { return String (v, 0); },
          "Speed of the synthesised vibrato." },
        { &vibDepthKnob, pid::vibFxDepth, [] (double v) { return String (v, 0); },
          "Pitch depth of the synthesised vibrato." },
        { &vibDelayKnob, pid::vibFxDelay, [] (double v) { return String (v, 0); },
          "Delay before the synthesised vibrato starts." },
        { &vibAttackKnob, pid::vibFxAttack, [] (double v) { return String (v, 0); },
          "How quickly the synthesised vibrato fades in." },
        { &vibVariationKnob, pid::vibFxVariation, [] (double v) { return String (v, 0); },
          "Random drift on rate and depth." },
        { &vibAmpKnob, pid::vibFxAmpDepth, [] (double v) { return String (v, 0); },
          "Amplitude tremolo depth." },
        { &vibTimbreKnob, pid::vibFxTimbreDepth, [] (double v) { return String (v, 0); },
          "Timbre wobble depth." },
        { &harmony1Knob, pid::harmony1,
          [] (double v) { return (v > 0 ? "+" : "") + String (v, 0); },
          "First harmony interval in semitones." },
        { &harmony2Knob, pid::harmony2,
          [] (double v) { return (v > 0 ? "+" : "") + String (v, 0); },
          "Second harmony interval." },
        { &harmonyLevelKnob, pid::harmonyLevel, [] (double v) { return String (v, 0); },
          "Harmony level." },
    };

    for (const auto& spec : specs)
    {
        addAndMakeVisible (*spec.knob);
        spec.knob->setValueFormatter (spec.format);
        spec.knob->setTooltipText (spec.tip);
        if (spec.attach)
            sliderAttachments.add (new AudioProcessorValueTreeState::SliderAttachment (
                processor.apvts, spec.id, spec.knob->getSlider()));

        if (auto* param = processor.apvts.getParameter (spec.id))
            spec.knob->setDefaultValue (
                param->getNormalisableRange().convertFrom0to1 (param->getDefaultValue()));
    }

    // ---- parameter-appropriate increments ------------------------------
    // Whole-number controls step by 1; only gain and reference tuning keep a
    // decimal, so the display never shows precision the parameter cannot hold.
    {
        struct StepSpec { const char* id; double step; };
        const StepSpec decimalSteps[] =
        {
            { pid::inputGain,   0.1 },
            { pid::output,      0.1 },
            { pid::referenceHz, 0.1 },
            { pid::vibFxRate,   0.1 }
        };

        for (const auto& spec : specs)
        {
            double step = 1.0;
            for (const auto& st : decimalSteps)
                if (juce::String (spec.id) == st.id) step = st.step;

            auto& sl = spec.knob->getSlider();
            sl.setRange (sl.getMinimum(), sl.getMaximum(), step);
        }

        throatSlider.setRange (0.0, 100.0, 1.0);
    }

    // ---- retune speed: inverted so 0 (hardest) is at the top ------------
    {
        auto& s = retuneKnob.getSlider();
        s.setRange (0.0, 100.0, 1.0);
        s.setValue (100.0 - processor.apvts.getRawParameterValue (pid::retune)->load(),
                    juce::dontSendNotification);
        retuneKnob.setDefaultValue (100.0 - 30.0);
        retuneKnob.setEntryTransform ([] (double typed) { return 100.0 - typed; });

        s.onValueChange = [this]
        {
            if (updatingRetune) return;
            const double param = 100.0 - retuneKnob.getSlider().getValue();
            if (auto* p = processor.apvts.getParameter (pid::retune))
                p->setValueNotifyingHost (p->getNormalisableRange().convertTo0to1 ((float) param));
        };
    }

    // ---- throat: horizontal slider, as in the reference ------------------
    throatSlider.setSliderStyle (juce::Slider::LinearHorizontal);
    throatSlider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    throatSlider.setTooltip ("Throat: how strongly the vocal-tract character is modelled.");
    addAndMakeVisible (throatSlider);
    sliderAttachments.add (new AudioProcessorValueTreeState::SliderAttachment (
        processor.apvts, pid::formantAmount, throatSlider));

    // ---- combos ----------------------------------------------------------
    auto styleCombo = [this] (ComboBox& box, const String& tip)
    {
        addAndMakeVisible (box);
        box.setJustificationType (Justification::centredLeft);
        box.setTooltip (tip);
    };

    styleCombo (presetBox, "Factory and user presets.");
    styleCombo (keyBox, "Root note of the song.");
    styleCombo (scaleBox, "Scale the vocal is tuned to.");
    styleCombo (rangeBox, "Voice type. Sets the detector range and the latency floor.");
    styleCombo (latencyBox, "Latency budget.");
    styleCombo (shapeBox, "Vibrato shape.");

    for (int i = 0; i < 12; ++i)
        keyBox.addItem (k4::notes::nameOf (i), i + 1);
    keyBox.setSelectedId (1, dontSendNotification);
    comboAttachments.add (new AudioProcessorValueTreeState::ComboBoxAttachment (
        processor.apvts, pid::key, keyBox));

    for (int i = 0; i < k4::scales::count(); ++i)
        scaleBox.addItem (k4::scales::table()[i].name, i + 1);
    scaleBox.setSelectedId (2, dontSendNotification);
    comboAttachments.add (new AudioProcessorValueTreeState::ComboBoxAttachment (
        processor.apvts, pid::scale, scaleBox));

    // Vocal ranges are shown highest voice first, like Auto-Tune, while the
    // parameter indices stay in their original order so saved projects keep
    // the range they were saved with.
    {
        static const int order[] =
        {
            k4::ranges::Soprano, k4::ranges::MezzoSoprano, k4::ranges::Alto,
            k4::ranges::Contralto, k4::ranges::LowAlto, k4::ranges::AltoTenor,
            k4::ranges::Tenor, k4::ranges::Baritone, k4::ranges::BaritoneBass,
            k4::ranges::LowMale, k4::ranges::Bass,
            k4::ranges::InstrumentHigh, k4::ranges::InstrumentBass,
            k4::ranges::Custom
        };

        static_assert (sizeof (order) / sizeof (order[0]) == (size_t) k4::ranges::NumRanges,
                       "the vocal range menu must list every range exactly once");

        for (int id : order)
            rangeBox.addItem (k4::ranges::table()[id].name, id + 1);

        rangeBox.onChange = [this]
        {
            const int id = rangeBox.getSelectedId() - 1;
            if (id < 0) return;
            if (auto* p = processor.apvts.getParameter (pid::range))
                p->setValueNotifyingHost (
                    p->getNormalisableRange().convertTo0to1 ((float) id));
        };

        const int current = (int) processor.apvts.getRawParameterValue (pid::range)->load();
        rangeBox.setSelectedId (current + 1, dontSendNotification);
    }

    for (int i = 0; i < k4::latencyModes::count(); ++i)
        latencyBox.addItem (k4::latencyModes::table()[i].name, i + 1);
    latencyBox.setSelectedId (1, dontSendNotification);
    comboAttachments.add (new AudioProcessorValueTreeState::ComboBoxAttachment (
        processor.apvts, pid::latencyMode, latencyBox));

    shapeBox.addItemList ({ "Sine", "Square", "Saw", "Triangle" }, 1);
    shapeBox.setSelectedId (1, dontSendNotification);
    comboAttachments.add (new AudioProcessorValueTreeState::ComboBoxAttachment (
        processor.apvts, pid::vibFxShape, shapeBox));

    // ---- toggles ---------------------------------------------------------
    auto styleToggle = [this] (ToggleButton& b, const String& tip)
    {
        addAndMakeVisible (b);
        b.setColour (ToggleButton::textColourId, k4ui::colour::textDim);
        b.setTooltip (tip);
    };

    styleToggle (vibPreserveButton, "Keep the singer's natural vibrato.");
    styleToggle (vibFxButton, "Enable the synthesised vibrato.");

    auto styleTextToggle = [this] (juce::TextButton& b, const juce::String& tip)
    {
        addAndMakeVisible (b);
        b.setClickingTogglesState (true);
        b.setTooltip (tip);
    };

    styleTextToggle (bypassButton, "Bypass");
    styleTextToggle (autoTuneBtn, "Auto-Tune tuning behaviour");
    styleTextToggle (metaBtn, "Meta: extended hard-lock range down to -3");
    styleTextToggle (classicButton, "Classic character (off = Modern).");
    styleTextToggle (formatButton, "Enable formant (throat) correction.");
    styleTextToggle (midiButton, "Use incoming MIDI notes as pitch targets.");
    styleTextToggle (linkButton, "Move Transpose and Formant together.");
    styleTextToggle (forceButton, "Click a key to pin the output to that note.");
    styleTextToggle (octaveSyncButton, "Apply note edits to that pitch class in every octave.");
    styleTextToggle (harmonyOnButton, "Add harmony voices.");
    styleTextToggle (harmonyTwoButton, "Use two harmony voices.");

    buttonAttachments.add (new AudioProcessorValueTreeState::ButtonAttachment (
        processor.apvts, pid::bypass, bypassButton));
    buttonAttachments.add (new AudioProcessorValueTreeState::ButtonAttachment (
        processor.apvts, pid::vibratoPreserve, vibPreserveButton));
    buttonAttachments.add (new AudioProcessorValueTreeState::ButtonAttachment (
        processor.apvts, pid::midiMode, midiButton));
    buttonAttachments.add (new AudioProcessorValueTreeState::ButtonAttachment (
        processor.apvts, pid::vibFxOn, vibFxButton));
    buttonAttachments.add (new AudioProcessorValueTreeState::ButtonAttachment (
        processor.apvts, pid::formantOn, formatButton));
    buttonAttachments.add (new AudioProcessorValueTreeState::ButtonAttachment (
        processor.apvts, pid::formantLink, linkButton));
    buttonAttachments.add (new AudioProcessorValueTreeState::ButtonAttachment (
        processor.apvts, pid::octaveSync, octaveSyncButton));
    buttonAttachments.add (new AudioProcessorValueTreeState::ButtonAttachment (
        processor.apvts, pid::harmonyOn, harmonyOnButton));
    buttonAttachments.add (new AudioProcessorValueTreeState::ButtonAttachment (
        processor.apvts, pid::harmonyVoices, harmonyTwoButton));

    // ---- buttons ---------------------------------------------------------
    for (auto* b : { &saveButton, &prevPreset, &nextPreset, &autoRangeButton,
                     &abButton, &resetButton, &favButton, &drawButton, &clearCurveButton,
                     &setMajorBtn, &setMinorBtn, &setAllBtn, &bypassAllBtn, &removeAllBtn,
                     &targetNotesBtn, &learnScaleBtn, &gridTab, &scopeTab, &moreTab,
                     &latchButton, &momentaryButton, &undoButton, &redoButton,
                     &autoTuneBtn, &metaBtn })
        addAndMakeVisible (*b);

    autoTuneBtn.onClick = [this]
    {
        if (auto* p = processor.apvts.getParameter (pid::tuneMode))
            p->setValueNotifyingHost (0.0f);
        applyTuneMode();
    };
    metaBtn.onClick = [this]
    {
        if (auto* p = processor.apvts.getParameter (pid::tuneMode))
            p->setValueNotifyingHost (1.0f);
        applyTuneMode();
    };

    undoButton.onClick = [this] { undo(); };
    redoButton.onClick = [this] { redo(); };
    undoButton.setEnabled (false);
    redoButton.setEnabled (false);

    setWantsKeyboardFocus (true);

    retuneKnob.setLabelBelow (true);
    flexKnob.setLabelBelow (true);
    vibratoKnob.setLabelBelow (true);
    humanizeKnob.setLabelBelow (true);

    favButton.onClick = [this]
    {
        processor.toggleFavourite (processor.getCurrentPresetName());
        refreshPresetBox();
    };
    saveButton.onClick = [this] { showSavePresetDialog(); };
    abButton.onClick = [this]
    {
        processor.toggleAB();
        abButton.setButtonText (processor.getActiveSlot() == 0 ? "A/B  A" : "A/B  B");
    };
    resetButton.onClick = [this] { processor.resetAllParameters(); statusText = "RESET"; };

    prevPreset.onClick = [this]
    {
        const auto list = processor.getPresetList();
        if (list.isEmpty()) return;
        int index = processor.getCurrentPresetIndex();
        index = (index <= 0) ? list.size() - 1 : index - 1;
        processor.loadPresetByIndex (index);
    };
    nextPreset.onClick = [this]
    {
        const auto list = processor.getPresetList();
        if (list.isEmpty()) return;
        int index = processor.getCurrentPresetIndex();
        index = (index < 0 || index >= list.size() - 1) ? 0 : index + 1;
        processor.loadPresetByIndex (index);
    };
    presetBox.onChange = [this]
    {
        const int index = presetBox.getSelectedItemIndex();
        if (index >= 0) processor.loadPresetByIndex (index);
    };

    autoRangeButton.onClick = [this]
    {
        if (processor.isRangeAutoDetecting())
        {
            processor.finishRangeAutoDetect();
            autoRangeButton.setButtonText ("AUTO");
            return;
        }
        processor.startRangeAutoDetect();
        autoDetectStart = Time::getCurrentTime();
        autoRangeButton.setButtonText ("...");
        statusText = "LISTENING FOR VOICE TYPE (5 s)";
    };

    // scale / note buttons
    auto setScale = [this] (int scaleId)
    {
        if (auto* p = processor.apvts.getParameter (pid::scale))
            p->setValueNotifyingHost (p->getNormalisableRange().convertTo0to1 ((float) scaleId));
        processor.resetNotesToScale();
        statusText = String ("SCALE: ") + k4::scales::table()[scaleId].name;
    };
    setMajorBtn.onClick = [this, setScale] { setScale ((int) k4::scales::Major); };
    setMinorBtn.onClick = [this, setScale] { setScale ((int) k4::scales::Minor); };
    setAllBtn.onClick = [this]
    {
        for (int note = 24; note < 102; ++note) processor.setNoteAllowed (note, true);
        statusText = "ALL NOTES ENABLED";
    };
    bypassAllBtn.onClick = [this]
    {
        for (int note = 24; note < 102; ++note) processor.setNoteAllowed (note, false);
        statusText = "NO TARGET NOTES";
    };
    removeAllBtn.onClick = [this]
    {
        processor.resetNotesToScale();
        statusText = "CUSTOM SET CLEARED - SCALE RESTORED";
    };
    targetNotesBtn.onClick = [this] { processor.resetNotesToScale(); statusText = "TARGET NOTES = SCALE"; };
    learnScaleBtn.onClick = [this]
    {
        processor.learnScale();
        statusText = "LEARNING KEY FROM AUDIO (3 s)";
    };

    drawButton.setClickingTogglesState (true);
    drawButton.onClick = [this]
    {
        const bool on = drawButton.getToggleState();
        scope.setDrawMode (on);
        if (! on) processor.clearCurve();
        statusText = on ? "GRAPH: DRAG ON THE SCOPE" : "READY";
    };
    clearCurveButton.onClick = [this] { processor.clearCurve(); };
    scope.onDrawPoint = [this] (float midi)
    {
        if (drawButton.getToggleState()) processor.addCurvePoint (midi * 100.0f);
    };

    keyboard.setTooltip ("Click a note to enable or disable it. With FORCE on, click to pin.");
    keyboard.onNoteClicked = [this] (int note)
    {
        if (forceButton.getToggleState())
            processor.setForcedNote (note);
        else
            processor.toggleNote (note,
                processor.apvts.getRawParameterValue (pid::octaveSync)->load() > 0.5f);
    };
    keyboard.onNoteReleased = [this] (int)
    {
        if (momentary && forceButton.getToggleState())
            processor.setForcedNote (-1);
    };

    forceButton.onClick = [this]
    {
        keyboard.setForceMode (forceButton.getToggleState());
        if (! forceButton.getToggleState()) processor.setForcedNote (-1);
    };

    classicButton.onClick = [this]
    {
        const bool classic = classicButton.getToggleState();
        if (auto* p = processor.apvts.getParameter (pid::modernMode))
            p->setValueNotifyingHost (classic ? 0.0f : 1.0f);
    };

    latchButton.onClick = [this]
    {
        momentary = false;
        latchButton.setToggleState (true, dontSendNotification);
        momentaryButton.setToggleState (false, dontSendNotification);
        statusText = "KEYBOARD MODE: LATCH";
    };
    momentaryButton.onClick = [this]
    {
        momentary = true;
        latchButton.setToggleState (false, dontSendNotification);
        momentaryButton.setToggleState (true, dontSendNotification);
        statusText = "KEYBOARD MODE: MOMENTARY";
    };
    latchButton.setToggleState (true, dontSendNotification);

    gridTab.onClick  = [this] { showSecondary (0); };
    scopeTab.onClick = [this] { showSecondary (1); };
    moreTab.onClick  = [this] { showSecondary (2); };
    showSecondary (0);

    refreshPresetBox();
    processor.onPresetChanged = [this] { refreshPresetBox(); };

    setResizable (true, true);
    setResizeLimits (1024, 664, 1920, 1245);
    getConstrainer()->setFixedAspectRatio (designWidth / designHeight);

    // Open at the design size, but never taller or wider than the screen: a
    // 1100 px window does not fit above the Dock on a laptop display.
    float openW = designWidth, openH = designHeight;
    if (auto* display = Desktop::getInstance().getDisplays().getPrimaryDisplay())
    {
        const auto area = display->userArea.toFloat();
        const float fit = jmin (1.0f, jmin ((area.getWidth() - 60.0f) / designWidth,
                                            (area.getHeight() - 60.0f) / designHeight));
        openW = designWidth * fit;
        openH = designHeight * fit;
    }

    setSize (jmax (1024, roundToInt (openW)), jmax (664, roundToInt (openH)));

    startTimerHz (15);
}

Kusic4ntaresAudioProcessorEditor::~Kusic4ntaresAudioProcessorEditor()
{
    processor.onPresetChanged = nullptr;
    setLookAndFeel (nullptr);
}

//==============================================================================
void Kusic4ntaresAudioProcessorEditor::showSecondary (int mode)
{
    viewMode = mode;

    const std::vector<Component*> extra = {
        &inputKnob, &outputKnob, &formantKnob,
        &strengthKnob, &customLowKnob, &customHighKnob,
        &harmony1Knob, &harmony2Knob, &harmonyLevelKnob,
        &latencyBox, &linkButton, &harmonyOnButton, &harmonyTwoButton
    };

    for (auto* c : extra) c->setVisible (mode == 2);
    scope.setVisible (mode == 1);

    // keyboard mode belongs to the keyboard-edit view, like the reference
    latchButton.setVisible (mode == 0);
    momentaryButton.setVisible (mode == 0);

    gridTab.setToggleState (mode == 0, dontSendNotification);
    scopeTab.setToggleState (mode == 1, dontSendNotification);
    moreTab.setToggleState (mode == 2, dontSendNotification);

    repaint();
}

void Kusic4ntaresAudioProcessorEditor::refreshPresetBox()
{
    presetBox.clear (dontSendNotification);

    const auto list = processor.getPresetList();
    const auto favourites = processor.getFavourites();

    for (int i = 0; i < list.size(); ++i)
        presetBox.addItem ((favourites.contains (list[i].name) ? "* " : "") + list[i].name, i + 1);

    const int index = processor.getCurrentPresetIndex();
    if (index >= 0) presetBox.setSelectedItemIndex (index, dontSendNotification);
    else presetBox.setText (processor.getCurrentPresetName(), dontSendNotification);

    favButton.setToggleState (processor.isFavourite (processor.getCurrentPresetName()),
                              dontSendNotification);
}

void Kusic4ntaresAudioProcessorEditor::showSavePresetDialog()
{
    auto* window = new AlertWindow ("Save Preset", "Give this preset a name.",
                                    MessageBoxIconType::NoIcon, this);
    window->addTextEditor ("name", processor.getCurrentPresetName());
    window->addButton ("Save", 1, KeyPress (KeyPress::returnKey));
    window->addButton ("Cancel", 0, KeyPress (KeyPress::escapeKey));

    window->enterModalState (true, ModalCallbackFunction::create (
        [this, window] (int result)
        {
            if (result == 1)
            {
                const auto name = window->getTextEditorContents ("name").trim();
                if (name.isNotEmpty()) savePresetWithName (name);
            }
        }), true);
}

void Kusic4ntaresAudioProcessorEditor::savePresetWithName (const String& name)
{
    processor.saveUserPreset (name);
    refreshPresetBox();
    statusText = "PRESET SAVED: " + name.toUpperCase();
}

//==============================================================================
void Kusic4ntaresAudioProcessorEditor::timerCallback()
{
    const double ms = 1000.0 * (double) processor.getEngine().getLatencySamples()
                      / juce::jmax (1.0, processor.getEngine().getSampleRate());
    if (std::abs (ms - latencyMs) > 0.01) { latencyMs = ms; repaint(); }

    scope.setKeyAndScale ((int) processor.apvts.getRawParameterValue (pid::key)->load(),
                          (int) processor.apvts.getRawParameterValue (pid::scale)->load());

    {
        const int modeNow = (int) processor.apvts.getRawParameterValue (pid::tuneMode)->load();
        if (modeNow != lastTuneMode) applyTuneMode();
    }

    classicButton.setToggleState (
        processor.apvts.getRawParameterValue (pid::modernMode)->load() < 0.5f,
        dontSendNotification);

    {
        const double param = processor.apvts.getRawParameterValue (pid::retune)->load();
        const double want = 100.0 - param;
        if (std::abs (retuneKnob.getSlider().getValue() - want) > 0.005)
        {
            updatingRetune = true;
            retuneKnob.getSlider().setValue (want, juce::dontSendNotification);
            updatingRetune = false;
        }
    }

    const int rangeNow = (int) processor.apvts.getRawParameterValue (pid::range)->load();
    if (rangeBox.getSelectedId() != rangeNow + 1)
        rangeBox.setSelectedId (rangeNow + 1, dontSendNotification);

    if (processor.isRangeAutoDetecting()
        && Time::getCurrentTime() - autoDetectStart > RelativeTime::seconds (5.0))
    {
        const int r = processor.finishRangeAutoDetect();
        autoRangeButton.setButtonText ("AUTO");
        if (r >= 0)
        {
            if (auto* p = processor.apvts.getParameter (pid::range))
                p->setValueNotifyingHost (p->getNormalisableRange().convertTo0to1 ((float) r));
            statusText = String ("VOICE TYPE: ") + k4::ranges::table()[r].name;
        }
        else statusText = "AUTO DETECT: NOT ENOUGH PITCHED MATERIAL";
    }

    if (processor.isLearningScale() && processor.learnedKey() >= 0)
    {
        const int k = processor.learnedKey();
        const int sc = processor.learnedScale();
        if (auto* p = processor.apvts.getParameter (pid::key))
            p->setValueNotifyingHost (p->getNormalisableRange().convertTo0to1 ((float) k));
        if (auto* p = processor.apvts.getParameter (pid::scale))
            p->setValueNotifyingHost (p->getNormalisableRange().convertTo0to1 ((float) sc));
        processor.resetNotesToScale();
        statusText = String ("LEARNED: ") + k4::notes::nameOf (k) + " " + k4::scales::table()[sc].name;
        processor.stopLearningScale();
    }

    captureSnapshot();

    // Only repaint when the displayed telemetry actually changed.
    const auto tel = processor.getTelemetry();
    const double cents = tel.voiced ? ((k4::notes::hzToMidi (tel.detectedHz)
                                        - (double) tel.targetNote) * 100.0) : 0.0;

    // Ease the meter toward the measured offset so it glides instead of
    // stepping at the timer rate. The first reading snaps, so the meter never
    // shows a half-swept value on open.
    if (! meterPrimed) { displayCents = cents; meterPrimed = true; }
    else                displayCents += (cents - displayCents) * 0.30;

    if (tel.voiced != lastVoiced
        || tel.targetNote != lastTargetNote
        || std::abs (cents - lastCents) > 0.05
        || std::abs (displayCents - cents) > 0.10)
    {
        lastVoiced = tel.voiced;
        lastTargetNote = tel.targetNote;
        lastCents = cents;
        repaint();
    }
}

//==============================================================================
void Kusic4ntaresAudioProcessorEditor::applyTuneMode()
{
    const bool meta = processor.apvts.getRawParameterValue (pid::tuneMode)->load() > 0.5f;
    lastTuneMode = meta ? 1 : 0;

    autoTuneBtn.setToggleState (! meta, juce::dontSendNotification);
    metaBtn.setToggleState (meta, juce::dontSendNotification);

    auto& slider = retuneKnob.getSlider();
    const double v = slider.getValue();

    if (meta)
    {
        slider.setRange (0.0, 103.0, 1.0);
        if (v >= 100.0 && savedMetaSpeed < 0.0)
            slider.setValue (100.0 - savedMetaSpeed, juce::sendNotificationSync);
    }
    else
    {
        if (v > 100.0) savedMetaSpeed = 100.0 - v;
        slider.setRange (0.0, 100.0, 1.0);
        if (v > 100.0) slider.setValue (100.0, juce::sendNotificationSync);
    }

    retuneKnob.repaint();
    statusText = meta ? "META MODE" : "AUTO-TUNE MODE";
}

void Kusic4ntaresAudioProcessorEditor::captureSnapshot()
{
    juce::MemoryBlock current;
    processor.getStateInformation (current);

    if (lastSnapshot.getSize() == 0)
    {
        lastSnapshot = current;
        return;
    }

    if (current == lastSnapshot)
    {
        pendingSince = 0;
        return;
    }

    const auto now = juce::Time::getMillisecondCounter();
    if (pendingSince == 0)
    {
        pendingSince = now;
        return;
    }

    // Only commit once the user has stopped moving for a moment, so a knob
    // drag is one undo step rather than sixty.
    if (now - pendingSince < 450)
        return;

    undoStack.push_back (lastSnapshot);
    if (undoStack.size() > 64) undoStack.erase (undoStack.begin());

    redoStack.clear();
    lastSnapshot = current;
    pendingSince = 0;

    undoButton.setEnabled (! undoStack.empty());
    redoButton.setEnabled (! redoStack.empty());
}

void Kusic4ntaresAudioProcessorEditor::undo()
{
    if (undoStack.empty()) return;

    redoStack.push_back (lastSnapshot);
    lastSnapshot = undoStack.back();
    undoStack.pop_back();

    processor.setStateInformation (lastSnapshot.getData(), (int) lastSnapshot.getSize());
    pendingSince = 0;
    statusText = "UNDO";

    undoButton.setEnabled (! undoStack.empty());
    redoButton.setEnabled (! redoStack.empty());
    repaint();
}

void Kusic4ntaresAudioProcessorEditor::redo()
{
    if (redoStack.empty()) return;

    undoStack.push_back (lastSnapshot);
    lastSnapshot = redoStack.back();
    redoStack.pop_back();

    processor.setStateInformation (lastSnapshot.getData(), (int) lastSnapshot.getSize());
    pendingSince = 0;
    statusText = "REDO";

    undoButton.setEnabled (! undoStack.empty());
    redoButton.setEnabled (! redoStack.empty());
    repaint();
}

void Kusic4ntaresAudioProcessorEditor::parentHierarchyChanged()
{
    // Catch Cmd+Z even when a knob or a menu has focus.
    if (auto* top = getTopLevelComponent())
        top->addKeyListener (this);
}

bool Kusic4ntaresAudioProcessorEditor::keyPressed (const juce::KeyPress& key, juce::Component*)
{
    return keyPressed (key);
}

bool Kusic4ntaresAudioProcessorEditor::keyPressed (const juce::KeyPress& key)
{
    // never steal shortcuts while a value is being typed
    if (k4ui::Knob::anyEditing())
        return false;

    if (key.getModifiers().isCommandDown() && key.getKeyCode() == 'Z')
    {
        if (key.getModifiers().isShiftDown()) redo(); else undo();
        return true;
    }

    if (key.getModifiers().isCommandDown() && key.getKeyCode() == 'Y')
    {
        redo();
        return true;
    }

    return false;
}

//==============================================================================
void Kusic4ntaresAudioProcessorEditor::paint (Graphics& g)
{
    auto bounds = getLocalBounds().toFloat();

    juce::ColourGradient bg (Colour (0xff0a0b0e), 0.0f, 0.0f,
                             Colour (0xff101217), 0.0f, bounds.getBottom(), false);
    g.setGradientFill (bg);
    g.fillAll();

    // faint diagonal grain over the whole window
    {
        g.setColour (juce::Colours::white.withAlpha (0.006f));
        for (float x = -bounds.getHeight(); x < bounds.getWidth(); x += 9.0f)
            g.drawLine (x, bounds.getBottom(), x + bounds.getHeight(), 0.0f, 1.0f);
    }

    // muted vignette
    {
        juce::ColourGradient vig (juce::Colours::transparentBlack,
                                  bounds.getCentreX(), bounds.getCentreY() * 0.8f,
                                  juce::Colours::black.withAlpha (0.55f),
                                  bounds.getCentreX(), bounds.getBottom() * 1.15f, true);
        g.setGradientFill (vig);
        g.fillRect (bounds);
    }

    const float sx = bounds.getWidth() / designWidth;
    const float sy = bounds.getHeight() / designHeight;
    auto S = [sx, sy] (Rectangle<int> r)
    {
        return Rectangle<int> (roundToInt (r.getX() * sx), roundToInt (r.getY() * sy),
                               roundToInt (r.getWidth() * sx), roundToInt (r.getHeight() * sy));
    };
    auto P = [sx, sy] (float x, float y) { return Point<float> (x * sx, y * sy); };

    // ---- top bar ---------------------------------------------------------
    // ---- wordmark: stylised "4" mark + "ntares", @kusic above -----------
    {
        auto area = S ({ 14, 8, 210, 72 });

        // @kusic, small, above the mark
        g.setColour (k4ui::colour::primary);
        g.setFont (k4ui::font::logo (10.0f));
        g.drawText ("@kusic", S ({ 48, 6, 130, 14 }), Justification::centredLeft, false);

        // the "4" mark, drawn as a wave-like stroke group
        {
            const float mx = (float) area.getX();
            const float my = (float) area.getY() + 18.0f;

            juce::Path mark;
            mark.startNewSubPath (mx + 24.0f, my + 1.0f);
            mark.quadraticTo (mx + 16.0f, my + 14.0f, mx + 5.0f, my + 23.0f);
            mark.startNewSubPath (mx + 3.0f, my + 23.0f);
            mark.lineTo (mx + 29.0f, my + 23.0f);
            mark.startNewSubPath (mx + 21.0f, my + 6.0f);
            mark.lineTo (mx + 21.0f, my + 33.0f);

            juce::ColourGradient grad (k4ui::colour::primary.brighter (0.25f),
                                       mx, my,
                                       k4ui::colour::primary.darker (0.25f),
                                       mx, my + 30.0f, false);
            g.setGradientFill (grad);
            g.strokePath (mark, juce::PathStrokeType (3.4f, juce::PathStrokeType::curved,
                                                      juce::PathStrokeType::rounded));
        }

        // "ntares", rounded bold, as in the reference
        g.setColour (k4ui::colour::text);
        g.setFont (k4ui::font::logo (25.0f));
        g.drawText ("ntares", S ({ 44, 18, 160, 38 }), Justification::centredLeft, false);
    }

    g.setColour (k4ui::colour::textFaint);
    g.setFont (k4ui::font::label (6.5f));
    g.drawText ("REA TECH", S ({ 48, 58, 130, 10 }), Justification::centredLeft, false);

    g.setColour (k4ui::colour::textFaint);
    g.setFont (k4ui::font::label (7.0f));
    g.drawText ("VIEW",   S ({ 180, 8, 50, 9 }),  Justification::centredLeft, false);
    g.drawText ("INPUT TYPE", S ({ 356, 8, 90, 9 }), Justification::centredLeft, false);
    g.drawText ("KEY",    S ({ 486, 8, 40, 9 }),  Justification::centredLeft, false);
    g.drawText ("SCALE",  S ({ 566, 8, 60, 9 }),  Justification::centredLeft, false);
    g.drawText ("THROAT", S ({ 944, 8, 90, 9 }),  Justification::centredLeft, false);

    g.setColour (k4ui::colour::text);
    g.setFont (k4ui::font::display (14.0f));
    g.drawText ("PITCH CORRECTION", S ({ 700, 8, 160, 20 }), Justification::centred, false);
    g.setColour (k4ui::colour::textFaint);
    g.setFont (k4ui::font::label (7.0f));
    

    g.setColour (k4ui::colour::stroke.withAlpha (0.5f));
    g.drawHorizontalLine (S ({ 0, 92, 0, 0 }).getY(),
                          (float) S ({ 8, 0, 0, 0 }).getX(),
                          (float) S ({ 1272, 0, 0, 0 }).getX());

    // ---- console ---------------------------------------------------------
    auto console = S ({ 8, 96, 1264, 404 });
    k4ui::drawBrushedPanel (g, console.toFloat(), 10.0f, Colour (0xff22242a));

    {
        // inner shadow just under the top edge, and a highlight along it
        juce::Graphics::ScopedSaveState save (g);
        juce::Path clip;
        clip.addRoundedRectangle (console.toFloat(), 10.0f);
        g.reduceClipRegion (clip);

        juce::ColourGradient shade (juce::Colours::black.withAlpha (0.45f),
                                    console.toFloat().getX(), console.toFloat().getY(),
                                    juce::Colours::transparentBlack,
                                    console.toFloat().getX(), console.toFloat().getY() + 26.0f, false);
        g.setGradientFill (shade);
        g.fillRect (console.toFloat().withHeight (26.0f));

        g.setColour (juce::Colours::white.withAlpha (0.07f));
        g.drawHorizontalLine (console.getY() + 1, (float) console.getX() + 6.0f,
                              (float) console.getRight() - 6.0f);
    }

    // three sections with their own shading, split by the diagonal seams
    {
        const auto tl = P (8.0f, 96.0f),   tr = P (1272.0f, 96.0f);
        const auto bl = P (8.0f, 500.0f),  br = P (1272.0f, 500.0f);
        const auto s1t = P (420.0f, 96.0f), s1b = P (380.0f, 500.0f);
        const auto s2t = P (860.0f, 96.0f), s2b = P (900.0f, 500.0f);

        auto quad = [] (Point<float> a, Point<float> b, Point<float> c, Point<float> d)
        {
            juce::Path p;
            p.startNewSubPath (a); p.lineTo (b); p.lineTo (c); p.lineTo (d);
            p.closeSubPath();
            return p;
        };

        juce::Graphics::ScopedSaveState save (g);
        juce::Path clip;
        clip.addRoundedRectangle (console.toFloat(), 10.0f);
        g.reduceClipRegion (clip);

        auto shade = [&] (const juce::Path& area, float alpha, juce::Colour tint)
        {
            juce::ColourGradient grad (tint.withAlpha (alpha),
                                       area.getBounds().getX(), area.getBounds().getY(),
                                       juce::Colours::transparentBlack,
                                       area.getBounds().getX(), area.getBounds().getY() + 160.0f, false);
            g.setGradientFill (grad);
            g.fillPath (area);
        };

        shade (quad (tl, s1t, s1b, bl), 0.30f, juce::Colours::black);
        shade (quad (s2t, tr, br, s2b), 0.30f, juce::Colours::black);
        shade (quad (s1t, s2t, s2b, s1b), 0.06f, juce::Colours::white);
    }

    // two diagonal seams, as in the reference
    {
        const auto a = P (420.0f, 96.0f);
        const auto b = P (380.0f, 500.0f);
        const auto c = P (860.0f, 96.0f);
        const auto d = P (900.0f, 500.0f);

        for (auto* seg : { &a, &b })
            juce::ignoreUnused (seg);

        g.setColour (juce::Colours::black.withAlpha (0.75f));
        g.drawLine ({ a, b }, 2.4f * sx);
        g.drawLine ({ c, d }, 2.4f * sx);
        g.setColour (juce::Colours::white.withAlpha (0.07f));
        g.drawLine ({ a.translated (2.0f, 0.0f), b.translated (2.0f, 0.0f) }, 1.0f);
        g.drawLine ({ c.translated (-2.0f, 0.0f), d.translated (-2.0f, 0.0f) }, 1.0f);
    }

    // ---- centre meter ----------------------------------------------------
    {
        const auto t = processor.getTelemetry();
        const double cents = displayCents;
        const bool inTune = t.voiced && std::abs (cents) < 5.0;

        const auto c = P (640.0f, 298.0f);
        const float r = 145.0f * juce::jmin (sx, sy);
        const float innerR = r * 0.66f;

        // ---- outer bezel -------------------------------------------------
        juce::ColourGradient bezel (Colour (0xff2b3034), c.x, c.y - r,
                                    Colour (0xff0c0f11), c.x, c.y + r, false);
        g.setGradientFill (bezel);
        g.fillEllipse (Rectangle<float> (r * 2.0f, r * 2.0f).withCentre (c));

        g.setColour (juce::Colours::white.withAlpha (0.06f));
        g.drawEllipse (Rectangle<float> (r * 2.0f, r * 2.0f).withCentre (c), 1.2f);

        // ---- tick ring ---------------------------------------------------
        const float a0 = MathConstants<float>::pi * 1.17f;
        const float a1 = MathConstants<float>::pi * 2.83f;

        for (int i = 0; i <= 40; ++i)
        {
            const float a = a0 + (a1 - a0) * (float) i / 40.0f;
            const bool major = (i % 10 == 0);
            const float r1 = r - 5.0f;
            const float r2 = r - (major ? 17.0f : 11.0f);
            g.setColour (major ? Colour (0xff6b757c) : Colour (0xff3a4247));
            g.drawLine (c.x + std::cos (a) * r1, c.y + std::sin (a) * r1,
                        c.x + std::cos (a) * r2, c.y + std::sin (a) * r2,
                        major ? 1.6f : 1.0f);
        }

        // ---- inner sphere -------------------------------------------------
        {
            juce::ColourGradient sphere (Colour (0xff2f6d84), c.x, c.y - innerR,
                                         Colour (0xff0a1a22), c.x, c.y + innerR, false);
            g.setGradientFill (sphere);
            g.fillEllipse (Rectangle<float> (innerR * 2.0f, innerR * 2.0f).withCentre (c));

            juce::ColourGradient halo (k4ui::colour::primary.withAlpha (t.voiced ? 0.26f : 0.12f),
                                       c.x, c.y - innerR * 0.5f,
                                       juce::Colours::transparentBlack,
                                       c.x, c.y + innerR, true);
            g.setGradientFill (halo);
            g.fillEllipse (Rectangle<float> (innerR * 1.7f, innerR * 1.7f).withCentre (c));

            g.setColour (juce::Colours::black.withAlpha (0.45f));
            g.drawEllipse (Rectangle<float> (innerR * 2.0f, innerR * 2.0f).withCentre (c), 2.0f);
        }

        // ---- live arc at the top -----------------------------------------
        {
            const float t01 = (float) juce::jlimit (0.0, 1.0, (cents + 100.0) / 200.0);
            const float ang = a0 + (a1 - a0) * t01;
            const float zero = a0 + (a1 - a0) * 0.5f;
            const float arcR = r - 12.0f;

            juce::Path arc;
            arc.addCentredArc (c.x, c.y, arcR, arcR, 0.0f,
                               juce::jmin (zero, ang), juce::jmax (zero, ang), true);

            g.setColour ((inTune ? k4ui::colour::primary : Colour (0xffe0913f)).withAlpha (0.20f));
            g.strokePath (arc, juce::PathStrokeType (16.0f, juce::PathStrokeType::curved,
                                                     juce::PathStrokeType::rounded));
            g.setColour (inTune ? k4ui::colour::primary : Colour (0xffe0913f));
            g.strokePath (arc, juce::PathStrokeType (9.0f, juce::PathStrokeType::curved,
                                                     juce::PathStrokeType::rounded));
        }

        // ---- note ---------------------------------------------------------
        // The note is optically centred: drawText centres the whole font box,
        // so shift down by the cap-height/descent difference.
        g.setColour (inTune ? Colour (0xffd9fbf7) : Colour (0xffa8e8e4));
        g.setFont (k4ui::font::thin (74.0f * juce::jmin (sx, sy)));
        const String noteName = t.voiced ? String (k4::notes::nameOf (t.targetNote)) : String ("--");
        g.drawText (noteName, Rectangle<float> (c.x - 100.0f, c.y - 44.0f + 8.0f, 200.0f, 88.0f),
                    Justification::centred, false);

        // ---- HOLD pill ----------------------------------------------------
        {
            auto pill = Rectangle<float> (c.x - 34.0f, c.y + r - 26.0f, 68.0f, 18.0f);
            g.setColour (Colour (0xff0d1215).withAlpha (0.92f));
            g.fillRoundedRectangle (pill, 9.0f);
            g.setColour (juce::Colours::white.withAlpha (0.16f));
            g.drawRoundedRectangle (pill, 9.0f, 1.0f);

            g.setColour (k4ui::colour::textDim);
            g.setFont (k4ui::font::label (7.5f));
            g.drawText ("HOLD", pill, Justification::centred, false);
        }

        // ---- scale numbers -------------------------------------------------
        g.setColour (k4ui::colour::textFaint.withAlpha (0.85f));
        g.setFont (k4ui::font::value (8.0f));
        g.drawText ("0",    Rectangle<float> (c.x - 12.0f, c.y - r - 2.0f, 24.0f, 12.0f),
                    Justification::centred, false);
        g.drawText ("-50",  Rectangle<float> (c.x - r - 4.0f, c.y - 7.0f, 34.0f, 12.0f),
                    Justification::centredRight, false);
        g.drawText ("+50",  Rectangle<float> (c.x + r - 30.0f, c.y - 7.0f, 34.0f, 12.0f),
                    Justification::centredLeft, false);
        g.drawText ("-100", Rectangle<float> (c.x - r + 12.0f, c.y + r - 30.0f, 34.0f, 12.0f),
                    Justification::centredLeft, false);
        g.drawText ("+100", Rectangle<float> (c.x + r - 46.0f, c.y + r - 30.0f, 34.0f, 12.0f),
                    Justification::centredRight, false);
    }

    // ---- create vibrato --------------------------------------------------
    auto vib = S ({ 60, 508, 1160, 98 });
    k4ui::drawBrushedPanel (g, vib.toFloat(), 8.0f, Colour (0xff1d1f25));

    g.setColour (k4ui::colour::text);
    g.setFont (k4ui::font::label (8.5f));
    g.drawText ("CREATE VIBRATO", S ({ 540, 512, 200, 12 }), Justification::centred, false);

    // ---- note grid -------------------------------------------------------
    if (viewMode == 0)
    {
        g.setColour (k4ui::colour::textFaint);
        g.setFont (k4ui::font::label (7.5f));
        g.drawText ("KEYBOARD EDIT", S ({ 20, 662, 120, 10 }), Justification::centredLeft, false);

        g.setColour (k4ui::colour::textDim);
        g.setFont (k4ui::font::label (7.0f));
        g.drawText ("KEYBOARD MODE", S ({ 1090, 660, 168, 10 }), Justification::centredRight, false);

        // The selected vocal range, stated in text instead of a stripe on the keys.
        {
            const int rangeIdx = (int) processor.apvts.getRawParameterValue (pid::range)->load();
            float loHz = 0.0f, hiHz = 0.0f;

            if (rangeIdx == k4::ranges::Custom)
            {
                loHz = processor.apvts.getRawParameterValue (pid::customMinHz)->load();
                hiHz = processor.apvts.getRawParameterValue (pid::customMaxHz)->load();
            }
            else
            {
                const auto& vr = k4::ranges::table()[juce::jlimit (0, k4::ranges::count() - 1, rangeIdx)];
                loHz = vr.minF0;
                hiHz = vr.maxF0;
            }

            auto noteName = [] (int n)
            {
                return k4::notes::nameOf (((n % 12) + 12) % 12) + String (n / 12 - 1);
            };

            const int loN = (int) std::ceil (k4::notes::hzToMidi (loHz));
            const int hiN = (int) std::floor (k4::notes::hzToMidi (hiHz));

            g.setColour (k4ui::colour::textFaint);
            g.setFont (k4ui::font::label (7.0f));
            g.drawText ("RANGE  "
                        + String (k4::ranges::table()[juce::jlimit (0, k4::ranges::count() - 1, rangeIdx)].name)
                        + "  " + noteName (loN) + " - " + noteName (hiN),
                        S ({ 20, 740, 400, 10 }), Justification::centredLeft, false);
        }
        g.drawText ("CENTS",  S ({ 20, 670, 120, 10 }), Justification::centredRight, false);
        g.drawText ("BYPASS", S ({ 20, 688, 120, 12 }), Justification::centredRight, false);

        g.setColour (k4ui::colour::textDim);
        g.setFont (k4ui::font::label (7.0f));
        g.drawText ("TARGETING", S ({ 1044, 618, 206, 10 }), Justification::centredRight, false);
        g.drawText ("IGNORES VIBRATO", S ({ 1044, 630, 206, 10 }), Justification::centredRight, false);

        {
            // small waveform glyph, as in the reference
            juce::Path wave;
            const float wx = (float) S ({ 1176, 0, 0, 0 }).getX();
            const float wy = (float) S ({ 0, 642, 0, 0 }).getY();
            for (int i = 0; i <= 40; ++i)
            {
                const float t = (float) i / 40.0f;
                const float yy = wy - std::sin (t * MathConstants<float>::twoPi * 2.0f) * 3.0f * sy;
                if (i == 0) wave.startNewSubPath (wx + t * 40.0f * sx, yy);
                else        wave.lineTo (wx + t * 40.0f * sx, yy);
            }
            g.setColour (k4ui::colour::primary.withAlpha (0.7f));
            g.strokePath (wave, juce::PathStrokeType (1.2f));
        }
        g.drawText ("REMOVE", S ({ 20, 714, 120, 12 }), Justification::centredRight, false);

        const int bypassMask = (int) processor.apvts.getRawParameterValue (pid::bypassMask)->load();

        for (int pc = 0; pc < 12; ++pc)
        {
            const int x = 150 + pc * 77;

            g.setColour (k4ui::colour::text);
            g.setFont (k4ui::font::bold (9.5f));
            g.drawText (kNoteNames[pc], S ({ x, 658, 74, 12 }), Justification::centred, false);

            g.setColour (k4ui::colour::textFaint);
            g.setFont (k4ui::font::value (7.5f));
            g.drawText (String (pc * 100), S ({ x, 670, 74, 10 }), Justification::centred, false);

            const bool enabled  = processor.isPitchClassAllowed (pc);
            const bool bypassed = (bypassMask & (1 << pc)) != 0;

            auto cell = S ({ x + 2, 688, 70, 20 }).toFloat();
            g.setColour (bypassed ? Colour (0xffd99a4e) : Colour (0xff15171c));
            g.fillRoundedRectangle (cell, 2.5f);
            g.setColour (bypassed ? Colour (0xffd99a4e).brighter (0.25f) : Colour (0xff23272f));
            g.drawRoundedRectangle (cell, 2.5f, 1.0f);
            g.setColour (juce::Colours::white.withAlpha (bypassed ? 0.22f : 0.05f));
            g.drawHorizontalLine ((int) cell.getY() + 1, cell.getX() + 3.0f, cell.getRight() - 3.0f);

            auto rcell = S ({ x + 2, 714, 70, 20 }).toFloat();
            g.setColour (! enabled ? Colour (0xffb9bcc4) : Colour (0xff111318));
            g.fillRoundedRectangle (rcell, 2.5f);
            g.setColour (! enabled ? Colour (0xffd6d9df) : Colour (0xff20242b));
            g.drawRoundedRectangle (rcell, 2.5f, 1.0f);
            g.setColour (juce::Colours::white.withAlpha (! enabled ? 0.30f : 0.04f));
            g.drawHorizontalLine ((int) rcell.getY() + 1, rcell.getX() + 3.0f, rcell.getRight() - 3.0f);
        }
    }

    // ---- bottom ----------------------------------------------------------
    g.setColour (k4ui::colour::stroke.withAlpha (0.45f));
    g.drawHorizontalLine (S ({ 0, 918, 0, 0 }).getY(),
                          (float) S ({ 8, 0, 0, 0 }).getX(),
                          (float) S ({ 1272, 0, 0, 0 }).getX());

    auto t = processor.getTelemetry();
    auto info = S ({ 762, 958, 498, 12 });
    g.setColour (k4ui::colour::textFaint);
    g.setFont (k4ui::font::value (9.0f));
    g.drawText ("LATENCY " + String (latencyMs, 1) + " ms", info.removeFromLeft (90),
                Justification::centredLeft, false);
    g.drawText (statusText, info.removeFromLeft (100), Justification::centredLeft, false);
    g.setColour (t.voiced ? k4ui::colour::detected : k4ui::colour::textFaint);
    g.drawText (t.voiced ? "DETECTED " + String (t.detectedHz, 1) + " Hz" : "DETECTED --",
                info.removeFromRight (100), Justification::centredRight, false);

    g.setColour (k4ui::colour::textFaint);
    g.setFont (k4ui::font::label (7.5f));
    g.drawText ("v2.3", S ({ 1180, 980, 80, 10 }), Justification::centredRight, false);
}

//==============================================================================
void Kusic4ntaresAudioProcessorEditor::resized()
{
    auto bounds = getLocalBounds().toFloat();
    const float sx = bounds.getWidth() / designWidth;
    const float sy = bounds.getHeight() / designHeight;
    auto S = [sx, sy] (Rectangle<int> r)
    {
        return Rectangle<int> (roundToInt (r.getX() * sx), roundToInt (r.getY() * sy),
                               roundToInt (r.getWidth() * sx), roundToInt (r.getHeight() * sy));
    };

    k4ui::font::setUiScale (sy);

    // ---- top bar ---------------------------------------------------------
    gridTab.setBounds    (S ({ 180, 20, 50, 24 }));
    scopeTab.setBounds   (S ({ 234, 20, 54, 24 }));
    moreTab.setBounds    (S ({ 292, 20, 64, 24 }));

    rangeBox.setBounds   (S ({ 370, 20, 120, 26 }));
    keyBox.setBounds     (S ({ 500, 20, 56, 26 }));
    scaleBox.setBounds   (S ({ 566, 20, 110, 26 }));

    autoTuneBtn.setBounds   (S ({ 700, 32, 86, 20 }));
    metaBtn.setBounds       (S ({ 792, 32, 56, 20 }));

    classicButton.setBounds (S ({ 866, 10, 66, 22 }));
    formatButton.setBounds  (S ({ 866, 34, 66, 22 }));

    throatSlider.setBounds  (S ({ 944, 24, 90, 14 }));
    transposeKnob.setBounds (S ({ 1044, 10, 50, 64 }));
    referenceKnob.setBounds (S ({ 1096, 10, 50, 64 }));
    trackingKnob.setBounds  (S ({ 1148, 10, 50, 64 }));
    bypassButton.setBounds  (S ({ 1206, 20, 56, 26 }));

    // ---- console: two knobs either side of the display -------------------
    retuneKnob.setBounds   (S ({ 110, 140, 160, 160 }));
    flexKnob.setBounds     (S ({ 110, 312, 160, 160 }));
    humanizeKnob.setBounds (S ({ 1010, 140, 160, 160 }));
    vibratoKnob.setBounds  (S ({ 1010, 312, 160, 160 }));

    // ---- create vibrato --------------------------------------------------
    vibFxButton.setBounds       (S ({ 1036, 510, 64, 18 }));
    vibPreserveButton.setBounds (S ({ 1104, 510, 100, 18 }));

    shapeBox.setBounds (S ({ 78, 538, 120, 26 }));

    vibRateKnob.setBounds      (S ({ 216, 532, 128, 70 }));
    vibDelayKnob.setBounds     (S ({ 348, 532, 128, 70 }));
    vibAttackKnob.setBounds    (S ({ 480, 532, 128, 70 }));
    vibVariationKnob.setBounds (S ({ 612, 532, 128, 70 }));
    vibDepthKnob.setBounds     (S ({ 744, 532, 128, 70 }));
    vibAmpKnob.setBounds       (S ({ 876, 532, 128, 70 }));
    vibTimbreKnob.setBounds    (S ({ 1008, 532, 128, 70 }));

    // ---- target row ------------------------------------------------------
    {
        int x = 20;
        for (auto* b : { &setMajorBtn, &setMinorBtn, &setAllBtn, &bypassAllBtn,
                         &removeAllBtn, &midiButton, &targetNotesBtn, &learnScaleBtn,
                         &octaveSyncButton, &forceButton })
        {
            b->setBounds (S ({ x, 616, 112, 30 }));
            x += 124;
        }
    }

    // ---- keyboard mode (right of the note grid) --------------------------
    latchButton.setBounds     (S ({ 1150, 672, 108, 20 }));
    momentaryButton.setBounds (S ({ 1150, 696, 108, 20 }));

    // ---- keyboard --------------------------------------------------------
    keyboard.setBounds (S ({ 20, 778, 1240, 134 }));

    // ---- secondary band --------------------------------------------------
    scope.setBounds (S ({ 20, 662, 1240, 100 }));

    {
        const int w = 150, h = 54;
        inputKnob.setBounds      (S ({ 20 + 0 * w, 662, w, h }));
        outputKnob.setBounds     (S ({ 20 + 1 * w, 662, w, h }));
        strengthKnob.setBounds   (S ({ 20 + 2 * w, 662, w, h }));
        formantKnob.setBounds    (S ({ 20 + 3 * w, 662, w, h }));
        harmony1Knob.setBounds   (S ({ 20 + 4 * w, 662, w, h }));
        harmony2Knob.setBounds   (S ({ 20 + 5 * w, 662, w, h }));
        harmonyLevelKnob.setBounds (S ({ 20 + 6 * w, 662, w, h }));
        customLowKnob.setBounds  (S ({ 20 + 7 * w, 662, w, h }));

        customHighKnob.setBounds (S ({ 20 + 0 * w, 716, w, h }));
        latencyBox.setBounds     (S ({ 20 + 1 * w, 728, w - 16, 26 }));
        harmonyOnButton.setBounds  (S ({ 20 + 2 * w, 718, 128, 20 }));
        harmonyTwoButton.setBounds (S ({ 20 + 2 * w, 742, 128, 20 }));
        linkButton.setBounds       (S ({ 20 + 3 * w, 718, 128, 20 }));
    }

    // ---- bottom ----------------------------------------------------------
    presetBox.setBounds (S ({ 20, 926, 220, 26 }));
    favButton.setBounds (S ({ 244, 926, 24, 26 }));
    prevPreset.setBounds (S ({ 272, 926, 22, 26 }));
    nextPreset.setBounds (S ({ 298, 926, 22, 26 }));
    saveButton.setBounds (S ({ 324, 926, 50, 26 }));
    abButton.setBounds   (S ({ 378, 926, 50, 26 }));
    resetButton.setBounds(S ({ 432, 926, 54, 26 }));
    drawButton.setBounds (S ({ 490, 926, 50, 26 }));
    clearCurveButton.setBounds (S ({ 544, 926, 44, 26 }));
    autoRangeButton.setBounds  (S ({ 592, 926, 50, 26 }));
    undoButton.setBounds       (S ({ 646, 926, 50, 26 }));
    redoButton.setBounds       (S ({ 700, 926, 50, 26 }));

    showSecondary (viewMode);
}

//==============================================================================
void Kusic4ntaresAudioProcessorEditor::mouseDown (const juce::MouseEvent& e)
{
    if (viewMode != 0)
        return;

    auto bounds = getLocalBounds().toFloat();
    const float sx = bounds.getWidth() / designWidth;
    const float sy = bounds.getHeight() / designHeight;
    const auto p = e.getPosition().toFloat();

    const int pc = (int) std::floor ((p.x / sx - 150.0f) / 77.0f);
    if (pc < 0 || pc > 11)
        return;

    const float y = p.y / sy;

    if (y >= 538.0f && y <= 558.0f)
    {
        const int mask = (int) processor.apvts.getRawParameterValue (pid::bypassMask)->load();
        const int next = mask ^ (1 << pc);

        if (auto* p = processor.apvts.getParameter (pid::bypassMask))
            p->setValueNotifyingHost (
                p->getNormalisableRange().convertTo0to1 ((float) next));

        statusText = ((next >> pc) & 1) ? "NOTE BYPASSED" : "BYPASS CLEARED";
        repaint();
    }
    else if (y >= 564.0f && y <= 584.0f)
    {
        const bool enabled = processor.isPitchClassAllowed (pc);
        for (int note = 24; note < 102; ++note)
            if ((((note % 12) + 12) % 12) == pc)
                processor.setNoteAllowed (note, ! enabled);

        statusText = enabled ? "NOTE REMOVED" : "NOTE ENABLED";
        repaint();
    }
}
