#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_dsp/juce_dsp.h>
#include <cmath>
#include <complex>

// ============================================================
//  DSP compartido de la serie ROJO
// ============================================================
namespace rojo
{
    struct Biquad
    {
        double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
        void reset() { z1 = z2 = 0; }
        void setPassthrough() { b0 = 1; b1 = b2 = a1 = a2 = 0; }

        inline float process (float x) noexcept
        {
            const double y = b0 * x + z1;
            z1 = b1 * x - a1 * y + z2;
            z2 = b2 * x - a2 * y;
            return (float) y;
        }

        void setHighPass (double fs, double f, double q)
        {
            const double w = juce::MathConstants<double>::twoPi * f / fs, c = std::cos (w), al = std::sin (w) / (2 * q), a0 = 1 + al;
            b0 = (1 + c) / 2 / a0; b1 = -(1 + c) / a0; b2 = b0; a1 = -2 * c / a0; a2 = (1 - al) / a0;
        }
        void setHighPass1 (double fs, double f)
        {
            const double k = std::tan (juce::MathConstants<double>::pi * f / fs), n = 1.0 / (1 + k);
            b0 = n; b1 = -n; b2 = 0; a1 = (k - 1) * n; a2 = 0;
        }
        void setLowPass1 (double fs, double f)
        {
            const double k = std::tan (juce::MathConstants<double>::pi * juce::jmin (f, fs * 0.45) / fs), n = 1.0 / (1 + k);
            b0 = k * n; b1 = k * n; b2 = 0; a1 = (k - 1) * n; a2 = 0;
        }
        void setLowShelf (double fs, double f, double g, double q)
        {
            const double A = std::pow (10.0, g / 40.0), w = juce::MathConstants<double>::twoPi * f / fs;
            const double c = std::cos (w), al = std::sin (w) / (2 * q), sq = 2 * std::sqrt (A) * al;
            const double a0 = (A + 1) + (A - 1) * c + sq;
            b0 = A * ((A + 1) - (A - 1) * c + sq) / a0; b1 = 2 * A * ((A - 1) - (A + 1) * c) / a0;
            b2 = A * ((A + 1) - (A - 1) * c - sq) / a0; a1 = -2 * ((A - 1) + (A + 1) * c) / a0;
            a2 = ((A + 1) + (A - 1) * c - sq) / a0;
        }
        void setHighShelf (double fs, double f, double g, double q)
        {
            const double A = std::pow (10.0, g / 40.0), w = juce::MathConstants<double>::twoPi * juce::jmin (f, fs * 0.42) / fs;
            const double c = std::cos (w), al = std::sin (w) / (2 * q), sq = 2 * std::sqrt (A) * al;
            const double a0 = (A + 1) - (A - 1) * c + sq;
            b0 = A * ((A + 1) + (A - 1) * c + sq) / a0; b1 = -2 * A * ((A - 1) + (A + 1) * c) / a0;
            b2 = A * ((A + 1) + (A - 1) * c - sq) / a0; a1 = 2 * ((A - 1) - (A + 1) * c) / a0;
            a2 = ((A + 1) - (A - 1) * c - sq) / a0;
        }
        void setPeak (double fs, double f, double g, double q)
        {
            const double A = std::pow (10.0, g / 40.0), w = juce::MathConstants<double>::twoPi * f / fs;
            const double c = std::cos (w), al = std::sin (w) / (2 * q), a0 = 1 + al / A;
            b0 = (1 + al * A) / a0; b1 = -2 * c / a0; b2 = (1 - al * A) / a0; a1 = -2 * c / a0; a2 = (1 - al / A) / a0;
        }
    };

    struct DCBlock
    {
        float x1 = 0, y1 = 0, r = 0.9995f;
        void prepare (double fs) { r = (float) std::exp (-juce::MathConstants<double>::twoPi * 6.0 / fs); x1 = y1 = 0; }
        inline float process (float x) noexcept { const float y = x - x1 + r * y1; x1 = x; y1 = y; return y; }
    };

    // ------------------------------------------------------------
    //  Transformador + amplificador clase A (estilo consola britanica)
    //  - asimetria = armonicos pares (calor)
    //  - el transformador satura mas en graves que en agudos
    //  - leve caida de agudos arriba de ~25 kHz
    // ------------------------------------------------------------
    struct ClassA
    {
        Biquad lowSplit, hfRoll;
        DCBlock dc;

        void prepare (double osRate)
        {
            lowSplit.setLowPass1 (osRate, 140.0); lowSplit.reset();
            hfRoll.setLowPass1 (osRate, 26000.0); hfRoll.reset();
            dc.prepare (osRate);
        }

