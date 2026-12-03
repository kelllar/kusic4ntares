#pragma once

#include <vector>
#include <cstdint>
#include <cmath>

namespace k4
{

/** Musical scale definitions.

    Each scale is a 12 bit mask of pitch classes relative to the tonic, bit 0
    being the tonic itself. The engine supports the scale set documented by the
    reference product plus a fully user editable custom mask.
*/
struct Scale
{
    const char* name;
    std::uint16_t mask;   // bit 0 = tonic
    bool  userEditable;
};

namespace scales
{
    enum Id
    {
        Chromatic = 0,
        Major,
        Minor,
        HarmonicMinor,
        MelodicMinor,
        Blues,
        PentatonicMajor,
        PentatonicMinor,
        Dorian,
        Phrygian,
        Lydian,
        Mixolydian,
        Locrian,
        Custom,
        NumScales
    };

    const Scale* table();
    int count();
}

/** Note utilities. Pitch is expressed as a fractional MIDI note number. */
namespace notes
{
    /** Reference tuning: A4 in Hz. 440 is standard, 415 baroque, 432 etc. */
    inline constexpr double defaultReferenceHz = 440.0;

    inline double hzToMidi (double hz, double referenceHz = defaultReferenceHz) noexcept
    {
        return 69.0 + 12.0 * std::log2 (hz / referenceHz);
    }

    inline double midiToHz (double midi, double referenceHz = defaultReferenceHz) noexcept
    {
        return referenceHz * std::exp2 ((midi - 69.0) / 12.0);
    }

    const char* nameOf (int midiNote) noexcept;

    /** Nearest allowed note (fractional MIDI) for a given scale.
        @param midi          detected pitch
        @param tonic         0..11
        @param mask          12 bit scale mask, bit 0 = tonic
        @param bypassMask    12 bit mask of pitch classes that must NOT be used
        @returns the allowed note closest in cents
    */
    double nearestScaleNote (double midi, int tonic, std::uint16_t mask,
                             std::uint16_t bypassMask = 0,
                             const std::uint32_t* perNoteMask = nullptr,
                             int perNoteBase = 24) noexcept;

    /** Nearest note that is actually allowed as a target.

        When `enabledMask` has any bit set it is the complete answer: notes not
        in the mask can never be chosen, even if the scale contains them, and
        notes in the mask are valid even outside the scale. When the mask is
        empty the scale alone decides, which is the state of a fresh instance.
    */
    double nearestAllowedNote (double midi, const std::uint32_t* enabledMask, int maskBase,
                               int tonic, std::uint16_t scaleMask) noexcept;

    /** True when the note is explicitly disabled in a 96-bit per-note mask. */
    inline bool maskHasAnyBit (const std::uint32_t* mask) noexcept
    {
        return mask != nullptr && (mask[0] | mask[1] | mask[2]) != 0;
    }

    inline bool noteEnabled (int midiNote, const std::uint32_t* mask, int base) noexcept
    {
        if (mask == nullptr) return false;
        const int bit = midiNote - base;
        if (bit < 0 || bit >= 96) return false;
        return ((mask[bit >> 5] >> (bit & 31)) & 1u) != 0;
    }

    inline bool noteDisabled (int midiNote, const std::uint32_t* mask, int base) noexcept
    {
        if (mask == nullptr) return false;
        const int bit = midiNote - base;
        if (bit < 0 || bit >= 96) return false;
        return ((mask[bit >> 5] >> (bit & 31)) & 1u) != 0;
    }
}

} // namespace k4
