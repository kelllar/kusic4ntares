#include "dsp/PitchDetector.h"
#include "dsp/Fft.h"

#include <cmath>
#include <algorithm>

namespace k4
{

namespace
{
    constexpr float kPi = 3.14159265358979323846f;

    inline float dbToLinear (float db) { return std::pow (10.0f, db * 0.05f); }
}

void PitchDetector::prepare (double sampleRate, float minF0, float maxF0, int analysisSize)
{
    fs = sampleRate;

    // Round the analysis size up to a power of two: the correlation step uses a
    // radix-2 FFT of exactly this size.
    const int order = Fft::nextOrder (std::max (256, analysisSize));
    frameSize = 1 << order;
    fftSize = frameSize;

    minF0 = std::max (20.0f, minF0);
    maxF0 = std::min ((float) (sampleRate * 0.45), std::max (maxF0, minF0 * 2.0f));

    maxTau = (int) std::ceil (fs / (double) minF0);
    maxTau = std::min (maxTau, frameSize / 2);
    minTau = (int) std::floor (fs / (double) maxF0);
    minTau = std::max (minTau, 4);
    minTau = std::min (minTau, maxTau - 4);

    w = frameSize - maxTau;
    if (w < maxTau / 2)
        w = frameSize / 2;

    hopSize = std::max (32, frameSize / 12);

    window.resize ((size_t) frameSize);
    for (int i = 0; i < frameSize; ++i)
        window[(size_t) i] = 0.5f - 0.5f * std::cos (2.0f * kPi * (float) i / (float) (frameSize - 1));

    workA.assign ((size_t) frameSize, 0.0f);
    workB.assign ((size_t) frameSize, 0.0f);
    reA.assign ((size_t) frameSize, 0.0f);
    imA.assign ((size_t) frameSize, 0.0f);
    reB.assign ((size_t) frameSize, 0.0f);
    imB.assign ((size_t) frameSize, 0.0f);
    corr.assign ((size_t) frameSize, 0.0f);
    diff.assign ((size_t) maxTau + 2, 0.0f);
    cmnd.assign ((size_t) maxTau + 2, 1.0f);
    prefix.assign ((size_t) frameSize + 1, 0.0f);

    const int envBins = fftSize / 2 + 1;
    envelope.assign ((size_t) envBins, 0.0f);
    cepRe.assign ((size_t) fftSize, 0.0f);
    cepIm.assign ((size_t) fftSize, 0.0f);
    mag.assign ((size_t) envBins, 0.0f);

    fft.prepare (order);
    envelopeTick = 0;
    reset();
}

void PitchDetector::reset()
{
    std::fill (diff.begin(), diff.end(), 0.0f);
    std::fill (cmnd.begin(), cmnd.end(), 1.0f);
    lastAperiodicity = 1.0f;
    envelopeTick = 0;
}

PitchEstimate PitchDetector::analyse (const float* frame, int numSamples)
{
    PitchEstimate out;
    if (frame == nullptr || numSamples < frameSize)
        return out;

    // ---- level -----------------------------------------------------------
    double sumSq = 0.0;
    double mean = 0.0;
    for (int i = 0; i < frameSize; ++i)
    {
        sumSq += (double) frame[i] * (double) frame[i];
        mean += (double) frame[i];
    }
    mean /= (double) frameSize;
    out.rms = (float) std::sqrt (sumSq / (double) frameSize);

    const float gate = dbToLinear (silenceGate);
    if (out.rms < gate || out.rms < 1.0e-7f)
    {
        lastAperiodicity = 1.0f;
        return out;                       // unvoiced / silence
    }

    // ---- difference function via FFT cross correlation --------------------
    // a = frame[0 .. w-1] zero padded, b = frame[0 .. frameSize-1]
    // corr[tau] = sum_j a[j] * b[j+tau]  is exact for tau <= frameSize - w.
    for (int i = 0; i < frameSize; ++i)
    {
        workA[(size_t) i] = (i < w) ? (frame[i] - (float) mean) : 0.0f;
        workB[(size_t) i] = frame[i] - (float) mean;
    }

    std::copy (workA.begin(), workA.end(), reA.begin());
    std::fill (imA.begin(), imA.end(), 0.0f);
    std::copy (workB.begin(), workB.end(), reB.begin());
    std::fill (imB.begin(), imB.end(), 0.0f);

    fft.forward (reA.data(), imA.data());
    fft.forward (reB.data(), imB.data());

    // conj(A) * B
    for (int i = 0; i < fftSize; ++i)
    {
        const float ar = reA[(size_t) i], ai = -imA[(size_t) i];
        const float br = reB[(size_t) i], bi = imB[(size_t) i];
        reA[(size_t) i] = ar * br - ai * bi;
        imA[(size_t) i] = ar * bi + ai * br;
    }
    fft.inverse (reA.data(), imA.data());
    std::copy (reA.begin(), reA.end(), corr.begin());

    // prefix sum of squares for the energy term
    prefix[0] = 0.0f;
    for (int i = 0; i < frameSize; ++i)
    {
        const float v = frame[i] - (float) mean;
        prefix[(size_t) i + 1] = prefix[(size_t) i] + v * v;
    }

    const float e0 = prefix[(size_t) w];

    for (int tau = 1; tau <= maxTau; ++tau)
    {
        const float e1 = prefix[(size_t) (tau + w)] - prefix[(size_t) tau];
        float d = e0 + e1 - 2.0f * corr[(size_t) tau];
        if (d < 0.0f)
            d = 0.0f;
        diff[(size_t) tau] = d;
    }

    // ---- cumulative mean normalised difference ---------------------------
    cmnd[0] = 1.0f;
    float running = 0.0f;
    for (int tau = 1; tau <= maxTau; ++tau)
    {
        running += diff[(size_t) tau];
        cmnd[(size_t) tau] = (running > 1.0e-12f)
                                ? (diff[(size_t) tau] * (float) tau / running)
                                : 1.0f;
    }

    // ---- pick the first dip below threshold ------------------------------
    int bestTau = -1;
    for (int tau = minTau; tau <= maxTau; ++tau)
    {
        if (cmnd[(size_t) tau] < threshold)
        {
            while (tau + 1 <= maxTau && cmnd[(size_t) tau + 1] < cmnd[(size_t) tau])
                ++tau;
            bestTau = tau;
            break;
        }
    }

    if (bestTau < 0)
    {
        // No confident dip: fall back to the global minimum, but only accept it
        // when it is periodic enough to be a plausible voice.
        int argmin = minTau;
        for (int tau = minTau + 1; tau <= maxTau; ++tau)
            if (cmnd[(size_t) tau] < cmnd[(size_t) argmin])
                argmin = tau;

        if (cmnd[(size_t) argmin] < 0.30f)
            bestTau = argmin;
    }

    if (bestTau < 0)
    {
        lastAperiodicity = 1.0f;
        return out;
    }

    // ---- octave sanity: a strong dip at half the period wins ---------------
    const int half = bestTau / 2;
    if (half >= minTau && cmnd[(size_t) half] < 0.55f
        && cmnd[(size_t) half] < cmnd[(size_t) bestTau] * 1.35f)
    {
        bestTau = half;
    }

    // ---- parabolic interpolation -----------------------------------------
    float refined = (float) bestTau;
    if (bestTau > minTau && bestTau < maxTau)
    {
        const float y0 = cmnd[(size_t) bestTau - 1];
        const float y1 = cmnd[(size_t) bestTau];
        const float y2 = cmnd[(size_t) bestTau + 1];
        const float denom = 2.0f * (2.0f * y1 - y0 - y2);
        if (std::abs (denom) > 1.0e-9f)
        {
            const float shift = (y2 - y0) / denom;
            refined = (float) bestTau + std::max (-0.5f, std::min (0.5f, shift));
        }
    }

    lastAperiodicity = std::max (0.0f, std::min (1.0f, cmnd[(size_t) bestTau]));
    out.f0Hz = (float) (fs / (double) refined);
    out.confidence = std::max (0.0f, std::min (1.0f, 1.0f - lastAperiodicity));
    out.voiced = out.confidence > 0.25f && out.f0Hz > 0.0f;

    // ---- spectral envelope (low rate) ------------------------------------
    if (++envelopeTick >= 4)
    {
        envelopeTick = 0;
        computeEnvelope (fftSize);
    }

    return out;
}

void PitchDetector::computeEnvelope (int n)
{
    // Real cepstrum of the windowed spectrum, liftered, then exponentiated to
    // give a smooth spectral envelope. Reusing the magnitude spectrum that the
    // correlation step already produced would leak the rectangular window, so
    // this uses its own windowed copy.
    const int bins = n / 2 + 1;
    // prepare() sized every scratch buffer for this exact frame; the count is
    // checked rather than resized so the audio thread never allocates.
    if ((int) envelope.size() != bins
        || (int) cepRe.size() != n
        || (int) mag.size() != bins)
        return;

    // windowed spectrum
    std::fill (cepRe.begin(), cepRe.end(), 0.0f);
    std::fill (cepIm.begin(), cepIm.end(), 0.0f);
    for (int i = 0; i < n; ++i)
    {
        const float v = workB[(size_t) i] * window[(size_t) i];
        cepRe[(size_t) i] = v;
    }
    fft.forward (cepRe.data(), cepIm.data());

    const float eps = 1.0e-9f;
    for (int i = 0; i < bins; ++i)
    {
        const float m = std::sqrt (cepRe[(size_t) i] * cepRe[(size_t) i]
                                 + cepIm[(size_t) i] * cepIm[(size_t) i]);
        mag[(size_t) i] = std::log (m + eps);
    }

    // Build a symmetric log magnitude spectrum for the inverse transform.
    std::fill (cepRe.begin(), cepRe.end(), 0.0f);
    std::fill (cepIm.begin(), cepIm.end(), 0.0f);
    for (int i = 0; i < bins; ++i)
    {
        cepRe[(size_t) i] = mag[(size_t) i];
        if (i > 0 && i < n - i)
            cepRe[(size_t) (n - i)] = mag[(size_t) i];
    }
    fft.inverse (cepRe.data(), cepIm.data());

    // Lifter: keep the first ~1.2 ms of quefrency, zero the rest. This keeps
    // the formant structure and discards the harmonic fine structure.
    const int lifter = std::max (8, std::min (n / 4, (int) (0.0012 * fs)));
    for (int q = lifter; q < n - lifter; ++q)
    {
        cepRe[(size_t) q] = 0.0f;
        cepIm[(size_t) q] = 0.0f;
    }

    fft.forward (cepRe.data(), cepIm.data());

    for (int i = 0; i < bins; ++i)
        envelope[(size_t) i] = cepRe[(size_t) i];   // already a log envelope
}

} // namespace k4
