#pragma once
#include "PluginProcessor.h"
#include "ScalableEditor.h"

// VU clasico de cara crema. 0 VU = -18 dBFS RMS
class VUMeter : public juce::Component
{
public:
    void setLevel (float rmsLin, float peakLin)
    {
        const float vu = juce::Decibels::gainToDecibels (rmsLin, -60.0f) + 18.0f;
        needle += (vu - needle) * 0.3f;
        peakLed = peakLin > 0.89f ? 12 : juce::jmax (0, peakLed - 1);
        repaint();
    }

    void paint (juce::Graphics& g) override
    {
        auto b = getLocalBounds().toFloat().reduced (2.0f);
        // bisel
        g.setColour (juce::Colours::black.withAlpha (0.5f));
        g.fillRoundedRectangle (b.translated (1, 3), 6.0f);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff3a3a3e), b.getX(), b.getY(), juce::Colour (0xff0d0d0f), b.getX(), b.getBottom(), false));
        g.fillRoundedRectangle (b, 6.0f);
        auto face = b.reduced (7.0f);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xfff4ecd2), face.getCentreX(), face.getY(),
                                                 juce::Colour (0xffd9cba3), face.getCentreX(), face.getBottom(), false));
        g.fillRoundedRectangle (face, 3.0f);

        const float cx = face.getCentreX(), cy = face.getBottom() + face.getHeight() * 0.12f;
        const float rad = face.getHeight() * 0.80f;
        const float aMin = -0.85f, aMax = 0.85f;   // radianes
        auto angFor = [&] (float db)
        {
            // escala VU: -20..+3, no lineal (mas espacio cerca de 0)
            const float t = juce::jlimit (0.0f, 1.0f, (std::pow (10.0f, db / 20.0f) - 0.1f) / (1.4125f - 0.1f));
            return aMin + t * (aMax - aMin);
        };

        // zona roja
        juce::Path red;
        red.addCentredArc (cx, cy, rad * 0.86f, rad * 0.86f, 0, angFor (0), angFor (3), true);
        g.setColour (juce::Colour (0xffc8202a));
        g.strokePath (red, juce::PathStrokeType (5.0f));
        juce::Path arc;
        arc.addCentredArc (cx, cy, rad * 0.86f, rad * 0.86f, 0, angFor (-20), angFor (0), true);
        g.setColour (juce::Colour (0xff1b1b1b));
        g.strokePath (arc, juce::PathStrokeType (1.2f));

        g.setFont (juce::Font (juce::FontOptions (10.0f, juce::Font::bold)));
        for (float m : { -20.f, -10.f, -7.f, -5.f, -3.f, -2.f, -1.f, 0.f, 1.f, 2.f, 3.f })
        {
            const float a = angFor (m), sx = std::sin (a), sy = -std::cos (a);
            g.setColour (m > 0 ? juce::Colour (0xffc8202a) : juce::Colour (0xff1b1b1b));
            g.drawLine (cx + sx * rad * 0.86f, cy + sy * rad * 0.86f, cx + sx * rad * 0.95f, cy + sy * rad * 0.95f, 1.3f);
            const juce::String t = m > 0 ? "+" + juce::String ((int) m) : juce::String ((int) m);
            g.drawText (t, juce::Rectangle<float> (cx + sx * rad * 1.05f - 12, cy + sy * rad * 1.05f - 6, 24, 12), juce::Justification::centred);
        }
        g.setColour (juce::Colour (0xff1b1b1b));
        g.setFont (juce::Font (juce::FontOptions (16.0f, juce::Font::bold)));
        g.drawText ("VU", face.withTrimmedTop (face.getHeight() * 0.62f).removeFromTop (20), juce::Justification::centred);

        // aguja
        g.saveState();
        g.reduceClipRegion (face.toNearestInt());
        const float a = angFor (juce::jlimit (-22.0f, 4.0f, needle));
        g.setColour (juce::Colour (0xff101010));
        g.drawLine (cx, cy, cx + std::sin (a) * rad * 0.98f, cy - std::cos (a) * rad * 0.98f, 1.6f);
        g.restoreState();

        // LED de pico
        auto led = juce::Rectangle<float> (face.getRight() - 16, face.getY() + 6, 9, 9);
        g.setColour (peakLed > 0 ? juce::Colour (0xffff3b30) : juce::Colour (0xff5a1a1a));
        g.fillEllipse (led);
        g.setColour (juce::Colour (0xff1b1b1b));
        g.setFont (juce::Font (juce::FontOptions (8.0f, juce::Font::bold)));
        g.drawText ("PEAK", juce::Rectangle<float> (led.getX() - 30, led.getY(), 28, 9), juce::Justification::centredRight);
    }

private:
    float needle = -20.0f;
    int peakLed = 0;
};

class RojoPrePanel : public juce::Component, private juce::Timer
{
public:
    explicit RojoPrePanel (RojoPreProcessor&);
    ~RojoPrePanel() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    void timerCallback() override;

private:
    RojoPreProcessor& proc;
    LookRojo look;

    juce::ComboBox presetBox;
    juce::TextButton prevBtn { "<" }, nextBtn { ">" };

    RojoKnob gain { "Gain (dB)",     { "-10", "-5", "0", "+5", "+10", "+15", "+20", "+25", "+30" } };
    RojoKnob imp  { "Impedancia",    { "300", "1200" } };
    RojoKnob hpf  { "High Pass",     { "OFF", "50", "80", "160", "300" } };
    RojoKnob out  { "Output",        { "-24", "-12", "0", "+12" } };

    juce::ToggleButton autoBtn { "AUTO GAIN" }, phase { "FASE" };
    VUMeter vu;

    juce::Rectangle<int> secIn, secTone, secOut, secVu;

    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>> sAtt;
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>> bAtt;
    int lastPresetStamp = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (RojoPrePanel)
};

// editor escalable que envuelve al panel
class RojoPreEditor : public ScalableEditor<RojoPrePanel, RojoPreProcessor>
{
public:
    using ScalableEditor::ScalableEditor;
    void timerCallback() { getPanel().timerCallback(); }
};
