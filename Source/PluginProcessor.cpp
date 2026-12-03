#include "PluginProcessor.h"
#include "PluginEditor.h"

#include <algorithm>

using namespace juce;

//==============================================================================
namespace
{
    const char* const kKeyNames[] = { "C", "C#", "D", "D#", "E", "F",
                                      "F#", "G", "G#", "A", "A#", "B" };

    struct FactoryPreset
    {
        const char* name;
        const char* category;
        std::vector<std::pair<const char*, float>> values;
    };

    const std::vector<FactoryPreset>& factoryPresets()
    {
        static const std::vector<FactoryPreset> list =
        {
            { "Natural Vocal", "Vocal", {
                { pid::retune, 23 }, { pid::humanize, 18 }, { pid::flex, 28 },
                { pid::strength, 100 }, { pid::vibratoPreserve, 1 },
                { pid::vibratoAmount, 10 }, { pid::formantAmount, 100 },
                { pid::scale, 1 }, { pid::key, 0 }, { pid::mix, 100 } } },

            { "Modern Melodic Rap", "Vocal", {
                { pid::retune, 6 }, { pid::humanize, 0 }, { pid::flex, 12 },
                { pid::strength, 100 }, { pid::vibratoPreserve, 0 },
                { pid::formantAmount, 100 }, { pid::scale, 2 }, { pid::key, 9 },
                { pid::mix, 100 } } },

            { "Hard Tune", "Effect", {
                { pid::retune, 0 }, { pid::humanize, 0 }, { pid::flex, 0 },
                { pid::strength, 100 }, { pid::vibratoPreserve, 0 },
                { pid::formantAmount, 100 }, { pid::scale, 2 }, { pid::key, 9 },
                { pid::mix, 100 } } },

            { "Robotic", "Effect", {
                { pid::retune, 0 }, { pid::humanize, 0 }, { pid::flex, 0 },
                { pid::strength, 100 }, { pid::vibratoPreserve, 0 },
                { pid::vibratoAmount, 0 }, { pid::formantAmount, 0 },
                { pid::scale, 0 }, { pid::mix, 100 } } },

            { "Trap Hard", "Effect", {
                { pid::retune, 0 }, { pid::strength, 100 }, { pid::flex, 0 },
                { pid::vibratoPreserve, 0 }, { pid::scale, 3 }, { pid::key, 1 },
                { pid::formantAmount, 100 }, { pid::mix, 100 } } },

            { "Subtle Studio", "Vocal", {
                { pid::retune, 60 }, { pid::humanize, 40 }, { pid::flex, 45 },
                { pid::strength, 80 }, { pid::vibratoPreserve, 1 },
                { pid::vibratoAmount, 15 }, { pid::formantAmount, 100 },
                { pid::scale, 1 }, { pid::mix, 100 } } },

            { "Vibrato Keeper", "Vocal", {
                { pid::retune, 11 }, { pid::vibratoPreserve, 1 },
                { pid::vibratoAmount, 35 }, { pid::vibratoThreshold, 70 },
                { pid::flex, 20 }, { pid::formantAmount, 100 }, { pid::mix, 100 } } },

            { "Chipmunk", "Character", {
                { pid::transpose, 12 }, { pid::formantAmount, 0 },
                { pid::retune, 0 }, { pid::mix, 100 } } },

            { "Deep Formant", "Character", {
                { pid::transpose, -5 }, { pid::formant, -7 },
                { pid::formantAmount, 100 }, { pid::retune, 5 }, { pid::mix, 100 } } },

            { "Low Male", "Vocal", {
                { pid::retune, 9 }, { pid::range, 1 }, { pid::formantAmount, 100 },
                { pid::vibratoPreserve, 1 }, { pid::scale, 2 }, { pid::mix, 100 } } },

            { "High Vocal", "Vocal", {
                { pid::retune, 5 }, { pid::range, 8 }, { pid::formantAmount, 100 },
                { pid::vibratoPreserve, 1 }, { pid::scale, 1 }, { pid::mix, 100 } } },

            { "Live Monitor", "Live", {
                { pid::retune, 4 }, { pid::range, 8 }, { pid::flex, 0 },
                { pid::strength, 100 }, { pid::formantAmount, 60 }, { pid::mix, 100 } } },

            { "Doubled Stack", "Vocal", {
                { pid::retune, 15 }, { pid::humanize, 25 }, { pid::flex, 30 },
                { pid::strength, 90 }, { pid::transpose, 0 },
                { pid::vibratoPreserve, 1 }, { pid::mix, 100 } } },

            { "Choir Wide", "Vocal", {
                { pid::retune, 40 }, { pid::humanize, 60 }, { pid::flex, 55 },
                { pid::strength, 70 }, { pid::vibratoPreserve, 1 },
                { pid::vibratoAmount, 40 }, { pid::mix, 100 } } },
        };
        return list;
    }
}

