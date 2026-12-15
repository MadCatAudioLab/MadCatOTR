// MadCatOTR - microfone limpo para as chamadas (só Windows; no Android não existe).
//
// O app abre o microfone, aplica o volume e a supressão de ruído (RNNoise, ver MicDsp) e manda o som limpo
// para um cabo de áudio virtual (VB-Cable ou parecido). Nas chamadas, o microfone escolhido é o outro lado do
// cabo ("CABLE Output"). Não passa pelo Equalizer APO. Roda só na CPU, em qualquer PC.
#pragma once

#include <JuceHeader.h>
#include "PresetStore.h"

class MicEngine
{
public:
    MicEngine();
    ~MicEngine();

    struct Status
    {
        bool running = false;
        bool warn = false;
        juce::String text;
    };

    // Dispositivos de áudio do Windows (nomes). Faz uma varredura: não chamar em ciclo curto.
    // defaultInput (se pedido) recebe o microfone padrão do Windows.
    void scanDevices (juce::StringArray& inputs, juce::StringArray& outputs, juce::String* defaultInput = nullptr);
    // O primeiro cabo virtual da lista de saídas ("CABLE Input" do VB-Cable e parecidos); vazio se não houver.
    static juce::String findCable (const juce::StringArray& outputs);

    // Aplica os ajustes: liga ou desliga, troca os dispositivos, atualiza o processamento.
    void apply (const MicSettings& m);
    // A cada poucos segundos: se algo parou (microfone desconectado, por exemplo), tenta abrir de novo.
    void poll();

    Status status() const;

private:
    void applyLocked();
    void pushParams();
    struct Impl;
    std::unique_ptr<Impl> impl;
};
