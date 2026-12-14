// MadCatOTR - targets e presets fixos herdados do MadCatEQ.
#pragma once

#include <JuceHeader.h>
#include "EqCore.h"
#include "Squig.h"

namespace targets
{

struct Target
{
    juce::String group, name;     // grupo do MadCatEQ (dev, game, iem, cri, cri7, epzm, epzg, prc, sr, ank)
    std::vector<double> v;        // dB na grade do squiglink (480 pontos)
    juce::String id() const { return "tg:" + group + ":" + name; }
};

struct RawPreset
{
    juce::String group, name;     // kz, fiio
    eq::Preset preset;
    juce::String id() const { return "raw:" + group + ":" + name; }
};

struct Sub { juce::String group, label; };
struct Brand { juce::String id, label; std::vector<Sub> subs; };   // subs vazias = o grupo é o próprio id

const std::vector<Target>& all();
const Target* find (const juce::String& group, const juce::String& name);
const std::vector<RawPreset>& raws();
const std::vector<Brand>& brands();
juce::String groupLabel (const juce::String& group);

// Normalização e suavização do squiglink de onde cada grupo de presets veio (NV_SRC do MadCatEQ).
struct Nv
{
    double y = 40;          // escala do eixo Y (dB)
    squig::Normalize n;     // modo, dB, Hz e suavização
};
Nv nvDefault();
Nv nvForGroup (const juce::String& group);

// EasyEQ (ideia do squig.link do AnkraMutt): região, estilo, targets 711/5128 e faixa.
struct EzOption
{
    juce::String id, name;
    juce::String g711, t711, g5128, t5128;
    juce::var r0, r1;   // número em Hz ou "norm"
};
struct EzArea { juce::String id, name; std::vector<EzOption> options; };
const std::vector<EzArea>& easyEq();

} // namespace targets
