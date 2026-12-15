// MadCatOTR - instala o cabo de áudio virtual (VB-CABLE, da VB-Audio) direto pelo app.
//
// Baixa o pacote do site oficial da VB-Audio (o link mais novo vem da página https://vb-audio.com/Cable/), extrai e roda o
// instalador deles como administrador. O cabo continua sendo da VB-Audio (donationware): o app não o redistribui.
// Só no Windows; nas outras plataformas termina na hora com erro.
#pragma once

#include <JuceHeader.h>
#include <functional>

class CableInstaller : private juce::Thread
{
public:
    CableInstaller();
    ~CableInstaller() override;

    bool running() const { return isThreadRunning(); }

    // Texto do andamento e, no fim, o resultado. Os dois voltam na thread da interface.
    // ok = o instalador rodou e terminou; quem chamou confere se o cabo apareceu (varredura dos dispositivos).
    // cancelled = a pessoa disse "Não" no pedido de administrador.
    struct Result
    {
        bool ok = false;
        bool cancelled = false;
        juce::String message;
    };
    void start (std::function<void (const juce::String&)> onProgress, std::function<void (const Result&)> onFinished);

private:
    void run() override;
    void progress (const juce::String& text);
    void finish (const Result& r);

    std::function<void (const juce::String&)> onProgressCb;
    std::function<void (const Result&)> onFinishedCb;
};
