// MadCatOTR - a pata do título (easter egg do MadCatEQ).
//
// Toques na pata ao lado de "MadCatOTR": balões com as vidas do gato e um miado por toque. Na última vida abre a tela
// escura com a pata grande; tocar nela ("Agora eu fiquei Mad.") libera os presets ocultos (state.mad, como o mcX do
// MadCatEQ). Tocar fora ou Esc fecha ("Foi o que eu pensei."). Depois de liberado, a pata só treme e mia.
// Os sons são as gravações do MadCatEQ (Resources/paw/*.mp3). No Windows tocam pelo JUCE; no Android, pelo MediaPlayer.
#pragma once

#include <JuceHeader.h>

namespace paw
{
    juce::Path pawPath();    // na grade 24 x 24 (o SVG da pata do MadCatEQ)
    juce::Path clawPath();   // garras, grade 30 x 26 (aba Presets do celular, depois de liberado)
    double play (char k);    // um som por vez: o novo corta o anterior. Devolve a duração em segundos (0 = sem áudio)
}

// A pata pequena do título.
class PawButton : public juce::Component, private juce::Timer
{
public:
    PawButton();
    void paint (juce::Graphics&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void jig();                        // treme 3 vezes
    juce::Rectangle<int> iconArea() const { return getLocalBounds().reduced (8); }
    std::function<void()> onClick;
    juce::Colour colour;

private:
    void timerCallback() override;
    double t0 = 0;
};

// Balão logo abaixo da pata (some em 4 s).
class PawBubble : public juce::Component, private juce::Timer
{
public:
    PawBubble();
    void paint (juce::Graphics&) override;
    void say (const juce::String& s, juce::Rectangle<int> pawInParent);
    void hide() { stopTimer(); setVisible (false); }
    juce::Colour bg, fg, border;

private:
    void timerCallback() override { hide(); }
    juce::String text;
    juce::TextLayout layout;
};

// Tela escura com a frase e a pata grande, que treme.
class PawOverlay : public juce::Component, private juce::Timer
{
public:
    PawOverlay();
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    bool keyPressed (const juce::KeyPress&) override;
    void open (const juce::String& s);
    void go (const juce::String& s);   // tocou na pata: vermelha, menor, treme 8 vezes
    void close();
    bool early() const;                // quem vem tocando rápido não fecha nem pisa sem querer
    std::function<void()> onPaw, onQuit;

private:
    struct Big : public juce::Component
    {
        void paint (juce::Graphics&) override;
        void mouseUp (const juce::MouseEvent&) override { if (onClick) onClick(); }
        std::function<void()> onClick;
        float angle = 0, dx = 0, dy = 0, scale = 1;
        juce::Colour colour = juce::Colours::white;
    };
    void timerCallback() override;
    Big big;
    juce::String text;
    juce::Rectangle<float> textArea;
    double t0 = 0, tGo = 0;
    bool going = false;
};

// Liga tudo: contagem das vidas, sons, tela e o desbloqueio.
class PawEgg
{
public:
    PawEgg();
    // host = a janela (a tela escura e o balão ficam por cima de tudo); o botão vai onde o título estiver.
    void attach (juce::Component& host);
    void setColours (juce::Colour fg, juce::Colour bg, juce::Colour border);
    void layoutOverlay();
    PawButton button;
    std::function<bool()> isMad;       // já liberado
    std::function<void()> onUnlock;    // liberar agora (presets ocultos)

private:
    void click();
    void quit();
    juce::Component* host = nullptr;
    PawBubble bubble;
    PawOverlay overlay;
    int n = 0;
    int lang = -1;
    bool ending = false;
};