        // x ya viene multiplicado por la ganancia de entrada. amount 0..1 = cuanto color
        inline float process (float x, float amount) noexcept
        {
            // etapa clase A: tanh con bias (pares) normalizada a ganancia 1 en senal chica
            const float b = 0.22f * amount;
            const float tb = std::tanh (b);
            float y = (std::tanh (x + b) - tb) / (1.0f - tb * tb);

            // saturacion extra del transformador en graves
            const float lo = lowSplit.process (y);
            const float loSat = std::tanh (lo * 1.6f) / 1.6f;
            y += (loSat - lo) * (0.35f + 0.4f * amount);

            y = hfRoll.process (y);
            y = dc.process (y);
            return x + (y - x) * juce::jlimit (0.0f, 1.0f, 0.25f + amount);
        }
    };

    inline float coefFromMs (double ms, double fs) noexcept
    {
        return (float) std::exp (-1.0 / (juce::jmax (0.001, ms) * 0.001 * fs));
    }
}

// ============================================================
//  Estetica ROJO: panel rojo texturado, perillas negras
// ============================================================
namespace rojoCol
{
    const juce::Colour red      { 0xffb3121c };
    const juce::Colour redDark  { 0xff7a0910 };
    const juce::Colour redLight { 0xffd0242e };
    const juce::Colour box      { 0x26000000 };
    const juce::Colour boxLine  { 0x66000000 };
    const juce::Colour title    { 0xff3a070b };
    const juce::Colour ink      { 0xfff6eeee };
    const juce::Colour inkDim   { 0xffe8c7c9 };
    const juce::Colour dark     { 0xff1a1a1c };
}

class LookRojo : public juce::LookAndFeel_V4
{
public:
    LookRojo()
    {
        using namespace rojoCol;
        setColour (juce::ComboBox::backgroundColourId, dark);
        setColour (juce::ComboBox::textColourId, ink);
        setColour (juce::ComboBox::outlineColourId, juce::Colours::black);
        setColour (juce::ComboBox::arrowColourId, ink);
        setColour (juce::PopupMenu::backgroundColourId, juce::Colour (0xff221214));
        setColour (juce::PopupMenu::textColourId, ink);
        setColour (juce::PopupMenu::highlightedBackgroundColourId, red);
        setColour (juce::PopupMenu::headerTextColourId, inkDim);
        setColour (juce::TextButton::buttonColourId, dark);
        setColour (juce::TextButton::textColourOffId, ink);
        setColour (juce::TextButton::textColourOnId, ink);
        setColour (juce::BubbleComponent::backgroundColourId, juce::Colour (0xee1a1a1c));
        setColour (juce::BubbleComponent::outlineColourId, juce::Colours::black);
        setColour (juce::TooltipWindow::textColourId, ink);
    }

