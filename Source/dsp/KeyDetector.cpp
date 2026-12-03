#include "dsp/KeyDetector.h"

#include <cmath>
#include <algorithm>
#include <cstring>

namespace k4
{

namespace
{
    constexpr float kPi = 3.14159265358979323846f;

    // Krumhansl-Kessler key profiles.
    const double majorProfile[12] = { 6.35, 2.23, 3.48, 2.33, 4.38, 4.09,
                                      2.52, 5.19, 2.39, 3.66, 2.29, 2.88 };
    const double minorProfile[12] = { 6.33, 2.68, 3.52, 5.38, 2.60, 3.53,
                                      2.54, 4.75, 3.98, 2.69, 3.34, 3.17 };

    double correlation (const double* a, const double* b)
    {
        double ma = 0.0, mb = 0.0;
        for (int i = 0; i < 12; ++i) { ma += a[i]; mb += b[i]; }
        ma /= 12.0; mb /= 12.0;

        double num = 0.0, da = 0.0, db = 0.0;
        for (int i = 0; i < 12; ++i)
        {
            const double x = a[i] - ma;
            const double y = b[i] - mb;
            num += x * y;
            da += x * x;
            db += y * y;
        }
        return num / (std::sqrt (da * db) + 1.0e-12);
    }
}

void KeyDetector::prepare (double sampleRate, int /*maxBlockSize*/)
{
    fs = sampleRate;

    // Key detection is an offline-ish estimate, so trade time resolution for
    // frequency resolution: 10.8 Hz bins cannot separate semitones at C3.
    // ~0.25 s gives 2.7 Hz bins at 44.1 kHz.
    fftOrder = Fft::nextOrder (std::max (4096, (int) (fs * 0.25)));
    fftSize = 1 << fftOrder;
    hopSize = fftSize / 2;
    bins = fftSize / 2 + 1;

    window.resize ((size_t) fftSize);
    for (int i = 0; i < fftSize; ++i)
        window[(size_t) i] = 0.5f - 0.5f * std::cos (2.0f * kPi * (float) i / (float) (fftSize - 1));

    frame.assign ((size_t) fftSize, 0.0f);
    re.assign ((size_t) fftSize, 0.0f);
    im.assign ((size_t) fftSize, 0.0f);
    magnitude.assign ((size_t) bins, 0.0f);

    // The window is 0.25 s, so at 192 kHz fftSize alone is 65536 samples: a
    // fixed 64k ring would wrap mid-window. Keep the old 64k floor for large
    // blocks and grow in powers of two with the window.
    int historySize = 1 << 16;
    while (historySize < fftSize * 2)
        historySize <<= 1;

    history.assign ((size_t) historySize, 0.0f);
    historyMask = historySize - 1;

    fft.prepare (fftOrder);
    reset();
}

void KeyDetector::reset()
{
    std::fill (history.begin(), history.end(), 0.0f);
    std::fill (chroma, chroma + 12, 0.0);
    written = 0;
    analysed = 0;
    totalEnergy = 0.0;
    frames = 0;
    result = Result();
    lockedResult = Result();
    publishResult();
}

void KeyDetector::process (const float* const* channels, int numChannels, int numSamples)
{
    if (numSamples <= 0)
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

    while (written - analysed >= hopSize)
    {
        analysed += hopSize;
        analyseFrame();
    }

    // Publish once per block so a lock change is reflected even while the
    // chroma is steady or the input is silent (analyseFrame does not always
    // reach updateEstimate).
    publishResult();
}

void KeyDetector::analyseFrame()
{
    // newest fftSize samples, windowed
    const int64_t start = written - fftSize;
    if (start < 0)
        return;

    double energy = 0.0;
    for (int i = 0; i < fftSize; ++i)
    {
        const float v = history[(size_t) ((start + i) & historyMask)];
        energy += (double) v * v;
        frame[(size_t) i] = v * window[(size_t) i];
        re[(size_t) i] = frame[(size_t) i];
        im[(size_t) i] = 0.0f;
    }

    if (energy < 1.0e-7 || ! std::isfinite (energy))
        return;

    fft.forward (re.data(), im.data());

    for (int b = 0; b < bins; ++b)
        magnitude[(size_t) b] = std::sqrt (re[(size_t) b] * re[(size_t) b]
                                           + im[(size_t) b] * im[(size_t) b]);

    // ---- harmonic suppression -------------------------------------------
    // A note's 3rd harmonic is a fifth above it, so folding raw magnitudes
    // makes every major triad vote for its own dominant. Walk the spectrum
    // low to high, keep local peaks as fundamentals, and heavily attenuate
    // their harmonics before they can be counted.
    double frameChroma[12] = {};

    auto fold = [&] (double f, double m)
    {
        // The bass carries the root, so give the low register extra weight.
        if (f < 220.0) m *= 2.2;
        const double midi = 69.0 + 12.0 * std::log2 (f / (double) referenceHz);
        double pcFloat = std::fmod (midi, 12.0);
        if (pcFloat < 0.0) pcFloat += 12.0;

        const int lo = (int) pcFloat;
        const double frac = pcFloat - (double) lo;

        frameChroma[lo] += m * (1.0 - frac);
        frameChroma[(lo + 1) % 12] += m * frac;
    };

    const int bMin = std::max (2, (int) std::floor (55.0 * (double) fftSize / fs));
    const int bMax = std::min (bins - 2, (int) std::ceil (5000.0 * (double) fftSize / fs));

    for (int b = bMin; b <= bMax; ++b)
    {
        const double mag = magnitude[(size_t) b];
        if (mag < 1.0e-9)
            continue;

        // local maximum only
        if (mag < magnitude[(size_t) (b - 1)] || mag < magnitude[(size_t) (b + 1)])
            continue;

        const double f = (double) b * fs / (double) fftSize;
        fold (f, std::log1p (mag));

        // attenuate this peak's harmonics
        for (int h = 2; h <= 6; ++h)
        {
            const int hb = b * h;
            if (hb >= bins - 1) break;

            for (int k = -2; k <= 2; ++k)
                if (hb + k > 0 && hb + k < bins)
                    magnitude[(size_t) (hb + k)] *= 0.06f;
        }
    }

    // Decay the running chroma so the estimate follows the music. Use a time
    // constant rather than a per-frame factor, so the result does not change
    // with the sample rate or the hop size.
    const double hopSeconds = (double) hopSize / fs;
    const double decay = accumulate ? 1.0 : std::exp (-hopSeconds / 1.20);
    for (int i = 0; i < 12; ++i)
        chroma[i] = chroma[i] * decay + frameChroma[i];

    totalEnergy += energy;
    ++frames;

    updateEstimate();
}

void KeyDetector::updateEstimate()
{
    double norm = 0.0;
    for (int i = 0; i < 12; ++i)
        norm += chroma[i];

    if (norm < 1.0e-9)
    {
        result = Result();
        result.status = "No signal";
        return;
    }

    double normalised[12];
    for (int i = 0; i < 12; ++i)
        normalised[i] = chroma[i] / norm;

    double best = -2.0, second = -2.0;
    int bestRoot = 0;
    bool bestMinor = false;

    for (int root = 0; root < 12; ++root)
    {
        double rotated[12];
        for (int i = 0; i < 12; ++i)
            rotated[i] = normalised[(i + root) % 12];

        const double rMajor = correlation (rotated, majorProfile);
        const double rMinor = correlation (rotated, minorProfile);

        if (rMajor > best) { second = best; best = rMajor; bestRoot = root; bestMinor = false; }
        else if (rMajor > second) second = rMajor;

        if (rMinor > best) { second = best; best = rMinor; bestRoot = root; bestMinor = true; }
        else if (rMinor > second) second = rMinor;
    }

    result.root = bestRoot;
    result.minor = bestMinor;

    // Confidence blends absolute fit with the margin over the runner-up: a
    // strong fit that barely beats another key is still ambiguous.
    const double margin = std::max (0.0, best - second);
    const double fit = std::max (0.0, best);
    const double conf = std::min (1.0, 0.55 * std::min (1.0, fit / 0.75)
                                        + 0.45 * std::min (1.0, margin / 0.18));

    result.confidence = std::isfinite (conf) ? (float) std::min (1.0, std::max (0.0, conf)) : 0.0f;
    result.ready = frames > 6 && conf > 0.12;

    if (! result.ready)
        result.status = frames <= 6 ? "Analysing..." : "Ambiguous";
    else
        result.status = "Detected";

    for (int i = 0; i < 12; ++i)
        result.chroma[i] = (float) normalised[i];

    if (locked)
        lockedResult = result;
}

KeyDetector::Result KeyDetector::getResult() const
{
    // Seqlock reader: retry while the writer is mid-update. The writer's odd
    // phase lasts one small memcpy-equivalent of atomic stores, so a retry
    // storm is not a practical concern.
    for (int attempt = 0; attempt < 64; ++attempt)
    {
        const auto before = publishedSeq.load (std::memory_order_acquire);
        if ((before & 1u) != 0u)
            continue;

        std::uint32_t words[payloadWords] {};
        for (int i = 0; i < payloadWords; ++i)
            words[i] = published[i].load (std::memory_order_relaxed);

        std::atomic_thread_fence (std::memory_order_acquire);

        if (publishedSeq.load (std::memory_order_relaxed) == before)
        {
            Result snapshot;
            static_assert (sizeof (words) >= sizeof (Result), "payload buffer too small");
            std::memcpy (&snapshot, words, sizeof (Result));
            return snapshot;
        }
    }

    return Result();
}

void KeyDetector::publishResult()
{
    // What getResult() used to decide at read time is decided here, so the
    // reader is a pure snapshot copy (lock override included).
    const Result snapshot = (locked && lockedResult.ready) ? lockedResult : result;

    std::uint32_t words[payloadWords] {};
    static_assert (sizeof (words) >= sizeof (Result), "payload buffer too small");
    std::memcpy (words, &snapshot, sizeof (Result));

    const auto seq = publishedSeq.load (std::memory_order_relaxed);
    publishedSeq.store (seq + 1, std::memory_order_relaxed);   // odd: writing
    std::atomic_thread_fence (std::memory_order_release);

    for (int i = 0; i < payloadWords; ++i)
        published[i].store (words[i], std::memory_order_relaxed);

    publishedSeq.store (seq + 2, std::memory_order_release);   // even: stable
}

} // namespace k4
