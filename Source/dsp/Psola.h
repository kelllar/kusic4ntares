#pragma once

#include <vector>
#include <cstdint>

namespace k4
{

/** Pitch synchronous overlap-add pitch shifter (TD-PSOLA).

    Grains are taken from the input at pitch marks spaced one source period
    apart and placed at the output at one target period apart. The window is a
    Hann of two periods, so the overlap-add is unity gain when the target and
    source periods agree, which makes the unit a bit-transparent pass-through
    at a ratio of exactly 1.

    All state is preallocated. process() performs no allocation, no locking and
    no I/O.

    Latency is a design parameter: the shifter can only finalise an output
    sample once no future grain can touch it, which costs one window length.

    The source lag (source mark to output centre) is kept below one source
    period and is exactly zero at a ratio of one, so a unity-ratio pass-through
    is delayed by exactly getLatencySamples(). Shifting material adds a
    grain-grid phase of less than one period, which is inherent to any
    duration-preserving PSOLA.
*/
class Psola
{
public:
    void prepare (double sampleRate, int maxBlockSize, int numChannels,
                  int maxChunkSize, int latencySamples);
    void reset();

    /** Source period in samples (1 / detected f0). */
    void setSourcePeriod (float periodSamples) noexcept;
    /** Pitch ratio: output frequency / input frequency. 1 = unity. */
    void setRatio (float ratio) noexcept;

    /** Scales the grain window. 1.0 is the transparent modern window, smaller
        values give the shorter, brighter grains of the classic algorithm. */
    void setWindowScale (float scale) noexcept;

    void process (const float* const* in, float* const* out, int numSamples);

    int  getLatencySamples() const noexcept { return latency; }

private:
    void renderGrain (double centre, int half, double sourceCentre);

    static constexpr int maxChannels = 2;

    double fs = 48000.0;
    int    latency = 0;
    int    blockSize = 512;
    int    chunkSize = 128;
    int    numCh = 2;

    int    ringSize = 1 << 16;
    int    ringMask = ringSize - 1;

    std::vector<float> inRing[maxChannels];
    std::vector<float> accRing[maxChannels];
    std::vector<float> gainRing;

    int64_t inAbs = 0;
    int64_t outAbs = 0;

    double  nextCentre = 0.0;
    double  markPos = -1.0;
    double  psSmoothed = 200.0;
    double  ratioSmoothed = 1.0;
    float   psTarget = 200.0f;
    float   ratioTarget = 1.0f;
    float   minPeriod = 40.0f;
    float   maxPeriod = 1200.0f;
    float   windowScale = 1.0f;
};

} // namespace k4
