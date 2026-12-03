#pragma once

#include <JuceHeader.h>

namespace k4ui
{

namespace colour
{
    // REA Tech: blurple on charcoal. The corrected pitch is the hero (blurple);
    // the raw detected pitch sits back in muted lavender.
    // Aero Space 100 treatment: deep charcoal with a restrained teal accent.
    inline const juce::Colour background   { 0xff07090a };
    inline const juce::Colour panel        { 0xff111518 };
    inline const juce::Colour panelLight   { 0xff1a1f23 };
    inline const juce::Colour panelEdge    { 0xff232a2e };
    inline const juce::Colour stroke       { 0xff2b3338 };
    inline const juce::Colour text         { 0xffeef6f5 };
    inline const juce::Colour textDim      { 0xff95a5a8 };
    inline const juce::Colour textFaint    { 0xff5d6b70 };

    inline const juce::Colour primary      { 0xff2fd8ce };   // teal accent
    inline const juce::Colour primarySoft  { 0xff12615e };
    inline const juce::Colour detected     { 0xff8ff0ea };   // light teal
    inline const juce::Colour detectedSoft { 0xff2a6f6c };

    // legacy identifiers used across the UI
    inline const juce::Colour cyan         { primary };
    inline const juce::Colour amber        { detected };
    inline const juce::Colour cyanSoft     { primarySoft };
    inline const juce::Colour amberSoft    { detectedSoft };

    inline const juce::Colour red          { 0xffe0574f };
    inline const juce::Colour lime         { 0xffc8b45a };
}

namespace font
{
    /** One scale factor for the whole UI, set by the editor on resize. Sizes
        passed to these functions are design-space pixels. */
    inline float& uiScale() { static float s = 1.0f; return s; }
    inline void setUiScale (float s) noexcept { uiScale() = s; }

    inline juce::Font display (float size)
    {
        return juce::Font (juce::FontOptions ("SF Pro Text", size * uiScale(), juce::Font::plain))
            .withExtraKerningFactor (0.06f);
    }

    inline juce::Font label (float size)
    {
        return juce::Font (juce::FontOptions ("SF Pro Text", size * uiScale(), juce::Font::plain)
                               .withStyle ("Medium"))
            .withExtraKerningFactor (0.16f);
    }

    inline juce::Font value (float size)
    {
        // Semibold mono: the reference's numerals are substantial, not hairline,
        // and mono keeps digits on a fixed grid so values do not jitter.
        return juce::Font (juce::FontOptions ("SF Mono", size * uiScale(), juce::Font::plain)
                               .withStyle ("Semibold"));
    }

    /** Rounded geometric bold, the closest system face to the reference
        logo lettering (rounded terminals, geometric bowls, heavy weight). */
    inline juce::Font logo (float size)
    {
        return juce::Font (juce::FontOptions ("Arial Rounded MT Bold", size * uiScale(),
                                              juce::Font::plain))
            .withExtraKerningFactor (-0.01f);
    }

    inline juce::Font thin (float size)
    {
        return juce::Font (juce::FontOptions ("SF Pro Display", size * uiScale(), juce::Font::plain)
                               .withStyle ("Thin"));
    }

    inline juce::Font bold (float size)
    {
        return juce::Font (juce::FontOptions ("SF Pro Text", size * uiScale(), juce::Font::bold));
    }
}

/** Draws a rounded panel with a subtle top highlight. */
inline void drawPanel (juce::Graphics& g, juce::Rectangle<float> r, float corner = 8.0f,
                       juce::Colour fill = colour::panel)
{
    juce::ColourGradient grad (fill.brighter (0.035f), r.getX(), r.getY(),
                               fill.darker (0.25f), r.getX(), r.getBottom(), false);
    g.setGradientFill (grad);
    g.fillRoundedRectangle (r, corner);

    g.setColour (juce::Colours::white.withAlpha (0.05f));
    g.drawRoundedRectangle (r.reduced (0.5f), corner, 1.0f);
}

/** Dark brushed-metal panel: vertical gradient plus fine diagonal streaks. */
inline void drawBrushedPanel (juce::Graphics& g, juce::Rectangle<float> r, float corner,
                              juce::Colour base)
{
    juce::ColourGradient grad (base.brighter (0.06f), r.getX(), r.getY(),
                               base.darker (0.22f), r.getX(), r.getBottom(), false);
    g.setGradientFill (grad);
    g.fillRoundedRectangle (r, corner);

    {
        juce::Graphics::ScopedSaveState save (g);
        juce::Path clip;
        clip.addRoundedRectangle (r, corner);
        g.reduceClipRegion (clip);

        for (float x = r.getX() - r.getHeight(); x < r.getRight(); x += 8.0f)
        {
            g.setColour (juce::Colours::white.withAlpha (0.007f));
            g.drawLine (x, r.getBottom(), x + r.getHeight(), r.getY(), 1.0f);
        }

        for (float x = r.getX() - r.getHeight(); x < r.getRight(); x += 19.0f)
        {
            g.setColour (juce::Colours::black.withAlpha (0.07f));
            g.drawLine (x, r.getBottom(), x + r.getHeight(), r.getY(), 1.0f);
        }

        juce::ColourGradient sheen (juce::Colours::white.withAlpha (0.030f),
                                    r.getX(), r.getY(),
                                    juce::Colours::transparentBlack,
                                    r.getX(), r.getY() + r.getHeight() * 0.35f, false);
        g.setGradientFill (sheen);
        g.fillRect (r);
    }

    // ---- bevel: light top edge, dark bottom edge, outer drop shadow ----
    g.setColour (juce::Colours::black.withAlpha (0.55f));
    g.drawRoundedRectangle (r.translated (0.0f, 2.0f).reduced (0.5f), corner, 2.0f);

    g.setColour (juce::Colours::white.withAlpha (0.10f));
    g.drawRoundedRectangle (r.reduced (0.5f), corner, 1.2f);

    {
        juce::Graphics::ScopedSaveState save (g);
        juce::Path topEdge, bottomEdge;
        topEdge.addRoundedRectangle (r.reduced (1.0f), corner - 1.0f);
        g.reduceClipRegion (topEdge);
        g.setColour (juce::Colours::black.withAlpha (0.55f));
        g.fillRect (r.withHeight (3.0f).withY (r.getBottom() - 3.0f));
        g.setColour (juce::Colours::white.withAlpha (0.06f));
        g.fillRect (r.withHeight (2.0f));
    }
}

inline void drawSectionTitle (juce::Graphics& g, juce::Rectangle<int> area, const juce::String& title)
{
    g.setColour (colour::textFaint);
    g.setFont (font::label (10.0f));
    g.drawText (title.toUpperCase(), area, juce::Justification::centredLeft, false);
}

} // namespace k4ui
