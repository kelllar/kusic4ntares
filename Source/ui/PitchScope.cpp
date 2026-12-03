#include "ui/PitchScope.h"

namespace k4ui
{

PitchScope::PitchScope (Kusic4ntaresAudioProcessor& p) : processor (p)
{
    setInterceptsMouseClicks (false, false);
    startTimerHz (30);
}

PitchScope::~PitchScope() { stopTimer(); }

void PitchScope::timerCallback()
{
    ScopePoint incoming[256];
    const int n = processor.readScope (incoming, 256);

    for (int i = 0; i < n; ++i)
    {
        points[writeIndex] = incoming[i];
        writeIndex = (writeIndex + 1) % history;
        count = juce::jmin (count + 1, history);
    }

    if (n > 0)
        repaint();
}

bool PitchScope::isScaleNote (int midi) const
{
    const int pc = ((midi % 12) + 12) % 12;
    const int rel = ((pc - currentKey) % 12 + 12) % 12;
    std::uint16_t mask = k4::scales::table()[juce::jlimit (0, k4::scales::count() - 1, currentScale)].mask;
    return ((mask >> rel) & 1) != 0;
}

float PitchScope::midiToY (float midi) const
{
    const float top = centre + span * 0.5f;
    return (top - midi) / span * (float) getHeight();
}

void PitchScope::resized() {}

void PitchScope::setDrawMode (bool shouldDraw)
{
    drawMode = shouldDraw;
    setInterceptsMouseClicks (drawMode, drawMode);
    setMouseCursor (drawMode ? juce::MouseCursor::CrosshairCursor
                             : juce::MouseCursor::NormalCursor);
}

float PitchScope::yToMidi (float y) const
{
    const float top = centre + span * 0.5f;
    return top - (y / (float) getHeight()) * span;
}

void PitchScope::mouseDown (const juce::MouseEvent& e)
{
    if (! drawMode || ! onDrawPoint) return;
    onDrawPoint (yToMidi ((float) e.y));
}

void PitchScope::mouseDrag (const juce::MouseEvent& e)
{
    if (! drawMode || ! onDrawPoint) return;
    onDrawPoint (yToMidi ((float) e.y));
}

void PitchScope::paint (juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat();

    // ---- backdrop --------------------------------------------------------
    juce::ColourGradient bg (juce::Colour (0xff08070d), 0.0f, 0.0f,
                             juce::Colour (0xff14111f), 0.0f, bounds.getBottom(), false);
    g.setGradientFill (bg);
    g.fillRoundedRectangle (bounds, 9.0f);

    g.setColour (juce::Colour (0xff2a2440));
    g.drawRoundedRectangle (bounds.reduced (0.5f), 9.0f, 1.0f);

    auto inner = bounds.reduced (1.0f);

    // ---- auto centre -----------------------------------------------------
    float target = centre;
    for (int i = 0; i < count; ++i)
    {
        const int idx = (writeIndex - 1 - i + history * 2) % history;
        if (points[idx].voiced && points[idx].outputMidi > 0.0f)
        {
            target = points[idx].outputMidi;
            break;
        }
    }
    centre += (target - centre) * 0.08f;

    // ---- musical grid ----------------------------------------------------
    const int lowNote = (int) std::floor (centre - span * 0.5f) - 1;
    const int highNote = (int) std::ceil (centre + span * 0.5f) + 1;

    // faint alternating octave bands keep the eye anchored without clutter
    for (int note = lowNote; note <= highNote; ++note)
    {
        if ((note % 12) != 0) continue;
        const float yTop = midiToY ((float) (note + 12));
        const float yBottom = midiToY ((float) note);
        if (yBottom < 0.0f || yTop > inner.getHeight()) continue;
        g.setColour (juce::Colours::white.withAlpha (0.022f));
        g.fillRect (inner.getX(), yTop, inner.getWidth(), yBottom - yTop);
    }

    for (int note = lowNote; note <= highNote; ++note)
    {
        const float y = midiToY ((float) note);
        if (y < 0.0f || y > inner.getHeight())
            continue;

        const bool inScale = isScaleNote (note);
        const bool isC = (note % 12) == 0;
        if (! (inScale || isC))
            continue;

        g.setColour (juce::Colours::white.withAlpha (isC ? 0.11f : 0.035f));
        g.drawHorizontalLine ((int) y, inner.getX(), inner.getRight());

        if (isC && y > 10.0f && y < inner.getHeight() - 10.0f)
        {
            g.setColour (juce::Colours::white.withAlpha (0.50f));
            g.setFont (font::bold (10.5f));
            g.drawText ("C" + juce::String (note / 12 - 1),
                        inner.getX() + 8.0f, y - 7.0f, 40.0f, 14.0f,
                        juce::Justification::centredLeft, false);
        }
    }

    // ---- traces ----------------------------------------------------------
    if (count > 1)
    {
        const int columns = juce::jmax (2, juce::roundToInt (inner.getWidth()));

        juce::Path detected, output;
        bool startedD = false, startedO = false;

        for (int i = 0; i < count; ++i)
        {
            const int idx = (writeIndex - count + i + history * 2) % history;
            const auto& p = points[idx];

            const float x = inner.getX() + (float) i / (float) (count - 1) * inner.getWidth();
            if (x < inner.getX())
                continue;

            if (p.voiced && p.detectedMidi > 0.0f)
            {
                const float y = midiToY (p.detectedMidi);
                if (! startedD) { detected.startNewSubPath (x, y); startedD = true; }
                else detected.lineTo (x, y);
            }
            else
            {
                startedD = false;
            }

            if (p.voiced && p.outputMidi > 0.0f)
            {
                const float y = midiToY (p.outputMidi);
                if (! startedO) { output.startNewSubPath (x, y); startedO = true; }
                else output.lineTo (x, y);
            }
            else
            {
                startedO = false;
            }
        }

        (void) columns;

        g.setColour (colour::amber.withAlpha (0.42f));
        g.strokePath (detected, juce::PathStrokeType (1.2f));

        // fill under the corrected trace
        if (! output.isEmpty())
        {
            juce::Path fill = output;
            fill.lineTo (inner.getRight(), inner.getBottom());
            fill.lineTo (inner.getX(), inner.getBottom());
            fill.closeSubPath();

            juce::ColourGradient fg (colour::cyan.withAlpha (0.16f), 0.0f, inner.getY(),
                                     colour::cyan.withAlpha (0.0f), 0.0f, inner.getBottom(), false);
            g.setGradientFill (fg);
            g.fillPath (fill);
        }

        g.setColour (colour::cyan.withAlpha (0.95f));
        g.strokePath (output, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved,
                                                    juce::PathStrokeType::rounded));
    }

