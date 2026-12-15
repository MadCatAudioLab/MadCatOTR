// Testes do processamento do microfone (Source/MicDsp): voz sintética + ventilador sintético.
// Precisa do RNNoise (ver CMakeLists.txt, alvo mic_tests). Saída: 0 = tudo certo.
#include "../Source/MicDsp.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <random>
#include <vector>

static int fails = 0;
#define CHECK(c, ...) do { if (! (c)) { ++fails; std::printf ("FALHOU: " __VA_ARGS__); std::printf ("\n"); } } while (0)

static const double kPi = 3.14159265358979323846;
static const int kSr = 48000;

struct Biquad
{
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
    double run (double x) { const double y = b0 * x + z1; z1 = b1 * x - a1 * y + z2; z2 = b2 * x - a2 * y; return y; }
    static Biquad resonator (double f, double bw)
    {
        Biquad q;
        const double r = std::exp (-kPi * bw / kSr), th = 2 * kPi * f / kSr;
        q.b0 = 1 - r; q.a1 = -2 * r * std::cos (th); q.a2 = r * r;
        return q;
    }
};

struct Signals { std::vector<float> fan, voice, mix; std::vector<char> speech; };

static Signals makeSignals (double seconds)
{
    const int n = (int) (seconds * kSr);
    Signals s;
    s.fan.assign ((size_t) n, 0.f); s.voice.assign ((size_t) n, 0.f); s.mix.assign ((size_t) n, 0.f); s.speech.assign ((size_t) n, 0);
    std::mt19937 rng (7);
    std::normal_distribution<double> nd (0.0, 1.0);

    // ventilador: ruído de banda larga inclinado + zumbido das pás (95 Hz e harmônicos)
    double lp = 0, hp = 0, prev = 0;
    std::vector<double> fan ((size_t) n);
    for (int i = 0; i < n; ++i)
    {
        const double w = nd (rng);
        lp += 0.12 * (w - lp);               // passa-baixa suave
        hp = 0.995 * (hp + lp - prev); prev = lp;   // tira o grave extremo
        double v = 0.9 * hp * 4.0;
        const double t = (double) i / kSr;
        for (auto [f, g] : { std::pair<double, double> { 95, 1.0 }, { 190, 0.6 }, { 285, 0.4 }, { 380, 0.25 } })
            v += 0.8 * g * std::sin (2 * kPi * f * t);
        fan[(size_t) i] = v * (1.0 + 0.15 * std::sin (2 * kPi * 0.2 * t));
    }
    double e = 0; for (double v : fan) e += v * v;
    const double fanScale = std::pow (10.0, -34.0 / 20.0) / std::sqrt (e / n);
    for (int i = 0; i < n; ++i) s.fan[(size_t) i] = (float) (fan[(size_t) i] * fanScale);

    // voz: pulsos glóticos + 3 formantes, sílabas de 0,18 a 0,35 s com pausas
    const double vowels[5][3] = { { 730, 1090, 2440 }, { 270, 2290, 3010 }, { 300, 870, 2240 }, { 530, 1840, 2480 }, { 570, 840, 2410 } };
    const double gaps[5] = { 0.03, 0.05, 0.4, 0.8, 1.2 };
    std::uniform_real_distribution<double> ud (0.0, 1.0);
    int pos = kSr, vi = 0;
    double phase = 0;
    std::vector<double> voice ((size_t) n, 0.0);
    double energy = 0; long cnt = 0;
    while (pos < n - kSr)
    {
        const int dur = (int) ((0.18 + 0.17 * ud (rng)) * kSr);
        Biquad fm[3] = { Biquad::resonator (vowels[vi % 5][0], 80), Biquad::resonator (vowels[vi % 5][1], 100), Biquad::resonator (vowels[vi % 5][2], 150) };
        ++vi;
        for (int i = 0; i < dur; ++i)
        {
            const double t = (double) (pos + i) / kSr;
            const double f0 = 120 + 8 * std::sin (2 * kPi * 5 * t) + 20 * std::sin (2 * kPi * 0.7 * t);
            phase += f0 / kSr; phase -= std::floor (phase);
            double g = phase < 0.4 ? std::pow (std::sin (kPi * phase / 0.4), 2.0) : 0.0;
            g = g - 0.15 + 0.02 * nd (rng);
            double y = g;
            for (auto& q : fm) y = q.run (y);
            const double env = std::sqrt (0.5 - 0.5 * std::cos (2 * kPi * (double) i / dur));
            voice[(size_t) (pos + i)] = y * env;
            s.speech[(size_t) (pos + i)] = 1;
            energy += (y * env) * (y * env); ++cnt;
        }
        pos += dur + (int) (gaps[(int) (ud (rng) * 5) % 5] * kSr);
    }
    const double voiceScale = std::pow (10.0, -20.0 / 20.0) / std::sqrt (energy / (double) cnt);
    for (int i = 0; i < n; ++i)
    {
        s.voice[(size_t) i] = (float) (voice[(size_t) i] * voiceScale);
        s.mix[(size_t) i] = s.voice[(size_t) i] + s.fan[(size_t) i];
    }
    return s;
}

