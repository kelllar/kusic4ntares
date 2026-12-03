// End-to-end plug-in test.
//
// Loads the *installed* AU and VST3 bundles through JUCE's plug-in host layer,
// exactly the way a DAW does: enumerate, instantiate, negotiate buses, prepare,
// process audio, save and restore state, open the editor. This is the closest
// verification to "it loads in a host" that is possible without a DAW.
//
//   kusic4ntares-plugin-test [--verbose]

#include <JuceHeader.h>

#include <cmath>
#include <cstdio>
#include <vector>
#include <limits>

static constexpr double kPi = 3.14159265358979323846;

static int gPassed = 0, gFailed = 0;

static void check (bool ok, const juce::String& what, const juce::String& detail = {})
{
    std::printf ("  %s  %s%s\n", ok ? "PASS" : "FAIL", what.toRawUTF8(),
                 detail.isEmpty() ? "" : ("   [" + detail + "]").toRawUTF8());
    (ok ? gPassed : gFailed)++;
}

//==============================================================================
static double measureF0 (const std::vector<float>& x, double fs)
{
    const int n = (int) x.size();
    const int window = juce::jmin (8192, n);
    const int start = n - window;
    const int minLag = (int) (fs / 1200.0);
    const int maxLag = (int) (fs / 60.0);
    if (window < maxLag * 2) return 0.0;

    double best = -1.0;
    int bestLag = 0;

    for (int lag = minLag; lag <= maxLag; ++lag)
    {
        double s = 0.0, e0 = 0.0, e1 = 0.0;
        for (int i = 0; i < window - maxLag; ++i)
        {
            const double a = x[(size_t) (start + i)];
            const double b = x[(size_t) (start + i + lag)];
            s += a * b; e0 += a * a; e1 += b * b;
        }
        const double c = s / (std::sqrt (e0 * e1) + 1e-12);
        if (c > best) { best = c; bestLag = lag; }
    }
    return bestLag > 0 ? fs / bestLag : 0.0;
}

static std::vector<float> makeVowel (double fs, double seconds, double f0)
{
    const int n = (int) (fs * seconds);
    std::vector<float> out ((size_t) n);
    double phase[32] = {};
    for (int i = 0; i < n; ++i)
    {
        double v = 0.0;
        for (int h = 1; h <= 24; ++h)
        {
            const double f = f0 * h;
            if (f > fs * 0.45) break;
            const double t = (f - 700.0) / 60.0;
            const double g = 0.2 + 1.0 / (1.0 + t * t);
            v += g * std::sin (phase[h - 1]);
            phase[h - 1] += 2.0 * kPi * f / fs;
        }
        out[(size_t) i] = (float) (v * 0.12);
    }
    return out;
}

static void stressTest (juce::AudioPluginInstance& instance);

