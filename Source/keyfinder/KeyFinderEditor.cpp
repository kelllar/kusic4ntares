#include "KeyFinderEditor.h"

using namespace juce;

namespace
{
    constexpr float designWidth  = 520.0f;
    constexpr float designHeight = 500.0f;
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

    addAndMakeVisible (lockButton);
    addAndMakeVisible (copyButton);
    addAndMakeVisible (resetButton);
    addAndMakeVisible (sendButton);
    addAndMakeVisible (referenceKnob);

    referenceKnob.setValueFormatter ([] (double v) { return String (v, 1) + " Hz"; });
    referenceKnob.setTooltipText ("A4 reference used for detection and sent to Pitch Correction.");
    sliderAttachments.add (new AudioProcessorValueTreeState::SliderAttachment (
        processor.apvts, kfid::reference, referenceKnob.getSlider()));
    if (auto* p = processor.apvts.getParameter (kfid::reference))
        referenceKnob.setDefaultValue (
            p->getNormalisableRange().convertFrom0to1 (p->getDefaultValue()));

    sendButton.setTooltip ("Send the detected or locked key to every REA Tech Pitch Correction instance.");
    sendButton.onClick = [this] { processor.sendKey(); };

    lockButton.setTooltip ("Freeze the current detection so it stops following the audio.");
    copyButton.setTooltip ("Copy the key name to the clipboard, e.g. \"A minor\".");
    resetButton.setTooltip ("Clear the analysis and start listening again.");

    lockButton.setClickingTogglesState (true);
    buttonAttachments.add (new AudioProcessorValueTreeState::ButtonAttachment (
        processor.apvts, kfid::lock, lockButton));

