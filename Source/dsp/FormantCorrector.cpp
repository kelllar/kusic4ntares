#include "dsp/FormantCorrector.h"

#include <cmath>
#include <algorithm>

namespace k4
{

namespace
{
    constexpr float kPi = 3.14159265358979323846f;
}

void FormantCorrector::prepare (double sampleRate, int numChannels, int /*maxBlockSize*/)
{
    fs = sampleRate;
    numCh = std::max (1, std::min (2, numChannels));

    ringSize = 4096;
    ringMask = ringSize - 1;

    window.resize ((size_t) fftSize);
    for (int i = 0; i < fftSize; ++i)
        window[(size_t) i] = std::sqrt (0.5f - 0.5f * std::cos (2.0f * kPi * (float) i / (float) fftSize));

    for (int c = 0; c < 2; ++c)
    {
        inRing[c].assign ((size_t) ringSize, 0.0f);
        outRing[c].assign ((size_t) ringSize, 0.0f);
    }

    frameRe.assign ((size_t) fftSize, 0.0f);
    frameIm.assign ((size_t) fftSize, 0.0f);
    gainTarget.assign ((size_t) bins, 1.0f);
    gainCurrent.assign ((size_t) bins, 1.0f);
    envStorage.assign ((size_t) maxEnvBins, 0.0f);

    fft.prepare (fftOrder);
    reset();
}

void FormantCorrector::reset()
{
    for (int c = 0; c < 2; ++c)
    {
        std::fill (inRing[c].begin(), inRing[c].end(), 0.0f);
        std::fill (outRing[c].begin(), outRing[c].end(), 0.0f);
    }
    std::fill (gainTarget.begin(), gainTarget.end(), 1.0f);
    std::fill (gainCurrent.begin(), gainCurrent.end(), 1.0f);

    inCount = 0;
    frameStart = 0;
    emitPos = -(int64_t) fftSize;
    gainValid = false;

    // Drop any envelope from a previous prepare: its source may be gone.
    envBins = 0;
}

void FormantCorrector::setEnvelope (const float* logEnvelope, int numBins) noexcept
{
    if (logEnvelope == nullptr || numBins <= 0 || envStorage.empty())
    {
        envBins = 0;
        return;
    }

    const int n = std::min (numBins, (int) envStorage.size());
    std::copy (logEnvelope, logEnvelope + n, envStorage.begin());
    envBins = n;
}

void FormantCorrector::setRatio (float r) noexcept
{
    ratio = std::max (0.25f, std::min (4.0f, r));
}

void FormantCorrector::setFormantShiftSemitones (float semitones) noexcept
{
    formantSemis = std::max (-24.0f, std::min (24.0f, semitones));
}

void FormantCorrector::setAmount (float a) noexcept
{
    amount = std::max (0.0f, std::min (1.0f, a));
}

void FormantCorrector::updateGainCurve()
{
    if (envBins < 4 || (int) envStorage.size() < envBins)
        return;

    const float nyquist = (float) (fs * 0.5);
    const float shift = std::exp2 (formantSemis / 12.0f);
    const float r = std::max (0.05f, ratio);

    auto sampleEnvelope = [this, nyquist] (float hz) -> float
    {
        float pos = (hz / nyquist) * (float) (envBins - 1);
        pos = std::max (0.0f, std::min ((float) (envBins - 1), pos));
        const int i0 = (int) pos;
        const int i1 = std::min (envBins - 1, i0 + 1);
        const float frac = pos - (float) i0;
        return envStorage[(size_t) i0] * (1.0f - frac) + envStorage[(size_t) i1] * frac;
    };

    for (int b = 0; b < bins; ++b)
    {
        const float f = (float) b * (float) fs / (float) fftSize;

        // Desired envelope: original, shifted by the formant control.
        // Actual envelope after the pitch shift: original, shifted by ratio.
        const float wanted = sampleEnvelope (f / std::max (0.25f, shift));
        const float actual = sampleEnvelope (f / r);

        float g = std::exp (std::max (-3.0f, std::min (3.0f, wanted - actual)));

        // Blend with unity by the formant amount.
        g = 1.0f + amount * (g - 1.0f);
        gainTarget[(size_t) b] = std::max (0.06f, std::min (16.0f, g));
    }

    // Light smoothing across frequency keeps the filter well behaved.
    gainTarget[0] = gainTarget[1];
    for (int b = 1; b < bins - 1; ++b)
        gainTarget[(size_t) b] = 0.25f * gainTarget[(size_t) b - 1]
                               + 0.5f  * gainTarget[(size_t) b]
                               + 0.25f * gainTarget[(size_t) b + 1];
    gainTarget[(size_t) bins - 1] = gainTarget[(size_t) bins - 2];

    gainValid = true;
}

void FormantCorrector::processFrame (int64_t start)
{
    updateGainCurve();

    for (int b = 0; b < bins; ++b)
        gainCurrent[(size_t) b] += (gainTarget[(size_t) b] - gainCurrent[(size_t) b]) * 0.6f;

    for (int c = 0; c < numCh; ++c)
    {
        for (int i = 0; i < fftSize; ++i)
        {
            const int64_t idx = (start + i) & ringMask;
            frameRe[(size_t) i] = inRing[c][(size_t) idx] * window[(size_t) i];
            frameIm[(size_t) i] = 0.0f;
        }

        fft.forward (frameRe.data(), frameIm.data());

        frameRe[0] *= gainCurrent[0];
        frameIm[0] *= gainCurrent[0];
        for (int b = 1; b < fftSize / 2; ++b)
        {
            const float g = gainCurrent[(size_t) b];
            frameRe[(size_t) b] *= g;
            frameIm[(size_t) b] *= g;
            const int m = fftSize - b;
            frameRe[(size_t) m] *= g;
            frameIm[(size_t) m] *= g;
        }
        frameRe[(size_t) (fftSize / 2)] *= gainCurrent[(size_t) (fftSize / 2)];
        frameIm[(size_t) (fftSize / 2)] *= gainCurrent[(size_t) (fftSize / 2)];

        fft.inverse (frameRe.data(), frameIm.data());

        for (int i = 0; i < fftSize; ++i)
        {
            const int64_t idx = (start + i) & ringMask;
            outRing[c][(size_t) idx] += frameRe[(size_t) i] * window[(size_t) i];
        }
    }
}

void FormantCorrector::process (float* const* channels, int numChannels, int numSamples)
{
    if (numSamples <= 0 || ! enabled)
        return;

    const int ch = std::max (1, std::min (numCh, numChannels));

    // 1. buffer the input
    for (int i = 0; i < numSamples; ++i)
    {
        const int64_t idx = (inCount + i) & ringMask;
        for (int c = 0; c < ch; ++c)
            inRing[c][(size_t) idx] = (channels[c] != nullptr) ? channels[c][i] : 0.0f;
    }
    inCount += numSamples;

    // 2. run every frame that is now complete
    while (frameStart + fftSize <= inCount)
    {
        processFrame (frameStart);
        frameStart += hop;
    }

    // 3. emit finalised samples
    for (int i = 0; i < numSamples; ++i)
    {
        const int64_t m = emitPos + i;

        if (m >= 0)
        {
            const int64_t idx = m & ringMask;
            for (int c = 0; c < ch; ++c)
            {
                if (channels[c] != nullptr)
                    channels[c][i] = outRing[c][(size_t) idx];
                outRing[c][(size_t) idx] = 0.0f;
            }
        }
        else
        {
            for (int c = 0; c < ch; ++c)
                if (channels[c] != nullptr)
                    channels[c][i] = 0.0f;
        }
    }

    emitPos += numSamples;
    (void) gainValid;
}

} // namespace k4
