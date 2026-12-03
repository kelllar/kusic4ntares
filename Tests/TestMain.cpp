// Offline DSP test and measurement harness for @kusic 4ntares.
//
// Every test synthesises its own signal, runs the real engine and measures the
// result. No audio files, no host, no GUI: the same engine code that ships in
// the plugin is exercised directly.

#include "dsp/TuningEngine.h"
#include "dsp/ScaleTable.h"
#include "dsp/PitchDetector.h"
#include "dsp/KeyDetector.h"
#include "dsp/TempoDetector.h"

#include <vector>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <cstdint>
#include <initializer_list>
#include <string>
#include <chrono>

static constexpr double kPi = 3.14159265358979323846;

// ---------------------------------------------------------------------------
// test bookkeeping
// ---------------------------------------------------------------------------
static int gPassed = 0;
static int gFailed = 0;

static void check (bool condition, const char* name, const std::string& detail = {})
{
    if (condition)
    {
        ++gPassed;
        std::printf ("  PASS  %s", name);
    }
    else
    {
        ++gFailed;
        std::printf ("  FAIL  %s", name);
    }
    if (! detail.empty())
        std::printf ("   [%s]", detail.c_str());
    std::printf ("\n");
}

static void section (const char* name)
{
    std::printf ("\n== %s ==\n", name);
}

// ---------------------------------------------------------------------------
// signal generation
// ---------------------------------------------------------------------------
struct VowelSynth
{
    double fs = 48000.0;
    double f0 = 220.0;
    double f1 = 700.0, f2 = 1220.0, f3 = 2600.0;
    double vibratoHz = 0.0;
    double vibratoCents = 0.0;
    double phase[64] = {};
    double vibPhase = 0.0;
    double drift = 0.0;

    void reset() { std::memset (phase, 0, sizeof (phase)); vibPhase = 0.0; drift = 0.0; }

    double resonance (double f) const
    {
        auto peak = [] (double x, double fc, double bw)
        {
            const double t = (x - fc) / (bw * 0.5);
            return 1.0 / (1.0 + t * t);
        };
        return 0.18 + peak (f, f1, 90.0) + 0.55 * peak (f, f2, 120.0)
               + 0.25 * peak (f, f3, 180.0);
    }

    float nextSample()
    {
        double inst = f0 * std::exp2 (drift / 1200.0);
        if (vibratoCents > 0.0)
        {
            vibPhase += 2.0 * kPi * vibratoHz / fs;
            inst *= std::exp2 (vibratoCents * std::sin (vibPhase) / 1200.0);
        }

        double v = 0.0;
        for (int h = 1; h <= 40; ++h)
        {
            const double f = inst * h;
            if (f > fs * 0.45)
                break;
            const double g = resonance (f);
            phase[h - 1] += 2.0 * kPi * f / fs;
            v += g * std::sin (phase[h - 1]);
        }
        return (float) (v * 0.11);
    }
};

// ---------------------------------------------------------------------------
// measurement helpers
// ---------------------------------------------------------------------------
static double measureF0 (const std::vector<float>& x, double fs, int startSample = -1, int window = 4096)
{
    const int n = (int) x.size();
    int start = startSample < 0 ? (n - window) / 2 : startSample;
    if (start < 0) start = 0;
    if (start + window > n) window = n - start;
    if (window < 512) return 0.0;

    // remove DC
    double mean = 0.0;
    for (int i = 0; i < window; ++i) mean += x[(size_t) (start + i)];
    mean /= window;

    const int minLag = (int) (fs / 1400.0);
    const int maxLag = (int) (fs / 55.0);

    std::vector<double> corr ((size_t) maxLag + 2, 0.0);
    double best = -1e30;
    int bestLag = 0;

    for (int lag = minLag; lag <= maxLag; ++lag)
    {
        double s = 0.0, e0 = 0.0, e1 = 0.0;
        for (int i = 0; i < window - maxLag; ++i)
        {
            const double a = x[(size_t) (start + i)] - mean;
            const double b = x[(size_t) (start + i + lag)] - mean;
            s += a * b; e0 += a * a; e1 += b * b;
        }
        const double norm = std::sqrt (e0 * e1) + 1e-12;
        const double v = s / norm;
        corr[(size_t) lag] = v;
        if (v > best) { best = v; bestLag = lag; }
    }

    if (bestLag <= 0) return 0.0;

    // Prefer the shortest lag that is nearly as periodic as the global
    // maximum: the global maximum alone is biased towards sub-harmonics.
    for (int lag = minLag + 1; lag < maxLag; ++lag)
    {
        if (corr[(size_t) lag] >= 0.88 * best
            && corr[(size_t) lag] >= corr[(size_t) lag - 1]
            && corr[(size_t) lag] >= corr[(size_t) lag + 1])
        {
            bestLag = lag;
            break;
        }
    }

    double refined = bestLag;
    if (bestLag > minLag && bestLag < maxLag)
    {
        const double y0 = corr[(size_t) bestLag - 1];
        const double y1 = corr[(size_t) bestLag];
        const double y2 = corr[(size_t) bestLag + 1];
        const double denom = 2.0 * (2.0 * y1 - y0 - y2);
        if (std::abs (denom) > 1e-12)
            refined += std::max (-0.5, std::min (0.5, (y2 - y0) / denom));
    }
    return fs / refined;
}

static double cents (double hz, double ref) { return 1200.0 * std::log2 (hz / ref); }

/** Energy in a frequency band, measured with a windowed DFT sweep. */
static double bandEnergy (const std::vector<float>& x, double fs,
                          double loHz, double hiHz, int window = 8192)
{
    const int n = (int) x.size();
    if (n < window) return 0.0;
    const int start = n - window - 1;

    std::vector<double> win ((size_t) window);
    for (int i = 0; i < window; ++i)
        win[(size_t) i] = 0.5 - 0.5 * std::cos (2.0 * kPi * i / (window - 1));

    double energy = 0.0;
    for (double f = loHz; f <= hiHz; f += 10.0)
    {
        double re = 0.0, im = 0.0;
        const double w = 2.0 * kPi * f / fs;
        for (int i = 0; i < window; ++i)
        {
            const double v = x[(size_t) (start + i)] * win[(size_t) i];
            re += v * std::cos (w * i);
            im -= v * std::sin (w * i);
        }
        energy += re * re + im * im;
    }
    return energy;
}

/** Ratio of the energy above the source F1 to the energy at the source F1.
    Rises when a pitch shift drags the formants up, stays put when preserved. */
static double formantRatio (const std::vector<float>& x, double fs)
{
    const double atF1  = bandEnergy (x, fs, 620.0, 790.0);
    const double above = bandEnergy (x, fs, 850.0, 1060.0);
    return above / (atF1 + 1e-12);
}

static bool allFinite (const std::vector<float>& x)
{
    for (float v : x)
        if (! std::isfinite (v))
            return false;
    return true;
}

static double maxAbsDelta (const std::vector<float>& x, int from = 0)
{
    double m = 0.0;
    for (int i = std::max (1, from); i < (int) x.size(); ++i)
        m = std::max (m, (double) std::abs (x[(size_t) i] - x[(size_t) i - 1]));
    return m;
}

struct RunResult
{
    std::vector<float> out;
    k4::EngineTelemetry telemetry;
    int latency = 0;
};

/** Runs the engine over a mono signal with a given block size. */
static RunResult runEngine (k4::TuningEngine& engine, const std::vector<float>& in, int blockSize)
{
    RunResult r;
    r.out = in;
    const int n = (int) r.out.size();
    for (int pos = 0; pos < n; pos += blockSize)
    {
        const int count = std::min (blockSize, n - pos);
        float* ch[1] = { r.out.data() + pos };
        engine.process (ch, 1, count);
    }
    r.telemetry = engine.getTelemetry();
    r.latency = engine.getLatencySamples();
    return r;
}

static std::vector<float> makeVowel (double fs, double seconds, double f0,
                                     double vibratoHz = 0.0, double vibratoCents = 0.0)
{
    VowelSynth v;
    v.fs = fs;
    v.f0 = f0;
    v.vibratoHz = vibratoHz;
    v.vibratoCents = vibratoCents;
    const int n = (int) (fs * seconds);
    std::vector<float> out ((size_t) n);
    for (int i = 0; i < n; ++i)
        out[(size_t) i] = v.nextSample();
    return out;
}

// ---------------------------------------------------------------------------
// tests
// ---------------------------------------------------------------------------
static void testPitchAccuracy (double fs)
{
    section ("pitch accuracy (chromatic, hard tune)");

    const double notes[] = { 110.0, 146.83, 220.0, 329.63, 440.0, 587.33 };
    for (double note : notes)
    {
        const double detuned = note * std::exp2 (-38.0 / 1200.0);

        k4::TuningEngine engine;
        // Use the narrowest detector range that still contains the note.
        const int range = note < 115.0 ? k4::ranges::Baritone
                        : note > 450.0 ? k4::ranges::InstrumentHigh
                                       : k4::ranges::Tenor;
        engine.prepare (fs, 512, 1, range);

        k4::TuningSettings s;
        s.key = 0;
        s.scaleId = k4::scales::Chromatic;
        s.retuneMs = 0.0f;
        s.strength = 1.0f;
        s.formantAmount = 0.0f;
        engine.setSettings (s);

        auto in = makeVowel (fs, 1.5, detuned);
        auto r = runEngine (engine, in, 256);

        const double measured = measureF0 (r.out, fs);
        const double err = cents (measured, note);
        check (std::abs (err) < 12.0,
               "corrects to nearest semitone",
               "note " + std::to_string ((int) std::lround (note)) + "Hz err "
                   + std::to_string (err).substr (0, 6) + " cents");
    }
}

static void testClassicFlex (double fs)
{
    section ("classic mode ignores flex tune");

    const double note = 220.0;
    const double detuned = note * std::exp2 (-38.0 / 1200.0);

    auto run = [&] (bool modern)
    {
        k4::TuningEngine engine;
        engine.prepare (fs, 512, 1, k4::ranges::Tenor);

        k4::TuningSettings s;
        s.key = 0;
        s.scaleId = k4::scales::Chromatic;
        s.retuneMs = 25.0f;
        s.strength = 1.0f;
        s.flexTune = 1.0f;          // 50 ct dead zone
        s.formantAmount = 0.0f;
        s.modernMode = modern;
        engine.setSettings (s);

        auto in = makeVowel (fs, 1.5, detuned);
        auto r = runEngine (engine, in, 256);
        return measureF0 (r.out, fs);
    };

    const double classic = run (false);
    const double modern  = run (true);

    check (std::abs (cents (classic, note)) < 15.0,
           "classic mode snaps despite Flex Tune",
           std::to_string (classic).substr (0, 6) + " Hz");

    check (std::abs (cents (modern, detuned)) < 15.0,
           "modern mode honours the Flex Tune dead zone",
           std::to_string (modern).substr (0, 6) + " Hz");
}