//==============================================================================
Kusic4ntaresAudioProcessor::Kusic4ntaresAudioProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", AudioChannelSet::stereo(), true)
                          .withOutput ("Output", AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMETERS", [this]
      {
          AudioProcessorValueTreeState::ParameterLayout layout;

          auto addFloat = [&layout] (const char* id, const String& name,
                                     NormalisableRange<float> range, float def,
                                     const String& suffix = {})
          {
              layout.add (std::make_unique<AudioParameterFloat> (
                  ParameterID { id, 1 }, name, range, def,
                  AudioParameterFloatAttributes().withLabel (suffix)));
          };

          auto addChoice = [&layout] (const char* id, const String& name,
                                      const StringArray& items, int def)
          {
              layout.add (std::make_unique<AudioParameterChoice> (
                  ParameterID { id, 1 }, name, items, def));
          };

          auto addBool = [&layout] (const char* id, const String& name, bool def)
          {
              layout.add (std::make_unique<AudioParameterBool> (
                  ParameterID { id, 1 }, name, def));
          };

          addFloat (pid::retune, "Retune Speed", { -3.0f, 100.0f, 1.0f }, 30.0f, "");
          addFloat (pid::humanize, "Humanize", { 0.0f, 100.0f, 1.0f }, 0.0f, "%");
          addFloat (pid::flex, "Flex Tune", { 0.0f, 100.0f, 1.0f }, 0.0f, "%");
          addFloat (pid::strength, "Correction", { 0.0f, 100.0f, 1.0f }, 100.0f, "%");
          addFloat (pid::tracking, "Pitch Tracking", { 0.0f, 100.0f, 1.0f }, 50.0f, "%");

          addBool  (pid::vibratoPreserve, "Preserve Vibrato", true);
          addFloat (pid::vibratoAmount, "Vibrato Cut / Boost", { -100.0f, 100.0f, 0.5f }, 0.0f, "%");
          addFloat (pid::vibratoThreshold, "Vibrato Threshold", { 0.0f, 100.0f, 1.0f }, 65.0f, "%");

          addFloat (pid::transpose, "Transpose", { -12.0f, 12.0f, 1.0f }, 0.0f, "st");
          addFloat (pid::formant, "Formant", { -12.0f, 12.0f, 1.0f }, 0.0f, "st");
          addFloat (pid::formantAmount, "Formant Amount", { 0.0f, 100.0f, 1.0f }, 100.0f, "%");

          addChoice (pid::key, "Key", StringArray (kKeyNames, 12), 0);
          addChoice (pid::scale, "Scale",
                     [] { StringArray a; for (int i = 0; i < k4::scales::count(); ++i) a.add (k4::scales::table()[i].name); return a; }(),
                     1);
          layout.add (std::make_unique<AudioParameterInt> (ParameterID { pid::customMask, 1 },
                                                          "Custom Scale", 1, 4095, 4095));
          layout.add (std::make_unique<AudioParameterInt> (ParameterID { pid::bypassMask, 1 },
                                                          "Note Bypass", 0, 4095, 0));
          addBool (pid::formantOn, "Format", true);
          addChoice (pid::tuneMode, "Tuning Mode",
                     StringArray { "Auto-Tune", "Meta" }, 0);
          addChoice (pid::range, "Vocal Range",
                     [] { StringArray a; for (int i = 0; i < k4::ranges::count(); ++i) a.add (k4::ranges::table()[i].name); return a; }(),
                     k4::ranges::Tenor);
          addBool (pid::midiMode, "MIDI Perform", false);

          addBool  (pid::vibFxOn, "Vibrato FX", false);
          addFloat (pid::vibFxRate, "Vibrato FX Rate", { 1.0f, 12.0f, 1.0f }, 5.0f, "Hz");
          addFloat (pid::vibFxDepth, "Vibrato FX Depth", { 0.0f, 200.0f, 1.0f }, 35.0f, "ct");
          addChoice (pid::vibFxShape, "Vibrato FX Shape",
                     StringArray { "Sine", "Square", "Saw", "Triangle" }, 0);
          addFloat (pid::vibFxDelay, "Vibrato FX Delay", { 0.0f, 2000.0f, 1.0f }, 250.0f, "ms");
          addFloat (pid::vibFxAttack, "Vibrato FX Attack", { 0.0f, 2000.0f, 1.0f }, 400.0f, "ms");
          addFloat (pid::vibFxVariation, "Vibrato FX Variation", { 0.0f, 100.0f, 1.0f }, 0.0f, "%");

          addFloat (pid::mix, "Mix", { 0.0f, 100.0f, 1.0f }, 100.0f, "%");
          addFloat (pid::inputGain, "Input", { -24.0f, 24.0f, 0.1f }, 0.0f, "dB");
          addFloat (pid::output, "Output", { -24.0f, 24.0f, 0.1f }, 0.0f, "dB");
          addFloat (pid::referenceHz, "Reference", { 415.0f, 466.0f, 0.1f }, 440.0f, "Hz");
          addFloat (pid::customMinHz, "Custom Low", { 30.0f, 800.0f, 1.0f }, 70.0f, "Hz");
          addFloat (pid::customMaxHz, "Custom High", { 200.0f, 4000.0f, 1.0f }, 900.0f, "Hz");
          addFloat (pid::vibFxAmpDepth, "Vibrato FX Amplitude", { 0.0f, 100.0f, 1.0f }, 0.0f, "%");
          addFloat (pid::vibFxTimbreDepth, "Vibrato FX Timbre", { 0.0f, 100.0f, 1.0f }, 0.0f, "%");
          layout.add (std::make_unique<AudioParameterInt> (ParameterID { pid::forcedNote, 1 },
                                                          "Force Note", -1, 127, -1));
          addBool (pid::octaveSync, "Octave Sync", true);

          addBool  (pid::harmonyOn, "Harmony", false);
          addBool (pid::harmonyVoices, "Two Harmony Voices", true);
          addFloat (pid::harmony1, "Harmony Interval 1", { -12.0f, 12.0f, 1.0f }, 4.0f, "st");
          addFloat (pid::harmony2, "Harmony Interval 2", { -12.0f, 12.0f, 1.0f }, 7.0f, "st");
          addFloat (pid::harmonyLevel, "Harmony Level", { 0.0f, 100.0f, 1.0f }, 35.0f, "%");

          addFloat (pid::metaSpeed, "Meta Speed", { -3.0f, 200.0f, 0.1f }, 25.0f, " ms");
          addFloat (pid::metaAmount, "Meta Amount", { 0.0f, 100.0f, 1.0f }, 100.0f, " %");
          addFloat (pid::metaSustain, "Meta Sustain", { -100.0f, 100.0f, 1.0f }, 0.0f, " %");
          addChoice (pid::noteStabilizer, "Note Stabilizer",
                     { "None", "Short (40 ms)", "Mid (80 ms)", "Long (200 ms)" }, 0);
          addBool (pid::lowLatency, "Low Latency", false);

          for (int i = 0; i < 5; ++i)
              layout.add (std::make_unique<AudioParameterInt> (
                  ParameterID { "nm" + String (i), 1 }, "Note Mask " + String (i),
                  0, 65535, 0));
          addBool  (pid::bypass, "Bypass", false);
          addBool  (pid::modernMode, "Modern Mode", true);
          addBool  (pid::formantLink, "Link Transpose / Formant", false);
          addChoice (pid::latencyMode, "Latency",
                     [] { StringArray a; for (int i = 0; i < k4::latencyModes::count(); ++i) a.add (k4::latencyModes::table()[i].name); return a; }(),
                     k4::latencyModes::Live);

          return layout;
      }())
{
    pRetune          = apvts.getRawParameterValue (pid::retune);
    pHumanize        = apvts.getRawParameterValue (pid::humanize);
    pFlex            = apvts.getRawParameterValue (pid::flex);
    pStrength        = apvts.getRawParameterValue (pid::strength);
    pTracking        = apvts.getRawParameterValue (pid::tracking);
    pVibPreserve     = apvts.getRawParameterValue (pid::vibratoPreserve);
    pVibAmount       = apvts.getRawParameterValue (pid::vibratoAmount);
    pVibThreshold    = apvts.getRawParameterValue (pid::vibratoThreshold);
    pTranspose       = apvts.getRawParameterValue (pid::transpose);
    pFormant         = apvts.getRawParameterValue (pid::formant);
    pFormantAmount   = apvts.getRawParameterValue (pid::formantAmount);
    pKey             = apvts.getRawParameterValue (pid::key);
    pScale           = apvts.getRawParameterValue (pid::scale);
    pCustomMask      = apvts.getRawParameterValue (pid::customMask);
    pBypassMask      = apvts.getRawParameterValue (pid::bypassMask);
    pFormantOn       = apvts.getRawParameterValue (pid::formantOn);
    pTuneMode        = apvts.getRawParameterValue (pid::tuneMode);
    pRange           = apvts.getRawParameterValue (pid::range);
    pMidiMode        = apvts.getRawParameterValue (pid::midiMode);
    pVibFxOn         = apvts.getRawParameterValue (pid::vibFxOn);
    pVibFxRate       = apvts.getRawParameterValue (pid::vibFxRate);
    pVibFxDepth      = apvts.getRawParameterValue (pid::vibFxDepth);
    pVibFxShape      = apvts.getRawParameterValue (pid::vibFxShape);
    pVibFxDelay      = apvts.getRawParameterValue (pid::vibFxDelay);
    pVibFxAttack     = apvts.getRawParameterValue (pid::vibFxAttack);
    pMix             = apvts.getRawParameterValue (pid::mix);
    pOutput          = apvts.getRawParameterValue (pid::output);
    pBypass          = apvts.getRawParameterValue (pid::bypass);
    pModernMode      = apvts.getRawParameterValue (pid::modernMode);
    pLatencyMode     = apvts.getRawParameterValue (pid::latencyMode);
    pFormantLink     = apvts.getRawParameterValue (pid::formantLink);
    pVibFxVariation  = apvts.getRawParameterValue (pid::vibFxVariation);
    pInputGain       = apvts.getRawParameterValue (pid::inputGain);
    pReferenceHz     = apvts.getRawParameterValue (pid::referenceHz);
    pCustomMinHz     = apvts.getRawParameterValue (pid::customMinHz);
    pCustomMaxHz     = apvts.getRawParameterValue (pid::customMaxHz);
    pVibFxAmp        = apvts.getRawParameterValue (pid::vibFxAmpDepth);
    pVibFxTimbre     = apvts.getRawParameterValue (pid::vibFxTimbreDepth);
    pForcedNote      = apvts.getRawParameterValue (pid::forcedNote);
    pOctaveSync      = apvts.getRawParameterValue (pid::octaveSync);
    for (int i = 0; i < 5; ++i)
        pNoteMask[i] = apvts.getRawParameterValue ("nm" + String (i));
    pHarmonyOn     = apvts.getRawParameterValue (pid::harmonyOn);
    pHarmonyVoices = apvts.getRawParameterValue (pid::harmonyVoices);
    pHarmony1      = apvts.getRawParameterValue (pid::harmony1);
    pHarmony2      = apvts.getRawParameterValue (pid::harmony2);
    pHarmonyLevel  = apvts.getRawParameterValue (pid::harmonyLevel);
    pMetaSpeed     = apvts.getRawParameterValue (pid::metaSpeed);
    pMetaAmount    = apvts.getRawParameterValue (pid::metaAmount);
    pMetaSustain   = apvts.getRawParameterValue (pid::metaSustain);
    pNoteStabilizer= apvts.getRawParameterValue (pid::noteStabilizer);
    pLowLatency    = apvts.getRawParameterValue (pid::lowLatency);

    engine.prepare (48000.0, 512, 2, preparedRange);
    nsDelaySamples = (int) std::lround (0.28 * currentSampleRate);

    instanceId = k4::keytransfer::newInstanceId();
    startTimer (200);
}