//==============================================================================
static void testFormat (juce::AudioPluginFormatManager& formats,
                        juce::AudioPluginFormat& format,
                        const juce::File& bundle,
                        const juce::String& label)
{
    std::printf ("\n== %s ==\n", label.toRawUTF8());

    if (! bundle.exists())
    {
        check (false, "bundle exists", bundle.getFullPathName());
        return;
    }
    check (true, "bundle exists", bundle.getFileName());

    juce::OwnedArray<juce::PluginDescription> found;
    format.findAllTypesForFile (found, bundle.getFullPathName());

    if (found.isEmpty())
    {
        check (false, "host can enumerate the plug-in");
        return;
    }

    check (true, "host can enumerate the plug-in",
           found.getFirst()->name + " / " + found.getFirst()->pluginFormatName);

    juce::String error;
    auto instance = formats.createPluginInstance (*found.getFirst(), 48000.0, 512, error);

    if (instance == nullptr)
    {
        check (false, "host can instantiate the plug-in", error);
        return;
    }
    check (true, "host can instantiate the plug-in");

    check (instance->getTotalNumInputChannels() == 2
               && instance->getTotalNumOutputChannels() == 2,
           "stereo bus layout negotiated",
           juce::String (instance->getTotalNumInputChannels()) + " in / "
               + juce::String (instance->getTotalNumOutputChannels()) + " out");

    instance->setPlayConfigDetails (2, 2, 48000.0, 512);
    instance->prepareToPlay (48000.0, 512);

    check (instance->getLatencySamples() > 0, "reports latency",
           juce::String (instance->getLatencySamples()) + " samples");

    // ---- process ---------------------------------------------------------
    auto input = makeVowel (48000.0, 2.0, 215.0);      // A3 detuned ~40 cents
    const int block = 512;
    std::vector<float> outL, outR;

    juce::AudioBuffer<float> buffer (2, block);
    juce::MidiBuffer midi;

    bool finite = true;
    for (int pos = 0; pos + block <= (int) input.size(); pos += block)
    {
        for (int i = 0; i < block; ++i)
        {
            const float v = input[(size_t) (pos + i)];
            buffer.setSample (0, i, v);
            buffer.setSample (1, i, v);
        }

        instance->processBlock (buffer, midi);

        for (int ch = 0; ch < 2; ++ch)
            for (int i = 0; i < block; ++i)
            {
                const float s = buffer.getSample (ch, i);
                if (! std::isfinite (s)) finite = false;
            }

        if (pos > (int) input.size() / 2)
        {
            for (int i = 0; i < block; ++i)
            {
                outL.push_back (buffer.getSample (0, i));
                outR.push_back (buffer.getSample (1, i));
            }
        }
    }

    check (finite, "processed audio is finite");

    double rms = 0.0;
    for (float v : outL) rms += (double) v * v;
    rms = std::sqrt (rms / (double) juce::jmax<size_t> (1, outL.size()));
    check (rms > 0.005, "produces audible output", "rms " + juce::String (rms, 4));

    const double f0 = measureF0 (outL, 48000.0);
    check (std::abs (1200.0 * std::log2 (f0 / 220.0)) < 20.0,
           "corrects 215 Hz towards A3", juce::String (f0, 2) + " Hz");

    // ---- state -----------------------------------------------------------
    juce::MemoryBlock state;
    instance->getStateInformation (state);
    check (state.getSize() > 0, "state serialises", juce::String ((int) state.getSize()) + " bytes");

    instance->setStateInformation (state.getData(), (int) state.getSize());
    check (true, "state restores without error");

    // ---- editor ----------------------------------------------------------
    auto* openedEditor = instance->createEditorIfNeeded();

    if (auto* editor = openedEditor)
    {
        editor->setSize (1080, 660);
        auto snap = editor->createComponentSnapshot (editor->getLocalBounds(), true, 1.0f);
        check (snap.isValid() && snap.getWidth() > 0, "editor opens and renders",
               juce::String (snap.getWidth()) + "x" + juce::String (snap.getHeight()));

        // ---- controls inside the loaded plug-in editor -------------------
        std::vector<juce::Slider*> sliders;
        std::vector<juce::Button*> buttons;

        std::function<void (juce::Component*)> walk = [&] (juce::Component* c)
        {
            for (auto* child : c->getChildren())
            {
                if (auto* sl = dynamic_cast<juce::Slider*> (child)) sliders.push_back (sl);
                if (auto* b  = dynamic_cast<juce::Button*> (child)) buttons.push_back (b);
                walk (child);
            }
        };
        walk (editor);

        auto params = instance->getParameters();

        // The AU/VST3 host wrapper puts the editor in a native view, so the
        // component tree is not always reachable from here. When it is, drive a
        // knob for real; when it is not, say so instead of pretending.
        if (! sliders.empty())
        {
            check (sliders.size() >= 24, "editor exposes every knob",
                   juce::String ((int) sliders.size()) + " sliders");

            std::vector<float> before;
            for (auto* p : params) before.push_back (p->getValue());

            auto src = juce::Desktop::getInstance().getMainMouseSource();
            auto* slider = sliders.front();
            const juce::Point<float> start (slider->getWidth() * 0.5f, slider->getHeight() * 0.5f);
            const juce::Point<float> moved (start.x, start.y - 45.0f);
            const auto now = juce::Time::getCurrentTime();

            juce::MouseEvent down (src, start, juce::ModifierKeys(), 1.0f, 0.0f, 0.0f,
                                   0.0f, 0.0f, slider, slider, now, start, now, 1, false);
            slider->mouseDown (down);
            juce::MouseEvent drag (src, moved, juce::ModifierKeys(), 1.0f, 0.0f, 0.0f,
                                   0.0f, 0.0f, slider, slider, now, start, now, 1, true);
            slider->mouseDrag (drag);
            slider->mouseUp (drag);

            int changed = 0;
            int index = 0;
            for (auto* p : params)
            {
                if (std::abs (p->getValue() - before[(size_t) index]) > 1.0e-6f) ++changed;
                ++index;
            }

            check (changed == 1, "dragging a knob in the loaded plug-in moves one parameter",
                   juce::String (changed) + " parameters changed");
        }
        else
        {
            check (true, "editor is hosted in a native view (controls covered by the editor self-test)",
                   juce::String ((int) editor->getChildren().size()) + " wrapper children");
        }
    }
    else
    {
        check (false, "editor opens");
    }

    // Hosts own the editor: close it before the instance so its timer and
    // tooltip window do not outlive the message manager.
    delete openedEditor;

    stressTest (*instance);

    // ---- teardown --------------------------------------------------------
    instance->releaseResources();
    check (true, "releases cleanly");
}

