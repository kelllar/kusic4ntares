#pragma once

#include <vector>
#include <cstdint>

#include "dsp/Fft.h"

namespace k4
{

struct PitchEstimate
{
    float f0Hz        = 0.0f;
    float confidence  = 0.0f;   // 0..1, 1 = perfectly periodic
    float rms         = 0.0f;
    bool  voiced      = false;
};

/** YIN pitch detector (de Cheveigne & Kawahara, 2002).

    The difference function is evaluated through an FFT based
    cross-correlation, which keeps the cost low enough for per-hop analysis on
    the audio thread.

    A cepstrally smoothed spectral envelope of the same frame is produced as a
    by-product; the formant correction stage consumes it.
*/
class PitchDetector
{
public:
    void prepare (double sampleRate, float minF0, float maxF0, int analysisSize);
    void reset();

    /** Analyse one frame of exactly getFrameSize() samples.
        @param frame      time domain frame
        @param numSamples must equal getFrameSize()
    */
    PitchEstimate analyse (const float* frame, int numSamples);

    /** Update the absolute threshold used by the cumulative mean normalised
        difference function. Lower = choosier (studio), higher = more tolerant
        of noise (stage). */
    void setThreshold (float t) noexcept { threshold = t; }
    void setSilenceGateDb (float db) noexcept { silenceGate = db; }

    int   getFrameSize() const noexcept { return frameSize; }
    int   getHopSize() const noexcept   { return hopSize; }
    void  setHopSize (int h) noexcept   { hopSize = h; }

    /** Smoothed log spectral envelope of the last analysed frame.
        numBins entries covering 0 .. sampleRate/2, in natural log units. */
    const std::vector<float>& getEnvelope() const noexcept { return envelope; }
    int getEnvelopeBins() const noexcept { return (int) envelope.size(); }

    float getLastAperiodicity() const noexcept { return lastAperiodicity; }

private:
    void computeEnvelope (int n);

    double fs = 48000.0;
    int   frameSize = 1024;
    int   hopSize = 128;
    int   fftSize = 1024;
    int   maxTau = 400;
    int   minTau = 24;
    int   w = 512;
    int   envelopeTick = 0;

    Fft   fft;

    float threshold = 0.15f;
    float silenceGate = -60.0f;
    float lastAperiodicity = 1.0f;

    std::vector<float> window;     // analysis window (Hann)
    std::vector<float> workA, workB;
    std::vector<float> reA, imA, reB, imB;
    std::vector<float> corr;
    std::vector<float> diff;
    std::vector<float> cmnd;
    std::vector<float> prefix;
    std::vector<float> envelope;
    std::vector<float> cepRe, cepIm;
    std::vector<float> mag;
};

} // namespace k4