Kusic4ntaresAudioProcessor::~Kusic4ntaresAudioProcessor() = default;

//==============================================================================
void Kusic4ntaresAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    currentSampleRate = sampleRate;
    currentBlockSize = samplesPerBlock;

    // The Note Stabilizer delay is part of the latency published to the host,
    // so it is established before anything is published.
    nsDelaySamples = (int) std::lround (0.28 * sampleRate);
    nsActive = false;
    nsWrite = 0;

    preparedRange = jlimit (0, k4::ranges::count() - 1,
                            (int) (pRange != nullptr ? pRange->load() : k4::ranges::Tenor));
    preparedLatencyMode = jlimit (0, k4::latencyModes::count() - 1,
                                  (int) (pLatencyMode != nullptr ? pLatencyMode->load() : 0));
    preparedCustomMin = pCustomMinHz != nullptr ? pCustomMinHz->load() : 70.0f;
    preparedCustomMax = pCustomMaxHz != nullptr ? pCustomMaxHz->load() : 900.0f;
    requestedRange.store (preparedRange);
    requestedLatencyMode.store (preparedLatencyMode);
    engine.prepare (sampleRate, samplesPerBlock, getTotalNumOutputChannels(),
                    preparedRange, preparedLatencyMode, preparedCustomMin, preparedCustomMax);
    engine.reset();

    keyDetector.prepare (currentSampleRate, currentBlockSize);

    const int latency = engine.getLatencySamples();
    dryBuffer.setSize (jmax (2, getTotalNumOutputChannels()),
                       latency + samplesPerBlock * 2 + 64);
    dryBuffer.clear();
    dryOut.setSize (jmax (2, getTotalNumOutputChannels()), jmax (256, samplesPerBlock));
    dryOut.clear();
    dryWrite = 0;
    smoothMix = pMix != nullptr ? pMix->load() * 0.01f : 1.0f;
    smoothGain = pOutput != nullptr ? juce::Decibels::decibelsToGain (pOutput->load()) : 1.0f;

    nsBuffer.setSize (juce::jmax (2, getTotalNumOutputChannels()),
                      nsDelaySamples + samplesPerBlock + 64);
    nsBuffer.clear();

    // Publish engine + stabilizer, not just the engine: the audio thread runs
    // the stabilizer delay, so reporting the engine alone under-compensates.
    publishLatency();

    smoothInput = pInputGain != nullptr ? juce::Decibels::decibelsToGain (pInputGain->load()) : 1.0f;

    scopeCounter.store (0);
}

void Kusic4ntaresAudioProcessor::publishLatency()
{
    const int want = engine.getLatencySamples() + (stabilizerActive() ? nsDelaySamples : 0);
    requestedLatency.store (want);
    if (want != getLatencySamples())
        setLatencySamples (want);
}

bool Kusic4ntaresAudioProcessor::stabilizerActive() const
{
    // The same decision processBlock makes, but taken from the parameters so it
    // is safe to evaluate on the message thread (buildSettingsFromParameters
    // rewrites currentSettings on the audio thread).
    if (! metaEditorActive.load())
        return false;
    if (pTuneMode != nullptr && (int) pTuneMode->load() != 1)
        return false;
    if (pLowLatency != nullptr && pLowLatency->load() > 0.5f)
        return false;
    return pNoteStabilizer != nullptr && (int) pNoteStabilizer->load() > 0;
}

void Kusic4ntaresAudioProcessor::releaseResources()
{
}

bool Kusic4ntaresAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& in  = layouts.getMainInputChannelSet();
    const auto& out = layouts.getMainOutputChannelSet();

    if (in.isDisabled() || out.isDisabled())
        return false;
    if (in.size() != out.size())
        return false;
    return in == AudioChannelSet::mono() || in == AudioChannelSet::stereo();
}