    // Perilla negra moleteada con raya blanca (como la captura)
    void drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                           float startA, float endA, juce::Slider&) override
    {
        auto b = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h);
        const float r = juce::jmin (b.getWidth(), b.getHeight()) * 0.5f - 2.0f;
        const auto c = b.getCentre();
        const float ang = startA + pos * (endA - startA);

        // sombra
        g.setColour (juce::Colours::black.withAlpha (0.45f));
        g.fillEllipse (c.x - r + 2, c.y - r + 4, r * 2, r * 2);

        // falda moleteada
        juce::Path skirt;
        const int teeth = 28;
        for (int i = 0; i <= teeth * 2; ++i)
        {
            const float a = juce::MathConstants<float>::twoPi * i / (teeth * 2);
            const float rr = (i % 2 == 0) ? r : r * 0.93f;
            const float px = c.x + std::sin (a) * rr, py = c.y - std::cos (a) * rr;
            if (i == 0) skirt.startNewSubPath (px, py); else skirt.lineTo (px, py);
        }
        skirt.closeSubPath();
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff3a3a3e), c.x, c.y - r,
                                                 juce::Colour (0xff050506), c.x, c.y + r, false));
        g.fillPath (skirt);

        // tapa
        const float cr = r * 0.74f;
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff2e2e33), c.x - cr * 0.4f, c.y - cr,
                                                 juce::Colour (0xff0b0b0d), c.x + cr * 0.4f, c.y + cr, false));
        g.fillEllipse (c.x - cr, c.y - cr, cr * 2, cr * 2);
        g.setColour (juce::Colours::white.withAlpha (0.10f));
        g.drawEllipse (c.x - cr, c.y - cr, cr * 2, cr * 2, 1.0f);

        // raya indicadora
        juce::Path p;
        p.addRoundedRectangle (-1.4f, -r * 0.98f, 2.8f, r * 0.62f, 1.2f);
        g.setColour (juce::Colours::white);
        g.fillPath (p, juce::AffineTransform::rotation (ang).translated (c.x, c.y));
    }

    // Interruptor: cajita oscura con LED
    void drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool over, bool) override
    {
        using namespace rojoCol;
        auto r = b.getLocalBounds().toFloat().reduced (1.0f);
        g.setColour (juce::Colours::black.withAlpha (0.35f));
        g.fillRoundedRectangle (r.translated (1, 2), 3.0f);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff2c2c30), r.getX(), r.getY(),
                                                 juce::Colour (0xff111113), r.getX(), r.getBottom(), false));
        g.fillRoundedRectangle (r, 3.0f);
        if (over) { g.setColour (juce::Colours::white.withAlpha (0.06f)); g.fillRoundedRectangle (r, 3.0f); }

        const float led = juce::jmin (8.0f, r.getHeight() * 0.4f);
        auto ledR = juce::Rectangle<float> (r.getX() + 7, r.getCentreY() - led * 0.5f, led, led);
        const bool on = b.getToggleState();
        if (on)
        {
            g.setColour (juce::Colour (0xffff4040).withAlpha (0.35f));
            g.fillEllipse (ledR.expanded (3));
        }
        g.setColour (on ? juce::Colour (0xffff5a4a) : juce::Colour (0xff3a1416));
        g.fillEllipse (ledR);

        g.setColour (ink);
        g.setFont (juce::Font (juce::FontOptions (11.0f, juce::Font::bold)));
        g.drawText (b.getButtonText(), r.withTrimmedLeft (led + 12), juce::Justification::centred);
    }

    juce::Font getComboBoxFont (juce::ComboBox&) override { return juce::Font (juce::FontOptions (13.0f)); }
    juce::Font getPopupMenuFont() override { return juce::Font (juce::FontOptions (14.0f)); }
    juce::Font getSliderPopupFont (juce::Slider&) override { return juce::Font (juce::FontOptions (13.0f, juce::Font::bold)); }
    int getSliderPopupPlacement (juce::Slider&) override { return juce::BubbleComponent::above; }
};

// ------------------------------------------------------------
//  Perilla con titulo y escala alrededor (0..10, frecuencias, etc.)
// ------------------------------------------------------------
class RojoKnob : public juce::Component
{
public:
    juce::Slider slider { juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::NoTextBox };

    RojoKnob (juce::String t, juce::StringArray scaleLabels, bool showTicks = true)
        : title (std::move (t)), labels (std::move (scaleLabels)), ticks (showTicks)
    {
        slider.setRotaryParameters (juce::MathConstants<float>::pi * 1.22f, juce::MathConstants<float>::pi * 2.78f, true);
        slider.setPopupDisplayEnabled (true, true, nullptr);
        slider.setScrollWheelEnabled (true);
        addAndMakeVisible (slider);
    }

    void paint (juce::Graphics& g) override
    {
        using namespace rojoCol;
        auto r = getLocalBounds().toFloat();
        g.setColour (ink);
        g.setFont (juce::Font (juce::FontOptions (12.0f)));
        g.drawText (title, r.removeFromTop (16), juce::Justification::centred);

        const auto kb = slider.getBounds().toFloat();
        const auto c = kb.getCentre();
        const float kr = juce::jmin (kb.getWidth(), kb.getHeight()) * 0.5f;
        const float a0 = juce::MathConstants<float>::pi * 1.22f, a1 = juce::MathConstants<float>::pi * 2.78f;
        const int n = labels.size();
        if (n == 0) return;

        g.setFont (juce::Font (juce::FontOptions (10.5f, juce::Font::bold)));
        for (int i = 0; i < n; ++i)
        {
            const float t = n == 1 ? 0.5f : (float) i / (float) (n - 1);
            const float a = a0 + t * (a1 - a0);
            const float sx = std::sin (a), sy = -std::cos (a);
            if (ticks)
            {
                g.setColour (ink.withAlpha (0.85f));
                g.drawLine (c.x + sx * (kr + 1), c.y + sy * (kr + 1), c.x + sx * (kr + 5), c.y + sy * (kr + 5), 1.2f);
            }
            if (labels[i].isNotEmpty())
            {
                g.setColour (ink);
                const float lr = kr + 13.0f;
                g.drawText (labels[i], juce::Rectangle<float> (c.x + sx * lr - 18, c.y + sy * lr - 7, 36, 14),
                            juce::Justification::centred);
            }
        }
    }

    void resized() override
    {
        auto r = getLocalBounds().withTrimmedTop (16).reduced (20, 12);
        const int s = juce::jmin (r.getWidth(), r.getHeight(), maxKnob);
        slider.setBounds (r.withSizeKeepingCentre (s, s).translated (0, 2));
    }

