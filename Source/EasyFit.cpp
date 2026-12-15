#include "EasyFit.h"
#include "Squig.h"

#include <algorithm>
#include <cmath>

namespace easyfit
{

static double smoothStep (double x)
{
    x = std::clamp (x, 0.0, 1.0);
    return x * x * (3 - 2 * x);
}

double weight (int area, double f)
{
    constexpr double blend = 0.6;   // oitavas
    const double x = std::log2 (f);
    const double up = area == 0 ? 1.0 : smoothStep ((x - std::log2 (edges[area])) / blend + 0.5);
    return up * (1 - smoothStep ((x - std::log2 (edges[area + 1])) / blend + 0.5));
}

std::vector<double> goal (const std::vector<double>& fr, const std::vector<double>& target, int area)
{
    const auto& fv = squig::fValues();
    if (fr.size() != fv.size() || target.size() != fv.size() || area < 0 || area >= numAreas) return {};

    // o deslocamento com a menor diferença média é a mediana das diferenças (o "Super Normalize" do EasyEQ)
    std::vector<double> d;
    for (size_t i = 0; i < fv.size(); ++i)
        if (fv[i] >= 60 && fv[i] <= 4000 && std::isfinite (fr[i]) && std::isfinite (target[i])) d.push_back (fr[i] - target[i]);
    if (d.size() < 2) return {};
    const auto mid = d.begin() + (long) (d.size() / 2);
    std::nth_element (d.begin(), mid, d.end());
    const double offset = *mid;

    auto g = fr;
    for (size_t i = 0; i < fv.size(); ++i)
        if (std::isfinite (target[i])) g[i] += weight (area, fv[i]) * (target[i] + offset - fr[i]);
    return g;
}

std::vector<eq::Band> fit (const std::vector<double>& fr, const std::vector<double>& goalCurve, const std::function<bool()>& cancelled)
{
    const auto& fv = squig::fValues();
    std::vector<eq::Band> out;
    if (fr.size() != fv.size() || goalCurve.size() != fv.size()) return out;

    squig::Config cfg;
    cfg.optimizeGainRange[0] = -10; cfg.optimizeGainRange[1] = 10;
    cfg.optimizeQRange[0] = 0.1; cfg.optimizeQRange[1] = 5;
    cfg.allowLSQ = cfg.allowHSQ = false;

    squig::Curve cur, tg;
    for (size_t i = 0; i < fv.size(); ++i) { cur.push_back ({ fv[i], fr[i] }); tg.push_back ({ fv[i], goalCurve[i] }); }
    auto error = [&] (const squig::Curve& c)
    {
        double e = 0;
        for (size_t i = 0; i < c.size(); ++i) { const double d = c[i].second - tg[i].second; e += d * d; }
        return std::sqrt (e / (double) c.size());
    };

    double last = error (cur);
    for (int pass = 0; pass < 8; ++pass)
    {
        std::vector<eq::Band> best;
        squig::Curve bestCurve;
        double bestErr = last;
        for (int n : { 3, 6 })
        {
            if (cancelled && cancelled()) return {};
            std::vector<eq::Band> b;
            for (auto& f : squig::autoeq (cur, tg, n, cfg))
            {
                const double gain = std::round (f.gain * 10.0) / 10.0;
                if (gain != 0.0) b.push_back ({ eq::Type::PK, f.freq, gain, std::round (f.q * 1000.0) / 1000.0, true });
            }
            auto c = cur;
            for (auto& p : c) p.second += eq::responseDb (b, p.first, 48000.0);
            if (const double e = error (c); e < bestErr - 0.01) { bestErr = e; best = b; bestCurve = c; }
        }
        if (best.empty()) break;
        out.insert (out.end(), best.begin(), best.end());
        cur = bestCurve;
        last = bestErr;
    }
    return out;
}

} // namespace easyfit