//==============================================================================
void Kusic4ntaresAudioProcessor::buildSettingsFromParameters()
{
    auto& s = currentSettings;

    // Retune Speed is shown in reference units: 0..100 in Auto-Tune mode,
    // extended to -3 in Meta mode. Internally it maps to milliseconds, and a
    // negative value selects the Meta hard-lock levels 1..3.
    {
        const int mode = (int) pTuneMode->load();
        const float speed = pRetune->load();

        if (mode == 0)
        {
            const float clamped = juce::jlimit (0.0f, 100.0f, speed);
            s.retuneMs = clamped * 2.0f;
            s.extreme  = 0.0f;
        }
        else if (speed >= 0.0f)
        {
            s.retuneMs = juce::jlimit (0.0f, 100.0f, speed) * 2.0f;
            s.extreme  = 0.0f;
        }
        else
        {
            s.retuneMs = 0.0f;
            s.extreme  = juce::jlimit (1.0f, 3.0f, -speed);
        }
    }
    s.humanize        = pHumanize->load() * 0.01f;
    s.flexTune        = pFlex->load() * 0.01f;
    s.strength        = pStrength->load() * 0.01f;
    s.pitchTracking   = pTracking->load() * 0.01f;

    s.vibratoPreserve  = pVibPreserve->load();
    s.vibratoAmount    = pVibAmount->load() * 0.01f;
    s.vibratoThreshold = pVibThreshold->load() * 0.01f;

    s.transposeSemis = pTranspose->load();
    // Linked mode moves the formant with the transpose, 1:1.
    s.formantSemis   = pFormantLink->load() > 0.5f ? s.transposeSemis : pFormant->load();
    s.formantAmount  = pFormantOn->load() > 0.5f ? pFormantAmount->load() * 0.01f : 0.0f;

    s.key        = (int) pKey->load();
    s.scaleId    = (int) pScale->load();
    s.customMask = (std::uint16_t) (int) pCustomMask->load();
    s.bypassMask = (std::uint16_t) (int) pBypassMask->load();

    s.rangeIndex = (int) pRange->load();
    s.midiMode   = pMidiMode->load() > 0.5f;

    s.vibratoFxOn      = pVibFxOn->load() > 0.5f;
    s.vibratoFxRate    = pVibFxRate->load();
    s.vibratoFxDepth   = pVibFxDepth->load();
    s.vibratoFxShape   = (int) pVibFxShape->load();
    s.vibratoFxDelayMs = pVibFxDelay->load();
    s.vibratoFxAttackMs= pVibFxAttack->load();
    s.vibratoFxVariation = pVibFxVariation->load() * 0.01f;
    s.vibratoFxAmpDepth = pVibFxAmp->load() * 0.01f;
    s.vibratoFxTimbreDepth = pVibFxTimbre->load() * 0.01f;
    s.forcedNote = (int) pForcedNote->load();
    s.harmonyOn = pHarmonyOn->load() > 0.5f;
    s.harmonyVoices = pHarmonyVoices->load() > 0.5f ? 2 : 1;
    s.harmonyInterval1 = pHarmony1->load();
    s.harmonyInterval2 = pHarmony2->load();
    s.harmonyLevel = pHarmonyLevel->load() * 0.01f;

    for (int i = 0; i < 3; ++i)
        s.enabledMask[i] = getNoteMaskWord (i);

    s.mix          = pMix->load() * 0.01f;
    s.outputGainDb = pOutput->load();
    s.modernMode   = pModernMode->load() > 0.5f;

    // The dedicated Meta editor uses its own ms/signed-sustain parameters.
    if (metaEditorActive.load() && (int) pTuneMode->load() == 1)
    {
        const float ms = pMetaSpeed->load();
        s.retuneMs = juce::jmax (0.0f, ms);
        s.extreme  = ms < 0.0f ? juce::jlimit (1.0f, 3.0f, -ms) : 0.0f;
        s.strength = pMetaAmount->load() * 0.01f;
        s.signedSustain = pMetaSustain->load() * 0.01f;
        s.humanize = 0.0f;

        const int ns = (int) pNoteStabilizer->load();
        s.lowLatency = pLowLatency->load() > 0.5f;
        s.noteStabilizerMs = s.lowLatency ? 0.0f
                                          : (ns == 1 ? 40.0f : ns == 2 ? 80.0f : ns == 3 ? 200.0f : 0.0f);
    }
    else
    {
        s.signedSustain = 0.0f;
        s.noteStabilizerMs = 0.0f;
        s.lowLatency = true;
    }
    s.referenceHz  = pReferenceHz->load();
}

