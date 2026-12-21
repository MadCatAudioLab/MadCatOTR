// MadCatOTR - perfil por saída: um preset ligado a cada fone, DAC ou caixa.
//
// Quem aplica: no Windows, o próprio Equalizer APO (o arquivo leva um trecho por dispositivo, então vale com
// o app fechado); no Android, o EqService, que percebe a troca de saída e usa a curva daquela saída.
#pragma once

#include <JuceHeader.h>
#include "EqCore.h"

struct OutDevice
{
    juce::String key;        // identifica a saída: "win:{guid}", "bt:Nome", "usb:Nome", "wired", "speaker"… ("" = não sabe)
    juce::String name;       // nome do aparelho ("" nas saídas sem nome próprio)
    bool speaker = false;    // alto-falante do celular (no Windows nunca: ele não distingue caixa de fone)
    bool apo = true;         // Windows: o Equalizer APO está nesta saída
    bool operator== (const OutDevice&) const = default;
};

struct OutBind
{
    juce::String key, name;
    juce::String presetId;
    bool off = false;        // sem EQ nesta saída
    eq::Preset preset;       // cópia do preset: continua valendo se ele for apagado
};

namespace outputs
{
    OutDevice current();                                              // para onde o som está indo agora
    juce::String label (const juce::String& key, const juce::String& name);   // nome para mostrar

    // Texto do APO com um trecho por dispositivo (guid -> texto) e o resto das saídas com elseText.
    juce::String perDevice (const std::vector<std::pair<juce::String, juce::String>>& sections, const juce::String& elseText);

    // Curvas por saída para o EqService (JSON).
    juce::String toService (const std::vector<OutBind>& binds);
}