    // ---- drawn target curve ---------------------------------------------
    const auto t = processor.getTelemetry();
    if (t.curveActive)
    {
        const float y = midiToY (t.curveCents / 100.0f);
        juce::Path dashed;
        dashed.startNewSubPath (inner.getX(), y);
        dashed.lineTo (inner.getRight(), y);

        const juce::PathStrokeType stroke (1.6f);
        const float dashes[2] = { 6.0f, 5.0f };
        stroke.createDashedStroke (dashed, dashed, dashes, 2);

        g.setColour (colour::primary.withAlpha (0.85f));
        g.fillPath (dashed);

        g.setColour (colour::primary);
        g.setFont (font::label (9.5f));
        g.drawText ("CURVE", inner.getX() + 8.0f, y - 14.0f, 60.0f, 12.0f,
                    juce::Justification::centredLeft, false);
    }

    // ---- now readout -----------------------------------------------------
    if (t.voiced)
    {
        const float y = midiToY (t.outputHz > 0.0f ? (float) k4::notes::hzToMidi (t.outputHz)
                                                   : centre);

        g.setColour (colour::cyan.withAlpha (0.25f));
        g.drawHorizontalLine ((int) y, inner.getX(), inner.getRight());

        const int note = t.targetNote;
        const juce::String name = juce::String (k4::notes::nameOf (note))
                                  + juce::String (note / 12 - 1);

        const double detectedMidi = k4::notes::hzToMidi (t.detectedHz);
        const double offset = (detectedMidi - (double) note) * 100.0;
        const bool inTune = std::abs (offset) < 5.0;

        auto box = juce::Rectangle<float> (inner.getRight() - 250.0f, inner.getY() + 6.0f,
                                           238.0f, 34.0f);
        g.setColour (juce::Colour (0xff07060c).withAlpha (0.82f));
        g.fillRoundedRectangle (box, 7.0f);
        g.setColour (colour::stroke.withAlpha (0.9f));
        g.drawRoundedRectangle (box, 7.0f, 1.0f);

        auto content = box.reduced (10.0f, 5.0f);
        auto row = content.removeFromTop (20.0f);

        g.setColour (colour::primary);
        g.setFont (font::bold (17.0f));
        g.drawText (name, row.removeFromLeft (54.0f), juce::Justification::centredLeft, false);

        g.setColour (colour::text);
        g.setFont (font::value (12.0f));
        g.drawText ((offset >= 0.0 ? "+" : "") + juce::String (juce::roundToInt (offset)) + " ct",
                    row.removeFromLeft (64.0f), juce::Justification::centredLeft, false);

        auto chip = row.removeFromRight (64.0f).withSizeKeepingCentre (62.0f, 16.0f);
        g.setColour (inTune ? colour::primary.withAlpha (0.24f)
                            : juce::Colours::white.withAlpha (0.06f));
        g.fillRoundedRectangle (chip, 8.0f);
        g.setColour (inTune ? colour::primary : colour::textFaint);
        g.setFont (font::label (8.5f));
        g.drawText (inTune ? "IN TUNE" : "TUNING", chip, juce::Justification::centred, false);

        auto bar = content.removeFromBottom (4.0f);
        g.setColour (juce::Colours::white.withAlpha (0.12f));
        g.fillRoundedRectangle (bar, 2.0f);
        g.setColour (juce::Colours::white.withAlpha (0.22f));
        g.fillRect (bar.withSizeKeepingCentre (1.0f, bar.getHeight() + 2.0f));

        const float norm = (float) juce::jlimit (-1.0, 1.0, offset / 50.0);
        const float cx = bar.getCentreX();
        g.setColour (inTune ? colour::primary : colour::detected);
        g.fillRoundedRectangle (juce::Rectangle<float> (cx, bar.getY(),
                                                        norm * bar.getWidth() * 0.5f,
                                                        bar.getHeight()), 2.0f);
    }

    // ---- confidence strip ------------------------------------------------
    auto strip = bounds.removeFromBottom (3.0f).reduced (10.0f, 0.0f);
    g.setColour (juce::Colours::white.withAlpha (0.06f));
    g.fillRect (strip);
    g.setColour (colour::cyan.withAlpha (0.7f));
    g.fillRect (strip.withWidth (strip.getWidth() * juce::jlimit (0.0f, 1.0f, t.confidence)));
}

} // namespace k4ui
