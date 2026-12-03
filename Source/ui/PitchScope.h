#pragma once

#include <JuceHeader.h>
#include "ui/Theme.h"
#include "PluginProcessor.h"

namespace k4ui
{

/** Scrolling pitch display: detected pitch, corrected pitch and the musical
    grid the engine is correcting against. */
class PitchScope : public juce::Component,
                   public juce::SettableTooltipClient,
                   private juce::Timer
{
public:
    explicit PitchScope (Kusic4ntaresAudioProcessor&);
    ~PitchScope() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    void setKeyAndScale (int key, int scaleId) { currentKey = key; currentScale = scaleId; }

    void setDrawMode (bool shouldDraw);
    std::function<void (float midi)> onDrawPoint;

private:
    void timerCallback() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    float yToMidi (float y) const;
    float midiToY (float midi) const;
    bool isScaleNote (int midi) const;

    Kusic4ntaresAudioProcessor& processor;

    static constexpr int history = 640;
    ScopePoint points[history];
    int writeIndex = 0;
    int count = 0;

    float centre = 60.0f;
    float span = 14.0f;
    int currentKey = 0;
    int currentScale = 1;

    juce::Colour noteColour { k4ui::colour::text };
    bool drawMode = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PitchScope)
};

} // namespace k4ui
