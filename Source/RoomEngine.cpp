#include "RoomEngine.h"
#include "RoomSim.h"

#include <cmath>
#include <complex>

namespace
{
    // Curva Wavelet (GraphicEQ) como FIR de fase linear: amostragem em frequência + janela de Hann.
    std::vector<float> graphicFir (const std::vector<std::pair<double, double>>& nodes, double rate, int order = 12)
    {
        const int n = 1 << order;
        juce::dsp::FFT fft (order);
        std::vector<std::complex<float>> spec ((size_t) n), out ((size_t) n);
        for (int k = 0; k <= n / 2; ++k)
        {
            const double f = juce::jmax (1.0, k * rate / n);
            const float mag = (float) std::pow (10.0, eq::graphicAt (nodes, f) / 20.0);
            spec[(size_t) k] = mag;
            if (k > 0 && k < n / 2) spec[(size_t) (n - k)] = mag;
        }
        fft.perform (spec.data(), out.data(), true);
        std::vector<float> h ((size_t) n);
        for (int i = 0; i < n; ++i)
        {
            const int src = (i + n / 2) % n;   // centra o pulso (fase linear)
            const double w = 0.5 - 0.5 * std::cos (2.0 * juce::MathConstants<double>::pi * i / (n - 1));
            h[(size_t) i] = (float) (out[(size_t) src].real() * w);
        }
        return h;
    }

    // Convolução linear simples via FFT (offline, para juntar a curva Wavelet às respostas da sala).
    juce::AudioBuffer<float> convolveChannels (const juce::AudioBuffer<float>& a, const std::vector<float>& h)
    {
        const int len = a.getNumSamples() + (int) h.size() - 1;
        int order = 1;
        while ((1 << order) < len) ++order;
        const int n = 1 << order;
        juce::dsp::FFT fft (order);
        std::vector<std::complex<float>> H ((size_t) n), tmp ((size_t) n);
        {
            std::vector<std::complex<float>> in ((size_t) n);
            for (size_t i = 0; i < h.size(); ++i) in[i] = h[i];
            fft.perform (in.data(), H.data(), false);
        }
        juce::AudioBuffer<float> out (a.getNumChannels(), len);
        for (int c = 0; c < a.getNumChannels(); ++c)
        {
            std::vector<std::complex<float>> in ((size_t) n), X ((size_t) n);
            for (int i = 0; i < a.getNumSamples(); ++i) in[(size_t) i] = a.getSample (c, i);
            fft.perform (in.data(), X.data(), false);
            for (int i = 0; i < n; ++i) X[(size_t) i] *= H[(size_t) i];
            fft.perform (X.data(), tmp.data(), true);
            for (int i = 0; i < len; ++i) out.setSample (c, i, tmp[(size_t) i].real());
        }
        return out;
    }
}

RoomEngine& RoomEngine::get()
{
    static RoomEngine e;
    return e;
}

RoomEngine::RoomEngine() = default;

void RoomEngine::prepareConvolvers (const juce::AudioBuffer<float>& ir)
{
    if (! convPrepared)
    {
        const juce::dsp::ProcessSpec spec { kRate, 4096, 2 };
        convL.prepare (spec);
        convR.prepare (spec);
        convPrepared = true;
    }
    juce::AudioBuffer<float> l (2, ir.getNumSamples()), r (2, ir.getNumSamples());
    l.copyFrom (0, 0, ir, 0, 0, ir.getNumSamples());
    l.copyFrom (1, 0, ir, 1, 0, ir.getNumSamples());
    r.copyFrom (0, 0, ir, 2, 0, ir.getNumSamples());
    r.copyFrom (1, 0, ir, 3, 0, ir.getNumSamples());
    using C = juce::dsp::Convolution;
    convL.loadImpulseResponse (std::move (l), kRate, C::Stereo::yes, C::Trim::no, C::Normalise::no);
    convR.loadImpulseResponse (std::move (r), kRate, C::Stereo::yes, C::Trim::no, C::Normalise::no);
}

