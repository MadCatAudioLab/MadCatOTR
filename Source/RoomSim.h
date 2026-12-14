// MadCatOTR - simulação de monitores em sala (fase 2).
//
// Cada sala é um par de caixas a ±30° medido com cabeça artificial (RealRoomBRIRs, Universidade de Surrey,
// licença MIT), já com o timbre da cabeça compensado (tools/prepare_rooms.py). O app:
//   - mistura o som direto (primeiros 2 ms) com a reflexão da sala na quantidade escolhida;
//   - normaliza o nível para soar tão alto quanto sem sala (comparação A/B nivelada);
//   - calcula a folga (headroom) para não clipar e a aplica no preamp com e sem sala, para o A/B ficar igual;
//   - reamostra para a taxa do dispositivo e grava 4 .wav mono na pasta do Equalizer APO.
// No APO a convolução é feita em 4 canais virtuais (Copy/Convolution/Copy). O APO troca de config com
// crossfade de 10 ms, então ligar, desligar ou trocar de sala não dá clique.
#pragma once

#include <JuceHeader.h>

namespace room
{
    struct Info
    {
        juce::String id;        // "A", "B", "D"
        juce::String size;      // small, medium, large
        double rt60 = 0;        // tempo de reverberação (s), só para mostrar
        const char* desc = "";  // descrição curta em UTF-8 (pt; traduzida na tela com u8)
    };

    const std::vector<Info>& list();
    const Info* find (const juce::String& id);

    struct Prepared
    {
        juce::String lines;     // linhas do APO (vazio = erro)
        double headroomDb = 0;  // quanto baixar o preamp (>= 0)
    };

    // Prepara (com cache em memória e em disco) a sala "id" com quantidade amount (0..1) na taxa rate.
    // Só calcula a folga quando apoDir é inválido (usado para o estado "sem sala" do A/B).
    Prepared prepare (const juce::String& id, double amount, double rate, const juce::File& apoDir, juce::String& error);

    // Resposta da sala pronta para um motor próprio (Android): 4 canais LE, LD, RE, RD na taxa rate, já com a
    // quantidade e o ganho do A/B nivelado; headroomDb = quanto baixar o preamp (como no APO).
    juce::AudioBuffer<float> buildIr (const juce::String& id, double amount, double rate, double& headroomDb, juce::String& error);

    // Apaga a pasta MadCatOTR-Room do APO.
    void removeFiles (const juce::File& apoDir);

    // Funções internas expostas para os testes.
    juce::AudioBuffer<float> load (const juce::String& id);                       // 4 canais a 48 kHz: LE, LD, RE, RD
    void applyAmount (juce::AudioBuffer<float>& b, double amount, int directEnd); // som direto + sala * amount
    double levelGain (const juce::AudioBuffer<float>& b, double rate);            // ganho linear para o A/B nivelado
    double peakDb (const juce::AudioBuffer<float>& b, double rate);               // pico (dB) da resposta por ouvido
}
