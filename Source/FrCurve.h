// MadCatOTR - resposta em frequência (FR) do fone, para desenhar junto com o EQ.
#pragma once

#include <string>
#include <utility>
#include <vector>

namespace eq
{

struct FrCurve
{
    std::string name;
    std::vector<std::pair<double, double>> points;   // (Hz, dB), frequências crescentes

    bool empty() const { return points.size() < 2; }

    // Valor interpolado em log(f); fora da faixa medida, o valor da ponta.
    double at (double f) const;
};

// Lê .txt/.csv do squiglink, REW, AutoEQ etc.: linhas com frequência e dB
// (separados por vírgula, ponto e vírgula, tab ou espaço). Cabeçalhos são ignorados.
FrCurve parseFr (const std::string& text, const std::string& name);

// Média de várias curvas (L e R), em potência, na grade da primeira.
FrCurve averageFr (const std::vector<FrCurve>& curves, const std::string& name);

// Suavização em fração de oitava (por exemplo 1/12) e normalização com 0 dB em 1 kHz.
FrCurve smoothFr (const FrCurve& c, double octaveFraction);
FrCurve normalizeAt (const FrCurve& c, double freq, double targetDb = 0.0);

} // namespace eq
