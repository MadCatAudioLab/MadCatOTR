// MadCatOTR - tabela das bandas (liga/desliga, tipo, frequência, ganho, Q).
#pragma once

#include <JuceHeader.h>
#include "I18n.h"
#include "EqCore.h"

// Comportamento comum dos campos de número.
namespace fieldux
{
    // O TextEditor guarda a cor junto do texto: sem isto, o valor escrito no tema claro fica preto no escuro.
    void recolour (juce::TextEditor& te);
    // Android: garante o teclado a cada toque (o JUCE não o reabre no campo que já tem o foco).
    void openKeyboard (juce::TextEditor& te);
    // Teclado numérico; o do Android não tem o sinal de menos, então campos negativos usam o comum.
    juce::TextInputTarget::VirtualKeyboardType keyboardFor (bool negative);
    // Altura da tela coberta pelo teclado (0 = fechado ou fora do celular).
    int keyboardHeight();
}

class NumberField : public juce::TextEditor
{
public:
    NumberField();
    void setValue (double v, int decimals);
    std::function<void (double)> onCommit;
    std::function<void()> onFocusIn;
    void focusGained (FocusChangeType t) override { TextEditor::focusGained (t); if (onFocusIn) onFocusIn(); }
    void mouseUp (const juce::MouseEvent& e) override { TextEditor::mouseUp (e); fieldux::openKeyboard (*this); }
    void lookAndFeelChanged() override { TextEditor::lookAndFeelChanged(); fieldux::recolour (*this); }
    juce::TextInputTarget::VirtualKeyboardType getKeyboardType() override { return fieldux::keyboardFor (minV < 0); }
    double minV = -1e9, maxV = 1e9;

    bool keyPressed (const juce::KeyPress&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    double step = 0.1;

private:
    void commit();
    double last = 0;
    int dec = 1;
};

class BandRow : public juce::Component
{
public:
    BandRow();
    void resized() override;
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;

    void show (int index, const eq::Band& b, bool selected);

    juce::Label num;
    juce::ToggleButton on;
    juce::ComboBox type;
    NumberField fc, gain, q;
    juce::TextButton del;
    bool isSelected = false;
    std::function<void()> onFocus;
};

class BandList : public juce::Component
{
public:
    BandList();

    void setPreset (eq::Preset* p) { preset = p; refresh(); }
    void setSelected (int i);
    void refresh();   // atualiza valores (e recria linhas se o número de bandas mudou)

    std::function<void (int)> onSelect;
    std::function<void()> onEdit;
    std::function<void()> onAdd;

    void resized() override;
    void paint (juce::Graphics&) override;

    static constexpr int rowH = 34, headH = 24, maxBands = 200;

private:
    void layoutRows();
    eq::Preset* preset = nullptr;
    int selected = 0;

    juce::Viewport view;
    juce::Component content;
    juce::OwnedArray<BandRow> rows;
    juce::TextButton add { u8 ("Banda") };
};
