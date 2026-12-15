// MadCatOTR - núcleo do EQ (C++ puro, sem JUCE)
//
// Os filtros reproduzem exatamente o que o Equalizer APO calcula (filters/BiQuad.cpp e
// filters/BiQuadFilter.cpp do APO 1.4): fórmulas do RBJ Audio EQ Cookbook, na taxa de
// amostragem do dispositivo, com o ajuste de frequência dos shelves LS/HS "de canto".
// Assim o gráfico mostra a mesma curva que o APO aplica.
#pragma once

#include <array>
#include <optional>
#include <string>
#include <vector>

namespace eq
{

enum class Type
{
    PK,   // peaking
    LSC,  // low shelf, Fc = frequência central (meio do ganho), com Q
    HSC,  // high shelf, Fc = frequência central, com Q
    LS,   // low shelf, Fc = frequência de canto (o APO desloca a frequência)
    HS,   // high shelf, Fc = frequência de canto
    LP,   // passa-baixas (12 dB/oit)
    HP,   // passa-altas (12 dB/oit)
    NO,   // notch
    AP,   // all-pass
    BP    // passa-banda
};

const char* typeName (Type t);                    // nome no formato do APO
std::optional<Type> typeFromName (const std::string& apoName);
bool typeHasGain (Type t);                        // PK, LSC, HSC, LS, HS
bool isShelf (Type t);
std::vector<Type> allTypes();

struct Band
{
    Type type = Type::PK;
    double fc = 1000.0;
    double gain = 0.0;     // dB (ignorado em LP, HP, NO, AP, BP)
    double q = 0.707;
    bool enabled = true;
    int easy = 0;          // 0 = banda comum; senão, a região e o estilo do EasyEQ que a criaram (easyeq::tag)

    bool operator== (const Band&) const = default;
};

struct Preset
{
    std::string name;
    double preamp = 0.0;   // dB
    std::vector<Band> bands;
    // Curva Wavelet / GraphicEQ do APO (Hz, dB). Vazia = só PEQ. Soma com as bandas.
    std::vector<std::pair<double, double>> graphic;

    bool operator== (const Preset&) const = default;
};

// Coeficientes normalizados (a0 = 1): y = b0 x + b1 x1 + b2 x2 - a1 y1 - a2 y2
struct Coefs
{
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
};

// Coeficientes que o APO usa para esta banda na taxa fs.
Coefs coefsFor (const Band& b, double fs);

// Resposta em dB de um biquad na frequência f.
double magnitudeDb (const Coefs& c, double f, double fs);

// Resposta em dB de todas as bandas ativas (sem o preamp).
double responseDb (const std::vector<Band>& bands, double f, double fs);

// Curva GraphicEQ no ponto f, como o APO interpola (linear em log f, plana fora das pontas).
double graphicAt (const std::vector<std::pair<double, double>>& nodes, double f);

// Resposta do preset inteiro (Wavelet + bandas, sem o preamp).
double presetResponseDb (const Preset& p, double f, double fs);

// Grade logarítmica de frequências (20 Hz a 20 kHz por padrão).
std::vector<double> logGrid (int points, double fmin = 20.0, double fmax = 20000.0);

// Preamp que evita clipping: -(pico positivo da curva), arredondado para baixo em 0,1 dB.
double autoPreamp (const Preset& p, double fs);
double peakDb (const Preset& p, double fs);

// ---- arquivos .txt (Equalizer APO, AutoEQ ParametricEQ.txt, Squiglink) ----

struct ParseResult
{
    Preset preset;
    bool hasPreamp = false;
    int ignoredLines = 0;                 // linhas com comandos que não são Filter/Preamp
    std::vector<std::string> warnings;    // por exemplo GraphicEQ, BW convertido
};

ParseResult parseApo (const std::string& text);

// Texto no formato do Equalizer APO (Preamp + Filter n: ON/OFF ...).
std::string toApo (const Preset& p, bool includeDisabled = true);

// Linha "GraphicEQ: f g; f g; ..." (formato do Wavelet e do APO).
std::string graphicLine (const std::vector<std::pair<double, double>>& nodes);

// Número com até "decimals" casas, sem zeros à direita e sempre com ponto.
std::string fmt (double v, int decimals);

} // namespace eq
