#include "KeyFinderEditor.h"

using namespace juce;

namespace
{
    constexpr float designWidth  = 560.0f;
    constexpr float designHeight = 620.0f;

    juce::String formatLength (double seconds)
    {
        if (seconds <= 0.0)
            return {};

        const int total = (int) std::lround (seconds);
        return String (total / 60) + ":" + String (total % 60).paddedLeft ('0', 2);
    }
}

//==============================================================================
KeyFinderEditor::KeyFinderEditor (KeyFinderProcessor& p)
    : AudioProcessorEditor (&p), processor (p)
{
    setLookAndFeel (&lnf);

    auto styleCombo = [this] (ComboBox& box, const String& tip)
    {
        addAndMakeVisible (box);
        box.setJustificationType (Justification::centredLeft);
        box.setTooltip (tip);
    };

    styleCombo (keyBox, "Detected root note. Change it to override while locked.");
    styleCombo (modeBox, "Detected mode. Change it to override while locked.");

    for (int i = 0; i < 12; ++i)
        keyBox.addItem (k4::notes::nameOf (i), i + 1);
    keyBox.setSelectedId (10, dontSendNotification);
    comboAttachments.add (new AudioProcessorValueTreeState::ComboBoxAttachment (
        processor.apvts, kfid::key, keyBox));

    modeBox.addItemList ({ "Major", "Minor" }, 1);
    modeBox.setSelectedId (2, dontSendNotification);
    comboAttachments.add (new AudioProcessorValueTreeState::ComboBoxAttachment (
        processor.apvts, kfid::mode, modeBox));

    keyBox.onChange = [this] { if (! updatingCombos) applyLockedKey(); };
    modeBox.onChange = [this] { if (! updatingCombos) applyLockedKey(); };

    for (auto* b : { &lockButton, &copyButton, &resetButton, &sendButton,
                     &loadButton, &liveButton, &halfButton, &onePointFiveButton,
                     &doubleButton })
        addAndMakeVisible (*b);

    addAndMakeVisible (referenceKnob);

    referenceKnob.setValueFormatter ([] (double v) { return String (v, 1) + " Hz"; });
    referenceKnob.setTooltipText ("A4 reference used for detection and sent to Auto-Tune.");
    sliderAttachments.add (new AudioProcessorValueTreeState::SliderAttachment (
        processor.apvts, kfid::reference, referenceKnob.getSlider()));
    if (auto* p = processor.apvts.getParameter (kfid::reference))
        referenceKnob.setDefaultValue (
            p->getNormalisableRange().convertFrom0to1 (p->getDefaultValue()));

    sendButton.setTooltip ("Send the detected or locked key to every Kusic Auto-Tune Suite instance.");
    sendButton.onClick = [this] { processor.sendKey(); repaint(); };

    lockButton.setTooltip ("Freeze the current detection so it stops following the audio.");
    copyButton.setTooltip ("Copy the key and BPM to the clipboard, e.g. \"A minor - 124 BPM\".");
    resetButton.setTooltip ("Clear the analysis and start listening again.");
    loadButton.setTooltip ("Analyse an audio file: key, scale and BPM.");
    liveButton.setTooltip ("Return to analysing the audio coming through the plug-in.");
    halfButton.setTooltip ("Show half the detected tempo.");
    onePointFiveButton.setTooltip ("Show the dotted feel: 1.5x the detected tempo.");
    doubleButton.setTooltip ("Show double the detected tempo.");

    loadButton.getProperties().set ("k4_accent", (int) k4ui::colour::primary.getARGB());
    loadButton.getProperties().set ("k4_fill", 0.32);
    liveButton.getProperties().set ("k4_accent", (int) k4ui::colour::primary.getARGB());
    liveButton.getProperties().set ("k4_fill", 0.32);

    lockButton.setClickingTogglesState (true);
    buttonAttachments.add (new AudioProcessorValueTreeState::ButtonAttachment (
        processor.apvts, kfid::lock, lockButton));

    lockButton.onClick = [this]
    {
        // applyLockedKey() sets the lock parameter directly; the resulting
        // attachment notification must not run the freeze logic below, which
        // would overwrite the key/mode the user just picked.
        if (applyingLock)
            return;

        if (lockButton.getToggleState())
        {
            // freeze whatever we are showing right now
            const auto r = processor.getDisplayResult();
            if (r.ready)
            {
                updatingCombos = true;
                keyBox.setSelectedId (r.root + 1, dontSendNotification);
                modeBox.setSelectedId (r.minor ? 2 : 1, dontSendNotification);
                updatingCombos = false;

                if (auto* kp = processor.apvts.getParameter (kfid::key))
                    kp->setValueNotifyingHost (
                        kp->getNormalisableRange().convertTo0to1 ((float) r.root));
                if (auto* mp = processor.apvts.getParameter (kfid::mode))
                    mp->setValueNotifyingHost (mp->getNormalisableRange().convertTo0to1 (r.minor ? 1.0f : 0.0f));
            }
        }
        repaint();
    };

    copyButton.onClick = [this] { copyKeyToClipboard(); };
    resetButton.onClick = [this] { processor.resetAnalysis(); lastSource.clear(); repaint(); };
    loadButton.onClick = [this] { openFileChooser(); };
    liveButton.onClick = [this] { processor.returnToLive(); repaint(); };

    halfButton.setClickingTogglesState (true);
    onePointFiveButton.setClickingTogglesState (true);
    doubleButton.setClickingTogglesState (true);

    halfButton.onClick = [this]
    {
        const bool on = halfButton.getToggleState();
        onePointFiveButton.setToggleState (false, dontSendNotification);
        doubleButton.setToggleState (false, dontSendNotification);
        processor.setBpmScale (on ? 0.5f : 1.0f);
        repaint();
    };

    onePointFiveButton.onClick = [this]
    {
        const bool on = onePointFiveButton.getToggleState();
        halfButton.setToggleState (false, dontSendNotification);
        doubleButton.setToggleState (false, dontSendNotification);
        processor.setBpmScale (on ? 1.5f : 1.0f);
        repaint();
    };

    doubleButton.onClick = [this]
    {
        const bool on = doubleButton.getToggleState();
        halfButton.setToggleState (false, dontSendNotification);
        onePointFiveButton.setToggleState (false, dontSendNotification);
        processor.setBpmScale (on ? 2.0f : 1.0f);
        repaint();
    };

    setResizable (true, true);
    setResizeLimits (448, 496, 1120, 1240);
    getConstrainer()->setFixedAspectRatio (designWidth / designHeight);
    setSize ((int) designWidth, (int) designHeight);

    refreshBpmButtons();
    startTimerHz (20);
}