    lockButton.onClick = [this]
    {
        if (lockButton.getToggleState())
        {
            // freeze whatever we are showing right now
            const auto r = processor.getResult();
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
    resetButton.onClick = [this] { processor.resetAnalysis(); };

    setResizable (true, true);
    setResizeLimits (416, 400, 1040, 1000);
    getConstrainer()->setFixedAspectRatio (designWidth / designHeight);
    setSize ((int) designWidth, (int) designHeight);

    startTimerHz (20);
}

KeyFinderEditor::~KeyFinderEditor()
{
    setLookAndFeel (nullptr);
}

//==============================================================================
void KeyFinderEditor::applyLockedKey()
{
    if (updatingCombos)
        return;

    // A manual change implies the user wants to keep it.
    if (! lockButton.getToggleState())
        lockButton.setToggleState (true, sendNotification);
}

void KeyFinderEditor::copyKeyToClipboard()
{
    const auto r = processor.getResult();
    const int root = lockButton.getToggleState()
        ? keyBox.getSelectedItemIndex()
        : r.root;
    const bool minor = lockButton.getToggleState()
        ? modeBox.getSelectedItemIndex() == 1
        : r.minor;

    const String text = String (k4::notes::nameOf (jlimit (0, 11, root)))
                        + (minor ? " minor" : " major");
    SystemClipboard::copyTextToClipboard (text);
}

//==============================================================================
void KeyFinderEditor::timerCallback()
{
    result = processor.getResult();

    // When unlocked, the combos mirror the live detection.
    if (! lockButton.getToggleState() && result.ready)
    {
        updatingCombos = true;
        keyBox.setSelectedId (result.root + 1, dontSendNotification);
        modeBox.setSelectedId (result.minor ? 2 : 1, dontSendNotification);
        updatingCombos = false;
    }

    repaint();
}

//==============================================================================
void KeyFinderEditor::paint (Graphics& g)
{
    auto bounds = getLocalBounds().toFloat();

    ColourGradient bg (Colour (0xff08070d), 0.0f, 0.0f,
                       Colour (0xff17131f), 0.0f, bounds.getBottom(), false);
    g.setGradientFill (bg);
    g.fillAll();

    ColourGradient glow (k4ui::colour::primary.withAlpha (0.08f),
                         bounds.getCentreX(), -120.0f,
                         Colours::transparentBlack, bounds.getCentreX(), 240.0f, false);
    g.setGradientFill (glow);
    g.fillRect (bounds.withHeight (240.0f));

    const float sx = bounds.getWidth() / designWidth;
    const float sy = bounds.getHeight() / designHeight;
    auto S = [sx, sy] (Rectangle<int> r)
    {
        return Rectangle<int> (roundToInt (r.getX() * sx), roundToInt (r.getY() * sy),
                               roundToInt (r.getWidth() * sx), roundToInt (r.getHeight() * sy));
    };

    // ---- wordmark --------------------------------------------------------
    g.setColour (k4ui::colour::primary);
    g.setFont (k4ui::font::display (23.0f * sy));
    g.drawText ("REA", S ({ 18, 6, 64, 30 }), Justification::centredLeft, false);

    g.setColour (k4ui::colour::text);
    g.setFont (k4ui::font::display (23.0f * sy));
    g.drawText ("TECH", S ({ 80, 6, 100, 30 }), Justification::centredLeft, false);

    g.setColour (k4ui::colour::textFaint);
    g.setFont (k4ui::font::label (8.5f * sy));
    g.drawText ("KEYFINDER", S ({ 20, 32, 200, 12 }), Justification::centredLeft, false);

    const bool locked = lockButton.getToggleState();

    // ---- key panel -------------------------------------------------------
    auto keyPanel = S ({ 16, 56, 488, 116 });
    k4ui::drawPanel (g, keyPanel.toFloat(), 9.0f, k4ui::colour::panel);

    const int root = locked ? keyBox.getSelectedItemIndex() : result.root;
    const bool minor = locked ? modeBox.getSelectedItemIndex() == 1 : result.minor;
    const bool ready = locked || result.ready;

    const String keyName = ready
        ? String (k4::notes::nameOf (jlimit (0, 11, root))) + (minor ? " minor" : " major")
        : String ("--");

    g.setColour (ready ? k4ui::colour::primary : k4ui::colour::textFaint);
    g.setFont (k4ui::font::bold (46.0f * sy));
    g.drawText (keyName, S ({ 36, 68, 300, 56 }), Justification::centredLeft, false);

    // confidence
    const float conf = locked ? 1.0f : result.confidence;
    auto confArea = S ({ 36, 128, 300, 12 });
    g.setColour (juce::Colours::white.withAlpha (0.10f));
    g.fillRoundedRectangle (confArea.toFloat(), 4.0f);
    g.setColour (locked ? k4ui::colour::primary : k4ui::colour::detected);
    g.fillRoundedRectangle (confArea.toFloat().withWidth (confArea.getWidth() * conf), 4.0f);

    g.setColour (k4ui::colour::textDim);
    g.setFont (k4ui::font::value (11.0f * sy));
    g.drawText (locked ? "LOCKED"
                       : String (roundToInt (conf * 100.0f)) + "% confident",
                S ({ 36, 144, 200, 14 }), Justification::centredLeft, false);

    // reference tuning in the corner
    g.setColour (k4ui::colour::textFaint);
    g.setFont (k4ui::font::label (8.5f * sy));
    g.drawText ("A4 REFERENCE", S ({ 372, 132, 112, 12 }), Justification::centredRight, false);
    g.setColour (k4ui::colour::primary);
    g.setFont (k4ui::font::value (13.0f * sy));
    g.drawText (String (processor.getReferenceHz(), 1) + " Hz",
                S ({ 372, 144, 112, 16 }), Justification::centredRight, false);

    // transfer status
    g.setColour (k4ui::colour::textDim);
    g.setFont (k4ui::font::label (9.0f * sy));
    g.drawText (processor.getTransferStatus(), S ({ 140, 440, 348, 20 }),
                Justification::centredLeft, false);

    // status chip
    const String status = locked ? "LOCKED" : result.status;
    auto chip = S ({ 372, 76, 112, 26 });
    g.setColour (ready ? k4ui::colour::primary.withAlpha (0.20f)
                       : juce::Colours::white.withAlpha (0.06f));
    g.fillRoundedRectangle (chip.toFloat(), 13.0f);
    g.setColour (ready ? k4ui::colour::primary : k4ui::colour::textFaint);
    g.setFont (k4ui::font::label (9.0f * sy));
    g.drawText (status.toUpperCase(), chip, Justification::centred, false);

    // ---- chromagram ------------------------------------------------------
    auto chromaPanel = S ({ 16, 182, 488, 170 });
    k4ui::drawPanel (g, chromaPanel.toFloat(), 9.0f, k4ui::colour::panel);
    k4ui::drawSectionTitle (g, S ({ 28, 190, 200, 14 }), "Pitch class energy");

    auto chart = S ({ 32, 212, 456, 112 }).toFloat();
    const float barW = chart.getWidth() / 12.0f;

    for (int pc = 0; pc < 12; ++pc)
    {
        const float v = result.ready ? result.chroma[pc] : 0.0f;
        const float h = jmax (2.0f, chart.getHeight() * jmin (1.0f, v * 6.0f));

        auto bar = Rectangle<float> (chart.getX() + pc * barW + barW * 0.18f,
                                     chart.getBottom() - h,
                                     barW * 0.64f, h);

        const bool isRoot = ready && ((pc - root + 12) % 12) == 0;
        g.setColour (isRoot ? k4ui::colour::primary : k4ui::colour::panelLight.brighter (0.22f));
        g.fillRoundedRectangle (bar, 3.0f);

        g.setColour (isRoot ? k4ui::colour::primary : k4ui::colour::textFaint);
        g.setFont (k4ui::font::value (10.0f * sy));
        g.drawText (k4::notes::nameOf (pc),
                    Rectangle<float> (chart.getX() + pc * barW, chart.getBottom() + 4.0f,
                                      barW, 14.0f),
                    Justification::centred, false);
    }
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

    keyBox.setBounds  (S ({ 16, 366, 96, 28 }));
    modeBox.setBounds (S ({ 120, 366, 88, 28 }));
    lockButton.setBounds  (S ({ 216, 366, 80, 28 }));
    copyButton.setBounds  (S ({ 304, 366, 72, 28 }));
    sendButton.setBounds  (S ({ 384, 366, 120, 28 }));
    referenceKnob.setBounds (S ({ 16, 402, 110, 92 }));
    resetButton.setBounds (S ({ 430, 410, 74, 28 }));
}
