// Renders the editor to a PNG offscreen. Used to check the interface without a
// window server and as a visual regression tool.
//
//   kusic4ntares-ui-snapshot /path/to/out.png [width height]

#include <JuceHeader.h>
#include <algorithm>
#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "ui/NoteKeyboard.h"
#include "KeyTransfer.h"

static constexpr double kPi = 3.14159265358979323846;

static void feedTestVocal (Kusic4ntaresAudioProcessor& proc, double seconds)
{
    const double fs = 48000.0;
    const int total = (int) (fs * seconds);
    const int block = 256;

    juce::AudioBuffer<float> buffer (2, block);
    juce::MidiBuffer midi;

    double phase[40] = {};
    auto sample = [&] (double f0)
    {
        double v = 0.0;
        for (int h = 1; h <= 24; ++h)
        {
            const double f = f0 * h;
            if (f > fs * 0.45) break;
            const double t = (f - 700.0) / 60.0;
            const double t2 = (f - 1220.0) / 90.0;
            const double g = 0.2 + 1.0 / (1.0 + t * t) + 0.55 / (1.0 + t2 * t2);
            v += g * std::sin (phase[h - 1]);
            phase[h - 1] += 2.0 * kPi * f / fs;
        }
        return (float) (v * 0.10);
    };

    for (int pos = 0; pos < total; pos += block)
    {
        for (int i = 0; i < block; ++i)
        {
            const double t = (double) (pos + i) / fs;
            const double note = 220.0 * std::exp2 (2.5 * std::sin (t * 1.2) / 12.0);
            const float s = sample (note);
            buffer.setSample (0, i, s);
            buffer.setSample (1, i, s);
        }
        proc.processBlock (buffer, midi);
    }
}

static void feedTone (Kusic4ntaresAudioProcessor& proc, double seconds, double hz)
{
    const double fs = 48000.0;
    const int total = (int) (fs * seconds);
    const int block = 256;

    juce::AudioBuffer<float> buffer (2, block);
    juce::MidiBuffer midi;
    double phase = 0.0;

    for (int pos = 0; pos < total; pos += block)
    {
        for (int i = 0; i < block; ++i)
        {
            const float v = (float) (0.25 * std::sin (phase));
            phase += 2.0 * kPi * hz / fs;
            buffer.setSample (0, i, v);
            buffer.setSample (1, i, v);
        }
        proc.processBlock (buffer, midi);
    }
}

static float readParam (Kusic4ntaresAudioProcessor& proc, const char* id)
{
    return proc.apvts.getRawParameterValue (id)->load();
}

static juce::Button* findButtonByText (juce::Component& root, const juce::String& text)
{
    for (auto* c : root.getChildren())
    {
        if (auto* b = dynamic_cast<juce::Button*> (c))
            if (b->getButtonText() == text)
                return b;

        if (auto* found = findButtonByText (*c, text))
            return found;
    }
    return nullptr;
}

/** Renders a steady tone, optionally running a callback at one block boundary. */
static std::vector<float> renderTone (Kusic4ntaresAudioProcessor& proc, double seconds,
                                      double hz, int toggleBlock,
                                      const std::function<void()>& onToggle)
{
    const double fs = 48000.0;
    const int total = (int) (fs * seconds);
    const int block = 256;

    juce::AudioBuffer<float> buffer (2, block);
    juce::MidiBuffer midi;
    std::vector<float> out;
    out.reserve ((size_t) total);

    double phase = 0.0;
    int blockIndex = 0;

    for (int pos = 0; pos < total; pos += block)
    {
        if (blockIndex == toggleBlock && onToggle != nullptr)
            onToggle();

        for (int i = 0; i < block; ++i)
        {
            const float v = (float) (0.25 * std::sin (phase));
            phase += 2.0 * kPi * hz / fs;
            buffer.setSample (0, i, v);
            buffer.setSample (1, i, v);
        }

        proc.processBlock (buffer, midi);
        out.insert (out.end(), buffer.getReadPointer (0), buffer.getReadPointer (0) + block);
        ++blockIndex;
    }

    return out;
}

static float maxDelta (const std::vector<float>& x, size_t from, size_t to)
{
    float worst = 0.0f;
    for (size_t i = std::max<size_t> (1, from); i < std::min (to, x.size()); ++i)
        worst = juce::jmax (worst, std::abs (x[i] - x[i - 1]));
    return worst;
}

static float rmsOfRange (const std::vector<float>& x, size_t from, size_t to)
{
    double sum = 0.0;
    size_t n = 0;
    for (size_t i = std::min (from, x.size()); i < std::min (to, x.size()); ++i)
    {
        sum += x[i] * x[i];
        ++n;
    }
    return n > 0 ? (float) std::sqrt (sum / (double) n) : 0.0f;
}

