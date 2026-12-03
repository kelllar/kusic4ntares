#include "ui/MetaControls.h"
#include <cmath>

namespace k4ui
{

ChoiceSegments::ChoiceSegments (Kusic4ntaresAudioProcessor& p, const char* id,
                                juce::StringArray labels)
    : processor (p), parameterId (id), items (std::move (labels))
{
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
    setRepaintsOnMouseActivity (true);
}

int ChoiceSegments::selectedIndex() const
{
    if (auto* p = processor.apvts.getRawParameterValue (parameterId))
        return juce::jlimit (0, juce::jmax (0, items.size() - 1),
                             juce::roundToInt (p->load()));
    return 0;
}

void ChoiceSegments::refresh()
{
    const int idx = selectedIndex();
    if (idx != shownIndex)
    {
        shownIndex = idx;
        repaint();
    }
}

void ChoiceSegments::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat().reduced (0.5f);
    const float radius = b.getHeight() * 0.5f;

    g.setColour (juce::Colour (0xff121214));
    g.fillRoundedRectangle (b, radius);
    g.setColour (juce::Colours::white.withAlpha (0.08f));
    g.drawRoundedRectangle (b, radius, 1.0f);

    if (items.isEmpty())
        return;

    const int idx = juce::jlimit (0, items.size() - 1, selectedIndex());
    const float segW = b.getWidth() / (float) items.size();

    for (int i = 0; i < items.size(); ++i)
    {
        juce::Rectangle<float> seg (b.getX() + segW * (float) i, b.getY(), segW, b.getHeight());
        if (i == idx)
        {
            auto active = seg.reduced (2.0f, 2.0f);
            g.setColour (accent.withAlpha (0.72f));
            g.fillRoundedRectangle (active, radius - 2.0f);
            g.setColour (accent.withAlpha (0.30f));
            g.drawRoundedRectangle (active, radius - 2.0f, 1.0f);
        }

        if (i > 0)
        {
            g.setColour (juce::Colours::black.withAlpha (0.45f));
            g.drawVerticalLine (juce::roundToInt (seg.getX()),
                                b.getY() + 4.0f, b.getBottom() - 4.0f);
        }

        g.setColour (i == idx ? juce::Colours::white : juce::Colour (0xff9c97a8));
        g.setFont (font::label (juce::jlimit (9.0f, 13.0f, b.getHeight() * 0.34f)));
        g.drawFittedText (items[i], seg.toNearestInt(),
                          juce::Justification::centred, 1);
    }
}

void ChoiceSegments::mouseDown (const juce::MouseEvent& e)
{
    if (items.isEmpty()) return;
    const int idx = juce::jlimit (0, items.size() - 1,
                                  (int) (e.position.x / juce::jmax (1.0f, (float) getWidth())
                                         * (float) items.size()));
    if (auto* p = processor.apvts.getParameter (parameterId))
        p->setValueNotifyingHost (p->getNormalisableRange().convertTo0to1 ((float) idx));
    shownIndex = idx;
    repaint();
}

//==============================================================================
BoolSwitch::BoolSwitch (Kusic4ntaresAudioProcessor& p, const char* id,
                        const juce::String& label)
    : processor (p), parameterId (id), text (label)
{
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
    setRepaintsOnMouseActivity (true);
}

bool BoolSwitch::isOn() const
{
    if (auto* p = processor.apvts.getRawParameterValue (parameterId))
        return p->load() > 0.5f;
    return false;
}

void BoolSwitch::refresh()
{
    const int state = isOn() ? 1 : 0;
    if (state != shownState)
    {
        shownState = state;
        repaint();
    }
}

