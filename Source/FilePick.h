// MadCatOTR - arquivos escolhidos no seletor do sistema, iguais no Windows e no Android.
//
// No Android o seletor devolve endereços content:// em vez de caminhos. Para o resto do app continuar
// trabalhando com juce::File, os arquivos abertos são copiados para o cache (com o nome original) e os
// salvos são gravados num temporário e depois copiados para o destino escolhido (commit).
#pragma once

#include <JuceHeader.h>

namespace filepick
{
    // Filtro do seletor ao abrir. No Android, .csv e .txt chegam com tipos variados (text/csv, application/vnd.ms-excel,
    // octet-stream...) e ficavam cinzas; lá o seletor mostra tudo e o app confere o conteúdo.
    juce::String openFilter (const juce::String& desktopPatterns);

    juce::Array<juce::File> results (const juce::FileChooser& fc);
    juce::File result (const juce::FileChooser& fc);

    // Onde gravar: o arquivo escolhido (PC) ou um temporário com o nome sugerido (Android). File() = cancelado.
    juce::File saveTarget (const juce::FileChooser& fc, const juce::String& suggestedName);
    // Depois de gravar em saveTarget: no Android copia para o destino escolhido. No PC não faz nada.
    bool commit (const juce::FileChooser& fc, const juce::File& written);

    // Motivo da última falha ao abrir (results) ou gravar (commit) no Android; vazio se deu certo.
    juce::String& errorText();
    // Chamado com uma mensagem pronta quando abrir ou salvar falha (o app mostra um aviso).
    std::function<void (const juce::String&)>& onError();
}