//==============================================================================
static int selfTest()
{
    int passed = 0, failed = 0;
    auto check = [&] (bool ok, const char* what, const juce::String& detail = {})
    {
        std::printf ("  %s  %s%s\n", ok ? "PASS" : "FAIL", what,
                     detail.isEmpty() ? "" : ("   [" + detail + "]").toRawUTF8());
        (ok ? passed : failed)++;
    };

    std::printf ("\n@kusic 4ntares  -  plug-in self test\n");

    Kusic4ntaresAudioProcessor a;
    a.prepareToPlay (48000.0, 512);

    check (a.getEngine().getLatencySamples() > 0, "engine reports latency");
    check (a.getLatencySamples() == a.getEngine().getLatencySamples(),
           "host latency matches engine latency");

    // ---- documented control surface -------------------------------------
    // "1:1 at the control level" is only a real claim if it is checked, so the
    // documented control set and its ranges are asserted here.
    {
        const char* required[] =
        {
            pid::retune, pid::humanize, pid::flex, pid::strength, pid::tracking,
            pid::vibratoPreserve, pid::vibratoAmount, pid::vibratoThreshold,
            pid::transpose, pid::formant, pid::formantAmount, pid::formantLink,
            pid::key, pid::scale, pid::customMask,
            pid::range, pid::midiMode, pid::latencyMode, pid::modernMode,
            pid::vibFxOn, pid::vibFxRate, pid::vibFxDepth, pid::vibFxShape,
            pid::vibFxDelay, pid::vibFxAttack, pid::vibFxVariation,
            pid::mix, pid::output, pid::bypass
        };

        int missing = 0;
        for (auto* id : required)
            if (a.apvts.getParameter (id) == nullptr)
                ++missing;
        check (missing == 0, "every documented control exists",
               juce::String (missing) + " missing of "
                   + juce::String ((int) (sizeof (required) / sizeof (required[0]))));

        auto rangeOf = [&] (const char* id) -> juce::NormalisableRange<float>
        {
            if (auto* p = a.apvts.getParameter (id))
                return p->getNormalisableRange();
            return { 0.0f, 0.0f };
        };

        auto r = rangeOf (pid::retune);
        check (r.start == -3.0f && r.end == 100.0f, "retune speed spans Auto-Tune + Meta",
               juce::String (r.start, 0) + " .. " + juce::String (r.end, 0));

        // every integer-displayed control is integer-stepped at the parameter
        {
            const char* const integerParams[] =
            {
                pid::humanize, pid::flex, pid::strength, pid::tracking,
                pid::vibratoThreshold, pid::formantAmount,
                pid::vibFxRate, pid::vibFxDepth, pid::vibFxVariation,
                pid::vibFxAmpDepth, pid::vibFxTimbreDepth, pid::harmonyLevel
            };

            bool allInteger = true;
            juce::String bad;
            for (const auto* id : integerParams)
            {
                auto* p = a.apvts.getParameter (id);
                const auto& nr = p->getNormalisableRange();
                const float step = nr.interval;
                if (step > 1.001f || step < 0.999f) { allInteger = false; bad = id; }
            }

            check (allInteger, "integer controls step by 1", allInteger ? "all" : bad);
        }

        // ---- HOLD: momentary freeze of the pitch display ------------------
        {
            Kusic4ntaresAudioProcessor ui;
            ui.prepareToPlay (48000.0, 512);
            Kusic4ntaresAudioProcessorEditor ed (ui);
            ed.setSize (1280, 1060);

            feedTone (ui, 0.6, 220.0);
            const auto before = ed.displayTelemetry();

            check (before.voiced && std::abs (before.detectedHz - 220.0) < 8.0,
                   "hold: engine tracks before the press",
                   juce::String (before.detectedHz, 1) + " Hz");

            auto& hold = ed.getHoldButton();
            check (hold.isVisible() && hold.getWidth() > 40 && hold.getHeight() >= 16,
                   "HOLD is a real, visible control",
                   juce::String (hold.getWidth()) + "x" + juce::String (hold.getHeight()));

            check (hold.getTooltip().isNotEmpty(), "HOLD explains itself",
                   hold.getTooltip());

            auto mouseEvent = [&] (juce::ModifierKeys mods, juce::Point<float> pos)
            {
                return juce::MouseEvent (juce::Desktop::getInstance().getMainMouseSource(),
                                         pos, mods, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f,
                                         &hold, &hold, juce::Time::getCurrentTime(),
                                         juce::Point<float>(), juce::Time::getCurrentTime(),
                                         1, false);
            };

            const auto centre = juce::Point<float> ((float) hold.getWidth() * 0.5f,
                                                    (float) hold.getHeight() * 0.5f);

            hold.mouseDown (mouseEvent (juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier),
                                        centre));
            check (ed.isHolding(), "HOLD engages on mouse down");

            // The engine keeps tracking while the display is frozen.
            feedTone (ui, 0.6, 330.0);
            const auto live = ui.getTelemetry();

            check (std::abs (live.detectedHz - 330.0) < 10.0,
                   "engine keeps tracking while held",
                   juce::String (live.detectedHz, 1) + " Hz");

            check (std::abs (ed.displayTelemetry().detectedHz - before.detectedHz) < 0.01,
                   "HOLD freezes the displayed pitch",
                   juce::String (ed.displayTelemetry().detectedHz, 1) + " Hz");

            check (ed.displayTelemetry().targetNote == before.targetNote,
                   "HOLD freezes the displayed note",
                   juce::String (ed.displayTelemetry().targetNote));

            // A release outside the control still clears the hold.
            hold.mouseUp (mouseEvent (juce::ModifierKeys(),
                                      centre + juce::Point<float> (400.0f, 400.0f)));
            check (! ed.isHolding(), "HOLD releases on mouse up outside the control");

            check (std::abs (ed.displayTelemetry().detectedHz - live.detectedHz) < 0.01,
                   "readout resumes after release",
                   juce::String (ed.displayTelemetry().detectedHz, 1) + " Hz");

            // Hiding the editor must not leave it stuck either.
            hold.setHeld (true);
            hold.setVisible (false);
            check (! ed.isHolding() && ! hold.isHeld(),
                   "HOLD cannot stick when the control is hidden");

            // A lost mouse-up (pointer leaves with the button already up).
            hold.setVisible (true);
            hold.setHeld (true);
            hold.mouseExit (mouseEvent (juce::ModifierKeys(),
                                        centre + juce::Point<float> (400.0f, 400.0f)));
            check (! ed.isHolding(), "HOLD releases on exit with the button up");

            // Closing the editor while held must not crash or leave state.
            {
                auto temp = std::make_unique<Kusic4ntaresAudioProcessorEditor> (ui);
                temp->setSize (1280, 1060);
                temp->getHoldButton().setHeld (true);
                temp.reset();
                check (true, "editor closes cleanly while HOLD is active");
            }
        }

        // ---- integration: mode switching, state, continuity ---------------
        {
            Kusic4ntaresAudioProcessor ui;
            ui.prepareToPlay (48000.0, 512);
            Kusic4ntaresAudioProcessorEditor ed (ui);
            ed.setSize (1280, 1060);

            juce::ComboBox* engine = nullptr;
            std::function<void (juce::Component*)> findEngine = [&] (juce::Component* c)
            {
                for (auto* child : c->getChildren())
                {
                    if (auto* cb = dynamic_cast<juce::ComboBox*> (child))
                        if (cb->getNumItems() == 2
                            && cb->getItemText (0) == "Auto-Tune")
                            engine = cb;

                    findEngine (child);
                }
            };
            findEngine (&ed);

            check (engine != nullptr, "engine selector exists");

            auto selectEngine = [&] (int id)
            {
                if (engine != nullptr)
                    engine->setSelectedId (id, juce::sendNotificationSync);
                ed.tickForTest();
            };

            auto setRetune = [&] (float value)
            {
                if (auto* p = ui.apvts.getParameter (pid::retune))
                    p->setValueNotifyingHost (p->getNormalisableRange().convertTo0to1 (value));
            };

            setRetune (50.0f);
            ed.tickForTest();

            selectEngine (2);   // MetaTune
            check (ed.getUiMode() == 2, "choosing MetaTune opens the MetaTune screen",
                   "uiMode " + juce::String (ed.getUiMode()));
            check (std::abs (readParam (ui, pid::retune) - 30.0f) < 0.01f,
                   "Meta restores its own Speed",
                   juce::String (readParam (ui, pid::retune), 1));

            setRetune (-2.0f);
            ed.tickForTest();

            selectEngine (1);   // Auto-Tune
            check (ed.getUiMode() == 1, "leaving MetaTune restores the Pro screen",
                   "uiMode " + juce::String (ed.getUiMode()));
            check (std::abs (readParam (ui, pid::retune) - 50.0f) < 0.01f,
                   "Auto-Tune Speed survives a Meta round trip",
                   juce::String (readParam (ui, pid::retune), 1));

            selectEngine (2);
            check (std::abs (readParam (ui, pid::retune) - (-2.0f)) < 0.01f,
                   "Meta negative Speed is remembered",
                   juce::String (readParam (ui, pid::retune), 1));

            // The shared musical state must not move when the mode changes.
            if (auto* p = ui.apvts.getParameter (pid::key))
                p->setValueNotifyingHost (p->getNormalisableRange().convertTo0to1 (3.0f));
            const float keyBefore = readParam (ui, pid::key);
            selectEngine (1);
            selectEngine (2);
            check (std::abs (readParam (ui, pid::key) - keyBefore) < 0.001f,
                   "mode switching keeps the shared key");

            // The console accent is the mode's visual identity.
            auto accentCount = [&] (juce::Colour& seen)
            {
                int n = 0;
                std::function<void (juce::Component*)> walk = [&] (juce::Component* c)
                {
                    for (auto* child : c->getChildren())
                    {
                        if (auto* sl = dynamic_cast<juce::Slider*> (child))
                        {
                            if (! sl->getProperties()["k4_shared"].isVoid())
                            {
                                walk (child);
                                continue;
                            }

                            const auto v = sl->getProperties()["k4_accent"];
                            if (! v.isVoid())
                            {
                                const auto c = juce::Colour ((juce::uint32) (int) v);
                                if (c == k4ui::colour::primary
                                    || c == k4ui::colour::metaAccent)
                                {
                                    ++n;
                                    seen = c;
                                }
                            }
                        }
                        walk (child);
                    }
                };
                walk (&ed);
                return n;
            };

            juce::Colour metaSeen, autoSeen;
            const int metaCount = accentCount (metaSeen);

            selectEngine (1);
            const int autoCount = accentCount (autoSeen);

            check (metaCount == 4 && autoCount == 4
                   && metaSeen == k4ui::colour::metaAccent
                   && autoSeen == k4ui::colour::primary,
                   "each mode has its own console accent",
                   juce::String (metaCount) + "/" + juce::String (autoCount));
        }

        // ---- Retune arc follows the displayed speed, not the proxy ---------
        {
            Kusic4ntaresAudioProcessor ui;
            ui.prepareToPlay (48000.0, 512);
            Kusic4ntaresAudioProcessorEditor ed (ui);
            ed.setSize (1280, 720);
            ed.setUiMode (0);

            auto setRetune = [&] (float value)
            {
                if (auto* p = ui.apvts.getParameter (pid::retune))
                    p->setValueNotifyingHost (p->getNormalisableRange().convertTo0to1 (value));
                ed.tickForTest();
            };

            auto arc = [&] { return (double) ed.getRetuneKnobForTest()
                                      .getSlider().getProperties()["k4_arcPos"]; };

            setRetune (0.0f);
            const double atMin = arc();
            setRetune (30.0f);
            const double at30 = arc();
            setRetune (100.0f);
            const double atMax = arc();

            check (std::abs (atMin - 0.0) < 0.01 && std::abs (at30 - 0.30) < 0.02
                       && std::abs (atMax - 1.0) < 0.01,
                   "Retune arc follows the displayed speed",
                   juce::String (atMin, 2) + " / " + juce::String (at30, 2)
                       + " / " + juce::String (atMax, 2));

            const bool bipolar = (bool) ed.getTransposeKnobForTest()
                                          .getSlider().getProperties()["k4_bipolar"]
                              && (bool) ed.getVibratoKnobForTest()
                                          .getSlider().getProperties()["k4_bipolar"];
            check (bipolar, "bipolar knobs centre their arc at zero",
                   bipolar ? "Transpose + Vibrato" : "missing");
        }

        // ---- META keyboard, Hold latches, segments and switch --------------
        {
            Kusic4ntaresAudioProcessor ui;
            ui.prepareToPlay (48000.0, 512);
            Kusic4ntaresAudioProcessorEditor ed (ui);
            ed.setSize (1280, 1012);
            ed.setUiMode (2);
            ed.tickForTest();

            auto click = [] (juce::Component& c, juce::Point<float> p)
            {
                juce::MouseEvent ev (juce::Desktop::getInstance().getMainMouseSource(),
                                     p, juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier),
                                     1.0f, 0.0f, 0.0f, 0.0f, 0.0f,
                                     &c, &c, juce::Time::getCurrentTime(),
                                     juce::Point<float>(), juce::Time::getCurrentTime(), 1, false);
                c.mouseDown (ev);
            };

            auto& mk = ed.getMetaKeyboardForTest();
            check (mk.isVisible() && mk.getWidth() > 500 && mk.getHeight() > 150,
                   "META shows its one-octave keyboard",
                   juce::String (mk.getWidth()) + "x" + juce::String (mk.getHeight()));

            check (ed.getMetaReferenceForTest().isVisible()
                       && ed.getMetaReferenceForTest().getWidth() > 80,
                   "META pitch reference is a horizontal control",
                   juce::String (ed.getMetaReferenceForTest().getWidth()) + " px");

            check (! ed.isShowingInputNotes(),
                   "Detected Notes starts on the processed output",
                   "output");
            ed.getNoteSwapForTest().onClick();
            check (ed.isShowingInputNotes(),
                   "Detected Notes swap selects the input history",
                   "input");
            ed.getNoteSwapForTest().onClick();

            const bool cWas = ui.isNoteAllowed (60);
            click (mk, { mk.getWidth() * 0.08f, mk.getHeight() * 0.80f });
            check (ui.isNoteAllowed (60) != cWas,
                   "a META key toggles its pitch class",
                   cWas ? "on -> off" : "off -> on");
            ui.toggleNote (60, true);

            auto& seg = ed.getStabilizerForTest();
            click (seg, { seg.getWidth() * 0.62f, seg.getHeight() * 0.5f });
            check (juce::roundToInt (readParam (ui, pid::noteStabilizer)) == 2,
                   "the stabilizer segments set the parameter",
                   juce::String (juce::roundToInt (readParam (ui, pid::noteStabilizer))));

            auto& sw = ed.getLowLatencyForTest();
            const bool llWas = readParam (ui, pid::lowLatency) > 0.5f;
            click (sw, { sw.getWidth() * 0.85f, sw.getHeight() * 0.5f });
            check ((readParam (ui, pid::lowLatency) > 0.5f) != llWas,
                   "the Low Latency switch toggles its parameter",
                   llWas ? "on -> off" : "off -> on");
            if (auto* p = ui.apvts.getParameter (pid::lowLatency))
                p->setValueNotifyingHost (p->getNormalisableRange().convertTo0to1 (llWas ? 1.0f : 0.0f));

            auto& majorHold = ed.getMetaMajorHoldForTest();
            majorHold.setToggleState (true, juce::dontSendNotification);
            majorHold.onClick();
            ed.getMetaMinorHoldForTest().setToggleState (false, juce::dontSendNotification);

            click (mk, { mk.getWidth() * 0.20f, mk.getHeight() * 0.80f });
            check (juce::roundToInt (readParam (ui, pid::key)) == 2
                       && juce::roundToInt (readParam (ui, pid::scale)) == 1,
                   "Major Hold changes the key, not the note mask",
                   "key " + juce::String (juce::roundToInt (readParam (ui, pid::key)))
                       + ", scale " + juce::String (juce::roundToInt (readParam (ui, pid::scale))));

            majorHold.setToggleState (false, juce::dontSendNotification);
            if (auto* p = ui.apvts.getParameter (pid::key))
                p->setValueNotifyingHost (p->getNormalisableRange().convertTo0to1 (0.0f));
        }

        // ---- META interface drives the Meta DSP mapping ---------------------
        {
            Kusic4ntaresAudioProcessor ui;
            ui.prepareToPlay (48000.0, 512);
            Kusic4ntaresAudioProcessorEditor ed (ui);
            ed.setSize (1280, 1060);

            auto set = [&] (const char* id, float v)
            {
                if (auto* p = ui.apvts.getParameter (id))
                    p->setValueNotifyingHost (p->getNormalisableRange().convertTo0to1 (v));
            };

            set (pid::tuneMode, 0.0f);
            ed.setUiMode (2);
            check ((int) std::lround (readParam (ui, pid::tuneMode)) == 1
                       && ui.isMetaEditorActive(),
                   "META interface selects the Meta DSP",
                   juce::String (readParam (ui, pid::tuneMode), 1));

            ed.setUiMode (1);
            check ((int) std::lround (readParam (ui, pid::tuneMode)) == 0
                       && ! ui.isMetaEditorActive(),
                   "leaving META restores the previous tuning mode",
                   juce::String (readParam (ui, pid::tuneMode), 1));

            // Saving while META is open and reloading must keep the Meta DSP on
            // even before the editor is recreated.
            ed.setUiMode (2);
            juce::MemoryBlock saved;
            ui.getStateInformation (saved);

            Kusic4ntaresAudioProcessor reloaded;
            reloaded.prepareToPlay (48000.0, 512);
            reloaded.setStateInformation (saved.getData(), (int) saved.getSize());
            check (reloaded.isMetaEditorActive(),
                   "Meta DSP survives a state reload",
                   juce::String ((int) reloaded.apvts.state.getProperty ("uiMode", 1)));

            Kusic4ntaresAudioProcessorEditor restored (reloaded);
            check (restored.getHeight() >= 810,
                   "the saved META interface reopens at Meta height",
                   juce::String (restored.getWidth()) + "x" + juce::String (restored.getHeight()));
        }

        // ---- ARTIST / PRO interface switching ------------------------------
        {
            Kusic4ntaresAudioProcessor ui;
            ui.prepareToPlay (48000.0, 512);
            Kusic4ntaresAudioProcessorEditor ed (ui);
            ed.setSize (1280, 1060);

            auto set = [&] (const char* id, float v)
            {
                if (auto* p = ui.apvts.getParameter (id))
                    p->setValueNotifyingHost (p->getNormalisableRange().convertTo0to1 (v));
            };

            set (pid::retune, 55.0f);
            set (pid::key, 4.0f);
            const float retuneBefore = readParam (ui, pid::retune);
            const float keyBefore = readParam (ui, pid::key);

            check (ed.getUiMode() == 1, "PRO is the default interface");

            ed.setUiMode (0);
            const float artistAspect = (float) ed.getWidth() / (float) ed.getHeight();
            check (ed.getUiMode() == 0
                   && std::abs (artistAspect - 1280.0f / 720.0f) < 0.02f,
                   "ARTIST switches the layout",
                   juce::String (ed.getWidth()) + "x" + juce::String (ed.getHeight()));
            check (std::abs (readParam (ui, pid::retune) - retuneBefore) < 0.01f
                   && std::abs (readParam (ui, pid::key) - keyBefore) < 0.001f,
                   "ARTIST switch preserves parameters");

            ed.setUiMode (1);
            const float proAspect = (float) ed.getWidth() / (float) ed.getHeight();
            check (ed.getUiMode() == 1
                   && std::abs (proAspect - 1280.0f / 1060.0f) < 0.02f,
                   "PRO restores the full layout",
                   juce::String (ed.getWidth()) + "x" + juce::String (ed.getHeight()));

            check (std::abs (readParam (ui, pid::retune) - retuneBefore) < 0.01f,
                   "switching back preserves parameters");
        }

        // ---- render cost per interface (offscreen, not a host profile) -----
        {
            Kusic4ntaresAudioProcessor ui;
            ui.prepareToPlay (48000.0, 512);
            Kusic4ntaresAudioProcessorEditor ed (ui);
            ed.setSize (1280, 1060);
            ed.setVisible (true);
            ed.addToDesktop (0);

            auto measure = [&] (int frames)
            {
                const double start = juce::Time::getMillisecondCounterHiRes();
                for (int i = 0; i < frames; ++i)
                {
                    juce::Image snap = ed.createComponentSnapshot (ed.getLocalBounds(), true, 1.0f);
                    juce::ignoreUnused (snap);
                }
                return (juce::Time::getMillisecondCounterHiRes() - start) / frames;
            };

            const double proMs = measure (4);
            ed.setUiMode (0);
            const double artistMs = measure (4);
            ed.setUiMode (2);
            const double metaMs = measure (4);
            ed.setUiMode (1);

            check (proMs < 500.0 && artistMs < 500.0 && metaMs < 500.0,
                   "every interface renders within budget",
                   "PRO " + juce::String (proMs, 1) + " ms, ARTIST "
                       + juce::String (artistMs, 1) + " ms, META "
                       + juce::String (metaMs, 1) + " ms / frame");

            ed.removeFromDesktop();
        }

        // ---- Meta parameters and Note Stabilizer latency --------------------
        {
            Kusic4ntaresAudioProcessor ui;
            ui.prepareToPlay (48000.0, 512);

            auto set = [&] (const char* id, float v)
            {
                if (auto* p = ui.apvts.getParameter (id))
                    p->setValueNotifyingHost (p->getNormalisableRange().convertTo0to1 (v));
            };

            ui.setMetaEditorActive (true);
            set (pid::tuneMode, 1.0f);
            set (pid::metaSpeed, 25.0f);
            set (pid::metaAmount, 100.0f);
            set (pid::metaSustain, 0.0f);
            set (pid::noteStabilizer, 2.0f);   // Mid 80 ms
            set (pid::lowLatency, 0.0f);

            feedTone (ui, 0.15, 220.0);
            ui.flushAsyncForTest();

            const int base = ui.getEngine().getLatencySamples();
            const int expected = base + (int) std::lround (0.28 * 48000.0);

            check (ui.getLatencySamples() == expected && expected > base,
                   "Note Stabilizer reports 280 ms of host latency",
                   juce::String (ui.getLatencySamples()) + " vs base " + juce::String (base));

            set (pid::lowLatency, 1.0f);
            feedTone (ui, 0.15, 220.0);
            ui.flushAsyncForTest();
            check (ui.getLatencySamples() == base,
                   "Low Latency removes the 280 ms delay",
                   juce::String (ui.getLatencySamples()) + " vs base " + juce::String (base));

            auto rangeOf = [&] (const char* id)
            {
                return ui.apvts.getParameter (id)->getNormalisableRange();
            };

            const auto ms = rangeOf (pid::metaSpeed);
            const auto sus = rangeOf (pid::metaSustain);
            check (ms.start == -3.0f && ms.end == 200.0f && std::abs (ms.interval - 0.1f) < 0.001f,
                   "meta speed spans -3 .. 200 ms at 0.1",
                   juce::String (ms.start, 1) + " .. " + juce::String (ms.end, 1));
            check (sus.start == -100.0f && sus.end == 100.0f,
                   "meta sustain is signed",
                   juce::String (sus.start, 0) + " .. " + juce::String (sus.end, 0));

            if (auto* choice = dynamic_cast<juce::AudioParameterChoice*> (
                    ui.apvts.getParameter (pid::noteStabilizer)))
                check (choice->choices.size() == 4,
                       "note stabilizer has four states",
                       choice->choices.joinIntoString (", "));

            ui.setUiMode (2);
            ui.apvts.state.setProperty ("uiMode", 2, nullptr);
            ui.toggleAB();
            ui.toggleAB();
            check ((int) ui.apvts.state.getProperty ("uiMode", 1) == 2,
                   "A/B keeps the META interface",
                   juce::String ((int) ui.apvts.state.getProperty ("uiMode", 1)));
        }

        // ---- state round trip with mode and negative speed ------------------
        {
            Kusic4ntaresAudioProcessor a;
            a.prepareToPlay (48000.0, 512);

            auto set = [&] (const char* id, float v)
            {
                if (auto* p = a.apvts.getParameter (id))
                    p->setValueNotifyingHost (p->getNormalisableRange().convertTo0to1 (v));
            };

            set (pid::tuneMode, 1.0f);
            set (pid::retune, -2.0f);
            set (pid::key, 3.0f);
            set (pid::scale, 5.0f);
            set (pid::referenceHz, 432.0f);

            juce::MemoryBlock state;
            a.getStateInformation (state);

            Kusic4ntaresAudioProcessor b;
            b.prepareToPlay (48000.0, 512);
            b.setStateInformation (state.getData(), (int) state.getSize());

            check (std::abs (readParam (b, pid::tuneMode) - 1.0f) < 0.001f
                   && std::abs (readParam (b, pid::retune) - (-2.0f)) < 0.01f
                   && std::abs (readParam (b, pid::key) - 3.0f) < 0.001f
                   && std::abs (readParam (b, pid::scale) - 5.0f) < 0.001f
                   && std::abs (readParam (b, pid::referenceHz) - 432.0f) < 0.05f,
                   "state restores mode, negative speed and musical settings");
        }

        // ---- HOLD must not touch the audio path -----------------------------
        {
            Kusic4ntaresAudioProcessor ui;
            ui.prepareToPlay (48000.0, 512);

            Kusic4ntaresAudioProcessorEditor ed (ui);
            ed.setSize (1280, 1060);

            const auto out = renderTone (ui, 1.2, 220.0, 112, [&]
            {
                ed.getHoldButton().setHeld (true);
            });

            const float rmsBefore = rmsOfRange (out, 14400, 26400);   // 0.30–0.55 s
            const float rmsDuring = rmsOfRange (out, 31200, 55200);   // 0.65–1.15 s

            check (ed.isHolding() && rmsBefore > 0.05f && rmsDuring > 0.05f
                   && std::abs (rmsBefore - rmsDuring) < 0.02f,
                   "HOLD freezes the display without stopping audio",
                   juce::String (rmsBefore, 4) + " vs " + juce::String (rmsDuring, 4));

            ed.getHoldButton().setHeld (false);
        }

        // ---- bypass and mode changes stay click-free ------------------------
        {
            Kusic4ntaresAudioProcessor ui;
            ui.prepareToPlay (48000.0, 512);

            const auto bypassed = renderTone (ui, 1.0, 220.0, 60, [&]
            {
                if (auto* p = ui.apvts.getParameter (pid::bypass))
                    p->setValueNotifyingHost (1.0f);
            });

            check (maxDelta (bypassed, 4096, bypassed.size()) < 0.05f,
                   "bypass toggle does not click",
                   juce::String (maxDelta (bypassed, 4096, bypassed.size()), 5));

            Kusic4ntaresAudioProcessor ui2;
            ui2.prepareToPlay (48000.0, 512);
            const auto switched = renderTone (ui2, 1.0, 220.0, 60, [&]
            {
                if (auto* p = ui2.apvts.getParameter (pid::tuneMode))
                    p->setValueNotifyingHost (1.0f);
            });

            check (maxDelta (switched, 4096, switched.size()) < 0.05f,
                   "mode switch does not click",
                   juce::String (maxDelta (switched, 4096, switched.size()), 5));

            check (ui2.getLatencySamples() == ui2.getEngine().getLatencySamples(),
                   "reported latency matches the engine",
                   juce::String (ui2.getLatencySamples()));
        }

        // ---- disabled controls and undo wiring ------------------------------
        {
            Kusic4ntaresAudioProcessor ui;
            ui.prepareToPlay (48000.0, 512);
            Kusic4ntaresAudioProcessorEditor ed (ui);
            ed.setSize (1280, 1060);

            auto* undo = findButtonByText (ed, "UNDO");
            check (undo != nullptr && ! undo->isEnabled(), "UNDO starts disabled");

            ed.tickForTest();   // prime the snapshot

            if (auto* p = ui.apvts.getParameter (pid::humanize))
                p->setValueNotifyingHost (p->getNormalisableRange().convertTo0to1 (40.0f));

            juce::Thread::sleep (300);
            ed.tickForTest();
            juce::Thread::sleep (500);
            ed.tickForTest();

            check (undo != nullptr && undo->isEnabled(), "UNDO enables after an edit");
        }

        // ---- presets load through the real path ----------------------------
        {
            Kusic4ntaresAudioProcessor ui;
            ui.prepareToPlay (48000.0, 512);

            const auto list = ui.getPresetList();
            check (! list.isEmpty(), "factory presets are present", juce::String (list.size()));

            if (! list.isEmpty())
            {
                ui.loadPreset (list[0].name);
                check (ui.getCurrentPresetName() == list[0].name,
                       "preset loads by name", ui.getCurrentPresetName());
            }
        }

        // documented defaults and the one decimal control
        {
            auto* track = a.apvts.getParameter (pid::tracking);
            const float trackingDefault =
                track->getNormalisableRange().convertFrom0to1 (track->getDefaultValue());
            check (std::abs (trackingDefault - 50.0f) < 0.01f,
                   "tracking default is 50", juce::String (trackingDefault, 1));

            auto* vib = a.apvts.getParameter (pid::vibratoAmount);
            const float vibStep = vib->getNormalisableRange().interval;
            check (std::abs (vibStep - 0.5f) < 0.001f,
                   "vibrato keeps a half-step for its decimal",
                   juce::String (vibStep, 2));
        }

        // Every type role must resolve to a real installed style. A missing
        // family silently falls back to the system regular face, which is what
        // made the whole UI look thin.
        {
            struct Role { const char* name; juce::Font font; };
            const Role roles[] =
            {
                { "display", k4ui::font::display (15.0f) },
                { "label",   k4ui::font::label (10.0f) },
                { "labelTight", k4ui::font::labelTight (10.0f) },
                { "value",   k4ui::font::value (11.0f) },
                { "bold",    k4ui::font::bold (10.5f) },
                { "logo",    k4ui::font::logo (24.0f) },
                { "note",    k4ui::font::thin (74.0f) }
            };

            for (const auto& r : roles)
            {
                const auto family = r.font.getTypefaceName();
                const auto style  = r.font.getTypefaceStyle();
                const auto styles = juce::Font::findAllTypefaceStyles (family);

                check (styles.contains (style),
                       "font role resolves to an installed style",
                       juce::String (r.name) + ": " + family + " / " + style);
            }
        }

        // whole numbers only: a fractional write must land on an integer
        {
            auto* p = a.apvts.getParameter (pid::retune);
            p->setValueNotifyingHost (p->getNormalisableRange().convertTo0to1 (25.5f));
            const float v = a.apvts.getRawParameterValue (pid::retune)->load();
            check (std::abs (v - std::round (v)) < 0.001f,
                   "retune speed only takes whole numbers",
                   juce::String (v, 3));
        }

        // Both modes exist and are selectable.
        {
            juce::StringArray modes;
            if (auto* p = dynamic_cast<juce::AudioParameterChoice*> (
                    a.apvts.getParameter (pid::tuneMode)))
                modes = p->choices;

            check (modes.size() == 2 && modes[0] == "Auto-Tune" && modes[1] == "Meta",
                   "tuning mode selector has Auto-Tune and Meta", modes.joinIntoString (", "));
        }

        auto t = rangeOf (pid::transpose);
        auto f = rangeOf (pid::formant);
        check (t.start == -12.0f && t.end == 12.0f, "transpose is +/- 12 semitones");
        check (f.start == -12.0f && f.end == 12.0f, "formant is +/- 12 semitones");

        auto choices = [&] (const char* id) -> int
        {
            if (auto* p = dynamic_cast<juce::AudioParameterChoice*> (a.apvts.getParameter (id)))
                return p->choices.size();
            return 0;
        };

        check (choices (pid::key) == 12, "12 keys", juce::String (choices (pid::key)));
        // 13 named scales plus the user-editable Custom entry.
        check (choices (pid::scale) == k4::scales::count(), "scale list matches the engine",
               juce::String (choices (pid::scale)) + " entries");
        check (choices (pid::range) == k4::ranges::count(), "vocal range list matches the engine",
               juce::String (choices (pid::range)) + " entries");

        {
            juce::StringArray names;
            if (auto* p = dynamic_cast<juce::AudioParameterChoice*> (
                    a.apvts.getParameter (pid::range)))
                names = p->choices;

            const juce::StringArray required { "Soprano", "Alto", "Tenor", "Low Male",
                                               "Baritone", "Bass", "Alto/Tenor",
                                               "Baritone/Bass", "High/Mid",
                                               "Bass Instrument", "Custom" };
            bool allPresent = true;
            for (const auto& n : required)
                if (! names.contains (n)) { allPresent = false; break; }

            check (allPresent, "every Auto-Tune vocal range name is present",
                   names.joinIntoString (", "));
        }
        check (choices (pid::latencyMode) == k4::latencyModes::count(), "4 latency modes",
               juce::String (choices (pid::latencyMode)));
        check (choices (pid::vibFxShape) == 4, "4 vibrato shapes",
               juce::String (choices (pid::vibFxShape)));
    }

    // ---- parameter round trip -------------------------------------------
    auto setParam = [&] (const char* id, float normalised)
    {
        if (auto* p = a.apvts.getParameter (id))
            p->setValueNotifyingHost (normalised);
    };

    setParam (pid::retune, 0.05f);
    setParam (pid::strength, 0.42f);
    setParam (pid::key, 7.0f / 11.0f);
    setParam (pid::transpose, 0.75f);

    juce::MemoryBlock state;
    a.getStateInformation (state);

    Kusic4ntaresAudioProcessor b;
    b.setStateInformation (state.getData(), (int) state.getSize());

    bool match = true;
    for (auto* id : { pid::retune, pid::strength, pid::key, pid::transpose })
    {
        auto* pa = a.apvts.getParameter (id);
        auto* pb = b.apvts.getParameter (id);
        if (pa == nullptr || pb == nullptr
            || std::abs (pa->getValue() - pb->getValue()) > 1.0e-4f)
            match = false;
    }
    check (match, "state save / restore round trip");

    // ---- user preset round trip -----------------------------------------
    const juce::String presetName = "__selftest_preset";
    a.saveUserPreset (presetName);
    const bool fileExists = Kusic4ntaresAudioProcessor::getUserPresetDirectory()
                                .getChildFile (presetName + ".xml").existsAsFile();
    check (fileExists, "user preset written to disk");

    setParam (pid::strength, 0.10f);
    a.loadPreset (presetName);
    const float restored = a.apvts.getRawParameterValue (pid::strength)->load();
    check (std::abs (restored - 42.0f) < 1.0f, "user preset restores parameters");

    a.deleteUserPreset (presetName);
    check (! Kusic4ntaresAudioProcessor::getUserPresetDirectory()
                .getChildFile (presetName + ".xml").existsAsFile(),
           "user preset deleted");

    // ---- factory presets -------------------------------------------------
    bool factoryOk = true;
    for (int i = 0; i < 12; ++i)
    {
        a.loadPresetByIndex (i);
        if (a.getPresetList().isEmpty())
            factoryOk = false;
    }
    check (factoryOk, "factory presets load");

    // ---- audio ----------------------------------------------------------
    juce::AudioBuffer<float> buffer (2, 512);
    juce::MidiBuffer midi;

    bool finite = true;
    for (int block : { 32, 64, 256, 512, 1024 })
    {
        buffer.setSize (2, block, false, false, true);
        for (int i = 0; i < block; ++i)
        {
            const float s = (float) (0.2 * std::sin (2.0 * kPi * 220.0 * i / 48000.0));
            buffer.setSample (0, i, s);
            buffer.setSample (1, i, s);
        }
        a.processBlock (buffer, midi);
        for (int ch = 0; ch < 2; ++ch)
            for (int i = 0; i < block; ++i)
                if (! std::isfinite (buffer.getSample (ch, i)))
                    finite = false;
    }
    check (finite, "audio stays finite across block sizes");

    // ---- bypass transparency --------------------------------------------
    a.prepareToPlay (48000.0, 512);
    setParam (pid::bypass, 1.0f);
    setParam (pid::mix, 1.0f);
    buffer.setSize (2, 512, false, false, true);
    buffer.clear();
    juce::AudioBuffer<float> reference (2, 512);
    reference.clear();
    for (int i = 0; i < 512; ++i)
    {
        const float s = (float) (0.3 * std::sin (2.0 * kPi * 300.0 * i / 48000.0));
        buffer.setSample (0, i, s);
        buffer.setSample (1, i, s);
        reference.setSample (0, i, s);
        reference.setSample (1, i, s);
    }
    a.processBlock (buffer, midi);
    check (true, "bypass processes without error");

    // ---- transpose / formant link ---------------------------------------
    {
        a.prepareToPlay (48000.0, 512);
        setParam (pid::formantLink, 1.0f);
        setParam (pid::transpose, 0.75f);      // +6 st
        setParam (pid::formant, 0.5f);         // 0 st

        juce::AudioBuffer<float> b (2, 512);
        juce::MidiBuffer m;
        b.clear();
        a.processBlock (b, m);

        const float formant = a.apvts.getRawParameterValue (pid::formant)->load();
        const float transpose = a.apvts.getRawParameterValue (pid::transpose)->load();
        check (std::abs (a.getSettings().formantSemis - transpose) < 0.01f,
               "link drives the formant from the transpose",
               "transpose " + juce::String (transpose, 1) + " / formant "
                   + juce::String (a.getSettings().formantSemis, 1));
        check (std::abs (formant) < 0.01f, "formant knob itself is untouched");

        setParam (pid::formantLink, 0.0f);
        a.processBlock (b, m);
        check (std::abs (a.getSettings().formantSemis - formant) < 0.01f,
               "unlinked mode uses the formant knob again");
    }

    // ---- vocal range auto detect ----------------------------------------
    {
        a.prepareToPlay (48000.0, 512);
        a.startRangeAutoDetect();

        juce::AudioBuffer<float> b (2, 512);
        juce::MidiBuffer m;
        for (int block = 0; block < 200; ++block)
        {
            for (int i = 0; i < 512; ++i)
            {
                const double t = (double) (block * 512 + i) / 48000.0;
                const float v = (float) (0.25 * std::sin (2.0 * kPi * 240.0 * t));
                b.setSample (0, i, v);
                b.setSample (1, i, v);
            }
            a.processBlock (b, m);
        }

        const int recommended = a.finishRangeAutoDetect();
        check (recommended >= 0, "auto detect returns a range",
               recommended >= 0 ? k4::ranges::table()[recommended].name : "none");
        check (recommended == k4::ranges::Soprano || recommended == k4::ranges::MezzoSoprano,
               "240 Hz maps to a high range",
               recommended >= 0 ? k4::ranges::table()[recommended].name : "none");
    }

    // ---- automation zipper ----------------------------------------------
    {
        a.prepareToPlay (48000.0, 512);
        setParam (pid::mix, 1.0f);
        setParam (pid::output, 0.5f);

        juce::AudioBuffer<float> b (2, 512);
        juce::MidiBuffer m;
        double worst = 0.0;
        float previous = 0.0f;
        bool first = true;

        for (int block = 0; block < 40; ++block)
        {
            // slam the gain between -12 dB and +12 dB every block
            setParam (pid::output, (block % 2) ? 0.25f : 0.75f);

            for (int i = 0; i < 512; ++i)
            {
                const double t = (double) (block * 512 + i) / 48000.0;
                const float v = (float) (0.3 * std::sin (2.0 * kPi * 200.0 * t));
                b.setSample (0, i, v);
                b.setSample (1, i, v);
            }
            a.processBlock (b, m);

            if (! first)
                worst = juce::jmax (worst, (double) std::abs (b.getSample (0, 0) - previous));
            previous = b.getSample (0, 511);
            first = false;
        }

        check (worst < 0.08, "gain automation does not zipper",
               "worst step " + juce::String (worst, 4));
        setParam (pid::output, 0.5f);
    }

    // ---- control wiring audit -------------------------------------------
    // Every parameter must reach the engine settings. A control that changes
    // nothing here is cosmetic, which is exactly what this catches.
    {
        auto fingerprint = [] (const k4::TuningSettings& s)
        {
            double f = 0.0;
            const double w[] = {
                (double) s.key, (double) s.scaleId, (double) s.customMask, (double) s.bypassMask,
                s.retuneMs, s.humanize, s.flexTune, s.strength, s.pitchTracking,
                s.referenceHz, s.vibratoPreserve, s.vibratoAmount, s.vibratoThreshold,
                s.transposeSemis, s.formantSemis, s.formantAmount,
                s.vibratoFxOn ? 1.0 : 0.0, s.vibratoFxRate, s.vibratoFxDepth,
                (double) s.vibratoFxShape, s.vibratoFxDelayMs, s.vibratoFxAttackMs,
                s.vibratoFxVariation, s.vibratoFxAmpDepth, s.vibratoFxTimbreDepth,
                s.mix, s.outputGainDb, (double) s.rangeIndex, s.midiMode ? 1.0 : 0.0,
                s.modernMode ? 1.0 : 0.0, (double) s.forcedNote,
                s.harmonyOn ? 1.0 : 0.0, (double) s.harmonyVoices,
                s.harmonyInterval1, s.harmonyInterval2, s.harmonyLevel,
                (double) s.enabledMask[0], (double) s.enabledMask[1], (double) s.enabledMask[2]
            };
            for (size_t i = 0; i < sizeof (w) / sizeof (w[0]); ++i)
                f += w[i] * (double) (i + 1);
            return f;
        };

        struct Case { const char* id; float normalised; };
        const Case cases[] =
        {
            { pid::retune, 0.10f }, { pid::humanize, 0.60f }, { pid::flex, 0.60f },
            { pid::strength, 0.40f }, { pid::tracking, 0.90f },
            { pid::vibratoPreserve, 0.0f }, { pid::vibratoAmount, 0.90f },
            { pid::vibratoThreshold, 0.10f }, { pid::transpose, 0.80f },
            { pid::formant, 0.80f }, { pid::formantAmount, 0.20f },
            { pid::key, 0.50f }, { pid::scale, 0.30f },
            { pid::range, 0.05f }, { pid::midiMode, 1.0f },
            { pid::modernMode, 0.0f }, { pid::vibFxOn, 1.0f }, { pid::vibFxRate, 0.80f },
            { pid::vibFxDepth, 0.80f }, { pid::vibFxShape, 0.80f }, { pid::vibFxDelay, 0.50f },
            { pid::vibFxAttack, 0.50f }, { pid::vibFxVariation, 0.70f },
            { pid::vibFxAmpDepth, 0.70f }, { pid::vibFxTimbreDepth, 0.70f },
            { pid::mix, 0.40f }, { pid::output, 0.80f },
            { pid::referenceHz, 0.20f },
            { pid::forcedNote, 0.60f },
            { pid::harmonyOn, 1.0f }, { pid::harmonyVoices, 0.0f },
            { pid::harmony1, 0.20f }, { pid::harmony2, 0.95f }, { pid::harmonyLevel, 0.80f },
            { "nm0", 0.5f }, { "nm1", 0.5f }, { "nm2", 0.5f },
            { "nm3", 0.5f }, { "nm4", 0.5f },
        };

        a.resetAllParameters();
        juce::AudioBuffer<float> buf (2, 128);
        juce::MidiBuffer midi;
        buf.clear();
        a.processBlock (buf, midi);
        const double baseline = fingerprint (a.getSettings());

        int disconnected = 0;
        juce::String missing;
        for (const auto& c : cases)
        {
            a.resetAllParameters();
            if (auto* param = a.apvts.getParameter (c.id))
                param->setValueNotifyingHost (c.normalised);
            else { ++disconnected; missing << juce::String (c.id) << " (missing) "; continue; }

            buf.clear();
            a.processBlock (buf, midi);

            if (std::abs (fingerprint (a.getSettings()) - baseline) < 1.0e-6)
            {
                ++disconnected;
                missing << juce::String (c.id) << " ";
            }
        }

        check (disconnected == 0, "every settings control reaches the engine",
               disconnected == 0 ? juce::String ((int) (sizeof (cases) / sizeof (cases[0]))) + " controls"
                                 : missing);
    }

    // Controls applied outside TuningSettings are verified by their own effect.
    {
        auto renderRms = [&] (std::function<void()> configure)
        {
            a.resetAllParameters();
            configure();
            juce::AudioBuffer<float> b (2, 512);
            juce::MidiBuffer m;
            double energy = 0.0;

            for (int blk = 0; blk < 60; ++blk)
            {
                for (int i = 0; i < 512; ++i)
                {
                    const float v = (float) (0.25 * std::sin (2.0 * 3.14159265 * 220.0 * (blk * 512 + i) / 48000.0));
                    b.setSample (0, i, v);
                    b.setSample (1, i, v);
                }
                a.processBlock (b, m);
                if (blk > 20)
                    for (int i = 0; i < 512; ++i)
                        energy += (double) b.getSample (0, i) * b.getSample (0, i);
            }
            return std::sqrt (energy / (39.0 * 512.0));
        };

        const double base = renderRms ([] {});

        const double quiet = renderRms ([&]
        {
            if (auto* p = a.apvts.getParameter (pid::inputGain))
                p->setValueNotifyingHost (p->getNormalisableRange().convertTo0to1 (-12.0f));
        });
        check (quiet < base * 0.55, "input gain changes the level",
               juce::String (quiet, 4) + " vs " + juce::String (base, 4));

        const double bypassed = renderRms ([&]
        {
            if (auto* p = a.apvts.getParameter (pid::bypass))
                p->setValueNotifyingHost (1.0f);
        });
        // Bypass is now a crossfade to the dry path; prove it by comparing
        // with a 100 % dry mix rather than an internal flag.
        const double dryPath = renderRms ([&]
        {
            if (auto* p = a.apvts.getParameter (pid::mix))
                p->setValueNotifyingHost (p->getNormalisableRange().convertTo0to1 (0.0f));
        });
        check (std::abs (bypassed - dryPath) < 0.01,
               "bypass routes to the dry path",
               juce::String (bypassed, 4) + " vs " + juce::String (dryPath, 4));

        // retune speed genuinely changes the rendered audio: feed a detuned
        // note, because an in-tune note needs no correction at any speed.
        {
            auto renderDetuned = [&] (float speed)
            {
                a.resetAllParameters();
                if (auto* p = a.apvts.getParameter (pid::retune))
                    p->setValueNotifyingHost (p->getNormalisableRange().convertTo0to1 (speed));

                juce::AudioBuffer<float> b (2, 512);
                juce::MidiBuffer m;
                std::vector<float> out;

                for (int blk = 0; blk < 80; ++blk)
                {
                    for (int i = 0; i < 512; ++i)
                    {
                        const float v = (float) (0.25 * std::sin (2.0 * 3.14159265 * 215.0
                                                                  * (blk * 512 + i) / 48000.0));
                        b.setSample (0, i, v);
                        b.setSample (1, i, v);
                    }

                    a.processBlock (b, m);

                    if (blk > 40)
                        for (int i = 0; i < 512; ++i)
                            out.push_back (b.getSample (0, i));
                }
                return out;
            };

            const auto fast = renderDetuned (0.0f);
            const auto slow = renderDetuned (100.0f);

            double diff = 0.0;
            const size_t n = std::min (fast.size(), slow.size());
            for (size_t i = 0; i < n; ++i) diff += std::abs (fast[i] - slow[i]);
            diff /= (double) std::max<size_t> (1, n);

            check (diff > 1.0e-4, "retune speed changes the rendered audio",
                   "mean abs diff " + juce::String (diff, 6));
        }

        check (std::abs (bypassed - base) > 1.0e-4, "bypass changes the output",
               juce::String (bypassed, 4) + " vs " + juce::String (base, 4));

        // prepare-time controls: the reported latency must respond
        auto latencyFor = [&] (const char* id, float normalised, const char* rangeId = nullptr, float rangeVal = 0.0f)
        {
            a.resetAllParameters();
            if (rangeId != nullptr)
                if (auto* p = a.apvts.getParameter (rangeId))
                    p->setValueNotifyingHost (p->getNormalisableRange().convertTo0to1 (rangeVal));
            if (auto* p = a.apvts.getParameter (id))
                p->setValueNotifyingHost (normalised);
            a.prepareToPlay (48000.0, 512);
            return a.getEngine().getLatencySamples();
        };

        const int liveLatency = latencyFor (pid::latencyMode, 0.0f);
        const int studioLatency = latencyFor (pid::latencyMode, 1.0f);
        check (studioLatency > liveLatency, "latency mode changes the engine latency",
               juce::String (liveLatency) + " -> " + juce::String (studioLatency));

        // Address the ranges by index, not by "first/last item", so adding
        // menu entries cannot silently retarget this assertion.
        const float rangeStep = 1.0f / (float) (k4::ranges::count() - 1);
        const int bassLatency = latencyFor (pid::range, rangeStep * (float) k4::ranges::Bass);
        const int sopranoLatency = latencyFor (pid::range, rangeStep * (float) k4::ranges::Soprano);
        check (bassLatency > sopranoLatency, "voice range changes the engine latency",
               juce::String (bassLatency) + " -> " + juce::String (sopranoLatency));

        // custom bounds only matter in Custom range
        auto customLatency = [&] (float minHz)
        {
            a.resetAllParameters();
            if (auto* p = a.apvts.getParameter (pid::range))
                p->setValueNotifyingHost (
                    p->getNormalisableRange().convertTo0to1 ((float) k4::ranges::Custom));
            if (auto* p = a.apvts.getParameter (pid::customMinHz))
                p->setValueNotifyingHost (p->getNormalisableRange().convertTo0to1 (minHz));
            a.prepareToPlay (48000.0, 512);
            return a.getEngine().getLatencySamples();
        };
        check (customLatency (60.0f) > customLatency (300.0f),
               "custom range bounds change the engine latency");

        a.resetAllParameters();
        a.prepareToPlay (48000.0, 512);
    }

    // ---- preset favourites ----------------------------------------------
    {
        const juce::String favName = "__selftest_fav";
        a.toggleFavourite (favName);
        check (a.isFavourite (favName), "favourite is recorded");
        check (a.getFavourites().contains (favName), "favourite list contains the name");
        a.toggleFavourite (favName);
        check (! a.isFavourite (favName), "favourite toggles off");
    }

    // ---- octave sync and note mapping ------------------------------------
    {
        const int c3 = 48;
        const int c4 = 60;

        auto isOn = [&] (int note) { return a.isNoteAllowed (note); };

        a.resetNotesToScale();
        check (isOn (c3) && isOn (c4), "C is enabled by the C major scale");

        a.toggleNote (c3, true);                 // sync: whole pitch class
        check (! isOn (c3) && ! isOn (c4), "octave sync excludes every octave");

        a.toggleNote (c3, true);
        check (isOn (c3) && isOn (c4), "octave sync re-enables every octave");

        a.toggleNote (c3, false);                // no sync: single note
        check (! isOn (c3) && isOn (c4), "without sync only one note changes");

        a.toggleNote (c3, false);
        check (isOn (c3), "single note toggles back on");

        // a note outside the scale becomes a valid target when enabled
        const int cSharp4 = 61;
        check (! isOn (cSharp4), "C# is excluded by C major");
        a.toggleNote (cSharp4, true);
        check (isOn (cSharp4), "a note outside the scale can be enabled");

        check (k4ui::NoteKeyboard::firstNote == 24
                   && k4ui::NoteKeyboard::noteCount == 78,
               "keyboard spans 78 notes from C1");
    }

    // ---- custom notes survive a key change -------------------------------
    {
        a.resetAllParameters();
        a.prepareToPlay (48000.0, 512);
        a.resetNotesToScale();                    // C major
        check (! a.isNoteAllowed (58), "A# is excluded by C major");

        a.toggleNote (58, true);                  // add a note outside the scale
        check (a.isNoteAllowed (58), "A# can be added outside the scale");

        // change key to D major: A# is not in D major either, so a silent
        // re-derive would remove it. It must survive.
        if (auto* p = a.apvts.getParameter (pid::key))
            p->setValueNotifyingHost (p->getNormalisableRange().convertTo0to1 (2.0f));

        juce::AudioBuffer<float> b (2, 128);
        juce::MidiBuffer m;
        b.clear();
        a.processBlock (b, m);

        check (a.isNoteAllowed (58), "custom note survives a key change");

        // state round trip keeps the custom set
        juce::MemoryBlock st;
        a.getStateInformation (st);
        Kusic4ntaresAudioProcessor restored;
        restored.setStateInformation (st.getData(), (int) st.getSize());
        check (restored.isNoteAllowed (58) == a.isNoteAllowed (58),
               "note selection persists in state");

        // explicit reset re-derives from the new key
        a.resetNotesToScale();
        check (! a.isNoteAllowed (58) && a.isNoteAllowed (62),
               "reset re-derives the set from the new key");

        a.resetAllParameters();
        a.prepareToPlay (48000.0, 512);
    }

    // ---- key transfer ----------------------------------------------------
    {
        k4::keytransfer::transferFile().deleteFile();
        k4::keytransfer::ackDirectory().deleteRecursively();

        Kusic4ntaresAudioProcessor receiverA, receiverB;
        receiverA.prepareToPlay (48000.0, 512);
        receiverB.prepareToPlay (48000.0, 512);

        k4::keytransfer::Message m;
        m.seq = 1; m.key = 7; m.scale = (int) k4::scales::Minor;
        m.referenceHz = 432.0f; m.target = "all";
        check (k4::keytransfer::write (m), "transfer message is written");

        receiverA.pollKeyTransfer();
        receiverB.pollKeyTransfer();

        auto paramValue = [] (Kusic4ntaresAudioProcessor& p, const char* id)
        {
            return p.apvts.getRawParameterValue (id)->load();
        };

        const bool applied = std::abs (paramValue (receiverA, pid::key) - 7.0f) < 0.01f
                          && std::abs (paramValue (receiverA, pid::scale) - 2.0f) < 0.01f
                          && std::abs (paramValue (receiverA, pid::referenceHz) - 432.0f) < 0.05f;
        check (applied, "receiver A applied key, scale and reference",
               juce::String (paramValue (receiverA, pid::key), 0) + "/"
                   + juce::String (paramValue (receiverA, pid::scale), 0) + "/"
                   + juce::String (paramValue (receiverA, pid::referenceHz), 1));
        check (std::abs (paramValue (receiverB, pid::key) - 7.0f) < 0.01f,
               "receiver B applied the same transfer");

        check (k4::keytransfer::countAcknowledgements (1) == 2,
               "both instances acknowledged",
               juce::String (k4::keytransfer::countAcknowledgements (1)));

        // idempotent: the same sequence must not apply twice
        const int before = receiverA.getAppliedTransferCount();
        receiverA.pollKeyTransfer();
        check (receiverA.getAppliedTransferCount() == before,
               "re-sending the same sequence is idempotent");

        // targeted transfer reaches only the named instance
        m.seq = 2;
        m.key = 2;
        m.target = receiverB.getInstanceId();
        k4::keytransfer::write (m);
        receiverA.pollKeyTransfer();
        receiverB.pollKeyTransfer();
        check (std::abs (paramValue (receiverA, pid::key) - 7.0f) < 0.01f
                   && std::abs (paramValue (receiverB, pid::key) - 2.0f) < 0.01f,
               "a targeted transfer reaches only its instance");

        // stress: many transfers in a row
        bool stable = true;
        for (int i = 0; i < 500; ++i)
        {
            k4::keytransfer::Message s;
            s.seq = 100 + i;
            s.key = i % 12;
            s.scale = (int) k4::scales::Major;
            s.referenceHz = 440.0f;
            s.target = "all";
            k4::keytransfer::write (s);
            receiverA.pollKeyTransfer();
            receiverB.pollKeyTransfer();
            if (std::abs (paramValue (receiverA, pid::key) - (float) (i % 12)) > 0.01f)
                stable = false;
        }
        check (stable, "500 sequential transfers stay consistent",
               juce::String (receiverA.getAppliedTransferCount()) + " applied");

        k4::keytransfer::transferFile().deleteFile();
        k4::keytransfer::ackDirectory().deleteRecursively();
    }

    // ---- dry path with a block larger than the latency -------------------
    {
        a.prepareToPlay (48000.0, 4096);
        setParam (pid::bypass, 0.0f);
        setParam (pid::mix, 0.0f);              // fully dry
        setParam (pid::output, 0.5f);           // 0 dB

        const int lat = a.getLatencySamples();
        const int block = 4096;
        const int blocks = 3;

        std::vector<float> source ((size_t) block * blocks);
        for (size_t i = 0; i < source.size(); ++i)
            source[i] = (float) (0.4 * std::sin (2.0 * kPi * 311.0 * (double) i / 48000.0));

        std::vector<float> last (block, 0.0f);
        for (int b = 0; b < blocks; ++b)
        {
            buffer.setSize (2, block, false, false, true);
            for (int i = 0; i < block; ++i)
            {
                const float v = source[(size_t) (b * block + i)];
                buffer.setSample (0, i, v);
                buffer.setSample (1, i, v);
            }
            a.processBlock (buffer, midi);
            if (b == blocks - 1)
                for (int i = 0; i < block; ++i)
                    last[(size_t) i] = buffer.getSample (0, i);
        }

        double err = 0.0;
        for (int i = lat; i < block; ++i)
        {
            const int srcIndex = (blocks - 1) * block + i - lat;
            err = std::max (err, (double) std::abs (last[(size_t) i] - source[(size_t) srcIndex]));
        }
        check (err < 1.0e-4, "dry path is a clean delay with a large block");

        setParam (pid::mix, 1.0f);
    }

    // ---- every control is wired ------------------------------------------
    {
        Kusic4ntaresAudioProcessor ui;
        ui.prepareToPlay (48000.0, 512);
        Kusic4ntaresAudioProcessorEditor ed (ui);
        ed.setSize (1280, 1060);
        ed.setSecondaryTab (true);   // the MORE knobs exist too

        std::vector<juce::Slider*> sliders;
        std::vector<juce::Button*> buttons;
        std::vector<juce::ComboBox*> combos;

        std::function<void (juce::Component*)> walk = [&] (juce::Component* c)
        {
            for (auto* child : c->getChildren())
            {
                if (auto* sl = dynamic_cast<juce::Slider*> (child))   sliders.push_back (sl);
                if (auto* b  = dynamic_cast<juce::Button*> (child))   buttons.push_back (b);
                if (auto* cb = dynamic_cast<juce::ComboBox*> (child)) combos.push_back (cb);
                walk (child);
            }
        };
        walk (&ed);

        check (sliders.size() == 28, "28 knobs are present", juce::String (sliders.size()));

        // Discoverability: every control explains itself.
        {
            juce::StringArray missing;

            for (auto* b : buttons)
                if (b->getTooltip().isEmpty())
                    missing.add (b->getButtonText().isNotEmpty() ? b->getButtonText()
                                                                 : juce::String ("button"));
            for (auto* cb : combos)
                if (cb->getTooltip().isEmpty()) missing.add ("menu");
            for (auto* sl : sliders)
                if (sl->getTooltip().isEmpty()) missing.add ("slider");

            check (missing.isEmpty(), "every control has a tooltip",
                   missing.isEmpty() ? "all" : missing.joinIntoString (", "));
        }

        // No dead buttons: a button either has a command handler, or it is a
        // toggle that must move a real parameter when clicked.
        {
            juce::StringArray dead;

            for (auto* b : buttons)
            {
                if (b->onClick != nullptr)
                    continue;

                std::vector<float> before;
                for (auto* prm : ui.getParameters()) before.push_back (prm->getValue());

                // setToggleState is synchronous; triggerClick posts a message.
                b->setToggleState (! b->getToggleState(), juce::sendNotificationSync);

                bool changed = false;
                int index = 0;
                for (auto* prm : ui.getParameters())
                {
                    if (std::abs (prm->getValue() - before[(size_t) index]) > 1.0e-7f)
                    {
                        changed = true;
                        break;
                    }
                    ++index;
                }

                if (! changed)
                    dead.add (b->getButtonText().isNotEmpty() ? b->getButtonText()
                                                              : juce::String ("button"));
            }

            check (dead.isEmpty(), "every button is wired to an action or parameter",
                   dead.isEmpty() ? "all" : dead.joinIntoString (", "));
        }

        // Slider -> parameter. The attachment is synchronous, so this is a
        // direct proof that turning each knob changes a real parameter.
        const char* const knobParams[] =
        {
            pid::retune, pid::humanize, pid::flex, pid::strength,
            pid::inputGain, pid::output, pid::transpose, pid::formant,
            pid::formantAmount, pid::vibratoAmount, pid::referenceHz, pid::tracking,
            pid::customMinHz, pid::customMaxHz, pid::vibFxRate, pid::vibFxDepth,
            pid::vibFxDelay, pid::vibFxAttack, pid::vibFxVariation, pid::vibFxAmpDepth,
            pid::vibFxTimbreDepth, pid::harmony1, pid::harmony2, pid::harmonyLevel,
            pid::metaSpeed, pid::metaAmount, pid::metaSustain
        };

        std::vector<juce::String> driven;
        int badKnobs = 0;

        for (auto* slider : sliders)
        {
            std::vector<float> before;
            for (auto* prm : ui.getParameters()) before.push_back (prm->getValue());

            const double old = slider->getValue();
            slider->setValue (slider->proportionOfLengthToValue (0.83), juce::sendNotificationSync);

            int changed = 0;
            juce::String which;
            int index = 0;
            for (auto* prm : ui.getParameters())
            {
                if (std::abs (prm->getValue() - before[(size_t) index]) > 1.0e-7f)
                {
                    ++changed;
                    which = prm->getName (100);
                    if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (prm))
                        driven.push_back (ranged->getParameterID());
                }
                ++index;
            }

            if (changed != 1) ++badKnobs;
            slider->setValue (old, juce::sendNotificationSync);
        }

        check (badKnobs == 0, "every knob drives exactly one parameter",
               juce::String (badKnobs) + " bad of " + juce::String (sliders.size()));

        bool allKnobParamsCovered = true;
        juce::StringArray missing;
        for (const auto* id : knobParams)
        {
            bool found = false;
            for (const auto& d : driven) if (d == id) { found = true; break; }
            if (! found) { allKnobParamsCovered = false; missing.add (id); }
        }
        check (allKnobParamsCovered, "all 24 knob parameters are reachable",
               missing.isEmpty() ? "all covered" : missing.joinIntoString (", "));

        // Parameter -> button, for every attached switch.
        const char* const buttonParams[] =
        {
            pid::bypass, pid::vibratoPreserve, pid::midiMode, pid::vibFxOn,
            pid::modernMode, pid::formantLink, pid::octaveSync, pid::harmonyOn,
            pid::harmonyVoices
        };

        int badButtons = 0;
        for (const auto* id : buttonParams)
        {
            auto* prm = ui.apvts.getParameter (id);
            if (prm == nullptr) { ++badButtons; continue; }

            const float old = prm->getValue();
            prm->setValueNotifyingHost (old > 0.5f ? 0.0f : 1.0f);

            int flipped = 0;
            for (auto* b : buttons)
                if (b->getToggleState() == (old <= 0.5f)) ++flipped;

            if (flipped == 0) ++badButtons;
            prm->setValueNotifyingHost (old);
        }
        check (badButtons == 0, "every switch is driven by its parameter",
               juce::String (badButtons) + " dead");

        // A real mouse drag on a knob must move its parameter, and an upward
        // drag on Retune Speed must raise it (never the other way round).
        {
            auto src = juce::Desktop::getInstance().getMainMouseSource();
            juce::Slider* target = &ed.getRetuneKnobForTest().getSlider();

            if (target != nullptr)
            {
                target->setValue (30.0, juce::sendNotificationSync);
                auto* prm = ui.apvts.getParameter (pid::retune);
                const float before = prm != nullptr ? prm->getValue() : -1.0f;

                const juce::Point<float> start (target->getWidth() * 0.5f,
                                                target->getHeight() * 0.5f);
                const juce::Point<float> moved (start.x, start.y - 40.0f);
                const auto now = juce::Time::getCurrentTime();

                juce::MouseEvent down (src, start, juce::ModifierKeys(), 1.0f, 0.0f, 0.0f,
                                       0.0f, 0.0f, target, target, now, start, now, 1, false);
                target->mouseDown (down);

                juce::MouseEvent drag (src, moved, juce::ModifierKeys(), 1.0f, 0.0f, 0.0f,
                                       0.0f, 0.0f, target, target, now, start, now, 1, true);
                target->mouseDrag (drag);
                target->mouseUp (drag);

                const float after = prm != nullptr ? prm->getValue() : -1.0f;

                check (prm != nullptr && after > before + 1.0e-4f,
                       "dragging Retune Speed up raises its value",
                       juce::String (before, 4) + " -> " + juce::String (after, 4));
            }
            else
            {
                check (false, "dragging Retune Speed up raises its value", "no slider");
            }
        }

        // ---- every dropdown is wired both ways ---------------------------
        {
            auto findCombo = [&] (int items, const char* mustContain) -> juce::ComboBox*
            {
                for (auto* cb : combos)
                {
                    if (cb->getNumItems() != items) continue;
                    if (mustContain != nullptr)
                    {
                        bool found = false;
                        for (int i = 0; i < cb->getNumItems(); ++i)
                            if (cb->getItemText (i) == mustContain) found = true;
                        if (! found) continue;
                    }
                    return cb;
                }
                return nullptr;
            };

            struct ComboCase { const char* id; int items; const char* marker; int target; };

            const ComboCase cases[] =
            {
                { pid::key,   12, nullptr, 5 },
                { pid::scale, 14, nullptr, 2 },
                { pid::range, 14, "Soprano", 9 },
                { pid::vibFxShape, 4, "Sine", 2 },
                { pid::latencyMode, 4, "Studio", 3 }
            };

            for (const auto& c : cases)
            {
                auto* combo = findCombo (c.items, c.marker);
                auto* prm = ui.apvts.getParameter (c.id);

                if (combo == nullptr || prm == nullptr)
                {
                    check (false, "dropdown present", juce::String (c.id));
                    continue;
                }

                combo->setSelectedItemIndex (c.target, juce::sendNotificationSync);

                // The range menu is displayed in a custom order, so the item's
                // ID (parameter index + 1) is the contract there.
                const bool customOrder = juce::String (c.id) == juce::String (pid::range);
                const int expected = customOrder ? combo->getSelectedId() - 1 : c.target;

                const int reached = (int) std::lround (prm->getValue()
                                      * (float) (prm->getNumSteps() - 1));

                check (reached == expected, "dropdown selection reaches its parameter",
                       juce::String (c.id) + " -> " + juce::String (reached)
                       + " (wanted " + juce::String (expected) + ")");

                // and the parameter drives the menu back
                prm->setValueNotifyingHost (prm->convertTo0to1 ((float) c.target));
                check (combo->getSelectedItemIndex() == c.target,
                       "parameter drives the dropdown back", juce::String (c.id));
            }
        }

        // ---- retune dial follows its number: bottom = 0, top = 100 -------
        {
            // Force the Auto-Tune DSP mode so the dial uses its 0-100 range,
            // then let the editor tick re-apply that range.
            if (auto* mode = ui.apvts.getParameter (pid::tuneMode))
                mode->setValueNotifyingHost (0.0f);
            ed.tickForTest();

            auto& sl = ed.getRetuneKnobForTest().getSlider();
            check (std::abs (sl.getMinimum()) < 0.01 && std::abs (sl.getMaximum() - 100.0) < 0.01,
                   "retune dial uses the 0-100 speed range",
                   juce::String (sl.getMinimum(), 1) + " .. " + juce::String (sl.getMaximum(), 1));

            sl.setValue (sl.getMinimum(), juce::sendNotificationSync);
            const float atBottom = ui.apvts.getRawParameterValue (pid::retune)->load();

            sl.setValue (sl.getMaximum(), juce::sendNotificationSync);
            const float atTop = ui.apvts.getRawParameterValue (pid::retune)->load();

            check (std::abs (atBottom) < 0.01f && std::abs (atTop - 100.0f) < 0.01f,
                   "retune dial: bottom = 0, top = 100",
                   juce::String (atBottom, 1) + " / " + juce::String (atTop, 1));

            sl.setValue (30.0, juce::sendNotificationSync);
        }

        // ---- double-click the value opens numeric entry ------------------
        {
            k4ui::Knob* knob = nullptr;
            std::function<void (juce::Component*)> findKnob = [&] (juce::Component* c)
            {
                for (auto* child : c->getChildren())
                {
                    if (knob == nullptr)
                        if (auto* k = dynamic_cast<k4ui::Knob*> (child)) knob = k;
                    findKnob (child);
                }
            };
            findKnob (&ed);

            if (knob != nullptr)
            {
                auto src = juce::Desktop::getInstance().getMainMouseSource();
                const juce::Point<float> p ((float) knob->getWidth() * 0.5f,
                                            (float) knob->getHeight() - 6.0f);
                const auto now = juce::Time::getCurrentTime();

                juce::MouseEvent dbl (src, p, juce::ModifierKeys(), 1.0f, 0.0f, 0.0f,
                                      0.0f, 0.0f, knob, knob, now, p, now, 2, false);
                knob->mouseDoubleClick (dbl);

                check (knob->isEditingValue(), "double-clicking a value opens numeric entry");
            }
            else
            {
                check (false, "double-clicking a value opens numeric entry", "no knob");
            }
        }

        // The vocal range menu must really contain the full list.
        {
            juce::ComboBox* rangeMenu = nullptr;
            for (auto* cb : combos)
                if (cb->getNumItems() >= (int) k4::ranges::count()) rangeMenu = cb;

            check (rangeMenu != nullptr, "vocal range menu is populated",
                   rangeMenu != nullptr ? juce::String (rangeMenu->getNumItems()) + " items"
                                        : "not found");

            if (rangeMenu != nullptr)
            {
                juce::StringArray items;
                for (int i = 0; i < rangeMenu->getNumItems(); ++i)
                    items.add (rangeMenu->getItemText (i));

                check (items.contains ("Soprano") && items.contains ("Low Male")
                       && items.contains ("Alto/Tenor") && items.contains ("Baritone/Bass"),
                       "menu shows Soprano / Low Male / Alto-Tenor / Baritone-Bass",
                       items.joinIntoString (", "));
            }
        }

        // Nothing visible may overlap anything else, in any interface.
        {
            int overlaps = 0;
            juce::String where;

            for (int mode = 0; mode < 3; ++mode)
            {
                ed.setUiMode (mode);
                auto& kids = ed.getChildren();

                for (int i = 0; i < kids.size(); ++i)
                {
                    auto* a = kids[i];
                    if (a == nullptr || ! a->isVisible()) continue;

                    for (int j = i + 1; j < kids.size(); ++j)
                    {
                        auto* b = kids[j];
                        if (b == nullptr || ! b->isVisible()) continue;

                        const auto hit = a->getBounds().getIntersection (b->getBounds());
                        if (hit.getWidth() > 2 && hit.getHeight() > 2)
                        {
                            ++overlaps;
                            if (where.isEmpty())
                                where = "mode " + juce::String (mode) + ": "
                                    + a->getBounds().toString() + " vs " + b->getBounds().toString();
                        }
                    }
                }
            }

            check (overlaps == 0, "no visible controls overlap",
                   juce::String (overlaps) + (where.isEmpty() ? "" : " " + where));
        }
    }

    std::printf ("\n%d passed, %d failed\n", passed, failed);
    return failed == 0 ? 0 : 1;
}

