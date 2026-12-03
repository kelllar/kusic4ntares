#include "dsp/TempoDetector.h"

#include <algorithm>
#include <cmath>

namespace k4
{

namespace
{
    constexpr float kPi = 3.14159265358979323846f;
}

void TempoDetector::prepare (double sampleRate)
{
    fs = sampleRate > 1000.0 ? sampleRate : 48000.0;

    // ~21 ms analysis window, independent of the sample rate. Enough to resolve
    // a kick drum, short enough to keep transients sharp.
    fftOrder = Fft::nextOrder (std::max (512, (int) (fs * 0.021)));
    fftSize = 1 << fftOrder;
    bins = fftSize / 2 + 1;
    hop = std::max (1, (int) std::lround (fs / (double) frameRate));
    actualFrameRate = fs / (double) hop;

    window.resize ((size_t) fftSize);
    for (int i = 0; i < fftSize; ++i)
        window[(size_t) i] = 0.5f - 0.5f * std::cos (2.0f * kPi * (float) i / (float) (fftSize - 1));

    // At least two analysis windows of headroom, and never less than the old
    // fixed 64k ring so a large block can still be written in full before its
    // frames are analysed. Above ~262 kHz fftSize alone exceeds 64k, which
    // used to wrap mid-frame. A power of two keeps the index mask cheap.
    int historySize = 1 << 16;
    while (historySize < fftSize * 2)
        historySize <<= 1;

    history.assign ((size_t) historySize, 0.0f);
    historyMask = historySize - 1;

    frameRe.assign ((size_t) fftSize, 0.0f);
    frameIm.assign ((size_t) fftSize, 0.0f);
    magnitude.assign ((size_t) bins, 0.0f);
    previousMagnitude.assign ((size_t) bins, 0.0f);

    env.assign ((size_t) envSize, 0.0f);
    scratch.assign ((size_t) envSize, 0.0f);

    fft.prepare (fftOrder);
    reset();
}

void TempoDetector::reset()
{
    std::fill (history.begin(), history.end(), 0.0f);
    std::fill (magnitude.begin(), magnitude.end(), 0.0f);
    std::fill (previousMagnitude.begin(), previousMagnitude.end(), 0.0f);
    std::fill (env.begin(), env.end(), 0.0f);

    written = 0;
    analysed = 0;
    writeIndex = 0;
    frames = 0;
    sinceEstimate = 0;
    histogram.fill (0.0f);

    outBpm.store (0.0f);
    outConfidence.store (0.0f);
    outReady.store (false);
    outOnsets.store (0);
    outStatus.store ("Listening");
}

void TempoDetector::process (const float* const* channels, int numChannels, int numSamples)
{
    if (numSamples <= 0 || hop <= 0)
        return;

    for (int i = 0; i < numSamples; ++i)
    {
        float v = 0.0f;
        for (int c = 0; c < numChannels; ++c)
            if (channels[c] != nullptr)
                v += channels[c][i];
        v /= (float) std::max (1, numChannels);

        history[(size_t) ((written + i) & historyMask)] = v;
    }
    written += numSamples;

    while (written - analysed >= hop)
    {
        analysed += hop;
        analyseFrame();
    }
}

void TempoDetector::analyseFrame()
{
    const int64_t start = analysed - fftSize;
    if (start < 0)
        return;

    double energy = 0.0;
    for (int i = 0; i < fftSize; ++i)
    {
        const float v = history[(size_t) ((start + i) & historyMask)];
        energy += (double) v * v;
        frameRe[(size_t) i] = v * window[(size_t) i];
        frameIm[(size_t) i] = 0.0f;
    }

    // A silent or near-silent frame yields an onset of exactly zero, but it
    // still owns its slot on the timeline. Dropping it would splice the audio
    // on either side of the gap together and compress the beat period, which
    // reads as a wrong tempo (every silent-gap track came out at 107 BPM).
    float onset = 0.0f;

    if (energy < 1.0e-9 || ! std::isfinite (energy))
    {
        std::fill (previousMagnitude.begin(), previousMagnitude.end(), 0.0f);
    }
    else
    {
        fft.forward (frameRe.data(), frameIm.data());

        const int loBin = std::max (1, (int) std::floor (40.0 * (double) fftSize / fs));
        const int hiBin = std::min (bins - 2, (int) std::ceil (9000.0 * (double) fftSize / fs));

        double flux = 0.0;
        double norm = 0.0;

        for (int b = loBin; b <= hiBin; ++b)
        {
            const float re = frameRe[(size_t) b];
            const float im = frameIm[(size_t) b];
            const float mag = std::sqrt (re * re + im * im);

            const float diff = mag - previousMagnitude[(size_t) b];
            if (diff > 0.0f)
                flux += (double) diff;

            norm += mag;
            previousMagnitude[(size_t) b] = mag;
        }

        if (std::isfinite (flux) && norm >= 1.0e-9)
        {
            // Level-independent: a quiet passage still contributes its transients.
            onset = (float) (flux / (norm + 1.0e-9));
        }
    }

    env[(size_t) writeIndex] = onset;
    writeIndex = (writeIndex + 1) % envSize;
    ++frames;

    if (++sinceEstimate >= estimateEvery && frames >= minOnsets)
    {
        sinceEstimate = 0;
        estimate();
    }
}

void TempoDetector::finish()
{
    if (frames >= minOnsets)
        estimate();

    outOnsets.store ((int) std::min<int64_t> (frames, 1 << 30));
}

double TempoDetector::priorFor (double bpm) const
{
    // Log-normal, centred on a comfortable 120 BPM. This only breaks ties; it
    // never outvotes a clearly stronger autocorrelation peak.
    const double x = std::log2 (bpm / 120.0) / 0.60;
    const double w = std::exp (-0.5 * x * x);
    return std::max (0.18, w);
}

void TempoDetector::estimate()
{
    const int n = (int) std::min<int64_t> (frames, (int64_t) maxAnalysisFrames);
    if (n < 64)
        return;

    // Copy the newest n envelopes into chronological order.
    const int start = (writeIndex - n + envSize) % envSize;
    double mean = 0.0;
    for (int i = 0; i < n; ++i)
    {
        const float v = env[(size_t) ((start + i) % envSize)];
        scratch[(size_t) i] = v;
        mean += v;
    }
    mean /= (double) n;

    if (! std::isfinite (mean) || mean <= 1.0e-12)
    {
        // A silent window has no tempo to report; clear any previous estimate
        // rather than leaving the UI showing a stale one behind "Listening".
        outStatus.store ("Listening");
        outBpm.store (0.0f);
        outConfidence.store (0.0f);
        outReady.store (false);
        return;
    }

    for (int i = 0; i < n; ++i)
        scratch[(size_t) i] -= (float) mean;

    // Two short smoothing passes. On a 100 Hz envelope a beat period is rarely
    // a whole number of frames; smoothing keeps adjacent-frame energy from
    // cancelling the one-period peak (174 BPM otherwise read as 87).
    for (int pass = 0; pass < 2; ++pass)
    {
        float a = scratch[0];
        for (int i = 1; i + 1 < n; ++i)
        {
            const float b = scratch[(size_t) i];
            const float c = scratch[(size_t) (i + 1)];
            scratch[(size_t) i] = 0.25f * a + 0.5f * b + 0.25f * c;
            a = b;
        }
    }

    const double lagMinD = std::ceil (60.0 * actualFrameRate / (double) maxBpm);
    double lagMaxD = std::floor (60.0 * actualFrameRate / (double) minBpm);
    lagMaxD = std::min (lagMaxD, (double) (n / 2));

    if (lagMaxD <= lagMinD + 2.0 || n < 64)
        return;

    double zeroLag = 0.0;
    for (int i = 0; i < n; ++i)
        zeroLag += (double) scratch[(size_t) i] * scratch[(size_t) i];
    zeroLag /= (double) n;

    if (zeroLag < 1.0e-14 || ! std::isfinite (zeroLag))
        return;

    // Fractional-lag autocorrelation. A beat period is rarely a whole number
    // of envelope frames, and rounding it to an integer can erase the peak
    // entirely (174 BPM was landing on 87 for exactly this reason).
    constexpr double lagStep = 0.25;
    constexpr int maxGrid = 256;
    std::array<double, maxGrid> acGrid {};
    std::array<double, maxGrid> lagGrid {};
    int gridCount = 0;

    double bestAc = 0.0;
    double bestScore = 0.0;
    int bestScoreIndex = -1;

    for (double lag = lagMinD; lag <= lagMaxD && gridCount < maxGrid; lag += lagStep)
    {
        const int first = (int) std::ceil (lag);
        double sum = 0.0;
        int used = 0;

        for (int i = first; i < n; ++i)
        {
            const double pos = (double) i - lag;
            const int i0 = (int) std::floor (pos);
            const double frac = pos - (double) i0;
            const double a = scratch[(size_t) i0];
            const double b = scratch[(size_t) (i0 + 1)];
            sum += (double) scratch[(size_t) i] * (a + (b - a) * frac);
            ++used;
        }

        if (used < 8)
            continue;

        const double ac = sum / (double) used;
        const double bpm = 60.0 * actualFrameRate / lag;
        const double score = ac * priorFor (bpm);

        acGrid[(size_t) gridCount] = ac;
        lagGrid[(size_t) gridCount] = lag;

        if (ac > bestAc)
            bestAc = ac;
        if (score > bestScore)
        {
            bestScore = score;
            bestScoreIndex = gridCount;
        }

        ++gridCount;
    }

    if (gridCount < 3 || bestAc <= 0.0 || bestScoreIndex < 0)
        return;

    // A beat period and its double both score well. If the winning lag has a
    // strong peak at exactly half of it, the faster reading is the beat, not
    // half-time (174 BPM instead of 87). Only that exact half-lag is
    // considered, so an unrelated nearby peak cannot pull the answer.
    int chosen = bestScoreIndex;
    {
        const double halfLag = lagGrid[(size_t) bestScoreIndex] * 0.5;
        const int halfIndex = (int) std::lround ((halfLag - lagMinD) / lagStep);

        // Index 0 is the fastest tempo the range allows (200 BPM at 48 kHz):
        // excluding it made anything from 196 to 200 BPM fall back to 100.
        if (halfIndex >= 0 && halfIndex + 1 < gridCount)
        {
            int lo = halfIndex - 2;
            int hi = halfIndex + 2;

            // Keep the whole window when it runs off the bottom of the grid:
            // the winning lag is a rounded two-beat period, so the true
            // half-lag of a 196 BPM track is up to a frame above index 0.
            if (lo < 0)
            {
                hi -= lo;
                lo = 0;
            }

            hi = std::min (gridCount - 2, hi);

            for (int i = lo; i <= hi; ++i)
            {
                const double ac = acGrid[(size_t) i];
                const bool localMax = ac >= acGrid[(size_t) (i + 1)]
                                   && (i == 0 || ac >= acGrid[(size_t) (i - 1)]);
                if (ac >= 0.80 * bestAc && localMax)
                {
                    chosen = i;
                    break;
                }
            }
        }
    }

    // 3:2 metrical ambiguity (shuffle / 6-8 / dotted-quarter feels). If the
    // winning lag has a strong peak at two thirds of it, the written tempo is
    // the faster one: 96 BPM becomes 144 BPM instead of reporting the dotted
    // pulse. This only fires when the half-lag check found nothing.
    if (chosen == bestScoreIndex)
    {
        const double fastLag = lagGrid[(size_t) bestScoreIndex] * (2.0 / 3.0);
        const int fastIndex = (int) std::lround ((fastLag - lagMinD) / lagStep);

        if (fastIndex >= 1 && fastIndex + 1 < gridCount)
        {
            for (int i = std::max (1, fastIndex - 2);
                 i <= std::min (gridCount - 2, fastIndex + 2); ++i)
            {
                const double ac = acGrid[(size_t) i];
                if (ac >= 0.88 * bestAc
                    && ac >= acGrid[(size_t) (i - 1)]
                    && ac >= acGrid[(size_t) (i + 1)])
                {
                    chosen = i;
                    break;
                }
            }
        }
    }

    // Sub-step interpolation around the chosen peak.
    double lagFine = lagGrid[(size_t) chosen];
    if (chosen > 0 && chosen + 1 < gridCount)
    {
        const double a = acGrid[(size_t) (chosen - 1)];
        const double b = acGrid[(size_t) chosen];
        const double c = acGrid[(size_t) (chosen + 1)];
        const double denom = a - 2.0 * b + c;
        if (std::abs (denom) > 1.0e-18)
            lagFine += std::max (-0.5, std::min (0.5, 0.5 * (a - c) / denom)) * lagStep;
    }

    const double bpm = 60.0 * actualFrameRate / lagFine;
    if (! std::isfinite (bpm) || bpm < minBpm - 5.0 || bpm > maxBpm + 5.0)
        return;

    // A peak needs to stand clearly above its own autocorrelation noise.
    const double peakRatio = acGrid[(size_t) chosen] / (zeroLag + 1.0e-18);
    const bool plausible = peakRatio > 0.035;

    // Vote. Only plausible estimates are allowed to shape the result.
    if (plausible)
    {
        for (auto& h : histogram)
            h *= 0.985f;

        int bin = (int) std::lround (bpm * 2.0) - 120;
        bin = std::max (0, std::min (histSize - 1, bin));
        histogram[(size_t) bin] += 1.0f;
    }

    // Published value = histogram mode with parabolic sub-bin refinement.
    int bestBin = 0;
    for (int i = 1; i < histSize; ++i)
        if (histogram[(size_t) i] > histogram[(size_t) bestBin])
            bestBin = i;

    const float peak = histogram[(size_t) bestBin];
    float total = 0.0f;
    for (float h : histogram)
        total += h;

    if (peak < 0.5f)
    {
        outStatus.store (frames < minOnsets ? "Listening" : "Unclear");
        outBpm.store (0.0f);
        outConfidence.store (0.0f);
        outReady.store (false);
        outOnsets.store ((int) std::min<int64_t> (frames, 1 << 30));
        return;
    }

    double binFine = (double) bestBin;
    if (bestBin > 0 && bestBin + 1 < histSize)
    {
        const double a = histogram[(size_t) (bestBin - 1)];
        const double b = histogram[(size_t) bestBin];
        const double c = histogram[(size_t) (bestBin + 1)];
        const double denom = a - 2.0 * b + c;
        if (std::abs (denom) > 1.0e-18)
            binFine += std::max (-0.5, std::min (0.5, 0.5 * (a - c) / denom));
    }

    const float stableBpm = (float) ((binFine + 120.0) * 0.5);
    const float share = total > 0.0f ? peak / total : 0.0f;

    outBpm.store (stableBpm);
    outConfidence.store (std::max (0.0f, std::min (1.0f, share * 1.6f)));
    outReady.store (peak >= 1.5f && share > 0.10f);
    outOnsets.store ((int) std::min<int64_t> (frames, 1 << 30));
    outStatus.store (outReady.load() ? "Detected"
                                    : (frames < minOnsets ? "Listening" : "Unclear"));
}

TempoDetector::Result TempoDetector::getResult() const
{
    Result r;
    r.bpm = outBpm.load();
    r.confidence = outConfidence.load();
    r.ready = outReady.load();
    r.status = outStatus.load();
    r.onsets = outOnsets.load();
    return r;
}

} // namespace k4
