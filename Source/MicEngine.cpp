#include "MicEngine.h"
#include "I18n.h"

#if JUCE_ANDROID

// Android: sem microfone limpo (o app de lá é só o EQ).
struct MicEngine::Impl {};
MicEngine::MicEngine() {}
MicEngine::~MicEngine() = default;
void MicEngine::scanDevices (juce::StringArray&, juce::StringArray&, juce::String*) {}
juce::String MicEngine::findCable (const juce::StringArray&) { return {}; }
void MicEngine::apply (const MicSettings&) {}
void MicEngine::applyLocked() {}
void MicEngine::pushParams() {}
void MicEngine::poll() {}
MicEngine::Status MicEngine::status() const { return {}; }

#else

#include "MicDsp.h"

namespace
{
constexpr double kRate = 48000.0;

bool isCableName (const juce::String& n)
{
    return n.containsIgnoreCase ("CABLE") || n.containsIgnoreCase ("VB-Audio") || n.containsIgnoreCase ("Virtual Cable")
        || n.containsIgnoreCase ("Voicemeeter");
}
}

struct MicEngine::Impl
{
    // ---- dados do áudio (threads de áudio) ----
    micdsp::Processor proc;
    micdsp::DriftFifo link;
    std::atomic<juce::int64> inFrames { 0 }, outFrames { 0 };
    std::atomic<double> inRate { 0.0 }, outRate { 0.0 };

    struct InCb final : juce::AudioIODeviceCallback
    {
        Impl& o;
        std::vector<float> mono, done;
        explicit InCb (Impl& i) : o (i) {}
        void audioDeviceAboutToStart (juce::AudioIODevice* d) override
        {
            mono.assign (16384, 0.0f);
            done.assign (16384, 0.0f);
            o.inRate.store (d->getCurrentSampleRate());
        }
        void audioDeviceStopped() override { o.inRate.store (0.0); }
        void audioDeviceIOCallbackWithContext (const float* const* in, int nIn, float* const* out, int nOut, int n,
                                               const juce::AudioIODeviceCallbackContext&) override
        {
            for (int c = 0; c < nOut; ++c) if (out[c] != nullptr) juce::FloatVectorOperations::clear (out[c], n);
            for (int off = 0; off < n; off += (int) mono.size())
            {
                const int len = juce::jmin (n - off, (int) mono.size());
                int used = 0;
                juce::FloatVectorOperations::clear (mono.data(), len);
                for (int c = 0; c < nIn; ++c)
                    if (in[c] != nullptr) { juce::FloatVectorOperations::add (mono.data(), in[c] + off, len); ++used; }
                if (used > 1) juce::FloatVectorOperations::multiply (mono.data(), 1.0f / (float) used, len);
                o.proc.process (mono.data(), done.data(), len);
                o.link.push (done.data(), len);
            }
            o.inFrames.fetch_add (n);
        }
    } inCb { *this };

    struct OutCb final : juce::AudioIODeviceCallback
    {
        Impl& o;
        std::vector<float> tmp;
        explicit OutCb (Impl& i) : o (i) {}
        void audioDeviceAboutToStart (juce::AudioIODevice* d) override
        {
            tmp.assign (16384, 0.0f);
            o.outRate.store (d->getCurrentSampleRate());
        }
        void audioDeviceStopped() override { o.outRate.store (0.0); }
        void audioDeviceIOCallbackWithContext (const float* const*, int, float* const* out, int nOut, int n,
                                               const juce::AudioIODeviceCallbackContext&) override
        {
            for (int off = 0; off < n; off += (int) tmp.size())
            {
                const int len = juce::jmin (n - off, (int) tmp.size());
                o.link.pull (tmp.data(), len);
                for (int c = 0; c < nOut; ++c)
                    if (out[c] != nullptr) juce::FloatVectorOperations::copy (out[c] + off, tmp.data(), len);
            }
            o.outFrames.fetch_add (n);
        }
    } outCb { *this };

