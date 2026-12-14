// MadCatOTR - abas Auto EQ, EasyEQ e IR (no lugar da tabela de bandas).
#pragma once

#include <JuceHeader.h>
#include "I18n.h"
#include "AutoEqService.h"
#include "BandList.h"
#include "IrStore.h"
#include "Targets.h"
#include "Theme.h"

// Campo numérico opcional: vazio = "auto" (NaN).
class OptField : public juce::TextEditor
{
public:
    OptField();
    void setOpt (double v);
    double getOpt() const;
    std::function<void()> onCommit;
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

    AqConstraints manual() const;
    juce::String manualMode() const { return mode; }
    AqConstraints presetsConstraints() const;
    NvOverride nv() const;

    std::function<void (const juce::String& tgId)> onTargetPicked;   // id de target embutido
    std::function<void()> onLoadTarget, onRunManual, onRecalc, onChanged, onNvChanged;

private:
    void fillFields (NumberField* f[6], const AqConstraints& c);
    void markCustom();

    // esquerda: Auto EQ manual
    juce::ComboBox target, constraints;
    juce::TextButton loadTg { u8 ("Carregar target") }, run { u8 ("Gerar Auto EQ") };
    Switch mLs, mHs;
    NumberField mN, mF0, mF1, mG0, mG1, mQ0, mQ1;
    // direita: presets dos targets
    NumberField pF0, pF1, pG0, pG1, pQ0, pQ1, pN;
    Switch pLs, pHs;
    Segmented nvMode { { "dB", "Hz" } };
    OptField nvDb, nvHz, nvSm, nvY;
    juce::TextButton nvAuto { "Auto" }, recalc { u8 ("Recalcular presets") };
    juce::Label status;
    juce::OwnedArray<Caption> caps;
    juce::String mode = "def", fileTgName;
    bool modeAutoSet = false, filling = false;
    juce::Rectangle<int> leftArea, rightArea;
};

class EasyEqPanel : public juce::Component
{
public:
    EasyEqPanel();
    void resized() override;
    void paint (juce::Graphics&) override;
    void setChoice (const juce::String& area, const juce::String& option, bool rig5128, bool add);
    void setInfo (const juce::String& s);
    void setFreeInfo (const juce::String& s);

    juce::String area() const;
    juce::String option() const;
    bool rig5128() const { return rig.getIndex() == 1; }
    bool add() const { return addSw.getToggleState(); }
    const targets::EzOption* currentOption() const;

    std::function<void()> onChanged, onRun;

private:
    void fillOptions (const juce::String& keep);
    juce::ComboBox areaBox, optBox;
    Segmented rig { { "711", "5128" } };
    Switch addSw { u8 ("Mantém as bandas atuais e acrescenta até 5 bandas do EasyEQ.") };
    juce::Label info, freeInfo;
    juce::TextButton run { u8 ("Gerar EasyEQ") };
    juce::OwnedArray<Caption> caps;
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