KeyFinderEditor::~KeyFinderEditor()
{
    // Stop the 20 Hz meter timer before any member is torn down.
    stopTimer();
    setLookAndFeel (nullptr);
}

//==============================================================================
void KeyFinderEditor::applyLockedKey()
{
    if (updatingCombos || applyingLock)
        return;

    // A manual change implies the user wants to keep it. Set the parameter
    // without running lockButton.onClick, which would freeze the old detection
    // back over the combo the user just changed.
    if (! lockButton.getToggleState())
    {
        applyingLock = true;

        if (auto* lp = processor.apvts.getParameter (kfid::lock))
            lp->setValueNotifyingHost (1.0f);

        lockButton.setToggleState (true, dontSendNotification);
        applyingLock = false;
        repaint();
    }
}

void KeyFinderEditor::copyKeyToClipboard()
{
    const bool locked = lockButton.getToggleState();
    const auto r = processor.getDisplayResult();

    // Nothing detected and nothing locked: do not put a made-up "C major" on
    // the clipboard.
    if (! locked && ! r.ready)
        return;

    const int root = locked ? keyBox.getSelectedItemIndex() : r.root;
    const bool minor = locked ? modeBox.getSelectedItemIndex() == 1 : r.minor;

    String text = String (k4::notes::nameOf (jlimit (0, 11, root)))
                  + (minor ? " minor" : " major");

    const float bpm = processor.getDisplayBpm();
    if (bpm > 0.0f)
        text += " - " + String (roundToInt (bpm)) + " BPM";

    SystemClipboard::copyTextToClipboard (text);
}