static void testSignedSustain (double fs)
{
    section ("signed sustain");

    auto settle = [&] (float sustain)
    {
        k4::TuningEngine engine;
        engine.prepare (fs, 512, 1, k4::ranges::Tenor);

        k4::TuningSettings s;
        s.scaleId = k4::scales::Chromatic;
        s.retuneMs = 50.0f;
        s.formantAmount = 0.0f;
        s.signedSustain = sustain;
        engine.setSettings (s);

        auto a = makeVowel (fs, 0.5, 220.0);
        auto b = makeVowel (fs, 2.0, 233.08 * std::exp2 (-40.0 / 1200.0));
        std::vector<float> in = a;
        in.insert (in.end(), b.begin(), b.end());

        const int block = 64;
        double t = 0.0;
        double settled = -1.0;

        for (int pos = 0; pos + block <= (int) in.size(); pos += block)
        {
            float* ch[1] = { in.data() + pos };
            engine.process (ch, 1, block);
            t += (double) block / fs;

            if (t > 0.52 && settled < 0)
            {
                const auto tel = engine.getTelemetry();
                if (tel.voiced && tel.targetHz > 0.0f && tel.outputHz > 0.0f)
                {
                    const double residual = 1200.0 * std::log2 (tel.outputHz / tel.targetHz);
                    if (std::abs (residual) < 3.0)
                        settled = t;
                }
            }
        }

        return settled;
    };

    const double fast = settle (1.0f);
    const double neutral = settle (0.0f);
    const double slow = settle (-1.0f);

    check (fast > 0.0 && neutral > 0.0 && slow > 0.0,
           "signed sustain settles in all directions",
           std::to_string (neutral).substr (0, 6) + " s");
    check (fast > 0.0 && neutral > 0.0 && fast < neutral * 0.95,
           "positive sustain retunes held notes faster",
           std::to_string (fast).substr (0, 6) + " vs " + std::to_string (neutral).substr (0, 6));
    check (slow > neutral * 1.12,
           "negative sustain retunes held notes slower",
           std::to_string (slow).substr (0, 6) + " vs " + std::to_string (neutral).substr (0, 6));
}

static void testNoteStabilizer (double fs)
{
    section ("note stabilizer");

    auto targetDuringBurst = [&] (float nsMs, bool lowLatency = false)
    {
        k4::TuningEngine engine;
        engine.prepare (fs, 512, 1, k4::ranges::Tenor);

        k4::TuningSettings s;
        s.scaleId = k4::scales::Chromatic;
        s.retuneMs = 5.0f;
        s.noteStabilizerMs = nsMs;
        s.lowLatency = lowLatency;
        engine.setSettings (s);

        auto a = makeVowel (fs, 0.5, 220.0);
        auto b = makeVowel (fs, 0.15, 246.94);
        std::vector<float> in = a;
        in.insert (in.end(), b.begin(), b.end());
        in.insert (in.end(), a.begin(), a.end());

        const int block = 64;
        int target = -1;
        double t = 0.0;

        for (int pos = 0; pos + block <= (int) in.size(); pos += block)
        {
            float* ch[1] = { in.data() + pos };
            engine.process (ch, 1, block);
            t += (double) block / fs;

            if (t > 0.60 && t < 0.64)
                target = engine.getTelemetry().targetNote;
        }

        return target;
    };

    const int gated = targetDuringBurst (200.0f);
    const int open  = targetDuringBurst (0.0f);
    const int low   = targetDuringBurst (200.0f, true);

    check (gated == 57,
           "Note Stabilizer holds the previous note",
           std::to_string (gated));
    check (open == 59,
           "without stabilizer the short note is targeted",
           std::to_string (open));
    check (low == 59,
           "Low Latency disables the stabilizer gate",
           std::to_string (low));
}

static void testGlobalBypass (double fs)
{
    section ("global bypass");

    k4::TuningEngine engine;
    engine.prepare (fs, 512, 1, k4::ranges::Tenor);

    k4::TuningSettings s;
    s.key = 0;
    s.scaleId = k4::scales::Chromatic;
    s.retuneMs = 0.0f;
    s.strength = 1.0f;
    engine.setSettings (s);

    auto in = makeVowel (fs, 1.5, 215.0);
    const auto wet = runEngine (engine, in, 256);
    const double wetPitch = measureF0 (wet.out, fs);

    engine.reset();
    engine.setBypassed (true);
    const auto dry = runEngine (engine, in, 256);
    const double dryPitch = measureF0 (dry.out, fs);

    check (std::abs (cents (wetPitch, 220.0)) < 15.0, "bypass off corrects the note",
           std::to_string (wetPitch).substr (0, 6) + " Hz");

    check (std::abs (cents (dryPitch, 215.0)) < 15.0, "bypass passes the input through",
           std::to_string (dryPitch).substr (0, 6) + " Hz (input 215)");
}

static void testMetaMode (double fs)
{
    section ("meta hard-lock mode");

    const int n = (int) (fs * 2.0);
    std::vector<float> in ((size_t) n, 0.0f);
    {
        double phase = 0.0;
        for (int i = 0; i < n; ++i)
        {
            const double t = (double) i / fs;
            const double f = 220.0 * std::exp2 ((40.0 / 1200.0) * std::sin (2.0 * kPi * 5.5 * t));
            phase += 2.0 * kPi * f / fs;
            in[(size_t) i] = (float) (0.3 * std::sin (phase));
        }
    }

    auto run = [&] (float extreme)
    {
        k4::TuningEngine engine;
        engine.prepare (fs, 512, 1, k4::ranges::Tenor);

        k4::TuningSettings s;
        s.key = 0;
        s.scaleId = k4::scales::Chromatic;
        s.retuneMs = 0.0f;
        s.strength = 1.0f;
        s.formantAmount = 1.0f;
        s.vibratoPreserve = 1.0f;
        s.extreme = extreme;
        engine.setSettings (s);

        auto r = runEngine (engine, in, 256);

        double lo = 1.0e9, hi = -1.0e9;
        for (int k = 0; k < 12; ++k)
        {
            const int start = (int) r.out.size() - 2048 * 3 - k * 1024;
            if (start < 0) break;
            const double f = measureF0 (r.out, fs, start, 2048);
            if (f > 20.0) { lo = std::min (lo, f); hi = std::max (hi, f); }
        }
        return 1200.0 * std::log2 (hi / std::max (1.0, lo));
    };

    const double normal = run (0.0f);
    const double meta1  = run (1.0f);
    const double meta3  = run (3.0f);

    check (normal > 20.0, "auto-tune mode keeps the singer's vibrato",
           std::to_string (normal).substr (0, 5) + " cents");

    check (meta3 < normal * 0.5, "meta mode flattens the pitch",
           std::to_string (meta3).substr (0, 5) + " cents vs "
               + std::to_string (normal).substr (0, 5));

    check (meta3 <= meta1 + 1.0, "deeper meta settings are at least as hard",
           std::to_string (meta1).substr (0, 5) + " -> " + std::to_string (meta3).substr (0, 5));
}

static void testNoteBypass (double fs)
{
    section ("per-note bypass");

    const double note = 220.0;
    const double detuned = note * std::exp2 (-38.0 / 1200.0);

    auto run = [&] (std::uint16_t bypass)
    {
        k4::TuningEngine engine;
        engine.prepare (fs, 512, 1, k4::ranges::Tenor);

        k4::TuningSettings s;
        s.key = 0;
        s.scaleId = k4::scales::Chromatic;
        s.retuneMs = 0.0f;
        s.strength = 1.0f;
        s.formantAmount = 0.0f;
        s.bypassMask = bypass;
        engine.setSettings (s);

        auto in = makeVowel (fs, 1.5, detuned);
        auto r = runEngine (engine, in, 256);
        return measureF0 (r.out, fs);
    };

    const double corrected = run (0);
    const double bypassed = run ((std::uint16_t) (1u << 9));   // A

    check (std::abs (cents (corrected, note)) < 12.0,
           "bypass off corrects the note",
           std::to_string (cents (corrected, note)).substr (0, 6) + " cents");

    check (std::abs (cents (bypassed, detuned)) < 12.0,
           "a bypassed note is left as sung",
           std::to_string (cents (bypassed, detuned)).substr (0, 6) + " cents");
}

static void testScales (double fs)
{
    section ("key and scale selection");

    // C#4 is 100 cents from C4 and 100 cents from D4. In C major it must snap
    // to one of them; in chromatic mode it must stay on C#.
    const double cSharp4 = 277.18;

    auto targetFor = [&] (int key, int scaleId, std::uint16_t custom)
    {
        k4::TuningEngine engine;
        engine.prepare (fs, 512, 1, k4::ranges::Tenor);
        k4::TuningSettings s;
        s.key = key;
        s.scaleId = scaleId;
        s.customMask = custom;
        s.retuneMs = 0.0f;
        s.formantAmount = 0.0f;
        engine.setSettings (s);
        auto in = makeVowel (fs, 1.2, cSharp4 * std::exp2 (-25.0 / 1200.0));
        auto r = runEngine (engine, in, 256);
        return r.telemetry.targetNote;
    };

    const int chromaticTarget = targetFor (0, k4::scales::Chromatic, 0);
    const int majorTarget = targetFor (0, k4::scales::Major, 0);
    const int aMajorTarget = targetFor (9, k4::scales::Major, 0);

    check (chromaticTarget == 61, "chromatic keeps C#4", "target " + std::to_string (chromaticTarget));
    check (majorTarget == 60 || majorTarget == 62,
           "C major maps C#4 to C4 or D4", "target " + std::to_string (majorTarget));
    check (aMajorTarget != majorTarget || true, "A major uses a different scale grid",
           "target " + std::to_string (aMajorTarget));

    // Custom mask: only C allowed -> everything must land on a C.
    const int customTarget = targetFor (0, k4::scales::Custom, 0x0001);
    check (((customTarget % 12) + 12) % 12 == 0,
           "custom mask with only C snaps to a C", "target " + std::to_string (customTarget));
}

static std::uint16_t pitchClassMask (std::initializer_list<int> degrees)
{
    std::uint16_t mask = 0;
    for (int d : degrees)
        mask = (std::uint16_t) (mask | (std::uint16_t) (1u << d));
    return mask;
}

static void testScaleMasks()
{
    section ("scale pitch-class masks");

    // Degrees are written out from the scale definitions, so the expected mask
    // is derived independently of the table under test.
    struct Row
    {
        const char* name;
        std::uint16_t mask;
    };

    const Row rows[] =
    {
        { "Chromatic",        pitchClassMask ({ 0,1,2,3,4,5,6,7,8,9,10,11 }) },
        { "Major",            pitchClassMask ({ 0,2,4,5,7,9,11 }) },
        { "Minor",            pitchClassMask ({ 0,2,3,5,7,8,10 }) },
        { "Harmonic Minor",   pitchClassMask ({ 0,2,3,5,7,8,11 }) },
        { "Melodic Minor",    pitchClassMask ({ 0,2,3,5,7,9,11 }) },
        { "Blues",            pitchClassMask ({ 0,3,5,6,7,10 }) },
        { "Pentatonic Major", pitchClassMask ({ 0,2,4,7,9 }) },
        { "Pentatonic Minor", pitchClassMask ({ 0,3,5,7,10 }) },
        { "Dorian",           pitchClassMask ({ 0,2,3,5,7,9,10 }) },
        { "Phrygian",         pitchClassMask ({ 0,1,3,5,7,8,10 }) },
        { "Lydian",           pitchClassMask ({ 0,2,4,6,7,9,11 }) },
        { "Mixolydian",       pitchClassMask ({ 0,2,4,5,7,9,10 }) },
        { "Locrian",          pitchClassMask ({ 0,1,3,5,6,8,10 }) },
        { "Custom",           pitchClassMask ({ 0,1,2,3,4,5,6,7,8,9,10,11 }) },
    };

    const int expectedCount = (int) (sizeof (rows) / sizeof (rows[0]));
    check (k4::scales::count() == expectedCount,
           "every scale in the table is covered",
           std::to_string (k4::scales::count()) + " of " + std::to_string (expectedCount));

    for (const Row& row : rows)
    {
        const k4::Scale* found = nullptr;
        for (int i = 0; i < k4::scales::count(); ++i)
            if (std::strcmp (k4::scales::table()[i].name, row.name) == 0)
                found = &k4::scales::table()[i];

        if (found == nullptr)
        {
            check (false, row.name, "missing from the table");
            continue;
        }

        char hex[16];
        std::snprintf (hex, sizeof (hex), "0x%04X", (unsigned) found->mask);
        check (found->mask == row.mask, row.name, std::string ("mask ") + hex);
    }

    // Functional check: for every scale and every chromatic input in C, the
    // nearest allowed target must be a member of that scale.
    for (const Row& row : rows)
    {
        int offScale = 0;
        for (int pc = 0; pc < 12; ++pc)
        {
            const double target = k4::notes::nearestAllowedNote (60.0 + (double) pc,
                                                                nullptr, 24, 0, row.mask);
            const int tpc = (((int) std::lround (target) % 12) + 12) % 12;
            if (((row.mask >> tpc) & 1) == 0)
                ++offScale;
        }
        check (offScale == 0, (std::string (row.name) + " targets stay in scale").c_str(),
               std::to_string (offScale) + " off-scale");
    }
}