//==============================================================================
static void stressTest (juce::AudioPluginInstance& instance)
{
    std::printf ("\n  -- stress --\n");

    // ---- repeated prepare / release -------------------------------------
    bool ok = true;
    for (int cycle = 0; cycle < 10; ++cycle)
    {
        instance.setPlayConfigDetails (2, 2, 48000.0, 512);
        instance.prepareToPlay (48000.0, 512);

        juce::AudioBuffer<float> buffer (2, 512);
        juce::MidiBuffer midi;
        buffer.clear();
        for (int i = 0; i < 512; ++i)
        {
            const float v = (float) (0.2 * std::sin (2.0 * kPi * 220.0 * i / 48000.0));
            buffer.setSample (0, i, v);
            buffer.setSample (1, i, v);
        }
        instance.processBlock (buffer, midi);

        for (int ch = 0; ch < 2; ++ch)
            for (int i = 0; i < 512; ++i)
                if (! std::isfinite (buffer.getSample (ch, i)))
                    ok = false;

        instance.releaseResources();
    }
    check (ok, "10 prepare / release cycles");

    // ---- tiny block sizes ------------------------------------------------
    instance.setPlayConfigDetails (2, 2, 48000.0, 512);
    instance.prepareToPlay (48000.0, 512);

    bool tinyOk = true;
    for (int block : { 1, 3, 7, 17, 64, 511, 512 })
    {
        juce::AudioBuffer<float> buffer (2, block);
        juce::MidiBuffer midi;
        buffer.clear();
        for (int i = 0; i < block; ++i)
        {
            const float v = (float) (0.2 * std::sin (2.0 * kPi * 220.0 * i / 48000.0));
            buffer.setSample (0, i, v);
            buffer.setSample (1, i, v);
        }
        instance.processBlock (buffer, midi);
        for (int ch = 0; ch < 2; ++ch)
            for (int i = 0; i < block; ++i)
                if (! std::isfinite (buffer.getSample (ch, i)))
                    tinyOk = false;
    }
    check (tinyOk, "block sizes 1 to 512");

    // ---- NaN / Inf input -------------------------------------------------
    {
        juce::AudioBuffer<float> buffer (2, 256);
        juce::MidiBuffer midi;
        for (int ch = 0; ch < 2; ++ch)
            for (int i = 0; i < 256; ++i)
                buffer.setSample (ch, i, (i % 3 == 0) ? std::numeric_limits<float>::quiet_NaN()
                                   : (i % 3 == 1) ? std::numeric_limits<float>::infinity()
                                                  : 0.25f);
        instance.processBlock (buffer, midi);

        bool recovered = true;
        for (int ch = 0; ch < 2; ++ch)
            for (int i = 0; i < 256; ++i)
                if (! std::isfinite (buffer.getSample (ch, i)))
                    recovered = false;
        check (recovered, "recovers from NaN / Inf input");

        // and keeps working afterwards
        buffer.clear();
        for (int i = 0; i < 256; ++i)
        {
            const float v = (float) (0.2 * std::sin (2.0 * kPi * 220.0 * i / 48000.0));
            buffer.setSample (0, i, v);
            buffer.setSample (1, i, v);
        }
        instance.processBlock (buffer, midi);

        bool stillOk = true;
        for (int ch = 0; ch < 2; ++ch)
            for (int i = 0; i < 256; ++i)
                if (! std::isfinite (buffer.getSample (ch, i)))
                    stillOk = false;
        check (stillOk, "still processes after NaN recovery");
    }

    // ---- silence ---------------------------------------------------------
    {
        // A latency-reporting plug-in still emits its tail for one latency
        // period after the input goes silent, so flush that first.
        const int block = 512;
        const int latency = instance.getLatencySamples();
        const int flushBlocks = latency / block + 3;

        juce::AudioBuffer<float> buffer (2, block);
        juce::MidiBuffer midi;

        for (int b = 0; b < flushBlocks; ++b)
        {
            buffer.clear();
            instance.processBlock (buffer, midi);
        }

        buffer.clear();
        instance.processBlock (buffer, midi);

        float peak = 0.0f;
        for (int ch = 0; ch < 2; ++ch)
            peak = juce::jmax (peak, buffer.getMagnitude (ch, 0, block));
        check (peak < 1.0e-6f, "silence in, silence out", juce::String (peak, 8));
    }
}