//==============================================================================
void KeyFinderEditor::openFileChooser()
{
    chooser = std::make_unique<FileChooser> ("Open an audio file to analyse",
                                             File::getSpecialLocation (File::userMusicDirectory),
                                             "*.wav;*.aif;*.aiff;*.aifc;*.flac;*.mp3;*.m4a;*.ogg");

    Component::SafePointer<KeyFinderEditor> safe (this);
    chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles,
                          [safe] (const FileChooser& fc)
                          {
                              if (auto* editor = safe.getComponent())
                              {
                                  const auto file = fc.getResult();
                                  if (file.existsAsFile())
                                      editor->processor.analyseFile (file);
                              }
                          });
}

bool KeyFinderEditor::isInterestedInFileDrag (const StringArray& files)
{
    if (files.size() != 1)
        return false;

    const auto ext = File (files[0]).getFileExtension().toLowerCase();
    return ext == ".wav" || ext == ".aif" || ext == ".aiff" || ext == ".aifc"
        || ext == ".flac" || ext == ".mp3" || ext == ".m4a" || ext == ".ogg";
}

void KeyFinderEditor::fileDragEnter (const StringArray&, int, int)
{
    dragHighlight = true;
    repaint();
}

void KeyFinderEditor::fileDragExit (const StringArray&)
{
    dragHighlight = false;
    repaint();
}

void KeyFinderEditor::filesDropped (const StringArray& files, int, int)
{
    dragHighlight = false;
    repaint();

    if (files.size() > 0)
        processor.analyseFile (File (files[0]));
}

//==============================================================================
void KeyFinderEditor::syncFromResult()
{
    result = processor.getDisplayResult();

    const bool locked = lockButton.getToggleState();
    if (! locked && result.ready)
    {
        updatingCombos = true;
        keyBox.setSelectedId (result.root + 1, dontSendNotification);
        modeBox.setSelectedId (result.minor ? 2 : 1, dontSendNotification);
        updatingCombos = false;
    }
}

void KeyFinderEditor::refreshBpmButtons()
{
    const auto scale = processor.getBpmScale();
    halfButton.setToggleState (scale == 0.5f, dontSendNotification);
    onePointFiveButton.setToggleState (scale == 1.5f, dontSendNotification);
    doubleButton.setToggleState (scale == 2.0f, dontSendNotification);

    const bool ready = processor.getDisplayBpm() > 0.0f;
    halfButton.setEnabled (ready);
    onePointFiveButton.setEnabled (ready);
    doubleButton.setEnabled (ready);
}

void KeyFinderEditor::timerCallback()
{
    syncFromResult();
    refreshBpmButtons();

    const bool locked = lockButton.getToggleState();
    const bool running = processor.isFileAnalysisRunning();
    const bool fileMode = processor.isFileMode();
    const int bpmShown = roundToInt (processor.getDisplayBpm());
    const int confShown = roundToInt (result.confidence * 100.0f);
    const int progressShown = roundToInt (processor.getFileProgress() * 100.0f);
    String source = processor.getSourceName();

    // A file error belongs to the file strip; once live audio is producing a
    // key again it is stale. Keep it visible for a moment so the message can
    // actually be read before it clears itself.
    if (processor.hasFileError())
    {
        if (! fileMode && ! running && result.ready && ++errorTicks > 40)
        {
            processor.clearFileError();
            errorTicks = 0;
            source = processor.getSourceName();
        }
    }
    else
    {
        errorTicks = 0;
    }

    if (fileMode)
    {
        const auto length = formatLength (processor.getFileLengthSeconds());
        if (length.isNotEmpty())
            source << "  -  " << length;
    }

    liveButton.setToggleState (! fileMode && ! running, dontSendNotification);

    const String status = locked ? "LOCKED"
                                 : (running ? "ANALYSING"
                                            : (processor.hasFileError() ? "FILE ERROR"
                                                                        : (fileMode ? "FILE"
                                                                                    : (result.ready ? "LIVE" : String (result.status).toUpperCase()))));

    const String transfer = processor.getTransferStatus();

    bool chromaChanged = false;
    for (int i = 0; i < 12; ++i)
        if (std::abs (result.chroma[i] - lastChroma[i]) > 0.02f)
            chromaChanged = true;

    if (result.root != lastRoot || result.minor != lastMinor || result.ready != lastReady
        || locked != lastLocked || bpmShown != lastBpmShown || confShown != lastConfShown
        || progressShown != lastProgressShown || status != lastStatus || source != lastSource
        || transfer != lastTransfer || chromaChanged)
    {
        lastRoot = result.root;
        lastMinor = result.minor;
        lastReady = result.ready;
        lastLocked = locked;
        lastBpmShown = bpmShown;
        lastConfShown = confShown;
        lastProgressShown = progressShown;
        lastStatus = status;
        lastSource = source;
        lastTransfer = transfer;
        for (int i = 0; i < 12; ++i)
            lastChroma[i] = result.chroma[i];

        repaint();
    }
}

