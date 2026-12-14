#include "RoomSim.h"
#include "I18n.h"
#include "IrStore.h"

#include <cmath>
#include <complex>
#include <map>

namespace room
{
namespace
{
    constexpr double kRoomRate = 48000.0;
    constexpr int kDirectSamples = 48 + 96;   // início do som direto (1 ms) + 2 ms
    constexpr int kFadeSamples = 48;          // 1 ms de transição entre direto e sala
    const char* kChNames[4] = { "LE", "LD", "RE", "RD" };

    struct Meta { int direct = 48; int length = 0; };

    std::map<juce::String, Meta>& metas()
    {
        static std::map<juce::String, Meta> m = []
        {
            std::map<juce::String, Meta> out;
            int size = 0;
            const char* data = BinaryData::getNamedResource ("rooms_json", size);
            if (data == nullptr) return out;
            auto v = juce::JSON::parse (juce::String::fromUTF8 (data, size));
            if (auto* arr = v.getArray())
                for (auto& r : *arr)
                    out[r["id"].toString()] = { (int) r["direct"], (int) r["length"] };
            return out;
        }();
        return m;
    }

    // Resposta em frequência (DFT direta) em pontos log de 1/48 oitava entre 20 Hz e 20 kHz.
    std::vector<double> logFreqs()
    {
        std::vector<double> f;
        for (double x = 20.0; x <= 20000.0; x *= std::pow (2.0, 1.0 / 48.0)) f.push_back (x);
        return f;
    }

    // Potência suavizada em 1/12 de oitava (média dos bins da FFT em ±1/24 de oitava de cada ponto da grade):
    // segue os modos da sala sem exagerar com picos estreitos que a música quase nunca excita em nível máximo.
    std::vector<double> powerAt (const float* x, int n, double rate, const std::vector<double>& freqs)
    {
        int order = 1;
        while ((1 << order) < juce::jmax (n, 1 << 16)) ++order;
        const int N = 1 << order;
        juce::dsp::FFT fft (order);
        std::vector<float> buf ((size_t) N * 2, 0.0f);
        std::copy (x, x + n, buf.begin());
        fft.performFrequencyOnlyForwardTransform (buf.data(), true);
        const double binHz = rate / N;
        const double half = std::pow (2.0, 1.0 / 24.0);
        std::vector<double> p (freqs.size());
        for (size_t k = 0; k < freqs.size(); ++k)
        {
            int lo = (int) std::floor (freqs[k] / half / binHz), hi = (int) std::ceil (freqs[k] * half / binHz);
            lo = juce::jlimit (1, N / 2, lo); hi = juce::jlimit (lo, N / 2, hi);
            double sum = 0;
            for (int i = lo; i <= hi; ++i) sum += (double) buf[(size_t) i] * buf[(size_t) i];
            p[k] = sum / (hi - lo + 1);
        }
        return p;
    }

    struct Analysis { double gain = 1.0, peakDb = 0.0; };

    Analysis analyse (const juce::AudioBuffer<float>& b, double rate)
    {
        const auto freqs = logFreqs();
        std::vector<std::vector<double>> p;
        for (int c = 0; c < 4; ++c)
            p.push_back ((powerAt (b.getReadPointer (c), b.getNumSamples(), rate, freqs)));

        // nível: energia média por ouvido (sinal descorrelacionado nas duas caixas) entre 200 Hz e 8 kHz
        double sum = 0; int cnt = 0;
        for (size_t k = 0; k < freqs.size(); ++k)
            if (freqs[k] >= 200.0 && freqs[k] <= 8000.0)
            {
                sum += (p[0][k] + p[1][k] + p[2][k] + p[3][k]) / 2.0;
                ++cnt;
            }
        Analysis a;
        a.gain = cnt > 0 && sum > 0 ? 1.0 / std::sqrt (sum / cnt) : 1.0;

        // Pico realista por ouvido: cada caixa sozinha (som todo em um lado) ou as duas com o mesmo sinal
        // (som no centro, que soma em fase). Sinais descorrelacionados somam em potência e ficam abaixo disso.
        std::vector<float> sumL ((size_t) b.getNumSamples()), sumR ((size_t) b.getNumSamples());
        for (int i = 0; i < b.getNumSamples(); ++i)
        {
            sumL[(size_t) i] = b.getSample (0, i) + b.getSample (2, i);
            sumR[(size_t) i] = b.getSample (1, i) + b.getSample (3, i);
        }
        const auto pl = (powerAt (sumL.data(), b.getNumSamples(), rate, freqs));
        const auto pr = (powerAt (sumR.data(), b.getNumSamples(), rate, freqs));
        double peak = 0;
        for (size_t k = 0; k < freqs.size(); ++k)
            peak = juce::jmax (peak, std::sqrt (juce::jmax (p[0][k], p[1][k], p[2][k], p[3][k])), std::sqrt (juce::jmax (pl[k], pr[k])));
        a.peakDb = juce::Decibels::gainToDecibels (peak * a.gain, -200.0);
        return a;
    }

