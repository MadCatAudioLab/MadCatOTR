// MadCatOTR - cálculo do EasyEQ por região (C++ puro, sem JUCE).
//
// Cada região é calculada sozinha, sobre a FR sem as outras regiões, e tem as próprias bandas. Como as
// correções somam, dá para ligar, trocar e desligar uma região sem recalcular as demais.
#pragma once

#include <functional>
#include <vector>
#include "EqCore.h"

namespace easyfit
{

constexpr int numAreas = 4;                                       // Subs, Grave, Médios, Vozes
constexpr double edges[numAreas + 1] = { 20, 100, 250, 2000, 8000 };

// Peso da região na frequência f: 1 dentro, 0 fora, com emenda suave de 0,6 oitava. Entre 20 Hz e 8 kHz a soma é 1.
double weight (int area, double f);

// Curva que a região deve atingir: o target (alinhado à FR entre 60 Hz e 4 kHz) dentro dela, a própria FR fora.
// fr e target na grade do squiglink. Vazio = não deu para alinhar.
std::vector<double> goal (const std::vector<double>& fr, const std::vector<double>& target, int area);

// Bandas da região, quantas forem precisas: ajusta, e repete sobre o que sobrou enquanto o erro cair.
std::vector<eq::Band> fit (const std::vector<double>& fr, const std::vector<double>& goalCurve,
                           const std::function<bool()>& cancelled = {});

} // namespace easyfit
