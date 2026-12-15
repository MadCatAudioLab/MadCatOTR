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

// Microfone (só Windows): o próprio app captura o microfone, aplica volume e supressão de ruído (RNNoise) e manda
// o resultado para um cabo de áudio virtual (VB-Cable), que vira o microfone nas chamadas. Não usa o Equalizer APO.
struct MicSettings
{
    bool on = false;            // chave geral: desligada = nada no microfone
    bool nsOn = true;           // supressão de ruído (RNNoise) ligada (vale quando a chave geral está ligada)
    double gainDb = 0.0;        // volume do microfone (-20 a +20 dB); vale com ou sem a supressão
    double vadPct = 85.0;       // limiar de voz: abaixo disso o som é silenciado
    double graceMs = 200.0;     // quanto tempo o som fica aberto depois da última voz
    double retroMs = 0.0;       // abre um pouco antes do começo da fala (acrescenta essa latência)
    double mixPct = 100.0;      // 100% = só o som limpo; menos = mistura com o original
    juce::String inName;        // microfone de entrada (vazio = o padrão do Windows)
    juce::String outName;       // saída do som limpo (vazio = acha o cabo virtual sozinho)

    bool operator== (const MicSettings&) const = default;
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

    MicSettings mic;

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
