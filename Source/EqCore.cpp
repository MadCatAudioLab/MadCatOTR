#include "EqCore.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <complex>
#include <cstdio>
#include <cstdlib>
#include <regex>
#include <sstream>

namespace eq
{

namespace
{
    constexpr double pi = 3.14159265358979323846;
    constexpr double sqrtHalf = 0.70710678118654752440;
    constexpr double ln2 = 0.69314718055994530942;

    struct TypeInfo { Type t; const char* name; };
    constexpr TypeInfo typeTable[] = {
        { Type::PK,  "PK"  }, { Type::LSC, "LSC" }, { Type::HSC, "HSC" },
        { Type::LS,  "LS"  }, { Type::HS,  "HS"  }, { Type::LP,  "LPQ" },
        { Type::HP,  "HPQ" }, { Type::NO,  "NO"  }, { Type::AP,  "AP"  },
        { Type::BP,  "BP"  },
    };

    std::string upper (std::string s)
    {
        for (auto& c : s) c = (char) std::toupper ((unsigned char) c);
        return s;
    }

    // Q equivalente a um slope S de shelf (mesma relação que o APO usa nos dois sentidos).
    double qFromSlope (double s, double gainDb)
    {
        const double a = std::pow (10.0, gainDb / 40.0);
        s = std::clamp (s, 1e-4, 1.0);
        const double inv = (a + 1.0 / a) * (1.0 / s - 1.0) + 2.0;
        return 1.0 / std::sqrt (std::max (inv, 1e-12));
    }
}

const char* typeName (Type t)
{
    for (auto& ti : typeTable)
        if (ti.t == t) return ti.name;
    return "PK";
}

std::optional<Type> typeFromName (const std::string& n)
{
    const auto u = upper (n);
    if (u == "PK" || u == "PEQ" || u == "MODAL") return Type::PK;
    if (u == "LP" || u == "LPQ") return Type::LP;
    if (u == "HP" || u == "HPQ") return Type::HP;
    if (u == "LSC") return Type::LSC;
    if (u == "HSC") return Type::HSC;
    if (u == "LS")  return Type::LS;
    if (u == "HS")  return Type::HS;
    if (u == "NO")  return Type::NO;
    if (u == "AP")  return Type::AP;
    if (u == "BP")  return Type::BP;
    return std::nullopt;
}

bool typeHasGain (Type t)
{
    return t == Type::PK || isShelf (t);
}

bool isShelf (Type t)
{
    return t == Type::LSC || t == Type::HSC || t == Type::LS || t == Type::HS;
}

std::vector<Type> allTypes()
{
    std::vector<Type> v;
    for (auto& ti : typeTable) v.push_back (ti.t);
    return v;
}

Coefs coefsFor (const Band& band, double fs)
{
    const Type t = band.type;
    const double gain = typeHasGain (t) ? band.gain : 0.0;
    const double q = std::max (band.q, 1e-4);
    double freq = band.fc;

    // LS/HS: Fc é a frequência de canto; o APO converte para a central (ajuste do DCX2496).
    if (t == Type::LS || t == Type::HS)
    {
        const double a = std::pow (10.0, gain / 40.0);
        const double s = 1.0 / ((1.0 / (q * q) - 2.0) / (a + 1.0 / a) + 1.0);
        const double factor = std::pow (10.0, std::abs (gain) / 80.0 / s);
        freq = (t == Type::LS) ? freq * factor : freq / factor;
    }

    const double A = std::pow (10.0, gain / 40.0);
    const double w = 2.0 * pi * freq / fs;
    const double sn = std::sin (w), cs = std::cos (w);
    const double alpha = sn / (2.0 * q);
    const double beta = 2.0 * std::sqrt (A) * alpha;

    double b0 = 1, b1 = 0, b2 = 0, a0 = 1, a1 = 0, a2 = 0;
    switch (t)
    {
        case Type::LP:
            b0 = (1 - cs) / 2; b1 = 1 - cs; b2 = (1 - cs) / 2;
            a0 = 1 + alpha; a1 = -2 * cs; a2 = 1 - alpha; break;
        case Type::HP:
            b0 = (1 + cs) / 2; b1 = -(1 + cs); b2 = (1 + cs) / 2;
            a0 = 1 + alpha; a1 = -2 * cs; a2 = 1 - alpha; break;
        case Type::BP:
            b0 = alpha; b1 = 0; b2 = -alpha;
            a0 = 1 + alpha; a1 = -2 * cs; a2 = 1 - alpha; break;
        case Type::NO:
            b0 = 1; b1 = -2 * cs; b2 = 1;
            a0 = 1 + alpha; a1 = -2 * cs; a2 = 1 - alpha; break;
        case Type::AP:
            b0 = 1 - alpha; b1 = -2 * cs; b2 = 1 + alpha;
            a0 = 1 + alpha; a1 = -2 * cs; a2 = 1 - alpha; break;
        case Type::PK:
            b0 = 1 + alpha * A; b1 = -2 * cs; b2 = 1 - alpha * A;
            a0 = 1 + alpha / A; a1 = -2 * cs; a2 = 1 - alpha / A; break;
        case Type::LSC:
        case Type::LS:
            b0 = A * ((A + 1) - (A - 1) * cs + beta);
            b1 = 2 * A * ((A - 1) - (A + 1) * cs);
            b2 = A * ((A + 1) - (A - 1) * cs - beta);
            a0 = (A + 1) + (A - 1) * cs + beta;
            a1 = -2 * ((A - 1) + (A + 1) * cs);
            a2 = (A + 1) + (A - 1) * cs - beta; break;
        case Type::HSC:
        case Type::HS:
            b0 = A * ((A + 1) + (A - 1) * cs + beta);
            b1 = -2 * A * ((A - 1) + (A + 1) * cs);
            b2 = A * ((A + 1) + (A - 1) * cs - beta);
            a0 = (A + 1) - (A - 1) * cs + beta;
            a1 = 2 * ((A - 1) - (A + 1) * cs);
            a2 = (A + 1) - (A - 1) * cs - beta; break;
    }

    return { b0 / a0, b1 / a0, b2 / a0, a1 / a0, a2 / a0 };
}

double magnitudeDb (const Coefs& c, double f, double fs)
{
    const double w = 2.0 * pi * f / fs;
    const std::complex<double> z1 = std::polar (1.0, -w), z2 = z1 * z1;
    const auto num = c.b0 + c.b1 * z1 + c.b2 * z2;
    const auto den = 1.0 + c.a1 * z1 + c.a2 * z2;
    const double n = std::norm (num), d = std::norm (den);
    if (d <= 0.0) return 0.0;
    return 10.0 * std::log10 (std::max (n / d, 1e-30));
}

double responseDb (const std::vector<Band>& bands, double f, double fs)
{
    double sum = 0.0;
    for (const auto& b : bands)
        if (b.enabled)
            sum += magnitudeDb (coefsFor (b, fs), f, fs);
    return sum;
}

std::vector<double> logGrid (int points, double fmin, double fmax)
{
    std::vector<double> g ((size_t) std::max (points, 2));
    for (size_t i = 0; i < g.size(); ++i)
        g[i] = fmin * std::pow (fmax / fmin, (double) i / (double) (g.size() - 1));
    return g;
}

double graphicAt (const std::vector<std::pair<double, double>>& n, double f)
{
    if (n.empty()) return 0.0;
    if (f <= n.front().first) return n.front().second;
    if (f >= n.back().first) return n.back().second;
    auto it = std::lower_bound (n.begin(), n.end(), f, [] (const auto& p, double v) { return p.first < v; });
    const auto& r = *it;
    const auto& l = *(it - 1);
    if (l.second == r.second) return l.second;
    const double t = (std::log (f) - std::log (l.first)) / (std::log (r.first) - std::log (l.first));
    return l.second + t * (r.second - l.second);
}

double presetResponseDb (const Preset& p, double f, double fs)
{
    return graphicAt (p.graphic, f) + responseDb (p.bands, f, fs);
}

double peakDb (const Preset& p, double fs)
{
    std::vector<Coefs> cs;
    for (const auto& b : p.bands)
        if (b.enabled) cs.push_back (coefsFor (b, fs));
    if (cs.empty() && p.graphic.empty()) return 0.0;

    double peak = -1e9;
    const double fmax = std::min (20000.0, fs * 0.5 * 0.999);
    for (double f : logGrid (2000, 10.0, fmax))
    {
        double s = graphicAt (p.graphic, f);
        for (auto& c : cs) s += magnitudeDb (c, f, fs);
        peak = std::max (peak, s);
    }
    return peak;
}

double autoPreamp (const Preset& p, double fs)
{
    const double pk = peakDb (p, fs);
    if (pk <= 0.0) return 0.0;
    return -std::ceil (pk * 10.0 - 1e-9) / 10.0;
}

std::string fmt (double v, int decimals)
{
    if (std::abs (v) < 0.5 * std::pow (10.0, -decimals)) v = 0.0;
    char buf[64];
    std::snprintf (buf, sizeof (buf), "%.*f", decimals, v);
    std::string s (buf);
    if (s.find ('.') != std::string::npos)
    {
        while (! s.empty() && s.back() == '0') s.pop_back();
        if (! s.empty() && s.back() == '.') s.pop_back();
    }
    if (s == "-0") s = "0";
    return s;
}

// ------------------------------------------------------------------------------------------

namespace
{
    std::string trim (const std::string& s)
    {
        size_t a = 0, b = s.size();
        while (a < b && std::isspace ((unsigned char) s[a])) ++a;
        while (b > a && std::isspace ((unsigned char) s[b - 1])) --b;
        return s.substr (a, b - a);
    }