//==============================================================================
void KeyFinderEditor::paintKeyCard (Graphics& g, Rectangle<int> area)
{
    k4ui::drawPanel (g, area.toFloat(), 10.0f, k4ui::colour::panel);

    const float k = (float) area.getHeight() / 160.0f;
    auto R = [&] (int x, int y, int w, int h)
    {
        return Rectangle<int> (area.getX() + roundToInt (x * k), area.getY() + roundToInt (y * k),
                               roundToInt (w * k), roundToInt (h * k));
    };

    const bool locked = lockButton.getToggleState();
    const int root = locked ? keyBox.getSelectedItemIndex() : result.root;
    const bool minor = locked ? modeBox.getSelectedItemIndex() == 1 : result.minor;
    const bool ready = locked || result.ready;

    g.setColour (k4ui::colour::textFaint);
    g.setFont (k4ui::font::label (8.5f * k));
    g.drawText ("KEY", R (16, 12, 80, 12), Justification::centredLeft, false);

    const String keyName = ready
        ? String (k4::notes::nameOf (jlimit (0, 11, root))) + (minor ? " minor" : " major")
        : String ("--");

    g.setColour (ready ? k4ui::colour::primary : k4ui::colour::textFaint);
    g.setFont (k4ui::font::bold (46.0f * k));
    g.drawText (keyName, R (14, 22, 320, 58), Justification::centredLeft, false);

    // confidence
    const float conf = locked ? 1.0f : result.confidence;
    auto bar = R (16, 94, 316, 9).toFloat();
    g.setColour (juce::Colours::white.withAlpha (0.08f));
    g.fillRoundedRectangle (bar, 4.5f * k);
    if (conf > 0.0f)
    {
        g.setColour (locked ? k4ui::colour::primary : k4ui::colour::detected);
        g.fillRoundedRectangle (bar.withWidth (jmax (4.0f * k, bar.getWidth() * conf)), 4.5f * k);
    }

    g.setColour (k4ui::colour::textDim);
    g.setFont (k4ui::font::value (9.5f * k));
    g.drawText (locked ? "LOCKED"
                       : (result.ready ? String (roundToInt (conf * 100.0f)) + "% confident"
                                       : String ("listening...")),
                R (16, 108, 316, 14), Justification::centredLeft, false);
}

void KeyFinderEditor::paintBpmCard (Graphics& g, Rectangle<int> area)
{
    k4ui::drawPanel (g, area.toFloat(), 10.0f, k4ui::colour::panel);

    const auto tempo = processor.getTempo();
    const float bpm = processor.getDisplayBpm();
    const bool ready = tempo.ready && bpm > 0.0f;

    const float k = (float) area.getHeight() / 160.0f;
    auto R = [&] (int x, int y, int w, int h)
    {
        return Rectangle<int> (area.getX() + roundToInt (x * k), area.getY() + roundToInt (y * k),
                               roundToInt (w * k), roundToInt (h * k));
    };

    g.setColour (k4ui::colour::textFaint);
    g.setFont (k4ui::font::label (8.5f * k));
    g.drawText ("TEMPO", R (16, 12, 100, 12), Justification::centredLeft, false);

    g.setColour (ready ? k4ui::colour::text : k4ui::colour::textFaint);
    g.setFont (k4ui::font::bold (40.0f * k));
    g.drawText (ready ? String (roundToInt (bpm)) : String ("--"),
                R (14, 24, 110, 48), Justification::centredLeft, false);

    if (ready)
    {
        g.setColour (k4ui::colour::textDim);
        g.setFont (k4ui::font::label (9.0f * k));
        g.drawText ("BPM", R (116, 48, 36, 14), Justification::centredRight, false);
    }

    // confidence
    const float conf = tempo.ready ? tempo.confidence : 0.0f;
    auto bar = R (16, 84, 136, 6).toFloat();
    g.setColour (juce::Colours::white.withAlpha (0.08f));
    g.fillRoundedRectangle (bar, 3.0f * k);
    if (conf > 0.0f)
    {
        g.setColour (k4ui::colour::detected);
        g.fillRoundedRectangle (bar.withWidth (jmax (3.0f * k, bar.getWidth() * conf)), 3.0f * k);
    }

    g.setColour (k4ui::colour::textFaint);
    g.setFont (k4ui::font::value (8.5f * k));
    g.drawText (ready ? "stable estimate" : "waiting for beats",
                R (16, 94, 136, 12), Justification::centredLeft, false);
}

