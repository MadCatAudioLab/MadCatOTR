// MadCatOTR - presets e estado do app, guardados em JSON
// (%APPDATA%\MadCatOTR\state.json no Windows).
#pragma once

#include <JuceHeader.h>
#include "EqCore.h"
#include "AutoEqService.h"
#include "IrStore.h"
#include "OutputBinds.h"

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
    juce::String phoneImg;           // imagem do fone: JPEG em base64 (vazio = sem imagem)
    std::vector<StoredPreset> presets;   // só os do usuário

    // FR do fone e target do Auto EQ manual (na grade do squiglink)
    FrData fr;
    juce::String tgName, tgId;       // tgId = id de um target embutido, ou vazio se veio de arquivo
    std::vector<double> tgGrid;

    AqConstraints aqPresets = AqConstraints::presetsDefault();
    AqConstraints aqManual = AqConstraints::squigDefault();
    juce::String aqManualMode = "def";   // def, auto, mc, cus
    NvOverride nvo;

    // EasyEQ: equipamento da FR, Somar (mantém o que já estava na tela) e o nome do que estava antes dele.
    // O que está ligado em cada região fica nas próprias bandas (eq::Band::easy).
    bool ez5128 = false, ezAdd = false;
    juce::String ezBaseName;
    juce::String ezCacheSig;                                  // estilos já calculados para a FR
    std::map<juce::String, std::vector<eq::Band>> ezCache;

    std::vector<IrItem> irs;

    // simulação de monitores em sala (fase 2): roomId vazio = sem sala; roomOn = lado B do A/B
    juce::String roomId;
    double roomAmount = 0.7;
    bool roomOn = true;

    // presets calculados por target (cache): assinatura + id -> preset
    juce::String tgCacheSig;
    std::map<juce::String, eq::Preset> tgCache;

    // verificação de atualização (como no MadCatEQ): "auto" = a cada 7 dias ao abrir, "manual" = só pelo menu
    juce::String updMode = "auto";
    juce::int64 updLast = 0;         // ms desde 1970 da última verificação que deu certo

    bool mad = false;                // pata do título (como o mcX do MadCatEQ): presets ocultos liberados

    // perfil por saída: vínculos, a saída para a qual a tela foi ajustada e o ajuste não salvo que uma troca
    // automática tirou da tela (dá para trazer de volta pelo botão da saída)
    std::vector<OutBind> outBinds;
    juce::String outKey;
    std::optional<StoredPreset> outStash;

    juce::StringArray openGroups { "cus" };
    juce::String tab = "bands";
};

namespace store
{
    juce::File stateFile();
    AppState load();
    bool save (const AppState& s);
    juce::var toVar (const AppState& s);
    AppState fromVar (const juce::var& v);

    // Exportar/importar o fone completo (.madcatotr): FR, imagem, target, Auto EQ, presets calculados e Customs.
    juce::String exportPhone (const AppState& s);
    bool importPhone (AppState& s, const juce::String& json, juce::String& error);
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
