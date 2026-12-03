#pragma once

#include <array>
#include <atomic>
#include <vector>
#include <cstdint>

#include "dsp/Fft.h"

namespace k4
{

/** Spectral-flux tempo estimator.

    A short FFT every 10 ms produces an onset-strength envelope from the
    positive change in spectral magnitude (the classic spectral-flux onset
    detector). That follows kicks, snares and plucks even when a sustained pad
    or vocal is much louder than them. The envelope is autocorrelated over the
    100-200 BPM lag range, with fractional lags and a mild 120 BPM prior, and the
    estimates are voted into a small histogram so the published tempo is the
    stable mode rather than one noisy frame.

    The audio thread only writes atomics; nothing here allocates after prepare().
*/
class TempoDetector
{
public:
    struct Result
    {
        float bpm = 0.0f;           // 0 until the estimate is trustworthy
        float confidence = 0.0f;    // 0..1
        bool  ready = false;
        const char* status = "Listening";
        int   onsets = 0;           // onset frames seen
    };

    void prepare (double sampleRate);
    void reset();

    void process (const float* const* channels, int numChannels, int numSamples);

    /** Runs one final estimate; call after the last block of an offline file. */
    void finish();

    Result getResult() const;

    static constexpr float minBpm = 100.0f;
    static constexpr float maxBpm = 200.0f;

private:
    void   analyseFrame();
    void   estimate();
    double priorFor (double bpm) const;

    static constexpr int   frameRate = 100;       // onset frames per second
    static constexpr int   envSize   = 4096;      // ~41 s of history
    static constexpr int   histSize  = 300;       // 0.5 BPM bins, 60..210
    static constexpr int   minOnsets = 220;       // ~2.2 s before trusting
    static constexpr int   estimateEvery = 25;    // 4 estimates per second
    static constexpr int   maxAnalysisFrames = 1200; // 12 s of onset history

    double fs = 48000.0;
    double actualFrameRate = 100.0;
    int    hop = 480;

    int    fftOrder = 9;
    int    fftSize = 512;
    int    bins = 257;

    Fft fft;
    std::vector<float> window;
    std::vector<float> history;
    int    historyMask = 0;
    int64_t written = 0;
    int64_t analysed = 0;

    std::vector<float> frameRe, frameIm;
    std::vector<float> magnitude, previousMagnitude;

    std::vector<float> env;
    int    writeIndex = 0;
    int64_t frames = 0;
    int    sinceEstimate = 0;

    std::array<float, histSize> histogram {};

    // scratch, allocated once
    std::vector<float> scratch;

    // published to the UI thread
    std::atomic<float> outBpm { 0.0f };
    std::atomic<float> outConfidence { 0.0f };
    std::atomic<bool>  outReady { false };
    std::atomic<int>   outOnsets { 0 };
    std::atomic<const char*> outStatus { "Listening" };
};

} // namespace k4