//==============================================================================
void Kusic4ntaresAudioProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer& midi)
{
    ScopedNoDenormals noDenormals;

    // The message thread may be re-preparing the engine for a new vocal range.
    // Staying silent for that window avoids touching buffers mid-reallocation.
    if (reconfiguring.load (std::memory_order_acquire))
    {
        buffer.clear();
        return;
    }

    const int numSamples = buffer.getNumSamples();
    const int numCh = buffer.getNumChannels();

    // ---- MIDI ------------------------------------------------------------
    for (const auto meta : midi)
    {
        const auto message = meta.getMessage();
        if (message.isNoteOn())
            engine.noteOn (message.getNoteNumber(), message.getFloatVelocity());
        else if (message.isNoteOff())
            engine.noteOff (message.getNoteNumber());
        else if (message.isAllNotesOff() || message.isAllSoundOff())
            engine.allNotesOff();
    }
    midi.clear();

    // ---- range / latency mode change (needs new buffers) -----------------
    const int wantedRange = (int) pRange->load();
    const int wantedLatency = (int) pLatencyMode->load();
    const bool customChanged = wantedRange == k4::ranges::Custom
        && (std::abs (pCustomMinHz->load() - preparedCustomMin) > 0.5f
            || std::abs (pCustomMaxHz->load() - preparedCustomMax) > 0.5f);

    if (wantedRange != requestedRange.load() || wantedLatency != requestedLatencyMode.load()
        || customChanged)
    {
        requestedRange.store (wantedRange);
        requestedLatencyMode.store (wantedLatency);
        triggerAsyncUpdate();
    }

    buildSettingsFromParameters();
    engine.setSettings (currentSettings);

    // Bypass is a crossfade to the latency-aligned dry path, not an instant
    // ratio change inside the engine (which clicked when toggled on a note).
    const bool bypassedNow = pBypass->load() > 0.5f;

    // ---- dry / wet / mix -------------------------------------------------
    // Everything runs in sub-chunks no larger than the scratch buffer, so a
    // host that hands us an unexpectedly large block never forces an
    // allocation on the audio thread.
    const int latency = engine.getLatencySamples();
    const int drySize = dryBuffer.getNumSamples();
    const int scratch = jmax (1, dryOut.getNumSamples());
    // Smooth mix and output gain so host automation cannot zipper.
    const float mixTarget = bypassedNow ? 0.0f : pMix->load() * 0.01f;
    const float gainTarget = Decibels::decibelsToGain (pOutput->load());
    const float inputTarget = Decibels::decibelsToGain (pInputGain->load());
    const float coeff = 1.0f - std::exp (-(float) numSamples / (0.010f * (float) currentSampleRate));
    const float mixFrom = smoothMix;
    const float gainFrom = smoothGain;
    const float inputFrom = smoothInput;
    smoothMix += (mixTarget - smoothMix) * coeff;
    smoothGain += (gainTarget - smoothGain) * coeff;
    smoothInput += (inputTarget - smoothInput) * coeff;
    const float mix = smoothMix;
    const float gain = smoothGain;
    const float inputGain = smoothInput;
    const bool dryOk = drySize > latency + 1 && drySize > scratch;

    int offset = 0;
    while (offset < numSamples)
    {
        const int n = jmin (numSamples - offset, scratch);

        float* chans[2] = { nullptr, nullptr };
        for (int ch = 0; ch < numCh && ch < 2; ++ch)
            chans[ch] = buffer.getWritePointer (ch) + offset;

        // input trim before the engine sees the signal
        if (inputGain != 1.0f || inputFrom != 1.0f)
        {
            const float invTotal = 1.0f / (float) jmax (1, numSamples);
            for (int ch = 0; ch < numCh; ++ch)
            {
                float* p = chans[ch];
                for (int i = 0; i < n; ++i)
                {
                    const float t = (float) (offset + i) * invTotal;
                    p[i] *= inputFrom + (inputGain - inputFrom) * t;
                }
            }
        }

        if (dryOk)
        {
            // Interleaved write-then-read: with a chunk larger than the latency
            // a plain "read the chunk, then write the chunk" order would read
            // samples that have not been written yet.
            for (int i = 0; i < n; ++i)
            {
                const int w = (dryWrite + i) % drySize;
                const int r = (dryWrite + i - latency + drySize) % drySize;

                for (int ch = 0; ch < numCh; ++ch)
                {
                    dryBuffer.getWritePointer (ch)[w] = chans[ch][i];
                    dryOut.getWritePointer (ch)[i] = dryBuffer.getReadPointer (ch)[r];
                }
            }
            dryWrite = (dryWrite + n) % drySize;
        }
        else
        {
            for (int ch = 0; ch < numCh; ++ch)
                FloatVectorOperations::clear (dryOut.getWritePointer (ch), n);
        }

        engine.process (chans, numCh, n);

        // Ramp mix and gain across the chunk so a host automation step becomes
        // a slope instead of a click at the block boundary.
        const float invTotal = 1.0f / (float) jmax (1, numSamples);

        for (int ch = 0; ch < numCh; ++ch)
        {
            float* out = chans[ch];
            const float* dry = dryOut.getReadPointer (ch);

            for (int i = 0; i < n; ++i)
            {
                const float t = (float) (offset + i) * invTotal;
                const float g = gainFrom + (gain - gainFrom) * t;
                const float m = mixFrom + (mix - mixFrom) * t;
                out[i] = (out[i] * m + dry[i] * (1.0f - m)) * g;
            }
        }

        offset += n;
    }

    // ---- Note Stabilizer delay (280 ms, reported to the host) -----------
    {
        const bool nsOn = stabilizerActive();
        nsActive = nsOn;

        const int nsSize = nsBuffer.getNumSamples();
        if (nsDelaySamples > 0 && nsSize > nsDelaySamples + 1)
        {
            // The line is written on every block, whether the stage is on or
            // not, so switching it on can only ever replay the last 280 ms of
            // live audio. The block is sub-chunked (like the mix loop) so a
            // host block larger than the scratch buffer still gets the delay
            // instead of being passed through early.
            const int chunkMax = jmax (1, nsSize - nsDelaySamples - 1);

            for (int start = 0; start < numSamples; start += chunkMax)
            {
                const int n = jmin (numSamples - start, chunkMax);

                for (int i = 0; i < n; ++i)
                {
                    const int w = (nsWrite + i) % nsSize;
                    const int r = (nsWrite + i - nsDelaySamples + nsSize * 2) % nsSize;

                    for (int ch = 0; ch < numCh && ch < 2; ++ch)
                    {
                        const float in = buffer.getSample (ch, start + i);
                        const float delayed = nsBuffer.getSample (ch, r);
                        nsBuffer.setSample (ch, w, in);
                        if (nsOn)
                            buffer.setSample (ch, start + i, delayed);
                    }
                }

                nsWrite = (nsWrite + n) % nsSize;
            }
        }

        const int want = engine.getLatencySamples() + (nsOn ? nsDelaySamples : 0);
        if (want != getLatencySamples() || want != requestedLatency.load())
        {
            requestedLatency.store (want);
            triggerAsyncUpdate();
        }
    }

    // ---- learn scale -----------------------------------------------------
    if (learning.load())
    {
        const float* ch[2] = { nullptr, nullptr };
        for (int c = 0; c < numCh && c < 2; ++c) ch[c] = buffer.getReadPointer (c);
        keyDetector.process (ch, numCh, numSamples);
        learnSamples += numSamples;

        if (learnSamples > (int64_t) (learnRate * 3.0))
        {
            const auto r = keyDetector.getResult();
            if (r.ready)
            {
                learnedKeyValue.store (r.root);
                learnedScaleValue.store (r.minor ? (int) k4::scales::Minor
                                                 : (int) k4::scales::Major);
            }
            learning.store (false);
        }
    }

    // ---- display ---------------------------------------------------------
    const auto tel = engine.getTelemetry();
    pushScope (tel);

    if (autoDetectActive.load (std::memory_order_relaxed)
        && tel.voiced && tel.confidence > 0.55f)
    {
        auto updateMin = [this] (float v)
        {
            float cur = autoDetectMinHz.load (std::memory_order_relaxed);
            while (v < cur && ! autoDetectMinHz.compare_exchange_weak (cur, v,
                       std::memory_order_relaxed)) {}
        };
        auto updateMax = [this] (float v)
        {
            float cur = autoDetectMaxHz.load (std::memory_order_relaxed);
            while (v > cur && ! autoDetectMaxHz.compare_exchange_weak (cur, v,
                       std::memory_order_relaxed)) {}
        };
        const int frame = autoDetectFrames.fetch_add (1, std::memory_order_relaxed);
        if (frame > 120)                       // skip the attack / settling
        {
            updateMin (tel.detectedHz);
            updateMax (tel.detectedHz);
        }
    }

    // keep the host happy about denormals and silent tails
    for (int ch = numCh; ch < getTotalNumOutputChannels(); ++ch)
        buffer.clear (ch, 0, numSamples);
}

//==============================================================================
void Kusic4ntaresAudioProcessor::pushScope (const k4::EngineTelemetry& t)
{
    ScopePoint p;
    p.detectedMidi = t.detectedHz > 0.0f ? (float) k4::notes::hzToMidi (t.detectedHz) : 0.0f;
    p.outputMidi   = t.outputHz > 0.0f ? (float) k4::notes::hzToMidi (t.outputHz) : 0.0f;
    p.confidence   = t.confidence;
    p.voiced       = t.voiced;

    const int index = scopeCounter.load (std::memory_order_relaxed) % scopeCapacity;
    auto& slot = scopeData[index];
    slot.detectedMidi.store (p.detectedMidi, std::memory_order_relaxed);
    slot.outputMidi.store (p.outputMidi, std::memory_order_relaxed);
    slot.confidence.store (p.confidence, std::memory_order_relaxed);
    slot.voiced.store (p.voiced, std::memory_order_relaxed);
    scopeCounter.store (scopeCounter.load (std::memory_order_relaxed) + 1,
                        std::memory_order_release);
}

