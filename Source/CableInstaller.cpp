#include "CableInstaller.h"
#include "CableUrl.h"
#include "I18n.h"

#if JUCE_WINDOWS
int madcatRunElevatedWait (const wchar_t* exe, const wchar_t* params, const wchar_t* dir, unsigned long timeoutMs, unsigned long& exitCode);   // ApoElevate_win.cpp
#endif

namespace
{
const char* const kPage = "https://vb-audio.com/Cable/";
const char* const kFallback = "https://download.vb-audio.com/Download_CABLE/VBCABLE_Driver_Pack46.zip";

std::unique_ptr<juce::InputStream> openUrl (const juce::URL& url, int timeoutMs)
{
    return url.createInputStream (juce::URL::InputStreamOptions (juce::URL::ParameterHandling::inAddress)
                                      .withConnectionTimeoutMs (timeoutMs)
                                      .withNumRedirectsToFollow (8)
                                      .withExtraHeaders ("User-Agent: MadCatOTR"));
}
}

CableInstaller::CableInstaller() : juce::Thread ("MadCatOTR cabo virtual") {}

CableInstaller::~CableInstaller()
{
    stopThread (2000);
}

void CableInstaller::start (std::function<void (const juce::String&)> onProgress, std::function<void (const Result&)> onFinished)
{
    if (isThreadRunning()) return;
    onProgressCb = std::move (onProgress);
    onFinishedCb = std::move (onFinished);
    startThread();
}

void CableInstaller::progress (const juce::String& text)
{
    auto cb = onProgressCb;
    juce::MessageManager::callAsync ([cb, text] { if (cb) cb (text); });
}

void CableInstaller::finish (const Result& r)
{
    auto cb = onFinishedCb;
    juce::MessageManager::callAsync ([cb, r] { if (cb) cb (r); });
}

void CableInstaller::run()
{
    Result r;
   #if ! JUCE_WINDOWS
    r.message = u8 ("A instalação do cabo é só no Windows.");
    finish (r);
    return;
   #else
    // 1. link do pacote mais novo (se a página não responder, vai o último conhecido)
    progress (u8 ("Procurando a versão mais nova do VB-CABLE..."));
    juce::String url = kFallback;
    if (auto in = openUrl (juce::URL (kPage), 10000))
        if (auto found = madcatPickCablePackUrl (in->readEntireStreamAsString().toStdString()); ! found.empty())
            url = juce::String (found);
    if (threadShouldExit()) return;

    // 2. baixa
    progress (u8 ("Baixando o VB-CABLE, da VB-Audio..."));
    const auto dir = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("MadCatOTR-VBCABLE");
    dir.deleteRecursively();
    dir.createDirectory();
    const auto zip = dir.getChildFile ("VBCABLE_Driver_Pack.zip");
    {
        auto in = openUrl (juce::URL (url), 20000);
        if (in == nullptr) { r.message = u8 ("Sem conexão com o site da VB-Audio (download.vb-audio.com)."); finish (r); return; }
        juce::FileOutputStream out (zip);
        if (out.failedToOpen()) { r.message = u8 ("Não foi possível gravar em ") + zip.getFullPathName(); finish (r); return; }
        out.writeFromInputStream (*in, -1);
        out.flush();
        if (out.getStatus().failed() || zip.getSize() < 300 * 1024)
        {
            r.message = u8 ("Download incompleto.");
            finish (r);
            return;
        }
    }
    if (threadShouldExit()) return;

    // 3. extrai (o instalador não roda de dentro do zip)
    progress (u8 ("Preparando o instalador..."));
    {
        juce::ZipFile zf (zip);
        if (zf.getNumEntries() == 0 || ! zf.uncompressTo (dir, true).wasOk())
        {
            r.message = u8 ("O arquivo baixado não abriu.");
            finish (r);
            return;
        }
    }
    const auto setup = dir.getChildFile ("VBCABLE_Setup_x64.exe");
    if (! setup.existsAsFile())
    {
        r.message = u8 ("O pacote da VB-Audio veio diferente do esperado (sem VBCABLE_Setup_x64.exe).");
        finish (r);
        return;
    }

    // 4. instala como administrador. "-i -h" pede instalação sem janela; se esta versão do instalador não entender,
    // ele abre a janela dele normal e a pessoa clica em "Install Driver".
    progress (u8 ("Instalando: aceite o pedido do Windows. Se a janela do VB-CABLE aparecer, clique em \"Install Driver\"."));
    unsigned long code = 0;
    const int rc = madcatRunElevatedWait (setup.getFullPathName().toWideCharPointer(), L"-i -h",
                                          dir.getFullPathName().toWideCharPointer(), 10 * 60 * 1000, code);
    if (rc == 2) { r.cancelled = true; r.message = u8 ("Instalação cancelada."); finish (r); return; }
    if (rc == 1) { r.message = u8 ("Não foi possível abrir o instalador do VB-CABLE."); finish (r); return; }
    if (rc == 3) { r.message = u8 ("O instalador do VB-CABLE demorou demais."); finish (r); return; }

    dir.deleteRecursively();   // se o Windows ainda estiver usando algum arquivo, fica para a limpeza do Windows
    r.ok = true;
    finish (r);
   #endif
}
