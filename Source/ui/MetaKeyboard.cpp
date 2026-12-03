#include "ui/MetaKeyboard.h"

namespace k4ui
{
namespace
{
    constexpr int whitePcs[7] = { 0, 2, 4, 5, 7, 9, 11 };   // C D E F G A B
    constexpr int blackPcs[5] = { 1, 3, 6, 8, 10 };          // C# D# F# G# A#
    constexpr int blackAfterWhite[5] = { 0, 1, 3, 4, 5 };    // boundary index
}

MetaKeyboard::MetaKeyboard (Kusic4ntaresAudioProcessor& p) : processor (p)
{
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
    setRepaintsOnMouseActivity (true);
    setTooltip ("Click a note to enable or disable that pitch class.");
}

juce::Rectangle<float> MetaKeyboard::whiteKeyRect (int i) const
{
    const float w = (float) getWidth() / 7.0f;
    return { w * (float) i, 0.0f, w - 1.0f, (float) getHeight() };
}

juce::Rectangle<float> MetaKeyboard::blackKeyRect (int i) const
{
    const float w = (float) getWidth() / 7.0f;
    const float bw = w * 0.58f;
    const float x = w * (float) (blackAfterWhite[i] + 1) - bw * 0.5f;
    return { x, 0.0f, bw, (float) getHeight() * 0.62f };
}

int MetaKeyboard::keyAt (juce::Point<int> pos) const
{
    const juce::Point<float> p = pos.toFloat();

    for (int i = 0; i < 5; ++i)
        if (blackKeyRect (i).contains (p))
            return blackPcs[i];

    for (int i = 0; i < 7; ++i)
        if (whiteKeyRect (i).contains (p))
            return whitePcs[i];

    return -1;
}

void MetaKeyboard::setTargetNote (int midiNote)
{
    const int pc = midiNote >= 0 ? ((midiNote % 12) + 12) % 12 : -1;
    if (pc != targetPc)
    {
        targetPc = pc;
        repaint();
    }
}

void MetaKeyboard::mouseMove (const juce::MouseEvent& e)
{
    const int pc = keyAt (e.getPosition());
    if (pc != hoveredPc)
    {
        hoveredPc = pc;
        repaint();
    }
}

void MetaKeyboard::mouseExit (const juce::MouseEvent&)
{
    hoveredPc = -1;
    repaint();
}

void MetaKeyboard::mouseDown (const juce::MouseEvent& e)
{
    const int pc = keyAt (e.getPosition());
    if (pc >= 0 && onKeyClicked)
        onKeyClicked (pc);

    repaint();
}

void MetaKeyboard::paint (juce::Graphics& g)
{
    const int keyRoot = (int) processor.apvts.getRawParameterValue (pid::key)->load();

    // ---- white keys ------------------------------------------------------
    for (int i = 0; i < 7; ++i)
    {
        const int pc = whitePcs[i];
        const int note = 60 + pc;
        const bool enabled = processor.isNoteAllowed (note);
        const bool hover = (pc == hoveredPc);
        auto r = whiteKeyRect (i);

        const auto top = enabled ? juce::Colour (0xffcbb8ef) : juce::Colour (0xff6f6685);
        const auto bottom = enabled ? juce::Colour (0xff8c6fe0) : juce::Colour (0xff4c4560);

        juce::ColourGradient kg (top, r.getX(), r.getY(), bottom, r.getX(), r.getBottom(), false);
        g.setGradientFill (kg);
        g.fillRect (r);

        if (hover)
        {
            g.setColour (juce::Colours::white.withAlpha (0.12f));
            g.fillRect (r);
        }

        g.setColour (juce::Colours::black.withAlpha (0.55f));
        g.drawRect (r, 1.0f);

        // upper lip light
        g.setColour (juce::Colours::white.withAlpha (0.22f));
        g.drawLine (r.getX() + 2.0f, r.getY() + 1.5f,
                    r.getRight() - 2.0f, r.getY() + 1.5f, 1.0f);

        // target bar
        if (pc == targetPc && enabled)
        {
            const float barW = juce::jmax (4.0f, r.getWidth() * 0.055f);
            auto bar = juce::Rectangle<float> (barW, r.getHeight() * 0.58f)
                           .withCentre ({ r.getCentreX(), r.getY() + r.getHeight() * 0.32f });
            g.setColour (accent.withAlpha (0.20f));
            g.fillRect (bar.expanded (barW * 0.9f, 2.0f));
            g.setColour (juce::Colour (0xffd9f2ff));
            g.fillRect (bar);
        }

        // label at the top of the key
        auto label = r.removeFromTop (juce::jmax (20.0f, r.getHeight() * 0.16f));
        g.setColour (enabled ? juce::Colour (0xff2b2340) : juce::Colour (0xff241f33));
        g.setFont (font::bold (juce::jlimit (10.0f, 16.0f, r.getWidth() * 0.105f)));
        g.drawText (k4::notes::nameOf (note), label, juce::Justification::centred, false);
    }

    // ---- black keys ------------------------------------------------------
    for (int i = 0; i < 5; ++i)
    {
        const int pc = blackPcs[i];
        const int note = 60 + pc;
        const bool enabled = processor.isNoteAllowed (note);
        const bool hover = (pc == hoveredPc);
        auto r = blackKeyRect (i);

        const auto top = enabled ? juce::Colour (0xff3b2b5a) : juce::Colour (0xff241d34);
        const auto bottom = enabled ? juce::Colour (0xff181022) : juce::Colour (0xff100b18);

        juce::ColourGradient kg (top, r.getX(), r.getY(), bottom, r.getX(), r.getBottom(), false);
        g.setGradientFill (kg);
        g.fillRect (r);

        if (hover)
        {
            g.setColour (juce::Colours::white.withAlpha (0.10f));
            g.fillRect (r);
        }

        g.setColour (juce::Colours::black.withAlpha (0.85f));
        g.drawRect (r, 1.0f);
        g.setColour (juce::Colours::white.withAlpha (0.10f));
        g.drawLine (r.getX() + 2.0f, r.getY() + 1.5f,
                    r.getRight() - 2.0f, r.getY() + 1.5f, 1.0f);

        if (pc == targetPc && enabled)
        {
            const float barW = juce::jmax (3.0f, r.getWidth() * 0.075f);
            auto bar = juce::Rectangle<float> (barW, r.getHeight() * 0.52f)
                           .withCentre ({ r.getCentreX(), r.getY() + r.getHeight() * 0.30f });
            g.setColour (accent.withAlpha (0.22f));
            g.fillRect (bar.expanded (barW * 0.9f, 2.0f));
            g.setColour (juce::Colour (0xffd9f2ff));
            g.fillRect (bar);
        }

        auto label = r.removeFromTop (juce::jmax (17.0f, r.getHeight() * 0.20f));
        g.setColour (enabled ? juce::Colour (0xffe8e1f4) : juce::Colour (0xff8d829f));
        g.setFont (font::bold (juce::jlimit (9.0f, 13.0f, r.getWidth() * 0.14f)));
        g.drawText (k4::notes::nameOf (note), label, juce::Justification::centred, false);
    }

    juce::ignoreUnused (keyRoot);
}

} // namespace k4ui
