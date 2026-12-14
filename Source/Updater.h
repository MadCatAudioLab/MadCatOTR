// MadCatOTR - verificação de atualização pelas Releases do GitHub (como a do MadCatEQ no Android):
// automática a cada 7 dias ao abrir, ou só manual. Ao aceitar, baixa o instalador e o executa.
#pragma once

#include <JuceHeader.h>

namespace updater
{
    struct Result
    {
        bool ok = false;
        bool newer = false;
        juce::String latest, current, setupUrl, pageUrl, error;
    };

    // "0.10.1" > "0.9.3"; ignora o "v" do começo
    int compareVersions (const juce::String& a, const juce::String& b);

    // Consulta o GitHub numa thread e chama done na thread de mensagens.
    void check (std::function<void (Result)> done);

    // Baixa o instalador para a pasta temporária; done recebe o arquivo (ou File() e o erro).
    void download (const juce::String& url, std::function<void (juce::File, juce::String)> done);

    constexpr juce::int64 kAutoIntervalMs = (juce::int64) 7 * 24 * 3600 * 1000;
}
