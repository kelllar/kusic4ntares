// Offscreen renderer for the KeyFinder UI.
#include <JuceHeader.h>
#include "keyfinder/KeyFinderProcessor.h"
#include "keyfinder/KeyFinderEditor.h"

static constexpr double kPi = 3.14159265358979323846;

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;

    const juce::File out = juce::File::getCurrentWorkingDirectory()
        .getChildFile (argc > 1 ? argv[1] : "keyfinder.png");
    const int w = argc > 2 ? juce::String (argv[2]).getIntValue() : 520;
    const int h = argc > 3 ? juce::String (argv[3]).getIntValue() : 470;

    KeyFinderProcessor proc;
    proc.prepareToPlay (48000.0, 512);

    // feed a C major chord so the display has something real to show
    {
        juce::AudioBuffer<float> b (2, 512);
        juce::MidiBuffer m;
        const double freqs[] = { 261.63, 329.63, 392.00, 523.25 };
        for (int blk = 0; blk < 200; ++blk)
        {
            for (int i = 0; i < 512; ++i)
            {
                const double t = (double) (blk * 512 + i) / 48000.0;
                double v = 0.0;
                for (double f : freqs) v += std::sin (2.0 * kPi * f * t);
                const float s = (float) (v * 0.06);
                b.setSample (0, i, s);
                b.setSample (1, i, s);
            }
            proc.processBlock (b, m);
        }
    }

    KeyFinderEditor editor (proc);
    editor.setSize (w, h);
    editor.addToDesktop (0);
    editor.setVisible (true);

    struct Stopper : juce::Timer
    {
        void timerCallback() override { juce::MessageManager::getInstance()->stopDispatchLoop(); }
    };
    Stopper stopper;
    stopper.startTimer (500);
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
