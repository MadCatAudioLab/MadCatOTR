#include "ApoBridge.h"
#include "I18n.h"
#include "PresetStore.h"

#if JUCE_WINDOWS
bool madcatRunElevatedGrant (const wchar_t* dirPath, unsigned long& exitCode);   // ApoElevate_win.cpp
bool madcatRunElevatedSelf (const wchar_t* exe, const wchar_t* params);           // ApoElevate_win.cpp
bool madcatRunDeviceSelector (const wchar_t* exe, const wchar_t* dir, const wchar_t* qtPlugins);   // ApoElevate_win.cpp
int madcatApoDeviceCount();                                                       // ApoElevate_win.cpp
#endif

namespace
{
    enum class Enc { utf8, utf8Bom, utf16le };

    Enc detectEncoding (const juce::File& f)
    {
        juce::MemoryBlock mb;
        if (! f.loadFileAsData (mb) || mb.getSize() < 2) return Enc::utf8;
        auto* b = static_cast<const unsigned char*> (mb.getData());
        if (mb.getSize() >= 3 && b[0] == 0xEF && b[1] == 0xBB && b[2] == 0xBF) return Enc::utf8Bom;
        if (b[0] == 0xFF && b[1] == 0xFE) return Enc::utf16le;
        return Enc::utf8;
    }

    juce::MemoryBlock encode (const juce::String& text, Enc enc)
    {
        juce::MemoryOutputStream out;
        if (enc == Enc::utf16le)
            out.writeText (text, true, true, nullptr);   // UTF-16 com BOM
        else
            out.writeText (text, false, enc == Enc::utf8Bom, nullptr);
        return out.getMemoryBlock();
    }

    juce::String eol()
    {
       #if JUCE_WINDOWS
        return "\r\n";
       #else
        return "\n";
       #endif
    }
}

ApoBridge::ApoBridge() { refresh(); }

juce::File ApoBridge::findConfigDir()
{
    if (auto env = juce::SystemStats::getEnvironmentVariable ("MADCATOTR_APO_DIR", {}); env.isNotEmpty())
        return juce::File (env);

   #if JUCE_WINDOWS
    const juce::String key = "HKEY_LOCAL_MACHINE\\SOFTWARE\\EqualizerAPO\\ConfigPath";
    auto path = juce::WindowsRegistry::getValue (key, {}, juce::WindowsRegistry::WoW64_64bit);
    if (path.isEmpty())
        path = juce::WindowsRegistry::getValue (key, {}, juce::WindowsRegistry::WoW64_32bit);
    if (path.isNotEmpty())
        return juce::File (path);

    return juce::File::getSpecialLocation (juce::File::globalApplicationsDirectory)
               .getChildFile ("EqualizerAPO").getChildFile ("config");
   #else
    // Fora do Windows (desenvolvimento): uma pasta que simula a do APO.
    auto d = juce::File::getSpecialLocation (juce::File::userHomeDirectory).getChildFile ("MadCatOTR-APO-sim");
    if (! d.getChildFile ("config.txt").existsAsFile())
    {
        d.createDirectory();
        d.getChildFile ("config.txt").replaceWithText (u8 ("# simulação do config.txt do Equalizer APO\nPreamp: 0 dB\n"));
    }
    return d;
   #endif
}

bool ApoBridge::isOurInclude (const juce::String& t)
{
    if (! t.startsWithIgnoreCase ("Include")) return false;
    auto rest = t.fromFirstOccurrenceOf (":", false, false).trim().unquoted();
    return rest.equalsIgnoreCase (ourFileName);
}