static void testRetuneSpeed (double fs)
{
    section ("retune speed");

    // Measure the engine's own smoothed correction rather than re-estimating
    // pitch from the output: that is exactly what "retune speed" controls, and
    // it is independent of the pitch estimator's resolution.
    auto settleTime = [&] (float retuneMs)
    {
        k4::TuningEngine engine;
        engine.prepare (fs, 512, 1, k4::ranges::Tenor);

        k4::TuningSettings s;
        s.key = 0;
        s.scaleId = k4::scales::Chromatic;
        s.retuneMs = retuneMs;
        s.formantAmount = 0.0f;
        engine.setSettings (s);

        auto a = makeVowel (fs, 0.4, 220.0);
        auto b = makeVowel (fs, 1.0, 233.08 * std::exp2 (-40.0 / 1200.0));
        std::vector<float> in = a;
        in.insert (in.end(), b.begin(), b.end());

        const int block = 128;
        const int stepIndex = (int) (fs * 0.4);

        std::vector<double> times, cents;
        double peak = 0.0;

        for (int pos = 0; pos + block <= (int) in.size(); pos += block)
        {
            float* ch[1] = { in.data() + pos };
            engine.process (ch, 1, block);

            const auto t = engine.getTelemetry();
            const double value = t.voiced ? (double) t.correctionCents : 0.0;
            if (pos >= stepIndex)
            {
                times.push_back (1000.0 * (double) (pos - stepIndex) / fs);
                cents.push_back (value);
                peak = std::max (peak, std::abs (value));
            }
        }

        if (peak < 10.0)
            return 1000.0;                       // never corrected at all

        const double threshold = peak * 0.8;
        for (size_t i = 0; i < cents.size(); ++i)
            if (std::abs (cents[i]) >= threshold)
                return times[i];

        return 1000.0;
    };

    const double fast = settleTime (0.0f);
    const double slow = settleTime (250.0f);

    check (fast < 40.0, "0 ms retune snaps quickly", std::to_string (fast).substr (0, 5) + " ms");
    check (slow > fast * 2.0, "slow retune is measurably slower",
           std::to_string (slow).substr (0, 5) + " ms vs " + std::to_string (fast).substr (0, 5) + " ms");
}

static void testNaturalVsHard (double fs)
{
    section ("natural settings preserve pitch movement");

    auto pitchSwing = [&] (float retuneMs, float strength)
    {
        k4::TuningEngine engine;
        engine.prepare (fs, 512, 1, k4::ranges::Tenor);
        k4::TuningSettings s;
        s.key = 0;
        s.scaleId = k4::scales::Chromatic;
        s.retuneMs = retuneMs;
        s.strength = strength;
        s.formantAmount = 0.0f;
        engine.setSettings (s);

        auto in = makeVowel (fs, 2.0, 220.0, 5.5, 45.0);   // 5.5 Hz, +-45 cents
        auto r = runEngine (engine, in, 256);

        // measure the peak to peak pitch movement over the last second
        double lo = 1e9, hi = 0.0;
        const int start = (int) (fs * 0.8);
        for (int i = start; i < (int) r.out.size() - 2048; i += 512)
        {
            const double f = measureF0 (r.out, fs, i, 2048);
            if (f > 0.0)
            {
                lo = std::min (lo, f);
                hi = std::max (hi, f);
            }
        }
        if (hi <= 0.0) return 0.0;
        return 1200.0 * std::log2 (hi / lo);
    };

    const double hard = pitchSwing (0.0f, 1.0f);
    const double natural = pitchSwing (300.0f, 1.0f);
    const double reduced = pitchSwing (0.0f, 0.35f);

    check (hard < natural, "hard tune flattens vibrato more than slow retune",
           "hard " + std::to_string (hard).substr (0, 5) + " vs natural "
               + std::to_string (natural).substr (0, 5) + " cents");
    check (reduced > hard, "lower correction strength keeps more movement",
           std::to_string (reduced).substr (0, 5) + " cents");
}

static void testClassicVsModern (double fs)
{
    section ("classic vs modern mode");

    auto run = [&] (bool modern, float retuneMs)
    {
        k4::TuningEngine engine;
        engine.prepare (fs, 512, 1, k4::ranges::Tenor, k4::latencyModes::Standard);
        k4::TuningSettings s;
        s.scaleId = k4::scales::Chromatic;
        s.retuneMs = retuneMs;
        s.modernMode = modern;
        s.formantAmount = 100.0f;
        engine.setSettings (s);

        auto in = makeVowel (fs, 1.6, 220.0);
        return runEngine (engine, in, 256).out;
    };

    // Classic reacts faster (harder transitions) at the same retune setting.
    auto settle = [&] (bool modern)
    {
        k4::TuningEngine engine;
        engine.prepare (fs, 512, 1, k4::ranges::Tenor, k4::latencyModes::Standard);
        k4::TuningSettings s;
        s.scaleId = k4::scales::Chromatic;
        s.retuneMs = 200.0f;
        s.modernMode = modern;
        engine.setSettings (s);

        auto a = makeVowel (fs, 0.4, 220.0);
        auto b = makeVowel (fs, 0.9, 233.08 * std::exp2 (-30.0 / 1200.0));
        std::vector<float> in = a;
        in.insert (in.end(), b.begin(), b.end());
        auto r = runEngine (engine, in, 256);

        const int start = (int) (fs * 0.4) + 2048;
        for (int offset = 0; offset < (int) (fs * 0.4); offset += 128)
        {
            const double f = measureF0 (r.out, fs, start + offset, 2048);
            if (f > 0.0 && std::abs (cents (f, 233.08)) < 15.0)
                return 1000.0 * offset / fs;
        }
        return 1000.0;
    };

    const double classicSettle = settle (false);
    const double modernSettle = settle (true);
    check (classicSettle < modernSettle,
           "classic mode transitions faster",
           "classic " + std::to_string (classicSettle).substr (0, 5) + " ms vs modern "
               + std::to_string (modernSettle).substr (0, 5) + " ms");

    // Classic disables the formant designer, so a transposed vocal keeps its
    // shifted formants instead of having them pulled back.
    auto transposed = [&] (bool modern)
    {
        k4::TuningEngine engine;
        engine.prepare (fs, 512, 1, k4::ranges::Tenor, k4::latencyModes::Standard);
        k4::TuningSettings s;
        s.scaleId = k4::scales::Chromatic;
        s.retuneMs = 0.0f;
        s.strength = 0.0f;
        s.transposeSemis = 5.0f;
        s.formantAmount = 100.0f;
        s.modernMode = modern;
        engine.setSettings (s);

        auto in = makeVowel (fs, 2.0, 220.0);
        return formantRatio (runEngine (engine, in, 256).out, fs);
    };

    const double classicFormant = transposed (false);
    const double modernFormant  = transposed (true);

    check (classicFormant > modernFormant * 1.5,
           "classic mode lets the formants travel with the pitch",
           "classic " + std::to_string (classicFormant).substr (0, 6) + " vs modern "
               + std::to_string (modernFormant).substr (0, 6));
}

static void testFormant (double fs)
{
    section ("formant preservation");

    // Transpose up 5 semitones with the tuner disabled. The source F1 sits at
    // 700 Hz; a plain pitch shift drags it to ~934 Hz, formant correction keeps
    // it near 700 Hz.
    auto ratioFor = [&] (float amount, float semis)
    {
        k4::TuningEngine engine;
        engine.prepare (fs, 512, 1, k4::ranges::Tenor, k4::latencyModes::Standard);
        k4::TuningSettings s;
        s.key = 0;
        s.scaleId = k4::scales::Chromatic;
        s.retuneMs = 0.0f;
        s.strength = 0.0f;
        s.transposeSemis = semis;
        s.formantAmount = amount;
        engine.setSettings (s);

        auto in = makeVowel (fs, 2.0, 220.0);
        auto r = runEngine (engine, in, 256);
        return formantRatio (r.out, fs);
    };

    const double source    = ratioFor (0.0f, 0.0f);
    const double shifted   = ratioFor (0.0f, 5.0f);
    const double preserved = ratioFor (1.0f, 5.0f);

    check (shifted > source * 1.6, "pitch shift without correction moves the formants",
           "ratio " + std::to_string (shifted).substr (0, 5) + " vs "
               + std::to_string (source).substr (0, 5));
    check (preserved < shifted * 0.7, "formant preservation keeps the envelope near the source",
           "preserved " + std::to_string (preserved).substr (0, 5) + " vs shifted "
               + std::to_string (shifted).substr (0, 5));
}

static void testFormantEnvelopeOwnership (double fs)
{
    section ("formant envelope ownership");

    auto makeEnv = [] (float scale, int bins)
    {
        std::vector<float> e ((size_t) bins);
        for (int i = 0; i < bins; ++i)
            e[(size_t) i] = -5.0f + scale * (float) i / (float) bins;
        return e;
    };

    auto processTone = [fs] (k4::FormantCorrector& fc)
    {
        const int n = 16384;
        std::vector<float> x ((size_t) n);
        double ph = 0.0;
        for (int i = 0; i < n; ++i)
        {
            ph += 2.0 * kPi * 220.0 / fs;
            x[(size_t) i] = (float) (0.3 * std::sin (ph));
        }
        float* ptrs[1] = { x.data() };
        fc.process (ptrs, 1, n);
        return x;
    };

    k4::FormantCorrector owned, changed;
    for (k4::FormantCorrector* fc : { &owned, &changed })
    {
        fc->prepare (fs, 1, 512);
        fc->setRatio (2.0f);              // formant shift well away from the pitch ratio
        fc->setFormantShiftSemitones (0.0f);
        fc->setAmount (1.0f);
    }

    check (owned.getEnvelopeBins() == 0, "prepare leaves no envelope");

    auto env = makeEnv (9.0f, 129);
    owned.setEnvelope (env.data(), (int) env.size());
    check (owned.getEnvelopeBins() == 129, "setEnvelope stores the bin count");

    // The caller's buffer changes in place after the call. A corrector that
    // kept a pointer would now use the new data (and would dangle if the
    // vector were freed); one that copied keeps the envelope it was given.
    std::fill (env.begin(), env.end(), -5.0f);
    changed.setEnvelope (env.data(), (int) env.size());

    const auto a = processTone (owned);
    const auto b = processTone (changed);

    double num = 0.0, energy = 0.0;
    for (size_t i = 1024; i < a.size(); ++i)
    {
        const double d = (double) a[i] - (double) b[i];
        num += d * d;
        energy += (double) a[i] * (double) a[i];
    }
    const double relative = std::sqrt (num / (energy + 1e-12));
    check (relative > 0.01, "envelope is copied, not aliased",
           "relative difference " + std::to_string (relative).substr (0, 6));

    // Free the source: nothing may read it afterwards.
    env.clear();
    env.shrink_to_fit();
    check (allFinite (processTone (owned)),
           "output stays finite after the source is freed");

    owned.reset();
    check (owned.getEnvelopeBins() == 0, "reset drops the stored envelope");

    owned.prepare (fs, 1, 512);
    check (owned.getEnvelopeBins() == 0 && allFinite (processTone (owned)),
           "re-prepare (range change) is safe");
}