void KeyFinderEditor::paintChroma (Graphics& g, Rectangle<int> area)
{
    k4ui::drawPanel (g, area.toFloat(), 10.0f, k4ui::colour::panel);

    // The shared helper draws at the pinned uiScale, so scale this title from
    // the card height like the KEY and TEMPO labels do.
    const float k = (float) area.getHeight() / 158.0f;
    g.setColour (k4ui::colour::textFaint);
    g.setFont (k4ui::font::label (10.0f * k));
    g.drawText ("PITCH CLASS ENERGY",
                Rectangle<int> (area.getX() + 12, area.getY() + 8,
                                area.getWidth() - 24, 14),
                Justification::centredLeft, false);

    auto chart = Rectangle<float> ((float) area.getX() + 16.0f, (float) area.getY() + 30.0f,
                                   (float) area.getWidth() - 32.0f,
                                   (float) area.getHeight() - 48.0f);

    const float barW = chart.getWidth() / 12.0f;
    const bool locked = lockButton.getToggleState();
    const int root = locked ? keyBox.getSelectedItemIndex() : result.root;

    // Normalise against the strongest pitch class: chroma is a distribution of
    // 12 values that sum to 1, so a fixed x6 gain flattened every bin above
    // 17% into the same full-height bar.
    float peak = 0.0f;
    if (result.ready)
        for (int pc = 0; pc < 12; ++pc)
            peak = jmax (peak, result.chroma[pc]);

    // faint baseline
    g.setColour (juce::Colours::white.withAlpha (0.05f));
    g.drawHorizontalLine ((int) chart.getBottom(), chart.getX(), chart.getRight());

    for (int pc = 0; pc < 12; ++pc)
    {
        const float v = (result.ready && peak > 1.0e-6f) ? result.chroma[pc] / peak : 0.0f;
        const float h = jmax (2.0f, chart.getHeight() * jmin (1.0f, v));
        const bool isRoot = (locked || result.ready) && ((pc - root + 12) % 12) == 0;

        auto bar = Rectangle<float> (chart.getX() + pc * barW + barW * 0.20f,
                                     chart.getBottom() - h,
                                     barW * 0.60f, h);

        if (isRoot)
        {
            g.setColour (k4ui::colour::primary.withAlpha (0.16f));
            g.fillRoundedRectangle (bar.expanded (2.0f, 0.0f), 4.0f);
        }

        g.setColour (isRoot ? k4ui::colour::primary : k4ui::colour::panelLight.brighter (0.20f));
        g.fillRoundedRectangle (bar, 3.0f);

        g.setColour (isRoot ? k4ui::colour::primary : k4ui::colour::textFaint);
        g.setFont (k4ui::font::value (9.0f * k));
        g.drawText (k4::notes::nameOf (pc),
                    Rectangle<float> (chart.getX() + pc * barW, chart.getBottom() + 3.0f,
                                      barW, 12.0f),
                    Justification::centred, false);
    }
}

