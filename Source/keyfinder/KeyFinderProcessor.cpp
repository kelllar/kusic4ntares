#include "KeyFinderProcessor.h"
#include "KeyFinderEditor.h"

#include <thread>

using namespace juce;

//==============================================================================
void KeyFinderProcessor::AnalysisState::publishResult (FileResult&& r)
{
    {
        const juce::ScopedLock sl (lock);
        result = std::move (r);
        error.clear();
    }

    progress.store (1.0f);
    mode.store (true);
    running.store (false);
}

void KeyFinderProcessor::AnalysisState::publishError (const juce::String& message)
{
    {
        const juce::ScopedLock sl (lock);
        result = {};
        error = message;
    }

    progress.store (0.0f);
    mode.store (false);
    running.store (false);
}

bool KeyFinderProcessor::AnalysisState::hasError() const
{
    const juce::ScopedLock sl (lock);
    return error.isNotEmpty();
}

void KeyFinderProcessor::AnalysisState::clearError()
{
    const juce::ScopedLock sl (lock);
    error.clear();
}

void KeyFinderProcessor::AnalysisState::run (const juce::File& file)
{
    juce::AudioFormatManager formats;
    formats.registerBasicFormats();

    std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (file));

    if (cancel.load())
        return;

    if (reader == nullptr || reader->lengthInSamples <= 0 || reader->sampleRate < 1000.0)
    {
        publishError ("Could not read this file");
        return;
    }

    const double sampleRate = reader->sampleRate;
    const juce::int64 length = reader->lengthInSamples;
    const int numChannels = juce::jlimit (1, 2, (int) reader->numChannels);

    k4::KeyDetector keyDetector;
    keyDetector.prepare (sampleRate, 2048);
    keyDetector.setAccumulate (true);

    // The same A4 reference the live detector uses, or a file recorded or
    // written at another reference folds onto the wrong pitch classes.
    keyDetector.setReferenceHz (referenceHz.load());

    k4::TempoDetector tempoDetector;
    tempoDetector.prepare (sampleRate);

    juce::AudioBuffer<float> buffer (2, 8192);
    buffer.clear();

    for (juce::int64 pos = 0; pos < length; pos += buffer.getNumSamples())
    {
        if (cancel.load())
            return;

        const int n = (int) juce::jmin<juce::int64> (buffer.getNumSamples(), length - pos);
        buffer.clear();
        reader->read (&buffer, 0, n, pos, true, numChannels > 1);

        const float* channels[2] =
        {
            buffer.getReadPointer (0),
            numChannels > 1 ? buffer.getReadPointer (1) : nullptr
        };

        keyDetector.process (channels, numChannels, n);
        tempoDetector.process (channels, numChannels, n);

        progress.store ((float) juce::jlimit (0.0, 0.99, (double) (pos + n) / (double) length));
    }

    tempoDetector.finish();

    if (cancel.load())
        return;

    FileResult fileResult;
    fileResult.key = keyDetector.getResult();
    fileResult.tempo = tempoDetector.getResult();
    fileResult.fileName = file.getFileName();
    fileResult.lengthSeconds = (double) length / sampleRate;
    fileResult.ready = fileResult.key.ready || fileResult.tempo.ready;

    if (! fileResult.ready)
    {
        publishError ("No clear key or tempo in this file");
        return;
    }

    publishResult (std::move (fileResult));
}

//==============================================================================
class KeyFinderProcessor::LiveWorker : public juce::Thread
{
public:
    explicit LiveWorker (KeyFinderProcessor& o)
        : juce::Thread ("KeyFinder live analysis"), owner (o)
    {
    }

