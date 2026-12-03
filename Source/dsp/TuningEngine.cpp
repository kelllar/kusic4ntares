#include "dsp/TuningEngine.h"

#include <cmath>
#include <algorithm>
#include <cstring>

namespace k4
{

namespace ranges
{
    static const VocalRange rangeTable[] =
    {
        { "Bass",              65.0f,  350.0f },
        { "Low Male",          75.0f,  400.0f },
        { "Baritone",          90.0f,  450.0f },
        { "Tenor",            115.0f,  600.0f },
        { "Contralto",        150.0f,  800.0f },
        { "Alto",             165.0f,  850.0f },
        { "Low Alto",         155.0f,  780.0f },
        { "Mezzo-Soprano",    200.0f, 1000.0f },
        { "Soprano",          240.0f, 1300.0f },
        { "High/Mid",          90.0f, 2000.0f },
        { "Bass Instrument",   40.0f,  420.0f },
        { "Custom",            70.0f,  900.0f },
        { "Alto/Tenor",       100.0f,  800.0f },
        { "Baritone/Bass",     60.0f,  480.0f },
    };

    const VocalRange* table() { return rangeTable; }
    int count() { return (int) (sizeof (rangeTable) / sizeof (rangeTable[0])); }
}

namespace latencyModes
{
    // budgetSeconds is a target; the real latency is raised when the selected
    // vocal range needs a longer grain window than the budget allows.
    static const Mode modeTable[] =
    {
        { "Live",     0.008f, false, 1.15f },
        { "Low",      0.014f, false, 1.30f },
        { "Standard", 0.022f, true,  1.75f },
        { "Studio",   0.032f, true,  2.20f },
    };

    const Mode* table() { return modeTable; }
    int count() { return (int) (sizeof (modeTable) / sizeof (modeTable[0])); }
}

namespace
{
    constexpr double kPi = 3.14159265358979323846;

