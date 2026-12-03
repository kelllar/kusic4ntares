#pragma once

#include <atomic>
#include <cstdint>
#include <vector>

#include "dsp/PitchDetector.h"
#include "dsp/Psola.h"
#include "dsp/FormantCorrector.h"
#include "dsp/ScaleTable.h"

namespace k4
{

/** Vocal range presets. Each one tunes the pitch tracker and the amount of
    latency the correction engine needs.
*/
struct VocalRange
{
    const char* name;
    float minF0;
    float maxF0;
};

/** A user-drawn target-pitch curve over the audio timeline.

    The UI appends points stamped with the current sample position; the audio
    thread reads them with a binary search. Single producer, single consumer, no
    locks and no allocation.
*/
class PitchCurve
{
public:
    static constexpr int capacity = 1024;

    void reset() noexcept
    {
        generation.fetch_add (1, std::memory_order_release);
        writeIndex.store (0, std::memory_order_release);
    }

    void addPoint (int64_t sample, float midiCents) noexcept
    {
        const int index = writeIndex.load (std::memory_order_relaxed);
        if (index >= capacity)
            return;
        points[index].sample = sample;
        points[index].cents = midiCents;
        writeIndex.store (index + 1, std::memory_order_release);
    }

    bool empty() const noexcept { return writeIndex.load (std::memory_order_acquire) == 0; }
    int  size() const noexcept { return writeIndex.load (std::memory_order_acquire); }

    /** Value at a sample position, or false when the curve does not cover it. */
    bool lookup (int64_t sample, float& out) const noexcept
    {
        const int n = writeIndex.load (std::memory_order_acquire);
        if (n <= 0) return false;
        if (sample < points[0].sample || sample > points[n - 1].sample) return false;

        int lo = 0, hi = n - 1;
        while (lo < hi)
        {
            const int mid = (lo + hi + 1) / 2;
            if (points[mid].sample <= sample) lo = mid;
            else hi = mid - 1;
        }

        if (lo + 1 >= n)
        {
            out = points[lo].cents;
            return true;
        }

        const auto& a = points[lo];
        const auto& b = points[lo + 1];
        const double span = (double) (b.sample - a.sample);
        const double t = span > 0.0 ? (double) (sample - a.sample) / span : 0.0;
        out = (float) (a.cents + (b.cents - a.cents) * t);
        return true;
    }

    struct Point { int64_t sample; float cents; };
    const Point* data() const noexcept { return points; }

private:
    Point points[capacity] {};
    std::atomic<int> writeIndex { 0 };
    std::atomic<unsigned> generation { 0 };
};

namespace ranges
{
    /** Detector ranges, not vocal classifications. Each is a starting point the
        user can override with the Custom range. The floor sets the latency. */
    enum Id
    {
        Bass = 0,
        LowMale,
        Baritone,
        Tenor,
        Contralto,
        Alto,
        LowAlto,
        MezzoSoprano,
        Soprano,
        InstrumentHigh,
        InstrumentBass,
        Custom,
        // Antares' grouped names, appended so the existing indices stay stable
        // (a saved project's range keeps its meaning).
        AltoTenor,
        BaritoneBass,
        NumRanges
    };

    const VocalRange* table();
    int count();
}

/** Latency / quality presets.

    PSOLA cannot finalise an output sample until one full grain window exists,
    so the latency floor is roughly one period of the lowest note being
    corrected. The modes set the target budget; a very low note can push the
    real latency above the target, and the reported value always reflects that.
*/
namespace latencyModes
{
    enum Id { Live = 0, Low, Standard, Studio, NumModes };

    struct Mode
    {
        const char* name;
        float budgetSeconds;
        bool  formantStage;
        float windowPeriods;   // grain window, in periods of the lowest note
    };

    const Mode* table();
    int count();
}

struct TuningSettings
{
    int      key = 0;                 // 0 = C
    int      scaleId = 1;             // Major
    std::uint16_t customMask = 0x0FFF;
    std::uint16_t bypassMask = 0;
    std::uint32_t enabledMask[3] = { 0, 0, 0 };   // 96 notes from C1 (24); empty = use the scale

    float    retuneMs = 25.0f;
    float    extreme = 0.0f;      // 0 = off, 1..3 = Meta hard-lock levels
    float    humanize = 0.0f;         // 0..1
    float    signedSustain = 0.0f;    // -1..1, MetaTune signed Sustain
    float    noteStabilizerMs = 0.0f; // 0 / 40 / 80 / 200
    bool     lowLatency = true;
    float    flexTune = 0.0f;         // 0..1
    float    strength = 1.0f;         // 0..1
    float    pitchTracking = 0.5f;    // 0..1 (YIN threshold)
    float    referenceHz = 440.0f;    // A4 calibration

    float    vibratoPreserve = 0.0f;  // 0..1
    float    vibratoAmount = 0.0f;    // -1..1
    float    vibratoThreshold = 0.5f; // 0 narrow .. 1 wide

    float    transposeSemis = 0.0f;   // -12..12
    float    formantSemis = 0.0f;     // -12..12
    float    formantAmount = 1.0f;    // 0..1
    bool     formantLink = false;