int Kusic4ntaresAudioProcessor::readScope (ScopePoint* dest, int maxPoints) const
{
    const int total = scopeCounter.load (std::memory_order_acquire);
    const int available = jmin (maxPoints, jmin (total, scopeCapacity));
    const int start = total - available;

    for (int i = 0; i < available; ++i)
    {
        const auto& slot = scopeData[(start + i) % scopeCapacity];
        dest[i].detectedMidi = slot.detectedMidi.load (std::memory_order_relaxed);
        dest[i].outputMidi   = slot.outputMidi.load (std::memory_order_relaxed);
        dest[i].confidence   = slot.confidence.load (std::memory_order_relaxed);
        dest[i].voiced       = slot.voiced.load (std::memory_order_relaxed);
    }

    return available;
}

//==============================================================================
//==============================================================================
std::uint32_t Kusic4ntaresAudioProcessor::getNoteMaskWord (int index) const
{
    // 5 x 16 bit parameters -> 3 x 32 bit words, so every bit survives the
    // float normalisation that APVTS applies.
    std::uint32_t words[3] = { 0, 0, 0 };

    for (int i = 0; i < 5; ++i)
    {
        if (pNoteMask[i] == nullptr) continue;
        const std::uint32_t v = (std::uint32_t) (int) pNoteMask[i]->load();
        const int base = i * 16;

        for (int b = 0; b < 16; ++b)
            if (((v >> b) & 1u) != 0)
            {
                const int bit = base + b;
                if (bit < 96)
                    words[bit >> 5] |= 1u << (bit & 31);
            }
    }

    return words[jlimit (0, 2, index)];
}

void Kusic4ntaresAudioProcessor::setNoteAllowed (int midiNote, bool allowed)
{
    const int bit = midiNote - 24;
    if (bit < 0 || bit >= 96) return;

    if (! isNoteExplicit())
        resetNotesToScale();

    auto* param = apvts.getParameter ("nm" + String (bit / 16));
    if (param == nullptr) return;

    const int wi = bit / 16, wb = bit % 16;
    int word = (int) std::lround (pNoteMask[wi]->load());
    if (allowed) word |= (1 << wb); else word &= ~(1 << wb);
    param->setValueNotifyingHost (param->getNormalisableRange().convertTo0to1 ((float) word));
}

bool Kusic4ntaresAudioProcessor::isPitchClassAllowed (int pitchClass) const
{
    const int pc = ((pitchClass % 12) + 12) % 12;
    for (int note = 24; note < 102; ++note)
        if ((((note % 12) + 12) % 12) == pc && isNoteAllowed (note))
            return true;
    return false;
}

void Kusic4ntaresAudioProcessor::learnScale()
{
    // keyDetector.prepare() reallocates, and the audio thread may be inside
    // keyDetector.process() while LEARN is active. Suspending the processor
    // (and re-preparing inside that window) keeps the two off each other.
    // A repeated press while a learn is running is ignored rather than
    // rebuilding the detector under the audio thread.
    if (learning.load (std::memory_order_acquire))
        return;

    suspendProcessing (true);

    {
        // The host holds the callback lock for the duration of processBlock, so
        // taking it here guarantees the audio thread is not inside
        // keyDetector.process() while the detector is reset and reallocated.
        const juce::ScopedLock sl (getCallbackLock());

        keyDetector.reset();
        keyDetector.prepare (currentSampleRate, currentBlockSize);
        learnRate = currentSampleRate;
        learnSamples = 0;
        learnedKeyValue.store (-1);
        learnedScaleValue.store (-1);
        learning.store (true, std::memory_order_release);
    }

    suspendProcessing (false);
}

bool Kusic4ntaresAudioProcessor::isNoteExplicit() const
{
    return (getNoteMaskWord (0) | getNoteMaskWord (1) | getNoteMaskWord (2)) != 0;
}

bool Kusic4ntaresAudioProcessor::isNoteAllowed (int midiNote) const
{
    if (isNoteExplicit())
    {
        const int bit = midiNote - 24;
        if (bit < 0 || bit >= 96) return false;
        return ((getNoteMaskWord (bit >> 5) >> (bit & 31)) & 1u) != 0;
    }

    // Read the parameters directly: currentSettings is rewritten by the audio
    // thread every block (buildSettingsFromParameters), so reading it from the
    // UI thread would be a data race.
    const int key = pKey != nullptr ? (int) pKey->load() : 0;
    const int scaleId = pScale != nullptr ? (int) pScale->load() : (int) k4::scales::Major;
    const int pc = ((midiNote % 12) + 12) % 12;
    const int rel = ((pc - key) % 12 + 12) % 12;
    std::uint16_t mask = k4::scales::table()[jlimit (0, k4::scales::count() - 1, scaleId)].mask;
    if (scaleId == k4::scales::Custom)
        mask = (std::uint16_t) (int) (pCustomMask != nullptr ? pCustomMask->load() : 0);
    return ((mask >> rel) & 1) != 0;
}

void Kusic4ntaresAudioProcessor::resetNotesToScale()
{
    const int key = (int) pKey->load();
    const int scaleId = (int) pScale->load();
    std::uint16_t mask = k4::scales::table()[jlimit (0, k4::scales::count() - 1, scaleId)].mask;
    if (scaleId == k4::scales::Custom)
        mask = (std::uint16_t) (int) pCustomMask->load();

    // Build the enabled set for the full 78-note span.
    std::uint32_t words[3] = { 0, 0, 0 };
    for (int note = 24; note < 24 + 78; ++note)
    {
        const int pc = ((note % 12) + 12) % 12;
        const int rel = ((pc - key) % 12 + 12) % 12;
        if (((mask >> rel) & 1) == 0) continue;

        const int bit = note - 24;
        words[bit >> 5] |= 1u << (bit & 31);
    }

    for (int i = 0; i < 5; ++i)
    {
        if (auto* param = apvts.getParameter ("nm" + String (i)))
        {
            const int base = i * 16;
            std::uint32_t v = 0;
            for (int b = 0; b < 16; ++b)
            {
                const int bit = base + b;
                if (bit < 96 && ((words[bit >> 5] >> (bit & 31)) & 1u) != 0)
                    v |= 1u << b;
            }
            param->setValueNotifyingHost (
                param->getNormalisableRange().convertTo0to1 ((float) (int) v));
        }
    }
}

void Kusic4ntaresAudioProcessor::toggleNote (int midiNote, bool octaveSync)
{
    const int base = 24;                     // C1
    const int bit = midiNote - base;
    if (bit < 0 || bit >= 78)
        return;

    // First edit materialises the scale into an explicit set, so the user's
    // changes are never silently recomputed from the key.
    if (! isNoteExplicit())
        resetNotesToScale();

    const int wordIndex = bit / 16;
    const int wordBit = bit % 16;

    if (octaveSync)
    {
        // apply to every octave of this pitch class
        const int pc = ((midiNote % 12) + 12) % 12;
        const bool currentlyOn = isNoteAllowed (midiNote);

        for (int note = base; note < base + 78; ++note)
        {
            if ((((note % 12) + 12) % 12) != pc) continue;

            const int b = note - base;
            auto* param = apvts.getParameter ("nm" + String (b / 16));
            if (param == nullptr) continue;

            const int wi = b / 16;
            const int wb = b % 16;
            int word = (int) std::lround (pNoteMask[wi]->load());

            if (currentlyOn) word &= ~(1 << wb);
            else             word |= (1 << wb);

            param->setValueNotifyingHost (
                param->getNormalisableRange().convertTo0to1 ((float) word));
        }
        return;
    }

    auto* param = apvts.getParameter ("nm" + String (wordIndex));
    if (param == nullptr) return;

    int word = (int) std::lround (pNoteMask[wordIndex]->load());
    word ^= (1 << wordBit);
    param->setValueNotifyingHost (param->getNormalisableRange().convertTo0to1 ((float) word));
}

