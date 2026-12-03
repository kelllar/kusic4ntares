// Offscreen renderer for the KeyFinder UI.
#include <JuceHeader.h>
#include "keyfinder/KeyFinderProcessor.h"
#include "keyfinder/KeyFinderEditor.h"

static constexpr double kPi = 3.14159265358979323846;

static int selfTest()
{
    int passed = 0, failed = 0;
    auto check = [&] (bool condition, const char* name, const juce::String& detail = {})
    {
        std::printf ("  %s  %s", condition ? "PASS" : "FAIL", name);
        if (detail.isNotEmpty())
            std::printf ("   [%s]", detail.toRawUTF8());
        std::printf ("\n");
        (condition ? passed : failed)++;
    };

    const auto dir = juce::File::getSpecialLocation (juce::File::tempDirectory);
    auto file = dir.getChildFile ("kusic-keyfinder-selftest.wav");
    auto mono44 = dir.getChildFile ("kusic-keyfinder-mono44.wav");
    auto stereo96 = dir.getChildFile ("kusic-keyfinder-96k.wav");
    auto silent = dir.getChildFile ("kusic-keyfinder-silence.wav");
    auto a415 = dir.getChildFile ("kusic-keyfinder-a415.wav");
    auto junk = dir.getChildFile ("kusic-keyfinder-not-audio.txt");

    for (auto* f : { &file, &mono44, &stereo96, &silent, &a415, &junk })
        f->deleteFile();

    auto writeTrack = [&] (const juce::File& target, int sampleRate, int channels,
                           double bpm, double seconds, bool makeSilent, double tuning = 1.0)
    {
        const double period = 60.0 / bpm;
        const int total = (int) (sampleRate * seconds);

        juce::AudioBuffer<float> buffer (channels, total);
        buffer.clear();

        if (! makeSilent)
        {
            const double freqs[] = { 261.63 * tuning, 329.63 * tuning,
                                     392.00 * tuning, 523.25 * tuning };

            for (int i = 0; i < total; ++i)
            {
                const double t = (double) i / sampleRate;
                double v = 0.0;
                for (double f : freqs)
                    v += std::sin (2.0 * kPi * f * t) * 0.03;

                const double phase = std::fmod (t, period);
                if (phase < 0.10)
                    v += 0.6 * std::sin (2.0 * kPi * 65.406 * tuning * phase) * std::exp (-phase * 28.0);

                for (int ch = 0; ch < channels; ++ch)
                    buffer.setSample (ch, i, (float) v);
            }
        }

        juce::WavAudioFormat wav;
        std::unique_ptr<juce::FileOutputStream> out (target.createOutputStream());
        std::unique_ptr<juce::AudioFormatWriter> writer (
            out != nullptr ? wav.createWriterFor (out.get(), sampleRate, channels, 16, {}, 0)
                           : nullptr);

        if (writer == nullptr)
            return false;

        out.release();
        return writer->writeFromAudioSampleBuffer (buffer, 0, total);
    };

    check (writeTrack (file, 48000, 2, 120.0, 14.0, false), "48 kHz stereo test file written");
    check (writeTrack (mono44, 44100, 1, 120.0, 14.0, false), "44.1 kHz mono test file written");
    check (writeTrack (stereo96, 96000, 2, 120.0, 14.0, false), "96 kHz stereo test file written");
    check (writeTrack (silent, 48000, 2, 120.0, 3.0, true), "silence test file written");
    check (writeTrack (a415, 48000, 2, 120.0, 14.0, false, 415.0 / 440.0),
           "A=415 test file written");
    junk.replaceWithText ("this is not an audio file\n");

    KeyFinderProcessor proc;
    proc.prepareToPlay (48000.0, 512);

    auto runFile = [&] (const juce::File& f)
    {
        proc.resetAnalysis();
        proc.analyseFile (f);
        for (int i = 0; i < 400 && proc.isFileAnalysisRunning(); ++i)
            juce::Thread::sleep (20);
    };

    auto expectKeyAndTempo = [&] (const juce::File& f, const juce::String& label)
    {
        runFile (f);
        const auto result = proc.getDisplayResult();
        check (result.ready && result.root == 0 && ! result.minor,
               (label + " finds C major").toRawUTF8(),
               juce::String (k4::notes::nameOf (result.root))
                   + (result.minor ? " minor" : " major"));

        const float bpm = proc.getDisplayBpm();
        check (std::abs (bpm - 120.0f) <= 4.0f,
               (label + " finds the tempo").toRawUTF8(),
               juce::String (bpm, 1) + " BPM");
    };

    // ---- 48 kHz stereo baseline ------------------------------------------
    runFile (file);
    const auto result = proc.getDisplayResult();
    check (result.ready && result.root == 0 && ! result.minor,
           "file analysis finds C major",
           juce::String (k4::notes::nameOf (result.root))
               + (result.minor ? " minor" : " major"));

    const float detected = proc.getDisplayBpm();
    check (std::abs (detected - 120.0f) <= 4.0f, "file analysis finds the tempo",
           juce::String (detected, 1) + " BPM");

    check (proc.isFileMode(), "file result takes over the display");
    check (proc.getSourceName().contains ("kusic-keyfinder-selftest"),
           "source name is shown", proc.getSourceName());

    proc.setBpmScale (2.0f);
    check (std::abs (proc.getDisplayBpm() - detected * 2.0f) < 0.01f,
           "2x tempo correction works");
    proc.setBpmScale (1.5f);
    check (std::abs (proc.getDisplayBpm() - detected * 1.5f) < 0.01f,
           "1.5x tempo correction works");
    proc.setBpmScale (0.5f);
    check (std::abs (proc.getDisplayBpm() - detected * 0.5f) < 0.01f,
           "1/2 tempo correction works");
    proc.setBpmScale (1.0f);

    proc.returnToLive();
    check (! proc.isFileMode(), "LIVE returns to the input");

    // ---- live worker path ------------------------------------------------
    {
        const int liveRate = 48000;
        const double period = 0.5;   // 120 BPM
        const double freqs[] = { 261.63, 329.63, 392.00, 523.25 };
        juce::AudioBuffer<float> live (2, 512);
        juce::MidiBuffer midi;

        for (int blk = 0; blk < (4 * liveRate) / 512; ++blk)
        {
            for (int i = 0; i < 512; ++i)
            {
                const double t = (double) (blk * 512 + i) / (double) liveRate;
                double v = 0.0;
                for (double f : freqs)
                    v += std::sin (2.0 * kPi * f * t) * 0.03;

                const double phase = std::fmod (t, period);
                if (phase < 0.10)
                    v += 0.6 * std::sin (2.0 * kPi * 65.406 * phase) * std::exp (-phase * 28.0);

                live.setSample (0, i, (float) v);
                live.setSample (1, i, (float) v);
            }

            proc.processBlock (live, midi);
        }

        for (int i = 0; i < 150; ++i)
        {
            const auto r = proc.getDisplayResult();
            if (r.ready && proc.getTempo().ready)
                break;
            juce::Thread::sleep (20);
        }

        const auto liveResult = proc.getDisplayResult();
        check (liveResult.ready && liveResult.root == 0 && ! liveResult.minor,
               "live worker finds C major",
               juce::String (k4::notes::nameOf (liveResult.root))
                   + (liveResult.minor ? " minor" : " major"));

        const float liveBpm = proc.getDisplayBpm();
        check (std::abs (liveBpm - 120.0f) <= 4.0f, "live worker finds the tempo",
               juce::String (liveBpm, 1) + " BPM");
    }

    // ---- other sample rates / channel counts -----------------------------
    expectKeyAndTempo (mono44, "44.1 kHz mono");
    expectKeyAndTempo (stereo96, "96 kHz stereo");

    // ---- a file recorded at A=415 ----------------------------------------
    // The offline detector has to fold against the same reference the live one
    // uses, or C major written at 415 comes back a semitone out (B major).
    if (auto* ref = proc.apvts.getParameter (kfid::reference))
        ref->setValueNotifyingHost (ref->getNormalisableRange().convertTo0to1 (415.0f));

    runFile (a415);
    {
        const auto r = proc.getDisplayResult();
        check (r.ready && r.root == 0 && ! r.minor,
               "an A=415 file is folded against the 415 reference",
               juce::String (k4::notes::nameOf (r.root)) + (r.minor ? " minor" : " major"));
    }

    if (auto* ref = proc.apvts.getParameter (kfid::reference))
        ref->setValueNotifyingHost (ref->getNormalisableRange().convertTo0to1 (440.0f));

    // ---- failure paths ----------------------------------------------------
    runFile (silent);
    check (! proc.isFileMode(), "silence does not take over the display");
    check (proc.getSourceName().contains ("No clear"), "silence reports no result",
           proc.getSourceName());

    runFile (junk);
    check (! proc.isFileMode(), "an unsupported file does not take over");
    check (proc.getSourceName().contains ("Could not read"), "unsupported file is reported",
           proc.getSourceName());

    for (auto* f : { &file, &mono44, &stereo96, &silent, &a415, &junk })
        f->deleteFile();

    // ---- editor: a manual key override must survive LOCK ------------------
    {
        KeyFinderProcessor uiProc;
        uiProc.prepareToPlay (48000.0, 512);

        juce::AudioBuffer<float> b (2, 512);
        juce::MidiBuffer midi;
        const double freqs[] = { 261.63, 329.63, 392.00, 523.25 };

        for (int blk = 0; blk < 400; ++blk)   // ~4 s of C major
        {
            for (int i = 0; i < 512; ++i)
            {
                const double t = (double) (blk * 512 + i) / 48000.0;
                double v = 0.0;
                for (double f : freqs)
                    v += std::sin (2.0 * kPi * f * t) * 0.22;
                b.setSample (0, i, (float) v);
                b.setSample (1, i, (float) v);
            }
            uiProc.processBlock (b, midi);
        }

        // Analysis is asynchronous now: wait for the worker, not the audio.
        for (int i = 0; i < 150 && ! uiProc.getDisplayResult().ready; ++i)
            juce::Thread::sleep (20);

        check (uiProc.getDisplayResult().ready, "editor test material is detected");

        KeyFinderEditor uiEd (uiProc);
        uiEd.setSize (560, 620);

        juce::ComboBox* keyCombo = nullptr;
        for (auto* child : uiEd.getChildren())
            if (auto* cb = dynamic_cast<juce::ComboBox*> (child))
                if (cb->getNumItems() == 12)
                    keyCombo = cb;

        check (keyCombo != nullptr, "the key combo is present");

        if (keyCombo != nullptr)
        {
            keyCombo->setSelectedId (6, juce::sendNotificationSync);   // F major
            const float lock = uiProc.apvts.getRawParameterValue (kfid::lock)->load();
            const float key  = uiProc.apvts.getRawParameterValue (kfid::key)->load();

            check (lock > 0.5f, "a manual key change engages LOCK");
            check (std::abs (key - 5.0f) < 0.01f,
                   "LOCK does not revert the manual key to the detected one",
                   juce::String (k4::notes::nameOf ((int) std::lround (key))));
        }
    }

    std::printf ("\n%d passed, %d failed\n", passed, failed);
    return failed == 0 ? 0 : 1;
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;

    if (argc > 1 && juce::String (argv[1]) == "--selftest")
        return selfTest();

    const juce::File out = juce::File::getCurrentWorkingDirectory()
        .getChildFile (argc > 1 ? argv[1] : "keyfinder.png");
    const int w = argc > 2 ? juce::String (argv[2]).getIntValue() : 560;
    const int h = argc > 3 ? juce::String (argv[3]).getIntValue() : 620;

    KeyFinderProcessor proc;
    proc.prepareToPlay (48000.0, 512);

    // feed a C major chord over a 124 BPM kick so the display has a real key
    // and a real tempo to show
    {
        juce::AudioBuffer<float> b (2, 512);
        juce::MidiBuffer m;
        const double freqs[] = { 261.63, 329.63, 392.00, 523.25 };
        const double period = 60.0 / 124.0;

        for (int blk = 0; blk < 1150; ++blk)
        {
            for (int i = 0; i < 512; ++i)
            {
                const double t = (double) (blk * 512 + i) / 48000.0;
                double v = 0.0;
                for (double f : freqs)
                    v += std::sin (2.0 * kPi * f * t);

                const double phase = std::fmod (t, period);
                if (phase < 0.08)
                {
                    v += 0.55 * std::sin (2.0 * kPi * 58.0 * phase) * std::exp (-phase * 34.0);
                    v += 0.30 * std::sin (2.0 * kPi * 2100.0 * phase) * std::exp (-phase * 150.0);
                }

                const float s = (float) (v * 0.06);
                b.setSample (0, i, s);
                b.setSample (1, i, s);
            }
            proc.processBlock (b, m);
        }
    }

    juce::File analyseFile;
    if (argc > 4)
        analyseFile = juce::File (argv[4]);

    if (analyseFile.existsAsFile())
        proc.analyseFile (analyseFile);

    KeyFinderEditor editor (proc);
    editor.setSize (w, h);
    editor.addToDesktop (0);
    editor.setVisible (true);

    struct Stopper : juce::Timer
    {
        void timerCallback() override { juce::MessageManager::getInstance()->stopDispatchLoop(); }
    };
    Stopper stopper;
    stopper.startTimer (analyseFile.existsAsFile() ? 2000 : 700);
    juce::MessageManager::getInstance()->runDispatchLoop();
    stopper.stopTimer();

    auto image = editor.createComponentSnapshot (editor.getLocalBounds(), true, 1.0f);
    out.deleteFile();
    if (auto stream = std::unique_ptr<juce::FileOutputStream> (out.createOutputStream()))
    {
        juce::PNGImageFormat png;
        png.writeImageToStream (image, *stream);
        stream->flush();
        std::printf ("wrote %s\n", out.getFullPathName().toRawUTF8());
    }
    editor.removeFromDesktop();
    return 0;
}
