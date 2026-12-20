// MadCatOTR - Auto EQ: restrições, cálculo dos presets por target em segundo plano,
// Auto EQ manual e EasyEQ (mesma lógica do MadCatEQ).
#pragma once

#include <JuceHeader.h>
#include <set>
#include "EqCore.h"
#include "Squig.h"
#include "Targets.h"
#include "EasyFit.h"

struct AqConstraints
{
    double f0 = 20, f1 = 15000, g0 = -12, g1 = 12, q0 = 0.5, q1 = 5;
    bool pk = true, lsq = true, hsq = true;
    int bands = 0;   // limite de bandas; 0 = sem limite (quantas forem precisas para chegar ao target)
    static constexpr int maxLimit = 100;

    squig::Config toConfig() const;
    juce::String signature() const;
    juce::var toVar() const;
    static AqConstraints fromVar (const juce::var&, const AqConstraints& def);
    static AqConstraints presetsDefault() { return {}; }                                   // "MadCat (presets)"
    static AqConstraints squigDefault() { AqConstraints c; c.f0 = 20; c.f1 = 20000; c.g0 = -40; c.g1 = 40; c.q0 = 0.1; c.q1 = 10; c.lsq = c.hsq = true; return c; }   // "Default"
    static AqConstraints autoEqDefault() { AqConstraints c; c.f1 = 15000; c.q1 = 2; return c; }   // "Auto EQ"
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
    // Calcula já este target, na frente dos outros (a pessoa tocou nele antes de ficar pronto).
    void rush (const juce::String& targetId);
    // Presets ocultos (pata do título): calculados só no toque, um de cada vez, com a FR e os ajustes do momento.
    // O resultado chega por onOne (id, preset, assinatura com que foi calculado); quem chama decide se ainda vale.
    void computeOne (const targets::Target& t, const FrData& fr, const AqConstraints& c, const NvOverride& nvo);
    std::function<void (const juce::String&, const eq::Preset&, const juce::String&)> onOne;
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

    void compute (const targets::Target& t, int gen);
    FrData fr;
    AqConstraints cons;
    NvOverride nv;
    std::set<juce::String> taken;   // já calculado ou em cálculo (com lock)

    juce::ThreadPool pool;
    juce::ThreadPool rushPool { juce::ThreadPoolOptions{}.withThreadName ("AutoEQ já").withNumberOfThreads (1) };
    std::atomic<int> generation { 0 }, doneCount { 0 };
    std::atomic<bool> busy { false };
    int totalCount = 0;
    juce::CriticalSection lock;
    std::vector<std::pair<juce::String, eq::Preset>> pending;
    struct One { juce::String id, sig; eq::Preset p; };
    std::vector<One> onePending;
};

namespace autoeqx
{
    // Auto EQ manual: FR e target com a normalização do gráfico.
    eq::Preset manual (const FrData& fr, const std::vector<double>& targetGrid, const juce::String& targetName,
                       const AqConstraints& c, const NvOverride& nvo, juce::String& error);
}

// EasyEQ: 4 regiões, cada uma com os seus estilos (targets::easyEq()). O cálculo está em EasyFit.
namespace easyeq
{
    // Marca gravada nas bandas: região e estilo (a partir de 0).
    int tag (int area, int option);
    int areaOf (int tag);     // -1 = banda comum
    int optionOf (int tag);
    int validTag (int tag);   // 0 se não existe
    juce::String label (int area, int option);              // "Subs Profundo", no idioma do app
    juce::String key (bool rig5128, int area, int option);

    // Bandas da região, já marcadas. fr = FR na grade, com o que estiver por baixo já somado. Vazio sem erro = já está no alvo.
    std::vector<eq::Band> compute (const std::vector<double>& fr, bool rig5128, int area, int option, juce::String& error,
                                   const std::function<bool()>& cancelled = {});
}

// Calcula em segundo plano todos os estilos do EasyEQ para a FR do fone, para o toque aplicar na hora.
class EasyCalculator : private juce::AsyncUpdater
{
public:
    EasyCalculator();
    ~EasyCalculator() override;

    static juce::String makeSignature (const FrData& fr);
    void start (const FrData& fr, bool rig5128);   // só os estilos deste equipamento que ainda faltam
    bool has (bool rig5128) const;                 // todos os estilos do equipamento prontos
    void stop();
    bool running() const { return busy.load(); }
    int done() const { return doneCount.load(); }
    int total() const { return totalCount; }

    std::map<juce::String, std::vector<eq::Band>> results;   // easyeq::key -> bandas. Só na thread da interface.
    juce::String signature;
    std::function<void()> onProgress;

private:
    void handleAsyncUpdate() override;

    juce::ThreadPool pool;
    std::atomic<int> generation { 0 }, doneCount { 0 };
    std::atomic<bool> busy { false };
    int totalCount = 0;
    juce::CriticalSection lock;
    std::vector<std::pair<juce::String, std::vector<eq::Band>>> pending;
};