    int maxKnob = 92;

private:
    juce::String title;
    juce::StringArray labels;
    bool ticks;
};

// ------------------------------------------------------------
//  Dibujo del panel: rojo con textura + cajas de seccion
// ------------------------------------------------------------
namespace rojoPaint
{
    inline const juce::Image& texture (int w, int h)
    {
        static juce::Image img;
        if (img.isNull() || img.getWidth() != w || img.getHeight() != h)
        {
            img = juce::Image (juce::Image::ARGB, w, h, true);
            juce::Random rnd (111);
            juce::Image::BitmapData bd (img, juce::Image::BitmapData::writeOnly);
            for (int y = 0; y < h; ++y)
                for (int x = 0; x < w; ++x)
                {
                    const float n = rnd.nextFloat();
                    // grano fino + vetas horizontales sutiles (aluminio pintado)
                    const float streak = 0.5f + 0.5f * std::sin ((float) y * 0.9f + std::sin ((float) x * 0.013f) * 3.0f);
                    const float a = n * 0.10f + streak * 0.035f;
                    bd.setPixelColour (x, y, (n > 0.5f ? juce::Colours::white : juce::Colours::black).withAlpha (a));
                }
        }
        return img;
    }

    inline void panel (juce::Graphics& g, juce::Rectangle<int> area)
    {
        using namespace rojoCol;
        auto r = area.toFloat();
        g.setGradientFill (juce::ColourGradient (redLight, r.getX(), r.getY(), redDark, r.getRight(), r.getBottom(), false));
        g.fillRect (r);
        g.drawImageAt (texture (area.getWidth(), area.getHeight()), area.getX(), area.getY());
        // vineta
        g.setGradientFill (juce::ColourGradient (juce::Colours::transparentBlack, r.getCentreX(), r.getCentreY(),
                                                 juce::Colours::black.withAlpha (0.35f), r.getX(), r.getY(), true));
        g.fillRect (r);
    }

    inline void section (juce::Graphics& g, juce::Rectangle<int> r, const juce::String& name)
    {
        using namespace rojoCol;
        auto f = r.toFloat();
        g.setColour (box);
        g.fillRoundedRectangle (f, 4.0f);
        g.setColour (boxLine);
        g.drawRoundedRectangle (f.reduced (0.5f), 4.0f, 1.0f);
        // brillo arriba
        g.setColour (juce::Colours::white.withAlpha (0.07f));
        g.drawLine (f.getX() + 4, f.getY() + 1, f.getRight() - 4, f.getY() + 1, 1.0f);
        auto t = f.removeFromTop (18).reduced (1, 1);
        g.setColour (title.withAlpha (0.55f));
        g.fillRoundedRectangle (t, 3.0f);
        g.setColour (ink);
        g.setFont (juce::Font (juce::FontOptions (11.0f, juce::Font::bold)));
        g.drawText (name, t.reduced (8, 0), juce::Justification::centredLeft);
    }

    inline void screw (juce::Graphics& g, float x, float y)
    {
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xffd8d8dc), x - 4, y - 4, juce::Colour (0xff6a6a70), x + 4, y + 4, false));
        g.fillEllipse (x - 5, y - 5, 10, 10);
        g.setColour (juce::Colour (0xff3a3a40));
        g.drawLine (x - 3.5f, y + 1.5f, x + 3.5f, y - 1.5f, 1.4f);
    }

    inline void header (juce::Graphics& g, juce::Rectangle<int> r, const juce::String& name, const juce::String& sub)
    {
        using namespace rojoCol;
        g.setColour (juce::Colours::black.withAlpha (0.28f));
        g.fillRect (r);
        g.setColour (juce::Colours::black.withAlpha (0.5f));
        g.drawLine ((float) r.getX(), (float) r.getBottom(), (float) r.getRight(), (float) r.getBottom(), 1.0f);
        g.setColour (ink);
        g.setFont (juce::Font (juce::FontOptions (24.0f, juce::Font::bold)));
        g.drawText (name, r.withTrimmedLeft (34), juce::Justification::centredLeft);
        const int nameW = juce::GlyphArrangement::getStringWidthInt (juce::Font (juce::FontOptions (24.0f, juce::Font::bold)), name);
        g.setColour (inkDim);
        g.setFont (juce::Font (juce::FontOptions (11.0f, juce::Font::bold)));
        g.drawText (sub, r.withTrimmedLeft (34 + nameW + 12), juce::Justification::centredLeft);
        screw (g, (float) r.getX() + 16, (float) r.getCentreY());
        screw (g, (float) r.getRight() - 16, (float) r.getCentreY());
    }
}
