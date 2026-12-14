// MadCatOTR - respostas ao impulso (IR) aplicadas pelo Equalizer APO ("Convolution:").
//
// O APO exige que o .wav tenha a mesma taxa do dispositivo. O app guarda o original na pasta de
// dados e grava na pasta do APO uma cópia reamostrada para a taxa escolhida, já com o ganho.
#pragma once

#include <JuceHeader.h>

struct IrItem
{
    juce::String id, name;
    juce::String file;        // cópia do original em %APPDATA%\MadCatOTR\ir
    bool enabled = true;
    double gainDb = 0.0;
    double sourceRate = 0;
    int channels = 0;
    double lengthMs = 0;

    juce::var toVar() const;
    static IrItem fromVar (const juce::var&);
};

namespace irs
{
    juce::File storeDir();

    // Reamostra (com filtro anti-aliasing) e grava .wav float 32 de forma atômica.
    juce::AudioBuffer<float> resample (const juce::AudioBuffer<float>& src, double srcRate, double rate);
    bool writeFloatWav (const juce::File& out, const juce::AudioBuffer<float>& buf, double rate, juce::String& error);

    // Copia o .wav para a pasta do app e lê as informações. error vazio = ok.
    IrItem import (const juce::File& wav, juce::String& error);

    // Garante, na pasta do APO, a versão na taxa "rate" e com o ganho; devolve o caminho relativo
    // a usar no "Convolution:" (ou vazio em caso de erro).
    juce::String prepareForApo (const IrItem& ir, const juce::File& apoConfigDir, double rate, juce::String& error);

    // Linhas "Convolution:" das IRs ligadas.
    juce::String apoLines (const std::vector<IrItem>& list, const juce::File& apoConfigDir, double rate, juce::StringArray& errors);
}