void BoolSwitch::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat();

    const float switchW = juce::jmin (48.0f, b.getWidth() * 0.42f);
    const float switchH = juce::jmin (24.0f, b.getHeight() * 0.78f);
    auto track = juce::Rectangle<float> (switchW, switchH)
                     .withCentre ({ b.getRight() - switchW * 0.5f, b.getCentreY() });

    g.setColour (juce::Colour (0xffb7b3c2));
    g.setFont (font::label (juce::jlimit (9.0f, 11.5f, b.getHeight() * 0.42f)));
    g.drawFittedText (text, b.withTrimmedRight (switchW + 6.0f).toNearestInt(),
                      juce::Justification::centredRight, 1);

    const bool on = isOn();
    g.setColour (on ? accent.withAlpha (0.80f) : juce::Colour (0xff1a1a1e));
    g.fillRoundedRectangle (track, track.getHeight() * 0.5f);
    g.setColour (on ? accent : juce::Colours::white.withAlpha (0.18f));
    g.drawRoundedRectangle (track, track.getHeight() * 0.5f, 1.0f);

    const float knobR = track.getHeight() * 0.40f;
    const float knobX = on ? track.getRight() - knobR - 2.0f
                           : track.getX() + knobR + 2.0f;
    g.setColour (on ? juce::Colours::white : juce::Colour (0xff8d8899));
    g.fillEllipse (juce::Rectangle<float> (knobR * 2.0f, knobR * 2.0f)
                       .withCentre ({ knobX, track.getCentreY() }));
}

void BoolSwitch::mouseDown (const juce::MouseEvent&)
{
    if (auto* p = processor.apvts.getParameter (parameterId))
        p->setValueNotifyingHost (isOn() ? 0.0f : 1.0f);
    shownState = isOn() ? 1 : 0;
    repaint();
}

//==============================================================================
void HeatStrip::push (float cents)
{
    if (! std::isfinite (cents)) return;
    const float t = juce::jlimit (0.0f, 1.0f, (cents + 50.0f) / 100.0f);
    const int idx = juce::jlimit (0, numBins - 1, (int) std::round (t * (float) (numBins - 1)));
    bins[(size_t) idx] = juce::jmin (4.0f, bins[(size_t) idx] + 1.0f);
}

void HeatStrip::decay()
{
    for (auto& v : bins)
        v *= 0.94f;
}

void HeatStrip::clear()
{
    bins.fill (0.0f);
    repaint();
}

void HeatStrip::swapWith (HeatStrip& other)
{
    std::swap (bins, other.bins);
    repaint();
    other.repaint();
}

void HeatStrip::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    g.setColour (juce::Colour (0xff0a0a0c));
    g.fillRect (b);

    const float w = b.getWidth() / (float) numBins;
    for (int i = 0; i < numBins; ++i)
    {
        const float v = juce::jlimit (0.0f, 1.0f, bins[(size_t) i] / 3.0f);
        if (v <= 0.01f) continue;

        const float h = juce::jmax (1.5f, b.getHeight() * v);
        juce::Rectangle<float> bar (b.getX() + w * (float) i + 0.4f,
                                    b.getBottom() - h, juce::jmax (1.0f, w - 0.8f), h);
        g.setColour (accent.withAlpha (0.30f + 0.65f * v));
        g.fillRect (bar);
    }

    // dashed centre line
    g.setColour (juce::Colours::white.withAlpha (0.10f));
    for (float x = b.getX(); x < b.getRight(); x += 8.0f)
        g.drawLine (x, b.getBottom() - 0.5f, juce::jmin (x + 4.0f, b.getRight()), b.getBottom() - 0.5f, 1.0f);

    g.setColour (juce::Colours::white.withAlpha (0.10f));
    g.drawRect (b, 1.0f);
}

//==============================================================================
void NoteHistory::push (int midiNote)
{
    if (midiNote < 0) return;
    notes[(size_t) write] = ((midiNote % 12) + 12) % 12;
    write = (write + 1) % slots;
    repaint();
}

void NoteHistory::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    g.setColour (juce::Colour (0xff0a0a0c));
    g.fillRect (b);

    const float step = b.getWidth() / (float) slots;
    for (int i = 0; i < slots; ++i)
    {
        const int idx = (write - 1 - i + slots) % slots;
        const int pc = notes[(size_t) idx];
        if (pc < 0) continue;

        const float age = 1.0f - (float) i / (float) slots;
        const float x = b.getX() + step * (float) i + step * 0.5f;
        const float h = b.getHeight() * (0.25f + 0.75f * age);

        g.setColour (accent.withAlpha (0.12f + 0.55f * age));
        g.drawLine (x, b.getBottom(), x, b.getBottom() - h, juce::jmax (1.0f, step * 0.35f));
    }

    g.setColour (juce::Colours::white.withAlpha (0.10f));
    g.drawLine (b.getX(), b.getBottom() - 0.5f, b.getRight(), b.getBottom() - 0.5f, 1.0f);
}

} // namespace k4ui
