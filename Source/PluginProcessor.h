#pragma once

#include <JuceHeader.h>
#include <atomic>

#include "dsp/TuningEngine.h"
#include "KeyTransfer.h"
#include "dsp/KeyDetector.h"

//==============================================================================
namespace pid
{
    inline constexpr const char* retune            = "retune";
    inline constexpr const char* tuneMode          = "tuneMode";
    inline constexpr const char* humanize          = "humanize";
    inline constexpr const char* flex              = "flex";
    inline constexpr const char* strength          = "strength";
    inline constexpr const char* tracking          = "tracking";
    inline constexpr const char* vibratoPreserve   = "vibratoPreserve";
    inline constexpr const char* vibratoAmount     = "vibratoAmount";
    inline constexpr const char* vibratoThreshold  = "vibratoThreshold";
    inline constexpr const char* transpose         = "transpose";
    inline constexpr const char* formant           = "formant";
    inline constexpr const char* formantAmount     = "formantAmount";
    inline constexpr const char* formantOn         = "formantOn";
    inline constexpr const char* key               = "key";
    inline constexpr const char* scale             = "scale";
    inline constexpr const char* customMask        = "customMask";
    inline constexpr const char* bypassMask        = "bypassMask";
    inline constexpr const char* range             = "range";
    inline constexpr const char* midiMode          = "midiMode";
    inline constexpr const char* vibFxOn           = "vibFxOn";
    inline constexpr const char* vibFxRate         = "vibFxRate";
    inline constexpr const char* vibFxDepth        = "vibFxDepth";
    inline constexpr const char* vibFxShape        = "vibFxShape";
    inline constexpr const char* vibFxDelay        = "vibFxDelay";
    inline constexpr const char* vibFxAttack       = "vibFxAttack";
    inline constexpr const char* mix               = "mix";
    inline constexpr const char* output            = "output";
    inline constexpr const char* bypass            = "bypass";
    inline constexpr const char* modernMode        = "modernMode";
    inline constexpr const char* latencyMode       = "latencyMode";
    inline constexpr const char* formantLink       = "formantLink";
    inline constexpr const char* vibFxVariation    = "vibFxVariation";
    inline constexpr const char* inputGain          = "inputGain";
    inline constexpr const char* referenceHz        = "referenceHz";
    inline constexpr const char* customMinHz        = "customMinHz";
    inline constexpr const char* customMaxHz        = "customMaxHz";
    inline constexpr const char* vibFxAmpDepth      = "vibFxAmpDepth";
    inline constexpr const char* vibFxTimbreDepth   = "vibFxTimbreDepth";
    inline constexpr const char* forcedNote         = "forcedNote";
    inline constexpr const char* octaveSync         = "octaveSync";
    inline constexpr const char* nm0 = "nm0";
    inline constexpr const char* nm1 = "nm1";
    inline constexpr const char* nm2 = "nm2";
    inline constexpr const char* nm3 = "nm3";
    inline constexpr const char* nm4 = "nm4";
    inline constexpr const char* harmonyOn = "harmonyOn";
    inline constexpr const char* harmonyVoices = "harmonyVoices";
    inline constexpr const char* harmony1 = "harmony1";
    inline constexpr const char* harmony2 = "harmony2";
    inline constexpr const char* harmonyLevel = "harmonyLevel";
    inline constexpr const char* metaSpeed = "metaSpeed";
    inline constexpr const char* metaAmount = "metaAmount";
    inline constexpr const char* metaSustain = "metaSustain";
    inline constexpr const char* noteStabilizer = "noteStabilizer";
    inline constexpr const char* lowLatency = "lowLatency";
}

//==============================================================================
/** One point of pitch history for the display. */
struct ScopePoint
{
    float detectedMidi = 0.0f;
    float outputMidi   = 0.0f;
    float confidence   = 0.0f;
    bool  voiced       = false;
};

