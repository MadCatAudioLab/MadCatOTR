// MadCatOTR - Auto EQ: restrições, cálculo dos presets por target em segundo plano,
// Auto EQ manual e EasyEQ (mesma lógica do MadCatEQ).
#pragma once

#include <JuceHeader.h>
#include "EqCore.h"
#include "Squig.h"
#include "Targets.h"

struct AqConstraints
{
    double f0 = 20, f1 = 15000, g0 = -12, g1 = 12, q0 = 0.5, q1 = 2;
    bool pk = true, lsq = true, hsq = true;
    int bands = 5;

    squig::Config toConfig() const;
    juce::String signature() const;
    juce::var toVar() const;
    static AqConstraints fromVar (const juce::var&, const AqConstraints& def);
    static AqConstraints presetsDefault() { return {}; }                                   // "MadCat (presets)"
    static AqConstraints squigDefault() { AqConstraints c; c.f0 = 20; c.f1 = 20000; c.g0 = -40; c.g1 = 40; c.q0 = 0.1; c.q1 = 10; c.lsq = c.hsq = true; c.bands = 10; return c; }   // "Default"
    static AqConstraints autoEqDefault() { AqConstraints c; c.f1 = 15000; c.bands = 10; return c; }   // "Auto EQ"
};

// Normalização escolhida pelo usuário: campos vazios (NaN) = cada preset usa a do squiglink dele.
struct NvOverride
{
    double y = std::numeric_limits<double>::quiet_NaN();
    int mode = -1;   // -1 auto, 0 dB, 1 Hz
    double db = std::numeric_limits<double>::quiet_NaN();
    double hz = std::numeric_limits<double>::quiet_NaN();
    double smooth = std::numeric_limits<double>::quiet_NaN();

    targets::Nv apply (targets::Nv base) const;
    juce::String signature() const;
    juce::var toVar() const;
    static NvOverride fromVar (const juce::var&);
};

// FR do fone na grade do squiglink.
struct FrData
{
    juce::String name;
    std::vector<double> grid;   // vazio = sem FR
    bool empty() const { return grid.empty(); }
    juce::String hash() const;
};

// Converte o resultado do motor para bandas do app (LSQ -> LSC, HSQ -> HSC), como o MadCatEQ arredonda.
std::vector<eq::Band> toBands (const std::vector<squig::Filter>& fl);

// Curva normalizada pronta para o gráfico/Auto EQ: dados + deslocamento.
squig::Curve curveWithOffset (const std::vector<double>& grid, const squig::Normalize& n, bool smoothed = false);

class PresetCalculator : private juce::AsyncUpdater
{
public:
    PresetCalculator();
    ~PresetCalculator() override;

    // Recalcula os presets de todos os targets para esta FR (cancela o cálculo anterior).
    void start (const FrData& fr, const AqConstraints& c, const NvOverride& nvo);
    void stop();
    bool running() const { return busy.load(); }
    int done() const { return doneCount.load(); }
    int total() const { return totalCount; }

    // Presets já calculados (id do target -> preset). Acesso só na thread da interface.
    std::map<juce::String, eq::Preset> results;
    juce::String signature;   // FR + restrições + normalização
    std::function<void()> onProgress;

    static juce::String makeSignature (const FrData& fr, const AqConstraints& c, const NvOverride& nvo);

private:
    void handleAsyncUpdate() override;

    juce::ThreadPool pool;
    std::atomic<int> generation { 0 }, doneCount { 0 };
    std::atomic<bool> busy { false };
    int totalCount = 0;
    juce::CriticalSection lock;
    std::vector<std::pair<juce::String, eq::Preset>> pending;
};

namespace autoeqx
{
    // Auto EQ manual: FR e target com a normalização do gráfico.
    eq::Preset manual (const FrData& fr, const std::vector<double>& targetGrid, const juce::String& targetName,
                       const AqConstraints& c, const NvOverride& nvo, juce::String& error);

    // EasyEQ. base = bandas atuais (somar) ou vazio (substituir).
    eq::Preset easy (const FrData& fr, const targets::EzOption& opt, bool rig5128, const std::vector<eq::Band>& base,
                     bool add, juce::String& info, juce::String& error);
}
