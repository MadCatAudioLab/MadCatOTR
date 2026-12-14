#include "IrStore.h"
#include "PresetStore.h"

namespace
{
    juce::AudioFormatManager& formats()
    {
        static juce::AudioFormatManager m;
        static const bool once = (m.registerBasicFormats(), true);
        juce::ignoreUnused (once);
        return m;
    }

    bool readAll (const juce::File& f, juce::AudioBuffer<float>& buf, double& rate, juce::String& error)
    {
        std::unique_ptr<juce::AudioFormatReader> r (formats().createReaderFor (f));
        if (r == nullptr) { error = juce::String::fromUTF8 ("Não foi possível ler ") + f.getFileName() + " (use .wav)."; return false; }
        if (r->lengthInSamples <= 0 || r->lengthInSamples > (juce::int64) (juce::jmax (8000.0, r->sampleRate) * 60.0)) { error = f.getFileName() + juce::String::fromUTF8 (": duração inválida (máx. 60 s)."); return false; }
        if (r->numChannels < 1 || r->numChannels > 8) { error = f.getFileName() + juce::String::fromUTF8 (": número de canais não suportado."); return false; }
        buf.setSize ((int) r->numChannels, (int) r->lengthInSamples);
        r->read (&buf, 0, (int) r->lengthInSamples, 0, true, true);
        rate = r->sampleRate;
        return true;
    }
}

juce::var IrItem::toVar() const
{
    auto* o = new juce::DynamicObject();
    o->setProperty ("id", id);
    o->setProperty ("name", name);
    o->setProperty ("file", file);
    o->setProperty ("on", enabled);
    o->setProperty ("gain", gainDb);
    o->setProperty ("rate", sourceRate);
    o->setProperty ("ch", channels);
    o->setProperty ("ms", lengthMs);
    return juce::var (o);
}

IrItem IrItem::fromVar (const juce::var& v)
{
    IrItem i;
    i.id = v["id"].toString();
    i.name = v["name"].toString();
    i.file = v["file"].toString();
    i.enabled = (bool) v.getProperty ("on", true);
    i.gainDb = juce::jlimit (-40.0, 20.0, (double) v.getProperty ("gain", 0.0));
    i.sourceRate = (double) v.getProperty ("rate", 0.0);
    i.channels = (int) v.getProperty ("ch", 0);
    i.lengthMs = (double) v.getProperty ("ms", 0.0);
    return i;
}

namespace irs
{

juce::File storeDir()
{
    return store::stateFile().getParentDirectory().getChildFile ("ir");
}

IrItem import (const juce::File& wav, juce::String& error)
{
    IrItem it;
    juce::AudioBuffer<float> buf;
    double rate = 0;
    if (! readAll (wav, buf, rate, error)) return it;

    it.id = store::newId();
    it.name = wav.getFileNameWithoutExtension().substring (0, 60);
    storeDir().createDirectory();
    auto dst = storeDir().getChildFile (it.id + "_" + juce::File::createLegalFileName (wav.getFileName()));
    if (! wav.copyFileTo (dst)) { error = juce::String::fromUTF8 ("Não foi possível copiar ") + wav.getFileName(); return {}; }
    it.file = dst.getFullPathName();
    it.sourceRate = rate;
    it.channels = buf.getNumChannels();
    it.lengthMs = 1000.0 * buf.getNumSamples() / rate;
    return it;
}

juce::String prepareForApo (const IrItem& ir, const juce::File& apoDir, double rate, juce::String& error)
{
    const auto sub = apoDir.getChildFile ("MadCatOTR-IR");
    const auto gainTag = juce::String (juce::roundToInt (ir.gainDb * 10));
    const auto outName = ir.id + "_" + juce::String (juce::roundToInt (rate)) + "_g" + gainTag + ".wav";
    const auto out = sub.getChildFile (outName);
    const auto rel = "MadCatOTR-IR\\" + outName;
    if (out.existsAsFile()) return rel;

    juce::AudioBuffer<float> src;
    double srcRate = 0;
    if (! readAll (juce::File (ir.file), src, srcRate, error)) return {};

    juce::AudioBuffer<float> dst;
    if (std::abs (srcRate - rate) < 0.5)
        dst = src;
    else
    {
        // ResamplingAudioSource filtra antes de reduzir a taxa (sem aliasing)
        const double ratio = srcRate / rate;
        const int outLen = (int) std::ceil (src.getNumSamples() / ratio) + 64;
        juce::MemoryAudioSource mem (src, false, false);
        juce::ResamplingAudioSource rs (&mem, false, src.getNumChannels());
        rs.setResamplingRatio (ratio);
        rs.prepareToPlay (4096, rate);
        dst.setSize (src.getNumChannels(), outLen);
        dst.clear();
        for (int pos = 0; pos < outLen; pos += 4096)
        {
            const int n = juce::jmin (4096, outLen - pos);
            juce::AudioSourceChannelInfo info (&dst, pos, n);
            rs.getNextAudioBlock (info);
        }
        rs.releaseResources();
    }
    dst.applyGain (juce::Decibels::decibelsToGain ((float) ir.gainDb));

    if (! sub.createDirectory()) { error = juce::String::fromUTF8 ("Não foi possível criar ") + sub.getFullPathName(); return {}; }
    // remove versões antigas desta IR (outra taxa ou ganho)
    for (auto& f : sub.findChildFiles (juce::File::findFiles, false, ir.id + "_*.wav"))
        f.deleteFile();

    juce::WavAudioFormat wav;
    std::unique_ptr<juce::OutputStream> os = std::make_unique<juce::FileOutputStream> (out);
    if (static_cast<juce::FileOutputStream*> (os.get())->failedToOpen()) { error = juce::String::fromUTF8 ("Sem permissão para gravar em ") + sub.getFullPathName(); return {}; }
    auto writer = wav.createWriterFor (os, juce::AudioFormatWriterOptions{}
                                              .withSampleRate (rate)
                                              .withNumChannels (dst.getNumChannels())
                                              .withBitsPerSample (32)
                                              .withSampleFormat (juce::AudioFormatWriterOptions::SampleFormat::floatingPoint));
    if (writer == nullptr) { error = juce::String::fromUTF8 ("Não foi possível gravar o .wav."); return {}; }
    writer->writeFromAudioSampleBuffer (dst, 0, dst.getNumSamples());
    writer.reset();
    return rel;
}

juce::String apoLines (const std::vector<IrItem>& list, const juce::File& apoDir, double rate, juce::StringArray& errors)
{
    juce::String out;
    for (auto& ir : list)
    {
        if (! ir.enabled) continue;
        juce::String err;
        const auto rel = prepareForApo (ir, apoDir, rate, err);
        if (rel.isEmpty()) { errors.add (ir.name + ": " + err); continue; }
        out << "# IR: " << ir.name << "\n" << "Convolution: " << rel << "\n";
    }
    return out;
}

} // namespace irs
