#include "Updater.h"
#include "I18n.h"

namespace updater
{
static const char* kApi = "https://api.github.com/repos/MadCatAudioLab/MadCatOTR/releases?per_page=30";

int compareVersions (const juce::String& a, const juce::String& b)
{
    auto parts = [] (juce::String v)
    {
        v = v.trim().trimCharactersAtStart ("vV");
        juce::StringArray p;
        p.addTokens (v.upToFirstOccurrenceOf ("-", false, false), ".", {});
        std::vector<int> out;
        for (auto& x : p) out.push_back (x.getIntValue());
        while (out.size() < 3) out.push_back (0);
        return out;
    };
    const auto pa = parts (a), pb = parts (b);
    for (size_t i = 0; i < juce::jmin (pa.size(), pb.size()); ++i)
        if (pa[i] != pb[i]) return pa[i] < pb[i] ? -1 : 1;
    return 0;
}

static std::unique_ptr<juce::InputStream> open (const juce::URL& url, int timeoutMs)
{
    return url.createInputStream (juce::URL::InputStreamOptions (juce::URL::ParameterHandling::inAddress)
                                      .withConnectionTimeoutMs (timeoutMs)
                                      .withNumRedirectsToFollow (8)
                                      .withExtraHeaders ("User-Agent: MadCatOTR\r\nAccept: application/vnd.github+json"));
}

void check (std::function<void (Result)> done)
{
    juce::Thread::launch ([done]
    {
        Result r;
        r.current = juce::JUCEApplication::getInstance()->getApplicationVersion();
        if (auto in = open (juce::URL (kApi), 10000))
        {
            const auto v = juce::JSON::parse (in->readEntireStreamAsString());
            if (auto* arr = v.getArray())
            {
                // a mais nova que não é rascunho (as versões de teste são "pre-release" e contam)
                // Windows e Android têm versões e Releases separadas ("v1.2.3-win" e "v1.2.3-android"):
                // só contam as Releases que trazem o arquivo desta plataforma.
                for (auto& rel : *arr)
                {
                    if ((bool) rel["draft"]) continue;
                    juce::String url;
                    if (auto* assets = rel["assets"].getArray())
                        for (auto& a : *assets)
                           #if JUCE_ANDROID
                            if (a["name"].toString().endsWithIgnoreCase (".apk"))
                           #else
                            if (a["name"].toString().endsWithIgnoreCase ("-setup.exe"))
                           #endif
                                url = a["browser_download_url"].toString();
                    if (url.isEmpty()) continue;
                    const auto tag = rel["tag_name"].toString();
                    if (r.latest.isNotEmpty() && compareVersions (tag, r.latest) <= 0) continue;
                    r.latest = tag.trimCharactersAtStart ("vV").upToFirstOccurrenceOf ("-", false, false);
                    r.pageUrl = rel["html_url"].toString();
                    r.setupUrl = url;
                }
                r.ok = r.latest.isNotEmpty();
                r.newer = r.ok && compareVersions (r.latest, r.current) > 0;
                if (! r.ok) r.error = u8 ("Nenhuma versão publicada.");
            }
            else r.error = u8 ("Resposta inesperada do GitHub.");
        }
        else r.error = u8 ("Sem conexão com o GitHub.");
        juce::MessageManager::callAsync ([done, r] { done (r); });
    });
}

void download (const juce::String& url, std::function<void (juce::File, juce::String)> done)
{
    juce::Thread::launch ([url, done]
    {
        juce::String err;
        auto file = juce::File::getSpecialLocation (juce::File::tempDirectory)
                        .getChildFile (juce::URL (url).getFileName().isNotEmpty() ? juce::URL (url).getFileName() : juce::String ("MadCatOTR-setup.exe"));
        if (auto in = open (juce::URL (url), 20000))
        {
            file.deleteFile();
            juce::FileOutputStream out (file);
            if (out.failedToOpen()) err = u8 ("Não foi possível gravar em ") + file.getFullPathName();
            else
            {
                out.writeFromInputStream (*in, -1);
                out.flush();
                if (out.getStatus().failed() || file.getSize() < 1024 * 1024) err = u8 ("Download incompleto.");
            }
        }
        else err = u8 ("Sem conexão com o GitHub.");
        if (err.isNotEmpty()) file = juce::File();
        juce::MessageManager::callAsync ([done, file, err] { done (file, err); });
    });
}
}
