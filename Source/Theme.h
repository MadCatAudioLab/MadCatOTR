// MadCatOTR - cores e visual (mesma paleta do MadCatEQ: cinzas, pílulas arredondadas).
#pragma once

#include <JuceHeader.h>

struct Palette
{
    juce::Colour bg, fg, mut, bd, ac, acf, gr, cv, warn;

    static Palette light()
    {
        return { juce::Colour (0xffececec), juce::Colour (0xff151515), juce::Colour (0xff6a6a6a),
                 juce::Colour (0xffb8b8b8), juce::Colour (0xff2b2b2b), juce::Colour (0xffffffff),
                 juce::Colour (0x18000000), juce::Colour (0x99f6f6f6), juce::Colour (0xffd62828) };
    }

    static Palette dark()
    {
        return { juce::Colour (0xff121212), juce::Colour (0xffececec), juce::Colour (0xff9a9a9a),
                 juce::Colour (0xff3c3c3c), juce::Colour (0xffd6d6d6), juce::Colour (0xff111111),
                 juce::Colour (0x1affffff), juce::Colour (0xe61a1a1a), juce::Colour (0xffff5a5a) };
    }
};

// Propriedades usadas nos botões:
//   "primary" = true  -> pílula preenchida (como o botão "p" do MadCatEQ)
//   "round"   = true  -> botão circular de ícone
//   "icon"    = nome  -> desenha um ícone (sun, moon, gear, lock, download, plus, x, pencil, power)
class MadCatLookAndFeel : public juce::LookAndFeel_V4
{
public:
    MadCatLookAndFeel();

    void setPalette (const Palette& p);
    const Palette& palette() const { return pal; }
    bool isDark() const { return dark; }

    static juce::Font uiFont (float h, bool bold = false);

    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool over, bool down) override;
    void drawButtonText (juce::Graphics&, juce::TextButton&, bool over, bool down) override;
    juce::Font getTextButtonFont (juce::TextButton&, int buttonHeight) override;

    void drawComboBox (juce::Graphics&, int w, int h, bool down, int bx, int by, int bw, int bh, juce::ComboBox&) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override;
    void positionComboBoxText (juce::ComboBox&, juce::Label&) override;
    juce::Font getPopupMenuFont() override;

    void fillTextEditorBackground (juce::Graphics&, int w, int h, juce::TextEditor&) override;
    void drawTextEditorOutline (juce::Graphics&, int w, int h, juce::TextEditor&) override;

    void drawLinearSlider (juce::Graphics&, int x, int y, int w, int h, float pos, float minPos, float maxPos,
                           juce::Slider::SliderStyle, juce::Slider&) override;

    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool over, bool down) override;
    void drawTickBox (juce::Graphics&, juce::Component&, float x, float y, float w, float h,
                      bool ticked, bool enabled, bool over, bool down) override;

    void drawScrollbar (juce::Graphics&, juce::ScrollBar&, int x, int y, int w, int h, bool vertical,
                        int thumbStart, int thumbSize, bool over, bool down) override;


    static void drawIcon (juce::Graphics&, const juce::String& name, juce::Rectangle<float> r, juce::Colour c);

private:
    Palette pal = Palette::light();
    bool dark = false;
};