    // ---- estado (thread da interface) ----
    juce::AudioDeviceManager inMgr, outMgr;
    MicSettings last;
    bool want = false, opened = false;
    juce::String curIn, curOut, text;
    bool warn = false;
    juce::int64 lastInFrames = 0;
    mutable juce::CriticalSection lock;

    void closeAll()
    {
        inMgr.removeAudioCallback (&inCb);
        outMgr.removeAudioCallback (&outCb);
        inMgr.closeAudioDevice();
        outMgr.closeAudioDevice();
        opened = false;
        curIn = curOut = {};
    }

    bool open (const juce::String& inName, const juce::String& outName)
    {
        closeAll();
        link.reset();
        proc.reset();
        inFrames = 0;
        outFrames = 0;
        lastInFrames = 0;

        auto setup = [] (juce::AudioDeviceManager& m, bool input, const juce::String& name) -> juce::String
        {
            m.getAvailableDeviceTypes();   // faz a varredura e escolhe o tipo (no Windows, "Windows Audio", modo compartilhado)
            juce::AudioDeviceManager::AudioDeviceSetup s;
            s.sampleRate = kRate;
            s.bufferSize = 0;
            s.inputDeviceName = input ? name : juce::String();
            s.outputDeviceName = input ? juce::String() : name;
            s.useDefaultInputChannels = false;
            s.useDefaultOutputChannels = false;
            if (input) s.inputChannels.setRange (0, 2, true);       // o JUCE tira o que o dispositivo não tem
            else       s.outputChannels.setRange (0, 2, true);
            return m.setAudioDeviceSetup (s, false);
        };

        if (auto e = setup (inMgr, true, inName); e.isNotEmpty())
        {
            text = u8 ("Não deu para abrir o microfone: ") + e;
            warn = true;
            return false;
        }
        if (auto e = setup (outMgr, false, outName); e.isNotEmpty())
        {
            inMgr.closeAudioDevice();
            text = u8 ("Não deu para abrir a saída (cabo virtual): ") + e;
            warn = true;
            return false;
        }
        inMgr.addAudioCallback (&inCb);
        outMgr.addAudioCallback (&outCb);

        const auto ri = inRate.load(), ro = outRate.load();
        if (std::abs (ri - kRate) > 1.0 || std::abs (ro - kRate) > 1.0)
        {
            closeAll();
            text = u8 ("O Windows não abriu o áudio em 48 kHz (microfone: ") + juce::String (ri / 1000.0, 1)
                   + u8 (" kHz, saída: ") + juce::String (ro / 1000.0, 1) + u8 (" kHz).");
            warn = true;
            return false;
        }
        opened = true;
        curIn = inName;
        curOut = outName;
        return true;
    }

    void describeRunning()
    {
        auto* ia = inMgr.getCurrentAudioDevice();
        auto* oa = outMgr.getCurrentAudioDevice();
        const auto in = ia != nullptr ? ia->getName() : curIn;
        const auto out = oa != nullptr ? oa->getName() : curOut;
        text = u8 ("Funcionando: ") + in + juce::String (juce::CharPointer_UTF8 ("  \xe2\x86\x92  ")) + out + "\n"
               + u8 ("Nas chamadas, escolha o outro lado do cabo (\"CABLE Output\") como microfone.");
        warn = false;
    }
};

MicEngine::MicEngine() : impl (new Impl) {}

MicEngine::~MicEngine()
{
    impl->closeAll();
}

