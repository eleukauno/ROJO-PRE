#include "PluginEditor.h"

RojoPreEditor::RojoPreEditor (RojoPreProcessor& p) : AudioProcessorEditor (&p), proc (p)
{
    auto& s = proc.apvts;
    auto knob = [&] (RojoKnob& k, const char* id) { addAndMakeVisible (k); sAtt.push_back (std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (s, id, k.slider)); };
    knob (gain, "gain"); knob (imp, "imp"); knob (hpf, "hpf"); knob (out, "out");
    gain.maxKnob = 130;
    imp.maxKnob = 70; hpf.maxKnob = 70;

    auto btn = [&] (juce::ToggleButton& b, const char* id) { addAndMakeVisible (b); bAtt.push_back (std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (s, id, b)); };
    btn (autoBtn, "auto"); btn (phase, "phase");
    autoBtn.setTooltip ("Compensa el volumen de la ganancia: subis GAIN y solo cambia el color, no el volumen");
    addAndMakeVisible (vu);

    for (int i = 0; i < numPrePresets; ++i) presetBox.addItem (prePresets[i].name, i + 1);
    presetBox.setTextWhenNothingSelected ("Presets");
    presetBox.onChange = [this] { const int i = presetBox.getSelectedId() - 1; if (i >= 0 && i != proc.getCurrentProgram()) proc.setCurrentProgram (i); };
    prevBtn.onClick = [this] { proc.setCurrentProgram ((proc.getCurrentProgram() - 1 + numPrePresets) % numPrePresets); };
    nextBtn.onClick = [this] { proc.setCurrentProgram ((proc.getCurrentProgram() + 1) % numPrePresets); };
    addAndMakeVisible (presetBox); addAndMakeVisible (prevBtn); addAndMakeVisible (nextBtn);

    setLookAndFeel (&look);
    setSize (900, 380);
    startTimerHz (30);
}

RojoPreEditor::~RojoPreEditor() { setLookAndFeel (nullptr); }

void RojoPreEditor::timerCallback()
{
    vu.setLevel (proc.meterVU.load(), proc.meterPeak.load());
    if (proc.presetChanged.load() != lastPresetStamp)
    {
        presetBox.setSelectedId (proc.getCurrentProgram() + 1, juce::dontSendNotification);
        lastPresetStamp = proc.presetChanged.load();
    }
}

void RojoPreEditor::paint (juce::Graphics& g)
{
    rojoPaint::panel (g, getLocalBounds());
    rojoPaint::header (g, getLocalBounds().removeFromTop (46), "ROJO PRE", "PREAMP CLASE A  /  111");
    rojoPaint::section (g, secIn,   "Entrada");
    rojoPaint::section (g, secTone, "Tono");
    rojoPaint::section (g, secVu,   "Nivel");
    rojoPaint::section (g, secOut,  "Salida");
    rojoPaint::screw (g, 16, (float) getHeight() - 16);
    rojoPaint::screw (g, (float) getWidth() - 16, (float) getHeight() - 16);
}

void RojoPreEditor::resized()
{
    auto r = getLocalBounds();
    auto top = r.removeFromTop (46).reduced (40, 10);
    nextBtn.setBounds (top.removeFromRight (28));
    top.removeFromRight (4);
    presetBox.setBounds (top.removeFromRight (220));
    top.removeFromRight (4);
    prevBtn.setBounds (top.removeFromRight (28));

    r = r.reduced (16, 14).withTrimmedBottom (14);
    auto take = [&] (int w) { auto s = r.removeFromLeft (w); r.removeFromLeft (10); return s; };
    secIn = take (250); secTone = take (150); secVu = take (250); secOut = r;
    auto inner = [] (juce::Rectangle<int> s) { return s.withTrimmedTop (22).reduced (4, 4); };

    gain.setBounds (inner (secIn).withSizeKeepingCentre (240, 230));
    {
        auto a = inner (secTone);
        imp.setBounds (a.removeFromTop (a.getHeight() / 2));
        hpf.setBounds (a);
    }
    vu.setBounds (inner (secVu).withSizeKeepingCentre (220, 150));
    {
        auto a = inner (secOut);
        auto btns = a.removeFromBottom (72);
        out.setBounds (a);
        for (auto* b : { &autoBtn, &phase }) b->setBounds (btns.removeFromTop (34).withSizeKeepingCentre (120, 26));
    }
}
