// MadCatOTR - processamento da voz do microfone: volume, supressão de ruído (RNNoise) e porta de voz.
// C++ puro (sem JUCE): roda no app e nos testes. Sempre mono, 48 kHz, qualquer tamanho de bloco.
#pragma once

#include <array>
#include <atomic>
#include <cstddef>
#include <memory>
#include <vector>

namespace micdsp
{
struct Params
{
    bool ns = true;           // supressão de ruído ligada (desligada = só o volume)
    double gainDb = 0.0;      // volume, aplicado antes da supressão
    double vadPct = 85.0;     // limiar de voz: abaixo disso a porta fecha
    double graceMs = 200.0;   // quanto tempo a porta fica aberta depois da última voz
    double retroMs = 0.0;     // abre antes do começo da fala (acrescenta essa latência)
    double mixPct = 100.0;    // 100% = só o som limpo; menos = mistura com o original
};

class Processor
{
public:
    static constexpr int kFrame = 480;   // 10 ms a 48 kHz, o tamanho do quadro do RNNoise

    Processor();
    ~Processor();
    Processor (const Processor&) = delete;
    Processor& operator= (const Processor&) = delete;

    // Pode ser chamado de qualquer thread; vale a partir do próximo quadro.
    void setParams (const Params& p);

    // Lê n amostras (float, -1..1) e escreve n amostras. A saída tem um atraso fixo (latencySamples()).
    // Não aloca memória.
    void process (const float* in, float* out, int n);

    int latencySamples() const;
    void reset();

    // Medidores para a tela (dBFS, pico do último quadro) e a última probabilidade de voz (0..1).
    float inputDb() const { return inDb.load (std::memory_order_relaxed); }
    float outputDb() const { return outDb.load (std::memory_order_relaxed); }
    float voiceProb() const { return vad.load (std::memory_order_relaxed); }

private:
    struct Frame
    {
        std::array<float, kFrame> dry {}, wet {};
        bool voice = false;
    };
    void runFrame();

    struct Rn;
    std::unique_ptr<Rn> rn;

    std::atomic<bool> pNs { true };
    std::atomic<float> pGainLin { 1.0f }, pVad { 0.85f }, pMix { 1.0f };
    std::atomic<int> pHold { 20 }, pRetro { 0 };

    std::array<float, kFrame> inBuf {};
    int inFill = 0;
    std::vector<float> outFifo;      // saída já pronta (anel simples)
    size_t outRead = 0, outWrite = 0, outCount = 0;
    static constexpr int kQ = 16;
    std::array<Frame, kQ> ring;      // quadros esperando a decisão da porta (lookahead = retro)
    int qHead = 0, qCount = 0;
    int holdLeft = 0;
    float lastGate = 1.0f;
    std::atomic<float> inDb { -120.0f }, outDb { -120.0f }, vad { 0.0f };
    bool primed = false;
};

// Fila entre o relógio do microfone e o relógio da saída (os dois dispositivos nunca têm exatamente a mesma taxa).
// Um produtor (callback do microfone) e um consumidor (callback da saída), sem travas. O consumidor lê com
// interpolação e acerta a velocidade de leitura em até 0,5% para manter o enchimento perto do alvo: sem estalos.
class DriftFifo
{
public:
    explicit DriftFifo (int targetSamples = 1200, size_t capacity = 48000);

    void push (const float* in, int n);                    // produtor
    void pull (float* out, int n, double ratio = 1.0);     // consumidor; ratio = amostras lidas por amostra escrita (taxa entrada / taxa saída)
    void reset();

    int fill() const;                                      // amostras esperando
    int underruns() const { return under.load(); }
    int overruns() const { return over.load(); }
    int targetSamples() const { return target; }   // sobe sozinho (de 240 em 240) quando a fila esvazia, até 100 ms

private:
    std::vector<float> buf;
    std::atomic<size_t> wr { 0 }, rd { 0 };                // índices absolutos (crescem sempre)
    std::atomic<int> under { 0 }, over { 0 };
    int target;
    // só do consumidor
    double frac = 0.0;
    bool primed = false;
    size_t rdLocal = 0;
};
}   // namespace micdsp