    std::string replaceAll (std::string s, const std::string& from, const std::string& to)
    {
        for (size_t p = 0; (p = s.find (from, p)) != std::string::npos; p += to.size())
            s.replace (p, from.size(), to);
        return s;
    }

    double num (const std::string& s) { return std::strtod (s.c_str(), nullptr); }
}

ParseResult parseApo (const std::string& textIn)
{
    ParseResult r;
    std::string text = replaceAll (textIn, "\xC2\xA0", "");      // espaço não separável (REW)
    if (text.rfind ("\xEF\xBB\xBF", 0) == 0) text = text.substr (3); // BOM UTF-8

    static const std::regex reCmd (R"(^\s*([A-Za-z]+)\s*\d*\s*:(.*)$)");
    static const std::regex reType (R"(^\s*(ON|OFF)\s+([A-Za-z]+)(.*)$)", std::regex::icase);
    static const std::regex reFreq (R"(\s+Fc\s*([-+0-9.eE]+)\s*H\s*z)", std::regex::icase);
    static const std::regex reGain (R"(\s+Gain\s*([-+0-9.eE]+)\s*dB)", std::regex::icase);
    static const std::regex reQ (R"(\s+Q\s*([-+0-9.eE]+))", std::regex::icase);
    static const std::regex reBW (R"(\s+BW\s+Oct\s*([-+0-9.eE]+))", std::regex::icase);
    static const std::regex reSlope (R"(^\s*([-+0-9.eE]+)\s*dB)", std::regex::icase);
    static const std::regex rePre (R"(^\s*([-+0-9.eE]+)\s*dB)", std::regex::icase);

    bool warnedGraphic = false, warnedBW = false;
    std::istringstream in (text);
    std::string line;
    int lineNo = 0;

    while (std::getline (in, line))
    {
        ++lineNo;
        line = trim (line);
        if (line.empty() || line[0] == '#') continue;

        std::smatch m;
        if (! std::regex_match (line, m, reCmd)) { ++r.ignoredLines; continue; }

        const std::string cmd = upper (m[1].str());
        const std::string params = replaceAll (m[2].str(), ",", ".");

        if (cmd == "PREAMP")
        {
            std::smatch pm;
            if (std::regex_search (params, pm, rePre))
            {
                r.preset.preamp += num (pm[1].str());
                r.hasPreamp = true;
            }
            continue;
        }

        if (cmd == "GRAPHICEQ")
        {
            // Wavelet / APO: "GraphicEQ: 20 -3.2; 21 -3.1; ..." (pares frequência ganho)
            static const std::regex reNum (R"([-+0-9.eE]+)");
            std::vector<double> nums;
            for (std::sregex_iterator it (params.begin(), params.end(), reNum), end; it != end; ++it)
                nums.push_back (num (it->str()));
            std::vector<std::pair<double, double>> nodes;
            for (size_t k = 0; k + 1 < nums.size(); k += 2) nodes.emplace_back (nums[k], nums[k + 1]);
            std::stable_sort (nodes.begin(), nodes.end(), [] (auto& a, auto& b) { return a.first < b.first; });
            if (! r.preset.graphic.empty() && ! warnedGraphic)
            {
                r.warnings.push_back ("Mais de uma linha GraphicEQ: só a última vale.");
                warnedGraphic = true;
            }
            r.preset.graphic = nodes;
            continue;
        }

        if (cmd != "FILTER")
        {
            ++r.ignoredLines;
            continue;
        }

        std::smatch tm;
        if (! std::regex_match (params, tm, reType)) { ++r.ignoredLines; continue; }

        const bool on = upper (tm[1].str()) == "ON";
        const std::string typeStr = tm[2].str();
        const std::string rest = tm[3].str();

        if (upper (typeStr) == "NONE") continue;
        const auto type = typeFromName (typeStr);
        if (! type)
        {
            r.warnings.push_back ("Linha " + std::to_string (lineNo) + ": tipo de filtro desconhecido (" + typeStr + ").");
            continue;
        }

        Band b;
        b.type = *type;
        b.enabled = on;

        std::smatch fm;
        if (! std::regex_search (rest, fm, reFreq))
        {
            r.warnings.push_back ("Linha " + std::to_string (lineNo) + ": filtro sem frequência, ignorado.");
            continue;
        }
        b.fc = num (fm[1].str());

        std::smatch gm;
        if (typeHasGain (b.type))
        {
            if (! std::regex_search (rest, gm, reGain))
            {
                r.warnings.push_back ("Linha " + std::to_string (lineNo) + ": filtro sem ganho, ignorado.");
                continue;
            }
            b.gain = num (gm[1].str());
        }

        double q = 0.0;
        bool slopeMode = false;
        std::smatch qm, bm, sm;
        if (std::regex_search (rest, qm, reQ))
            q = num (qm[1].str());
        else if (std::regex_search (rest, bm, reBW) && ! isShelf (b.type))
        {
            // BW em oitavas: o APO calcula o alpha a partir do BW na taxa do dispositivo.
            // Convertido para Q a 48 kHz (diferença desprezível abaixo de ~10 kHz).
            const double bw = num (bm[1].str());
            const double w = 2.0 * pi * b.fc / 48000.0;
            q = 1.0 / (2.0 * std::sinh (ln2 / 2.0 * bw * w / std::sin (w)));
            if (! warnedBW)
            {
                r.warnings.push_back ("Largura em oitavas (BW) convertida para Q.");
                warnedBW = true;
            }
        }
        else if (isShelf (b.type) && std::regex_search (rest, sm, reSlope))
        {
            q = num (sm[1].str()) / 12.0;   // slope em dB: S = slope / 12
            slopeMode = true;
        }

        if (q == 0.0)
        {
            if (b.type == Type::PK || b.type == Type::AP)
            {
                r.warnings.push_back ("Linha " + std::to_string (lineNo) + ": PK/AP sem Q, ignorado (o APO também ignora).");
                continue;
            }
            if (b.type == Type::LP || b.type == Type::HP || b.type == Type::BP) q = sqrtHalf;
            else if (b.type == Type::NO) q = 30.0;
            else { q = 0.9; slopeMode = true; }   // shelf sem Q: S = 0,9 como no APO
        }

        b.q = slopeMode ? std::round (qFromSlope (q, b.gain) * 10000.0) / 10000.0 : q;
        r.preset.bands.push_back (b);
    }

    return r;
}

std::string graphicLine (const std::vector<std::pair<double, double>>& nodes)
{
    std::ostringstream o;
    o << "GraphicEQ: ";
    for (size_t i = 0; i < nodes.size(); ++i)
        o << (i ? "; " : "") << fmt (nodes[i].first, 2) << " " << fmt (nodes[i].second, 2);
    return o.str();
}

std::string toApo (const Preset& p, bool includeDisabled)
{
    std::ostringstream o;
    o << "Preamp: " << fmt (p.preamp, 2) << " dB\n";
    if (! p.graphic.empty())
        o << graphicLine (p.graphic) << "\n";
    int n = 0;
    for (const auto& b : p.bands)
    {
        if (! b.enabled && ! includeDisabled) continue;
        o << "Filter " << ++n << ": " << (b.enabled ? "ON " : "OFF ") << typeName (b.type)
          << " Fc " << fmt (b.fc, 2) << " Hz";
        if (typeHasGain (b.type))
            o << " Gain " << fmt (b.gain, 2) << " dB";
        o << " Q " << fmt (b.q, 4) << "\n";
    }
    return o.str();
}

} // namespace eq