void MicEngine::scanDevices (juce::StringArray& inputs, juce::StringArray& outputs, juce::String* defaultInput)
{
    inputs.clear();
    outputs.clear();
    if (defaultInput != nullptr) *defaultInput = {};
    auto& m = impl->inMgr;
    m.getAvailableDeviceTypes();
    auto* type = m.getCurrentDeviceTypeObject();
    if (type == nullptr) return;
    type->scanForDevices();
    const auto all = type->getDeviceNames (true);
    for (auto& n : all)
        if (! n.containsIgnoreCase ("CABLE Output")) inputs.add (n);   // o outro lado do cabo não é microfone de verdade
    outputs = type->getDeviceNames (false);
    if (defaultInput != nullptr && all.size() > 0)
    {
        const auto def = all[juce::jlimit (0, all.size() - 1, type->getDefaultDeviceIndex (true))];
        *defaultInput = inputs.contains (def) ? def : juce::String();   // se o padrão é o cabo, não escolhe outro por conta própria
    }
}

juce::String MicEngine::findCable (const juce::StringArray& outputs)
{
    for (auto& n : outputs) if (n.containsIgnoreCase ("CABLE Input")) return n;
    for (auto& n : outputs) if (isCableName (n)) return n;
    return {};
}

void MicEngine::apply (const MicSettings& m)
{
    const juce::ScopedLock sl (impl->lock);
    // só os ajustes do som mudaram (arrastar um controle) e o fluxo já roda: não precisa varrer os dispositivos de novo
    const bool sameDevices = impl->opened && impl->want && m.on && m.inName == impl->last.inName && m.outName == impl->last.outName;
    impl->last = m;
    pushParams();
    if (sameDevices) return;
    applyLocked();
}

void MicEngine::pushParams()
{
    const auto& m = impl->last;
    micdsp::Params p;
    p.ns = m.nsOn;
    p.gainDb = m.gainDb;
    p.vadPct = m.vadPct;
    p.graceMs = m.graceMs;
    p.retroMs = m.retroMs;
    p.mixPct = m.mixPct;
    impl->proc.setParams (p);
}

void MicEngine::applyLocked()
{
    const auto& m = impl->last;
    pushParams();
    impl->want = m.on;
    if (! m.on)
    {
        impl->closeAll();
        impl->text = u8 ("Desligado.");
        impl->warn = false;
        return;
    }

    juce::StringArray ins, outs;
    juce::String defIn;
    scanDevices (ins, outs, &defIn);
    const auto inName = m.inName.isNotEmpty() ? m.inName : defIn;
    const auto outName = m.outName.isNotEmpty() ? m.outName : findCable (outs);

    auto fail = [this] (const juce::String& msg)
    {
        impl->closeAll();
        impl->text = msg;
        impl->warn = true;
    };
    if (outName.isEmpty())
        return fail (u8 ("Não achei um cabo de áudio virtual. Instale o VB-Cable (vb-audio.com/Cable, grátis), reinicie o Windows e volte aqui."));
    if (inName.isEmpty())
        return fail (ins.isEmpty() ? u8 ("Nenhum microfone encontrado.")
                                   : u8 ("O microfone padrão do Windows é o próprio cabo virtual. Escolha o seu microfone na lista."));
    if (! ins.contains (inName))
        return fail (u8 ("Microfone não encontrado: ") + inName);
    if (! outs.contains (outName))
        return fail (u8 ("Saída não encontrada: ") + outName);

    if (impl->opened && impl->curIn == inName && impl->curOut == outName) { impl->describeRunning(); return; }
    if (impl->open (inName, outName)) impl->describeRunning();
}

void MicEngine::poll()
{
    const juce::ScopedLock sl (impl->lock);
    if (! impl->want) return;
    if (impl->opened)
    {
        // o microfone parou de entregar áudio (desconectado, por exemplo)?
        const auto f = impl->inFrames.load();
        const bool stalled = (f == impl->lastInFrames);
        impl->lastInFrames = f;
        if (! stalled) return;
        impl->closeAll();
        impl->text = u8 ("O microfone parou de enviar áudio. Tentando de novo...");
        impl->warn = true;
    }
    applyLocked();
}

MicEngine::Status MicEngine::status() const
{
    const juce::ScopedLock sl (impl->lock);
    Status s;
    s.running = impl->opened;
    s.warn = impl->warn;
    s.text = impl->text;
    return s;
}

#endif