    inline double clampd (double v, double lo, double hi)
    {
        return v < lo ? lo : (v > hi ? hi : v);
    }
}

void TuningEngine::prepare (double sampleRate, int maxBlockSize, int numChannels, int rangeIndex,
                            int latencyModeIndex, float customMinF0, float customMaxF0)
{
    fs = sampleRate;
    numCh = std::max (1, std::min (2, numChannels));
    range = std::max (0, std::min (ranges::count() - 1, rangeIndex));
    latencyMode = std::max (0, std::min (latencyModes::count() - 1, latencyModeIndex));

    VocalRange vr = ranges::table()[range];

    // The custom range takes its bounds from the parameters; clamp them so a
    // bad pair cannot produce an inverted or absurd detector window.
    if (range == ranges::Custom)
    {
        vr.minF0 = std::max (30.0f, std::min (customMinF0 > 0.0f ? customMinF0 : 70.0f, 800.0f));
        vr.maxF0 = std::max (vr.minF0 * 1.5f, std::min (customMaxF0 > 0.0f ? customMaxF0 : 900.0f, 4000.0f));
    }

    const auto& mode = latencyModes::table()[latencyMode];

    // A frame long enough for at least two periods of the lowest note.
    int analysis = (int) std::ceil (2.0 * fs / vr.minF0);
    analysis = std::max (512, std::min (4096, analysis));

    detector.prepare (fs, vr.minF0, vr.maxF0, analysis);
    hop = std::max (24, detector.getFrameSize() / 16);

    // The grain window must cover `windowPeriods` periods of the lowest note in
    // the range; the budget is a target that a low range can override.
    const int windowSamples =
        (int) std::ceil ((double) mode.windowPeriods * fs / (double) vr.minF0);
    const int minimumLatency = windowSamples + hop + 16;
    const int budgetSamples = (int) std::ceil ((double) mode.budgetSeconds * fs);
    const int psolaLatency = std::max (minimumLatency, budgetSamples);

    shifter.prepare (fs, maxBlockSize, numCh, hop, psolaLatency);
    formant.prepare (fs, numCh, maxBlockSize);

    for (int v = 0; v < maxHarmonyVoices; ++v)
        harmony[v].prepare (fs, maxBlockSize, numCh, hop, psolaLatency);

    for (int c = 0; c < 2; ++c)
    {
        // A write can reach a full hop, which may be larger than the host
        // block, so the scratch buffers must cover both.
        const size_t scratch = (size_t) std::max (1, std::max (maxBlockSize, hop));
        harmonyDry[c].assign (scratch, 0.0f);
        harmonyWork[c].assign (scratch, 0.0f);
    }
    formant.setEnabled (mode.formantStage);

    latency = shifter.getLatencySamples() + formant.getLatencySamples();

    detectRing.assign (8192, 0.0f);
    detectMask = 8191;
    frameBuffer.assign ((size_t) detector.getFrameSize(), 0.0f);
    mono.assign ((size_t) std::max (1, std::max (maxBlockSize, hop)), 0.0f);

    reset();
}

void TuningEngine::reset()
{
    detector.reset();
    shifter.reset();
    formant.reset();
    for (int v = 0; v < maxHarmonyVoices; ++v)
        harmony[v].reset();

    std::fill (detectRing.begin(), detectRing.end(), 0.0f);
    std::fill (frameBuffer.begin(), frameBuffer.end(), 0.0f);

    detectWrite = 0;
    detectAnalysed = 0;
    smoothedDeltaCents = 0.0;
    centsLp = 0.0;
    prevMidi = -100.0;
    medianCount = 0;
    sustainTime = 0.0;
    lastTarget = -100.0;
    currentRatio = 1.0;
    currentPeriod = fs / 200.0;
    vibFxPhase = 0.0;
    vibFxNoteTime = 0.0;
    vibFxRateMod = 1.0;
    vibFxDepthMod = 1.0;
    ampMod = 1.0;
    ampModTarget = 1.0;
    havePitch = false;
    samplesProcessed = 0;
    curveActive = false;
    harmonyWasOn = false;

    telemetryBuf[0] = EngineTelemetry();
    telemetryBuf[1] = EngineTelemetry();
    telemetryIndex.store (0, std::memory_order_relaxed);

    shifter.setRatio (1.0f);
    shifter.setSourcePeriod ((float) currentPeriod);
    formant.setAmount (0.0f);
    formant.setRatio (1.0f);
}

void TuningEngine::noteOn (int midiNote, float /*velocity*/) noexcept
{
    if (heldNoteCount.load (std::memory_order_relaxed) < 16)
        midiStack[heldNoteCount.load (std::memory_order_relaxed)] = midiNote;
    heldNoteCount.store (std::min (16, heldNoteCount.load (std::memory_order_relaxed) + 1),
                         std::memory_order_relaxed);
    heldNote.store (midiNote, std::memory_order_relaxed);
}

void TuningEngine::noteOff (int midiNote) noexcept
{
    int count = heldNoteCount.load (std::memory_order_relaxed);
    for (int i = 0; i < count; ++i)
    {
        if (midiStack[i] == midiNote)
        {
            for (int j = i; j < count - 1; ++j)
                midiStack[j] = midiStack[j + 1];
            --count;
            heldNoteCount.store (count, std::memory_order_relaxed);
            heldNote.store (count > 0 ? midiStack[count - 1] : -1, std::memory_order_relaxed);
            return;
        }
    }
}

void TuningEngine::allNotesOff() noexcept
{
    heldNoteCount.store (0, std::memory_order_relaxed);
    heldNote.store (-1, std::memory_order_relaxed);
}

void TuningEngine::updateControl (float f0, float confidence, bool voiced, float dt)
{
    const auto& s = settings;

    if (!voiced || !std::isfinite (f0) || f0 <= 0.0f)
    {
        // Glide back to unity so unvoiced consonants are not shifted.
        const double a = 1.0 - std::exp (-(double) dt / 0.020);
        smoothedDeltaCents += (0.0 - smoothedDeltaCents) * a;
        ampMod += (ampModTarget - ampMod) * 0.25;
        currentRatio = std::exp2 (smoothedDeltaCents / 1200.0);
        havePitch = false;
        // The sample position is the global timeline the drawn curve and the UI
        // are stamped against; an unvoiced frame must not rewind it.
        curveActive = false;

        shifter.setRatio ((float) currentRatio);
        shifter.setSourcePeriod ((float) currentPeriod);
        formant.setAmount (0.0f);
        formant.setRatio ((float) currentRatio);

        // Publish an unvoiced frame too: otherwise silence leaves the last
        // voiced reading (and its Hz) on screen indefinitely.
        EngineTelemetry u;
        u.detectedHz = 0.0f;
        u.targetHz = 0.0f;
        u.outputHz = 0.0f;
        u.confidence = confidence;
        u.correctionCents = (float) smoothedDeltaCents;
        u.targetNote = -1;
        u.voiced = false;
        u.midiActive = false;
        u.curveActive = false;
        u.curveCents = 0.0f;
        u.inputLevel = 0.0f;
        u.outputLevel = 0.0f;

        const int writeIdx = 1 - telemetryIndex.load (std::memory_order_relaxed);
        telemetryBuf[writeIdx] = u;
        telemetryIndex.store (writeIdx, std::memory_order_release);
        return;
    }

    double midi = notes::hzToMidi (f0, (double) s.referenceHz);

    // ---- median of three -------------------------------------------------
    medianHistory[2] = medianHistory[1];
    medianHistory[1] = medianHistory[0];
    medianHistory[0] = midi;
    if (medianCount < 3)
        ++medianCount;
    if (medianCount == 3)
    {
        const double a = medianHistory[0], b = medianHistory[1], c = medianHistory[2];
        midi = std::max (std::min (a, b), std::min (std::max (a, b), c));
    }

    // ---- octave guard ----------------------------------------------------
    if (prevMidi > -50.0 && std::abs (midi - prevMidi) > 6.0)
    {
        for (int k = -2; k <= 2; ++k)
        {
            if (k == 0)
                continue;
            const double candidate = midi + 12.0 * (double) k;
            if (std::abs (candidate - prevMidi) < 2.0)
            {
                midi = candidate;
                break;
            }
        }
    }
    prevMidi = midi;

    const double cents = midi * 100.0;

    // ---- vibrato extraction ---------------------------------------------
    const double lpAlpha = 1.0 - std::exp (-(double) dt / 0.045);
    centsLp += (cents - centsLp) * lpAlpha;

    double vib = cents - centsLp;
    const double deadZoneCents = (1.0 - clampd (s.vibratoThreshold, 0.0, 1.0)) * 60.0;
    if (std::abs (vib) < deadZoneCents)
        vib = 0.0;

    // ---- target note -----------------------------------------------------
    std::uint16_t mask = scales::table()[s.scaleId].mask;
    if (s.scaleId == scales::Custom)
        mask = s.customMask;

    double targetMidi;

    const int forced = s.forcedNote;
    const int midiNote = heldNote.load (std::memory_order_relaxed);

    if (forced >= 0)
    {
        // Pin the output to a chosen note, in the octave nearest the input so a
        // forced note never becomes a wild octave jump.
        double cand = (double) forced;
        while (cand - midi > 6.0)  cand -= 12.0;
        while (midi - cand > 6.0)  cand += 12.0;
        targetMidi = cand;
    }
    else if (s.midiMode && midiNote >= 0)
    {
        double cand = (double) midiNote;
        while (cand - midi > 6.0)
            cand -= 12.0;
        while (midi - cand > 6.0)
            cand += 12.0;
        targetMidi = cand;
    }
    else
    {
        targetMidi = notes::nearestAllowedNote (midi, s.enabledMask, 24, s.key, mask);
    }

    // ---- Note Stabilizer ------------------------------------------------
    // Ignore a target that has not lasted the selected threshold; keep the
    // previous one so short passing notes do not cause flutter.
    if (s.noteStabilizerMs > 0.0f && ! s.lowLatency)
    {
        if (std::abs (targetMidi - stabCandidate) > 0.01)
        {
            stabCandidate = targetMidi;
            stabTime = 0.0;
        }
        else
        {
            stabTime += dt;
        }

        if (stabHeld > -50.0 && stabTime * 1000.0 < (double) s.noteStabilizerMs)
            targetMidi = stabHeld;
        else
            stabHeld = targetMidi;
    }
    else
    {
        stabHeld = -100.0;
        stabCandidate = targetMidi;
        stabTime = 0.0;
    }

    double targetCents = targetMidi * 100.0;

    // Per-note bypass: this note is left exactly as sung.
    bool noteBypassed = false;
    {
        const int tgtPc = ((int) std::lround (targetMidi) % 12 + 12) % 12;
        noteBypassed = (s.bypassMask & (std::uint16_t) (1u << tgtPc)) != 0;
    }

    // A drawn curve overrides the scale target at this point in the timeline.
    float curveCents = 0.0f;
    curveActive = curve.lookup (samplesProcessed.load (std::memory_order_relaxed), curveCents);
    if (curveActive)
    {
        targetCents = (double) curveCents;
        targetMidi = targetCents / 100.0;
    }

    // ---- flex tune -------------------------------------------------------
    // Meta mode overrides every expressive path: no vibrato preservation, no
    // flex dead zone, no humanize. The note is locked to the target.
    const bool hardLock = s.extreme > 0.0f;
    const double base = cents - (hardLock ? 0.0 : (double) s.vibratoPreserve * vib);
    // Flex Tune is a Modern-mode feature: Classic snaps to the target.
    const double dead = (hardLock || ! s.modernMode)
                            ? 0.0 : clampd (s.flexTune, 0.0, 1.0) * 50.0;
    double correctedBase = base;
    const double offset = base - targetCents;
    if (std::abs (offset) > dead)
        correctedBase = targetCents + (offset > 0.0 ? dead : -dead);

    correctedBase = base + clampd (s.strength, 0.0, 1.0) * (correctedBase - base);

    if (noteBypassed)
    {
        correctedBase = base;
        targetMidi = midi;
    }
    else if (hardLock)
    {
        // absolute lock: the output pitch is the target, with no residual
        correctedBase = targetCents;
    }

    // ---- sustain tracking ------------------------------------------------
    if (std::abs (targetMidi - lastTarget) > 0.01)
    {
        lastTarget = targetMidi;
        sustainTime = 0.0;
        vibFxNoteTime = 0.0;
    }
    else
    {
        sustainTime += dt;
    }
    const double sustain = clampd (sustainTime / 0.25, 0.0, 1.0);

    // ---- creative vibrato ------------------------------------------------
    double fx = 0.0;
    double timbreMod = 0.0;
    if (s.vibratoFxOn && (s.vibratoFxDepth > 0.0f
                          || s.vibratoFxAmpDepth > 0.0f
                          || s.vibratoFxTimbreDepth > 0.0f))
    {
        vibFxNoteTime += dt;
        const double t = vibFxNoteTime - (double) s.vibratoFxDelayMs * 0.001;
        double env = 0.0;
        if (t > 0.0)
        {
            const double atk = (double) s.vibratoFxAttackMs * 0.001;
            env = (atk > 0.001) ? std::min (1.0, t / atk) : 1.0;
        }

        // Variation: two very slow random walks modulate rate and depth so a
        // held note never sounds like a fixed LFO.
        const double variation = clampd (s.vibratoFxVariation, 0.0, 1.0);
        if (variation > 0.0)
        {
            vibFxRandA = vibFxRandA * 1664525u + 1013904223u;
            vibFxRandB = vibFxRandB * 1664525u + 1013904223u;
            const double ra = (double) ((vibFxRandA >> 9) & 0x7FFF) / 16383.5 - 1.0;
            const double rb = (double) ((vibFxRandB >> 9) & 0x7FFF) / 16383.5 - 1.0;
            const double glide = 1.0 - std::exp (-(double) dt / 1.2);   // ~1.2 s
            vibFxRateMod  += ((1.0 + 0.30 * variation * ra) - vibFxRateMod)  * glide;
            vibFxDepthMod += ((1.0 + 0.40 * variation * rb) - vibFxDepthMod) * glide;
        }
        else
        {
            vibFxRateMod = vibFxDepthMod = 1.0;
        }

        vibFxPhase += 2.0 * kPi * (double) s.vibratoFxRate * vibFxRateMod * (double) dt;
        if (vibFxPhase > 2.0 * kPi)
            vibFxPhase -= 2.0 * kPi;

        double shape = 0.0;
        switch (s.vibratoFxShape)
        {
            case 1: shape = std::sin (vibFxPhase) >= 0.0 ? 1.0 : -1.0; break;
            case 2: shape = 2.0 * (vibFxPhase / (2.0 * kPi)) - 1.0; break;
            case 3: shape = 2.0 / kPi * std::asin (std::sin (vibFxPhase)); break;
            default: shape = std::sin (vibFxPhase); break;
        }
        const double lfo = vibFxDepthMod * env * shape;
        fx = (double) s.vibratoFxDepth * lfo;

        // amplitude tremolo and timbre wobble ride the same LFO
        ampModTarget = 1.0 - 0.85 * (double) s.vibratoFxAmpDepth * (0.5 - 0.5 * lfo);
        timbreMod = 2.0 * (double) s.vibratoFxTimbreDepth * lfo;   // +/- 2 semitones
    }
    else
    {
        ampModTarget = 1.0;
        timbreMod = 0.0;
    }

    // ---- final pitch -----------------------------------------------------
    const double vibOut = hardLock ? 0.0
                                   : (double) s.vibratoPreserve
                                         * (1.0 + (double) s.vibratoAmount) * vib;
    const double outCents = correctedBase + vibOut + fx + (double) s.transposeSemis * 100.0;
    const double delta = outCents - cents;

    // ---- retune smoothing ------------------------------------------------
    double tau = (double) s.retuneMs * 0.001;
    if (s.humanize > 0.0f && ! hardLock)
        tau *= (1.0 + 3.0 * (double) s.humanize * sustain);

    // Signed MetaTune Sustain: positive shortens the time constant on held
    // notes, negative lengthens it. ln(16) gives x0.0625 / x16 at full age,
    // close to the reference's dramatic held-note examples.
    if (s.signedSustain != 0.0f && ! hardLock)
        tau *= std::exp (-2.77258872224 * (double) s.signedSustain * sustain);

    // Classic mode reacts faster, which is what gives it the harder, more
    // pronounced note transitions at fast retune speeds.
    if (! s.modernMode)
        tau /= 1.6;

    const double alpha = (tau < 0.0005) ? 1.0 : 1.0 - std::exp (-(double) dt / tau);
    smoothedDeltaCents += (delta - smoothedDeltaCents) * alpha;

    ampMod += (ampModTarget - ampMod) * 0.25;
    currentRatio = std::exp2 (smoothedDeltaCents / 1200.0);
    currentPeriod = fs / (double) std::max (30.0f, f0);
    havePitch = true;

    // Global bypass must win here: this runs after the pass-through setup in
    // process(), so it is the last word on the shift ratio.
    const bool bp = bypassed.load (std::memory_order_relaxed);

    shifter.setRatio (bp ? 1.0f : (float) currentRatio);
    shifter.setSourcePeriod ((float) currentPeriod);

    // Harmony voices follow the corrected pitch, offset by their interval.
    const int voices = s.harmonyOn ? (s.harmonyVoices >= 2 ? 2 : 1) : 0;

    // Re-enabling harmony must not replay grains left in the PSOLA rings from
    // the last time it was on.
    if (voices > 0 && ! harmonyWasOn)
        for (int v = 0; v < maxHarmonyVoices; ++v)
            harmony[v].reset();

    harmonyWasOn = voices > 0;

    for (int v = 0; v < voices; ++v)
    {
        const float interval = v == 0 ? s.harmonyInterval1 : s.harmonyInterval2;
        harmony[v].setSourcePeriod ((float) currentPeriod);
        harmony[v].setRatio (bp ? 1.0f
                                : (float) (currentRatio * std::exp2 ((double) interval / 12.0)));
    }

    // The formant designer is a modern-mode feature; classic mode lets the
    // timbre travel with the pitch.
    // Level 2 and above hold the spectral envelope instead of letting it ride
    // the pitch: amount 1.0 is full correction (amount 0 would be bypass).
    // Level 3 additionally pins the envelope to the source position, ignoring
    // the user Formant offset, so a hard-locked note cannot be coloured.
    const bool freezeFormant = s.extreme >= 2.0f;
    const bool pinFormant = s.extreme >= 3.0f;

    formant.setRatio (bp ? 1.0f : static_cast<float> (currentRatio));
    formant.setFormantShiftSemitones (pinFormant
                                          ? 0.0f
                                          : (float) (s.formantSemis + timbreMod));
    formant.setAmount (bp ? 0.0f
                          : (freezeFormant ? 1.0f
                                           : (s.modernMode ? clampd (s.formantAmount, 0.0, 1.0)
                                                           : 0.0)));
    formant.setEnvelope (detector.getEnvelope().data(), detector.getEnvelopeBins());

    // ---- telemetry -------------------------------------------------------
    EngineTelemetry t;
    t.detectedHz = f0;
    t.targetHz = (float) notes::midiToHz (targetMidi, (double) s.referenceHz);
    t.outputHz = (float) (f0 * currentRatio);
    t.confidence = confidence;
    t.correctionCents = (float) smoothedDeltaCents;
    t.targetNote = (int) std::lround (targetMidi);
    t.voiced = true;
    t.midiActive = (s.midiMode && midiNote >= 0);
    t.curveActive = curveActive;
    t.curveCents = (float) targetCents;
    t.inputLevel = 0.0f;
    t.outputLevel = 0.0f;

    const int writeIndex = 1 - telemetryIndex.load (std::memory_order_relaxed);
    telemetryBuf[writeIndex] = t;
    telemetryIndex.store (writeIndex, std::memory_order_release);
}

void TuningEngine::process (float* const* channels, int numChannels, int numSamples)
{
    const int ch = std::max (1, std::min (numCh, numChannels));
    const bool isBypassed = bypassed.load (std::memory_order_relaxed);

    if (isBypassed)
    {
        // Unity ratio and no formant correction is an exact pass-through with
        // the algorithm's latency, so bypass never clicks.
        shifter.setRatio (1.0f);
        formant.setAmount (0.0f);
        formant.setRatio (1.0f);
    }

    // A misbehaving plug-in earlier in the chain can hand us NaN or Inf. Left
    // alone it would poison the detector state permanently, so it is scrubbed
    // before anything touches it.
    for (int c = 0; c < ch; ++c)
    {
        float* p = channels[c];
        if (p == nullptr)
            continue;
        for (int i = 0; i < numSamples; ++i)
            if (! std::isfinite (p[i]))
                p[i] = 0.0f;
    }

    shifter.setWindowScale (settings.modernMode ? 1.0f : 0.62f);
    for (int v = 0; v < maxHarmonyVoices; ++v)
        harmony[v].setWindowScale (settings.modernMode ? 1.0f : 0.62f);

    int pos = 0;
    while (pos < numSamples)
    {
        const int untilAnalysis = hop - (int) ((detectWrite - detectAnalysed) % hop);
        const int chunk = std::min (untilAnalysis, numSamples - pos);

        // mono sum for detection
        for (int i = 0; i < chunk; ++i)
        {
            float v = 0.0f;
            for (int c = 0; c < ch; ++c)
                if (channels[c] != nullptr)
                    v += channels[c][pos + i];
            mono[(size_t) i] = v / (float) ch;
        }

        for (int i = 0; i < chunk; ++i)
            detectRing[(size_t) ((detectWrite + i) & detectMask)] = mono[(size_t) i];
        detectWrite += chunk;

        const bool analysisDue = ((detectWrite - detectAnalysed) >= hop);

        if (analysisDue)
        {
            // Elapsed time is every sample since the previous analysis, not
            // just this chunk: a block can be split before the hop boundary,
            // and using only the last chunk makes retune settle late.
            const int64_t elapsed = detectWrite - detectAnalysed;
            detectAnalysed = detectWrite;

            const int frameSize = detector.getFrameSize();
            if (detectWrite >= frameSize)
            {
                for (int i = 0; i < frameSize; ++i)
                    frameBuffer[(size_t) i] =
                        detectRing[(size_t) ((detectWrite - frameSize + i) & detectMask)];

                const float threshold = (float) (0.08 + 0.35 * clampd (settings.pitchTracking, 0.0, 1.0));
                detector.setThreshold (threshold);

                const PitchEstimate est = detector.analyse (frameBuffer.data(), frameSize);
                updateControl (est.f0Hz, est.confidence, est.voiced,
                               (float) elapsed / (float) fs);
            }
        }

        float* chans[2] = { nullptr, nullptr };
        for (int c = 0; c < ch; ++c)
            chans[c] = channels[c] != nullptr ? channels[c] + pos : nullptr;

        const int harmonyVoices = settings.harmonyOn
            ? (settings.harmonyVoices >= 2 ? 2 : 1) : 0;

        if (harmonyVoices > 0)
            for (int c = 0; c < ch; ++c)
                if (chans[c] != nullptr)
                    std::memcpy (harmonyDry[c].data(), chans[c], sizeof (float) * (size_t) chunk);

        shifter.process ((const float* const*) chans, chans, chunk);
        formant.process (chans, ch, chunk);

        for (int v = 0; v < harmonyVoices; ++v)
        {
            const float* inPtrs[2] = { nullptr, nullptr };
            float* outPtrs[2] = { nullptr, nullptr };

            for (int c = 0; c < ch; ++c)
            {
                std::memcpy (harmonyWork[c].data(), harmonyDry[c].data(),
                             sizeof (float) * (size_t) chunk);
                inPtrs[c] = harmonyWork[c].data();
                outPtrs[c] = harmonyWork[c].data();
            }

            harmony[v].process (inPtrs, outPtrs, chunk);

            const float lvl = std::max (0.0f, std::min (1.0f, settings.harmonyLevel));
            for (int c = 0; c < ch; ++c)
                if (chans[c] != nullptr)
                    for (int i = 0; i < chunk; ++i)
                        chans[c][i] += lvl * harmonyWork[c][(size_t) i];
        }

        if (std::abs (ampMod - 1.0) > 1.0e-4)
        {
            const float g = (float) ampMod;
            for (int c = 0; c < ch; ++c)
                if (chans[c] != nullptr)
                    for (int i = 0; i < chunk; ++i)
                        chans[c][i] *= g;
        }

        pos += chunk;
        samplesProcessed.fetch_add (chunk, std::memory_order_relaxed);
    }
}

EngineTelemetry TuningEngine::getTelemetry() const noexcept
{
    const int index = telemetryIndex.load (std::memory_order_acquire);
    return telemetryBuf[index];
}

} // namespace k4
