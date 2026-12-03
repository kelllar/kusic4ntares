#include "KeyFinderProcessor.h"
#include "KeyFinderEditor.h"

using namespace juce;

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
    pKey  = apvts.getRawParameterValue (kfid::key);
    pMode = apvts.getRawParameterValue (kfid::mode);
    pLock = apvts.getRawParameterValue (kfid::lock);
    pReference = apvts.getRawParameterValue (kfid::reference);
    startTimer (100);
}

//==============================================================================
void KeyFinderProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    detector.prepare (sampleRate, samplesPerBlock);
    detector.setReferenceHz (pReference != nullptr ? pReference->load() : 440.0f);
}

void KeyFinderProcessor::releaseResources() {}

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

    if (resetRequested.exchange (false))
        detector.reset();

    detector.lockResult (pLock->load() > 0.5f);
    detector.setReferenceHz (pReference->load());

    const int numCh = buffer.getNumChannels();
    const float* channels[2] = { nullptr, nullptr };
    for (int ch = 0; ch < numCh && ch < 2; ++ch)
        channels[ch] = buffer.getReadPointer (ch);

    detector.process (channels, jmin (2, numCh), buffer.getNumSamples());

    // pass-through: KeyFinder is an analyser, it never alters the audio
}

//==============================================================================
float KeyFinderProcessor::getReferenceHz() const
{
    return pReference != nullptr ? pReference->load() : 440.0f;
}

void KeyFinderProcessor::sendKey()
{
    const auto r = detector.getResult();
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

void KeyFinderProcessor::resetAnalysis()
{
    resetRequested.store (true);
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
