// REA Tech offline renderer.
//
// Graph Mode and time correction are not real-time insert features: they edit
// audio that has already been played. This tool is the separate offline
// workflow for them. It loads a WAV, applies a drawn pitch curve with unlimited
// lookahead, and writes the result.
//
//   reat-tech-render input.wav curve.txt output.wav [key] [scale] [retuneMs]
//
// curve.txt holds one point per line: "<seconds> <midi-cents>"
// e.g.
//   0.0   6000      // C4 at the start
//   2.5   6200      // D4 after 2.5 s
//
// Omit the curve file (or pass "-") to render with the normal scale targeting.

#include <JuceHeader.h>
#include "dsp/TuningEngine.h"

#include <cstdio>
#include <vector>

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;

    if (argc < 4)
    {
        std::printf ("usage: reat-tech-render input.wav curve.txt output.wav "
                     "[key] [scale] [retuneMs]\n");
        return 2;
    }

    const juce::File inFile = juce::File::getCurrentWorkingDirectory().getChildFile (argv[1]);
    const juce::String curveArg = argv[2];
    const juce::File outFile = juce::File::getCurrentWorkingDirectory().getChildFile (argv[3]);

    juce::AudioFormatManager formats;
    formats.registerBasicFormats();

    std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (inFile));
    if (reader == nullptr)
    {
        std::printf ("cannot read %s\n", inFile.getFullPathName().toRawUTF8());
        return 1;
    }

    const double fs = reader->sampleRate;
    const int channels = juce::jlimit (1, 2, (int) reader->numChannels);
    const int64_t total = reader->lengthInSamples;

    std::vector<float> input ((size_t) total * (size_t) channels);
    {
        std::vector<float*> dest ((size_t) channels);
        for (int c = 0; c < channels; ++c)
            dest[(size_t) c] = &input[(size_t) c * (size_t) total];
        reader->read (dest.data(), channels, 0, (int) total);
    }

    k4::TuningEngine engine;
    engine.prepare (fs, 512, channels, k4::ranges::Tenor, k4::latencyModes::Standard);

    k4::TuningSettings s;
    s.scaleId = argc > 5 ? juce::String (argv[5]).getIntValue() : (int) k4::scales::Chromatic;
    s.key = argc > 4 ? juce::String (argv[4]).getIntValue() : 0;
    s.retuneMs = argc > 6 ? juce::String (argv[6]).getFloatValue() : 0.0f;
    s.formantAmount = 100.0f;
    engine.setSettings (s);

    // Preload the curve: offline, the whole target is known in advance.
    if (curveArg != "-" && curveArg.isNotEmpty())
    {
        const juce::File curveFile = juce::File::getCurrentWorkingDirectory().getChildFile (curveArg);
        if (curveFile.existsAsFile())
        {
            juce::StringArray lines;
            lines.addLines (curveFile.loadFileAsString());
            for (auto& line : lines)
            {
                line = line.trim();
                if (line.isEmpty() || line.startsWith ("//")) continue;
                const auto parts = juce::StringArray::fromTokens (line, " ,\t", "");
                if (parts.size() < 2) continue;
                const double seconds = parts[0].getDoubleValue();
                const double cents = parts[1].getDoubleValue();
                engine.getCurve().addPoint ((int64_t) (seconds * fs), (float) cents);
            }
            std::printf ("curve points: %d\n", engine.getCurve().size());
        }
    }

    const int latency = engine.getLatencySamples();
    std::vector<float> output ((size_t) total * (size_t) channels, 0.0f);

    const int block = 512;
    for (int64_t pos = 0; pos < total; pos += block)
    {
        const int n = (int) juce::jmin ((int64_t) block, total - pos);

        float* chans[2] = { nullptr, nullptr };
        for (int c = 0; c < channels; ++c)
        {
            chans[c] = &output[(size_t) c * (size_t) total + (size_t) pos];
            std::memcpy (chans[c], &input[(size_t) c * (size_t) total + (size_t) pos],
                         sizeof (float) * (size_t) n);
        }

        engine.process (chans, channels, n);
    }

    // The engine delays by `latency` samples; trim it so the render lines up.
    std::vector<float> trimmed ((size_t) juce::jmax ((int64_t) 0, total - latency) * (size_t) channels);
    for (int c = 0; c < channels; ++c)
        for (int64_t i = 0; i < total - latency; ++i)
            trimmed[(size_t) c * (size_t) (total - latency) + (size_t) i]
                = output[(size_t) c * (size_t) total + (size_t) (i + latency)];

    juce::WavAudioFormat wav;
    outFile.deleteFile();
    if (auto stream = std::unique_ptr<juce::FileOutputStream> (outFile.createOutputStream()))
    {
        std::unique_ptr<juce::AudioFormatWriter> writer (
            wav.createWriterFor (stream.get(), fs, (unsigned int) channels, 24, {}, 0));
        if (writer != nullptr)
        {
            stream.release();
            juce::AudioBuffer<float> buffer (channels, (int) (total - latency));
            for (int c = 0; c < channels; ++c)
                buffer.copyFrom (c, 0, &trimmed[(size_t) c * (size_t) (total - latency)],
                                 (int) (total - latency));
            writer->writeFromAudioSampleBuffer (buffer, 0, buffer.getNumSamples());
        }
    }

    std::printf ("wrote %s (%lld samples, %d ch, %.0f Hz, latency trimmed %d)\n",
                 outFile.getFullPathName().toRawUTF8(), (long long) (total - latency),
                 channels, fs, latency);
    return 0;
}