ApoBridge::Status ApoBridge::refresh (bool probe)
{
    Status s;
    s.configDir = findConfigDir();
    const auto cfg = s.configDir.getChildFile ("config.txt");
    s.installed = s.configDir.isDirectory() && cfg.existsAsFile();

    if (! s.installed)
    {
        s.error = u8 ("Equalizer APO não encontrado em ") + s.configDir.getFullPathName();
        st = s;
        return st;
    }

   #if JUCE_WINDOWS
    s.devices = madcatApoDeviceCount();
   #else
    s.devices = juce::SystemStats::getEnvironmentVariable ("MADCATOTR_SIM_DEVICES", "-1").getIntValue();
   #endif

    // teste real de escrita (a permissão da pasta é o que importa)
    if (probe || st.configDir != s.configDir)
    {
        auto f = s.configDir.getNonexistentChildFile ("madcatotr-probe", ".tmp", false);
        s.writable = f.create().wasOk();
        if (s.writable) f.deleteFile();
    }
    else s.writable = st.writable;
    // se a pasta aceita escrita mas o nosso arquivo já existe sem permissão, também conta
    if (s.writable && ourFile().existsAsFile() && ! ourFile().hasWriteAccess()) s.writable = false;

    juce::StringArray lines;
    lines.addLines (cfg.loadFileAsString());
    for (auto& l : lines)
    {
        auto t = l.trim();
        if (t.isEmpty() || t.startsWithChar ('#')) continue;
        if (isOurInclude (t)) { s.includePresent = true; continue; }
        s.otherActiveLines.add (t);
    }

    st = s;
    return st;
}

bool ApoBridge::writeAtomically (const juce::File& f, const juce::String& text, juce::String& error)
{
    const Enc enc = f.existsAsFile() ? detectEncoding (f) : Enc::utf8;
    const auto data = encode (text, enc);

    juce::TemporaryFile tmp (f, juce::TemporaryFile::useHiddenFile);
    if (! tmp.getFile().replaceWithData (data.getData(), data.getSize()))
    {
        error = u8 ("Não foi possível gravar em ") + f.getParentDirectory().getFullPathName();
        return false;
    }
    if (! tmp.overwriteTargetFileWithTemporary())
    {
        error = u8 ("Não foi possível substituir ") + f.getFullPathName();
        return false;
    }
    return true;
}

bool ApoBridge::writeEq (const juce::String& apoText, juce::String& error)
{
    if (! st.installed) { error = st.error; return false; }

    juce::String text;
    text << u8 ("# MadCatOTR: arquivo gerado pelo app. Não edite à mão: ele é regravado a cada mudança.") << eol()
         << juce::StringArray::fromLines (apoText).joinIntoString (eol());
    return writeAtomically (ourFile(), text, error);
}

bool ApoBridge::makeBackupOnce (juce::String& error)
{
    if (backupFile().existsAsFile()) return true;
    if (! configFile().copyFileTo (backupFile()))
    {
        error = u8 ("Não foi possível fazer o backup do config.txt.");
        return false;
    }
    return true;
}

bool ApoBridge::hasBackup() const { return backupFile().existsAsFile(); }

bool ApoBridge::ensureInclude (juce::String& error)
{
    refresh();
    if (! st.installed) { error = st.error; return false; }
    if (st.includePresent) return true;
    if (! makeBackupOnce (error)) return false;

    // No topo, antes de qualquer "Device:", para valer em todos os dispositivos do APO.
    juce::StringArray lines;
    lines.addLines (configFile().loadFileAsString());
    lines.insert (0, includeLine);
    lines.insert (0, "# MadCatOTR (linha abaixo acrescentada pelo app)");

    if (! writeAtomically (configFile(), lines.joinIntoString (eol()) + eol(), error)) return false;
    refresh();
    return st.includePresent;
}

bool ApoBridge::disableOthers (juce::String& error)
{
    refresh();
    if (! st.installed) { error = st.error; return false; }
    if (! makeBackupOnce (error)) return false;

    juce::StringArray lines;
    lines.addLines (configFile().loadFileAsString());
    bool hasInclude = false;
    for (auto& l : lines)
    {
        auto t = l.trim();
        if (t.isEmpty() || t.startsWithChar ('#')) continue;
        if (isOurInclude (t)) { hasInclude = true; continue; }
        l = "# [desativado pelo MadCatOTR] " + l;
    }
    if (! hasInclude) lines.insert (0, includeLine);

    if (! writeAtomically (configFile(), lines.joinIntoString (eol()) + eol(), error)) return false;
    refresh();
    return true;
}

bool ApoBridge::restoreBackup (juce::String& error)
{
    if (! hasBackup()) { error = u8 ("Não há backup do config.txt feito pelo app."); return false; }
    const auto text = backupFile().loadFileAsString();
    if (! writeAtomically (configFile(), text, error)) return false;
    backupFile().deleteFile();
    refresh();
    return true;
}