    void run() override
    {
        std::vector<float> block ((size_t) KeyFinderProcessor::liveBlockSize);

        while (! threadShouldExit())
        {
            if (owner.resetRequested.exchange (false))
            {
                owner.detector.reset();
                owner.tempo.reset();
                // Drop anything queued before the reset so the next window
                // starts from clean input.
                owner.liveRead.store (owner.liveWrite.load (std::memory_order_acquire),
                                      std::memory_order_release);
            }

            owner.detector.lockResult (owner.pLock->load() > 0.5f);
            owner.detector.setReferenceHz (owner.pReference->load());

            const juce::uint64 write = owner.liveWrite.load (std::memory_order_acquire);
            const juce::uint64 read  = owner.liveRead.load (std::memory_order_relaxed);
            const int available = (int) juce::jmin<juce::uint64> (write - read,
                                                                  (juce::uint64) KeyFinderProcessor::liveRingSize);

            if (available < 256)
            {
                wait (2);
                continue;
            }

            const int n = juce::jmin (available, KeyFinderProcessor::liveBlockSize);
            for (int i = 0; i < n; ++i)
                block[(size_t) i] = owner.liveRing[(size_t) ((read + (juce::uint64) i)
                                                            & KeyFinderProcessor::liveRingMask)];

            juce::uint64 expected = read;
            owner.liveRead.compare_exchange_strong (expected,
                                                    read + (juce::uint64) n,
                                                    std::memory_order_release);
            const float* channels[1] = { block.data() };
            owner.detector.process (channels, 1, n);
            owner.tempo.process (channels, 1, n);
        }
    }

private:
    KeyFinderProcessor& owner;
};

//==============================================================================
KeyFinderProcessor::KeyFinderProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", AudioChannelSet::stereo(), true)
                          .withOutput ("Output", AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "KEYFINDER", []
      {
          AudioProcessorValueTreeState::ParameterLayout layout;

          layout.add (std::make_unique<AudioParameterChoice> (
              ParameterID { kfid::key, 1 }, "Key",
              [] { StringArray a; for (int i = 0; i < 12; ++i) a.add (k4::notes::nameOf (i)); return a; }(),
              9));

          layout.add (std::make_unique<AudioParameterChoice> (
              ParameterID { kfid::mode, 1 }, "Mode",
              StringArray { "Major", "Minor" }, 1));

          layout.add (std::make_unique<AudioParameterBool> (
              ParameterID { kfid::lock, 1 }, "Lock", false));

          layout.add (std::make_unique<AudioParameterFloat> (
              ParameterID { kfid::reference, 1 }, "Reference",
              NormalisableRange<float> { 415.0f, 466.0f, 0.1f }, 440.0f));

          return layout;
      }())
{
    analysis = std::make_shared<AnalysisState>();

    pKey  = apvts.getRawParameterValue (kfid::key);
    pMode = apvts.getRawParameterValue (kfid::mode);
    pLock = apvts.getRawParameterValue (kfid::lock);
    pReference = apvts.getRawParameterValue (kfid::reference);
    startTimer (100);
}

//==============================================================================
KeyFinderProcessor::~KeyFinderProcessor()
{
    stopFileAnalysis();
    stopLiveWorker();
}

//==============================================================================
void KeyFinderProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    stopLiveWorker();

    detector.prepare (sampleRate, samplesPerBlock);
    detector.setReferenceHz (pReference != nullptr ? pReference->load() : 440.0f);

    tempo.prepare (sampleRate);

    liveRing.assign ((size_t) liveRingSize, 0.0f);
    liveWrite.store (0);
    liveRead.store (0);
    startLiveWorker();
}

void KeyFinderProcessor::releaseResources()
{
    stopLiveWorker();
}

void KeyFinderProcessor::startLiveWorker()
{
    if (liveWorker != nullptr)
        return;

    liveWorker = std::make_unique<LiveWorker> (*this);
    liveWorker->startThread (juce::Thread::Priority::normal);
}

void KeyFinderProcessor::stopLiveWorker()
{
    if (auto* worker = liveWorker.get())
    {
        worker->signalThreadShouldExit();
        worker->waitForThreadToExit (2000);
    }

    liveWorker.reset();
}

