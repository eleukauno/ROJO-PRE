#pragma once
#include "Rojo.h"
#include <atomic>

static const float kPreHpf[] = { 0.f, 50.f, 80.f, 160.f, 300.f };
static constexpr int kGainSteps = 9;   // -10 .. +30 dB en pasos de 5 (selector por pasos, como el original)
inline float gainStepDb (int i) { return -10.0f + 5.0f * (float) i; }

struct PrePreset
{
    const char* name;
    int gainStep; float out; bool autoGain; int imp; int hpf;
};

static const PrePreset prePresets[] =
{
    { "Limpio",                    2,  0.0f, true, 1, 0 },
    { "Calor suave",               4,  0.0f, true, 1, 0 },
    { "Voz gorda",                 5,  0.0f, true, 0, 2 },
    { "Voz brillante",             5,  0.0f, true, 1, 2 },
    { "Bateria empujada",          6,  0.0f, true, 1, 0 },
    { "808 / Bajo grueso",         6, -0.5f, true, 0, 0 },
    { "Saturado",                  7, -1.0f, true, 1, 0 },
    { "Rojo vivo (destruido)",     8, -2.0f, true, 1, 1 },
};
static constexpr int numPrePresets = (int) (sizeof (prePresets) / sizeof (prePresets[0]));

class RojoPreProcessor : public juce::AudioProcessor
{
public:
    float uiScale = 1.0f;   // tamano de la ventana (se guarda con el proyecto)
    RojoPreProcessor();
    ~RojoPreProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "ROJO-PRE"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return numPrePresets; }
    int getCurrentProgram() override { return currentPreset; }
    void setCurrentProgram (int) override;
    const juce::String getProgramName (int i) override { return (i >= 0 && i < numPrePresets) ? prePresets[i].name : ""; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    juce::AudioProcessorValueTreeState apvts;
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    std::atomic<float> meterVU { 0.f };    // RMS lineal (para el VU)
    std::atomic<float> meterPeak { 0.f };
    std::atomic<int> presetChanged { 0 };
    int currentPreset = 0;

private:
    void updateFilters (bool force);

    juce::dsp::Oversampling<float> oversampling { 2, 2, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, true };
    double fs = 48000.0;

    rojo::Biquad impLow[2], impHigh[2], hpf1[2], hpf2[2];
    rojo::ClassA stage1[2], stage2[2];
    int lastImp = -1, lastHpf = -1;

    juce::SmoothedValue<float> driveSm, outSm;
    float vuState = 0.f;
    double inMS = 0, wetMS = 0; float autoComp = 1.0f;

    std::atomic<float>* pGain; std::atomic<float>* pOut; std::atomic<float>* pAuto;
    std::atomic<float>* pImp;  std::atomic<float>* pHpf; std::atomic<float>* pPhase;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (RojoPreProcessor)
};
