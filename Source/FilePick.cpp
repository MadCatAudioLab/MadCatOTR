#include "FilePick.h"
#include "AndroidEq.h"
#include "I18n.h"

namespace filepick
{
juce::String& errorText()
{
    static juce::String e;
    return e;
}

std::function<void (const juce::String&)>& onError()
{
    static std::function<void (const juce::String&)> f;
    return f;
}

[[maybe_unused]] static void report (const juce::String& what, const juce::String& err)
{
    errorText() = err;
    if (onError()) onError() (what + " (" + err + ")");
}

#if JUCE_ANDROID
static juce::File cacheDir()
{
    auto d = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("picked");
    d.createDirectory();
    return d;
}

// Endereço content:// exatamente como o Android devolveu (o JUCE guarda o texto sem mexer na codificação).
static juce::String uriOf (const juce::URL& url) { return url.toString (true); }

// No Android, URL::isLocalFile() do JUCE diz "sim" para content:// de Downloads/armazenamento e
// devolve um caminho /storage/... que o app não tem permissão de ler (o arquivo vinha vazio).
// Só tratamos como arquivo local o que for file:// de verdade; o resto passa pelo ContentResolver.
static bool reallyLocal (const juce::URL& url) { return url.getScheme() == "file"; }

juce::Array<juce::File> results (const juce::FileChooser& fc)
{
    juce::Array<juce::File> out;
    errorText().clear();
    for (auto& url : fc.getURLResults())
    {
        if (reallyLocal (url)) { out.add (url.getLocalFile()); continue; }
        const auto r = androideq::copyFromUri (uriOf (url), cacheDir());
        if (r.isEmpty() || r.startsWith ("!")) { report (u8 ("Não foi possível abrir o arquivo"), r.substring (1)); continue; }
        out.add (juce::File (r));
    }
    return out;
}

juce::File saveTarget (const juce::FileChooser& fc, const juce::String& suggestedName)
{
    if (fc.getURLResults().isEmpty()) return {};
    const auto url = fc.getURLResults()[0];
    if (reallyLocal (url)) return url.getLocalFile();
    auto name = androideq::displayName (uriOf (url));
    if (name.isEmpty()) name = suggestedName;
    auto f = cacheDir().getChildFile (juce::File::createLegalFileName (name));
    f.deleteFile();
    return f;
}

bool commit (const juce::FileChooser& fc, const juce::File& written)
{
    errorText().clear();
    if (fc.getURLResults().isEmpty()) return false;
    const auto url = fc.getURLResults()[0];
    if (reallyLocal (url)) return true;
    const auto err = androideq::copyToUri (written, uriOf (url));
    if (err.isNotEmpty()) { report (u8 ("Não foi possível salvar o arquivo"), err); return false; }
    return true;
}
#else
juce::Array<juce::File> results (const juce::FileChooser& fc) { return fc.getResults(); }
juce::File saveTarget (const juce::FileChooser& fc, const juce::String&) { return fc.getResult(); }
bool commit (const juce::FileChooser&, const juce::File&) { return true; }
#endif

juce::String openFilter (const juce::String& desktopPatterns)
{
   #if JUCE_ANDROID
    juce::ignoreUnused (desktopPatterns);
    return {};
   #else
    return desktopPatterns;
   #endif
}

juce::File result (const juce::FileChooser& fc)
{
    const auto r = results (fc);
    return r.isEmpty() ? juce::File() : r[0];
}
}