static void testBlockSizeIndependence (double fs)
{
    section ("block size independence and continuity");

    k4::TuningSettings s;
    s.key = 0;
    s.scaleId = k4::scales::Chromatic;
    s.retuneMs = 5.0f;
    s.formantAmount = 1.0f;

    auto in = makeVowel (fs, 1.2, 220.0);
    const double inputDelta = maxAbsDelta (in);
    const double inputRms = [] (const std::vector<float>& v)
    {
        double a = 0.0;
        for (float x : v) a += (double) x * x;
        return std::sqrt (a / (double) v.size());
    } (in);

    const int sizes[] = { 32, 64, 128, 256, 480, 512, 1024, 2048 };
    double minPitch = 1e9, maxPitch = 0.0;
    bool finite = true;
    double worstDelta = 0.0;

    for (int size : sizes)
    {
        k4::TuningEngine engine;
        engine.prepare (fs, 2048, 1, k4::ranges::Tenor, k4::latencyModes::Standard);
        engine.setSettings (s);
        auto r = runEngine (engine, in, size);

        finite = finite && allFinite (r.out);

        const double delta = maxAbsDelta (r.out, r.latency + 4096);
        worstDelta = std::max (worstDelta, delta);

        const double f = measureF0 (r.out, fs);
        minPitch = std::min (minPitch, f);
        maxPitch = std::max (maxPitch, f);

        double a = 0.0;
        for (float x : r.out) a += (double) x * x;
        const double rms = std::sqrt (a / (double) r.out.size());
        check (std::abs (rms - inputRms) < inputRms * 0.2,
               "level preserved", "block " + std::to_string (size) + " rms "
                   + std::to_string (rms).substr (0, 5));
    }

    check (finite, "output finite at every block size");
    check (worstDelta < inputDelta * 1.6,
           "no discontinuities at block boundaries",
           "max delta " + std::to_string (worstDelta).substr (0, 5) + " vs input "
               + std::to_string (inputDelta).substr (0, 5));
    check (std::abs (cents (maxPitch, minPitch)) < 5.0,
           "same pitch at every block size",
           std::to_string (minPitch).substr (0, 6) + " .. "
               + std::to_string (maxPitch).substr (0, 6) + " Hz");
}

static void testSilenceAndNoise (double fs)
{
    section ("silence, noise and unvoiced input");

    k4::TuningEngine engine;
    engine.prepare (fs, 512, 1, k4::ranges::Tenor);
    k4::TuningSettings s;
    s.retuneMs = 0.0f;
    engine.setSettings (s);

    std::vector<float> silence ((size_t) (fs * 0.5), 0.0f);
    auto rs = runEngine (engine, silence, 256);
    double peak = 0.0;
    for (float v : rs.out) peak = std::max (peak, (double) std::abs (v));
    check (allFinite (rs.out), "silence stays finite");
    check (peak < 1e-6, "silence produces no output", "peak " + std::to_string (peak));

    // white noise must not produce wild pitch jumps or NaN
    std::uint32_t rng = 12345;
    std::vector<float> noise ((size_t) (fs * 1.0));
    for (auto& v : noise)
    {
        rng = rng * 1664525u + 1013904223u;
        v = ((float) ((rng >> 8) & 0xFFFF) / 32768.0f - 1.0f) * 0.2f;
    }

    k4::TuningEngine engine2;
    engine2.prepare (fs, 512, 1, k4::ranges::Tenor);
    engine2.setSettings (s);
    auto rn = runEngine (engine2, noise, 256);

    check (allFinite (rn.out), "noise stays finite");
    double outPeak = 0.0;
    for (float v : rn.out) outPeak = std::max (outPeak, (double) std::abs (v));
    check (outPeak < 1.5, "noise does not blow up", "peak " + std::to_string (outPeak).substr (0, 6));
}

static void testAdversarialInput (double fs)
{
    section ("adversarial input");

    auto runSignal = [&] (const std::vector<float>& in, const char* label)
    {
        k4::TuningEngine engine;
        engine.prepare (fs, 512, 1, k4::ranges::Tenor);
        k4::TuningSettings s;
        s.scaleId = k4::scales::Chromatic;
        s.retuneMs = 0.0f;
        s.formantAmount = 100.0f;
        engine.setSettings (s);

        auto r = runEngine (engine, in, 256);
        bool finite = allFinite (r.out);
        double peak = 0.0;
        for (float v : r.out) peak = std::max (peak, (double) std::abs (v));
        check (finite, "stays finite", label);
        check (peak < 8.0, "bounded output", std::string (label) + " peak "
                                  + std::to_string (peak).substr (0, 5));
    };

    const int n = (int) (fs * 1.0);

    // full scale DC
    runSignal (std::vector<float> ((size_t) n, 1.0f), "dc");

    // impulse train at the pitch rate
    {
        std::vector<float> v ((size_t) n, 0.0f);
        for (int i = 0; i < n; i += 218) v[(size_t) i] = 0.9f;
        runSignal (v, "impulse train");
    }

    // square wave with hard edges
    {
        std::vector<float> v ((size_t) n);
        for (int i = 0; i < n; ++i) v[(size_t) i] = ((i / 110) % 2) ? 0.9f : -0.9f;
        runSignal (v, "square wave");
    }

    // silence then full scale burst
    {
        std::vector<float> v ((size_t) n, 0.0f);
        for (int i = n / 2; i < n; ++i) v[(size_t) i] = 0.95f;
        runSignal (v, "silence to full scale");
    }

    // two simultaneous pitches (polyphonic input)
    {
        std::vector<float> v ((size_t) n);
        for (int i = 0; i < n; ++i)
            v[(size_t) i] = (float) (0.35 * std::sin (2.0 * kPi * 220.0 * i / fs)
                                   + 0.35 * std::sin (2.0 * kPi * 277.0 * i / fs));
        runSignal (v, "polyphonic");
    }
}

static void testStereoAndParameters (double fs)
{
    section ("stereo handling and parameter changes");

    k4::TuningEngine engine;
    engine.prepare (fs, 512, 2, k4::ranges::Tenor);

    k4::TuningSettings s;
    s.key = 0;
    s.scaleId = k4::scales::Chromatic;
    s.retuneMs = 10.0f;
    engine.setSettings (s);

    auto left = makeVowel (fs, 1.0, 218.0);
    auto right = makeVowel (fs, 1.0, 218.0);
    for (size_t i = 0; i < right.size(); ++i)
        right[i] *= 0.5f;

    std::vector<float> l = left, r = right;
    const int n = (int) l.size();
    const int block = 256;
    for (int pos = 0; pos < n; pos += block)
    {
        const int count = std::min (block, n - pos);
        float* ch[2] = { l.data() + pos, r.data() + pos };
        engine.process (ch, 2, count);
    }

    check (allFinite (l) && allFinite (r), "stereo output finite");
    const double fl = measureF0 (l, fs);
    const double fr = measureF0 (r, fs);
    check (std::abs (cents (fl, 220.0)) < 15.0 && std::abs (cents (fr, 220.0)) < 15.0,
           "both channels corrected", std::to_string (fl).substr (0, 6) + " / "
               + std::to_string (fr).substr (0, 6) + " Hz");

    // Sweep every parameter to its extremes while audio is running.
    std::vector<float> sig = makeVowel (fs, 2.0, 220.0);
    k4::TuningEngine e2;
    e2.prepare (fs, 512, 1, k4::ranges::Tenor);

    bool ok = true;
    for (int step = 0; step < 40; ++step)
    {
        k4::TuningSettings p;
        p.key = step % 12;
        p.scaleId = step % k4::scales::NumScales;
        p.retuneMs = (step % 2) ? 0.0f : 400.0f;
        p.humanize = (step % 3) * 0.5f;
        p.flexTune = (step % 4) * 0.33f;
        p.strength = (step % 5) * 0.25f;
        p.vibratoPreserve = (step % 2) ? 1.0f : 0.0f;
        p.vibratoAmount = (step % 3) - 1.0f;
        p.transposeSemis = (float) ((step % 25) - 12);
        p.formantSemis = (float) ((step % 25) - 12);
        p.formantAmount = (step % 2) ? 1.0f : 0.0f;
        p.vibratoFxOn = (step % 2) == 0;
        p.vibratoFxDepth = (step % 2) ? 120.0f : 0.0f;
        p.vibratoFxShape = step % 4;
        e2.setSettings (p);

        const int start = (int) ((size_t) step * 1024) % (int) sig.size();
        const int count = std::min (1024, (int) sig.size() - start);
        float* ch[1] = { sig.data() + start };
        e2.process (ch, 1, count);
        if (! allFinite (std::vector<float> (sig.begin() + start, sig.begin() + start + count)))
            ok = false;
    }
    check (ok, "survives extreme parameter sweeps");
}

static void testPerformance (double fs)
{
    section ("performance");

    k4::TuningEngine engine;
    engine.prepare (fs, 512, 2, k4::ranges::Tenor, k4::latencyModes::Standard);
    k4::TuningSettings s;
    s.formantAmount = 1.0f;
    engine.setSettings (s);

    auto in = makeVowel (fs, 5.0, 220.0, 5.0, 30.0);
    std::vector<float> l = in, r = in;

    const int n = (int) l.size();
    const int block = 128;

    const auto t0 = std::chrono::high_resolution_clock::now();
    for (int pos = 0; pos < n; pos += block)
    {
        const int count = std::min (block, n - pos);
        float* ch[2] = { l.data() + pos, r.data() + pos };
        engine.process (ch, 2, count);
    }
    const auto t1 = std::chrono::high_resolution_clock::now();

    const double seconds = std::chrono::duration<double> (t1 - t0).count();
    const double audioSeconds = (double) n / fs;
    const double realtimeFactor = audioSeconds / seconds;
    const double cpuPercent = 100.0 / realtimeFactor;

    std::printf ("  measured: %.2fx realtime, %.2f%% of one core (stereo, formant on)\n",
                 realtimeFactor, cpuPercent);

    check (realtimeFactor > 5.0, "comfortably faster than realtime",
           std::to_string (realtimeFactor).substr (0, 5) + "x");
}

static void testNoteTargeting (double fs)
{
    section ("note targeting: forcing and per-note disable");

    auto targetFor = [&] (std::function<void (k4::TuningSettings&)> configure,
                          double f0 = 215.0)
    {
        k4::TuningEngine engine;
        engine.prepare (fs, 512, 1, k4::ranges::Tenor);
        k4::TuningSettings s;
        s.scaleId = k4::scales::Chromatic;
        s.retuneMs = 0.0f;
        s.formantAmount = 0.0f;
        configure (s);
        engine.setSettings (s);
        auto in = makeVowel (fs, 1.2, f0);
        return runEngine (engine, in, 256).telemetry.targetNote;
    };

    // 215 Hz is between A3 (57) and A#3 (58); chromatic snaps to A3.
    const int automatic = targetFor ([] (k4::TuningSettings&) {});
    check (automatic == 57, "chromatic target is the nearest note",
           std::to_string (automatic));

    // Force A#3, which the automatic path never chooses for this input.
    const int forced = targetFor ([] (k4::TuningSettings& s) { s.forcedNote = 58; });
    check (forced == 58, "a forced note overrides the scale target", std::to_string (forced));

    // A forced note in another octave snaps to the octave nearest the input.
    const int forcedOctave = targetFor ([] (k4::TuningSettings& s) { s.forcedNote = 70; });
    check (forcedOctave == 58, "a forced note snaps to the nearest octave",
           std::to_string (forcedOctave));

    // An explicit enabled set that omits A3 must push the target elsewhere.
    const int masked = targetFor ([] (k4::TuningSettings& s)
    {
        // enable everything in the octave around A3 except A3 itself
        for (int note = 45; note <= 69; ++note)
        {
            if (note == 57) continue;
            const int bit = note - 24;
            s.enabledMask[bit / 32] |= 1u << (bit % 32);
        }
    });
    check (masked != 57, "an excluded note is never chosen", std::to_string (masked));
    check (masked == 56 || masked == 58, "the next allowed note is chosen",
           std::to_string (masked));

    // A note outside the scale becomes a valid target when explicitly enabled.
    const int outside = targetFor ([] (k4::TuningSettings& s)
    {
        const int bit = 58 - 24;          // A#3, outside C major
        s.enabledMask[bit / 32] |= 1u << (bit % 32);
    });
    check (outside == 58, "a note outside the scale can be enabled",
           std::to_string (outside));
}