void KeyFinderProcessor::pushLiveAudio (const AudioBuffer<float>& buffer)
{
    const int n = buffer.getNumSamples();
    const int numCh = buffer.getNumChannels();
    if (n <= 0 || numCh <= 0 || liveRing.empty())
        return;

    const float* left = buffer.getReadPointer (0);
    const float* right = numCh > 1 ? buffer.getReadPointer (1) : nullptr;

    const juce::uint64 write = liveWrite.load (std::memory_order_relaxed);
    for (int i = 0; i < n; ++i)
    {
        float v = left[i] + (right != nullptr ? right[i] : 0.0f);
        if (numCh > 1)
            v *= 0.5f;

        liveRing[(size_t) ((write + (juce::uint64) i) & liveRingMask)] = v;
    }

    liveWrite.store (write + (juce::uint64) n, std::memory_order_release);

    // If the worker has fallen behind, drop the oldest samples rather than
    // blocking the audio thread.
    const juce::uint64 read = liveRead.load (std::memory_order_acquire);
    if (write + (juce::uint64) n - read > (juce::uint64) liveRingSize)
        liveRead.store (write + (juce::uint64) n - (juce::uint64) liveRingSize,
                       std::memory_order_release);
}

bool KeyFinderProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& in  = layouts.getMainInputChannelSet();
    const auto& out = layouts.getMainOutputChannelSet();
    if (in.isDisabled() || out.isDisabled()) return false;
    if (in.size() != out.size()) return false;
    return in == AudioChannelSet::mono() || in == AudioChannelSet::stereo();
}

void KeyFinderProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer&)
{
    ScopedNoDenormals noDenormals;

    // The audio thread only copies mono samples into the ring. Key and tempo
    // detection (FFT / autocorrelation) runs on LiveWorker.
    pushLiveAudio (buffer);

    // pass-through: KeyFinder is an analyser, it never alters the audio
}

//==============================================================================
float KeyFinderProcessor::getReferenceHz() const
{
    return pReference != nullptr ? pReference->load() : 440.0f;
}

void KeyFinderProcessor::sendKey()
{
    const auto r = getDisplayResult();
    const bool locked = pLock->load() > 0.5f;

    const int key = locked ? (int) pKey->load() : r.root;
    const int mode = locked ? (int) pMode->load() : (r.minor ? 1 : 0);

    if (! locked && ! r.ready)
    {
        transferStatus = "Nothing to send - no key detected yet";
        return;
    }

    k4::keytransfer::Message m;
    k4::keytransfer::Message current;
    if (k4::keytransfer::read (current))
        seqCounter = juce::jmax (seqCounter, current.seq);

    m.seq = ++seqCounter;
    m.key = juce::jlimit (0, 11, key);
    m.scale = mode == 1 ? (int) k4::scales::Minor : (int) k4::scales::Major;
    m.referenceHz = getReferenceHz();
    m.target = "all";

    if (! k4::keytransfer::write (m))
    {
        transferStatus = "Send failed - could not write transfer file";
        return;
    }

    pendingSeq = m.seq;
    sendTime = juce::Time::getCurrentTime();
    transferStatus = "Sending...";
    startTimer (100);
}

void KeyFinderProcessor::timerCallback()
{
    if (pendingSeq <= 0)
    {
        stopTimer();
        return;
    }

    const auto elapsed = juce::Time::getCurrentTime() - sendTime;
    if (elapsed < juce::RelativeTime::milliseconds (700))
        return;

    const int count = k4::keytransfer::countAcknowledgements (pendingSeq);
    transferStatus = count == 0
        ? "No Pitch Correction instance acknowledged"
        : (count == 1 ? "Updated 1 instance" : "Updated " + juce::String (count) + " instances");

    k4::keytransfer::pruneAcknowledgements (pendingSeq);
    pendingSeq = 0;
    stopTimer();
}

//==============================================================================
k4::KeyDetector::Result KeyFinderProcessor::getResult() const
{
    return detector.getResult();
}

k4::KeyDetector::Result KeyFinderProcessor::getDisplayResult() const
{
    if (analysis->mode.load())
    {
        const juce::ScopedLock sl (analysis->lock);
        if (analysis->result.ready)
            return analysis->result.key;
    }
    return detector.getResult();
}

k4::TempoDetector::Result KeyFinderProcessor::getTempo() const
{
    if (analysis->mode.load())
    {
        const juce::ScopedLock sl (analysis->lock);
        if (analysis->result.ready)
            return analysis->result.tempo;
    }
    return tempo.getResult();
}