double RoomEngine::configure (const Settings& s, juce::String& error)
{
    const juce::ScopedLock sl (configLock);
    auto st = std::make_unique<State>();

    // folga da sala (vale em A e em B, como no Windows) e a resposta da sala em cache por sala + quantidade
    double headroom = 0;
    if (s.roomId.isNotEmpty())
    {
        const auto key = s.roomId + "|" + juce::String (juce::roundToInt (s.amount * 100));
        if (key != lastIrKey)
        {
            lastRoomIr = room::buildIr (s.roomId, s.amount, kRate, lastHeadroom, error);
            lastIrKey = lastRoomIr.getNumSamples() > 0 ? key : juce::String();
        }
        headroom = lastIrKey.isNotEmpty() ? lastHeadroom : 0.0;
    }

    if (s.eqOn)
    {
        for (auto& b : s.preset.bands)
            if (b.enabled) st->bands.push_back ({ eq::coefsFor (b, kRate) });
        st->gain = (float) juce::Decibels::decibelsToGain (s.preset.preamp + s.extraDb - headroom);
    }
    else
        st->gain = (float) juce::Decibels::decibelsToGain (-headroom);

    // convolução: sala (B) e/ou curva Wavelet
    const bool room = s.roomOn && lastIrKey.isNotEmpty() && s.roomId.isNotEmpty();
    const bool graphic = s.eqOn && ! s.preset.graphic.empty();
    if (room || graphic)
    {
        juce::AudioBuffer<float> ir;
        if (room) ir = lastRoomIr;
        else
        {
            ir.setSize (4, 1);
            ir.clear();
            ir.setSample (0, 0, 1.0f);
            ir.setSample (3, 0, 1.0f);
        }
        if (graphic) ir = convolveChannels (ir, graphicFir (s.preset.graphic, kRate));
        const auto irKey = juce::String (ir.getNumSamples()) + "|" + juce::String (ir.getRMSLevel (0, 0, ir.getNumSamples()), 9)
                         + "|" + juce::String (ir.getRMSLevel (1, 0, ir.getNumSamples()), 9);
        static juce::String loadedKey;
        if (irKey != loadedKey) { prepareConvolvers (ir); loadedKey = irKey; }
        st->convolve = true;
    }

    // troca o estado; o antigo só é apagado em uma próxima configuração (a thread de áudio pode estar usando)
    auto* raw = st.get();
    keep.push_back (std::move (st));
    current.store (raw);
    while (keep.size() > 32) keep.erase (keep.begin());
    return headroom;
}

void RoomEngine::process (float* x, int frames)
{
    while (frames > 4096) { process (x, 4096); x += 4096 * 2; frames -= 4096; }
    auto* st = current.load();
    if (st == nullptr || frames <= 0) return;

    // EQ (biquads, forma transposta II em double) e preamp
    for (int i = 0; i < frames; ++i)
        for (int c = 0; c < 2; ++c)
        {
            double v = x[i * 2 + c];
            for (auto& b : st->bands)
            {
                const double y = b.c.b0 * v + b.z1[c];
                b.z1[c] = b.c.b1 * v - b.c.a1 * y + b.z2[c];
                b.z2[c] = b.c.b2 * v - b.c.a2 * y;
                v = y;
            }
            x[i * 2 + c] = (float) v * st->gain;
        }

    if (! st->convolve || ! convPrepared) return;

    if (tmpL.getNumSamples() < frames) { tmpL.setSize (2, frames, false, false, true); tmpR.setSize (2, frames, false, false, true); }
    for (int i = 0; i < frames; ++i)
    {
        tmpL.setSample (0, i, x[i * 2]);     tmpL.setSample (1, i, x[i * 2]);
        tmpR.setSample (0, i, x[i * 2 + 1]); tmpR.setSample (1, i, x[i * 2 + 1]);
    }
    juce::dsp::AudioBlock<float> bl (tmpL.getArrayOfWritePointers(), 2, (size_t) frames);
    juce::dsp::AudioBlock<float> br (tmpR.getArrayOfWritePointers(), 2, (size_t) frames);
    convL.process (juce::dsp::ProcessContextReplacing<float> (bl));
    convR.process (juce::dsp::ProcessContextReplacing<float> (br));
    for (int i = 0; i < frames; ++i)
    {
        x[i * 2]     = tmpL.getSample (0, i) + tmpR.getSample (0, i);   // ouvido esquerdo: LE + RE
        x[i * 2 + 1] = tmpL.getSample (1, i) + tmpR.getSample (1, i);   // ouvido direito:  LD + RD
    }
}
