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
        bool room = false;        // sala ligada: capturando o áudio dos outros apps (RoomCapture)
        juce::String error;
    };

    // Faixas: borda superior (Hz) e ganho (dB) de cada uma; puro C++, testado também no PC.
    void bandsFor (const eq::Preset& p, std::vector<float>& cutoffs, std::vector<float>& gainsDb);

    bool supported();             // true só no Android
    void apply (bool on, const eq::Preset& p, double extraPreampDb);
    Status status();
    void setGlobalMode (bool global);
    // Sala nos outros apps (captura). Ligar abre as autorizações do Android se precisar.
    // ask = pode abrir a autorização de captura (só quando o usuário escolhe a sala, nunca ao abrir o app).
    void setRoom (bool on, bool ask);

    // Motivo da última vez que o app fechou sozinho (vazio se não houve falha). Lido uma vez e apagado.
    juce::String takeCrashReport();
}
