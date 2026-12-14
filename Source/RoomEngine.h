// MadCatOTR - motor de áudio próprio (Android): EQ do fone + sala, em tempo real.
//
// No Windows quem processa é o Equalizer APO. No Android, com a sala ligada, o app captura o áudio dos outros
// apps (android/java/RoomCapture), passa por aqui e toca de novo. O som é o mesmo do Windows:
//   - EQ: os mesmos biquads do APO (EqCore::coefsFor); a curva Wavelet vira um FIR de fase linear;
//   - sala: as mesmas 4 respostas (caixa esquerda/direita -> ouvido esquerdo/direito) com a mesma quantidade,
//     o mesmo ganho do A/B nivelado e a mesma folga no preamp (room::buildIr).
// configure() roda na thread de mensagens; process() na thread de captura, sem travar.
#pragma once

#include <JuceHeader.h>
#include "EqCore.h"

class RoomEngine
{
public:
    static constexpr double kRate = 48000.0;   // a captura e a saída do Android rodam a 48 kHz

    struct Settings
    {
        bool eqOn = true;
        eq::Preset preset;
        double extraDb = 0;        // âncora do A/B do preset
        juce::String roomId;       // vazio = sem sala escolhida
        double amount = 1.0;
        bool roomOn = false;       // B (com sala) ou A (sem sala, mas com a mesma folga)
    };

    static RoomEngine& get();

    // Monta o novo estado (pode levar alguns ms na primeira vez de cada sala). Devolve a folga aplicada (dB).
    double configure (const Settings& s, juce::String& error);

    // Estéreo intercalado (L R L R ...), no lugar.
    void process (float* interleaved, int frames);

    // Para testes: estado pronto?
    bool ready() const { return current.load() != nullptr; }

private:
    RoomEngine();

    struct Biquad
    {
        eq::Coefs c;
        double z1[2] {}, z2[2] {};
    };

    struct State
    {
        std::vector<Biquad> bands;
        float gain = 1.0f;
        bool convolve = false;
        juce::AudioBuffer<float> ir;   // 4 canais: LE, LD, RE, RD
    };

    void prepareConvolvers (const juce::AudioBuffer<float>& ir);

    std::atomic<State*> current { nullptr };
    std::vector<std::unique_ptr<State>> keep;   // estados antigos (liberados com atraso, nunca na thread de áudio)
    juce::CriticalSection configLock;

    juce::dsp::Convolution convL, convR;   // L -> (LE, LD), R -> (RE, RD)
    juce::AudioBuffer<float> work, tmpL, tmpR;
    bool convPrepared = false;
    juce::String lastIrKey;
    double lastHeadroom = 0;
    juce::AudioBuffer<float> lastRoomIr;
};