//==============================================================================
class Kusic4ntaresAudioProcessor : public juce::AudioProcessor,
                                   private juce::AsyncUpdater,
                                   private juce::Timer
{
public:
    Kusic4ntaresAudioProcessor();
    ~Kusic4ntaresAudioProcessor() override;

    //==========================================================================
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Kusic Auto-Tune Suite"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override
    {
        // The grain window plus the Note Stabilizer delay, plus one block of
        // grains the engine may still be holding.
        const int latency = juce::jmax (getLatencySamples(),
                                        engine.getLatencySamples() + nsDelaySamples);
        return ((double) latency + (double) currentBlockSize)
                   / juce::jmax (1.0, currentSampleRate);
    }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    //==========================================================================
    juce::AudioProcessorValueTreeState apvts;

    k4::TuningEngine& getEngine() noexcept { return engine; }

    /** The Meta editor uses its own speed/amount/sustain parameters; the
        Artist/Pro Meta DSP mode keeps using retune/strength/humanize. */
    void setMetaEditorActive (bool active) noexcept { metaEditorActive.store (active); }
    bool isMetaEditorActive() const noexcept { return metaEditorActive.load(); }

    /** The interface mode is UI state, but it must survive A/B, preset loads and
        save/reload. It is mirrored here so those operations cannot desync it. */
    void setUiMode (int mode) noexcept { uiMode.store (juce::jlimit (0, 2, mode)); }
    int getUiMode() const noexcept { return uiMode.load(); }

    /** Applies a pending latency/range change immediately (self-test hook). */
    void flushAsyncForTest() { handleAsyncUpdate(); }
    const k4::TuningSettings& getSettings() const noexcept { return currentSettings; }

    /** Reads the pitch history. Returns the number of valid points copied. */
    int readScope (ScopePoint* dest, int maxPoints) const;
    k4::EngineTelemetry getTelemetry() const { return engine.getTelemetry(); }

    //==========================================================================
    // presets
    struct PresetInfo { juce::String name; juce::String category; };
    juce::Array<PresetInfo> getPresetList() const;
    void loadPreset (const juce::String& name);
    void loadPresetByIndex (int index);
    juce::String getCurrentPresetName() const { return currentPreset; }
    void saveUserPreset (const juce::String& name);
    void deleteUserPreset (const juce::String& name);
    bool isUserPreset (const juce::String& name) const;
    int getCurrentPresetIndex() const;

    std::function<void()> onPresetChanged;

    // ---- A/B compare -----------------------------------------------------
    void toggleAB();
    int  getActiveSlot() const noexcept { return activeSlot; }

    // ---- reset -----------------------------------------------------------
    void resetAllParameters();

    // ---- 78-note mask (5 x 16 bits, exact in float) ----------------------
    std::uint32_t getNoteMaskWord (int index) const;
    bool isNoteAllowed (int midiNote) const;
    bool isNoteExplicit() const;
    void resetNotesToScale();
    void toggleNote (int midiNote, bool octaveSync);
    void setNoteAllowed (int midiNote, bool allowed);
    bool isPitchClassAllowed (int pitchClass) const;

    // ---- learn scale from the incoming audio ----------------------------
    void learnScale();
    bool isLearningScale() const noexcept { return learning.load(); }
    int  learnedKey() const noexcept { return learnedKeyValue.load(); }
    int  learnedScale() const noexcept { return learnedScaleValue.load(); }
    void stopLearningScale() noexcept { learning.store (false); }
    void setForcedNote (int midiNote);

    // ---- graph mode ------------------------------------------------------
    void addCurvePoint (float midiCents);
    void clearCurve();

    // ---- key transfer ----------------------------------------------------
    void applyKeyTransfer (int key, int scale, float referenceHz);
    void pollKeyTransfer();
    const juce::String& getInstanceId() const noexcept { return instanceId; }
    int getAppliedTransferCount() const noexcept { return appliedTransfers; }
    void requestRangeRefresh() { triggerAsyncUpdate(); }

    // ---- vocal range auto-detect ----------------------------------------
    void startRangeAutoDetect();
    /** Returns the recommended range index, or -1 if not enough material. */
    int finishRangeAutoDetect();
    bool isRangeAutoDetecting() const noexcept { return autoDetectActive.load(); }


    static juce::File getUserPresetDirectory();
    static juce::File getFavouritesFile();

    bool isFavourite (const juce::String& name) const;
    void toggleFavourite (const juce::String& name);
    juce::StringArray getFavourites() const;

private:
    void handleAsyncUpdate() override;
    void buildSettingsFromParameters();
    void publishLatency();
    bool stabilizerActive() const;
    void pushScope (const k4::EngineTelemetry& t);
    void applyPresetXml (const juce::XmlElement& xml);

    k4::TuningEngine engine;
    k4::TuningSettings currentSettings;

    double currentSampleRate = 48000.0;
    int    currentBlockSize = 512;
    int    preparedRange = k4::ranges::Tenor;
    int    preparedLatencyMode = k4::latencyModes::Live;
    float  preparedCustomMin = 70.0f;
    float  preparedCustomMax = 900.0f;
    std::atomic<int> requestedRange { k4::ranges::Tenor };
    std::atomic<int> requestedLatencyMode { k4::latencyModes::Live };

    // dry signal delay for the mix control
    juce::AudioBuffer<float> dryBuffer;
    juce::AudioBuffer<float> dryOut;
    int dryWrite = 0;
    float smoothMix = 1.0f;
    float smoothGain = 1.0f;
    float smoothInput = 1.0f;
    std::atomic<bool> presetChangedPending { false };
    std::atomic<bool> reconfiguring { false };
    std::atomic<bool> metaEditorActive { false };
    std::atomic<int>  uiMode { 1 };
    std::atomic<int>  requestedLatency { 0 };

    // Note Stabilizer adds a real 280 ms delay, reported to the host.
    juce::AudioBuffer<float> nsBuffer;
    int  nsWrite = 0;
    int  nsDelaySamples = 0;
    bool nsActive = false;

    std::atomic<bool>  autoDetectActive { false };
    std::atomic<float> autoDetectMinHz { 1.0e9f };
    std::atomic<float> autoDetectMaxHz { 0.0f };
    std::atomic<int>   autoDetectFrames { 0 };

    // pitch history (each field atomic: the UI reads while audio writes)
    struct ScopeSlot
    {
        std::atomic<float> detectedMidi { 0.0f };
        std::atomic<float> outputMidi   { 0.0f };
        std::atomic<float> confidence   { 0.0f };
        std::atomic<bool>  voiced       { false };
    };

    static constexpr int scopeCapacity = 1024;
    ScopeSlot scopeData[scopeCapacity];
    std::atomic<int> scopeCounter { 0 };

    juce::String currentPreset { "Natural Vocal" };
    juce::ValueTree abSlots[2];
    int activeSlot = 0;

    k4::KeyDetector keyDetector;
    std::atomic<bool> learning { false };
    std::atomic<int> learnedKeyValue { -1 };
    std::atomic<int> learnedScaleValue { -1 };
    int64_t learnSamples = 0;
    double learnRate = 48000.0;

    juce::String instanceId;
    juce::int64 lastTransferSeq = 0;
    int appliedTransfers = 0;
    void timerCallback() override;

    std::atomic<float>* pRetune = nullptr;
    std::atomic<float>* pHumanize = nullptr;
    std::atomic<float>* pFlex = nullptr;
    std::atomic<float>* pStrength = nullptr;
    std::atomic<float>* pTracking = nullptr;
    std::atomic<float>* pVibPreserve = nullptr;
    std::atomic<float>* pVibAmount = nullptr;
    std::atomic<float>* pVibThreshold = nullptr;
    std::atomic<float>* pMetaSpeed = nullptr;
    std::atomic<float>* pMetaAmount = nullptr;
    std::atomic<float>* pMetaSustain = nullptr;
    std::atomic<float>* pNoteStabilizer = nullptr;
    std::atomic<float>* pLowLatency = nullptr;
    std::atomic<float>* pTranspose = nullptr;
    std::atomic<float>* pFormant = nullptr;
    std::atomic<float>* pFormantAmount = nullptr;
    std::atomic<float>* pKey = nullptr;
    std::atomic<float>* pScale = nullptr;
    std::atomic<float>* pCustomMask = nullptr;
    std::atomic<float>* pBypassMask = nullptr;
    std::atomic<float>* pFormantOn = nullptr;
    std::atomic<float>* pTuneMode = nullptr;
    std::atomic<float>* pRange = nullptr;
    std::atomic<float>* pMidiMode = nullptr;
    std::atomic<float>* pVibFxOn = nullptr;
    std::atomic<float>* pVibFxRate = nullptr;
    std::atomic<float>* pVibFxDepth = nullptr;
    std::atomic<float>* pVibFxShape = nullptr;
    std::atomic<float>* pVibFxDelay = nullptr;
    std::atomic<float>* pVibFxAttack = nullptr;
    std::atomic<float>* pMix = nullptr;
    std::atomic<float>* pOutput = nullptr;
    std::atomic<float>* pBypass = nullptr;
    std::atomic<float>* pModernMode = nullptr;
    std::atomic<float>* pLatencyMode = nullptr;
    std::atomic<float>* pFormantLink = nullptr;
    std::atomic<float>* pVibFxVariation = nullptr;
    std::atomic<float>* pInputGain = nullptr;
    std::atomic<float>* pReferenceHz = nullptr;
    std::atomic<float>* pCustomMinHz = nullptr;
    std::atomic<float>* pCustomMaxHz = nullptr;
    std::atomic<float>* pVibFxAmp = nullptr;
    std::atomic<float>* pVibFxTimbre = nullptr;
    std::atomic<float>* pForcedNote = nullptr;
    std::atomic<float>* pOctaveSync = nullptr;
    std::atomic<float>* pNoteMask[5] = {};
    std::atomic<float>* pHarmonyOn = nullptr;
    std::atomic<float>* pHarmonyVoices = nullptr;
    std::atomic<float>* pHarmony1 = nullptr;
    std::atomic<float>* pHarmony2 = nullptr;
    std::atomic<float>* pHarmonyLevel = nullptr;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Kusic4ntaresAudioProcessor)
};
