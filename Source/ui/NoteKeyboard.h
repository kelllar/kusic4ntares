#pragma once

#include <JuceHeader.h>
#include "PluginProcessor.h"
#include "ui/Theme.h"

namespace k4ui
{

/** 78-note keyboard strip (C1 .. F#7).

    Every note can be enabled or disabled individually. With Octave Sync on, an
    edit applies to that pitch class in every octave, which is the behaviour of
    a classic tuning keyboard. In Force mode a click pins the output to that
    note instead of toggling it.
*/
class NoteKeyboard : public juce::Component,
                     public juce::SettableTooltipClient,
                     private juce::Timer
{
public:
    explicit NoteKeyboard (Kusic4ntaresAudioProcessor&);
    ~NoteKeyboard() override;

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;

    std::function<void (int midiNote)> onNoteClicked;
    std::function<void (int midiNote)> onNoteReleased;
    void setForceMode (bool shouldForce) { forceMode = shouldForce; repaint(); }
    void setAccent (juce::Colour c) { accent = c; repaint(); }
    void setShowLabels (bool shouldShow) { showLabels = shouldShow; repaint(); }

    static constexpr int firstNote = 24;    // C1
    static constexpr int noteCount = 78;    // C1 .. F#7

private:
    void timerCallback() override;
    int noteAt (juce::Point<int>) const;
    struct KeyGeom { float x = 0, w = 0, h = 0; bool black = false; };
    KeyGeom geomFor (int index) const;
    int whiteKeys() const;
    bool isBlackKey (int midiNote) const;

    Kusic4ntaresAudioProcessor& processor;

    int hovered = -1;
    int targetNote = -1;
    int pressedNote = -1;   // note held by the current mouse press, if any
    bool forceMode = false;
    bool showLabels = true;
    juce::Colour accent { k4ui::colour::primary };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (NoteKeyboard)
};

} // namespace k4ui
