#include "dsp/Psola.h"

#include <cmath>
#include <algorithm>

namespace k4
{

namespace
{
    constexpr float kPi = 3.14159265358979323846f;
}

void Psola::prepare (double sampleRate, int maxBlockSize, int numChannels,
                     int maxChunkSize, int latencySamples)
{
    fs = sampleRate;
    blockSize = std::max (1, maxBlockSize);
    chunkSize = std::max (16, maxChunkSize);
    numCh = std::max (1, std::min ((int) maxChannels, numChannels));

    minPeriod = (float) (fs / 1600.0);              // 1.6 kHz ceiling
    maxPeriod = (float) (fs / 40.0);                // 40 Hz floor

    // The latency budget is decided by the caller: it has to cover one full
    // grain window plus one processing chunk. The window is the hard floor,
    // because a grain cannot be finalised before all of its samples exist.
    latency = std::max (latencySamples, chunkSize + 160);

    ringSize = 1;
    while (ringSize < latency * 4 + blockSize * 4 + 4096)
        ringSize <<= 1;
    ringMask = ringSize - 1;

    for (int c = 0; c < (int) maxChannels; ++c)
    {
        inRing[c].assign ((size_t) ringSize, 0.0f);
        accRing[c].assign ((size_t) ringSize, 0.0f);
    }
    gainRing.assign ((size_t) ringSize, 0.0f);

    reset();
}

void Psola::reset()
{
    for (int c = 0; c < (int) maxChannels; ++c)
    {
        std::fill (inRing[c].begin(), inRing[c].end(), 0.0f);
        std::fill (accRing[c].begin(), accRing[c].end(), 0.0f);
    }
    std::fill (gainRing.begin(), gainRing.end(), 0.0f);

    inAbs = 0;
    outAbs = -(int64_t) latency;
    nextCentre = 0.0;
    markPos = -1.0;
    psSmoothed = 200.0;
    ratioSmoothed = 1.0;
}

void Psola::setSourcePeriod (float periodSamples) noexcept
{
    psTarget = std::max (minPeriod, std::min (maxPeriod, periodSamples));
}

void Psola::setRatio (float ratio) noexcept
{
    ratioTarget = std::max (0.25f, std::min (4.0f, ratio));
}

void Psola::setWindowScale (float scale) noexcept
{
    windowScale = std::max (0.4f, std::min (1.0f, scale));
}

void Psola::renderGrain (double centre, int half, double sourceCentre)
{
    const int len = half * 2;
    if (len <= 0 || len > ringSize / 2)
        return;

    const float step = 2.0f * kPi / (float) len;

    // Grains are written at a fractional output position. Rounding the centre
    // while keeping the source position fractional would give every grain a
    // different sub-sample shift, and the overlap-add would comb-filter the
    // high end. Distributing each sample over two neighbours keeps the relative
    // shift between consecutive grains constant, which is what makes a ratio of
    // one a clean, transparent pass-through.
    const double start = centre - (double) half;
    const int    iStart = (int) std::floor (start);
    const float  frac   = (float) (start - (double) iStart);

    const int   srcInt  = (int) std::floor (sourceCentre);
    const float srcFrac = (float) (sourceCentre - (double) srcInt);

    const float w0Scale = 1.0f - frac;
    const float w1Scale = frac;
    const float src0Scale = 1.0f - srcFrac;
    const float src1Scale = srcFrac;

    float* acc0 = accRing[0].data();
    float* acc1 = numCh > 1 ? accRing[1].data() : nullptr;
    const float* in0 = inRing[0].data();
    const float* in1 = numCh > 1 ? inRing[1].data() : nullptr;
    float* gain = gainRing.data();

    // Hann window by recurrence: two multiplies per sample instead of a call
    // to cos(), which matters because every sample is covered by two grains.
    const double cs = std::cos ((double) step);
    const double sn = std::sin ((double) step);
    double c = 1.0, s = 0.0;

    int d0 = iStart & ringMask;
    int s0 = (srcInt - half) & ringMask;

    for (int i = 0; i < len; ++i)
    {
        const float w = 0.5f - 0.5f * (float) c;

        const int d1 = (d0 + 1) & ringMask;
        const int s1 = (s0 + 1) & ringMask;

        const float wA = w * w0Scale;
        const float wB = w * w1Scale;

        const float v0 = in0[s0] * src0Scale + in0[s1] * src1Scale;
        acc0[d0] += wA * v0;
        acc0[d1] += wB * v0;

        if (acc1 != nullptr)
        {
            const float v1 = in1[s0] * src0Scale + in1[s1] * src1Scale;
            acc1[d0] += wA * v1;
            acc1[d1] += wB * v1;
        }

        gain[d0] += wA;
        gain[d1] += wB;

        d0 = (d0 + 1) & ringMask;
        s0 = (s0 + 1) & ringMask;

        const double nc = c * cs - s * sn;
        s = s * cs + c * sn;
        c = nc;
    }
}

void Psola::process (const float* const* in, float* const* out, int numSamples)
{
    if (numSamples <= 0)
        return;

    // ---- 1. write the input block into the ring --------------------------
    for (int c = 0; c < numCh; ++c)
    {
        float* dst = inRing[c].data();
        const float* src = in[c];
        int idx = (int) (inAbs & ringMask);

        if (src == nullptr)
        {
            for (int i = 0; i < numSamples; ++i)
            {
                dst[idx] = 0.0f;
                idx = (idx + 1) & ringMask;
            }
        }
        else
        {
            for (int i = 0; i < numSamples; ++i)
            {
                dst[idx] = src[i];
                idx = (idx + 1) & ringMask;
            }
        }
    }
    inAbs += numSamples;

    // ---- 2. render every grain whose source window is available ----------
    const double halfCap = (double) (latency - chunkSize - 16) * 0.5;

    for (int guard = 0; guard < 8192; ++guard)
    {
        psSmoothed    += (psTarget    - psSmoothed)    * 0.5;
        ratioSmoothed += (ratioTarget - ratioSmoothed) * 0.5;

        double po = psSmoothed / std::max (0.05, ratioSmoothed);
        po = std::max ((double) minPeriod * 0.5,
                       std::min ((double) maxPeriod * 2.0, po));

        double halfD = std::max (psSmoothed, po) * (double) windowScale;
        halfD = std::min (halfD, halfCap);
        const int half = std::max (8, (int) halfD);

        if (nextCentre + (double) half + 2.0 > (double) inAbs)
            break;                       // need more input before this grain

        const double target = nextCentre;
        const double p = std::max ((double) minPeriod, psSmoothed);

        // Analysis marks live on a grid of source periods. Grains are emitted
        // at the target period, so the ratio between the two grids is the pitch
        // ratio; skipping or repeating a whole period keeps the grids aligned
        // without changing the duration.
        //
        // The source lag (the distance between a grain's source mark and its
        // output centre) is the delay the shifter adds on top of its reported
        // latency, so it must stay bounded and deterministic. Keeping it in
        // [0, one period) makes the lag exactly zero at a ratio of one, which
        // is the pass-through and bypass case: there the total delay is exactly
        // getLatencySamples(), so the host, the dry path and an A/B check all
        // agree. Shifting material drifts the lag inside that one-period window
        // (unavoidable for a duration-preserving PSOLA), never outside it.
        if (markPos < 0.0 || std::abs (ratioSmoothed - 1.0) < 1.0e-6
            || std::abs (target - markPos) > 3.0 * p)
            markPos = target;

        for (int step = 0; step < 16; ++step)
        {
            if (markPos + p <= target)      // lag reached one period: repeat it
                markPos += p;
            else if (markPos > target)      // lag went negative: skip a period
                markPos -= p;
            else
                break;
        }

        markPos = std::max (markPos, target - p + 1.0e-9);

        renderGrain (nextCentre, half, markPos);
        nextCentre += po;
    }

    // ---- 3. emit finalised output ----------------------------------------
    // A grain scheduled later may use a longer window than the one just
    // rendered (the window follows the smoothed period). Reserve for the
    // largest window the scheduler can produce from the current and target
    // control values, otherwise a growing window could reach back into output
    // that has already been emitted.
    const double psTargetSafe = std::max ((double) psSmoothed, (double) psTarget);
    const double poTargetSafe = std::max (psSmoothed / std::max (0.05, ratioSmoothed),
                                          (double) psTarget / std::max (0.05, (double) ratioTarget));
    double halfReserve = std::max (psTargetSafe, poTargetSafe) * (double) windowScale;
    halfReserve = std::min (halfReserve, halfCap);
    const double finalUpTo = nextCentre - halfReserve;

    for (int i = 0; i < numSamples; ++i)
    {
        const int64_t m = outAbs + i;

        if (m >= 0 && (double) m < finalUpTo)
        {
            const int idx = (int) (m & ringMask);
            const float g = gainRing[(size_t) idx];
            const float invG = (g > 1.0e-4f) ? (1.0f / g) : 0.0f;

            for (int c = 0; c < numCh; ++c)
            {
                if (out[c] != nullptr)
                    out[c][i] = accRing[c][(size_t) idx] * invG;
                accRing[c][(size_t) idx] = 0.0f;
            }
            gainRing[(size_t) idx] = 0.0f;
        }
        else
        {
            // A sample before the start of the timeline is dropped, but any
            // grain that already wrote here must not be left in the ring: the
            // ring is indexed modulo its size, so that residue would be read
            // again by the output sample one ring cycle later and would double
            // the overlap-add gain there (a step discontinuity at the wrap).
            if (m < 0)
            {
                const int idx = (int) (m & ringMask);
                for (int c = 0; c < numCh; ++c)
                    accRing[c][(size_t) idx] = 0.0f;
                gainRing[(size_t) idx] = 0.0f;
            }

            for (int c = 0; c < numCh; ++c)
                if (out[c] != nullptr)
                    out[c][i] = 0.0f;
        }
    }

    outAbs += numSamples;
}

} // namespace k4
