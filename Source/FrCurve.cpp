#include "FrCurve.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <sstream>

namespace eq
{

double FrCurve::at (double f) const
{
    if (points.empty()) return 0.0;
    if (f <= points.front().first) return points.front().second;
    if (f >= points.back().first) return points.back().second;

    auto it = std::lower_bound (points.begin(), points.end(), f,
                                [] (const auto& p, double v) { return p.first < v; });
    const auto& p1 = *it;
    const auto& p0 = *(it - 1);
    const double t = std::log (f / p0.first) / std::log (p1.first / p0.first);
    return p0.second + t * (p1.second - p0.second);
}

FrCurve parseFr (const std::string& text, const std::string& name)
{
    FrCurve c;
    c.name = name;
    std::istringstream in (text);
    std::string line;

    while (std::getline (in, line))
    {
        for (auto& ch : line)
            if (ch == ',' || ch == ';' || ch == '\t') ch = ' ';

        const char* s = line.c_str();
        char* end = nullptr;
        const double f = std::strtod (s, &end);
        if (end == s) continue;
        const char* s2 = end;
        const double db = std::strtod (s2, &end);
        if (end == s2) continue;
        if (! std::isfinite (f) || ! std::isfinite (db) || f <= 0) continue;
        c.points.emplace_back (f, db);
    }

    std::sort (c.points.begin(), c.points.end());
    c.points.erase (std::unique (c.points.begin(), c.points.end(),
                                 [] (const auto& a, const auto& b) { return a.first == b.first; }),
                    c.points.end());
    return c;
}

FrCurve averageFr (const std::vector<FrCurve>& curves, const std::string& name)
{
    FrCurve out;
    out.name = name;
    if (curves.empty()) return out;
    out.points = curves.front().points;
    if (curves.size() == 1) return out;

    for (auto& p : out.points)
    {
        double sum = 0;
        for (auto& c : curves) sum += std::pow (10.0, c.at (p.first) / 10.0);
        p.second = 10.0 * std::log10 (sum / (double) curves.size());
    }
    return out;
}

FrCurve smoothFr (const FrCurve& c, double frac)
{
    if (c.empty() || frac <= 0) return c;
    FrCurve out;
    out.name = c.name;
    const double half = std::pow (2.0, frac / 2.0);

    // reamostra numa grade de 1/48 de oitava e faz média em janela de "frac" oitava
    const double f0 = std::max (c.points.front().first, 10.0), f1 = c.points.back().first;
    std::vector<double> grid;
    for (double f = f0; f <= f1; f *= std::pow (2.0, 1.0 / 48.0)) grid.push_back (f);

    for (double f : grid)
    {
        double sum = 0; int n = 0;
        for (double g = f / half; g <= f * half; g *= std::pow (2.0, 1.0 / 96.0))
        {
            sum += c.at (g);
            ++n;
        }
        out.points.emplace_back (f, n ? sum / n : c.at (f));
    }
    return out;
}

FrCurve normalizeAt (const FrCurve& c, double freq, double targetDb)
{
    FrCurve out = c;
    const double off = targetDb - c.at (freq);
    for (auto& p : out.points) p.second += off;
    return out;
}

} // namespace eq