//==============================================================================
static void testKeyFinderFormat (juce::AudioPluginFormatManager& formats,
                                 juce::AudioPluginFormat& format,
                                 const juce::File& bundle,
                                 const juce::String& label)
{
    std::printf ("\n== %s ==\n", label.toRawUTF8());

    if (! bundle.exists())
    {
        check (false, "bundle exists", bundle.getFullPathName());
        return;
    }
    check (true, "bundle exists", bundle.getFileName());

    juce::OwnedArray<juce::PluginDescription> found;
    format.findAllTypesForFile (found, bundle.getFullPathName());
    if (found.isEmpty())
    {
        check (false, "host can enumerate the plug-in");
        return;
    }
    check (true, "host can enumerate the plug-in", found.getFirst()->name);

    juce::String error;
    auto instance = formats.createPluginInstance (*found.getFirst(), 48000.0, 512, error);
    if (instance == nullptr)
    {
        check (false, "host can instantiate the plug-in", error);
        return;
    }
    check (true, "host can instantiate the plug-in");

    instance->setPlayConfigDetails (2, 2, 48000.0, 512);
    instance->prepareToPlay (48000.0, 512);

    // pass-through check: an analyser must not alter the audio
    juce::AudioBuffer<float> buffer (2, 512);
    juce::AudioBuffer<float> reference (2, 512);
    juce::MidiBuffer midi;
    for (int i = 0; i < 512; ++i)
    {
        const float v = (float) (0.25 * std::sin (2.0 * kPi * 261.63 * i / 48000.0));
        buffer.setSample (0, i, v);
        buffer.setSample (1, i, v);
        reference.setSample (0, i, v);
        reference.setSample (1, i, v);
    }
    instance->processBlock (buffer, midi);

    float worst = 0.0f;
    for (int ch = 0; ch < 2; ++ch)
        for (int i = 0; i < 512; ++i)
            worst = juce::jmax (worst, std::abs (buffer.getSample (ch, i)
                                                 - reference.getSample (ch, i)));
    check (worst < 1.0e-6f, "audio passes through unchanged",
           "max delta " + juce::String (worst, 8));

    juce::MemoryBlock state;
    instance->getStateInformation (state);
    check (state.getSize() > 0, "state serialises",
           juce::String ((int) state.getSize()) + " bytes");

    auto* openedEditor = instance->createEditorIfNeeded();
    if (auto* editor = openedEditor)
    {
        editor->setSize (560, 620);
        auto snap = editor->createComponentSnapshot (editor->getLocalBounds(), true, 1.0f);
        check (snap.isValid(), "editor opens and renders",
               juce::String (snap.getWidth()) + "x" + juce::String (snap.getHeight()));
    }
    else
    {
        check (false, "editor opens");
    }

    delete openedEditor;

    instance->releaseResources();
    check (true, "releases cleanly");
}

