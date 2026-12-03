#pragma once

#include <atomic>
#include <vector>
#include <cstdint>

#include "dsp/Fft.h"

namespace k4
{

/** Chromagram-based key estimator.

    A short-time spectrum is folded into 12 pitch classes, accumulated with a
    decay so the estimate follows the music, and matched against the
    Krumhansl-Kessler major and minor key profiles by Pearson correlation.

    This is a statistical estimate, not a guarantee: it reports a confidence and
    says so when the material is too short, too quiet or too ambiguous.
*/
class KeyDetector
{
public:
    struct Result
    {
        int   root = 0;              // 0 = C .. 11 = B
        bool  minor = false;
        float confidence = 0.0f;     // 0..1
        float chroma[12] = {};       // normalised 0..1
        bool  ready = false;         // enough material to trust
        const char* status = "Listening";
    };

    void prepare (double sampleRate, int maxBlockSize);
    void reset();

    void process (const float* const* channels, int numChannels, int numSamples);

    /** Snapshot of the latest published result.

        The audio thread publishes through a seqlock (sequence odd while the
        payload is being written), so this is safe to call from the UI thread
        while process() runs and never blocks the audio thread. */
    Result getResult() const;
    void   lockResult (bool shouldLock) noexcept { locked = shouldLock; }
    void   setReferenceHz (float hz) noexcept { referenceHz = hz; }
    float  getReferenceHz() const noexcept { return referenceHz; }
    bool   isLocked() const noexcept { return locked; }

    /** Offline files: average the whole track instead of following the last
        couple of seconds. */
    void   setAccumulate (bool shouldAccumulate) noexcept { accumulate = shouldAccumulate; }

private:
    void analyseFrame();
    void updateEstimate();
    void publishResult();

    // Published payload: Result is a plain struct, so it is copied word by
    // word through atomics. That keeps the seqlock free of data races without
    // allocating on the audio thread.
    static constexpr int payloadWords =
        (int) ((sizeof (Result) + sizeof (std::uint32_t) - 1) / sizeof (std::uint32_t));

    std::atomic<std::uint32_t> publishedSeq { 0 };
    std::atomic<std::uint32_t> published[payloadWords] {};

    // Chosen in prepare() to keep ~2.7 Hz resolution at any sample rate, which
    // is enough to separate semitones at C3 and keeps the estimate identical
    // at 44.1, 48 and 96 kHz.
    int fftOrder = 12;
    int fftSize  = 4096;
    int hopSize  = 2048;
    int bins     = 2049;

    double fs = 48000.0;
    float  referenceHz = 440.0f;

    Fft fft;
    std::vector<float> window;
    std::vector<float> frame;
    std::vector<float> re, im;
    std::vector<float> magnitude;   // suppressed in place each frame

    std::vector<float> history;      // mono input ring for the analysis window
    int  historyMask = 0;
    int64_t written = 0;
    int64_t analysed = 0;

    double chroma[12] = {};
    double totalEnergy = 0.0;
    int    frames = 0;

    Result result;
    Result lockedResult;
    bool   locked = false;
    bool   accumulate = false;
};

} // namespace k4