bool ApoBridge::grantWriteAccess (juce::String& error)
{
   #if JUCE_WINDOWS
    unsigned long code = 1;
    if (! madcatRunElevatedGrant (st.configDir.getFullPathName().toWideCharPointer(), code))
    {
        error = u8 ("A permissão não foi concedida (o pedido de administrador foi cancelado?).");
        return false;
    }
    if (code != 0)
    {
        error = u8 ("O icacls terminou com erro ") + juce::String ((int) code) + ".";
        return false;
    }
    refresh();
    if (! st.writable) { error = u8 ("A pasta continua sem permissão de escrita."); return false; }
    return true;
   #else
    error = u8 ("Só no Windows.");
    return false;
   #endif
}

bool ApoBridge::removeEverything (juce::String& error)
{
    refresh();
    if (! st.installed) return true;   // nada a desfazer

    const juce::String disabledTag ("# [desativado pelo MadCatOTR] ");
    juce::StringArray lines, out;
    lines.addLines (configFile().loadFileAsString());
    bool changed = false;
    for (auto& l : lines)
    {
        const auto t = l.trim();
        if (isOurInclude (t) || t.startsWith ("# MadCatOTR (linha abaixo")) { changed = true; continue; }
        if (l.startsWith (disabledTag)) { out.add (l.substring (disabledTag.length())); changed = true; continue; }
        out.add (l);
    }
    while (out.size() > 0 && out[out.size() - 1].trim().isEmpty()) out.remove (out.size() - 1);
    if (changed && ! writeAtomically (configFile(), out.joinIntoString (eol()) + eol(), error)) return false;

    ourFile().deleteFile();
    st.configDir.getChildFile ("MadCatOTR-IR").deleteRecursively();
    st.configDir.getChildFile ("MadCatOTR-Room").deleteRecursively();
    backupFile().deleteFile();
    refresh();
    return true;
}

bool ApoBridge::onlyStockExample() const
{
    if (st.otherActiveLines.isEmpty()) return false;
    for (auto& l : st.otherActiveLines)
    {
        const auto cmd = l.upToFirstOccurrenceOf (":", false, false).trim().toLowerCase();
        const auto val = l.fromFirstOccurrenceOf (":", false, false).trim().toLowerCase();
        if (cmd == "preamp" && val.removeCharacters (" ") == "-6db") continue;
        if (cmd == "include" && val.unquoted() == "example.txt") continue;
        if (cmd == "graphiceq")
        {
            bool flat = true;
            for (auto& node : juce::StringArray::fromTokens (val, ";", {}))
                if (node.trim().isNotEmpty() && node.trim().fromFirstOccurrenceOf (" ", false, false).getDoubleValue() != 0.0) flat = false;
            if (flat) continue;
        }
        return false;   // linha de alguém: não mexe
    }
    return true;
}

juce::File ApoBridge::deviceSelectorExe() const
{
    // APO 1.4+: DeviceSelector.exe. Versões antigas: Configurator.exe.
    const auto dir = st.configDir.getParentDirectory();
    for (auto name : { "DeviceSelector.exe", "Configurator.exe" })
        if (dir.getChildFile (name).existsAsFile()) return dir.getChildFile (name);
    return {};
}

bool ApoBridge::openDeviceSelector()
{
    const auto exe = deviceSelectorExe();
    if (! exe.existsAsFile()) return false;
   #if JUCE_WINDOWS
    // Em alguns PCs o Device Selector não acha os módulos do Qt ("no Qt platform plugin could be initialized").
    // Ele pede administrador, e um processo elevado não herda as variáveis de ambiente: por isso o próprio
    // MadCatOTR sobe elevado e o abre já com a pasta certa.
    const auto self = juce::File::getSpecialLocation (juce::File::currentExecutableFile);
    return madcatRunElevatedSelf (self.getFullPathName().toWideCharPointer(), L"--device-selector");
   #else
    return exe.startAsProcess();
   #endif
}

bool ApoBridge::launchDeviceSelectorNow()
{
    refresh();
    const auto exe = deviceSelectorExe();
    if (! exe.existsAsFile()) return false;
   #if JUCE_WINDOWS
    const auto dir = exe.getParentDirectory();
    juce::File plugins;   // pasta que contém platforms\qwindows.dll
    for (auto& f : dir.findChildFiles (juce::File::findFiles, true, "qwindows.dll"))
        if (f.getParentDirectory().getFileName().equalsIgnoreCase ("platforms")) { plugins = f.getParentDirectory().getParentDirectory(); break; }
    const auto path = plugins == juce::File() ? juce::String() : plugins.getFullPathName();
    return madcatRunDeviceSelector (exe.getFullPathName().toWideCharPointer(), dir.getFullPathName().toWideCharPointer(), path.toWideCharPointer());
   #else
    return exe.startAsProcess();
   #endif
}