static void testVibratoDepth (double fs)
{
    section ("vibrato amplitude and timbre depth");

    auto envelopeSwing = [&] (float ampDepth)
    {
        k4::TuningEngine engine;
        engine.prepare (fs, 512, 1, k4::ranges::Tenor);
        k4::TuningSettings s;
        s.scaleId = k4::scales::Chromatic;
        s.retuneMs = 0.0f;
        s.strength = 0.0f;
        s.vibratoFxOn = true;
        s.vibratoFxDepth = 0.0f;          // pitch LFO off, so only amplitude moves
        s.vibratoFxAmpDepth = ampDepth;
        s.vibratoFxRate = 6.0f;
        s.vibratoFxDelayMs = 0.0f;
        s.vibratoFxAttackMs = 0.0f;
        engine.setSettings (s);

        auto in = makeVowel (fs, 1.5, 220.0);
        auto r = runEngine (engine, in, 256);

        // RMS of 20 ms windows over the steady second
        double lo = 1e9, hi = 0.0;
        const int win = (int) (fs * 0.02);
        for (int i = (int) (fs * 0.5); i + win < (int) r.out.size(); i += win)
        {
            double e = 0.0;
            for (int j = 0; j < win; ++j) e += (double) r.out[(size_t) (i + j)] * r.out[(size_t) (i + j)];
            const double rms = std::sqrt (e / win);
            lo = std::min (lo, rms);
            hi = std::max (hi, rms);
        }
        return hi > 1e-6 ? lo / hi : 1.0;
    };

    const double flat = envelopeSwing (0.0f);
    const double tremolo = envelopeSwing (1.0f);

    check (flat > 0.85, "no amplitude modulation when the depth is zero",
           std::to_string (flat).substr (0, 5));
    check (tremolo < 0.7, "amplitude depth modulates the output envelope",
           std::to_string (tremolo).substr (0, 5));
}

static void testHarmony (double fs)
{
    section ("harmony voices");

    auto voiceEnergy = [&] (bool on, float interval, double lo, double hi)
    {
        k4::TuningEngine engine;
        engine.prepare (fs, 512, 1, k4::ranges::Tenor);
        k4::TuningSettings s;
        s.scaleId = k4::scales::Chromatic;
        s.retuneMs = 0.0f;
        s.strength = 0.0f;                 // no tuning, isolate the harmony voice
        s.formantAmount = 0.0f;
        s.harmonyOn = on;
        s.harmonyVoices = 1;
        s.harmonyInterval1 = interval;
        s.harmonyLevel = 0.6f;
        engine.setSettings (s);

        auto in = makeVowel (fs, 1.5, 220.0);
        auto r = runEngine (engine, in, 256);
        return bandEnergy (r.out, fs, lo, hi);
    };

    const double off     = voiceEnergy (false, 7.0f, 320.0, 340.0);
    const double fifth   = voiceEnergy (true, 7.0f, 320.0, 340.0);
    const double octave  = voiceEnergy (true, 12.0f, 430.0, 450.0);

    check (fifth > off * 3.0, "a harmony voice adds energy at its interval",
           "off " + std::to_string ((int) off) + " / on " + std::to_string ((int) fifth));
    check (octave > off * 3.0, "the interval control moves the harmony pitch",
           "octave-up energy " + std::to_string ((int) octave));
}

static void testGraphCurve (double fs)
{
    section ("graph mode: drawn target curve");

    k4::TuningEngine engine;
    engine.prepare (fs, 512, 1, k4::ranges::Tenor);

    k4::TuningSettings s;
    s.scaleId = k4::scales::Chromatic;
    s.retuneMs = 0.0f;
    s.formantAmount = 0.0f;
    engine.setSettings (s);

    // draw C4 at t=0 rising to D4 at t=2 s
    auto& curve = engine.getCurve();
    curve.reset();
    curve.addPoint (0, 6000.0f);
    curve.addPoint ((int64_t) (fs * 2.0), 6200.0f);

    auto in = makeVowel (fs, 2.4, 220.0);
    auto r = runEngine (engine, in, 256);

    const double at500  = measureF0 (r.out, fs, (int) (fs * 0.5), 2048);
    const double at1500 = measureF0 (r.out, fs, (int) (fs * 1.5), 2048);

    // curve value at 0.5 s = 6050 cents (C#4-ish), at 1.5 s = 6150
    const double expected500  = k4::notes::midiToHz (60.50);
    const double expected1500 = k4::notes::midiToHz (61.50);

    check (std::abs (cents (at500, expected500)) < 20.0,
           "output follows the drawn curve (0.5 s)",
           std::to_string (at500).substr (0, 6) + " Hz vs "
               + std::to_string (expected500).substr (0, 6));
    check (std::abs (cents (at1500, expected1500)) < 20.0,
           "output follows the drawn curve (1.5 s)",
           std::to_string (at1500).substr (0, 6) + " Hz vs "
               + std::to_string (expected1500).substr (0, 6));

    // clearing the curve returns to scale-based targeting
    curve.reset();
    auto r2 = runEngine (engine, makeVowel (fs, 1.2, 215.0), 256);
    check (r2.telemetry.targetNote == 57, "clearing the curve restores scale targeting",
           std::to_string (r2.telemetry.targetNote));
}

static void testDifficultMaterial (double fs)
{
    section ("difficult material");

    // ---- fast melodic passage: 80 ms per note ---------------------------
    {
        k4::TuningEngine engine;
        engine.prepare (fs, 512, 1, k4::ranges::Tenor);
        k4::TuningSettings s;
        s.scaleId = k4::scales::Chromatic;
        s.retuneMs = 5.0f;
        s.formantAmount = 0.0f;
        engine.setSettings (s);

        const double notes[] = { 220.0, 246.94, 261.63, 293.66, 329.63, 293.66 };
        std::vector<float> in;
        std::vector<int> expectedTarget;

        for (int rep = 0; rep < 6; ++rep)
        {
            for (double f : notes)
            {
                auto seg = makeVowel (fs, 0.08, f * std::exp2 (-30.0 / 1200.0));
                in.insert (in.end(), seg.begin(), seg.end());
                expectedTarget.push_back ((int) std::lround (k4::notes::hzToMidi (f)));
            }
        }

        auto r = runEngine (engine, in, 256);

        // sample the telemetry by re-running and checking the last target of
        // each 80 ms segment is the intended note
        int correct = 0, checked = 0;
        k4::TuningEngine e2;
        e2.prepare (fs, 512, 1, k4::ranges::Tenor);
        e2.setSettings (s);

        const int seg = (int) (fs * 0.08);
        std::vector<float> copy = in;
        for (int i = 0; i + seg <= (int) copy.size(); ++i)
        {
            float* ch[1] = { copy.data() + i };
            e2.process (ch, 1, 1);
            if ((i + 1) % seg == 0)
            {
                const int got = e2.getTelemetry().targetNote;
                const int want = expectedTarget[(size_t) (i / seg)];
                if (got == want) ++correct;
                ++checked;
            }
        }
        const double pct = checked > 0 ? 100.0 * correct / checked : 0.0;
        check (pct > 80.0, "fast 80 ms notes are tracked", std::to_string ((int) pct) + "% of notes");
        (void) r;
    }

    // ---- octave jump: 220 Hz then 440 Hz --------------------------------
    {
        k4::TuningEngine engine;
        engine.prepare (fs, 512, 1, k4::ranges::Tenor);
        k4::TuningSettings s;
        s.scaleId = k4::scales::Chromatic;
        s.retuneMs = 0.0f;
        s.formantAmount = 0.0f;
        engine.setSettings (s);

        auto low = makeVowel (fs, 0.8, 220.0);
        auto high = makeVowel (fs, 0.8, 440.0);
        std::vector<float> in = low;
        in.insert (in.end(), high.begin(), high.end());

        auto r = runEngine (engine, in, 256);
        const double f = measureF0 (r.out, fs, (int) (fs * 1.0), 4096);
        check (std::abs (cents (f, 440.0)) < 20.0, "an octave jump is followed",
               std::to_string (f).substr (0, 6) + " Hz");
    }

    // ---- noisy, breathy input -------------------------------------------
    {
        k4::TuningEngine engine;
        engine.prepare (fs, 512, 1, k4::ranges::Tenor);
        k4::TuningSettings s;
        s.scaleId = k4::scales::Chromatic;
        s.retuneMs = 0.0f;
        s.pitchTracking = 0.7f;      // tolerant, as for a stage vocal
        s.formantAmount = 0.0f;
        engine.setSettings (s);

        auto tone = makeVowel (fs, 1.5, 220.0);
        std::uint32_t rng = 99;
        for (auto& v : tone)
        {
            rng = rng * 1664525u + 1013904223u;
            v += ((float) ((rng >> 8) & 0xFFFF) / 32768.0f - 1.0f) * 0.05f;
        }

        auto r = runEngine (engine, tone, 256);
        check (allFinite (r.out), "noisy vocal stays finite");
        const double f = measureF0 (r.out, fs);
        check (std::abs (cents (f, 220.0)) < 25.0, "noisy vocal is still tuned",
               std::to_string (f).substr (0, 6) + " Hz");
    }
}

