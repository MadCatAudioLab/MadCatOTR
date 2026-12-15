// MadCatOTR - abas Auto EQ, EasyEQ e IR (no lugar da tabela de bandas).
#pragma once

#include <JuceHeader.h>
#include <array>
#include <optional>
#include "I18n.h"
#include "AutoEqService.h"
#include "BandList.h"
#include "IrStore.h"
#include "RoomSim.h"
#include "Targets.h"
#include "PresetStore.h"
#include "Theme.h"

// Campo numérico opcional: vazio = "auto" (NaN).
class OptField : public juce::TextEditor
{
public:
    OptField();
    void setOpt (double v);
    double getOpt() const;
    // Campo "Limitar quantidade de bandas": vazio = sem limite (0).
    void makeBandLimit();
    void setLimit (int n) { setText (n > 0 ? juce::String (n) : juce::String(), false); }
    int getLimit() const;
    std::function<void()> onCommit;
    void mouseUp (const juce::MouseEvent& e) override { TextEditor::mouseUp (e); fieldux::openKeyboard (*this); }
    void lookAndFeelChanged() override { TextEditor::lookAndFeelChanged(); fieldux::recolour (*this); }
    juce::TextInputTarget::VirtualKeyboardType getKeyboardType() override { return juce::TextInputTarget::decimalKeyboard; }
};

// Rótulo pequeno em maiúsculas, como os do MadCatEQ (.nvb, .aq-t label).
class Caption : public juce::Label
{
public:
    explicit Caption (const juce::String& t = {});
    void paint (juce::Graphics&) override;
};

class Switch : public juce::ToggleButton
{
public:
    explicit Switch (const juce::String& tip = {}) { setTooltip (tip); }
};

// Botões lado a lado, um ligado (como .ezr / .nvs do MadCatEQ).
class Segmented : public juce::Component, public juce::SettableTooltipClient
{
public:
    Segmented (juce::StringArray labels);
    void setIndex (int i);
    int getIndex() const { return index; }
    std::function<void (int)> onChange;
    void resized() override;

private:
    juce::OwnedArray<juce::TextButton> buttons;
    int index = 0;
};

// Opções lado a lado em que dá para não ter nenhuma: tocar na ligada desliga. Largura proporcional ao texto.
class ChoiceRow : public juce::Component
{
public:
    explicit ChoiceRow (const juce::StringArray& labels);
    void setIndex (int i);                      // -1 = nenhuma
    int getIndex() const { return index; }
    std::function<void (int)> onPick;           // a opção tocada, ou -1 se era a ligada
    void resized() override;

private:
    juce::OwnedArray<juce::TextButton> buttons;
    int index = -1;
};

class AutoEqPanel : public juce::Component
{
public:
    AutoEqPanel();
    void resized() override;
    void paint (juce::Graphics&) override;

    // estado vindo da janela
    void setManual (const AqConstraints& c, const juce::String& mode);
    void setPresetsConstraints (const AqConstraints& c);
    void setNv (const NvOverride& n);
    void setTargetChoice (const juce::String& tgId, const juce::String& fileName);
    void setStatus (const juce::String& s);
    void setPresetsBlockVisible (bool v);   // celular: sem o bloco "Presets dos targets" (fica na aba Presets)

    AqConstraints manual() const;
    juce::String manualMode() const { return mode; }
    AqConstraints presetsConstraints() const;
    NvOverride nv() const;

    std::function<void (const juce::String& tgId)> onTargetPicked;   // id de target embutido
    std::function<void()> onLoadTarget, onClearTarget, onRunManual, onRecalc, onChanged, onNvChanged;

private:
    void fillFields (NumberField* f[6], const AqConstraints& c);
    void markCustom();

    // esquerda: Auto EQ manual
    juce::ComboBox target, constraints;
    juce::TextButton loadTg { u8 ("Carregar target") }, run { u8 ("Gerar Auto EQ") }, tgClear;
    Switch mLs, mHs;
    OptField mN, pN;
    NumberField mF0, mF1, mG0, mG1, mQ0, mQ1;
    // direita: presets dos targets
    NumberField pF0, pF1, pG0, pG1, pQ0, pQ1;
    Switch pLs, pHs;
    Segmented nvMode { { "dB", "Hz" } };
    OptField nvDb, nvHz, nvSm, nvY;
    juce::TextButton nvAuto { "Auto" }, recalc { u8 ("Recalcular presets") };
    juce::Label status;
    juce::OwnedArray<Caption> caps;
    juce::String mode = "def", fileTgName;
    bool modeAutoSet = false, filling = false, presetsBlock = true;
    int mLast = 0;
    juce::Rectangle<int> leftArea, rightArea;
};

// EasyEQ: um estilo por região (ou nenhum). O toque já aplica; quem decide o que muda no EQ é a janela.
class EasyEqPanel : public juce::Component
{
public:
    EasyEqPanel();
    void resized() override;
    void paint (juce::Graphics&) override;
    void show (const std::array<int, easyfit::numAreas>& options, bool rig5128, bool add);   // -1 = região desligada
    void setInfo (const juce::String& s);