float KeyFinderProcessor::getDisplayBpm() const
{
    const auto t = getTempo();
    if (! t.ready || t.bpm <= 0.0f)
        return 0.0f;
    return t.bpm * bpmScale.load();
}

void KeyFinderProcessor::setBpmScale (float scale) noexcept
{
    if (scale < 0.55f)        bpmScale.store (0.5f);
    else if (scale < 0.80f)   bpmScale.store (2.0f / 3.0f);
    else if (scale < 1.25f)   bpmScale.store (1.0f);
    else if (scale < 1.75f)   bpmScale.store (1.5f);
    else                      bpmScale.store (2.0f);
}

bool KeyFinderProcessor::hasFileError() const
{
    return analysis->hasError();
}

void KeyFinderProcessor::clearFileError()
{
    analysis->clearError();
}

juce::String KeyFinderProcessor::getSourceName() const
{
    const juce::ScopedLock sl (analysis->lock);

    if (analysis->running.load() && analysis->result.fileName.isNotEmpty())
        return analysis->result.fileName + "  -  analysing";

    if (analysis->mode.load())
        return analysis->result.fileName.isNotEmpty() ? analysis->result.fileName
                                                     : juce::String ("Audio file");

    return analysis->error.isNotEmpty() ? analysis->error : juce::String ("Live input");
}

double KeyFinderProcessor::getFileLengthSeconds() const
{
    const juce::ScopedLock sl (analysis->lock);
    return analysis->result.ready ? analysis->result.lengthSeconds : 0.0;
}

void KeyFinderProcessor::returnToLive()
{
    stopFileAnalysis();
    analysis->mode.store (false);
    analysis->progress.store (0.0f);
    analysis->clearError();
}

void KeyFinderProcessor::resetAnalysis()
{
    stopFileAnalysis();
    analysis->mode.store (false);
    analysis->progress.store (0.0f);
    {
        const juce::ScopedLock sl (analysis->lock);
        analysis->result = {};
        analysis->error.clear();
    }
    resetRequested.store (true);
}

//==============================================================================
void KeyFinderProcessor::analyseFile (const juce::File& file)
{
    stopFileAnalysis();

    // A fresh state for every job: a stuck earlier job keeps publishing into
    // its own (now unreachable) state instead of this one.
    auto fresh = std::make_shared<AnalysisState>();
    fresh->referenceHz.store (getReferenceHz());
    {
        const juce::ScopedLock sl (fresh->lock);
        fresh->result.fileName = file.getFileName();
    }
    fresh->progress.store (0.0f);
    fresh->mode.store (false);
    fresh->running.store (true);

    analysis = fresh;

    // Detached, not owned: a decoder that blocks past the timeout can finish
    // against its own shared state without leaking a Thread object or touching
    // the processor. The state lives exactly as long as the job needs it.
    try
    {
        std::thread ([fresh, file]
        {
            fresh->run (file);
            fresh->finished.store (true, std::memory_order_release);
        }).detach();
    }
    catch (const std::system_error&)
    {
        fresh->publishError ("Could not start file analysis");
    }
}

void KeyFinderProcessor::stopFileAnalysis()
{
    if (analysis != nullptr && analysis->running.load (std::memory_order_acquire))
    {
        analysis->cancel.store (true, std::memory_order_release);

        // Give a normal job time to finish. A pathological blocking read can
        // outlive this; it only owns its shared state, so the message thread
        // is never put at risk.
        for (int i = 0; i < 250 && ! analysis->finished.load (std::memory_order_acquire); ++i)
            juce::Thread::sleep (20);
    }

    // Detach the UI from the finished/stuck job: a late publish into the old
    // state cannot reappear after LIVE or RESET.
    analysis = std::make_shared<AnalysisState>();
}

//==============================================================================
void KeyFinderProcessor::getStateInformation (MemoryBlock& destData)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void KeyFinderProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (ValueTree::fromXml (*xml));
}

//==============================================================================
AudioProcessorEditor* KeyFinderProcessor::createEditor()
{
    return new KeyFinderEditor (*this);
}

//==============================================================================
AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new KeyFinderProcessor();
}
