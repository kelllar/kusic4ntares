#pragma once

#include <JuceHeader.h>

namespace k4ui
{

// Single source of truth for the version string drawn in the UI. Keep it in
// step with project()/juce_add_plugin() in CMakeLists.txt; do not bump here
// independently.
inline constexpr const char* version = "1.2.0";

namespace colour
{
    // Kusic Auto-Tune Suite: blurple on charcoal. The corrected pitch is the
    // hero (blurple); the raw detected pitch sits back in muted lavender.
    // Legacy on-disk folder names stay as they were so existing user presets,
    // favourites and the KeyFinder handshake keep working.
    // Aero Space 100 treatment: deep charcoal with a restrained teal accent.
    inline const juce::Colour background   { 0xff07090a };
    inline const juce::Colour panel        { 0xff111518 };
    inline const juce::Colour panelLight   { 0xff1a1f23 };
    inline const juce::Colour panelEdge    { 0xff232a2e };
    inline const juce::Colour stroke       { 0xff2b3338 };
    inline const juce::Colour text         { 0xffeef6f5 };
    inline const juce::Colour textDim      { 0xffb9c7ca };
    inline const juce::Colour textFaint    { 0xff8fa0a5 };

    inline const juce::Colour primary      { 0xff2fd8ce };   // teal accent
    inline const juce::Colour metaAccent   { 0xff7c6bff };   // META mode accent
    inline const juce::Colour metaPink     { 0xffd895d5 };   // META value ring
    inline const juce::Colour orbRing      { 0xffa38ecd };   // META orb violet ring
    inline const juce::Colour orbCore      { 0xff563d70 };   // META orb particle disc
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

    namespace detail
    {
        /** Families installed on this machine, enumerated once. */
        inline const juce::StringArray& families()
        {
            static const juce::StringArray names = juce::Font::findAllTypefaceNames();
            return names;
        }

        /** First installed family from the list; never a name that will fall back. */
        inline juce::String family (std::initializer_list<const char*> candidates)
        {
            for (auto* c : candidates)
                if (families().contains (c))
                    return c;

            return juce::Font::getDefaultSansSerifFontName();
        }

        /** Real style names for a family, cached: CoreText lookups are not free. */
        inline const juce::StringArray& styles (const juce::String& familyName)
        {
            static std::map<juce::String, juce::StringArray> cache;

            auto it = cache.find (familyName);
            if (it == cache.end())
                it = cache.emplace (familyName,
                                    juce::Font::findAllTypefaceStyles (familyName)).first;

            return it->second;
        }

        /** Builds a font only from weights that actually exist in the family.
            Requesting "SF Pro Text Medium" on a machine without SF Pro is what
            silently produced the default regular face everywhere. */
        inline juce::Font make (float size,
                                std::initializer_list<const char*> familyNames,
                                std::initializer_list<const char*> styleNames,
                                int flags)
        {
            const auto fam = family (familyNames);
            const auto& available = styles (fam);

            juce::String chosen;
            for (auto* s : styleNames)
                if (available.contains (s))
                {
                    chosen = s;
                    break;
                }

            if (chosen.isEmpty() && ! available.isEmpty())
                chosen = available[0];

            const float height = size * uiScale();

            return chosen.isEmpty()
                     ? juce::Font (juce::FontOptions (fam, height, flags))
                     : juce::Font (juce::FontOptions (fam, chosen, height));
        }
    }

    /** Headings: a real bold face, not a synthesised one. */
    inline juce::Font display (float size)
    {
        return detail::make (size,
                             { "SF Pro Display", "Helvetica Neue", "Avenir Next", "Lucida Grande" },
                             { "Bold", "Demi Bold", "Semibold", "Medium" },
                             juce::Font::plain)
            .withExtraKerningFactor (0.05f);
    }

    /** Wide-tracked uppercase micro labels. */
    inline juce::Font label (float size)
    {
        return detail::make (size,
                             { "SF Pro Text", "Helvetica Neue", "Avenir Next", "Lucida Grande" },
                             { "Medium", "Demi Bold", "Semibold", "Bold" },
                             juce::Font::plain)
            .withExtraKerningFactor (0.13f);
    }

    /** Knob names: medium weight with normal tracking, so long names fit. */
    inline juce::Font labelTight (float size)
    {
        return detail::make (size,
                             { "SF Pro Text", "Helvetica Neue", "Avenir Next", "Lucida Grande" },
                             { "Medium", "Demi Bold", "Semibold", "Bold" },
                             juce::Font::plain)
            .withExtraKerningFactor (0.02f);
    }

    /** Numerals: bold mono, so digits stay on a fixed grid and read strongly. */
    inline juce::Font value (float size)
    {
        return detail::make (size,
                             { "SF Mono", "Menlo", "Andale Mono", "Courier New" },
                             { "Bold", "Semibold", "Medium" },
                             juce::Font::plain);
    }

    /** The wordmark: geometric, single-storey 'a', tight tracking. */
    inline juce::Font logo (float size)
    {
        return detail::make (size,
                             { "Futura", "Avenir Next", "Helvetica Neue", "Lucida Grande" },
                             { "Bold", "Heavy", "Medium" },
                             juce::Font::plain)
            .withExtraKerningFactor (-0.012f);
    }

    /** The large note glyph: light rather than hairline, but a real weight. */
    inline juce::Font thin (float size)
    {
        return detail::make (size,
                             { "SF Pro Display", "Helvetica Neue", "Avenir Next" },
                             { "Light", "Thin", "Regular" },
                             juce::Font::plain);
    }

    inline juce::Font bold (float size)
    {
        return detail::make (size,
                             { "SF Pro Text", "Helvetica Neue", "Avenir Next", "Lucida Grande" },
                             { "Bold", "Demi Bold", "Semibold", "Medium" },
                             juce::Font::plain);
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