    std::function<void (int area, int option)> onPick;   // option -1 = desligar a região
    std::function<void (bool)> onRig, onAdd;

private:
    juce::OwnedArray<ChoiceRow> choices;
    juce::OwnedArray<juce::Label> names;
    Segmented rig { { "711", "5128" } };
    Switch addSw;
    juce::Label info;
    Caption rigCap, addCap;
};

class IrPanel : public juce::Component
{
public:
    IrPanel();
    void setItems (std::vector<IrItem>* list, double rate);
    void resized() override;
    void paint (juce::Graphics&) override;
    void setNote (const juce::String& s) { note.setText (s, juce::dontSendNotification); }

    std::function<void()> onAdd, onChanged;

private:
    struct Row : public juce::Component
    {
        Switch on;
        juce::Label name, meta;
        NumberField gain;
        juce::TextButton del;
        void resized() override;
    };
    void rebuild();
    std::vector<IrItem>* items = nullptr;
    double rate = 48000;
    juce::OwnedArray<Row> rows;
    juce::Viewport view;
    juce::Component content;
    juce::TextButton add { u8 ("Adicionar IR (.wav)") };
    juce::Label note;
};

// Aba Sala: simulação de monitores em sala (fase 2).
class RoomPanel : public juce::Component
{
public:
    RoomPanel();
    void resized() override;
    void paint (juce::Graphics&) override;
    void setState (const juce::String& roomId, double amount, bool on);
    void setInfo (const juce::String& s) { info.setText (s, juce::dontSendNotification); }

    juce::String roomId() const;
    double amount() const { return amountSlider.getValue() / 100.0; }
    bool roomOn() const { return ab.getIndex() == 1; }
    void toggleAB();

    std::function<void()> onChanged;

private:
    void refreshDesc();
    Segmented rooms;
    juce::Label desc, info, credits;
    juce::Slider amountSlider { juce::Slider::LinearHorizontal, juce::Slider::NoTextBox };
    juce::Label amountLbl;
    Segmented ab;
    juce::OwnedArray<Caption> caps;
};

// Aba Microfone (só Windows): volume e supressão de ruído (RNNoise) na voz, enviados a um cabo de áudio virtual.
class MicPanel : public juce::Component
{
public:
    MicPanel();
    void resized() override;
    void paint (juce::Graphics&) override;

    void setSettings (const MicSettings& m);
    MicSettings settings() const;
    // Microfones e saídas do Windows para as listas; "cable" é o cabo virtual que será usado se a saída ficar em Automático.
    void setDevices (const juce::StringArray& inputs, const juce::StringArray& outputs, const juce::String& cable);
    // Situação (texto já pronto) e se há algo a resolver (fica em destaque).
    void setStatus (const juce::String& text, bool warn);
    // Botão "Instalar o cabo": aparece só no Windows e só enquanto não há cabo. busy = instalando agora (botão desligado).
    void setCableInstall (bool show, bool busy);

    std::function<void()> onChanged, onRefresh, onInstallCable;

private:
    struct Row
    {
        juce::Slider s { juce::Slider::LinearHorizontal, juce::Slider::NoTextBox };
        juce::Label val;
        std::function<juce::String (double)> fmt;
    };
    void setupRow (Row& r, double lo, double hi, double step, double dbl, std::function<juce::String (double)> fmt,
                   const juce::String& tip);
    void refreshEnabled();
    void fillBoxes();

    Switch master, ns;
    Row gain, vad, grace, retro, mix;
    juce::Label status, note, masterLbl, nsLbl;
    bool statusWarn = false;
    juce::ComboBox inBox, outBox;
    juce::StringArray ins, outs;
    juce::String selIn, selOut, cableName;
    juce::TextButton refreshBtn { u8 ("Atualizar lista") };
    juce::TextButton installBtn { u8 ("Instalar o cabo") };
    bool showInstall = false;
    juce::OwnedArray<Caption> caps;
};

// Janela "Parâmetros dos presets" (como a do MadCatEQ ao carregar a FR): restrições do Auto EQ dos presets
// dos targets deste fone. No celular ela abre no centro da tela e traz também a normalização (no Windows, a
// normalização fica na aba Auto EQ). OK devolve os valores; Cancelar não devolve nada.
struct PresetParams
{
    AqConstraints constraints;
    NvOverride nv;
};

class PresetParamsDialog : public juce::Component
{
public:
    using Done = std::function<void (std::optional<PresetParams>)>;
    PresetParamsDialog (const PresetParams& start, bool mobile, const juce::String& phone, Done done);
    ~PresetParamsDialog() override;
    void resized() override;
    void paint (juce::Graphics&) override;

    static void show (juce::Component* parent, const PresetParams& start, bool mobile, const juce::String& phone, Done done);

private:
    void fill (const PresetParams& p);
    void finish (bool ok);
    void resizedMobile();

    const PresetParams initial;
    const bool mobile;
    const juce::String phone;
    Done onDone;
    NumberField f0, f1, g0, g1, q0, q1;
    OptField n;
    Switch ls, hs;
    Segmented nvMode { { "dB", "Hz" } };
    OptField nvDb, nvHz, nvSm, nvY;
    juce::OwnedArray<Caption> caps;
    juce::Label info;
    juce::TextButton def { u8 ("Padrão") }, cancel { u8 ("Cancelar") }, ok { "OK" };
    bool finished = false;
};
