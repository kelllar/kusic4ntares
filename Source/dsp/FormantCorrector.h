#pragma once

#include <vector>
#include <cstdint>

#include "dsp/Fft.h"

namespace k4
{

/** Spectral envelope correction.

    TD-PSOLA shifts the whole spectrum, formants included, by the pitch ratio.
    This stage undoes that: it measures the source spectral envelope (produced
    by the pitch detector) and applies the inverse of the envelope scaling that
    the pitch shift introduced, so the resonant structure stays put.

    A separate formant shift in semitones is supported as well, which is what
    the Formant control exposes.

    Implementation is a short-time Fourier transform with a sqrt-Hann analysis
    and synthesis window, 50% overlap, and a real, smoothed gain applied to
    every bin. Latency is one hop.
*/
class FormantCorrector
{
public:
    void prepare (double sampleRate, int numChannels, int maxBlockSize);
    void reset();

    void setEnvelope (const float* logEnvelope, int bins) noexcept;
    void setRatio (float ratio) noexcept;
    void setFormantShiftSemitones (float semitones) noexcept;
    void setAmount (float amount) noexcept;

    void process (float* const* channels, int numChannels, int numSamples);

    /** When disabled the stage is a true bypass with zero latency. */
    void setEnabled (bool shouldBeEnabled) noexcept { enabled = shouldBeEnabled; }
    bool isEnabled() const noexcept { return enabled; }

    int getLatencySamples() const noexcept { return enabled ? fftSize : 0; }

    /** Number of envelope bins currently held (0 when none has been set). */
    int getEnvelopeBins() const noexcept { return envBins; }

private:
    void updateGainCurve();
    void processFrame (int64_t frameStart);

    static constexpr int fftOrder = 8;          // 256 point
    static constexpr int fftSize  = 1 << fftOrder;
    static constexpr int bins     = fftSize / 2 + 1;
    static constexpr int hop      = fftSize / 2;

    // The detector envelope is at most a 4096 point frame: 2049 bins. Storing
    // a copy here means a range change can reallocate the detector envelope
    // without leaving us a dangling pointer.
    static constexpr int maxEnvBins = 2049;

    double fs = 48000.0;
    int    numCh = 2;
    int    ringSize = 4096;
    int    ringMask = 4095;

    Fft fft;

    std::vector<float> window;        // sqrt-Hann
    std::vector<float> inRing[2];
    std::vector<float> outRing[2];
    std::vector<float> frameRe, frameIm;
    std::vector<float> gainTarget, gainCurrent;
    std::vector<float> envStorage;    // owned copy of the detector envelope

    int   envBins = 0;
    float ratio = 1.0f;
    float formantSemis = 0.0f;
    float amount = 1.0f;
    bool  gainValid = false;
    bool  enabled = true;

    int64_t inCount = 0;
    int64_t frameStart = 0;
    int64_t emitPos = 0;
};

} // namespace k4
