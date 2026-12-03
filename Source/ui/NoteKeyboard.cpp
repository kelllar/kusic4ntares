#include "ui/NoteKeyboard.h"

namespace k4ui
{

NoteKeyboard::NoteKeyboard (Kusic4ntaresAudioProcessor& p) : processor (p)
{
    startTimerHz (20);
}

NoteKeyboard::~NoteKeyboard() { stopTimer(); }

void NoteKeyboard::timerCallback()
{
    const int note = processor.getTelemetry().targetNote;
    if (note != targetNote)
    {
        targetNote = note;
        repaint();
    }
}

bool NoteKeyboard::isBlackKey (int midiNote) const
{
    const int pc = ((midiNote % 12) + 12) % 12;
    return pc == 1 || pc == 3 || pc == 6 || pc == 8 || pc == 10;
}

int NoteKeyboard::whiteKeys() const
{
    int n = 0;
    for (int i = 0; i < noteCount; ++i)
        if (! isBlackKey (firstNote + i)) ++n;
    return juce::jmax (1, n);
}

NoteKeyboard::KeyGeom NoteKeyboard::geomFor (int index) const
{
    const int note = firstNote + index;
    const bool black = isBlackKey (note);

    int whitesBefore = 0;
    for (int i = 0; i < index; ++i)
        if (! isBlackKey (firstNote + i)) ++whitesBefore;

    const float whiteW = (float) getWidth() / (float) whiteKeys();
    const float H = (float) getHeight();

    if (black)
    {
        const float bw = whiteW * 0.58f;
        return { whitesBefore * whiteW - bw * 0.5f, bw, H * 0.62f, true };
    }
    return { whitesBefore * whiteW, whiteW, H, false };
}

int NoteKeyboard::noteAt (juce::Point<int> pos) const
{
    if (getWidth() <= 0) return -1;
    const juce::Point<float> p = pos.toFloat();

    // black keys sit on top, so test them first (right to left)
    for (int i = noteCount - 1; i >= 0; --i)
    {
        if (! isBlackKey (firstNote + i)) continue;
        const auto g = geomFor (i);
        if (p.x >= g.x && p.x < g.x + g.w && p.y < g.h) return firstNote + i;
    }
    for (int i = noteCount - 1; i >= 0; --i)
    {
        if (isBlackKey (firstNote + i)) continue;
        const auto g = geomFor (i);
        if (p.x >= g.x && p.x < g.x + g.w) return firstNote + i;
    }
    return -1;
}

void NoteKeyboard::mouseMove (const juce::MouseEvent& e)
{
    const int n = noteAt (e.getPosition());
    if (n != hovered) { hovered = n; repaint(); }
}

void NoteKeyboard::mouseExit (const juce::MouseEvent&)
{
    hovered = -1;
    repaint();
}

void NoteKeyboard::mouseDown (const juce::MouseEvent& e)
{
    const int note = noteAt (e.getPosition());
    if (note < 0)
        return;

    if (onNoteClicked)
        onNoteClicked (note);

    repaint();
}

void NoteKeyboard::mouseUp (const juce::MouseEvent& e)
{
    const int note = noteAt (e.getPosition());
    if (note >= 0 && onNoteReleased)
        onNoteReleased (note);
}

void NoteKeyboard::paint (juce::Graphics& g)
{
    const bool sync = processor.apvts.getRawParameterValue (pid::octaveSync)->load() > 0.5f;
    const int targetPc = targetNote >= 0 ? ((targetNote % 12) + 12) % 12 : -1;
    const int forced = (int) processor.apvts.getRawParameterValue (pid::forcedNote)->load();

    const int bypassMask = (int) processor.apvts.getRawParameterValue (pid::bypassMask)->load();

    // The scale's own membership, so a key can tell "in the scale" from
    // "manually changed by the user".
    const int scaleId = (int) processor.apvts.getRawParameterValue (pid::scale)->load();
    const int keyRoot = (int) processor.apvts.getRawParameterValue (pid::key)->load();
    const int scaleMask = scaleId == (int) k4::scales::Custom
                            ? (int) processor.apvts.getRawParameterValue (pid::customMask)->load()
                            : (int) k4::scales::table()[juce::jlimit (0, k4::scales::count() - 1, scaleId)].mask;

    g.setColour (juce::Colour (0xff05060a));
    g.fillRect (getLocalBounds());

    // white keys first, then the black keys layered above them
    for (int pass = 0; pass < 2; ++pass)
    {
        for (int i = 0; i < noteCount; ++i)
        {
            const int note = firstNote + i;
            const int pc = ((note % 12) + 12) % 12;
            const bool black = isBlackKey (note);
            if ((pass == 0) == black) continue;

            const auto geom = geomFor (i);
            juce::Rectangle<float> r (geom.x, 0.0f,
                                      juce::jmax (1.0f, geom.w - (black ? 0.0f : 1.0f)), geom.h);

            const bool enabled = processor.isNoteAllowed (note);
            const bool isForced = (forced >= 0 && note == forced);
            const bool isTarget = (pc == targetPc) && (sync || note == targetNote);

            juce::Colour top, bottom;
            if (black)
            {
                top    = enabled ? juce::Colour (0xff16323f) : juce::Colour (0xff221d2e);
                bottom = enabled ? juce::Colour (0xff0a1218) : juce::Colour (0xff14111c);
            }
            else
            {
                top    = enabled ? juce::Colour (0xfff2f0f7) : juce::Colour (0xff6d6882);
                bottom = enabled ? juce::Colour (0xffcfcbdb) : juce::Colour (0xff575270);
            }

            juce::ColourGradient kg (top, r.getX(), r.getY(), bottom, r.getX(), r.getBottom(), false);
            g.setGradientFill (kg);
            g.fillRect (r);

            g.setColour (juce::Colours::black.withAlpha (black ? 0.92f : 0.45f));
            g.drawRect (r, 1.0f);

            const int rel = ((pc - keyRoot) % 12 + 12) % 12;
            const bool inScale = ((scaleMask >> rel) & 1) != 0;
            const bool bypassed = (bypassMask & (1 << pc)) != 0;
            const bool changed = (enabled != inScale) || bypassed;

            if (bypassed)
            {
                g.setColour (juce::Colours::black.withAlpha (0.30f));
                g.fillRect (r);
            }

            // Orange marks a key the user changed by hand (added, removed or
            // bypassed). A normal in-scale key stays plain, like the reference.
            {
                const float barW = juce::jmax (3.0f, r.getWidth() * 0.14f);
                auto bar = r.withWidth (barW).withHeight (r.getHeight() * 0.62f);

                if (isForced)
                {
                    g.setColour (colour::primary);
                    g.fillRect (bar);
                    g.setColour (colour::primary.withAlpha (0.85f));
                    g.drawRect (r.reduced (1.0f), 2.0f);
                }
                else if (changed)
                {
                    g.setColour (juce::Colour (0xffd99a4e));
                    g.fillRect (bar);
                }
            }

            if (isTarget && enabled)
            {
                g.setColour (juce::Colour (0xffbfefff).withAlpha (0.22f));
                g.fillRect (r);
                g.setColour (juce::Colour (0xffbfefff));
                g.drawRect (r.reduced (1.5f), 1.5f);
            }

            if (note == hovered)
            {
                g.setColour (juce::Colours::white.withAlpha (0.16f));
                g.fillRect (r);
            }

            // note names sit at the foot of the white keys, like a real keyboard
            if (! black && r.getWidth() > 13.0f)
            {
                auto label = r.removeFromBottom (15.0f).withTrimmedBottom (5.0f);
                const bool isC = (pc == 0);
                g.setColour (enabled ? (isC ? juce::Colour (0xff2b2740)
                                            : juce::Colour (0xff565070))
                                     : juce::Colour (0xff35304a));
                g.setFont (isC ? font::bold (juce::jlimit (8.0f, 11.0f, r.getWidth() * 0.44f))
                               : font::value (juce::jlimit (7.5f, 10.0f, r.getWidth() * 0.40f)));
                g.drawText (isC ? "C" + juce::String (note / 12 - 1)
                                : juce::String (k4::notes::nameOf (pc)),
                            label, juce::Justification::centred, false);
            }
        }
    }

    // soft shadow above the keys, so the keyboard reads as a separate surface
    {
        juce::ColourGradient sh (juce::Colours::black.withAlpha (0.55f),
                                 0.0f, 0.0f,
                                 juce::Colours::transparentBlack,
                                 0.0f, 10.0f, false);
        g.setGradientFill (sh);
        g.fillRect (0.0f, 0.0f, (float) getWidth(), 10.0f);
    }

    g.setColour (colour::stroke.withAlpha (0.6f));
    g.drawRect (getLocalBounds(), 1);
}

} // namespace k4ui