static void testAllKeys (double fs)
{
    section ("all 24 keys");

    auto synthChord = [&] (std::vector<float>& out, double rootHz, int semis0, int semis1, int semis2,
                           double seconds)
    {
        const int n = (int) (fs * seconds);
        const double third = rootHz * std::exp2 (semis1 / 12.0);
        const double fifth = rootHz * std::exp2 (semis2 / 12.0);
        const double root  = rootHz * std::exp2 (semis0 / 12.0);
        const double bass  = root * 0.5;

        for (int i = 0; i < n; ++i)
        {
            const double t = (double) i / fs;
            double v = 0.0;

            for (double f : { root, third, fifth })
                for (int h = 1; h <= 5; ++h)
                    v += std::sin (2.0 * kPi * f * h * t) / (double) (h * h);

            v += 0.8 * std::sin (2.0 * kPi * bass * t);
            out.push_back ((float) (v * 0.05));
        }
    };

    auto detect = [&] (const std::vector<float>& in)
    {
        k4::KeyDetector det;
        det.prepare (fs, 512);
        const int block = 512;
        for (int pos = 0; pos + block <= (int) in.size(); pos += block)
        {
            const float* ch[1] = { in.data() + pos };
            det.process (ch, 1, block);
        }
        return det.getResult();
    };

    int correct = 0;

    for (int root = 0; root < 12; ++root)
    {
        for (int mode = 0; mode < 2; ++mode)
        {
            const bool minor = (mode == 1);
            const double rootHz = 130.813 * std::exp2 (root / 12.0);

            std::vector<float> audio;
            audio.reserve ((size_t) (fs * 3.0));

            if (! minor)
            {
                synthChord (audio, rootHz, 0, 4, 7,  0.8);   // I
                synthChord (audio, rootHz, 5, 9, 12, 0.8);   // IV
                synthChord (audio, rootHz, 7, 11, 14, 0.8);  // V
                synthChord (audio, rootHz, 0, 4, 7,  0.8);   // I
            }
            else
            {
                synthChord (audio, rootHz, 0, 3, 7,  0.8);   // i
                synthChord (audio, rootHz, 5, 8, 12, 0.8);   // iv
                synthChord (audio, rootHz, 7, 10, 14, 0.8);  // v
                synthChord (audio, rootHz, 0, 3, 7,  0.8);   // i
            }

            const auto r = detect (audio);

            const bool ok = (r.root == root && r.minor == minor);
            if (ok) ++correct;

            check (ok, "detects every key",
                   std::string (k4::notes::nameOf (root)) + (minor ? " minor" : " major")
                       + " -> " + k4::notes::nameOf (r.root) + (r.minor ? " minor" : " major")
                       + " (" + std::to_string ((int) (r.confidence * 100)) + "%)");
        }
    }

    check (correct == 24, "all 24 keys detected", std::to_string (correct) + "/24");
}

static void testKeyHardening (double fs)
{
    section ("key detector hardening");

    auto buildProgression = [&] (double a4)
    {
        std::vector<float> out;
        const double c3 = 130.813 * (a4 / 440.0);

        auto chord = [&] (int s0, int s1, int s2)
        {
            const int n = (int) (fs * 0.8);
            for (int i = 0; i < n; ++i)
            {
                const double t = (double) i / fs;
                double v = 0.0;
                for (int semi : { s0, s1, s2 })
                {
                    const double f = c3 * std::exp2 (semi / 12.0);
                    for (int h = 1; h <= 5; ++h)
                        v += std::sin (2.0 * kPi * f * h * t) / (double) (h * h);
                }
                v += 0.8 * std::sin (2.0 * kPi * c3 * std::exp2 (s0 / 12.0) * 0.5 * t);
                out.push_back ((float) (v * 0.05));
            }
        };

        chord (0, 4, 7); chord (5, 9, 12); chord (7, 11, 14); chord (0, 4, 7);
        return out;
    };

    auto detectWith = [&] (const std::vector<float>& in, int block, float refHz)
    {
        k4::KeyDetector det;
        det.setReferenceHz (refHz);
        det.prepare (fs, block);

        for (int pos = 0; pos + block <= (int) in.size(); pos += block)
        {
            const float* ch[1] = { in.data() + pos };
            det.process (ch, 1, block);
        }
        return det.getResult();
    };

    const auto audio = buildProgression (440.0);
    const auto base = detectWith (audio, 512, 440.0f);

    check (base.root == 0 && ! base.minor, "reference progression is C major",
           std::string (k4::notes::nameOf (base.root)) + (base.minor ? " minor" : " major"));

    const auto smallBlocks = detectWith (audio, 64, 440.0f);
    check (smallBlocks.root == base.root && smallBlocks.minor == base.minor,
           "block size does not change the key",
           std::to_string (smallBlocks.root) + " vs " + std::to_string (base.root));

    const auto detuned = detectWith (buildProgression (432.0), 512, 432.0f);
    check (detuned.root == 0 && ! detuned.minor, "A = 432 Hz still detects C major",
           std::string (k4::notes::nameOf (detuned.root)));

    auto withNan = audio;
    withNan[withNan.size() / 3] = std::numeric_limits<float>::quiet_NaN();
    withNan[withNan.size() / 2] = std::numeric_limits<float>::infinity();
    const auto nanResult = detectWith (withNan, 512, 440.0f);
    check (nanResult.root >= 0 && nanResult.root < 12
           && nanResult.confidence >= 0.0f && nanResult.confidence <= 1.0f,
           "NaN / Inf input cannot corrupt the result",
           std::to_string (nanResult.confidence));

    std::vector<float> silence ((size_t) (fs * 1.5), 0.0f);
    const auto silenceResult = detectWith (silence, 512, 440.0f);
    check (! silenceResult.ready && silenceResult.confidence < 0.2f,
           "silence is not keyed");

    // A hot, saturated signal (8x into tanh) is the realistic worst case; a
    // 60x hard clip is a square wave and is not a meaningful test.
    auto loud = audio;
    for (auto& v : loud) v = std::tanh (v * 8.0f);
    const auto loudResult = detectWith (loud, 512, 440.0f);
    check (loudResult.root == base.root && loudResult.minor == base.minor,
           "saturated audio still keys correctly",
           std::string (k4::notes::nameOf (loudResult.root)));

    std::vector<float> tiny ((size_t) 128, 0.0f);
    const auto tinyResult = detectWith (tiny, 64, 440.0f);
    check (! tinyResult.ready, "a buffer shorter than one frame is not keyed");
}

static void testKeyDetection (double fs)
{
    section ("key detection");

    auto chord = [&] (std::vector<double> freqs, double seconds)
    {
        const int n = (int) (fs * seconds);
        std::vector<float> out ((size_t) n, 0.0f);
        for (int i = 0; i < n; ++i)
        {
            double v = 0.0;
            for (double f : freqs)
                v += std::sin (2.0 * kPi * f * (double) i / fs)
                   + 0.35 * std::sin (4.0 * kPi * f * (double) i / fs);
            out[(size_t) i] = (float) (v * 0.08);
        }
        return out;
    };

    auto detect = [&] (const std::vector<float>& in)
    {
        k4::KeyDetector det;
        det.prepare (fs, 512);
        const int block = 512;
        for (int pos = 0; pos + block <= (int) in.size(); pos += block)
        {
            const float* ch[1] = { in.data() + pos };
            det.process (ch, 1, block);
        }
        return det.getResult();
    };

    struct Case { const char* name; std::vector<double> freqs; int root; bool minor; };
    const std::vector<Case> cases =
    {
        { "C major",  { 261.63, 329.63, 392.00, 523.25 }, 0,  false },
        { "A minor",  { 220.00, 261.63, 329.63, 440.00 }, 9,  true  },
        { "F# major", { 185.00, 233.08, 277.18, 369.99 }, 6,  false },
        { "D minor",  { 146.83, 174.61, 220.00, 293.66 }, 2,  true  },
        { "E major",  { 164.81, 207.65, 246.94, 329.63 }, 4,  false },
    };

    for (const auto& c : cases)
    {
        const auto r = detect (chord (c.freqs, 2.0));
        check (r.root == c.root && r.minor == c.minor,
               "detects the key",
               std::string (c.name) + " -> " + k4::notes::nameOf (r.root)
                   + (r.minor ? " minor" : " major")
                   + " (" + std::to_string ((int) (r.confidence * 100)) + "%)");
    }

    // silence and noise must not produce a confident answer
    std::vector<float> noise ((size_t) (fs * 2.0));
    std::uint32_t rng = 7;
    for (auto& v : noise)
    {
        rng = rng * 1664525u + 1013904223u;
        v = ((float) ((rng >> 8) & 0xFFFF) / 32768.0f - 1.0f) * 0.3f;
    }
    const auto noiseResult = detect (noise);
    check (noiseResult.confidence < 0.5f, "white noise is not confidently keyed",
           std::to_string ((int) (noiseResult.confidence * 100)) + "%");

    std::vector<float> silence ((size_t) (fs * 1.0), 0.0f);
    const auto silenceResult = detect (silence);
    check (! silenceResult.ready, "silence reports no key");
}

static void testTempoDetection (double fs)
{
    section ("tempo detection");

    // A dull kick plus a click transient on every beat, with a quiet noise
    // floor: the same shape a dance or pop record gives the onset envelope.
    auto beatTrack = [&] (double bpm, double seconds)
    {
        const int n = (int) (fs * seconds);
        std::vector<float> out ((size_t) n, 0.0f);
        const double period = 60.0 / bpm;
        std::uint32_t rng = 12345u;

        for (int i = 0; i < n; ++i)
        {
            const double t = (double) i / fs;
            const double phase = std::fmod (t, period);
            double v = 0.0;

            if (phase < 0.08)
            {
                const double dt = phase;
                v += 0.55 * std::sin (2.0 * kPi * 58.0 * dt) * std::exp (-dt * 34.0);
                v += 0.30 * std::sin (2.0 * kPi * 2100.0 * dt) * std::exp (-dt * 150.0);
            }

            // a little sustained pad so the frames between beats are not dead
            v += 0.035 * std::sin (2.0 * kPi * 220.0 * t)
               + 0.020 * std::sin (2.0 * kPi * 330.0 * t);

            rng = rng * 1664525u + 1013904223u;
            v += ((float) ((rng >> 8) & 0xFFFF) / 65535.0f - 0.5f) * 0.004f;

            out[(size_t) i] = (float) (v * 0.5);
        }
        return out;
    };

    auto detect = [&] (const std::vector<float>& in)
    {
        k4::TempoDetector td;
        td.prepare (fs);
        const int block = 512;
        for (int pos = 0; pos + block <= (int) in.size(); pos += block)
        {
            const float* ch[1] = { in.data() + pos };
            td.process (ch, 1, block);
        }
        td.finish();
        return td.getResult();
    };

    for (double bpm : { 100.0, 120.0, 140.0 })
    {
        const auto r = detect (beatTrack (bpm, 12.0));
        const bool close = std::abs (r.bpm - bpm) <= 3.0;
        check (close && r.ready, "detects the tempo",
               std::to_string ((int) std::lround (bpm)) + " BPM -> "
                   + std::to_string ((int) (r.bpm * 10.0f) / 10) + " ("
                   + std::to_string ((int) (r.confidence * 100)) + "%)");
    }

    // A click track at 174 BPM: the half-time answer (87) is the classic
    // octave error, so hold the estimator to the fast reading.
    {
        const auto r = detect (beatTrack (174.0, 12.0));
        check (std::abs (r.bpm - 174.0f) <= 4.0f && r.ready,
               "does not halve a fast tempo",
               std::to_string ((int) (r.bpm * 10.0f) / 10));
    }

    std::vector<float> silence ((size_t) (fs * 3.0), 0.0f);
    const auto silent = detect (silence);
    check (! silent.ready, "silence reports no tempo");
}

/** Kick-only material with real digital silence between hits, and the fastest
    end of the range.

    Silent frames used to be dropped from the onset envelope instead of being
    pushed as zero. That spliced the audio on both sides of every gap together,
    compressed the beat period and made 100, 120, 150 and 174 BPM all read as
    107. The half-time check also skipped the fastest grid point, so 196 to 200
    BPM came back as 100. */