// Versão estéreo: a "mono" só escreve o canal 1, e o APO deixa passar o som original nos outros (microfone de 2 canais).
juce::File ApoBridge::rnnoiseDll()
{
    if (auto env = juce::SystemStats::getEnvironmentVariable ("MADCATOTR_RNNOISE_DLL", {}); env.isNotEmpty())
        return juce::File (env);
    return juce::File::getSpecialLocation (juce::File::currentExecutableFile).getSiblingFile ("rnnoise_stereo.dll");
}

// Estado do plugin no formato do JUCE (copyXmlToBinary): "VC2!", tamanho do texto, XML do
// AudioProcessorValueTreeState e um zero. Os valores vão nas unidades do plugin (não normalizados).
// Usamos o estado e não os nomes dos parâmetros porque o VST2 corta os nomes em 32 letras.
juce::String ApoBridge::rnnoiseChunk (const MicSettings& mic)
{
    const double vad = juce::jlimit (0.0, 1.0, mic.vadPct / 100.0);
    const int grace = juce::jlimit (0, 500, juce::roundToInt (mic.graceMs / 10.0));      // unidades de 10 ms
    const int retro = juce::jlimit (0, 10, juce::roundToInt (mic.retroMs / 10.0));
    const double mix = juce::jlimit (0.0, 1.0, mic.mixPct / 100.0);
    juce::String xml;
    xml << "<RNNoise>"
        << "<PARAM id=\"vad_threshold\" value=\"" << juce::String (vad, 3) << "\"/>"
        << "<PARAM id=\"vad_grace_period\" value=\"" << grace << "\"/>"
        << "<PARAM id=\"vad_retroactive_grace_period\" value=\"" << retro << "\"/>"
        << "<PARAM id=\"mix\" value=\"" << juce::String (mix, 3) << "\"/>"
        << "</RNNoise>";
    juce::MemoryOutputStream out;
    const auto utf8 = xml.toRawUTF8();
    const auto len = std::strlen (utf8);
    out.writeInt ((int) 0x21324356);
    out.writeInt ((int) len);
    out.write (utf8, len);
    out.writeByte (0);
    return juce::Base64::toBase64 (out.getData(), out.getDataSize());
}

juce::String ApoBridge::composeText (const juce::String& eqText, const MicSettings& mic, const juce::File& dll)
{
    auto num = [] (double v, int dec) { return juce::String (v, dec); };
    juce::String t;
    t << "Stage: post-mix\n" << eqText.trimEnd() << "\n\n";

    t << "# Microfone (aba Microfone do MadCatOTR)\n"
      << "Channel: all\n"
      << "Stage: capture\n";
    bool any = false;
    if (mic.on && std::abs (mic.gainDb) >= 0.05)
    {
        t << "Preamp: " << num (mic.gainDb, 1) << " dB\n";
        any = true;
    }
    if (mic.on && mic.nsOn && dll.existsAsFile())
    {
        t << "VSTPlugin: Library \"" << dll.getFullPathName() << "\" ChunkData \"" << rnnoiseChunk (mic) << "\"\n";
        any = true;
    }
    if (! any) t << (mic.on ? "# (nada no microfone)\n" : "# (microfone desligado no MadCatOTR)\n");
    t << "Stage: post-mix capture\n";
    return t;
}

#if ! JUCE_WINDOWS
std::vector<MadcatMic> madcatListMics()
{
    // fora do Windows (desenvolvimento): um microfone de mentira
    MadcatMic m;
    m.guid = L"{sim}";
    m.name = L"Microfone (simulado)";
    m.rate = (unsigned) juce::SystemStats::getEnvironmentVariable ("MADCATOTR_SIM_MIC_RATE", "48000").getIntValue();
    m.apo = juce::SystemStats::getEnvironmentVariable ("MADCATOTR_SIM_MIC_APO", "1") == "1";
    return { m };
}
#endif

std::vector<MadcatMic> ApoBridge::listMics() { return madcatListMics(); }