void KeyFinderEditor::paintFileStrip (Graphics& g, Rectangle<int> area)
{
    auto r = area.toFloat().reduced (0.5f);
    g.setColour (dragHighlight ? k4ui::colour::primary.withAlpha (0.10f)
                               : k4ui::colour::panel.withAlpha (0.75f));
    g.fillRoundedRectangle (r, 9.0f);
    g.setColour (dragHighlight ? k4ui::colour::primary.withAlpha (0.85f)
                               : k4ui::colour::stroke.withAlpha (0.8f));
    g.drawRoundedRectangle (r, 9.0f, 1.0f);

    const float k = (float) area.getHeight() / 54.0f;
    auto R = [&] (int x, int y, int w, int h)
    {
        return Rectangle<int> (area.getX() + roundToInt (x * k), area.getY() + roundToInt (y * k),
                               roundToInt (w * k), roundToInt (h * k));
    };

    g.setColour (k4ui::colour::textFaint);
    g.setFont (k4ui::font::label (8.0f * k));
    g.drawText ("SOURCE", R (12, 6, 70, 10), Justification::centredLeft, false);

    const bool running = processor.isFileAnalysisRunning();
    const bool fileMode = processor.isFileMode();
    const bool hasError = processor.hasFileError();
    const String source = processor.getSourceName();
    const String length = fileMode ? formatLength (processor.getFileLengthSeconds()) : String();

    g.setColour (hasError ? k4ui::colour::red
                          : (fileMode || running ? k4ui::colour::text : k4ui::colour::textDim));
    g.setFont (k4ui::font::value (10.0f * k));

    // Ellipsis rather than shrink-to-fit, and a reserved slot on the right so
    // a long file name can never push the duration out of view.
    const int textW = length.isNotEmpty() ? 296 : 378;
    g.drawText (source, R (12, 18, textW, 16), Justification::centredLeft, true);

    if (length.isNotEmpty())
    {
        g.setColour (k4ui::colour::textFaint);
        g.drawText (length, R (314, 18, 76, 16), Justification::centredRight, false);
    }

    if (running)
    {
        const float p = jlimit (0.0f, 1.0f, processor.getFileProgress());
        auto bar = R (12, 46, 378, 3).toFloat();
        g.setColour (juce::Colours::white.withAlpha (0.08f));
        g.fillRoundedRectangle (bar, 1.5f * k);
        g.setColour (k4ui::colour::primary);
        g.fillRoundedRectangle (bar.withWidth (bar.getWidth() * p), 1.5f * k);
    }
    else if (! fileMode && ! hasError && ! dragHighlight)
    {
        g.setColour (k4ui::colour::textFaint.withAlpha (0.75f));
        g.setFont (k4ui::font::label (7.5f * k));
        g.drawText ("or drop an audio file on the window",
                    R (12, 36, 378, 10), Justification::centredLeft, false);
    }
}