    bool     vibratoFxOn = false;
    float    vibratoFxRate = 5.5f;
    float    vibratoFxDepth = 0.0f;   // cents
    int      vibratoFxShape = 0;      // 0 sine, 1 square, 2 saw, 3 triangle
    float    vibratoFxDelayMs = 0.0f;
    float    vibratoFxAttackMs = 0.0f;
    float    vibratoFxVariation = 0.0f;   // 0..1
    float    vibratoFxAmpDepth = 0.0f;    // 0..1, amplitude modulation
    float    vibratoFxTimbreDepth = 0.0f; // 0..1, formant modulation

    /** Manual note forcing: -1 = automatic, otherwise a MIDI note to pin to. */
    int      forcedNote = -1;

    // Harmony: up to two extra voices at fixed intervals from the corrected pitch.
    bool     harmonyOn = false;
    int      harmonyVoices = 2;        // 1 or 2
    float    harmonyInterval1 = 4.0f;  // semitones
    float    harmonyInterval2 = 7.0f;
    float    harmonyLevel = 0.35f;     // 0..1

    float    mix = 1.0f;              // dry/wet
    float    outputGainDb = 0.0f;

    int      rangeIndex = ranges::Tenor;
    bool     midiMode = false;
    bool     modernMode = true;
};

/** Snapshot of the engine state for the UI. Written from the audio thread,
    read from the message thread. Plain data, no pointers. */
struct EngineTelemetry
{
    float detectedHz = 0.0f;
    float targetHz = 0.0f;
    float outputHz = 0.0f;
    float confidence = 0.0f;
    float inputLevel = 0.0f;
    float outputLevel = 0.0f;
    float correctionCents = 0.0f;
    int   targetNote = -1;
    bool  voiced = false;
    bool  midiActive = false;
    bool  curveActive = false;
    float curveCents = 0.0f;
};

/** The complete correction engine: detection, musical mapping, retune
    smoothing, PSOLA shifting and formant correction.

    Everything is preallocated in prepare(). process() is lock free and does not
    allocate.
*/
class TuningEngine
{
public:
    void prepare (double sampleRate, int maxBlockSize, int numChannels, int rangeIndex,
                  int latencyMode = latencyModes::Live,
                  float customMinF0 = 0.0f, float customMaxF0 = 0.0f);
    void reset();

    void setSettings (const TuningSettings& s) noexcept { settings = s; }
    const TuningSettings& getSettings() const noexcept { return settings; }

    void process (float* const* channels, int numChannels, int numSamples);

    int  getLatencySamples() const noexcept { return latency; }
    PitchCurve& getCurve() noexcept { return curve; }
    const PitchCurve& getCurve() const noexcept { return curve; }
    int64_t getSamplePosition() const noexcept { return samplesProcessed.load (std::memory_order_relaxed); }
    double getSampleRate() const noexcept { return fs; }
    int  getHopSize() const noexcept { return hop; }

    void noteOn (int midiNote, float velocity) noexcept;
    void noteOff (int midiNote) noexcept;
    void allNotesOff() noexcept;

    EngineTelemetry getTelemetry() const noexcept;
    void setBypassed (bool b) noexcept { bypassed = b; }
    bool getBypassed() const noexcept { return bypassed.load(); }

private:
    void updateControl (float f0, float confidence, bool voiced, float dt);
    void pushTelemetry();

    double fs = 48000.0;
    int    numCh = 2;
    int    hop = 128;
    int    latency = 0;
    int    range = ranges::Tenor;
    int    latencyMode = latencyModes::Live;

    TuningSettings settings;
    std::atomic<bool> bypassed { false };

    PitchDetector detector;
    Psola shifter;
    FormantCorrector formant;
    PitchCurve curve;

    static constexpr int maxHarmonyVoices = 2;
    Psola harmony[maxHarmonyVoices];
    std::vector<float> harmonyDry[2];
    std::vector<float> harmonyWork[2];

    std::vector<float> detectRing;
    int detectMask = 0;
    int64_t detectWrite = 0;
    int64_t detectAnalysed = 0;

    std::vector<float> frameBuffer;
    std::vector<float> mono;

    // control state
    double smoothedDeltaCents = 0.0;
    double centsLp = 0.0;
    double prevMidi = -100.0;
    double medianHistory[3] = { 0.0, 0.0, 0.0 };
    int    medianCount = 0;
    double sustainTime = 0.0;
    double lastTarget = -100.0;
    double stabCandidate = -100.0;
    double stabTime = 0.0;
    double stabHeld = -100.0;
    double currentRatio = 1.0;
    double currentPeriod = 200.0;
    double vibFxPhase = 0.0;
    double vibFxNoteTime = 0.0;
    double vibFxRateMod = 1.0;
    double vibFxDepthMod = 1.0;
    double ampMod = 1.0;
    double ampModTarget = 1.0;
    std::uint32_t vibFxRandA = 0x9E3779B9u;
    std::uint32_t vibFxRandB = 0x85EBCA6Bu;
    bool   havePitch = false;
    std::atomic<int64_t> samplesProcessed { 0 };
    bool   curveActive = false;
    bool   harmonyWasOn = false;

    // midi
    std::atomic<int> heldNote { -1 };
    std::atomic<int> heldNoteCount { 0 };
    int midiStack[16] = { 0 };

    // telemetry (double buffered, written by audio, read by the UI)
    mutable std::atomic<int> telemetryIndex { 0 };
    EngineTelemetry telemetryBuf[2];
};

} // namespace k4
