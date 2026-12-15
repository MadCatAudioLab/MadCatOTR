#include "MicDsp.h"

#include <algorithm>
#include <cmath>
#include <cstring>

extern "C" {
#include "rnnoise.h"
}

namespace micdsp
{
struct Processor::Rn
{
    DenoiseState* st = nullptr;
    Rn() { st = rnnoise_create (nullptr); }   // nullptr = modelo embutido
    ~Rn() { if (st) rnnoise_destroy (st); }
};

static constexpr size_t kFifoCap = 48000;     // 1 s de folga

Processor::Processor()
    : rn (new Rn)
{
    outFifo.assign (kFifoCap, 0.0f);
    reset();
}

Processor::~Processor() = default;

void Processor::reset()
{
    if (rn->st) { rnnoise_destroy (rn->st); rn->st = rnnoise_create (nullptr); }
    inFill = 0;
    qHead = qCount = 0;
    holdLeft = 0;
    lastGate = 1.0f;
    outRead = outWrite = 0;
    outCount = 0;
    // um quadro de silêncio de folga: a entrada chega em blocos de tamanho qualquer
    for (int i = 0; i < kFrame; ++i) { outFifo[outWrite] = 0.0f; outWrite = (outWrite + 1) % kFifoCap; ++outCount; }
}

void Processor::setParams (const Params& p)
{
    pNs.store (p.ns);
    pGainLin.store ((float) std::pow (10.0, std::clamp (p.gainDb, -40.0, 40.0) / 20.0));
    pVad.store ((float) std::clamp (p.vadPct / 100.0, 0.0, 1.0));
    pMix.store ((float) std::clamp (p.mixPct / 100.0, 0.0, 1.0));
    pHold.store (std::clamp ((int) std::lround (p.graceMs / 10.0), 0, 500));
    pRetro.store (std::clamp ((int) std::lround (p.retroMs / 10.0), 0, 10));
}

int Processor::latencySamples() const
{
    return (1 + pRetro.load()) * kFrame;
}

static float toDb (float peak) { return peak > 1.0e-6f ? 20.0f * std::log10 (peak) : -120.0f; }

void Processor::runFrame()
{
    const bool ns = pNs.load();
    const float gain = pGainLin.load();
    const float thr = pVad.load();

    Frame& f = ring[(size_t) ((qHead + qCount) % kQ)];
    float peak = 0.0f;
    float x[kFrame];
    for (int i = 0; i < kFrame; ++i)
    {
        const float v = std::clamp (inBuf[(size_t) i] * gain, -4.0f, 4.0f);   // o volume pode passar de 0 dBFS antes do RNNoise
        f.dry[(size_t) i] = v;
        x[i] = v * 32768.0f;
        peak = std::max (peak, std::fabs (v));
    }
    inDb.store (toDb (peak), std::memory_order_relaxed);

    if (ns)
    {
        const float p = rnnoise_process_frame (rn->st, x, x);
        vad.store (p, std::memory_order_relaxed);
        f.voice = p >= thr;
        for (int i = 0; i < kFrame; ++i) f.wet[(size_t) i] = x[i] / 32768.0f;
    }
    else
    {
        f.voice = true;
        f.wet = f.dry;
        vad.store (1.0f, std::memory_order_relaxed);
    }
    ++qCount;

    const int retro = pRetro.load();
    const int hold = pHold.load();
    while (qCount > retro)
    {
        // porta do quadro mais antigo: aberta se há voz nele ou nos "retro" quadros seguintes, ou durante o "segurar"
        bool voice = false;
        for (int k = 0; k < qCount; ++k) voice = voice || ring[(size_t) ((qHead + k) % kQ)].voice;
        bool open;
        if (! ns) open = true;
        else if (voice) { holdLeft = hold; open = true; }
        else if (holdLeft > 0) { --holdLeft; open = true; }
        else open = false;

        const Frame& o = ring[(size_t) qHead];
        const float target = open ? 1.0f : 0.0f;
        const float mix = ns ? pMix.load() : 0.0f;   // sem supressão: só o som original (com o volume)
        float opk = 0.0f;
        for (int i = 0; i < kFrame; ++i)
        {
            const float g = lastGate + (target - lastGate) * ((float) (i + 1) / (float) kFrame);   // rampa de 10 ms
            float y = mix * (o.wet[(size_t) i] * g) + (1.0f - mix) * o.dry[(size_t) i];
            y = std::clamp (y, -1.0f, 1.0f);
            opk = std::max (opk, std::fabs (y));
            outFifo[outWrite] = y;
            outWrite = (outWrite + 1) % kFifoCap;
            ++outCount;
        }
        lastGate = target;
        outDb.store (toDb (opk), std::memory_order_relaxed);
        qHead = (qHead + 1) % kQ;
        --qCount;
    }
}

void Processor::process (const float* in, float* out, int n)
{
    int done = 0;
    while (done < n)
    {
        const int take = std::min (n - done, kFrame - inFill);
        std::memcpy (inBuf.data() + inFill, in + done, (size_t) take * sizeof (float));
        inFill += take;
        done += take;
        if (inFill == kFrame)
        {
            runFrame();
            inFill = 0;
        }
    }
    for (int i = 0; i < n; ++i)
    {
        if (outCount > 0)
        {
            out[i] = outFifo[outRead];
            outRead = (outRead + 1) % kFifoCap;
            --outCount;
        }
        else
            out[i] = 0.0f;   // ainda sem quadro pronto
    }

    // o "abrir antes da fala" foi reduzido: joga fora o excesso para não ficar com atraso a mais
    const size_t maxCount = (size_t) (pRetro.load() + 3) * kFrame;
    while (outCount > maxCount)
    {
        outRead = (outRead + kFrame) % kFifoCap;
        outCount -= kFrame;
    }
}

// ---------------------------------------------------------------------------------------------------
DriftFifo::DriftFifo (int targetSamples, size_t capacity)
    : buf (capacity, 0.0f), target (targetSamples)
{
    reset();
}

void DriftFifo::reset()
{
    wr.store (4);          // guarda 4 amostras de zero atrás da leitura (a interpolação olha para trás)
    rd.store (4);
    rdLocal = 4;
    frac = 0.0;
    primed = false;
    std::fill (buf.begin(), buf.end(), 0.0f);
}

int DriftFifo::fill() const
{
    return (int) (wr.load (std::memory_order_acquire) - rd.load (std::memory_order_acquire));
}

void DriftFifo::push (const float* in, int n)
{
    size_t w = wr.load (std::memory_order_relaxed);
    const size_t r = rd.load (std::memory_order_acquire);
    // sobra espaço? (guarda 4 amostras para o consumidor)
    if (w + (size_t) n + 8 > r + buf.size())
    {
        over.fetch_add (1);
        return;   // saída parada ou muito atrasada: descarta este bloco
    }
    for (int i = 0; i < n; ++i) buf[(w + (size_t) i) % buf.size()] = in[i];
    wr.store (w + (size_t) n, std::memory_order_release);
}

void DriftFifo::pull (float* out, int n, double ratio)
{
    const size_t cap = buf.size();
    const size_t w = wr.load (std::memory_order_acquire);
    int avail = (int) (w - rdLocal);

    if (! primed)
    {
        if (avail >= target) primed = true;
        else { for (int i = 0; i < n; ++i) out[i] = 0.0f; return; }
    }

    // acerta a velocidade: enchimento acima do alvo -> lê um pouco mais rápido
    const double err = (double) (avail - target) / 4800.0;   // 100 ms de erro = 1 (satura em +-0,5%)
    const double adj = std::clamp (err, -1.0, 1.0) * 0.005;
    const double step = ratio * (1.0 + adj);

    for (int i = 0; i < n; ++i)
    {
        if ((long long) (w - rdLocal) < 3)   // falta amostra: silêncio e espera encher de novo
        {
            under.fetch_add (1);
            target = std::min (target + 240, 4800);   // mais folga na próxima
            for (int k = i; k < n; ++k) out[k] = 0.0f;
            primed = false;
            break;
        }
        const float y0 = buf[(rdLocal - 1) % cap], y1 = buf[rdLocal % cap], y2 = buf[(rdLocal + 1) % cap], y3 = buf[(rdLocal + 2) % cap];
        const float t = (float) frac;
        // Catmull-Rom
        const float a = -0.5f * y0 + 1.5f * y1 - 1.5f * y2 + 0.5f * y3;
        const float b = y0 - 2.5f * y1 + 2.0f * y2 - 0.5f * y3;
        const float c = -0.5f * y0 + 0.5f * y2;
        out[i] = ((a * t + b) * t + c) * t + y1;
        frac += step;
        while (frac >= 1.0) { frac -= 1.0; ++rdLocal; }
    }
    rd.store (rdLocal - 2, std::memory_order_release);   // libera o que já passou (guarda 2 amostras de folga)
}
}   // namespace micdsp