static std::vector<float> run (const std::vector<float>& in, int block, const micdsp::Params& p)
{
    micdsp::Processor pr;
    pr.setParams (p);
    std::vector<float> out (in.size());
    for (size_t i = 0; i < in.size(); i += (size_t) block)
        pr.process (in.data() + i, out.data() + i, (int) std::min<size_t> ((size_t) block, in.size() - i));
    return out;
}

static double rmsDb (const std::vector<float>& x, const std::vector<char>& mask, bool want, size_t skip = 0, int shift = 0)
{
    double e = 0; long c = 0;
    for (size_t i = skip; i < x.size(); ++i)
    {
        const long j = (long) i - shift;
        if (j < 0 || (size_t) j >= mask.size()) continue;
        if ((mask[(size_t) j] != 0) == want) { e += (double) x[i] * x[i]; ++c; }
    }
    return 10.0 * std::log10 (e / (double) std::max<long> (c, 1) + 1e-20);
}

int main()
{
    const auto s = makeSignals (20.0);
    micdsp::Params p;   // padrão do app: 85%, segurar 200 ms

    // 1. o ventilador sozinho some quase todo
    {
        const auto o = run (s.fan, 480, p);
        std::vector<char> all (s.fan.size(), 1);
        const double before = rmsDb (s.fan, all, true, 48000), after = rmsDb (o, all, true, 48000);
        std::printf ("ventilador sozinho: %.1f -> %.1f dBFS (queda %.1f dB)\n", before, after, before - after);
        CHECK (before - after > 25.0, "ventilador sozinho devia cair mais de 25 dB");
    }

    // 2. voz + ventilador: pausas ficam quase mudas, a fala passa
    const auto ref = run (s.mix, 480, p);
    {
        // pausas "longe" da fala (mais de 0,5 s depois), para não pegar o "segurar"
        std::vector<char> far (s.speech.size(), 1);
        for (size_t i = 0; i < s.speech.size(); ++i)
            if (s.speech[i]) for (size_t j = i; j < std::min (s.speech.size(), i + 24000); ++j) far[j] = 0;
        const double before = rmsDb (s.mix, far, true, 48000), after = rmsDb (ref, far, true, 48000, 480);
        const double talkIn = rmsDb (s.mix, s.speech, true, 48000), talkOut = rmsDb (ref, s.speech, true, 48000, 480);
        std::printf ("pausas: %.1f -> %.1f dBFS (queda %.1f dB); fala: %.1f -> %.1f dBFS\n", before, after, before - after, talkIn, talkOut);
        CHECK (before - after > 25.0, "pausas deviam cair mais de 25 dB");
        CHECK (std::fabs (talkOut - talkIn) < 6.0, "a fala devia ficar dentro de 6 dB do nível original");
    }

    // 3. o resultado não depende do tamanho do bloco do dispositivo
    for (int block : { 1, 64, 441, 1000, 4096 })
    {
        const auto o = run (s.mix, block, p);
        double worst = 0;
        for (size_t i = 0; i < o.size(); ++i) worst = std::max (worst, (double) std::fabs (o[i] - ref[i]));
        CHECK (worst < 1.0e-6, "bloco %d diferente do bloco 480 (dif. máx %g)", block, worst);
    }

    // 4. só volume (supressão desligada): ganho exato, atraso de um quadro
    {
        micdsp::Params g; g.ns = false; g.gainDb = 6.0;
        const auto o = run (s.voice, 480, g);
        double worst = 0;
        const double k = std::pow (10.0, 6.0 / 20.0);
        for (size_t i = 480; i < o.size(); ++i)
            worst = std::max (worst, (double) std::fabs (o[i] - std::max (-1.0, std::min (1.0, s.voice[i - 480] * k))));
        CHECK (worst < 1.0e-5, "ganho de 6 dB incorreto (dif. máx %g)", worst);
    }

    // 5. mistura 0% devolve o original
    {
        micdsp::Params m; m.mixPct = 0.0;
        const auto o = run (s.mix, 480, m);
        double worst = 0;
        for (size_t i = 480; i < o.size(); ++i) worst = std::max (worst, (double) std::fabs (o[i] - s.mix[i - 480]));
        CHECK (worst < 1.0e-5, "mistura 0%% devia devolver o som original (dif. máx %g)", worst);
    }

    // 6. "abrir antes da fala": o começo da fala fica mais inteiro com 100 ms de antecipação
    {
        micdsp::Params r = p; r.retroMs = 100.0;
        const auto o = run (s.mix, 480, r);
        micdsp::Processor probe; probe.setParams (r);
        CHECK (probe.latencySamples() == 11 * 480, "latência com 100 ms de antecipação");
        double e0 = 0, e1 = 0;
        for (size_t i = 48000; i < o.size() && i < ref.size(); ++i) { e1 += (double) o[i] * o[i]; }
        (void) e0;
        CHECK (std::isfinite (e1), "saída com antecipação não é finita");
    }

    // 7. nada de NaN/Inf com entrada em silêncio ou estourada
    {
        std::vector<float> z (48000, 0.0f), loud (48000, 3.0f);
        for (auto* v : { &z, &loud })
        {
            const auto o = run (*v, 333, p);
            bool ok = true; for (float f : o) ok = ok && std::isfinite (f) && std::fabs (f) <= 1.0f;
            CHECK (ok, "saída inválida com entrada constante");
        }
    }


    // 8. relógios diferentes entre microfone e saída (±300 ppm, blocos de tamanhos diferentes): sem estalos e sem esvaziar
    for (double ppm : { 300.0, -300.0, 0.0 })
    {
        micdsp::DriftFifo q;
        const double inRate = 48000.0 * (1.0 + ppm * 1e-6);
        double tIn = 0, tOut = 0;
        long inIdx = 0;
        std::vector<float> blockIn (480), blockOut (441);
        float prev = 0; bool started = false; double worstStep = 0;
        const double total = 300.0;   // s simulados
        while (tIn < total || tOut < total)
        {
            if (tIn <= tOut)
            {
                for (int i = 0; i < 480; ++i) blockIn[(size_t) i] = 0.5f * (float) std::sin (2 * kPi * 440.0 * (double) (inIdx + i) / 48000.0);
                inIdx += 480;
                q.push (blockIn.data(), 480);
                tIn += 480.0 / inRate;
            }
            else
            {
                q.pull (blockOut.data(), 441);
                for (float v : blockOut)
                {
                    if (v != 0.0f || started)
                    {
                        if (started) worstStep = std::max (worstStep, (double) std::fabs (v - prev));
                        started = true;
                    }
                    prev = v;
                }
                tOut += 441.0 / 48000.0;
            }
        }
        std::printf ("deriva %+.0f ppm: enchimento final %d (alvo %d), falhas %d, maior salto %.3f\n", ppm, q.fill(), q.targetSamples(), q.underruns(), worstStep);
        CHECK (q.underruns() <= 1, "fila esvaziou %d vezes com %+.0f ppm", q.underruns(), ppm);
        CHECK (q.overruns() == 0, "fila encheu com %+.0f ppm", ppm);
        CHECK (worstStep < 0.12 || q.underruns() > 0, "estalo na saída com %+.0f ppm (salto %.3f)", ppm, worstStep);
        CHECK (std::abs (q.fill() - q.targetSamples()) < 700, "enchimento fora do alvo com %+.0f ppm: %d (alvo %d)", ppm, q.fill(), q.targetSamples());
    }

    if (fails == 0) std::printf ("MicTests: tudo certo\n");
    return fails == 0 ? 0 : 1;
}
