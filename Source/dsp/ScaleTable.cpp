#include "dsp/ScaleTable.h"

#include <cmath>
#include <algorithm>

namespace k4
{

namespace scales
{
    static const Scale scaleTable[] =
    {
        { "Chromatic",        0x0FFF, false },  // 0 1 2 3 4 5 6 7 8 9 10 11
        { "Major",            0x0AB5, false },  // 0 2 4 5 7 9 11
        { "Minor",            0x05AD, false },  // 0 2 3 5 7 8 10
        { "Harmonic Minor",   0x09AD, false },  // 0 2 3 5 7 8 11
        { "Melodic Minor",    0x0AAD, false },  // 0 2 3 5 7 9 11 (ascending)
        { "Blues",            0x04E9, false },  // 0 3 5 6 7 10
        { "Pentatonic Major", 0x0295, false },  // 0 2 4 7 9
        { "Pentatonic Minor", 0x04A9, false },  // 0 3 5 7 10
        { "Dorian",           0x06AD, false },  // 0 2 3 5 7 9 10
        { "Phrygian",         0x05AB, false },  // 0 1 3 5 7 8 10
        { "Lydian",           0x0AD5, false },  // 0 2 4 6 7 9 11
        { "Mixolydian",       0x06B5, false },  // 0 2 4 5 7 9 10
        { "Locrian",          0x056B, false },  // 0 1 3 5 6 8 10
        { "Custom",           0x0FFF, true  },
    };

    const Scale* table() { return scaleTable; }
    int count() { return (int) (sizeof (scaleTable) / sizeof (scaleTable[0])); }
}

namespace notes
{
    const char* nameOf (int midiNote) noexcept
    {
        static const char* names[] = { "C", "C#", "D", "D#", "E", "F",
                                       "F#", "G", "G#", "A", "A#", "B" };
        const int pc = ((midiNote % 12) + 12) % 12;
        return names[pc];
    }

    double nearestScaleNote (double midi, int tonic, std::uint16_t mask,
                             std::uint16_t bypassMask,
                             const std::uint32_t* perNoteMask,
                             int perNoteBase) noexcept
    {
        // Normalise the mask: bit 0 is the tonic pitch class.
        if (mask == 0)
            mask = 0x0FFF;

        const int rounded = (int) std::lround (midi);

        double best = midi;
        double bestDistance = 1e9;

        // A scale note is always within 6 semitones, but we scan 12 to be safe
        // with sparse masks.
        for (int offset = -7; offset <= 7; ++offset)
        {
            const int candidate = rounded + offset;
            const int pc = ((candidate % 12) + 12) % 12;
            const int rel = ((pc - tonic) % 12 + 12) % 12;

            if (((mask >> rel) & 1) == 0)
                continue;
            if (((bypassMask >> rel) & 1) != 0)
                continue;
            if (noteDisabled (candidate, perNoteMask, perNoteBase))
                continue;

            const double distance = std::abs ((double) candidate - midi);
            // Strictly closer wins; on a tie prefer the lower note, which is
            // the convention used by most tuners.
            if (distance < bestDistance - 1e-9
                || (std::abs (distance - bestDistance) < 1e-9 && candidate < best))
            {
                bestDistance = distance;
                best = (double) candidate;
            }
        }

        return best;
    }

    double nearestAllowedNote (double midi, const std::uint32_t* enabledMask, int maskBase,
                               int tonic, std::uint16_t scaleMask) noexcept
    {
        const bool explicitSet = maskHasAnyBit (enabledMask);

        auto allowed = [&] (int note)
        {
            if (explicitSet)
                return noteEnabled (note, enabledMask, maskBase);

            const int pc = ((note % 12) + 12) % 12;
            const int rel = ((pc - tonic) % 12 + 12) % 12;
            return ((scaleMask >> rel) & 1) != 0;
        };

        const int rounded = (int) std::lround (midi);
        double best = midi;
        double bestDistance = 1e9;

        for (int offset = -12; offset <= 12; ++offset)
        {
            const int candidate = rounded + offset;
            if (! allowed (candidate))
                continue;

            const double distance = std::abs ((double) candidate - midi);
            if (distance < bestDistance - 1e-9
                || (std::abs (distance - bestDistance) < 1e-9 && candidate < best))
            {
                bestDistance = distance;
                best = (double) candidate;
            }
        }

        return best;
    }
}

} // namespace k4
