// MadCatOTR - presets e estado do app, guardados em JSON
// (%APPDATA%\MadCatOTR\state.json no Windows).
#pragma once

#include <JuceHeader.h>
#include "EqCore.h"
#include "AutoEqService.h"
#include "IrStore.h"

struct StoredPreset
{
    juce::String id;
    eq::Preset preset;
    bool builtIn = false;
};

struct AppState
{
    eq::Preset work;                 // o que está na tela e no APO
    juce::String selectedId;         // preset de origem do que está na tela
    bool eqOn = true;
    double graphRate = 48000.0;
    juce::String theme = "system";   // system, light, dark
    juce::String lang;               // "", "pt" ou "en" ("" = o idioma do Windows)
    std::vector<StoredPreset> presets;   // só os do usuário

    // FR do fone e target do Auto EQ manual (na grade do squiglink)
    FrData fr;
    juce::String tgName, tgId;       // tgId = id de um target embutido, ou vazio se veio de arquivo
    std::vector<double> tgGrid;

    AqConstraints aqPresets = AqConstraints::presetsDefault();
    AqConstraints aqManual = AqConstraints::squigDefault();
    juce::String aqManualMode = "def";   // def, auto, mc, cus
    NvOverride nvo;

    juce::String ezArea = "subs", ezOption = "deep";
    bool ez5128 = false, ezAdd = false;

    std::vector<IrItem> irs;

    // presets calculados por target (cache): assinatura + id -> preset
    juce::String tgCacheSig;
    std::map<juce::String, eq::Preset> tgCache;

    juce::StringArray openGroups { "cus" };
    juce::String tab = "bands";
};

namespace store
{
    juce::File stateFile();
    AppState load();
    bool save (const AppState& s);
    // Aplica o idioma salvo (ou o do Windows) antes de a janela ser montada.
    void applyLanguage (const juce::String& lang);
    juce::String savedLanguage();

    juce::var bandToVar (const eq::Band& b);
    eq::Band bandFromVar (const juce::var& v);
    juce::var presetToVar (const eq::Preset& p);
    eq::Preset presetFromVar (const juce::var& v);

    std::vector<StoredPreset> builtIns();
    juce::String newId();
}
