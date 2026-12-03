#pragma once

#include <JuceHeader.h>
#include "dsp/KeyDetector.h"
#include "dsp/TempoDetector.h"
#include "dsp/ScaleTable.h"
#include "KeyTransfer.h"

//==============================================================================
namespace kfid
{
    inline constexpr const char* key  = "key";
    inline constexpr const char* mode = "mode";
    inline constexpr const char* lock = "lock";
    inline constexpr const char* reference = "reference";
}

//==============================================================================
/** Kusic KeyFinder.

    Analyses the incoming audio and reports the most likely key, with a
    confidence score and a chromagram. Audio passes through unchanged so the
    plug-in can sit anywhere in the chain.
*/
class KeyFinderProcessor : public juce::AudioProcessor,
                            private juce::Timer
{
public:
    KeyFinderProcessor();
    ~KeyFinderProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Kusic KeyFinder"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    k4::KeyDetector::Result getResult() const;
    k4::KeyDetector::Result getDisplayResult() const;
    k4::TempoDetector::Result getTempo() const;
    float getDisplayBpm() const;

    /** Manual tempo correction: 0.5, 1.0 or 2.0. */
    void setBpmScale (float scale) noexcept;
    float getBpmScale() const noexcept { return bpmScale.load(); }

    /** Analyse an audio file in the background. Replaces any current file job. */
    void analyseFile (const juce::File& file);
    void stopFileAnalysis();
    bool isFileAnalysisRunning() const { return analysis->running.load(); }
    float getFileProgress() const { return analysis->progress.load(); }
    bool isFileMode() const { return analysis->mode.load(); }
    bool hasFileError() const;
    void clearFileError();
    juce::String getSourceName() const;
    double getFileLengthSeconds() const;
    void returnToLive();

    void resetAnalysis();

    /** Broadcast the current key/scale/reference to every Pitch Correction. */
    void sendKey();
    juce::String getTransferStatus() const { return transferStatus; }
    float getReferenceHz() const;

    juce::AudioProcessorValueTreeState apvts;

private:
    struct FileResult
    {
        k4::KeyDetector::Result key;
        k4::TempoDetector::Result tempo;
        juce::String fileName;
        double lengthSeconds = 0.0;
        bool ready = false;
    };

    /** Everything a file job shares with the processor.

        It lives in a shared_ptr owned by both sides, so a job that outlives a
        stop request can never touch a destroyed processor, a freed file lock
        or a replaced result. */
    struct AnalysisState
    {
        juce::CriticalSection lock;
        FileResult result;
        juce::String error;

        std::atomic<bool> running { false };
        std::atomic<bool> mode { false };
        std::atomic<float> progress { 0.0f };
        std::atomic<float> referenceHz { 440.0f };
        std::atomic<bool> cancel { false };
        std::atomic<bool> finished { false };

        void run (const juce::File& file);
        void publishResult (FileResult&& r);
        void publishError (const juce::String& message);
        bool hasError() const;
        void clearError();
    };

    class LiveWorker;

    k4::KeyDetector detector;
    k4::TempoDetector tempo;

    std::atomic<bool> resetRequested { false };
    std::atomic<float> bpmScale { 1.0f };

    // Live analysis runs on a worker fed by this single-producer ring, so the
    // audio callback only copies mono samples and never runs an FFT.
    static constexpr int liveRingSize = 1 << 18;   // ~5.5 s at 48 kHz
    static constexpr int liveRingMask = liveRingSize - 1;
    static constexpr int liveBlockSize = 2048;
    std::vector<float> liveRing;
    std::atomic<juce::uint64> liveWrite { 0 }, liveRead { 0 };
    std::unique_ptr<juce::Thread> liveWorker;

    void startLiveWorker();
    void stopLiveWorker();
    void pushLiveAudio (const juce::AudioBuffer<float>&);

    std::shared_ptr<AnalysisState> analysis;

    std::atomic<float>* pKey = nullptr;
    std::atomic<float>* pMode = nullptr;
    std::atomic<float>* pLock = nullptr;
    std::atomic<float>* pReference = nullptr;

    juce::int64 seqCounter = 0;
    juce::int64 pendingSeq = 0;
    juce::Time sendTime;
    juce::String transferStatus { "Ready" };
    void timerCallback() override;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (KeyFinderProcessor)
};