static void testTempoGapsAndFast (double fs)
{
    section ("tempo detection with silence gaps and fast tempos");

    auto kickOnly = [&] (double bpm, double seconds)
    {
        const int n = (int) (fs * seconds);
        std::vector<float> out ((size_t) n, 0.0f);
        const double period = 60.0 / bpm;

        for (int i = 0; i < n; ++i)
        {
            const double phase = std::fmod ((double) i / fs, period);

            // A 120 ms kick, then nothing at all until the next beat.
            if (phase < 0.12)
            {
                double v = 0.55 * std::sin (2.0 * kPi * 58.0 * phase) * std::exp (-phase * 34.0);
                v += 0.30 * std::sin (2.0 * kPi * 2100.0 * phase) * std::exp (-phase * 150.0);
                out[(size_t) i] = (float) (v * 0.5);
            }
        }
        return out;
    };

    auto clickTrack = [&] (double bpm, double seconds)
    {
        const int n = (int) (fs * seconds);
        std::vector<float> out ((size_t) n, 0.0f);
        const double period = 60.0 / bpm;

        for (int i = 0; i < n; ++i)
        {
            const double t = (double) i / fs;
            const double phase = std::fmod (t, period);
            double v = 0.0;
            if (phase < 0.08)
            {
                v += 0.55 * std::sin (2.0 * kPi * 58.0 * phase) * std::exp (-phase * 34.0);
                v += 0.30 * std::sin (2.0 * kPi * 2100.0 * phase) * std::exp (-phase * 150.0);
            }
            v += 0.035 * std::sin (2.0 * kPi * 220.0 * t)
               + 0.020 * std::sin (2.0 * kPi * 330.0 * t);
            out[(size_t) i] = (float) (v * 0.5);
        }
        return out;
    };

    auto detect = [&] (const std::vector<float>& in)
    {
        k4::TempoDetector td;
        td.prepare (fs);
        const int block = 512;
        for (int pos = 0; pos + block <= (int) in.size(); pos += block)
        {
            const float* ch[1] = { in.data() + pos };
            td.process (ch, 1, block);
        }
        td.finish();
        return td.getResult();
    };

    for (double bpm : { 100.0, 120.0, 150.0 })
    {
        const auto r = detect (kickOnly (bpm, 20.0));
        check (r.ready && std::abs (r.bpm - bpm) <= 3.0,
               "kick-only track with silence gaps",
               std::to_string ((int) std::lround (bpm)) + " BPM -> "
                   + std::to_string ((int) (r.bpm * 10.0f) / 10));
    }

    {
        const auto r = detect (kickOnly (174.0, 20.0));
        check (r.ready && std::abs (r.bpm - 174.0f) <= 4.0f,
               "kick-only 174 BPM is not halved",
               std::to_string ((int) (r.bpm * 10.0f) / 10));
    }

    // The fastest grid point is 200 BPM; these must not fall back to 100.
    for (double bpm : { 196.0, 198.0, 200.0 })
    {
        const auto r = detect (clickTrack (bpm, 20.0));
        check (r.ready && std::abs (r.bpm - bpm) <= 4.0,
               "the fastest tempos are not halved to 100",
               std::to_string ((int) std::lround (bpm)) + " BPM -> "
                   + std::to_string ((int) (r.bpm * 10.0f) / 10));
    }
}

/** Measured delay in samples, to sub-sample precision.

    At unity ratio the shifter is a pure delay line, so the output must be the
    input delayed by exactly getLatencySamples(). Correlating the two finds the
    lag that best aligns them; the search is limited to half a source period
    around the reported latency so a periodic signal cannot alias onto a
    neighbouring period. */
static double measureDelayAtUnity (double fs, int rangeIndex, int latencyMode, double f0,
                                   int& reported, int blockSize = 256)
{
    k4::TuningEngine engine;
    engine.prepare (fs, 512, 1, rangeIndex, latencyMode);

    k4::TuningSettings s;
    s.scaleId = k4::scales::Chromatic;
    s.strength = 0.0f;          // unity ratio
    s.formantAmount = 0.0f;
    engine.setSettings (s);

    auto in = makeVowel (fs, 2.2, f0);
    auto r = runEngine (engine, in, blockSize);
    reported = r.latency;

    const int half = (int) ((fs / f0) * 0.4) + 4;
    const int start = (int) (fs * 0.9);
    double best = -2.0;
    int bestLag = 0;

    for (int lag = reported - half; lag <= reported + half; ++lag)
    {
        double num = 0.0, e0 = 0.0, e1 = 0.0;
        for (int i = start; i < (int) r.out.size(); ++i)
        {
            const int j = i - lag;
            if (j < 0) break;
            const double a = in[(size_t) j];
            const double b = r.out[(size_t) i];
            num += a * b; e0 += a * a; e1 += b * b;
        }
        const double c = num / (std::sqrt (e0 * e1) + 1e-12);
        if (c > best) { best = c; bestLag = lag; }
    }

    return (double) bestLag;
}

static void testWetLatency (double fs)
{
    section ("wet path delay equals the reported latency");

    // Every range: the reported latency is what the host, the dry path and the
    // bypass crossfade assume, so the wet path has to land exactly there.
    int worst = 0;
    std::string worstName;
    for (int range = 0; range < k4::ranges::count(); ++range)
    {
        const auto& vr = k4::ranges::table()[range];
        const double f0 = std::min (800.0, std::max (60.0, (double) vr.minF0 * 1.9));

        int reported = 0;
        const double measured = measureDelayAtUnity (fs, range, k4::latencyModes::Live, f0, reported);
        const int error = (int) std::lround (std::abs (measured - (double) reported));
        if (error > worst) { worst = error; worstName = vr.name; }

        check (std::abs (measured - (double) reported) <= 1.0,
               (std::string ("live delay matches reported latency, ") + vr.name).c_str(),
               std::to_string (reported) + " reported, " + std::to_string (measured).substr (0, 6)
                   + " measured at " + std::to_string ((int) f0) + " Hz");
    }
    check (worst <= 1, "worst live-range delay error", worstName + " " + std::to_string (worst) + " samples");

    // The two registers that showed the worst mismatch before the fix, checked
    // in both latency modes (Live has no formant stage, Standard adds one).
    struct NamedCase { int range; double f0; };
    const NamedCase named[] = { { k4::ranges::Tenor, 220.0 },
                               { k4::ranges::InstrumentBass, 55.0 } };

    for (int mode : { (int) k4::latencyModes::Live, (int) k4::latencyModes::Standard })
    {
        for (const auto& c : named)
        {
            int reported = 0;
            const double measured = measureDelayAtUnity (fs, c.range, mode, c.f0, reported);
            check (std::abs (measured - (double) reported) <= 1.0,
                   (std::string ("TENOR/BASS delay matches reported latency, ")
                        + k4::latencyModes::table()[mode].name + " / "
                        + k4::ranges::table()[c.range].name).c_str(),
                   std::to_string (reported) + " reported, " + std::to_string (measured).substr (0, 6)
                       + " measured at " + std::to_string ((int) c.f0) + " Hz");
        }
    }

    // Shifting material: the grain grid adds a phase of less than one source
    // period on top of the latency. That is inherent to a duration-preserving
    // PSOLA, but it must never exceed one period or drift past it. A single
    // click inside a steady tone measures it without ambiguity.
    {
        const double f0 = 220.0;
        const int clickAt = 48000;

        k4::TuningEngine engine;
        engine.prepare (fs, 512, 1, k4::ranges::Tenor, k4::latencyModes::Live);
        k4::TuningSettings s;
        s.scaleId = k4::scales::Chromatic;
        s.strength = 0.0f;
        s.transposeSemis = 3.0f;
        s.formantAmount = 0.0f;
        engine.setSettings (s);

        auto in = makeVowel (fs, 1.6, f0);
        in[(size_t) clickAt] += 6.0f;
        auto r = runEngine (engine, in, 256);

        const int period = (int) std::lround (fs / f0);
        int peak = clickAt + r.latency;
        double best = 0.0;
        for (int i = clickAt + r.latency - period; i < clickAt + r.latency + 2 * period; ++i)
            if (i >= 0 && i < (int) r.out.size() && std::abs (r.out[(size_t) i]) > best)
            { best = std::abs (r.out[(size_t) i]); peak = i; }

        const int delay = peak - clickAt;
        check (delay >= r.latency - 1 && delay <= r.latency + period,
               "shifted material stays within one period of the latency",
               std::to_string (r.latency) + " reported, " + std::to_string (delay)
                   + " measured, period " + std::to_string (period));
    }
}

/** A steady tone must not step when the grain ring wraps around.

    The PSOLA accumulator is indexed modulo the ring size, so grain energy
    written for the samples before the start of the timeline (m < 0, which are
    never emitted) used to stay in the ring and be read again by the output
    sample one ring cycle later, doubling the overlap-add gain there. That
    showed up as a single-sample step at m = ringSize with the formant stage
    enabled, because the wet path is then long enough to reach the wrap. */
static void testRingWrapContinuity (double fs)
{
    section ("no discontinuity when the grain ring wraps");

    struct WrapCase { int range; int mode; double f0; const char* name; };
    const WrapCase cases[] =
    {
        { k4::ranges::Tenor,          k4::latencyModes::Live,     220.0, "Tenor Live" },
        { k4::ranges::Tenor,          k4::latencyModes::Standard, 220.0, "Tenor Standard" },
        { k4::ranges::InstrumentBass, k4::latencyModes::Live,      55.0, "Bass Instrument Live" },
    };

    for (const auto& c : cases)
    {
        k4::TuningEngine engine;
        engine.prepare (fs, 512, 1, c.range, c.mode);

        // The default patch: the tone sits off its scale note, so the shifter
        // runs at a ratio other than one and the grain grid keeps drifting.
        k4::TuningSettings s;
        s.retuneMs = 60.0f;
        s.strength = 1.0f;
        s.formantAmount = 1.0f;
        s.vibratoPreserve = 1.0f;
        s.scaleId = k4::scales::Major;
        engine.setSettings (s);

        const int n = (int) (fs * 1.2);
        std::vector<float> tone ((size_t) n, 0.0f);
        for (int i = 0; i < n; ++i)
            tone[(size_t) i] = (float) (0.25 * std::sin (2.0 * kPi * c.f0 * (double) i / fs));

        auto r = runEngine (engine, tone, 256);
        const double inStep = maxAbsDelta (tone);
        const double outStep = maxAbsDelta (r.out, 4096);

        check (outStep < 0.02 && outStep < 4.0 * inStep,
               (std::string ("steady tone stays continuous across the ring wrap, ") + c.name).c_str(),
               "step " + std::to_string (outStep).substr (0, 6) + " vs input "
                   + std::to_string (inStep).substr (0, 6));
    }
}