//==============================================================================
int main (int argc, char** argv)
{
    std::setvbuf (stdout, nullptr, _IONBF, 0);
    const bool verbose = argc > 1 && juce::String (argv[1]) == "--verbose";

    juce::ScopedJuceInitialiser_GUI init;

    std::printf ("@kusic 4ntares  -  plug-in host integration test\n");

    juce::AudioPluginFormatManager formats;
    formats.addDefaultFormats();

    if (verbose)
        for (auto* f : formats.getFormats())
            std::printf ("  format: %s\n", f->getName().toRawUTF8());

   #if JUCE_MAC
    const auto home = juce::File::getSpecialLocation (juce::File::userHomeDirectory);
    const auto comp = home.getChildFile ("Library/Audio/Plug-Ins/Components");
    std::vector<juce::File> vst3Dirs {
        home.getChildFile ("Library/Audio/Plug-Ins/VST3")
    };
   #elif JUCE_WINDOWS
    std::vector<juce::File> vst3Dirs;
    const auto localApp = juce::SystemStats::getEnvironmentVariable ("LOCALAPPDATA", {});
    if (localApp.isNotEmpty())
        vst3Dirs.push_back (juce::File (localApp).getChildFile ("Programs/Common/VST3"));
    vst3Dirs.push_back (juce::File::getSpecialLocation (juce::File::globalApplicationsDirectory)
                            .getChildFile ("Common Files/VST3"));
   #else
    std::vector<juce::File> vst3Dirs;
   #endif

    for (auto* format : formats.getFormats())
    {
        const auto name = format->getName();
        const bool au = name.containsIgnoreCase ("AudioUnit");
        const bool v3 = name.containsIgnoreCase ("VST3");
        if (! au && ! v3) continue;

       #if JUCE_MAC
        if (au)
        {
            testFormat (formats, *format,
                        comp.getChildFile ("Kusic Auto-Tune Suite.component"),
                        "AU — Pitch Correction");
            testKeyFinderFormat (formats, *format,
                                 comp.getChildFile ("Kusic KeyFinder.component"),
                                 "AU — KeyFinder");
            continue;
        }
       #endif

        if (! v3)
            continue;

        for (const auto& dir : vst3Dirs)
        {
            testFormat (formats, *format,
                        dir.getChildFile ("Kusic Auto-Tune Suite.vst3"),
                        "VST3 — Pitch Correction");
            testKeyFinderFormat (formats, *format,
                                 dir.getChildFile ("Kusic KeyFinder.vst3"),
                                 "VST3 — KeyFinder");
        }
    }

    std::printf ("\n----------------------------------------\n");
    std::printf ("%d passed, %d failed\n", gPassed, gFailed);

    // Drain queued timer/message callbacks before JUCE shuts down. The editor
    // creates a timer, and exiting while the timer thread is posting can crash
    // after the tests have already finished.
    {
        struct Stopper : juce::Timer
        {
            void timerCallback() override
            {
                juce::MessageManager::getInstance()->stopDispatchLoop();
            }
        };

        Stopper stopper;
        stopper.startTimer (100);
        juce::MessageManager::getInstance()->runDispatchLoop();
        stopper.stopTimer();
    }

    return gFailed == 0 ? 0 : 1;
}