void Kusic4ntaresAudioProcessor::applyKeyTransfer (int key, int scale, float referenceHz)
{
    if (auto* p = apvts.getParameter (pid::key))
        p->setValueNotifyingHost (p->getNormalisableRange().convertTo0to1 ((float) jlimit (0, 11, key)));
    if (auto* p = apvts.getParameter (pid::scale))
        p->setValueNotifyingHost (p->getNormalisableRange().convertTo0to1 ((float) scale));
    if (auto* p = apvts.getParameter (pid::referenceHz))
        p->setValueNotifyingHost (p->getNormalisableRange().convertTo0to1 (referenceHz));

    resetNotesToScale();
    ++appliedTransfers;
    presetChangedPending.store (true);
    triggerAsyncUpdate();
}

void Kusic4ntaresAudioProcessor::timerCallback()
{
    pollKeyTransfer();
}

void Kusic4ntaresAudioProcessor::pollKeyTransfer()
{
    k4::keytransfer::Message m;
    if (! k4::keytransfer::read (m))
        return;

    if (m.seq <= lastTransferSeq)
        return;

    if (m.target.isNotEmpty() && m.target != "all" && m.target != instanceId)
        return;

    lastTransferSeq = m.seq;
    applyKeyTransfer (m.key, m.scale, m.referenceHz);
    k4::keytransfer::acknowledge (instanceId, m.seq);
}

void Kusic4ntaresAudioProcessor::addCurvePoint (float midiCents)
{
    engine.getCurve().addPoint (engine.getSamplePosition(), midiCents);
}

void Kusic4ntaresAudioProcessor::clearCurve()
{
    engine.getCurve().reset();
}

void Kusic4ntaresAudioProcessor::setForcedNote (int midiNote)
{
    if (auto* param = apvts.getParameter (pid::forcedNote))
        param->setValueNotifyingHost (
            param->getNormalisableRange().convertTo0to1 ((float) midiNote));
}

//==============================================================================
void Kusic4ntaresAudioProcessor::toggleAB()
{
    // Store the live slot, then restore the other one. Both slots are complete
    // parameter states, so automation and host save/restore keep working.
    abSlots[activeSlot] = apvts.copyState();
    activeSlot ^= 1;

    if (abSlots[activeSlot].isValid())
    {
        apvts.replaceState (abSlots[activeSlot]);
        apvts.state.setProperty ("uiMode", uiMode.load(), nullptr);
    }
    else
    {
        abSlots[activeSlot] = apvts.copyState();
    }
}

void Kusic4ntaresAudioProcessor::resetAllParameters()
{
    for (auto* param : getParameters())
        if (param != nullptr)
            param->setValueNotifyingHost (param->getDefaultValue());

    currentPreset = "Default";
    presetChangedPending.store (true);
    triggerAsyncUpdate();
}

//==============================================================================
void Kusic4ntaresAudioProcessor::startRangeAutoDetect()
{
    autoDetectMinHz.store (1.0e9f, std::memory_order_relaxed);
    autoDetectMaxHz.store (0.0f, std::memory_order_relaxed);
    autoDetectFrames.store (0, std::memory_order_relaxed);
    autoDetectActive.store (true, std::memory_order_release);
}

int Kusic4ntaresAudioProcessor::finishRangeAutoDetect()
{
    autoDetectActive.store (false, std::memory_order_release);

    const float lo = autoDetectMinHz.load (std::memory_order_relaxed);
    const float hi = autoDetectMaxHz.load (std::memory_order_relaxed);
    if (hi <= 0.0f || lo >= 1.0e8f || hi < 60.0f)
        return -1;

    // Choose the range with the *highest* floor that still sits below the
    // lowest note observed: that is the narrowest low end the singer actually
    // needs, which is also the lowest latency.
    int best = -1;
    float bestFloor = -1.0f;

    for (int i = 0; i < k4::ranges::count(); ++i)
    {
        const auto& r = k4::ranges::table()[i];
        if (lo >= r.minF0 * 0.90f && hi <= r.maxF0 * 0.95f && r.minF0 > bestFloor)
        {
            bestFloor = r.minF0;
            best = i;
        }
    }

    if (best >= 0)
        return best;

    // Nothing covers the span exactly: widen to the range that contains the
    // observed centre with the smallest overshoot.
    const float centre = std::sqrt (lo * hi);
    float bestDistance = 1.0e9f;
    for (int i = 0; i < k4::ranges::count(); ++i)
    {
        const auto& r = k4::ranges::table()[i];
        const float c = std::sqrt (r.minF0 * r.maxF0);
        const float d = std::abs (std::log (centre / c));
        if (d < bestDistance) { bestDistance = d; best = i; }
    }

    return best;
}

//==============================================================================
void Kusic4ntaresAudioProcessor::handleAsyncUpdate()
{
    if (presetChangedPending.exchange (false))
        if (onPresetChanged)
            onPresetChanged();

    const int newRange = requestedRange.load();
    const int newLatency = requestedLatencyMode.load();

    // A Custom range builds its detector window from these bounds, so editing
    // them is a re-prepare even when the range index has not changed.
    const float newMin = pCustomMinHz != nullptr ? pCustomMinHz->load() : preparedCustomMin;
    const float newMax = pCustomMaxHz != nullptr ? pCustomMaxHz->load() : preparedCustomMax;
    const bool boundsChanged = newRange == k4::ranges::Custom
        && (std::abs (newMin - preparedCustomMin) > 0.5f
            || std::abs (newMax - preparedCustomMax) > 0.5f);

    if (newRange == preparedRange && newLatency == preparedLatencyMode && ! boundsChanged)
    {
        // Nothing structural changed, but the published latency still has to
        // track the Note Stabilizer, which switches without a re-prepare.
        publishLatency();
        return;
    }

    suspendProcessing (true);
    reconfiguring.store (true, std::memory_order_release);

    preparedRange = newRange;
    preparedLatencyMode = newLatency;
    preparedCustomMin = newMin;
    preparedCustomMax = newMax;
    engine.prepare (currentSampleRate, currentBlockSize, getTotalNumOutputChannels(),
                    newRange, newLatency, preparedCustomMin, preparedCustomMax);
    engine.reset();
    keyDetector.prepare (currentSampleRate, currentBlockSize);

    const int latency = engine.getLatencySamples();
    dryBuffer.setSize (jmax (2, getTotalNumOutputChannels()), latency + currentBlockSize + 64);
    dryBuffer.clear();
    dryWrite = 0;

    // engine + stabilizer, so a re-prepare cannot leave the host compensating
    // 560 samples while the audio is 14000 samples late.
    publishLatency();

    reconfiguring.store (false, std::memory_order_release);
    suspendProcessing (false);
}

