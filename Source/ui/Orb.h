#pragma once

#include <JuceHeader.h>
#include "ui/Theme.h"

namespace k4ui
{

/** The MetaTune Orb.

    A cached particle halo, a violet ring and an animated, irregular fluid core.
    Motion is driven by the editor timer (one timer for the whole editor) and
    gently responds to the processed level. No allocation happens in paint().
*/
class Orb : public juce::Component
{
public:
    Orb();
    ~Orb() override = default;

    /** Advances the fluid phase. `energy` is 0..1 from the engine telemetry. */
    void tick (float energy);

    void setValues (float speed, float amount)
    {
        speed01 = juce::jlimit (0.0f, 1.0f, speed);
        amount01 = juce::jlimit (0.0f, 1.0f, amount);
        repaint();
    }

    float getSpeed01() const noexcept { return speed01; }
    float getAmount01() const noexcept { return amount01; }

    std::function<void (float)> onSpeedChanged;
    std::function<void (float)> onAmountChanged;

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;

private:
    void buildTextures();
    juce::Path makeBlob (juce::Point<float> centre, float radius) const;

    juce::Image haloTexture;
    juce::Image coreTexture;

    float speed01 = 0.80f, amount01 = 1.0f;
    float phase = 0.0f;
    float energy = 0.0f;
    double lastTickMs = 0.0;

    bool draggingSpeed = false, draggingAmount = false;
    float dragStartY = 0.0f, startSpeed = 0.0f, startAmount = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Orb)
};

} // namespace k4ui