    juce::String amountTag (double amount) { return juce::String (juce::roundToInt (juce::jlimit (0.0, 1.0, amount) * 100.0)); }
}

const std::vector<Info>& list()
{
    static const std::vector<Info> l {
        { "A", "small",  0.32, "Pequena: escritório" },
        { "B", "medium", 0.47, "Média: sala de aula" },
        { "D", "large",  0.89, "Grande: sala de seminários" },
    };
    return l;
}

const Info* find (const juce::String& id)
{
    for (auto& i : list()) if (i.id == id) return &i;
    return nullptr;
}

juce::AudioBuffer<float> load (const juce::String& id)
{
    int size = 0;
    const char* data = BinaryData::getNamedResource (("room_" + id + "_wav").toRawUTF8(), size);
    if (data == nullptr) return {};
    juce::WavAudioFormat wav;
    auto reader = wav.createReaderFor (new juce::MemoryInputStream (data, (size_t) size, false), true);
    if (reader == nullptr || reader->numChannels != 4) return {};
    juce::AudioBuffer<float> b (4, (int) reader->lengthInSamples);
    reader->read (&b, 0, b.getNumSamples(), 0, true, true);
    return b;
}

void applyAmount (juce::AudioBuffer<float>& b, double amount, int directEnd)
{
    amount = juce::jlimit (0.0, 1.0, amount);
    for (int i = directEnd; i < b.getNumSamples(); ++i)
    {
        double g = amount;
        if (i < directEnd + kFadeSamples)
        {
            const double t = (i - directEnd + 0.5) / kFadeSamples;
            const double w = 0.5 - 0.5 * std::cos (juce::MathConstants<double>::pi * t);   // 0 -> 1
            g = 1.0 + (amount - 1.0) * w;
        }
        for (int c = 0; c < b.getNumChannels(); ++c)
            b.setSample (c, i, (float) (b.getSample (c, i) * g));
    }
}

double levelGain (const juce::AudioBuffer<float>& b, double rate) { return analyse (b, rate).gain; }
double peakDb (const juce::AudioBuffer<float>& b, double rate) { return analyse (b, rate).peakDb; }

Prepared prepare (const juce::String& id, double amount, double rate, const juce::File& apoDir, juce::String& error)
{
    Prepared out;
    const auto* info = find (id);
    if (info == nullptr) { error = u8 ("Sala desconhecida."); return out; }

    const auto aTag = amountTag (amount);
    const auto rTag = juce::String (juce::roundToInt (rate));
    const auto base = "room_" + id + "_a" + aTag + "_" + rTag;

    static std::map<juce::String, Analysis> cache;   // por sala + quantidade (independe da taxa)
    const auto key = id + "|" + aTag;

    const auto sub = apoDir.getChildFile ("MadCatOTR-Room");
    bool filesOk = apoDir != juce::File();
    if (filesOk)
        for (auto* ch : kChNames)
            filesOk = filesOk && sub.getChildFile (base + "_" + ch + ".wav").existsAsFile();

    juce::AudioBuffer<float> buf;
    auto it = cache.find (key);
    if (it == cache.end() || (! filesOk && apoDir != juce::File()))
    {
        buf = load (id);
        if (buf.getNumSamples() == 0) { error = u8 ("Não foi possível ler os dados da sala."); return out; }
        const int direct = metas().count (id) ? metas()[id].direct : 48;
        applyAmount (buf, aTag.getDoubleValue() / 100.0, direct + 96);
        if (it == cache.end()) it = cache.emplace (key, analyse (buf, kRoomRate)).first;
    }
    const auto a = it->second;
    out.headroomDb = juce::jmax (0.0, std::ceil (a.peakDb * 10.0) / 10.0);

    if (apoDir == juce::File()) { out.lines = "#"; return out; }

    if (! filesOk)
    {
        buf.applyGain ((float) a.gain);
        auto rs = irs::resample (buf, kRoomRate, rate);
        if (! sub.createDirectory()) { error = u8 ("Não foi possível criar ") + sub.getFullPathName(); return out; }
        for (auto& f : sub.findChildFiles (juce::File::findFiles, false, "*.wav"))
            f.deleteFile();
        for (int c = 0; c < 4; ++c)
        {
            juce::AudioBuffer<float> mono (1, rs.getNumSamples());
            mono.copyFrom (0, 0, rs, c, 0, rs.getNumSamples());
            if (! irs::writeFloatWav (sub.getChildFile (base + "_" + kChNames[c] + ".wav"), mono, rate, error)) return out;
        }
    }

    // L e R viram 4 canais virtuais (caixa x ouvido), cada um com a sua convolução, e voltam a L e R.
    juce::String s;
    s << "# Sala: " << info->id << " (" << aTag << "%)\n"
      << "Channel: all\n"
      << "Copy: RMLE=L RMLD=L RMRE=R RMRD=R\n";
    for (auto* ch : kChNames)
        s << "Channel: RM" << ch << "\n" << "Convolution: MadCatOTR-Room\\" << base << "_" << ch << ".wav\n";
    s << "Copy: L=RMLE+RMRE R=RMLD+RMRD\n"
      << "Channel: all\n";
    out.lines = s;
    return out;
}

juce::AudioBuffer<float> buildIr (const juce::String& id, double amount, double rate, double& headroomDb, juce::String& error)
{
    headroomDb = 0;
    if (find (id) == nullptr) { error = u8 ("Sala desconhecida."); return {}; }
    auto buf = load (id);
    if (buf.getNumSamples() == 0) { error = u8 ("Não foi possível ler os dados da sala."); return {}; }
    const auto aTag = amountTag (amount);
    const int direct = metas().count (id) ? metas()[id].direct : 48;
    applyAmount (buf, aTag.getDoubleValue() / 100.0, direct + 96);
    const auto a = analyse (buf, kRoomRate);
    headroomDb = juce::jmax (0.0, std::ceil (a.peakDb * 10.0) / 10.0);
    buf.applyGain ((float) a.gain);
    return std::abs (rate - kRoomRate) < 1.0 ? buf : irs::resample (buf, kRoomRate, rate);
}

void removeFiles (const juce::File& apoDir)
{
    apoDir.getChildFile ("MadCatOTR-Room").deleteRecursively();
}
}