//==============================================================================
void Kusic4ntaresAudioProcessor::getStateInformation (MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("presetName", currentPreset, nullptr);
    state.setProperty ("uiMode", uiMode.load(), nullptr);

    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void Kusic4ntaresAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
    {
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto tree = ValueTree::fromXml (*xml);
            if (tree.isValid())
            {
                apvts.replaceState (tree);

                // MetaTune DSP mapping must survive the editor being closed, so
                // it is derived from the persisted interface mode, not from the
                // transient editor flag.
                const int savedMode = juce::jlimit (0, 2, (int) tree.getProperty ("uiMode", 1));
                uiMode.store (savedMode);
                metaEditorActive.store (savedMode == 2);

                currentPreset = tree.getProperty ("presetName", "Custom").toString();
                presetChangedPending.store (true);
                triggerAsyncUpdate();
            }
        }
    }
}

//==============================================================================
File Kusic4ntaresAudioProcessor::getUserPresetDirectory()
{
    auto root = File::getSpecialLocation (File::userApplicationDataDirectory);
   #if JUCE_MAC
    root = root.getChildFile ("Application Support");
   #endif
    // Legacy data folders are deliberately unchanged by the Kusic rename, so
    // existing user presets and favourites survive the update.
    return root
        .getChildFile ("Kusic Audio")
        .getChildFile ("kusic 4ntares")
        .getChildFile ("Presets");
}

File Kusic4ntaresAudioProcessor::getFavouritesFile()
{
    auto root = File::getSpecialLocation (File::userApplicationDataDirectory);
   #if JUCE_MAC
    root = root.getChildFile ("Application Support");
   #endif
    // Legacy data path (see getUserPresetDirectory): kept so favourites set
    // before the rename are still found.
    return root
        .getChildFile ("REA Tech")
        .getChildFile ("Pitch Correction")
        .getChildFile ("favourites.txt");
}

StringArray Kusic4ntaresAudioProcessor::getFavourites() const
{
    StringArray names;
    const auto file = getFavouritesFile();
    if (file.existsAsFile())
        names.addLines (file.loadFileAsString());
    names.removeEmptyStrings();
    return names;
}

bool Kusic4ntaresAudioProcessor::isFavourite (const String& name) const
{
    return getFavourites().contains (name);
}

void Kusic4ntaresAudioProcessor::toggleFavourite (const String& name)
{
    if (name.isEmpty())
        return;

    auto names = getFavourites();
    if (names.contains (name))
        names.removeString (name);
    else
        names.add (name);

    const auto file = getFavouritesFile();
    file.getParentDirectory().createDirectory();
    file.replaceWithText (names.joinIntoString ("\n"));
}

Array<Kusic4ntaresAudioProcessor::PresetInfo> Kusic4ntaresAudioProcessor::getPresetList() const
{
    Array<PresetInfo> result;

    for (const auto& p : factoryPresets())
        result.add ({ p.name, p.category });

    const auto dir = getUserPresetDirectory();
    if (dir.isDirectory())
    {
        for (const auto& entry : RangedDirectoryIterator (dir, false, "*.xml"))
            result.add ({ entry.getFile().getFileNameWithoutExtension(), "User" });
    }

    return result;
}

int Kusic4ntaresAudioProcessor::getCurrentPresetIndex() const
{
    const auto list = getPresetList();
    for (int i = 0; i < list.size(); ++i)
        if (list[i].name == currentPreset)
            return i;
    return -1;
}

bool Kusic4ntaresAudioProcessor::isUserPreset (const String& name) const
{
    return getUserPresetDirectory().getChildFile (name + ".xml").existsAsFile();
}

void Kusic4ntaresAudioProcessor::applyPresetXml (const XmlElement& xml)
{
    if (xml.hasTagName (apvts.state.getType()))
    {
        auto tree = ValueTree::fromXml (xml);
        if (tree.isValid())
        {
            apvts.replaceState (tree);
            apvts.state.setProperty ("uiMode", uiMode.load(), nullptr);
        }
        return;
    }

    // factory preset: plain <preset><param id=".." value=".."/></preset>
    for (auto* child : xml.getChildIterator())
    {
        if (! child->hasTagName ("param"))
            continue;
        const auto id = child->getStringAttribute ("id");
        const auto value = child->getDoubleAttribute ("value");
        if (auto* param = apvts.getParameter (id))
        {
            const auto range = param->getNormalisableRange();
            const float normalised = range.convertTo0to1 ((float) value);
            param->setValueNotifyingHost (normalised);
        }
    }
}

void Kusic4ntaresAudioProcessor::loadPreset (const String& name)
{
    // factory first
    for (const auto& p : factoryPresets())
    {
        if (name == p.name)
        {
            for (const auto& kv : p.values)
                if (auto* param = apvts.getParameter (kv.first))
                    param->setValueNotifyingHost (param->getNormalisableRange().convertTo0to1 (kv.second));

            // parameters not mentioned in the preset return to their defaults
            for (int i = 0; i < apvts.state.getNumChildren(); ++i)
            {
                auto child = apvts.state.getChild (i);
                const auto id = child.getProperty ("id").toString();
                if (id.isEmpty())
                    continue;

                bool mentioned = false;
                for (const auto& kv : p.values)
                    if (id == kv.first)
                        mentioned = true;

                if (! mentioned)
                    if (auto* param = apvts.getParameter (id))
                        param->setValueNotifyingHost (param->getDefaultValue());
            }

            currentPreset = name;
            if (onPresetChanged) onPresetChanged();
            return;
        }
    }

    const auto file = getUserPresetDirectory().getChildFile (name + ".xml");
    if (file.existsAsFile())
    {
        if (auto xml = XmlDocument::parse (file))
        {
            applyPresetXml (*xml);
            currentPreset = name;
            if (onPresetChanged) onPresetChanged();
        }
    }
}

void Kusic4ntaresAudioProcessor::loadPresetByIndex (int index)
{
    const auto list = getPresetList();
    if (isPositiveAndBelow (index, list.size()))
        loadPreset (list[index].name);
}

void Kusic4ntaresAudioProcessor::saveUserPreset (const String& name)
{
    if (name.isEmpty())
        return;

    const auto dir = getUserPresetDirectory();
    dir.createDirectory();

    auto state = apvts.copyState();
    state.setProperty ("presetName", name, nullptr);

    if (auto xml = state.createXml())
        xml->writeTo (dir.getChildFile (name + ".xml"));

    currentPreset = name;
    if (onPresetChanged) onPresetChanged();
}

void Kusic4ntaresAudioProcessor::deleteUserPreset (const String& name)
{
    const auto file = getUserPresetDirectory().getChildFile (name + ".xml");
    if (file.existsAsFile())
        file.deleteFile();

    if (currentPreset == name)
        currentPreset = "Custom";

    if (onPresetChanged) onPresetChanged();
}

//==============================================================================
AudioProcessorEditor* Kusic4ntaresAudioProcessor::createEditor()
{
    return new Kusic4ntaresAudioProcessorEditor (*this);
}

//==============================================================================
AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new Kusic4ntaresAudioProcessor();
}