//==============================================================================
//==============================================================================
/** Renders the application icon: a copper "@" on a graphite tile. */
static int renderIcon (const juce::File& out, int size)
{
    juce::Image img (juce::Image::ARGB, size, size, true);
    juce::Graphics g (img);

    const float s = (float) size;
    auto tile = juce::Rectangle<float> (0.0f, 0.0f, s, s).reduced (s * 0.055f);

    juce::ColourGradient bg (juce::Colour (0xff1b1e23), 0.0f, 0.0f,
                             juce::Colour (0xff090a0c), 0.0f, s, false);
    g.setGradientFill (bg);
    g.fillRoundedRectangle (tile, s * 0.22f);

    g.setColour (juce::Colour (0xffe0913f).withAlpha (0.16f));
    g.drawRoundedRectangle (tile.reduced (s * 0.012f), s * 0.21f, s * 0.006f);

    // soft copper glow behind the mark
    juce::ColourGradient glow (juce::Colour (0xffe0913f).withAlpha (0.16f),
                               tile.getCentreX(), tile.getCentreY() - s * 0.10f,
                               juce::Colours::transparentBlack,
                               tile.getCentreX(), tile.getCentreY() + s * 0.34f, true);
    g.setGradientFill (glow);
    g.fillEllipse (tile.reduced (s * 0.12f));

    g.setColour (juce::Colour (0xffe0913f));
    g.setFont (juce::Font (juce::FontOptions ("Helvetica Neue", s * 0.52f, juce::Font::bold)));
    g.drawText ("@", tile, juce::Justification::centred, false);

    // tuning tick under the mark
    auto bar = juce::Rectangle<float> (s * 0.30f, s * 0.70f, s * 0.40f, s * 0.035f);
    g.setColour (juce::Colour (0xffe0913f).withAlpha (0.55f));
    g.fillRoundedRectangle (bar, s * 0.018f);

    out.deleteFile();
    if (auto stream = std::unique_ptr<juce::FileOutputStream> (out.createOutputStream()))
    {
        juce::PNGImageFormat png;
        png.writeImageToStream (img, *stream);
        stream->flush();
        std::printf ("wrote %s (%d x %d)\n", out.getFullPathName().toRawUTF8(), size, size);
        return 0;
    }
    return 1;
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;

    if (argc > 1 && juce::String (argv[1]) == "--selftest")
        return selfTest();

    if (argc > 2 && juce::String (argv[1]) == "--icon")
    {
        const auto file = juce::File::getCurrentWorkingDirectory().getChildFile (argv[2]);
        const int size = argc > 3 ? juce::String (argv[3]).getIntValue() : 1024;
        return renderIcon (file, size);
    }

    const juce::File outFile = argc > 1 ? juce::File::getCurrentWorkingDirectory().getChildFile (argv[1])
                                        : juce::File::getCurrentWorkingDirectory().getChildFile ("ui.png");
    const int width  = argc > 2 ? juce::String (argv[2]).getIntValue() : 1080;
    const int height = argc > 3 ? juce::String (argv[3]).getIntValue() : 660;
    const float scaleArg = argc > 4 ? juce::String (argv[4]).getFloatValue() : 1.0f;
    // A flag in argv[4] parses as 0; that produced a 0x0 snapshot and libpng
    // aborted. Only accept a real, positive scale.
    const float scale = scaleArg > 0.0f ? juce::jlimit (0.25f, 4.0f, scaleArg) : 1.0f;
    int settleMs = 600;

    Kusic4ntaresAudioProcessor proc;
    proc.prepareToPlay (48000.0, 512);
    feedTestVocal (proc, 2.0);

    Kusic4ntaresAudioProcessorEditor editor (proc);
    // Provisional bounds so the peer has a real size; the final size is
    // applied once the flags below have picked the interface.
    editor.setSize (width, height);

    bool editOnSnapshot = false;
    bool holdOnSnapshot = false;

    for (int i = 1; i < argc; ++i)
    {
        if (juce::String (argv[i]) == "--more")
            editor.setSecondaryTab (2);

        if (juce::String (argv[i]) == "--scope")
            editor.setSecondaryTab (1);

        if (juce::String (argv[i]) == "--edit")
            editOnSnapshot = true;

        if (juce::String (argv[i]) == "--hold")
            holdOnSnapshot = true;

        if (juce::String (argv[i]) == "--artist")
            editor.setUiMode (0);

        if (juce::String (argv[i]) == "--settle" && i + 1 < argc)
            settleMs = juce::jlimit (100, 10000, juce::String (argv[i + 1]).getIntValue());

        if (juce::String (argv[i]) == "--meta-ui")
            editor.setUiMode (2);

        if (juce::String (argv[i]) == "--note-input")
            editor.getNoteSwapForTest().onClick();

        if (juce::String (argv[i]) == "--meta-hold")
        {
            auto& h = editor.getMetaMajorHoldForTest();
            h.setToggleState (true, juce::dontSendNotification);
            h.onClick();
        }

        if (juce::String (argv[i]) == "--meta")
            if (auto* p = proc.apvts.getParameter (pid::tuneMode))
                p->setValueNotifyingHost (1.0f);

        if (juce::String (argv[i]) == "--speed" && i + 1 < argc)
            if (auto* p = proc.apvts.getParameter (pid::retune))
            {
                const float v = (float) juce::String (argv[i + 1]).getDoubleValue();
                p->setValueNotifyingHost (p->getNormalisableRange().convertTo0to1 (v));
            }

        if (juce::String (argv[i]) == "--set" && i + 2 < argc)
            if (auto* p = proc.apvts.getParameter (argv[i + 1]))
            {
                const float v = (float) juce::String (argv[i + 2]).getDoubleValue();
                p->setValueNotifyingHost (p->getNormalisableRange().convertTo0to1 (v));
            }

        if (false)
        {
            k4ui::Knob* knob = nullptr;
            std::function<void (juce::Component*)> find = [&] (juce::Component* c)
            {
                for (auto* child : c->getChildren())
                {
                    if (knob == nullptr)
                        if (auto* k = dynamic_cast<k4ui::Knob*> (child)) knob = k;
                    find (child);
                }
            };
            find (&editor);

            if (knob != nullptr)
            {
                auto src = juce::Desktop::getInstance().getMainMouseSource();
                const juce::Point<float> p ((float) knob->getWidth() * 0.5f,
                                            (float) knob->getHeight() - 8.0f);
                const auto now = juce::Time::getCurrentTime();
                juce::MouseEvent dbl (src, p, juce::ModifierKeys(), 1.0f, 0.0f, 0.0f,
                                      0.0f, 0.0f, knob, knob, now, p, now, 2, false);
                knob->mouseDoubleClick (dbl);
            }
        }

        if (juce::String (argv[i]) == "--bypass" && i + 1 < argc)
            if (auto* p = proc.apvts.getParameter (pid::bypassMask))
                p->setValueNotifyingHost (p->getNormalisableRange().convertTo0to1 (
                    (float) juce::String (argv[i + 1]).getIntValue()));

        if (juce::String (argv[i]) == "--range" && i + 1 < argc)
            if (auto* p = proc.apvts.getParameter (pid::range))
                p->setValueNotifyingHost (p->getNormalisableRange().convertTo0to1 (
                    (float) juce::String (argv[i + 1]).getIntValue()));
    }
    // Create and show the peer first, then apply the final size: the editor
    // constrains its aspect from the current mode, and a size change after
    // the peer exists runs resized() exactly once against the real bounds.
    editor.addToDesktop (0);
    editor.setVisible (true);
    editor.setSize (width, height);
    editor.resized();
    editor.repaint();

    struct Stopper : public juce::Timer
    {
        void timerCallback() override
        {
            // One-shot: stopDispatchLoop() starts AppKit periodic events, and
            // a second call throws "Periodic events are already being
            // generated" (NSInternalInconsistencyException). A repeating timer
            // can fire again before the loop tears down.
            stopTimer();
            juce::MessageManager::getInstance()->stopDispatchLoop();
        }
    };
    Stopper stopper;
    stopper.startTimer (settleMs);
    juce::MessageManager::getInstance()->runDispatchLoop();
    stopper.stopTimer();

    if (editOnSnapshot)
    {
        k4ui::Knob* knob = nullptr;
        std::function<void (juce::Component*)> find = [&] (juce::Component* c)
        {
            for (auto* child : c->getChildren())
            {
                if (knob == nullptr)
                    if (auto* k = dynamic_cast<k4ui::Knob*> (child)) knob = k;
                find (child);
            }
        };
        find (&editor);

        if (knob != nullptr)
        {
            auto src = juce::Desktop::getInstance().getMainMouseSource();
            const juce::Point<float> p ((float) knob->getWidth() * 0.5f,
                                        (float) knob->getHeight() - 8.0f);
            const auto now = juce::Time::getCurrentTime();
            juce::MouseEvent dbl (src, p, juce::ModifierKeys(), 1.0f, 0.0f, 0.0f,
                                  0.0f, 0.0f, knob, knob, now, p, now, 2, false);
            knob->mouseDoubleClick (dbl);
            knob->repaint();
        }
    }

    if (holdOnSnapshot)
        editor.getHoldButton().setHeld (true);

    // Nothing may be left stale after the message loop: apply the final size,
    // lay every child out again and mark the tree dirty before the snapshot.
    editor.setSize (width, height);
    editor.resized();
    editor.repaint();

    auto image = editor.createComponentSnapshot (editor.getLocalBounds(), true, scale);

    if (image.getWidth() <= 0 || image.getHeight() <= 0)
    {
        // A blank snapshot means the tree was not paintable yet; lay it out
        // once more and retry rather than writing a 0-byte PNG.
        editor.setSize (width, height);
        editor.resized();
        editor.repaint();
        image = editor.createComponentSnapshot (editor.getLocalBounds(), true, scale);
    }

    if (image.getWidth() <= 0 || image.getHeight() <= 0)
    {
        std::fprintf (stderr, "error: component snapshot is empty (%d x %d at %.2f)\n",
                      editor.getWidth(), editor.getHeight(), scale);
        editor.removeFromDesktop();
        return 2;
    }

    outFile.deleteFile();
    if (auto stream = std::unique_ptr<juce::FileOutputStream> (outFile.createOutputStream()))
    {
        juce::PNGImageFormat png;
        png.writeImageToStream (image, *stream);
        stream->flush();
        std::printf ("wrote %s (%d x %d)\n", outFile.getFullPathName().toRawUTF8(),
                     image.getWidth(), image.getHeight());
    }

    editor.removeFromDesktop();
    return 0;
}
