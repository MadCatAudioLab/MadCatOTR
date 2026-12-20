// MadCatOTR - targets e presets fixos herdados do MadCatEQ.
#pragma once

#include <JuceHeader.h>
#include "EqCore.h"
#include "Squig.h"

namespace targets
{

struct Target
{
    juce::String group, name;     // grupo do MadCatEQ (dev, game, iem, cri, cri7, epzm, epzg, prc, sr, ank, mdt, ea)
    std::vector<double> v;        // dB na grade do squiglink (480 pontos)
    juce::String folder;          // só nos ocultos do HuiHiFi (mdh): a marca do fone
    juce::String id() const { return "tg:" + group + ":" + (folder.isNotEmpty() ? folder + "/" : juce::String()) + name; }
};

struct RawPreset
{
    juce::String group, name;     // kz, fiio
    eq::Preset preset;
    juce::String id() const { return "raw:" + group + ":" + name; }
};

struct Sub { juce::String group, label; };
// subs vazias = o grupo é o próprio id. hidden = subabas que a pata do título libera (IEMs do bloco crv do MadCatEQ);
// numa marca sem subs, liberadas, os targets dela passam a ficar numa subaba "Targets", como no MadCatEQ.
struct Brand { juce::String id, label; std::vector<Sub> subs, hidden; };

const std::vector<Target>& all();   // os targets que entram no cálculo de presets (sem os ocultos)
const Target* find (const juce::String& group, const juce::String& name);

// Presets ocultos (easter egg da pata, como no MadCatEQ): FRs de IEMs usadas como alvo, calculadas só no toque.
// Grupos: tjm (Tanchjim), crim (Crinacle 5128), c7m (Crinacle 711), prm (Practiphile), mdm e mdh (Moondrop / HuiHiFi),
// eam (EarphoneArchive). hidden() decodifica na primeira chamada (Resources/iems.bin, o bloco "crv" do MadCatEQ).
const std::vector<Target>& hidden();
const Target* findById (const juce::String& id);   // visíveis e ocultos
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

// EasyEQ (ideia do squig.link do AnkraMutt): região, estilo e targets 711/5128. Ordem e faixas das regiões: easyfit::edges.
struct EzOption
{
    juce::String id, name;
    juce::String g711, t711, g5128, t5128;
};
struct EzArea { juce::String id, name; std::vector<EzOption> options; };
const std::vector<EzArea>& easyEq();

} // namespace targets