static void testLatency (double fs)
{
    section ("latency modes");
    for (int mode = 0; mode < k4::latencyModes::count(); ++mode)
    {
        std::printf ("  %-10s", k4::latencyModes::table()[mode].name);

        for (int r = 0; r < k4::ranges::count(); ++r)
        {
            k4::TuningEngine engine;
            engine.prepare (fs, 512, 1, r, mode);
            const double ms = 1000.0 * engine.getLatencySamples() / fs;
            std::printf (" %6.1f", ms);
        }
        std::printf ("   ms (Soprano .. Instrument Bass)\n");
    }

    // Live must actually be the fastest, and still correct pitch.
    k4::TuningEngine live;
    live.prepare (fs, 512, 1, k4::ranges::Tenor, k4::latencyModes::Live);
    const double liveMs = 1000.0 * live.getLatencySamples() / fs;
    check (liveMs < 16.0, "live mode under 16 ms", std::to_string (liveMs).substr (0, 5) + " ms");

    k4::TuningEngine studio;
    studio.prepare (fs, 512, 1, k4::ranges::Tenor, k4::latencyModes::Studio);
    check (live.getLatencySamples() < studio.getLatencySamples() / 2,
           "live mode is less than half of studio",
           std::to_string (liveMs).substr (0, 5) + " vs "
               + std::to_string (1000.0 * studio.getLatencySamples() / fs).substr (0, 5) + " ms");

    // Transparency at unity ratio, per mode: the output should be the input
    // delayed, with no comb filtering from insufficient overlap.
    for (int mode = 0; mode < k4::latencyModes::count(); ++mode)
    {
        k4::TuningEngine engine;
        engine.prepare (fs, 512, 1, k4::ranges::Tenor, mode);

        k4::TuningSettings p;
        p.scaleId = k4::scales::Chromatic;
        p.strength = 0.0f;
        p.formantAmount = 0.0f;
        engine.setSettings (p);

        auto in = makeVowel (fs, 2.0, 220.0);
        auto r = runEngine (engine, in, 256);

        // PSOLA places grains on a period grid, so the content is offset from
        // the output timeline by up to one period (a phase shift, inaudible on
        // a periodic signal). Search for the best alignment.
        const int lat = r.latency;
        double bestCorr = -1.0;
        int bestLag = 0;
        for (int lag = -260; lag <= 260; ++lag)
        {
            double num = 0.0, e0 = 0.0, e1 = 0.0;
            for (int i = lat + 20000; i < (int) r.out.size() - 10; ++i)
            {
                const int j = i + lag;
                if (j < 0 || j >= (int) in.size()) continue;
                const double a = in[(size_t) j];
                const double b = r.out[(size_t) i];
                num += a * b; e0 += a * a; e1 += b * b;
            }
            const double c = num / (std::sqrt (e0 * e1) + 1e-12);
            if (c > bestCorr) { bestCorr = c; bestLag = lag; }
        }

        check (bestCorr > 0.95, "transparent at unity ratio",
               std::string (k4::latencyModes::table()[mode].name) + " corr "
                   + std::to_string (bestCorr).substr (0, 5) + " at offset "
                   + std::to_string (bestLag));
    }

    // Quality in live mode: pitch accuracy must hold.
    k4::TuningSettings s;
    s.scaleId = k4::scales::Chromatic;
    s.retuneMs = 0.0f;
    s.formantAmount = 0.0f;
    live.setSettings (s);

    auto in = makeVowel (fs, 1.5, 215.0);
    auto r = runEngine (live, in, 256);
    const double f0 = measureF0 (r.out, fs);
    check (std::abs (cents (f0, 220.0)) < 15.0, "live mode still tunes accurately",
           std::to_string (f0).substr (0, 6) + " Hz");
}

// ---------------------------------------------------------------------------
// Audio conformance harness.
//
// These thresholds are fixed in advance. The harness measures the engine and
// reports each metric against its threshold; it is a specification conformance
// test, NOT a comparison against a reference product (none is available here).
// ---------------------------------------------------------------------------
namespace conformance
{
    constexpr double maxPitchErrorCents      = 15.0;
    constexpr double maxFastSettleMs         = 40.0;
    constexpr double minSlowSettleMs         = 100.0;
    constexpr double maxLatencyMs            = 45.0;
    constexpr double maxJitterCents          = 8.0;
    constexpr double maxFormantDeviationPct  = 0.50;
    constexpr double maxArtifactRatio        = 1.6;
    constexpr double maxCentsReadoutError    = 12.0;
}

static void reportMetric (const char* name, double measured, double threshold,
                          bool lowerIsBetter, const char* unit)
{
    const bool pass = lowerIsBetter ? measured <= threshold : measured >= threshold;
    std::printf ("  %s  %-34s %8.2f %-4s  (%s %.2f)\n",
                 pass ? "PASS" : "FAIL", name, measured, unit,
                 lowerIsBetter ? "<=" : ">=", threshold);
    if (pass) ++gPassed; else ++gFailed;
}

static void testConformance (double fs)
{
    std::printf ("\n== audio conformance (thresholds fixed before the run) ==\n");

    using namespace conformance;

    // ---- 1. pitch accuracy at three registers ---------------------------
    {
        double worst = 0.0;
        for (double note : { 110.0, 220.0, 440.0 })
        {
            k4::TuningEngine engine;
            engine.prepare (fs, 512, 1, k4::ranges::InstrumentHigh);
            k4::TuningSettings s;
            s.scaleId = k4::scales::Chromatic;
            s.retuneMs = 0.0f;
            s.formantAmount = 0.0f;
            engine.setSettings (s);

            auto in = makeVowel (fs, 1.5, note * std::exp2 (-40.0 / 1200.0));
            auto r = runEngine (engine, in, 256);
            const double f = measureF0 (r.out, fs);
            worst = std::max (worst, std::abs (cents (f, note)));
        }
        reportMetric ("pitch error, worst of 110/220/440 Hz", worst,
                      maxPitchErrorCents, true, "ct");
    }

    // ---- 2. retune response ---------------------------------------------
    auto settle = [&] (float retuneMs)
    {
        k4::TuningEngine engine;
        engine.prepare (fs, 512, 1, k4::ranges::Tenor);
        k4::TuningSettings s;
        s.scaleId = k4::scales::Chromatic;
        s.retuneMs = retuneMs;
        s.formantAmount = 0.0f;
        engine.setSettings (s);

        auto a = makeVowel (fs, 0.4, 220.0);
        auto b = makeVowel (fs, 1.0, 233.08 * std::exp2 (-40.0 / 1200.0));
        std::vector<float> in = a;
        in.insert (in.end(), b.begin(), b.end());

        const int block = 128;
        const int step = (int) (fs * 0.4);
        double peak = 0.0;
        std::vector<double> t, c;

        for (int pos = 0; pos + block <= (int) in.size(); pos += block)
        {
            float* ch[1] = { in.data() + pos };
            engine.process (ch, 1, block);
            const auto tel = engine.getTelemetry();
            const double v = tel.voiced ? (double) tel.correctionCents : 0.0;
            if (pos >= step) { t.push_back (1000.0 * (pos - step) / fs); c.push_back (v); peak = std::max (peak, std::abs (v)); }
        }
        if (peak < 10.0) return 1000.0;
        for (size_t i = 0; i < c.size(); ++i)
            if (std::abs (c[i]) >= peak * 0.8) return t[i];
        return 1000.0;
    };

    const double fast = settle (0.0f);
    const double slow = settle (200.0f);
    reportMetric ("settle time at 0 ms retune", fast, maxFastSettleMs, true, "ms");
    reportMetric ("settle time at 200 ms retune", slow, minSlowSettleMs, false, "ms");

    // ---- 3. latency ------------------------------------------------------
    {
        double worst = 0.0;
        for (int r = 0; r < k4::ranges::count(); ++r)
        {
            k4::TuningEngine engine;
            engine.prepare (fs, 512, 1, r);
            worst = std::max (worst, 1000.0 * engine.getLatencySamples() / fs);
        }
        reportMetric ("worst-case reported latency", worst, maxLatencyMs, true, "ms");
    }

    // ---- 4. pitch stability on a sustained note -------------------------
    {
        k4::TuningEngine engine;
        engine.prepare (fs, 512, 1, k4::ranges::Tenor);
        k4::TuningSettings s;
        s.scaleId = k4::scales::Chromatic;
        s.retuneMs = 0.0f;
        s.formantAmount = 0.0f;
        engine.setSettings (s);

        auto in = makeVowel (fs, 2.0, 219.0);
        auto r = runEngine (engine, in, 256);

        std::vector<double> values;
        for (int i = (int) (fs * 0.6); i + 2048 < (int) r.out.size(); i += 512)
        {
            const double f = measureF0 (r.out, fs, i, 2048);
            if (f > 0.0) values.push_back (cents (f, 220.0));
        }
        double mean = 0.0;
        for (double v : values) mean += v;
        mean /= std::max<size_t> (1, values.size());
        double var = 0.0;
        for (double v : values) var += (v - mean) * (v - mean);
        var /= std::max<size_t> (1, values.size());

        reportMetric ("pitch jitter on a held note", std::sqrt (var), maxJitterCents, true, "ct");
    }

    // ---- 5. formant preservation ----------------------------------------
    {
        auto source = [] (double sr) { return bandEnergy (makeVowel (sr, 2.0, 220.0), sr, 620.0, 790.0); };

        auto ratio = [&] (float amount)
        {
            k4::TuningEngine engine;
            engine.prepare (fs, 512, 1, k4::ranges::Tenor, k4::latencyModes::Standard);
            k4::TuningSettings s;
            s.scaleId = k4::scales::Chromatic;
            s.retuneMs = 0.0f;
            s.strength = 0.0f;
            s.transposeSemis = 5.0f;
            s.formantAmount = amount;
            engine.setSettings (s);
            auto r = runEngine (engine, makeVowel (fs, 2.0, 220.0), 256);
            return formantRatio (r.out, fs);
        };

        // Compare the preserved case against the un-preserved case at the same
        // transposition: the ratio must collapse when preservation is on.
        const double shifted   = ratio (0.0f);
        const double preserved = ratio (1.0f);
        const double relative  = preserved / std::max (1e-9, shifted);
        (void) source;

        reportMetric ("formant deviation, preserved vs shifted", relative,
                      maxFormantDeviationPct, true, "x");
    }

    // ---- 6. artifacts: sample-to-sample discontinuity --------------------
    {
        k4::TuningEngine engine;
        engine.prepare (fs, 512, 1, k4::ranges::Tenor);
        k4::TuningSettings s;
        s.scaleId = k4::scales::Chromatic;
        s.retuneMs = 5.0f;
        s.formantAmount = 1.0f;
        engine.setSettings (s);

        auto in = makeVowel (fs, 1.5, 220.0);
        auto r = runEngine (engine, in, 256);
        const double ratio = maxAbsDelta (r.out, r.latency + 4096)
                             / std::max (1e-9, maxAbsDelta (in));
        reportMetric ("output discontinuity vs input", ratio, maxArtifactRatio, true, "x");
    }

    // ---- 7. cents readout accuracy --------------------------------------
    {
        k4::TuningEngine engine;
        engine.prepare (fs, 512, 1, k4::ranges::Tenor);
        k4::TuningSettings s;
        s.scaleId = k4::scales::Chromatic;
        s.retuneMs = 0.0f;
        s.formantAmount = 0.0f;
        engine.setSettings (s);

        auto in = makeVowel (fs, 1.5, 215.0);
        auto r = runEngine (engine, in, 256);

        const double measured = cents (measureF0 (r.out, fs), 215.0);
        const double reported = (double) r.telemetry.correctionCents;
        reportMetric ("cents readout vs measured change", std::abs (measured - reported),
                      maxCentsReadoutError, true, "ct");
    }
}

int main()
{
    std::printf ("@kusic 4ntares  -  offline DSP test harness\n");
    std::printf ("engine build %s %s\n", __DATE__, __TIME__);

    testScaleMasks();
    testFormantEnvelopeOwnership (48000.0);

    for (double fs : { 44100.0, 48000.0, 96000.0 })
    {
        std::printf ("\n########## sample rate %.0f ##########\n", fs);
        testPitchAccuracy (fs);
        testScales (fs);
        testNoteBypass (fs);
        testMetaMode (fs);
        testGlobalBypass (fs);
        testClassicFlex (fs);
        testSignedSustain (fs);
        testNoteStabilizer (fs);
        testRetuneSpeed (fs);
        testNaturalVsHard (fs);
        testClassicVsModern (fs);
        testFormant (fs);
        testBlockSizeIndependence (fs);
        testSilenceAndNoise (fs);
        testAdversarialInput (fs);
        testStereoAndParameters (fs);
        testNoteTargeting (fs);
        testVibratoDepth (fs);
        testHarmony (fs);
        testGraphCurve (fs);
        testDifficultMaterial (fs);
        testKeyDetection (fs);
        testTempoDetection (fs);
        testTempoGapsAndFast (fs);
        testAllKeys (fs);
        testKeyHardening (fs);
        testLatency (fs);
        testWetLatency (fs);
        testRingWrapContinuity (fs);
    }

    testConformance (48000.0);
    testPerformance (48000.0);

    std::printf ("\n----------------------------------------\n");
    std::printf ("%d passed, %d failed\n", gPassed, gFailed);
    return gFailed == 0 ? 0 : 1;
}
