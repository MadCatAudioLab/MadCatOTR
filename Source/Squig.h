// MadCatOTR - motor de Auto EQ do squiglink, portado do MadCatEQ para C++.
//
// Origem: squiglink/lab, branch pink-eq, commit 766acc5 (equalizer.js), licença BSD Zero Clause,
// mais a suavização (graphtool.js) e a normalização por loudness ISO 226 do squiglink, como o
// MadCatEQ usa. A tradução é linha a linha para dar os mesmos filtros que o MadCatEQ calcula
// (conferido contra o JavaScript original em Tests/squig_compare.js).
#pragma once

#include <string>
#include <utility>
#include <vector>

namespace squig
{

using Curve = std::vector<std::pair<double, double>>;   // (Hz, dB)

struct Filter
{
    std::string type = "PK";   // PK, LSQ, HSQ
    double freq = 0, q = 0, gain = 0;
};

struct Config
{
    double defaultSampleRate = 48000;
    double trebleStartFrom = 7000;
    double autoEQRange[2] = { 20, 20000 };
    double optimizeQRange[2] = { 0.1, 10 };
    double optimizeGainRange[2] = { -40, 40 };
    int eqMaxBands = 0;
    bool allowPK = true, allowLSQ = true, allowHSQ = true;
    // [maxDF, maxDQ, maxDG, stepDF, stepDQ, stepDG]
    std::vector<std::vector<double>> optimizeDeltas = {
        { 10, 10, 10, 5, 0.1, 0.5 },
        { 10, 10, 10, 2, 0.1, 0.2 },
        { 10, 10, 10, 1, 0.1, 0.1 },
    };
};

// Grade do squiglink: 20 Hz a 20 kHz, 1/48 de oitava (480 pontos).
const std::vector<double>& fValues();

// Interpolação linear do equalizer.js (mesma semântica, inclusive nas pontas).
Curve interp (const std::vector<double>& fv, const Curve& fr);

// Leitura de FR/target (tsvParse do squiglink): qualquer separador, ignora linhas que começam com '*'.
Curve tsvParse (const std::string& text);

// FR na grade do squiglink, com várias curvas (L e R) em média de amplitude e 3 casas.
std::vector<double> toGrid (const std::vector<Curve>& curves);

// Suavização do squiglink no nível "level" (0 = sem).
std::vector<double> smooth (const std::vector<double>& y, double level);

// Deslocamento em dB para a curva ter "phon" de loudness (find_offset do squiglink).
double findOffset (const std::vector<double>& valuesOnGrid, double phon);

struct Normalize
{
    bool byHz = false;   // false: dB (phon); true: a curva passa por 60 dB em "hz"
    double db = 60, hz = 800, smooth = 5;
};

struct Normalized
{
    std::vector<double> raw;      // na grade
    std::vector<double> smoothed; // na grade
    double offset = 0;
};

// mkCurve do MadCatEQ: suaviza, calcula o deslocamento pela curva suavizada.
Normalized normalize (const std::vector<double>& rawOnGrid, const Normalize& nv);

// Motor
std::vector<Filter> autoeq (const Curve& fr, const Curve& target, int maxFilters, const Config& cfg);
Curve apply (const Curve& fr, const std::vector<Filter>& filters, double sampleRate = 48000);
double calcPreamp (const Curve& fr1, const Curve& fr2);
Curve asGraphicEq (const std::vector<Filter>& filters, double sampleRate = 48000);
const std::vector<int>& waveletFrequencies();   // 127 bandas do Wavelet

} // namespace squig
