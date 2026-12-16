#include "../Source/PluginProcessor.h"
#include "../Source/PluginEditor.h"
#include <cstdio>

static double harm (const float* x, int n, double f, double fs)
{
    double re = 0, im = 0;
    for (int i = 0; i < n; ++i) { const double w = 0.5 - 0.5 * std::cos (2 * M_PI * i / n); re += x[i] * w * std::cos (2 * M_PI * f * i / fs); im += x[i] * w * std::sin (2 * M_PI * f * i / fs); }
    return std::sqrt (re * re + im * im);
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    const double fs = 48000.0; const int block = 512; const int len = 48000;
    RojoPreProcessor p; p.setPlayConfigDetails (2, 2, fs, block); p.prepareToPlay (fs, block);
    std::printf ("Latencia: %d\n", p.getLatencySamples());
    bool ok = true; juce::MidiBuffer m;
    juce::AudioBuffer<float> buf (2, len);
    std::printf ("Seno 1 kHz a -18 dBFS, auto gain ON:\n");
    for (int st = 0; st < kGainSteps; ++st)
    {
        auto* g = p.apvts.getParameter ("gain"); g->setValueNotifyingHost (g->convertTo0to1 ((float) st));
        p.prepareToPlay (fs, block);
        for (int s = 0; s < len; ++s) { const float v = 0.1259f * (float) std::sin (2 * M_PI * 1000 * s / fs); buf.setSample (0, s, v); buf.setSample (1, s, v); }
        for (int pos = 0; pos < len; pos += block) { juce::AudioBuffer<float> sub (buf.getArrayOfWritePointers(), 2, pos, juce::jmin (block, len - pos)); p.processBlock (sub, m); }
        const float* x = buf.getReadPointer (0) + len / 2; const int n = len / 2;
        const double h1 = harm (x, n, 1000, fs), h2 = harm (x, n, 2000, fs), h3 = harm (x, n, 3000, fs);
        bool fin = true; for (int s = 0; s < len; ++s) if (! std::isfinite (buf.getSample (0, s))) fin = false;
        std::printf ("  Gain %+3.0f dB: salida RMS %6.1f dBFS | 2do %6.1f dB | 3ro %6.1f dB %s\n", gainStepDb (st),
                     juce::Decibels::gainToDecibels (buf.getRMSLevel (0, len / 2, len / 2)),
                     20 * std::log10 (h2 / h1), 20 * std::log10 (h3 / h1), fin ? "" : "NaN!");
        ok &= fin;
    }
    for (int pr = 0; pr < p.getNumPrograms(); ++pr) { p.setCurrentProgram (pr); p.prepareToPlay (fs, block);
        juce::Random rnd (2); for (int c = 0; c < 2; ++c) for (int s = 0; s < len; ++s) buf.setSample (c, s, (rnd.nextFloat()*2-1)*0.5f);
        for (int pos = 0; pos < len; pos += block) { juce::AudioBuffer<float> sub (buf.getArrayOfWritePointers(), 2, pos, juce::jmin (block, len - pos)); p.processBlock (sub, m); }
        bool fin = true; for (int s = 0; s < len; ++s) if (! std::isfinite (buf.getSample (0, s))) fin = false; ok &= fin;
        std::printf ("  %-26s pico %5.1f dBFS %s\n", p.getProgramName (pr).toRawUTF8(), juce::Decibels::gainToDecibels (buf.getMagnitude (0, 0, len)), fin ? "" : "NaN!"); }
    if (argc > 1)
    {
        p.setCurrentProgram (2);
        std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditor());
        p.meterVU.store (0.13f); p.meterPeak.store (0.5f);
        for (int i = 0; i < 30; ++i) dynamic_cast<RojoPreEditor*> (ed.get())->timerCallback();
        auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
        juce::File f (argv[1]); f.deleteFile(); juce::FileOutputStream os (f); juce::PNGImageFormat().writeImageToStream (img, os);
    }
    std::printf (ok ? "TODO OK\n" : "FALLO\n");
    return ok ? 0 : 1;
}
