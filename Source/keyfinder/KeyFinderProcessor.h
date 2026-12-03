#pragma once

#include <JuceHeader.h>
#include "dsp/KeyDetector.h"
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
/** REA Tech KeyFinder.

    Analyses the incoming audio and reports the most likely key, with a
    confidence score and a chromagram. Audio passes through unchanged so the
    plug-in can sit anywhere in the chain.
*/
class KeyFinderProcessor : public juce::AudioProcessor,
                            private juce::Timer
{
public:
    KeyFinderProcessor();
    ~KeyFinderProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "REA Tech KeyFinder"; }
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
    void resetAnalysis();

    /** Broadcast the current key/scale/reference to every Pitch Correction. */
    void sendKey();
    juce::String getTransferStatus() const { return transferStatus; }
    float getReferenceHz() const;

    juce::AudioProcessorValueTreeState apvts;

private:
    k4::KeyDetector detector;
    std::atomic<bool> resetRequested { false };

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