//==============================================================================
void KeyFinderEditor::paint (Graphics& g)
{
    auto bounds = getLocalBounds().toFloat();

    ColourGradient bg (Colour (0xff08070d), 0.0f, 0.0f,
                       Colour (0xff17131f), 0.0f, bounds.getBottom(), false);
    g.setGradientFill (bg);
    g.fillAll();

    ColourGradient glow (k4ui::colour::primary.withAlpha (0.07f),
                         bounds.getCentreX(), -120.0f,
                         Colours::transparentBlack, bounds.getCentreX(), 260.0f, false);
    g.setGradientFill (glow);
    g.fillRect (bounds.withHeight (260.0f));

    // The KeyFinder sizes everything from sy by hand; keep the shared font
    // helper neutral even if another editor set it in this process.
    k4ui::font::setUiScale (1.0f);

    const float sx = bounds.getWidth() / designWidth;
    const float sy = bounds.getHeight() / designHeight;
    auto S = [sx, sy] (Rectangle<int> r)
    {
        return Rectangle<int> (roundToInt (r.getX() * sx), roundToInt (r.getY() * sy),
                               roundToInt (r.getWidth() * sx), roundToInt (r.getHeight() * sy));
    };

    // ---- wordmark --------------------------------------------------------
    const auto wordFont = k4ui::font::logo (24.0f * sy);
    const float wordX = 18.0f * sx;
    const float wordY = 5.0f * sy;
    const float wordH = 34.0f * sy;
    const float kusicW = wordFont.getStringWidthFloat ("K");
    const float usicW = wordFont.getStringWidthFloat ("USIC");

    g.setFont (wordFont);
    g.setColour (k4ui::colour::primary);
    g.drawText ("K", juce::Rectangle<float> (wordX, wordY, kusicW + 2.0f, wordH),
                Justification::centredLeft, false);

    g.setColour (k4ui::colour::text);
    g.drawText ("USIC", juce::Rectangle<float> (wordX + kusicW, wordY, usicW + 4.0f, wordH),
                Justification::centredLeft, false);

    g.setColour (k4ui::colour::textFaint);
    g.setFont (k4ui::font::label (8.0f * sy));
    g.drawText ("KEYFINDER  /  TEMPO", S ({ 19, 36, 260, 12 }),
                Justification::centredLeft, false);

    // ---- status chip -----------------------------------------------------
    const bool locked = lockButton.getToggleState();
    const bool running = processor.isFileAnalysisRunning();
    const bool fileMode = processor.isFileMode();
    const bool fileError = processor.hasFileError();
    const bool ready = locked || result.ready;

    const String status = locked ? "LOCKED"
                                 : (running ? "ANALYSING"
                                            : (fileError ? "FILE ERROR"
                                                         : (fileMode ? "FILE"
                                                                     : (result.ready ? "LIVE" : "LISTENING"))));

    auto chip = S ({ 432, 16, 112, 26 });
    const auto chipColour = fileError ? k4ui::colour::red : k4ui::colour::primary;
    g.setColour ((fileError || ready || running) ? chipColour.withAlpha (0.16f)
                                                 : juce::Colours::white.withAlpha (0.05f));
    g.fillRoundedRectangle (chip.toFloat(), 13.0f);
    g.setColour ((fileError || ready || running) ? chipColour : k4ui::colour::textFaint);
    g.setFont (k4ui::font::label (8.5f * sy));
    g.drawText (status, chip, Justification::centred, false);

    // ---- cards -----------------------------------------------------------
    paintKeyCard (g, S ({ 16, 64, 348, 160 }));
    paintBpmCard (g, S ({ 376, 64, 168, 160 }));
    paintChroma (g, S ({ 16, 236, 528, 158 }));
    paintFileStrip (g, S ({ 16, 406, 528, 54 }));

    // ---- transfer status / hint -----------------------------------------
    g.setColour (k4ui::colour::textDim);
    g.setFont (k4ui::font::label (8.5f * sy));
    g.drawFittedText (processor.getTransferStatus(), S ({ 146, 516, 396, 16 }),
                      Justification::centredLeft, 1);

    g.setColour (k4ui::colour::textFaint);
    g.setFont (k4ui::font::label (7.5f * sy));
    g.drawFittedText ("Live input, or load a file to scan its key and BPM.",
                      S ({ 146, 534, 396, 14 }), Justification::centredLeft, 1);

    // The custom text above is drawn at explicit sizes, but the child combo
    // boxes and buttons build their fonts through the shared helper. Hand it
    // the window scale now so they grow with the editor above 1x.
    k4ui::font::setUiScale (sy);
}

//==============================================================================
void KeyFinderEditor::resized()
{
    auto bounds = getLocalBounds().toFloat();
    const float sx = bounds.getWidth() / designWidth;
    const float sy = bounds.getHeight() / designHeight;
    auto S = [sx, sy] (Rectangle<int> r)
    {
        return Rectangle<int> (roundToInt (r.getX() * sx), roundToInt (r.getY() * sy),
                               roundToInt (r.getWidth() * sx), roundToInt (r.getHeight() * sy));
    };

    keyBox.setBounds  (S ({ 16, 470, 96, 30 }));
    modeBox.setBounds (S ({ 118, 470, 88, 30 }));
    lockButton.setBounds  (S ({ 212, 470, 78, 30 }));
    copyButton.setBounds  (S ({ 296, 470, 72, 30 }));
    sendButton.setBounds  (S ({ 374, 470, 170, 30 }));

    halfButton.setBounds   (S ({ 392, 186, 36, 22 }));
    onePointFiveButton.setBounds (S ({ 432, 186, 44, 22 }));
    doubleButton.setBounds (S ({ 480, 186, 42, 22 }));

    loadButton.setBounds (S ({ 404, 416, 80, 30 }));
    liveButton.setBounds (S ({ 490, 416, 48, 30 }));

    referenceKnob.setBounds (S ({ 16, 510, 116, 96 }));
    resetButton.setBounds   (S ({ 462, 568, 82, 30 }));
}
