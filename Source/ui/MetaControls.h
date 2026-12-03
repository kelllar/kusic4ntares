#pragma once

#include <JuceHeader.h>
#include "PluginProcessor.h"
#include "ui/Theme.h"
#include <array>

namespace k4ui
{

/** A segmented pill bound to an APVTS choice parameter. */
class ChoiceSegments : public juce::Component,
                       public juce::SettableTooltipClient
{
public:
    ChoiceSegments (Kusic4ntaresAudioProcessor&, const char* parameterId,
                    juce::StringArray labels);

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void refresh();

    void setAccent (juce::Colour c) { accent = c; repaint(); }

private:
    int selectedIndex() const;

    Kusic4ntaresAudioProcessor& processor;
    juce::String parameterId;
    juce::StringArray items;
    juce::Colour accent { k4ui::colour::metaAccent };
    int shownIndex = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ChoiceSegments)
};

/** A labelled on/off switch bound to an APVTS bool parameter. */
class BoolSwitch : public juce::Component,
                   public juce::SettableTooltipClient
{
public:
    BoolSwitch (Kusic4ntaresAudioProcessor&, const char* parameterId,
                const juce::String& label);

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void refresh();

    void setAccent (juce::Colour c) { accent = c; repaint(); }

private:
    bool isOn() const;

    Kusic4ntaresAudioProcessor& processor;
    juce::String parameterId, text;
    juce::Colour accent { k4ui::colour::metaAccent };
    int shownState = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BoolSwitch)
};

/** A thin, real pitch-deviation history strip. */
class HeatStrip : public juce::Component
{
public:
    HeatStrip() { bins.fill (0.0f); }

    void push (float cents);
    void decay();
    void clear();
    void swapWith (HeatStrip& other);
    void setAccent (juce::Colour c) { accent = c; repaint(); }

    void paint (juce::Graphics&) override;

private:
    static constexpr int numBins = 64;
    std::array<float, numBins> bins {};
    juce::Colour accent { k4ui::colour::metaAccent };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (HeatStrip)
};

/** A short history of processed output notes, drawn as fading ticks. */
class NoteHistory : public juce::Component
{
public:
    NoteHistory() { notes.fill (-1); }

    void push (int midiNote);
    void paint (juce::Graphics&) override;

    void setAccent (juce::Colour c) { accent = c; repaint(); }

private:
    static constexpr int slots = 48;
    std::array<int, slots> notes {};
    int write = 0;
    juce::Colour accent { k4ui::colour::metaAccent };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (NoteHistory)
};

} // namespace k4ui
