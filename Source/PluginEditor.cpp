#include "PluginEditor.h"

using namespace juce;

namespace
{
    constexpr float designWidth  = 1280.0f;
    constexpr float designHeight = 1060.0f;

    const char* const kNoteNames[12] = { "C","C#","D","D#","E","F","F#","G","G#","A","A#","B" };
}

//==============================================================================
Kusic4ntaresAudioProcessorEditor::Kusic4ntaresAudioProcessorEditor (Kusic4ntaresAudioProcessor& p)
    : AudioProcessorEditor (&p), processor (p), scope (p), keyboard (p)
{
    setLookAndFeel (&lnf);

    addAndMakeVisible (scope);
    addAndMakeVisible (keyboard);

    addAndMakeVisible (holdButton);
    holdButton.onHoldChanged = [this] (bool held) { setHold (held); };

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
          [this] (double v)
          {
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
          [] (double v) { return (v > 0 ? "+" : "") + String (v, 1); },
          "Cut or boost the singer's own vibrato." },
        { &referenceKnob, pid::referenceHz,
          [] (double v) { return String (v, 1) + " Hz"; },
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

    // The vibrato strip sits in a secondary band: slightly larger type keeps
    // its labels and values readable next to the bigger console knobs.
    for (auto* k : { &vibRateKnob, &vibDelayKnob, &vibAttackKnob, &vibVariationKnob,
                     &vibDepthKnob, &vibAmpKnob, &vibTimbreKnob })
    {
        k->setTextScale (1.15f);
        k->setDialBands (0.13f, 0.17f);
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
            { pid::vibFxRate,   0.1 },
            { pid::vibratoAmount, 0.5 }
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

    // ---- retune speed: the knob turns the way the number moves -----------
    // A drag up (or clockwise) must raise the displayed speed, which is also
    // what the pointer and the arc show. The old inverted proxy made an upward
    // drag turn the knob anticlockwise and count the number down.
    {
        auto& s = retuneKnob.getSlider();
        s.setRange (0.0, 100.0, 1.0);
        s.setValue (juce::jlimit (0.0, 100.0,
                                  (double) processor.apvts.getRawParameterValue (pid::retune)->load()),
                    juce::dontSendNotification);
        retuneKnob.setDefaultValue (30.0);
        retuneKnob.setArcTransform ([this] (double v)
        {
            // Normalise against the live range so the META extension
            // (-3 ... 100) still uses the whole sweep.
            auto& sl = retuneKnob.getSlider();
            const double lo = sl.getMinimum(), hi = sl.getMaximum();
            return (float) (hi > lo ? (v - lo) / (hi - lo) : 0.0);
        });

        s.onValueChange = [this]
        {
            if (updatingRetune) return;
            if (auto* p = processor.apvts.getParameter (pid::retune))
                p->setValueNotifyingHost (
                    p->getNormalisableRange().convertTo0to1 ((float) retuneKnob.getSlider().getValue()));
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
                     &targetNotesBtn, &learnScaleBtn, &scopeTab, &moreTab,
                     &latchButton, &momentaryButton, &undoButton, &redoButton })
        addAndMakeVisible (*b);

    // Tooltips for every remaining control, so nothing is a guessing game.
    {
        struct Tip { juce::Button* button; const char* text; };
        const Tip tips[] =
        {
            { &saveButton,       "Save the current settings as a preset." },
            { &prevPreset,       "Previous preset." },
            { &nextPreset,       "Next preset." },
            { &autoRangeButton,  "Detect the singer's vocal range from the input." },
            { &abButton,         "Switch between the A and B comparison slots." },
            { &resetButton,      "Reset every parameter to its default." },
            { &favButton,        "Mark this preset as a favourite." },
            { &drawButton,       "Draw a correction curve across the keyboard." },
            { &clearCurveButton, "Clear the drawn correction curve." },
            { &setMajorBtn,      "Target every note of the major scale." },
            { &setMinorBtn,      "Target every note of the natural minor scale." },
            { &setAllBtn,        "Target every note." },
            { &bypassAllBtn,     "Bypass every note." },
            { &removeAllBtn,     "Remove every note from the target set." },
            { &targetNotesBtn,   "Show the per-note target grid." },
            { &learnScaleBtn,    "Listen for three seconds and set the key and scale." },
            { &scopeTab,         "Show the pitch scope." },
            { &moreTab,          "Show the advanced controls." },
            { &latchButton,      "Latch: notes stay active until clicked again." },
            { &momentaryButton,  "Momentary: notes are active while held." },
            { &undoButton,       "Undo the last note edit." },
            { &redoButton,       "Redo the last note edit." }
        };

        for (const auto& t : tips)
            t.button->setTooltip (t.text);
    }

    addAndMakeVisible (interfaceBox);
    interfaceBox.addItem ("Artist", 1);
    interfaceBox.addItem ("Pro", 2);
    interfaceBox.setTooltip ("Layout: Artist (compact) or Pro (full console).");
    interfaceBox.setJustificationType (juce::Justification::centredLeft);
    interfaceBox.onChange = [this]
    {
        setUiMode (interfaceBox.getSelectedId() - 1);
    };
    interfaceBox.setSelectedId (uiMode + 1, juce::dontSendNotification);

    addAndMakeVisible (engineBox);
    engineBox.addItem ("Auto-Tune", 1);
    engineBox.addItem ("MetaTune", 2);
    engineBox.setTooltip ("Engine: Auto-Tune (classic retune) or MetaTune (modern). "
                          "Choosing MetaTune opens its own screen.");
    engineBox.setJustificationType (juce::Justification::centredLeft);
    engineBox.onChange = [this]
    {
        setEngine (engineBox.getSelectedId() == 2);
    };
    engineBox.setSelectedId (1, juce::dontSendNotification);

    undoButton.onClick = [this] { undo(); };
    redoButton.onClick = [this] { redo(); };
    undoButton.setEnabled (false);
    redoButton.setEnabled (false);

    setWantsKeyboardFocus (true);

    retuneKnob.setLabelBelow (true);
    flexKnob.setLabelBelow (true);
    vibratoKnob.setLabelBelow (true);
    humanizeKnob.setLabelBelow (true);

    for (auto* k : { &transposeKnob, &formantKnob, &vibratoKnob,
                     &inputKnob, &outputKnob, &referenceKnob })
        k->setBipolar (true);

    for (auto* k : { &transposeKnob, &referenceKnob, &trackingKnob })
        k->setDialBands (0.15f, 0.19f);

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
        statusText = "CUSTOM SET CLEARED: SCALE RESTORED";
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

    // The reference has one ADVANCED toggle, not a tab strip: the note grid is
    // the default state, SCOPE and ADVANCED switch the band and switch back.
    scopeTab.onClick = [this] { showSecondary (viewMode == 1 ? 0 : 1); };
    moreTab.onClick  = [this] { showSecondary (viewMode == 2 ? 0 : 2); };
    showSecondary (0);

    refreshPresetBox();
    processor.onPresetChanged = [this] { refreshPresetBox(); };

    const int savedUiMode = juce::jlimit (0, 2,
        (int) processor.apvts.state.getProperty ("uiMode", 1));
    const bool savedMeta = processor.apvts.getRawParameterValue (pid::tuneMode)->load() > 0.5f;
    uiMode = -1;

    // ---- MetaTune controls ------------------------------------------------
    const std::vector<Component*> metaControls = {
        &metaSpeedKnob, &metaAmountKnob, &metaSustainKnob,
        &orb, &stabilizerSegments, &lowLatencySwitch, &heatInput, &heatOutput,
        &noteHistory, &noteHistoryInput,
        &heatEye, &noteEye, &heatSwap, &noteSwap, &metaReference,
        &metaNoteBtn, &metaMajorBtn, &metaMinorBtn,
        &metaMajorHold, &metaMinorHold, &metaKeyboard
    };
    for (auto* c : metaControls)
        addAndMakeVisible (*c);

    referenceKnob.getSlider().getProperties().set ("k4_shared", true);

    metaSpeedKnob.setLabelBelow (false);
    metaAmountKnob.setLabelBelow (false);
    metaSustainKnob.setLabelBelow (false);
    metaSpeedKnob.setDialBands (0.135f, 0.07f);
    metaAmountKnob.setDialBands (0.14f, 0.07f);
    metaSustainKnob.setDialBands (0.15f, 0.08f);

    metaSpeedKnob.setAccent (k4ui::colour::metaPink);
    metaAmountKnob.setAccent (k4ui::colour::metaPink);
    metaSustainKnob.setAccent (k4ui::colour::metaPink);
    metaSpeedKnob.setMetaStyle (false);
    metaAmountKnob.setMetaStyle (false);
    metaSustainKnob.setMetaStyle (true);
    // The Meta Speed dial also follows its number: up/clockwise is slower.
    metaSpeedKnob.setArcTransform ([] (double v)
    {
        return (float) juce::jlimit (0.0, 1.0, (v + 3.0) / 203.0);
    });
    metaSpeedKnob.setMetaGauge ([this]
    {
        const float s = processor.apvts.getRawParameterValue (pid::metaSustain)->load();
        return (s + 100.0f) / 200.0f;
    });
    metaAmountKnob.setArcTransform ([] (double v) { return (float) (v / 100.0); });

    metaSpeedKnob.setTooltipText ("Meta Speed: -3 to 200 ms. Negative values extend the hard lock.");
    metaAmountKnob.setTooltipText ("Meta Amount: 0-100 % correction.");
    metaSustainKnob.setTooltipText ("Signed sustain: positive is faster on held notes, negative slower.");

    metaSpeedKnob.setValueFormatter ([] (double v) { return String (v, 1); });
    {
        auto& ms = metaSpeedKnob.getSlider();
        ms.setRange (-3.0, 200.0, 0.1);
        ms.setValue (25.0, juce::dontSendNotification);
        ms.onValueChange = [this]
        {
            const double value = metaSpeedKnob.getSlider().getValue();
            if (auto* p = processor.apvts.getParameter (pid::metaSpeed))
                p->setValueNotifyingHost (p->getNormalisableRange().convertTo0to1 ((float) value));
        };
    }

    metaAmountKnob.setValueFormatter ([] (double v) { return String (v, 0); });
    sliderAttachments.add (new juce::AudioProcessorValueTreeState::SliderAttachment (
        processor.apvts, pid::metaAmount, metaAmountKnob.getSlider()));

    metaSustainKnob.setValueFormatter ([] (double v)
    {
        return (v > 0.0 ? "+" : "") + String (v, 0);
    });
    sliderAttachments.add (new juce::AudioProcessorValueTreeState::SliderAttachment (
        processor.apvts, pid::metaSustain, metaSustainKnob.getSlider()));

    stabilizerSegments.setTooltip ("Note Stabilizer: ignores notes shorter than the selected time.");
    stabilizerSegments.setAccent (k4ui::colour::metaAccent);
    lowLatencySwitch.setTooltip ("Low Latency disables Note Stabilizer and its 280 ms delay.");
    lowLatencySwitch.setAccent (k4ui::colour::metaAccent);

    auto styleEye = [this] (juce::TextButton& b, const juce::String& tip)
    {
        addAndMakeVisible (b);
        b.setClickingTogglesState (true);
        b.setToggleState (true, juce::dontSendNotification);
        b.setTooltip (tip);
        b.getProperties().set ("k4_accent", (int) k4ui::colour::metaAccent.getARGB());
        b.getProperties().set ("k4_fill", 0.30);
    };
    styleEye (heatEye, "Show or hide the input/output HeatMaps.");
    styleEye (noteEye, "Show or hide the Detected Notes history.");
    styleEye (heatSwap, "Swap the input and output HeatMaps.");
    styleEye (noteSwap, "Swap between input and processed-output detected notes.");
    heatSwap.setToggleState (false, juce::dontSendNotification);
    noteSwap.setToggleState (false, juce::dontSendNotification);

    metaReference.setSliderStyle (juce::Slider::LinearHorizontal);
    metaReference.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    metaReference.setTooltip ("A4 reference: 415-466 Hz.");
    metaReference.getProperties().set ("k4_accent",
                                       (int) k4ui::colour::metaAccent.getARGB());
    metaReference.getProperties().set ("k4_shared", true);
    sliderAttachments.add (new juce::AudioProcessorValueTreeState::SliderAttachment (
        processor.apvts, pid::referenceHz, metaReference));
    heatEye.onClick = [this]
    {
        showHeat = heatEye.getToggleState();
        heatInput.setVisible (showHeat);
        heatOutput.setVisible (showHeat);
        repaint();
    };
    noteEye.onClick = [this]
    {
        showNotes = noteEye.getToggleState();
        noteHistory.setVisible (showNotes && ! showInputNotes);
        noteHistoryInput.setVisible (showNotes && showInputNotes);
        repaint();
    };
    noteSwap.onClick = [this]
    {
        showInputNotes = ! showInputNotes;
        noteSwap.setToggleState (showInputNotes, juce::dontSendNotification);
        noteHistory.setVisible (showNotes && ! showInputNotes);
        noteHistoryInput.setVisible (showNotes && showInputNotes);
        repaint();
    };
    heatSwap.onClick = [this] { heatInput.swapWith (heatOutput); };

    auto setMetaScale = [this] (int scaleId)
    {
        if (auto* p = processor.apvts.getParameter (pid::scale))
            p->setValueNotifyingHost (p->getNormalisableRange().convertTo0to1 ((float) scaleId));
    };

    styleTextToggle (metaNoteBtn, "Target every note (chromatic).");
    styleTextToggle (metaMajorBtn, "Target the major scale.");
    styleTextToggle (metaMinorBtn, "Target the natural minor scale.");
    styleTextToggle (metaMajorHold, "Hold Major: click piano keys to change the key.");
    styleTextToggle (metaMinorHold, "Hold Minor: click piano keys to change the key.");
    for (auto* b : { &metaNoteBtn, &metaMajorBtn, &metaMinorBtn,
                     &metaMajorHold, &metaMinorHold })
    {
        b->getProperties().set ("k4_accent", (int) k4ui::colour::metaAccent.getARGB());
        b->getProperties().set ("k4_fill",
            (b == &metaMajorHold || b == &metaMinorHold) ? 0.30 : 0.62);
    }

    metaMajorHold.onClick = [this]
    {
        const bool on = metaMajorHold.getToggleState();
        if (on) metaMinorHold.setToggleState (false, juce::dontSendNotification);
        if (on)
        {
            if (auto* p = processor.apvts.getParameter (pid::scale))
                p->setValueNotifyingHost (p->getNormalisableRange().convertTo0to1 (1.0f));
        }
    };
    metaMinorHold.onClick = [this]
    {
        const bool on = metaMinorHold.getToggleState();
        if (on) metaMajorHold.setToggleState (false, juce::dontSendNotification);
        if (on)
        {
            if (auto* p = processor.apvts.getParameter (pid::scale))
                p->setValueNotifyingHost (p->getNormalisableRange().convertTo0to1 (2.0f));
        }
    };

    metaKeyboard.setAccent (k4ui::colour::metaAccent);
    metaKeyboard.onKeyClicked = [this] (int pc)
    {
        if (metaMajorHold.getToggleState() || metaMinorHold.getToggleState())
        {
            if (auto* p = processor.apvts.getParameter (pid::key))
                p->setValueNotifyingHost (p->getNormalisableRange().convertTo0to1 ((float) pc));
        }
        else
        {
            processor.toggleNote (60 + pc, true);
        }
    };

    metaNoteBtn.onClick  = [setMetaScale] { setMetaScale (0); };
    metaMajorBtn.onClick = [setMetaScale] { setMetaScale (1); };
    metaMinorBtn.onClick = [setMetaScale] { setMetaScale (2); };

    orb.onSpeedChanged = [this] (float n)
    {
        const double ms = juce::jlimit (-3.0, 200.0, 200.0 - (double) n * 203.0);
        if (auto* p = processor.apvts.getParameter (pid::metaSpeed))
            p->setValueNotifyingHost (p->getNormalisableRange().convertTo0to1 ((float) ms));
    };
    orb.onAmountChanged = [this] (float n)
    {
        if (auto* p = processor.apvts.getParameter (pid::metaAmount))
            p->setValueNotifyingHost (p->getNormalisableRange().convertTo0to1 (n * 100.0f));
    };

    // Hosts still resize the window; the stock bright corner grip does not
    // belong on the dark chassis, so the peer draws no grip of its own.
    setResizable (true, false);
    setUiMode (savedMeta ? 2 : savedUiMode);
    startTimerHz (uiMode == 2 ? 30 : 15);
}

Kusic4ntaresAudioProcessorEditor::~Kusic4ntaresAudioProcessorEditor()
{
    // Stop the 15 Hz timer before any member is torn down: a tick that lands
    // mid-destruction can repaint or read a destroyed child.
    stopTimer();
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
    // No repainting or polling while the editor is not on screen.
    if (! isShowing())
        return;

    tick();
}

void Kusic4ntaresAudioProcessorEditor::tick()
{
    // The published latency already includes the Note Stabilizer delay; the
    // engine alone would under-report whenever the stabilizer is active.
    // The engine also owns the prepared rate (the bare processor's own rate is
    // zero when the renderer calls prepareToPlay directly).
    const double ms = 1000.0 * (double) processor.getLatencySamples()
                      / juce::jmax (1.0, processor.getEngine().getSampleRate());
    if (std::abs (ms - latencyMs) > 0.01) { latencyMs = ms; repaint(); }

    scope.setKeyAndScale ((int) processor.apvts.getRawParameterValue (pid::key)->load(),
                          (int) processor.apvts.getRawParameterValue (pid::scale)->load());

    {
        const int modeNow = (int) processor.apvts.getRawParameterValue (pid::tuneMode)->load();
        if (modeNow != lastTuneMode)
        {
            applyTuneMode();

            // A host/preset change moves the DSP without touching the
            // selector: move the screen too, so the engine and the layout
            // can never disagree. setEngine() updates lastTuneMode via
            // applyTuneMode(), so this does not loop.
            const bool wantMeta = modeNow == 1;
            if (! syncingEngine && wantMeta != (uiMode == 2))
            {
                setEngine (wantMeta, false);
                lastTuneMode = modeNow;
                return;
            }
        }
    }

    {
        // Flex Tune is Modern-only, as in the reference.
        const bool modern = processor.apvts.getRawParameterValue (pid::modernMode)->load() > 0.5f;
        if (flexKnob.isEnabled() != modern)
        {
            flexKnob.setEnabled (modern);
            flexKnob.setAlpha (modern ? 1.0f : 0.42f);
        }
    }

    classicButton.setToggleState (
        processor.apvts.getRawParameterValue (pid::modernMode)->load() < 0.5f,
        dontSendNotification);

    {
        const double param = processor.apvts.getRawParameterValue (pid::retune)->load();
        const auto& slider = retuneKnob.getSlider();
        const double want = juce::jlimit (slider.getMinimum(), slider.getMaximum(), param);
        if (std::abs (slider.getValue() - want) > 0.005)
        {
            updatingRetune = true;
            retuneKnob.getSlider().setValue (want, juce::dontSendNotification);
            updatingRetune = false;
        }

        // In META, negative Speed means the hard-lock path. Announce it when
        // the sign changes, not every tick, so action messages survive.
        const bool metaNow = (int) processor.apvts.getRawParameterValue (pid::tuneMode)->load() == 1;
        const bool hard = metaNow && param < -0.001;

        if (hard != lastHardLock)
        {
            lastHardLock = hard;
            statusText = hard ? "METATUNE: HARD LOCK"
                              : (metaNow ? "METATUNE ENGINE" : "AUTO-TUNE ENGINE");
            repaint();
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

    // Undo polling does not need to run at the meter rate: serialising the
    // whole state 15-30 times a second is wasted work. 4 Hz is still faster
    // than the 450 ms debounce that turns a drag into one undo step.
    const auto nowMs = juce::Time::getMillisecondCounter();
    if (nowMs - lastUndoPoll >= 250)
    {
        lastUndoPoll = nowMs;
        captureSnapshot();
    }

    // Keep the Retune arc aligned with the displayed speed even when the value
    // arrives through a preset or host automation.
    retuneKnob.refreshDisplay();

    // A host state load or A/B swap can change the persisted interface mode.
    if (const int wanted = processor.getUiMode(); wanted != uiMode)
    {
        setUiMode (wanted);
        return;
    }

    if (uiMode == 2)
    {
        const double ms = processor.apvts.getRawParameterValue (pid::metaSpeed)->load();
        const double want = juce::jlimit (-3.0, 200.0, ms);
        auto& slider = metaSpeedKnob.getSlider();

        if (std::abs (slider.getValue() - want) > 0.005)
            slider.setValue (want, juce::dontSendNotification);

        const float sn = (float) juce::jlimit (0.0, 1.0, (200.0 - ms) / 203.0);
        const float an = processor.apvts.getRawParameterValue (pid::metaAmount)->load() * 0.01f;
        if (std::abs (orb.getSpeed01() - sn) > 0.001f
            || std::abs (orb.getAmount01() - an) > 0.001f)
            orb.setValues (sn, an);

        metaSpeedKnob.refreshDisplay();
        metaAmountKnob.refreshDisplay();
        metaSustainKnob.refreshDisplay();

        const float level = juce::jlimit (0.0f, 1.0f,
                                          processor.getTelemetry().outputLevel * 3.0f);
        orb.tick (level);

        const int sc = (int) processor.apvts.getRawParameterValue (pid::scale)->load();
        metaNoteBtn.setToggleState (sc == 0, juce::dontSendNotification);
        metaMajorBtn.setToggleState (sc == 1, juce::dontSendNotification);
        metaMinorBtn.setToggleState (sc == 2, juce::dontSendNotification);
        metaKeyboard.setTargetNote (processor.getTelemetry().targetNote);

        const int mkey = (int) processor.apvts.getRawParameterValue (pid::key)->load();
        const int mscale = (int) processor.apvts.getRawParameterValue (pid::scale)->load();
        const std::array<std::uint32_t, 3> maskSig {
            processor.getNoteMaskWord (0),
            processor.getNoteMaskWord (1),
            processor.getNoteMaskWord (2)
        };
        if (maskSig != metaMaskSignature || mkey != metaKeySignature || mscale != metaScaleSignature)
        {
            metaMaskSignature = maskSig;
            metaKeySignature = mkey;
            metaScaleSignature = mscale;
            metaKeyboard.repaint();
        }
        stabilizerSegments.refresh();
        lowLatencySwitch.refresh();

        const auto tel = processor.getTelemetry();
        if (tel.voiced && tel.targetHz > 1.0f && tel.detectedHz > 1.0f && tel.outputHz > 1.0f)
        {
            const float inCents  = 1200.0f * std::log2 (tel.detectedHz / tel.targetHz);
            const float outCents = 1200.0f * std::log2 (tel.outputHz / tel.targetHz);
            heatInput.push (inCents);
            heatOutput.push (outCents);
        }
        heatInput.decay();
        heatOutput.decay();
        heatInput.repaint();
        heatOutput.repaint();

        if (tel.voiced && tel.targetNote >= 0 && tel.targetNote != lastHistoryNote)
        {
            lastHistoryNote = tel.targetNote;
            noteHistory.push (tel.targetNote);
        }

        if (tel.voiced && tel.detectedHz > 1.0f)
        {
            const int inputNote = juce::roundToInt (69.0f + 12.0f * std::log2 (tel.detectedHz / 440.0f));
            if (inputNote != lastInputHistoryNote)
            {
                lastInputHistoryNote = inputNote;
                noteHistoryInput.push (inputNote);
            }
        }
    }

    // Only repaint when the displayed telemetry actually changed.
    const auto tel = processor.getTelemetry();
    const double cents = tel.voiced ? ((k4::notes::hzToMidi (tel.detectedHz)
                                        - (double) tel.targetNote) * 100.0) : 0.0;

    // Ease the meter toward the measured offset so it glides instead of
    // stepping at the timer rate. The first reading snaps, so the meter never
    // shows a half-swept value on open.
    if (! holdActive)
    {
        if (! meterPrimed) { displayCents = cents; meterPrimed = true; }
        else                displayCents += (cents - displayCents) * 0.30;
    }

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
k4::EngineTelemetry Kusic4ntaresAudioProcessorEditor::displayTelemetry() const
{
    return holdActive ? heldTelemetry : processor.getTelemetry();
}

void Kusic4ntaresAudioProcessorEditor::setHold (bool shouldHold)
{
    if (holdActive == shouldHold)
        return;

    if (shouldHold)
    {
        // Snapshot exactly what is on screen at the moment of the press.
        heldTelemetry = processor.getTelemetry();
        heldCents = displayCents;
        statusBeforeHold = statusText;
        statusText = "HOLD: DISPLAY FROZEN";
    }
    else
    {
        statusText = statusBeforeHold.isNotEmpty() ? statusBeforeHold : juce::String ("READY");
    }

    holdActive = shouldHold;
    repaint();
}

//==============================================================================
void Kusic4ntaresAudioProcessorEditor::applyTuneMode (bool restoreValues)
{
    const bool meta = processor.apvts.getRawParameterValue (pid::tuneMode)->load() > 0.5f;
    lastTuneMode = meta ? 1 : 0;

    engineBox.setSelectedId (meta ? 2 : 1, juce::dontSendNotification);

    auto& slider = retuneKnob.getSlider();
    const double v = slider.getValue();

    // A range change can clamp the current value and fire a spurious parameter
    // write. Suppress that and let the explicit setValue send the one that matters.
    auto setRangeQuietly = [this] (double lo, double hi)
    {
        updatingRetune = true;
        retuneKnob.getSlider().setRange (lo, hi, 1.0);
        updatingRetune = false;
    };

    if (restoreValues)
    {
        // Each mode keeps its own Speed. Without this the Auto-Tune value is
        // overwritten by the Meta value on every round trip.
        if (meta)
        {
            savedAutoSpeed = juce::jlimit (0.0, 100.0, v);
            setRangeQuietly (-3.0, 100.0);
            slider.setValue (juce::jlimit (-3.0, 100.0, savedMetaSpeed),
                             juce::sendNotificationSync);
        }
        else
        {
            savedMetaSpeed = juce::jlimit (-3.0, 100.0, v);
            setRangeQuietly (0.0, 100.0);
            slider.setValue (juce::jlimit (0.0, 100.0, savedAutoSpeed),
                             juce::sendNotificationSync);
        }
    }
    else
    {
        // External change (automation, project load): never write the
        // parameter, just keep the dial inside the mode's range.
        const double minV = meta ? -3.0 : 0.0;
        setRangeQuietly (minV, 100.0);
        if (v < minV) slider.setValue (minV, juce::dontSendNotification);
    }

    const auto modeAccent = meta ? k4ui::colour::metaAccent : k4ui::colour::primary;
    retuneKnob.setAccent (modeAccent);
    flexKnob.setAccent (modeAccent);
    humanizeKnob.setAccent (modeAccent);
    vibratoKnob.setAccent (modeAccent);
    holdButton.setAccent (modeAccent);

    lastHardLock = meta && processor.apvts.getRawParameterValue (pid::retune)->load() < -0.001f;
    statusText = meta ? (lastHardLock ? "METATUNE: HARD LOCK" : "METATUNE ENGINE")
                      : "AUTO-TUNE ENGINE";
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
//==============================================================================
void Kusic4ntaresAudioProcessorEditor::setEngine (bool meta, bool restoreValues)
{
    // Switching the screen writes the engine parameter, which would otherwise
    // bounce straight back through tick(): guard the round trip.
    const juce::ScopedValueSetter<bool> guard (syncingEngine, true);

    if (meta)
    {
        if (uiMode != 2)
            interfaceBeforeMeta = uiMode;

        setUiMode (2);
    }
    else
    {
        // Leaving MetaTune returns to the last Artist/Pro layout, so the
        // engine and the screen can never disagree.
        setUiMode (uiMode == 2 ? juce::jlimit (0, 1, interfaceBeforeMeta) : uiMode);

        if (auto* p = processor.apvts.getParameter (pid::tuneMode))
            p->setValueNotifyingHost (0.0f);
    }

    applyTuneMode (restoreValues);
    repaint();
}

void Kusic4ntaresAudioProcessorEditor::setUiMode (int mode)
{
    mode = juce::jlimit (0, 2, mode);
    if (mode == uiMode)
    {
        interfaceBox.setSelectedId (juce::jlimit (1, 2, uiMode + 1), juce::dontSendNotification);
        engineBox.setSelectedId (uiMode == 2 ? 2 : 1, juce::dontSendNotification);
        return;
    }

    if (mode == 2 && (uiMode == 0 || uiMode == 1))
        interfaceBeforeMeta = uiMode;

    uiMode = mode;
    processor.setUiMode (mode);
    processor.apvts.state.setProperty ("uiMode", mode, nullptr);
    interfaceBox.setSelectedId (juce::jlimit (1, 2, mode + 1), juce::dontSendNotification);
    engineBox.setSelectedId (mode == 2 ? 2 : 1, juce::dontSendNotification);

    processor.setMetaEditorActive (mode == 2);

    const auto modeAccent = (mode == 2) ? k4ui::colour::metaAccent : k4ui::colour::primary;
    keyboard.setAccent (modeAccent);
    keyboard.setShowLabels (mode != 0);
    referenceKnob.setAccent (modeAccent);

    for (auto* k : { &retuneKnob, &flexKnob, &humanizeKnob, &vibratoKnob })
        k->setLabelPill (mode != 0);

    // The MetaTune layout is the Meta engine; Artist/Pro are Auto-Tune.
    if (auto* p = processor.apvts.getParameter (pid::tuneMode))
        p->setValueNotifyingHost (mode == 2 ? 1.0f : 0.0f);

    const float h = (mode == 0) ? 720.0f : (mode == 2) ? 1012.0f : designHeight;
    const int minH = (mode == 0) ? 576 : (mode == 2) ? 810 : 848;
    const int maxH = (mode == 0) ? 1080 : (mode == 2) ? 1520 : 1590;
    setResizeLimits (1024, minH, 1920, maxH);
    if (auto* constrainer = getConstrainer())
        constrainer->setFixedAspectRatio (designWidth / h);

    float openW = designWidth, openH = h;
    if (auto* display = Desktop::getInstance().getDisplays().getPrimaryDisplay())
    {
        const auto area = display->userArea.toFloat();
        const float fit = juce::jmin (1.0f, juce::jmin ((area.getWidth() - 60.0f) / designWidth,
                                                        (area.getHeight() - 60.0f) / h));
        openW = designWidth * fit;
        openH = h * fit;
    }

    setSize (juce::jmax (1024, juce::roundToInt (openW)),
             juce::jmax (minH, juce::roundToInt (openH)));

    startTimerHz (mode == 2 ? 30 : 15);
    updateUiVisibility();
    resized();
    repaint();
}

void Kusic4ntaresAudioProcessorEditor::updateUiVisibility()
{
    const bool artist = uiMode == 0;
    const bool pro = uiMode == 1;
    const bool meta = uiMode == 2;

    const std::vector<Component*> proOnly = {
        &scope, &scopeTab, &moreTab,
        &strengthKnob, &inputKnob, &outputKnob, &formantKnob,
        &harmony1Knob, &harmony2Knob, &harmonyLevelKnob,
        &customLowKnob, &customHighKnob, &latencyBox,
        &harmonyOnButton, &harmonyTwoButton, &linkButton,
        &shapeBox, &vibRateKnob, &vibDelayKnob, &vibAttackKnob, &vibVariationKnob,
        &vibDepthKnob, &vibAmpKnob, &vibTimbreKnob, &vibFxButton, &vibPreserveButton,
        &setMajorBtn, &setMinorBtn, &setAllBtn, &bypassAllBtn, &removeAllBtn,
        &targetNotesBtn, &learnScaleBtn, &octaveSyncButton, &forceButton, &midiButton,
        &favButton, &prevPreset, &nextPreset,
        &resetButton, &drawButton, &clearCurveButton, &autoRangeButton,
        &latchButton, &momentaryButton
    };

    for (auto* c : proOnly)
        c->setVisible (pro);

    const std::vector<Component*> artistPro = {
        &retuneKnob, &flexKnob, &humanizeKnob, &vibratoKnob,
        &rangeBox, &scaleBox, &classicButton, &formatButton,
        &throatSlider, &transposeKnob, &trackingKnob, &referenceKnob,
        &holdButton, &keyboard
    };
    for (auto* c : artistPro)
        c->setVisible (! meta);

    // shared in every interface
    const std::vector<Component*> always = {
        &keyBox, &bypassButton, &interfaceBox, &engineBox
    };
    for (auto* c : always)
        c->setVisible (true);

    // In MetaTune the engine selector is the way back out; the layout selector
    // only covers Artist and Pro.
    interfaceBox.setVisible (! meta);

    // presets/undo reachable from Pro and Meta
    const std::vector<Component*> presetControls = {
        &presetBox, &saveButton, &abButton, &undoButton, &redoButton
    };
    for (auto* c : presetControls)
        c->setVisible (pro || meta);

    const std::vector<Component*> metaOnly = {
        &orb, &metaSpeedKnob, &metaAmountKnob, &metaSustainKnob,
        &stabilizerSegments, &lowLatencySwitch, &heatInput, &heatOutput,
        &noteHistory, &noteHistoryInput,
        &heatEye, &noteEye, &heatSwap, &noteSwap, &metaReference,
        &metaNoteBtn, &metaMajorBtn, &metaMinorBtn,
        &metaMajorHold, &metaMinorHold, &metaKeyboard
    };
    for (auto* c : metaOnly)
        c->setVisible (meta);

    heatInput.setVisible (meta && showHeat);
    heatOutput.setVisible (meta && showHeat);
    noteHistory.setVisible (meta && showNotes && ! showInputNotes);
    noteHistoryInput.setVisible (meta && showNotes && showInputNotes);

    if (pro)
        showSecondary (viewMode);
    else
    {
        scope.setVisible (false);
        if (artist)
        {
            latchButton.setVisible (true);
            momentaryButton.setVisible (true);
        }
    }
}

//==============================================================================
void Kusic4ntaresAudioProcessorEditor::paintMeta (juce::Graphics& g)
{
    paintBackground (g);

    auto bounds = getLocalBounds().toFloat();
    const float sx = bounds.getWidth() / designWidth;
    const float sy = bounds.getHeight() / 1012.0f;
    auto S = [sx, sy] (Rectangle<int> r)
    {
        return Rectangle<int> (roundToInt (r.getX() * sx), roundToInt (r.getY() * sy),
                               roundToInt (r.getWidth() * sx), roundToInt (r.getHeight() * sy));
    };
    auto P = [sx, sy] (float x, float y) { return Point<float> (x * sx, y * sy); };

    k4ui::font::setUiScale (sy);

    // ---- top bar ---------------------------------------------------------
    {
        juce::ColourGradient bar (Colour (0xff17171a), 0.0f, 0.0f,
                                  Colour (0xff101012), 0.0f, 56.0f, false);
        g.setGradientFill (bar);
        g.fillRect (S ({ 0, 0, 1280, 56 }));
        g.setColour (juce::Colours::white.withAlpha (0.05f));
        g.drawHorizontalLine (S ({ 0, 55, 0, 0 }).getY(), 0.0f, (float) getWidth());
    }

    // ---- compact mark left, centred wordmark ------------------------------
    {
        juce::ColourGradient bar (k4ui::colour::metaPink, 16.0f * sx, 10.0f * sy,
                                  k4ui::colour::metaAccent, 16.0f * sx, 46.0f * sy, false);
        g.setGradientFill (bar);
        g.fillRoundedRectangle (S ({ 16, 10, 3, 36 }).toFloat(), 1.5f * juce::jmin (sx, sy));

        g.setColour (k4ui::colour::text);
        g.setFont (k4ui::font::logo (20.0f));
        g.drawText ("MT", S ({ 24, 9, 38, 24 }),
                    Justification::centredLeft, false);

        g.setColour (k4ui::colour::metaAccent);
        g.setFont (k4ui::font::label (7.0f).withExtraKerningFactor (0.20f));
        g.drawText ("@KUSIC", S ({ 24, 33, 70, 10 }),
                    Justification::centredLeft, false);
    }

    {
        auto word = k4ui::font::logo (22.0f);
        const juce::String a ("meta"), rest ("Tune");
        const float wa = word.getStringWidthFloat (a);
        const float wr = word.getStringWidthFloat (rest);
        const float total = wa + wr;
        const float x = ((float) getWidth() - total) * 0.5f;
        const float y = 12.0f * sy;
        const float h = 30.0f * sy;

        g.setFont (word);
        g.setColour (k4ui::colour::text);
        g.drawText (a, juce::Rectangle<float> (x, y, wa + 1.0f, h),
                    Justification::centredLeft, false);
        g.setColour (k4ui::colour::metaPink);
        g.drawText (rest, juce::Rectangle<float> (x + wa, y, wr + 4.0f, h),
                    Justification::centredLeft, false);
    }

    g.setColour (k4ui::colour::textDim);
    g.setFont (k4ui::font::label (8.0f));
    g.drawText ("ENGINE",   S ({ 160, 4, 90, 10 }), Justification::centredLeft, false);
    g.drawText ("PRESET",   S ({ 310, 4, 80, 10 }), Justification::centredLeft, false);
    g.drawText ("KEY",      S ({ 520, 4, 40, 10 }), Justification::centredLeft, false);

    // ---- angled tuning panel --------------------------------------------
    {
        juce::Path panel;
        panel.startNewSubPath (P (850.0f, 56.0f));
        panel.lineTo (P (1280.0f, 56.0f));
        panel.lineTo (P (1280.0f, 596.0f));
        panel.lineTo (P (900.0f, 596.0f));
        panel.closeSubPath();

        juce::ColourGradient fill (Colour (0xff38383d), 900.0f, 56.0f,
                                   Colour (0xff232326), 1200.0f, 620.0f, false);
        g.setGradientFill (fill);
        g.fillPath (panel);

        g.setColour (juce::Colours::white.withAlpha (0.06f));
        g.strokePath (panel, juce::PathStrokeType (1.0f));
    }

    g.setColour (k4ui::colour::textDim);
    g.setFont (k4ui::font::label (10.0f));
    g.drawText ("SELECT",          S ({ 60, 600, 90, 12 }), Justification::centredLeft, false);
    g.drawText ("NOTE STABILIZER", S ({ 962, 616, 120, 14 }), Justification::centredLeft, false);
    g.setColour (k4ui::colour::textDim);
    g.setFont (k4ui::font::label (8.0f));
    g.drawText ("INPUT",  S ({ 60, 654, 46, 14 }), Justification::centredLeft, false);
    g.drawText ("OUTPUT", S ({ 60, 680, 46, 14 }), Justification::centredLeft, false);
    g.drawText ("GLOBAL BYPASS",  S ({ 1080, 744, 160, 14 }), Justification::centredRight, false);
    g.drawText ("PITCH REFERENCE", S ({ 1080, 852, 160, 14 }), Justification::centredRight, false);

    {
        const float hz = processor.apvts.getRawParameterValue (pid::referenceHz)->load();
        const float cents = 1200.0f * std::log2 (juce::jmax (1.0f, hz) / 440.0f);
        g.setColour (k4ui::colour::textDim);
        g.setFont (k4ui::font::label (9.0f));
        g.drawText (juce::String (hz, 1) + " Hz",
                    S ({ 1090, 906, 150, 14 }), Justification::centredRight, false);
        g.drawText (juce::String (cents, 1) + " ct",
                    S ({ 1090, 922, 150, 14 }), Justification::centredRight, false);
    }

    g.setColour (k4ui::colour::textFaint);
    g.setFont (k4ui::font::label (8.5f));
    g.drawText ("DETECTED NOTES", S ({ 60, 706, 100, 14 }), Justification::centredLeft, false);

    g.setColour (k4ui::colour::textFaint);
    g.setFont (k4ui::font::label (9.0f));
    g.drawText (statusText, S ({ 900, 984, 340, 14 }), Justification::centredRight, false);
}

//==============================================================================
void Kusic4ntaresAudioProcessorEditor::resizedMeta()
{
    auto bounds = getLocalBounds().toFloat();
    const float sx = bounds.getWidth() / designWidth;
    const float sy = bounds.getHeight() / 1012.0f;
    auto S = [sx, sy] (Rectangle<int> r)
    {
        return Rectangle<int> (roundToInt (r.getX() * sx), roundToInt (r.getY() * sy),
                               roundToInt (r.getWidth() * sx), roundToInt (r.getHeight() * sy));
    };

    engineBox.setBounds (S ({ 160, 16, 140, 24 }));
    presetBox.setBounds   (S ({ 310, 16, 196, 24 }));
    keyBox.setBounds      (S ({ 520, 16, 50, 24 }));
    saveButton.setBounds  (S ({ 900, 16, 48, 24 }));
    abButton.setBounds    (S ({ 954, 16, 42, 24 }));
    undoButton.setBounds  (S ({ 1002, 16, 42, 24 }));
    redoButton.setBounds  (S ({ 1050, 16, 42, 24 }));

    // Slightly more compact MetaTune composition: the Orb keeps its centre,
    // while the controls and halo shrink proportionally around their centres.
    orb.setBounds (S ({ 247, 141, 380, 380 }));

    metaSpeedKnob.setBounds   (S ({ 887, 92, 214, 214 }));
    metaSustainKnob.setBounds (S ({ 1111, 180, 126, 126 }));
    metaAmountKnob.setBounds  (S ({ 1004, 352, 206, 206 }));

    metaNoteBtn.setBounds   (S ({ 160, 606, 86, 36 }));
    metaMajorBtn.setBounds  (S ({ 252, 606, 86, 36 }));
    metaMajorHold.setBounds (S ({ 338, 606, 50, 36 }));
    metaMinorBtn.setBounds  (S ({ 394, 606, 86, 36 }));
    metaMinorHold.setBounds (S ({ 480, 606, 50, 36 }));

    stabilizerSegments.setBounds (S ({ 590, 606, 360, 36 }));
    lowLatencySwitch.setBounds   (S ({ 1100, 602, 160, 44 }));

    bypassButton.setBounds (S ({ 1150, 764, 90, 42 }));
    referenceKnob.setBounds (S ({ 1150, 874, 90, 90 }));

    keyboard.setBounds (S ({ 154, 730, 975, 260 }));
    metaKeyboard.setBounds (S ({ 154, 730, 975, 260 }));
    heatInput.setBounds  (S ({ 154, 654, 975, 22 }));
    heatOutput.setBounds (S ({ 154, 680, 975, 22 }));
    noteHistory.setBounds (S ({ 154, 708, 975, 18 }));
    noteHistoryInput.setBounds (S ({ 154, 708, 975, 18 }));
    heatEye.setBounds  (S ({ 1138, 652, 34, 24 }));
    heatSwap.setBounds (S ({ 1176, 652, 46, 24 }));
    noteEye.setBounds  (S ({ 1138, 706, 34, 22 }));
    noteSwap.setBounds (S ({ 1176, 706, 46, 22 }));
    metaReference.setBounds (S ({ 1140, 868, 116, 26 }));
}

//==============================================================================
void Kusic4ntaresAudioProcessorEditor::paintArtist (juce::Graphics& g)
{
    paintBackground (g);

    auto bounds = getLocalBounds().toFloat();
    const float sx = bounds.getWidth() / designWidth;
    const float sy = bounds.getHeight() / 720.0f;
    auto S = [sx, sy] (Rectangle<int> r)
    {
        return Rectangle<int> (roundToInt (r.getX() * sx), roundToInt (r.getY() * sy),
                               roundToInt (r.getWidth() * sx), roundToInt (r.getHeight() * sy));
    };
    auto P = [sx, sy] (float x, float y) { return Point<float> (x * sx, y * sy); };

    k4ui::font::setUiScale (sy);

    // ---- header ----------------------------------------------------------
    {
        g.setColour (Colour (0xff0d1013));
        g.fillRect (S ({ 0, 0, 1280, 84 }));
        g.setColour (juce::Colours::white.withAlpha (0.06f));
        g.drawHorizontalLine (S ({ 0, 83, 0, 0 }).getY(), 0.0f, (float) getWidth());
        g.setColour (juce::Colours::black.withAlpha (0.45f));
        g.drawHorizontalLine (S ({ 0, 84, 0, 0 }).getY(), 0.0f, (float) getWidth());
    }

    // compact lockup
    {
        juce::ColourGradient bar (k4ui::colour::primary.brighter (0.25f), 16.0f * sx, 14.0f * sy,
                                  k4ui::colour::primary.darker (0.35f), 16.0f * sx, 56.0f * sy, false);
        g.setGradientFill (bar);
        g.fillRoundedRectangle (S ({ 16, 14, 3, 42 }).toFloat(), 1.5f * juce::jmin (sx, sy));

        auto wm = k4ui::font::logo (24.0f);
        const float w4 = wm.getStringWidthFloat ("K");
        const float wr = wm.getStringWidthFloat ("usic");
        const float x0 = 30.0f * sx;

        g.setFont (wm);
        g.setColour (k4ui::colour::primary);
        g.drawText ("K", juce::Rectangle<float> (x0, 3.0f * sy, w4 + 1.0f, 38.0f * sy),
                    Justification::centredLeft, false);
        g.setColour (k4ui::colour::text);
        g.drawText ("usic", juce::Rectangle<float> (x0 + w4, 3.0f * sy, wr + 1.0f, 38.0f * sy),
                    Justification::centredLeft, false);

        auto makerFont = k4ui::font::label (8.5f).withExtraKerningFactor (0.22f);
        const float wk = makerFont.getStringWidthFloat ("@kusic");
        g.setFont (makerFont);
        g.setColour (k4ui::colour::primary);
        g.drawText ("@kusic", juce::Rectangle<float> (x0, 42.0f * sy, wk + 2.0f, 12.0f * sy),
                    Justification::centredLeft, false);
        g.setFont (k4ui::font::label (6.0f).withExtraKerningFactor (0.30f));
        g.setColour (k4ui::colour::textFaint);
        g.drawText ("AUTO-TUNE SUITE", juce::Rectangle<float> (x0 + wk + 10.0f, 42.0f * sy,
                                                               110.0f * sx, 12.0f * sy),
                    Justification::centredLeft, false);
    }

    // header labels
    g.setColour (k4ui::colour::textDim);
    g.setFont (k4ui::font::label (8.0f));
    g.drawText ("INTERFACE", S ({ 170, 8, 96, 12 }), Justification::centredLeft, false);
    g.drawText ("INPUT TYPE", S ({ 290, 8, 100, 12 }), Justification::centredLeft, false);
    g.drawText ("KEY", S ({ 400, 8, 40, 12 }), Justification::centredLeft, false);
    g.drawText ("SCALE", S ({ 460, 8, 60, 12 }), Justification::centredLeft, false);
    g.drawText ("ENGINE", S ({ 556, 8, 120, 12 }), Justification::centredLeft, false);
    g.drawText ("THROAT", S ({ 810, 8, 60, 12 }), Justification::centredLeft, false);

    // Throat readout, as in the reference.
    g.setColour (k4ui::colour::text);
    g.setFont (k4ui::font::value (10.0f));
    g.drawText (String (juce::roundToInt (processor.apvts.getRawParameterValue (pid::formantAmount)->load())),
                S ({ 876, 28, 30, 20 }), Justification::centredLeft, false);

    g.setColour (k4ui::colour::textFaint);
    g.setFont (k4ui::font::label (7.5f));
    g.drawText (statusText, S ({ 1140, 20, 120, 28 }), Justification::centredRight, false);

    // ---- console ---------------------------------------------------------
    auto console = S ({ 8, 90, 1264, 390 });
    k4ui::drawBrushedPanel (g, console.toFloat(), 10.0f, Colour (0xff22242a));

    {
        const auto tl = P (8.0f, 90.0f),   tr = P (1272.0f, 90.0f);
        const auto bl = P (8.0f, 480.0f),  br = P (1272.0f, 480.0f);
        const auto s1t = P (378.0f, 90.0f), s1b = P (422.0f, 480.0f);
        const auto s2t = P (902.0f, 90.0f), s2b = P (858.0f, 480.0f);

        auto quad = [] (Point<float> a, Point<float> b, Point<float> c, Point<float> d)
        {
            juce::Path p;
            p.startNewSubPath (a); p.lineTo (b); p.lineTo (c); p.lineTo (d); p.closeSubPath();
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

        shade (quad (tl, s1t, s1b, bl), 0.34f, juce::Colours::black);
        shade (quad (s2t, tr, br, s2b), 0.34f, juce::Colours::black);
        shade (quad (s1t, s2t, s2b, s1b), 0.09f, juce::Colours::white);
    }

    {
        const auto a = P (378.0f, 90.0f), b = P (422.0f, 480.0f);
        const auto c = P (902.0f, 90.0f), d = P (858.0f, 480.0f);

        g.setColour (juce::Colours::black.withAlpha (0.80f));
        g.drawLine ({ a, b }, 2.2f * sx);
        g.drawLine ({ c, d }, 2.2f * sx);

        g.setColour (juce::Colours::white.withAlpha (0.10f));
        g.drawLine ({ a.translated (-2.2f * sx, 0.0f), b.translated (-2.2f * sx, 0.0f) }, 1.0f * sx);
        g.drawLine ({ c.translated ( 2.2f * sx, 0.0f), d.translated ( 2.2f * sx, 0.0f) }, 1.0f * sx);

        g.setColour (juce::Colours::black.withAlpha (0.30f));
        g.drawLine ({ a.translated ( 2.2f * sx, 0.0f), b.translated ( 2.2f * sx, 0.0f) }, 1.0f * sx);
        g.drawLine ({ c.translated (-2.2f * sx, 0.0f), d.translated (-2.2f * sx, 0.0f) }, 1.0f * sx);
    }

    paintCentreMeter (g, P (640.0f, 285.0f), 160.0f * juce::jmin (sx, sy));

    // ---- keyboard band ---------------------------------------------------
    // Artist has no cents/bypass/remove grid, so the "KEYBOARD EDIT" caption
    // that belongs to that grid is not drawn here.
    g.setColour (k4ui::colour::textDim);
    g.setFont (k4ui::font::label (9.0f));
    g.drawText ("KEYBOARD MODE", S ({ 950, 484, 150, 12 }), Justification::centredRight, false);
}

//==============================================================================
void Kusic4ntaresAudioProcessorEditor::resizedArtist()
{
    auto bounds = getLocalBounds().toFloat();
    const float sx = bounds.getWidth() / designWidth;
    const float sy = bounds.getHeight() / 720.0f;
    auto S = [sx, sy] (Rectangle<int> r)
    {
        return Rectangle<int> (roundToInt (r.getX() * sx), roundToInt (r.getY() * sy),
                               roundToInt (r.getWidth() * sx), roundToInt (r.getHeight() * sy));
    };

    interfaceBox.setBounds (S ({ 170, 30, 96, 24 }));
    rangeBox.setBounds     (S ({ 290, 30, 100, 24 }));
    keyBox.setBounds       (S ({ 400, 30, 50, 24 }));
    scaleBox.setBounds     (S ({ 460, 30, 90, 24 }));
    engineBox.setBounds    (S ({ 556, 30, 150, 24 }));
    classicButton.setBounds (S ({ 730, 18, 62, 20 }));
    formatButton.setBounds  (S ({ 730, 44, 62, 20 }));
    throatSlider.setBounds  (S ({ 802, 38, 70, 12 }));
    transposeKnob.setBounds (S ({ 900, 10, 50, 64 }));
    referenceKnob.setBounds (S ({ 954, 10, 50, 64 }));
    trackingKnob.setBounds  (S ({ 1008, 10, 50, 64 }));
    bypassButton.setBounds  (S ({ 1064, 30, 64, 24 }));

    retuneKnob.setBounds   (S ({ 80, 83, 196, 196 }));
    flexKnob.setBounds     (S ({ 80, 283, 196, 196 }));
    humanizeKnob.setBounds (S ({ 1004, 83, 196, 196 }));
    vibratoKnob.setBounds  (S ({ 1004, 283, 196, 196 }));

    holdButton.setBounds   (S ({ 606, 424, 68, 18 }));

    latchButton.setBounds     (S ({ 1108, 481, 66, 18 }));
    momentaryButton.setBounds (S ({ 1180, 481, 80, 18 }));

    keyboard.setBounds (S ({ 20, 500, 1240, 200 }));
}

void Kusic4ntaresAudioProcessorEditor::paintCentreMeter (juce::Graphics& g,
                                                        juce::Point<float> c, float r)
{
    const auto t = displayTelemetry();
    const double cents = displayedCents();
    const bool inTune = t.voiced && std::abs (cents) < 5.0;
    const float innerR = r * 0.66f;

    const bool metaMode = (int) processor.apvts.getRawParameterValue (pid::tuneMode)->load() == 1;
    const auto meterAccent = metaMode ? k4ui::colour::metaAccent : k4ui::colour::primary;

    // Soft aura behind the meter; the bezel covers the middle, so only a
    // thin lit rim shows. Static and cheap.
    g.setColour (meterAccent.withAlpha (t.voiced ? 0.06f : 0.03f));
    g.fillEllipse (Rectangle<float> (r * 2.16f, r * 2.16f).withCentre (c));

    // ---- outer bezel -------------------------------------------------
    juce::ColourGradient bezel (Colour (0xff2b3034), c.x, c.y - r,
                                Colour (0xff0c0f11), c.x, c.y + r, false);
    g.setGradientFill (bezel);
    g.fillEllipse (Rectangle<float> (r * 2.0f, r * 2.0f).withCentre (c));

    {
        juce::Path rim;
        rim.addCentredArc (c.x, c.y, r - 0.6f, r - 0.6f, 0.0f,
                           MathConstants<float>::pi * 1.10f,
                           MathConstants<float>::pi * 1.90f, true);
        g.setColour (juce::Colours::white.withAlpha (0.10f));
        g.strokePath (rim, juce::PathStrokeType (1.2f));
    }

    // ---- tick ring ---------------------------------------------------
    const float a0 = MathConstants<float>::pi * 1.17f;
    const float a1 = MathConstants<float>::pi * 2.83f;

    for (int i = 0; i <= 40; ++i)
    {
        const float a = a0 + (a1 - a0) * (float) i / 40.0f;
        const bool major = (i % 10 == 0);
        const float r1 = r - r * 0.028f;
        const float r2 = r - r * (major ? 0.094f : 0.061f);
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

        juce::ColourGradient halo (meterAccent.withAlpha (t.voiced ? 0.26f : 0.12f),
                                   c.x, c.y - innerR * 0.5f,
                                   juce::Colours::transparentBlack,
                                   c.x, c.y + innerR, true);
        g.setGradientFill (halo);
        g.fillEllipse (Rectangle<float> (innerR * 1.7f, innerR * 1.7f).withCentre (c));

        // inner shadow at the bottom gives the sphere a little depth
        {
            juce::ColourGradient depth (juce::Colours::transparentBlack,
                                        c.x, c.y - innerR * 0.15f,
                                        juce::Colours::black.withAlpha (0.24f),
                                        c.x, c.y + innerR, true);
            g.setGradientFill (depth);
            g.fillEllipse (Rectangle<float> (innerR * 2.0f, innerR * 2.0f).withCentre (c));
        }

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

        const auto arcColour = inTune ? meterAccent : Colour (0xffe0913f);
        g.setColour (arcColour.withAlpha (0.20f));
        g.strokePath (arc, juce::PathStrokeType (r * 0.089f, juce::PathStrokeType::curved,
                                                 juce::PathStrokeType::rounded));
        g.setColour (arcColour);
        g.strokePath (arc, juce::PathStrokeType (r * 0.050f, juce::PathStrokeType::curved,
                                                 juce::PathStrokeType::rounded));
    }

    // ---- note ---------------------------------------------------------
    // The note is optically centred: drawText centres the whole font box,
    // so shift down by the cap-height/descent difference.
    // Centre the glyph's ink, not its text origin: drawText's line box
    // includes ascent/descent padding and pushed the note low.
    g.setColour (inTune ? Colour (0xffd9fbf7) : Colour (0xffa8e8e4));
    const auto noteFont = k4ui::font::thin (r * 0.42f);
    const String noteName = t.voiced ? String (k4::notes::nameOf (t.targetNote)) : String ("--");

    juce::GlyphArrangement glyphs;
    glyphs.addLineOfText (noteFont, noteName, 0.0f, 0.0f);
    const auto ink = glyphs.getBoundingBox (0, glyphs.getNumGlyphs(), false);
    glyphs.draw (g, juce::AffineTransform::translation (c.x - ink.getCentreX(),
                                                        c.y - ink.getCentreY()));

    // ---- scale numbers -------------------------------------------------
    g.setColour (k4ui::colour::textDim.withAlpha (0.9f));
    g.setFont (k4ui::font::value (8.5f));
    g.drawText ("0",    Rectangle<float> (c.x - 12.0f, c.y - r + 20.0f, 24.0f, 12.0f),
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

void Kusic4ntaresAudioProcessorEditor::paintBackground (juce::Graphics& g)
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

}

void Kusic4ntaresAudioProcessorEditor::paint (Graphics& g)
{
    if (uiMode == 0) { paintArtist (g); return; }
    if (uiMode == 2) { paintMeta (g); return; }

    paintBackground (g);
    auto bounds = getLocalBounds().toFloat();

    const float sx = bounds.getWidth() / designWidth;
    const float sy = bounds.getHeight() / designHeight;
    auto S = [sx, sy] (Rectangle<int> r)
    {
        return Rectangle<int> (roundToInt (r.getX() * sx), roundToInt (r.getY() * sy),
                               roundToInt (r.getWidth() * sx), roundToInt (r.getHeight() * sy));
    };
    auto P = [sx, sy] (float x, float y) { return Point<float> (x * sx, y * sy); };

    k4ui::font::setUiScale (sy);

    // ---- top bar ---------------------------------------------------------
    // ---- wordmark: accent bar, Kusic, maker + division beneath ----------
    {
        auto wm = k4ui::font::logo (30.0f);

        const juce::String first ("K");
        const juce::String rest ("usic");
        const float w4 = wm.getStringWidthFloat (first);
        const float wr = wm.getStringWidthFloat (rest);

        const float x0 = 30.0f * sx;

        // teal accent bar, the anchor of the lockup
        {
            juce::ColourGradient bar (k4ui::colour::primary.brighter (0.25f), 16.0f * sx, 22.0f * sy,
                                      k4ui::colour::primary.darker (0.35f), 16.0f * sx, 66.0f * sy, false);
            g.setGradientFill (bar);
            g.fillRoundedRectangle (S ({ 16, 22, 3, 44 }).toFloat(), 1.5f * juce::jmin (sx, sy));
        }

        g.setFont (wm);
        g.setColour (k4ui::colour::primary);
        g.drawText (first, juce::Rectangle<float> (x0, 10.0f * sy, w4 + 1.0f, 44.0f * sy),
                    Justification::centredLeft, false);
        g.setColour (k4ui::colour::text);
        g.drawText (rest, juce::Rectangle<float> (x0 + w4, 10.0f * sy, wr + 1.0f, 44.0f * sy),
                    Justification::centredLeft, false);

        // second tier: maker, then the division
        auto makerFont = k4ui::font::label (10.0f).withExtraKerningFactor (0.22f);
        const float wk = makerFont.getStringWidthFloat ("@kusic");

        g.setFont (makerFont);
        g.setColour (k4ui::colour::primary);
        g.drawText ("@kusic", juce::Rectangle<float> (x0, 54.0f * sy, wk + 2.0f, 12.0f * sy),
                    Justification::centredLeft, false);

        g.setFont (k4ui::font::label (6.5f).withExtraKerningFactor (0.34f));
        g.setColour (k4ui::colour::textFaint);
        g.drawText ("AUTO-TUNE SUITE", juce::Rectangle<float> (x0 + wk + 14.0f, 54.0f * sy,
                                                               120.0f * sx, 12.0f * sy),
                    Justification::centredLeft, false);
    }

    g.setColour (k4ui::colour::textDim);
    g.setFont (k4ui::font::label (9.0f));
    g.drawText ("VIEW",   S ({ 214, 6, 50, 13 }),  Justification::centredLeft, false);
    g.drawText ("INPUT TYPE", S ({ 370, 6, 100, 13 }), Justification::centredLeft, false);
    g.drawText ("KEY",    S ({ 500, 6, 40, 13 }),  Justification::centredLeft, false);
    g.drawText ("SCALE",  S ({ 566, 6, 60, 13 }),  Justification::centredLeft, false);
    g.drawText ("THROAT", S ({ 944, 6, 50, 13 }),  Justification::centredLeft, false);

    // Throat value, as on the reference's top bar.
    g.setColour (k4ui::colour::text);
    g.setFont (k4ui::font::value (9.0f));
    g.drawText (String (juce::roundToInt (processor.apvts.getRawParameterValue (pid::formantAmount)->load())),
                S ({ 994, 6, 40, 13 }), Justification::centredRight, false);

    g.setColour (k4ui::colour::text);
    g.setFont (k4ui::font::display (15.0f));
    g.drawText ("PITCH CORRECTION", S ({ 694, 8, 172, 20 }), Justification::centred, false);
    g.setColour (k4ui::colour::textFaint);
    g.setFont (k4ui::font::label (8.0f));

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
        // The reference's centre section is a keystone: wide at the top edge,
        // tapering inwards towards the bottom, so the two folds lean in.
        const auto tl = P (8.0f, 96.0f),   tr = P (1272.0f, 96.0f);
        const auto bl = P (8.0f, 500.0f),  br = P (1272.0f, 500.0f);
        const auto s1t = P (378.0f, 96.0f), s1b = P (422.0f, 500.0f);
        const auto s2t = P (902.0f, 96.0f), s2b = P (858.0f, 500.0f);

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

        shade (quad (tl, s1t, s1b, bl), 0.34f, juce::Colours::black);
        shade (quad (s2t, tr, br, s2b), 0.34f, juce::Colours::black);
        shade (quad (s1t, s2t, s2b, s1b), 0.09f, juce::Colours::white);
    }

    // two folded seams: dark on the centre side, a light bevel on the outer
    // side, so the middle section reads as recessed rather than drawn on.
    {
        const auto a = P (378.0f, 96.0f);
        const auto b = P (422.0f, 500.0f);
        const auto c = P (902.0f, 96.0f);
        const auto d = P (858.0f, 500.0f);

        g.setColour (juce::Colours::black.withAlpha (0.80f));
        g.drawLine ({ a, b }, 2.2f * sx);
        g.drawLine ({ c, d }, 2.2f * sx);

        g.setColour (juce::Colours::white.withAlpha (0.10f));
        g.drawLine ({ a.translated (-2.2f * sx, 0.0f), b.translated (-2.2f * sx, 0.0f) }, 1.0f * sx);
        g.drawLine ({ c.translated ( 2.2f * sx, 0.0f), d.translated ( 2.2f * sx, 0.0f) }, 1.0f * sx);

        g.setColour (juce::Colours::black.withAlpha (0.30f));
        g.drawLine ({ a.translated ( 2.2f * sx, 0.0f), b.translated ( 2.2f * sx, 0.0f) }, 1.0f * sx);
        g.drawLine ({ c.translated (-2.2f * sx, 0.0f), d.translated (-2.2f * sx, 0.0f) }, 1.0f * sx);
    }

    paintCentreMeter (g, P (640.0f, 298.0f), 145.0f * juce::jmin (sx, sy));

    // ---- create vibrato --------------------------------------------------
    auto vib = S ({ 60, 504, 1160, 158 });
    k4ui::drawBrushedPanel (g, vib.toFloat(), 8.0f, Colour (0xff1d1f25));

    g.setColour (k4ui::colour::text);
    g.setFont (k4ui::font::label (11.0f));
    g.drawText ("CREATE VIBRATO", S ({ 540, 508, 200, 14 }), Justification::centred, false);

    g.setColour (k4ui::colour::textDim);
    g.setFont (k4ui::font::label (10.5f));
    g.drawText ("SHAPE", S ({ 78, 536, 130, 14 }), Justification::centred, false);

    // ---- note grid -------------------------------------------------------
    if (viewMode == 0)
    {
        g.setColour (k4ui::colour::textDim);
        g.setFont (k4ui::font::label (9.5f));
        g.drawText ("KEYBOARD EDIT", S ({ 20, 716, 120, 10 }), Justification::centredLeft, false);

        g.setColour (k4ui::colour::textDim);
        g.setFont (k4ui::font::label (9.0f));
        g.drawText ("KEYBOARD MODE", S ({ 1090, 714, 168, 10 }), Justification::centredRight, false);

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

            g.setColour (k4ui::colour::textDim);
            g.setFont (k4ui::font::label (8.5f));
            g.drawText ("RANGE  "
                        + String (k4::ranges::table()[juce::jlimit (0, k4::ranges::count() - 1, rangeIdx)].name)
                        + "  " + noteName (loN) + " - " + noteName (hiN),
                        S ({ 20, 794, 400, 10 }), Justification::centredLeft, false);
        }
        g.drawText ("CENTS",  S ({ 20, 724, 120, 10 }), Justification::centredRight, false);
        g.drawText ("BYPASS", S ({ 20, 742, 120, 12 }), Justification::centredRight, false);

        g.setColour (k4ui::colour::textDim);
        g.setFont (k4ui::font::label (8.5f));
        g.drawText ("TARGETING", S ({ 1084, 668, 166, 10 }), Justification::centredRight, false);
        g.drawText ("IGNORES VIBRATO", S ({ 1084, 680, 166, 10 }), Justification::centredRight, false);

        {
            // small waveform glyph, as in the reference
            juce::Path wave;
            const float wx = (float) S ({ 1176, 0, 0, 0 }).getX();
            const float wy = (float) S ({ 0, 696, 0, 0 }).getY();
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
        // The waveform set the stroke colour; REMOVE belongs with CENTS/BYPASS.
        g.setColour (k4ui::colour::textDim);
        g.drawText ("REMOVE", S ({ 20, 768, 120, 12 }), Justification::centredRight, false);

        const int bypassMask = (int) processor.apvts.getRawParameterValue (pid::bypassMask)->load();

        for (int pc = 0; pc < 12; ++pc)
        {
            const int x = 150 + pc * 77;

            g.setColour (k4ui::colour::text);
            g.setFont (k4ui::font::bold (10.5f));
            g.drawText (kNoteNames[pc], S ({ x, 712, 74, 12 }), Justification::centred, false);

            g.setColour (k4ui::colour::textDim);
            g.setFont (k4ui::font::value (8.5f));
            g.drawText (String (pc * 100), S ({ x, 724, 74, 10 }), Justification::centred, false);

            const bool enabled  = processor.isPitchClassAllowed (pc);
            const bool bypassed = (bypassMask & (1 << pc)) != 0;

            auto cell = S ({ x + 2, 742, 70, 20 }).toFloat();
            g.setColour (bypassed ? Colour (0xffd99a4e) : Colour (0xff15171c));
            g.fillRoundedRectangle (cell, 2.5f);
            g.setColour (bypassed ? Colour (0xffd99a4e).brighter (0.25f) : Colour (0xff23272f));
            g.drawRoundedRectangle (cell, 2.5f, 1.0f);
            g.setColour (juce::Colours::white.withAlpha (bypassed ? 0.22f : 0.05f));
            g.drawHorizontalLine ((int) cell.getY() + 1, cell.getX() + 3.0f, cell.getRight() - 3.0f);

            auto rcell = S ({ x + 2, 768, 70, 20 }).toFloat();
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
    g.drawHorizontalLine (S ({ 0, 966, 0, 0 }).getY(),
                          (float) S ({ 8, 0, 0, 0 }).getX(),
                          (float) S ({ 1272, 0, 0, 0 }).getX());

    auto t = displayTelemetry();
    auto info = S ({ 762, 1006, 498, 12 });
    g.setColour (k4ui::colour::textFaint);
    g.setFont (k4ui::font::value (10.5f));
    g.drawText ("LATENCY " + String (latencyMs, 1) + " ms", info.removeFromLeft (98),
                Justification::centredLeft, false);
    g.drawText (statusText, info.removeFromLeft (118), Justification::centredLeft, false);
    g.setColour (t.voiced ? k4ui::colour::detected : k4ui::colour::textFaint);
    g.drawText (t.voiced ? "DETECTED " + String (t.detectedHz, 1) + " Hz" : "DETECTED --",
                info.removeFromRight (132), Justification::centredRight, false);

    g.setColour (k4ui::colour::textFaint);
    g.setFont (k4ui::font::label (8.5f));
    g.drawText (String ("v") + k4ui::version, S ({ 1180, 1030, 80, 10 }), Justification::centredRight, false);
}

//==============================================================================
void Kusic4ntaresAudioProcessorEditor::resized()
{
    if (uiMode == 0)
    {
        resizedArtist();
        return;
    }

    if (uiMode == 2)
    {
        resizedMeta();
        return;
    }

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
    scopeTab.setBounds   (S ({ 214, 20, 54, 26 }));
    moreTab.setBounds    (S ({ 272, 20, 72, 26 }));

    rangeBox.setBounds   (S ({ 370, 20, 120, 26 }));
    keyBox.setBounds     (S ({ 500, 20, 56, 26 }));
    scaleBox.setBounds   (S ({ 566, 20, 110, 26 }));

    engineBox.setBounds     (S ({ 694, 30, 164, 22 }));
    classicButton.setBounds (S ({ 866, 10, 66, 22 }));
    formatButton.setBounds  (S ({ 866, 34, 66, 22 }));

    throatSlider.setBounds  (S ({ 944, 26, 90, 14 }));
    transposeKnob.setBounds (S ({ 1044, 7, 50, 64 }));
    referenceKnob.setBounds (S ({ 1096, 7, 50, 64 }));
    trackingKnob.setBounds  (S ({ 1148, 7, 50, 64 }));
    bypassButton.setBounds  (S ({ 1206, 20, 56, 26 }));

    // ---- console: two knobs either side of the display -------------------
    retuneKnob.setBounds   (S ({ 110, 140, 160, 160 }));
    flexKnob.setBounds     (S ({ 110, 312, 160, 160 }));
    humanizeKnob.setBounds (S ({ 1010, 140, 160, 160 }));
    vibratoKnob.setBounds  (S ({ 1010, 312, 160, 160 }));

    // ---- create vibrato --------------------------------------------------
    vibFxButton.setBounds       (S ({ 1022, 506, 70, 20 }));
    vibPreserveButton.setBounds (S ({ 1096, 506, 100, 20 }));

    shapeBox.setBounds (S ({ 78, 556, 130, 36 }));

    vibRateKnob.setBounds      (S ({ 216, 536, 140, 120 }));
    vibDelayKnob.setBounds     (S ({ 356, 536, 140, 120 }));
    vibAttackKnob.setBounds    (S ({ 496, 536, 140, 120 }));
    vibVariationKnob.setBounds (S ({ 636, 536, 140, 120 }));
    vibDepthKnob.setBounds     (S ({ 776, 536, 140, 120 }));
    vibAmpKnob.setBounds       (S ({ 916, 536, 140, 120 }));
    vibTimbreKnob.setBounds    (S ({ 1056, 536, 140, 120 }));

    // ---- target row ------------------------------------------------------
    {
        int x = 20;
        for (auto* b : { &setMajorBtn, &setMinorBtn, &setAllBtn, &bypassAllBtn,
                         &removeAllBtn, &midiButton, &targetNotesBtn, &learnScaleBtn,
                         &octaveSyncButton, &forceButton })
        {
            b->setBounds (S ({ x, 668, 100, 30 }));
            x += 106;
        }
    }

    // ---- keyboard mode (right of the note grid) --------------------------
    latchButton.setBounds     (S ({ 1150, 726, 108, 20 }));
    momentaryButton.setBounds (S ({ 1150, 750, 108, 20 }));

    // ---- HOLD sits under the centre display, as in the reference ---------
    holdButton.setBounds (S ({ 606, 417, 68, 18 }));

    // ---- keyboard --------------------------------------------------------
    keyboard.setBounds (S ({ 20, 832, 1240, 134 }));

    // ---- secondary band --------------------------------------------------
    scope.setBounds (S ({ 20, 716, 1240, 100 }));

    {
        const int w = 150, h = 54;
        inputKnob.setBounds      (S ({ 20 + 0 * w, 716, w, h }));
        outputKnob.setBounds     (S ({ 20 + 1 * w, 716, w, h }));
        strengthKnob.setBounds   (S ({ 20 + 2 * w, 716, w, h }));
        formantKnob.setBounds    (S ({ 20 + 3 * w, 716, w, h }));
        harmony1Knob.setBounds   (S ({ 20 + 4 * w, 716, w, h }));
        harmony2Knob.setBounds   (S ({ 20 + 5 * w, 716, w, h }));
        harmonyLevelKnob.setBounds (S ({ 20 + 6 * w, 716, w, h }));
        customLowKnob.setBounds  (S ({ 20 + 7 * w, 716, w, h }));

        customHighKnob.setBounds (S ({ 20 + 0 * w, 770, w, h }));
        latencyBox.setBounds     (S ({ 20 + 1 * w, 782, w - 16, 26 }));
        harmonyOnButton.setBounds  (S ({ 20 + 2 * w, 772, 128, 20 }));
        harmonyTwoButton.setBounds (S ({ 20 + 2 * w, 796, 128, 20 }));
        linkButton.setBounds       (S ({ 20 + 3 * w, 772, 128, 20 }));
    }

    // ---- bottom ----------------------------------------------------------
    interfaceBox.setBounds (S ({ 772, 974, 100, 26 }));

    presetBox.setBounds (S ({ 20, 974, 220, 26 }));
    favButton.setBounds (S ({ 244, 974, 34, 26 }));
    prevPreset.setBounds (S ({ 282, 974, 22, 26 }));
    nextPreset.setBounds (S ({ 308, 974, 22, 26 }));
    saveButton.setBounds (S ({ 334, 974, 50, 26 }));
    abButton.setBounds   (S ({ 388, 974, 50, 26 }));
    resetButton.setBounds(S ({ 442, 974, 54, 26 }));
    drawButton.setBounds (S ({ 500, 974, 50, 26 }));
    clearCurveButton.setBounds (S ({ 554, 974, 44, 26 }));
    autoRangeButton.setBounds  (S ({ 602, 974, 50, 26 }));
    undoButton.setBounds       (S ({ 656, 974, 50, 26 }));
    redoButton.setBounds       (S ({ 710, 974, 50, 26 }));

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

    if (y >= 742.0f && y <= 762.0f)
    {
        const int mask = (int) processor.apvts.getRawParameterValue (pid::bypassMask)->load();
        const int next = mask ^ (1 << pc);

        if (auto* p = processor.apvts.getParameter (pid::bypassMask))
            p->setValueNotifyingHost (
                p->getNormalisableRange().convertTo0to1 ((float) next));

        statusText = ((next >> pc) & 1) ? "NOTE BYPASSED" : "BYPASS CLEARED";
        repaint();
    }
    else if (y >= 768.0f && y <= 788.0f)
    {
        const bool enabled = processor.isPitchClassAllowed (pc);
        for (int note = 24; note < 102; ++note)
            if ((((note % 12) + 12) % 12) == pc)
                processor.setNoteAllowed (note, ! enabled);

        statusText = enabled ? "NOTE REMOVED" : "NOTE ENABLED";
        repaint();
    }
}
