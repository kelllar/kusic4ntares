#pragma once

#include <JuceHeader.h>
#include "ui/Theme.h"

namespace k4ui
{

/** Momentary HOLD, as in the reference: the pitch display and the detected
    pitch readout freeze only while the control is held down.

    The global mouse state is polled while held so a lost mouse-up (release
    outside the window, app deactivated, editor hidden) can never leave the
    display stuck.
*/
class HoldButton : public juce::Component,
                   public juce::SettableTooltipClient,
                   private juce::Timer
{
public:
    HoldButton()
    {
        setTooltip ("Hold to freeze the pitch display and the detected-pitch readout.");
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
        setRepaintsOnMouseActivity (true);
        setWantsKeyboardFocus (false);
    }

    /** Called whenever the held state changes. */
    std::function<void (bool)> onHoldChanged;

    bool isHeld() const noexcept { return held; }

    void setAccent (juce::Colour c) { accent = c; repaint(); }

    void setHeld (bool shouldBeHeld)
    {
        if (held == shouldBeHeld)
            return;

        held = shouldBeHeld;

        if (held) startTimerHz (30);
        else      stopTimer();

        repaint();

        if (onHoldChanged != nullptr)
            onHoldChanged (held);
    }

    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat().reduced (0.5f);
        const float radius = r.getHeight() * 0.5f;
        const bool hover = isMouseOver();

        if (held)
        {
            g.setColour (accent.withAlpha (0.10f));
            g.drawRoundedRectangle (r.expanded (1.5f), radius + 1.5f, 2.0f);
        }

        g.setColour (held ? accent.withAlpha (0.22f)
                          : juce::Colour (0xff0d1215).withAlpha (0.92f));
        g.fillRoundedRectangle (r, radius);

        g.setColour (held ? accent
                          : (hover ? k4ui::colour::textDim
                                   : juce::Colours::white.withAlpha (0.16f)));
        g.drawRoundedRectangle (r, radius, held ? 1.6f : 1.0f);

        g.setColour (held ? accent : k4ui::colour::textDim);
        g.setFont (k4ui::font::label (8.5f));
        g.drawText ("HOLD", getLocalBounds(), juce::Justification::centred, false);
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (e.mods.isLeftButtonDown())
            setHeld (true);
    }

    void mouseUp (const juce::MouseEvent&) override
    {
        setHeld (false);
    }

    void mouseExit (const juce::MouseEvent&) override
    {
        // A release outside the window may never arrive; drop the hold as soon
        // as the button is physically up.
        if (held && ! juce::ModifierKeys::getCurrentModifiers().isAnyMouseButtonDown())
            setHeld (false);
    }

    void visibilityChanged() override
    {
        if (! isVisible())
            setHeld (false);
    }

private:
    void timerCallback() override
    {
        if (! juce::ModifierKeys::getCurrentModifiers().isAnyMouseButtonDown())
            setHeld (false);
    }

    bool held = false;
    juce::Colour accent { k4ui::colour::primary };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (HoldButton)
};

} // namespace k4ui
