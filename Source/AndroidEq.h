// MadCatOTR - EQ global do Android (no Windows quem aplica é o Equalizer APO, ver ApoBridge).
//
// O Android não deixa um app inserir filtros próprios no áudio dos outros apps; o que ele oferece é o
// DynamicsProcessing, um banco de filtros com ganho por faixa. O app amostra a curva da tela (bandas,
// Wavelet e preamp) em kBands faixas logarítmicas e manda para o serviço Java (android/java), que liga
// o efeito em cada sessão de áudio anunciada pelos players e, no modo global, na sessão 0.
#pragma once

#include <JuceHeader.h>
#include "EqCore.h"

namespace androideq
{
    constexpr int kBands = 96;

    struct Status
    {
        bool running = false;     // serviço ligado
        int sessions = 0;         // sessões de áudio com o EQ aplicado
        bool global = false;      // modo global (sessão 0)
        juce::String error;
    };

    // Faixas: borda superior (Hz) e ganho (dB) de cada uma; puro C++, testado também no PC.
    void bandsFor (const eq::Preset& p, std::vector<float>& cutoffs, std::vector<float>& gainsDb);

    bool supported();             // true só no Android
    void apply (bool on, const eq::Preset& p, double extraPreampDb, const juce::String& liveKey);

    // Perfil por saída: curvas de cada saída vinculada (outputs::toService) e a saída atual ("chave\nnome\n0/1").
    juce::String setBinds (const juce::String& json);
    juce::String currentOutput();

    Status status();
    void setGlobalMode (bool global);

    // Arquivos do seletor (content://), via ContentResolver no Java.
    // copyFromUri: caminho do arquivo copiado para destDir, ou "!" + erro. copyToUri: "" ou o erro.
    juce::String copyFromUri (const juce::String& uri, const juce::File& destDir);
    juce::String displayName (const juce::String& uri);
    juce::String copyToUri (const juce::File& src, const juce::String& uri);

    // Atualização: baixa o APK (url) e abre o instalador do Android ao terminar. "" ou "!" + erro.
    juce::String installUpdate (const juce::String& url);

    // Sons da pata do título: toca o arquivo (mp3) pelo MediaPlayer; o novo corta o anterior. "" ou "!" + erro.
    juce::String playSound (const juce::String& path);
}
