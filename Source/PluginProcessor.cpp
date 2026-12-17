#include "PluginProcessor.h"
#include "PluginEditor.h"

using APVTS = juce::AudioProcessorValueTreeState;

RojoPreProcessor::RojoPreProcessor()
    : AudioProcessor (BusesProperties()
                        .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                        .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "ROJOPRE", createLayout())
{
    pGain = apvts.getRawParameterValue ("gain"); pOut = apvts.getRawParameterValue ("out");
    pAuto = apvts.getRawParameterValue ("auto"); pImp = apvts.getRawParameterValue ("imp");
    pHpf  = apvts.getRawParameterValue ("hpf");  pPhase = apvts.getRawParameterValue ("phase");
}

APVTS::ParameterLayout RojoPreProcessor::createLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> p;
    juce::StringArray steps;
    for (int i = 0; i < kGainSteps; ++i) { const float d = gainStepDb (i); steps.add ((d > 0 ? "+" : "") + juce::String ((int) d) + " dB"); }
    p.push_back (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "gain", 1 }, "Gain", steps, 2));
    p.push_back (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "out", 1 }, "Output",
        juce::NormalisableRange<float> (-24.f, 12.f, 0.1f), 0.f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return (v > 0.05f ? "+" : "") + juce::String (v, 1) + " dB"; })));
    p.push_back (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "auto", 1 }, "Auto Gain", true));
    p.push_back (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "imp", 1 }, "Impedancia", juce::StringArray { "300", "1200" }, 1));
    p.push_back (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "hpf", 1 }, "High Pass",
        juce::StringArray { "Off", "50 Hz", "80 Hz", "160 Hz", "300 Hz" }, 0));
    p.push_back (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "phase", 1 }, "Phase", false));
    return { p.begin(), p.end() };
}

bool RojoPreProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto out = l.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo()) return false;
    return out == l.getMainInputChannelSet();
}

void RojoPreProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    fs = sampleRate;
    oversampling.reset();
    oversampling.initProcessing ((size_t) samplesPerBlock);
    setLatencySamples (juce::roundToInt (oversampling.getLatencyInSamples()));
    for (int c = 0; c < 2; ++c)
    {
        impLow[c].reset(); impHigh[c].reset(); hpf1[c].reset(); hpf2[c].reset();
        stage1[c].prepare (fs * 4.0); stage2[c].prepare (fs * 4.0);
    }
    lastImp = lastHpf = -1;
    updateFilters (true);
    driveSm.reset (fs, 0.03); driveSm.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (gainStepDb ((int) pGain->load())));
    outSm.reset (fs, 0.03);   outSm.setCurrentAndTargetValue (1.0f);
    vuState = 0; inMS = wetMS = 0; autoComp = 1.0f;
}

void RojoPreProcessor::updateFilters (bool force)
{
    const int imp = (int) pImp->load(), hp = (int) pHpf->load();
    if (force || imp != lastImp)
    {
        for (int c = 0; c < 2; ++c)
        {
            if (imp == 0)   // 300 ohm: mas grave y mas oscuro
            {
                impLow[c].setLowShelf (fs, 90.0, 1.5, 0.8);
                impHigh[c].setHighShelf (fs, 9000.0, -1.8, 0.6);
            }
            else            // 1200 ohm: abierto, presencia arriba
            {
                impLow[c].setPassthrough();
                impHigh[c].setHighShelf (fs, 8000.0, 0.8, 0.6);
            }
        }
        lastImp = imp;
    }
    if (force || hp != lastHpf)
    {
        for (int c = 0; c < 2; ++c)
        {
            if (hp == 0) { hpf1[c].setPassthrough(); hpf2[c].setPassthrough(); }
            else { hpf1[c].setHighPass1 (fs, kPreHpf[hp]); hpf2[c].setHighPass (fs, kPreHpf[hp], 1.0); }
        }
        lastHpf = hp;
    }
}

void RojoPreProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int numCh = juce::jmin (2, getTotalNumInputChannels());
    const int n = buffer.getNumSamples();
    for (int c = numCh; c < getTotalNumOutputChannels(); ++c) buffer.clear (c, 0, n);
    if (numCh == 0 || n == 0) return;

    updateFilters (false);
    const float driveDb = gainStepDb ((int) pGain->load());
    const bool autoGain = pAuto->load() > 0.5f;
    driveSm.setTargetValue (juce::Decibels::decibelsToGain (driveDb));
    outSm.setTargetValue (juce::Decibels::decibelsToGain (pOut->load()) * (pPhase->load() > 0.5f ? -1.0f : 1.0f));

    // tono de entrada (impedancia) + filtro
    const float msCoef = rojo::coefFromMs (400.0, fs);
    for (int c = 0; c < numCh; ++c)
    {
        float* d = buffer.getWritePointer (c);
        for (int i = 0; i < n; ++i)
            d[i] = hpf2[c].process (hpf1[c].process (impHigh[c].process (impLow[c].process (d[i]))));
    }
    // nivel de entrada (para el auto gain)
    for (int i = 0; i < n; ++i)
    {
        double e = 0; for (int c = 0; c < numCh; ++c) { const float v = buffer.getSample (c, i); e += v * v; }
        inMS = e / numCh + msCoef * (inMS - e / numCh);
    }

    // ganancia -> transformador de entrada + clase A -> transformador de salida (4x)
    juce::dsp::AudioBlock<float> block (buffer.getArrayOfWritePointers(), (size_t) numCh, (size_t) n);
    auto up = oversampling.processSamplesUp (block);
    const int un = (int) up.getNumSamples();
    const int ratio = un / n;
    for (int i = 0; i < un; ++i)
    {
        const float drive = (i % ratio == 0) ? driveSm.getNextValue() : driveSm.getCurrentValue();
        for (int c = 0; c < numCh; ++c)
        {
            float* d = up.getChannelPointer ((size_t) c);
            float y = stage1[c].process (d[i] * drive, 0.6f);
            y = stage2[c].process (y * 0.9f, 0.25f) / 0.9f;
            d[i] = y;
        }
    }
    oversampling.processSamplesDown (block);

    // AUTO GAIN: el procesado sale con el mismo nivel RMS que entro -> GAIN solo cambia el color
    for (int i = 0; i < n; ++i)
    {
        double e = 0; for (int c = 0; c < numCh; ++c) { const float v = buffer.getSample (c, i); e += v * v; }
        wetMS = e / numCh + msCoef * (wetMS - e / numCh);
    }
    float compTarget = 1.0f / juce::Decibels::decibelsToGain (driveDb);
    if (inMS > 1e-8 && wetMS > 1e-12)
        compTarget = (float) juce::jlimit (0.03, 4.0, std::sqrt (inMS / wetMS));
    const float compStart = autoComp;
    if (autoGain) autoComp = compTarget + 0.85f * (autoComp - compTarget);   // suavizado por bloque
    else autoComp = 1.0f;
    const float compEnd = autoComp;

    float pk = 0;
    const float vuCoef = rojo::coefFromMs (300.0, fs);
    for (int i = 0; i < n; ++i)
    {
        const float g = outSm.getNextValue() * (compStart + (compEnd - compStart) * (float) i / (float) n);
        float ms = 0;
        for (int c = 0; c < numCh; ++c)
        {
            float* d = buffer.getWritePointer (c);
            d[i] *= g;
            pk = juce::jmax (pk, std::abs (d[i]));
            ms += d[i] * d[i];
        }
        vuState = ms / numCh + vuCoef * (vuState - ms / numCh);
    }
    meterVU.store (std::sqrt (vuState));
    meterPeak.store (pk);
}

void RojoPreProcessor::setCurrentProgram (int index)
{
    if (index < 0 || index >= numPrePresets) return;
    currentPreset = index;
    const auto& pr = prePresets[index];
    auto set = [this] (const char* id, float v) { if (auto* prm = apvts.getParameter (id)) prm->setValueNotifyingHost (prm->convertTo0to1 (v)); };
    set ("gain", (float) pr.gainStep); set ("out", pr.out); set ("auto", pr.autoGain ? 1.f : 0.f);
    set ("imp", (float) pr.imp); set ("hpf", (float) pr.hpf);
    presetChanged.fetch_add (1);
}

void RojoPreProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto state = apvts.copyState();
    state.setProperty ("preset", currentPreset, nullptr);
    state.setProperty ("uiScale", uiScale, nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, dest);
}

void RojoPreProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto vt = juce::ValueTree::fromXml (*xml);
            currentPreset = juce::jlimit (0, numPrePresets - 1, (int) vt.getProperty ("preset", 0));
            uiScale = juce::jlimit (0.6f, 2.0f, (float) vt.getProperty ("uiScale", 1.0f));
            apvts.replaceState (vt);
            presetChanged.fetch_add (1);
        }
}

juce::AudioProcessorEditor* RojoPreProcessor::createEditor() { return new RojoPreEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new RojoPreProcessor(); }
