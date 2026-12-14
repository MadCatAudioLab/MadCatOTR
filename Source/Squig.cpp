#include "Squig.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <limits>
#include <map>
#include <mutex>
#include <sstream>

namespace squig
{

namespace
{
    constexpr double PI = 3.14159265358979323846;
    const double NaN = std::numeric_limits<double>::quiet_NaN();

    using Coef = std::vector<double>;   // [1, a1, a2, b0, b1, b2]

    Coef lowshelf (double freq, double q, double gain, double sampleRate)
    {
        freq = freq / sampleRate;
        freq = std::max (1e-6, std::min (freq, 1.0));
        q = std::max (1e-4, std::min (q, 1000.0));
        gain = std::max (-40.0, std::min (gain, 40.0));
        double w0 = 2 * PI * freq, sn = std::sin (w0), cs = std::cos (w0);
        double a = std::pow (10, gain / 40), alpha = sn / (2 * q);
        double alphamod = 2 * std::sqrt (a) * alpha;
        if (std::isnan (alphamod)) alphamod = 0;
        double a0 = ((a + 1) + (a - 1) * cs + alphamod);
        double a1 = -2 * ((a - 1) + (a + 1) * cs);
        double a2 = ((a + 1) + (a - 1) * cs - alphamod);
        double b0 = a * ((a + 1) - (a - 1) * cs + alphamod);
        double b1 = 2 * a * ((a - 1) - (a + 1) * cs);
        double b2 = a * ((a + 1) - (a - 1) * cs - alphamod);
        return { 1.0, a1 / a0, a2 / a0, b0 / a0, b1 / a0, b2 / a0 };
    }

    Coef highshelf (double freq, double q, double gain, double sampleRate)
    {
        freq = freq / sampleRate;
        freq = std::max (1e-6, std::min (freq, 1.0));
        q = std::max (1e-4, std::min (q, 1000.0));
        gain = std::max (-40.0, std::min (gain, 40.0));
        double w0 = 2 * PI * freq, sn = std::sin (w0), cs = std::cos (w0);
        double a = std::pow (10, gain / 40), alpha = sn / (2 * q);
        double alphamod = 2 * std::sqrt (a) * alpha;
        if (std::isnan (alphamod)) alphamod = 0;
        double a0 = ((a + 1) - (a - 1) * cs + alphamod);
        double a1 = 2 * ((a - 1) - (a + 1) * cs);
        double a2 = ((a + 1) - (a - 1) * cs - alphamod);
        double b0 = a * ((a + 1) + (a - 1) * cs + alphamod);
        double b1 = -2 * a * ((a - 1) + (a + 1) * cs);
        double b2 = a * ((a + 1) + (a - 1) * cs - alphamod);
        return { 1.0, a1 / a0, a2 / a0, b0 / a0, b1 / a0, b2 / a0 };
    }

    Coef peaking (double freq, double q, double gain, double sampleRate)
    {
        freq = freq / sampleRate;
        freq = std::max (1e-6, std::min (freq, 1.0));
        q = std::max (1e-4, std::min (q, 1000.0));
        gain = std::max (-40.0, std::min (gain, 40.0));
        double w0 = 2 * PI * freq, sn = std::sin (w0), cs = std::cos (w0);
        double a = std::pow (10, gain / 40), alpha = sn / (2 * q);
        double a0 = 1 + alpha / a, a1 = -2 * cs, a2 = 1 - alpha / a;
        double b0 = 1 + alpha * a, b1 = -2 * cs, b2 = 1 - alpha * a;
        return { 1.0, a1 / a0, a2 / a0, b0 / a0, b1 / a0, b2 / a0 };
    }

    std::vector<double> calcGains (const std::vector<double>& freqs, const std::vector<Coef>& coeffs, double sampleRate)
    {
        std::vector<double> gains (freqs.size(), 0.0);
        for (auto& c : coeffs)
        {
            const double a0 = c[0], a1 = c[1], a2 = c[2], b0 = c[3], b1 = c[4], b2 = c[5];
            for (size_t j = 0; j < freqs.size(); ++j)
            {
                double w = 2 * PI * freqs[j] / sampleRate;
                double phi = 4 * std::pow (std::sin (w / 2), 2);
                double v = 10 * std::log10 (std::pow (b0 + b1 + b2, 2) + (b0 * b2 * phi - (b1 * (b0 + b2) + 4 * b0 * b2)) * phi)
                         - 10 * std::log10 (std::pow (a0 + a1 + a2, 2) + (a0 * a2 * phi - (a1 * (a0 + a2) + 4 * a0 * a2)) * phi);
                gains[j] += v;
            }
        }
        return gains;
    }

    double calcDistance (const Curve& fr1, const Curve& fr2)
    {
        double distance = 0;
        for (size_t i = 0; i < fr1.size(); ++i)
        {
            double d = std::abs (fr1[i].second - fr2[i].second);
            distance += (d >= 0.1 ? d : 0);
        }
        return distance / (double) fr1.size();
    }

    std::vector<Coef> filtersToCoeffs (const std::vector<Filter>& filters, double sampleRate)
    {
        std::vector<Coef> out;
        for (auto& f : filters)
        {
            if (f.freq == 0 || f.gain == 0 || f.q == 0 || std::isnan (f.freq) || std::isnan (f.gain) || std::isnan (f.q)) continue;
            if (f.type == "LSQ") out.push_back (lowshelf (f.freq, f.q, f.gain, sampleRate));
            else if (f.type == "HSQ") out.push_back (highshelf (f.freq, f.q, f.gain, sampleRate));
            else if (f.type == "PK") out.push_back (peaking (f.freq, f.q, f.gain, sampleRate));
        }
        return out;
    }

    Curve applyCfg (const Curve& fr, const std::vector<Filter>& filters, double sampleRate)
    {
        std::vector<double> freqs (fr.size());
        for (size_t i = 0; i < fr.size(); ++i) freqs[i] = fr[i].first;
        auto gains = calcGains (freqs, filtersToCoeffs (filters, sampleRate), sampleRate);
        Curve out (fr.size());
        for (size_t i = 0; i < fr.size(); ++i) out[i] = { fr[i].first, fr[i].second + gains[i] };
        return out;
    }

    std::vector<Filter> searchCandidates (const Curve& fr, const Curve& frTarget, double threshold, const Config& cfg)
    {
        int state = 0, startIndex = -1;
        std::vector<Filter> candidates;
        const double minFreq = cfg.autoEQRange[0], maxFreq = cfg.autoEQRange[1];
        for (int i = 0; i < (int) fr.size(); ++i)
        {
            const double f = fr[(size_t) i].first, v0 = fr[(size_t) i].second, v1 = frTarget[(size_t) i].second;
            const double delta = v0 - v1, deltaAbs = std::abs (delta);
            const int nextState = (deltaAbs < threshold) ? 0 : (delta / deltaAbs > 0 ? 1 : -1);
            if (nextState == state) continue;
            if (startIndex >= 0)
            {
                if (state != 0)
                {
                    const double start = fr[(size_t) startIndex].first, end = f;
                    const double center = std::sqrt (start * end);
                    Curve t (frTarget.begin() + startIndex, frTarget.begin() + i);
                    Curve s (fr.begin() + startIndex, fr.begin() + i);
                    const double gain = interp ({ center }, t)[0].second - interp ({ center }, s)[0].second;
                    const double q = center / (end - start);
                    if (center >= minFreq && center <= maxFreq)
                        candidates.push_back ({ "PK", center, q, gain });
                }
                startIndex = -1;
            }
            else
                startIndex = i;
            state = nextState;
        }
        return candidates;
    }

    double freqUnit (double freq)
    {
        if (freq < 100) return 1;
        if (freq < 1000) return 10;
        if (freq < 10000) return 100;
        return 1000;
    }

    std::vector<Filter> strip (const std::vector<Filter>& filters, const Config& cfg)
    {
        double minQ = cfg.optimizeQRange[0], maxQ = cfg.optimizeQRange[1];
        double minGain = cfg.optimizeGainRange[0], maxGain = cfg.optimizeGainRange[1];
        double minFreq = cfg.autoEQRange[0], maxFreq = cfg.autoEQRange[1];
        if (minFreq > maxFreq) std::swap (minFreq, maxFreq);
        auto allowed = [&] (const std::string& t) { return t == "PK" ? cfg.allowPK : t == "LSQ" ? cfg.allowLSQ : cfg.allowHSQ; };
        auto fallback = [&]() -> std::string { return cfg.allowPK ? "PK" : (cfg.allowLSQ ? "LSQ" : "HSQ"); };

        std::vector<Filter> out;
        for (auto& f : filters)
        {
            std::string t = f.type;
            if (t != "PK" && t != "LSQ" && t != "HSQ") t = "PK";
            if (! allowed (t)) t = fallback();
            const double fq = f.freq;
            double snapped;
            if (! std::isfinite (fq) || fq <= 0) snapped = minFreq;
            else snapped = std::floor (fq - std::fmod (fq, freqUnit (fq)));
            const double freq = std::min (std::max (snapped, minFreq), maxFreq);
            out.push_back ({ t, freq,
                             std::min (std::max (std::floor (f.q * 10) / 10, minQ), maxQ),
                             std::min (std::max (std::floor (f.gain * 10) / 10, minGain), maxGain) });
        }
        return out;
    }

    std::vector<Filter> without (const std::vector<Filter>& v, size_t skip)
    {
        std::vector<Filter> o;
        for (size_t k = 0; k < v.size(); ++k) if (k != skip) o.push_back (v[k]);
        return o;
    }

    std::vector<Filter> optimize (const Curve& fr, const Curve& frTarget, std::vector<Filter> filters, int iteration, int dir, const Config& cfg)
    {
        const double sr = cfg.defaultSampleRate;
        filters = strip (filters, cfg);
        const double minFreq = cfg.autoEQRange[0], maxFreq = cfg.autoEQRange[1];
        const double minQ = cfg.optimizeQRange[0], maxQ = cfg.optimizeQRange[1];
        const double minGain = cfg.optimizeGainRange[0], maxGain = cfg.optimizeGainRange[1];
        const auto& d = cfg.optimizeDeltas[(size_t) iteration];
        const int maxDF = (int) d[0], maxDQ = (int) d[1], maxDG = (int) d[2];
        const double stepDF = d[3], stepDQ = d[4], stepDG = d[5];
        const int n = (int) filters.size();
        const int begin = dir ? n - 1 : 0, end = dir ? -1 : n, step = dir ? -1 : 1;

        for (int i = begin; i != end; i += step)
        {
            const Filter f = filters[(size_t) i];
            const Curve fr1 = applyCfg (fr, without (filters, (size_t) i), sr);
            const Curve fr2 = applyCfg (fr1, { f }, sr);
            Filter bestFilter = f;
            double bestDistance = calcDistance (fr2, frTarget);

            auto testNewFilter = [&] (int df, int dq, int dg)
            {
                const double freq = f.freq + df * freqUnit (f.freq) * stepDF;
                const double q = f.q + dq * stepDQ;
                const double gain = f.gain + dg * stepDG;
                if (freq < minFreq || freq > maxFreq || q < minQ || q > maxQ || gain < minGain || gain > maxGain)
                    return false;
                Filter nf { f.type, freq, q, gain };
                const double nd = calcDistance (applyCfg (fr1, { nf }, sr), frTarget);
                if (nd < bestDistance)
                {
                    bestFilter = nf;
                    bestDistance = nd;
                    return true;
                }
                return false;
            };

            for (int df = -maxDF; df < maxDF; ++df)
                for (int dq = maxDQ - 1; dq >= -maxDQ; --dq)
                {
                    for (int dg = 1; dg < maxDG; ++dg)
                        if (! testNewFilter (df, dq, dg)) break;
                    for (int dg = -1; dg >= -maxDG; --dg)
                        if (! testNewFilter (df, dq, dg)) break;
                }
            filters[(size_t) i] = bestFilter;
        }

        if (! dir) return optimize (fr, frTarget, filters, iteration, 1, cfg);

        std::stable_sort (filters.begin(), filters.end(), [] (const Filter& a, const Filter& b) { return a.freq < b.freq; });
        for (size_t i = 0; i + 1 < filters.size();)
        {
            auto& f1 = filters[i];
            const auto& f2 = filters[i + 1];
            if (std::abs (f1.freq - f2.freq) <= freqUnit (f1.freq) && std::abs (f1.q - f2.q) <= 0.1)
            {
                f1.gain += f2.gain;
                filters.erase (filters.begin() + (long) i + 1);
            }
            else
                ++i;
        }
        double bestDistance = calcDistance (applyCfg (fr, filters, sr), frTarget);
        for (size_t i = 0; i < filters.size();)
        {
            if (std::abs (filters[i].gain) <= 0.1) { filters.erase (filters.begin() + (long) i); continue; }
            const double nd = calcDistance (applyCfg (fr, without (filters, i), sr), frTarget);
            if (nd < bestDistance) { filters.erase (filters.begin() + (long) i); bestDistance = nd; }
            else ++i;
        }
        return filters;
    }

    // ---- suavização (graphtool.js) ----
    struct SmoothParam
    {
        std::vector<std::vector<double>> G, ml;
        std::vector<double> md, d2;
    };

    double at (const std::vector<double>& v, long i) { return (i >= 0 && i < (long) v.size()) ? v[(size_t) i] : NaN; }

    SmoothParam smoothPrep (const std::vector<double>& h, const std::vector<double>& dv)
    {
        const size_t L = h.size();
        std::vector<double> rh (L);
        for (size_t i = 0; i < L; ++i) rh[i] = 1 / h[i];

        std::vector<std::vector<double>> G (3);
        for (size_t i = 0; i + 1 < L; ++i)
        {
            G[0].push_back (rh[i]);
            G[1].push_back (-(rh[i + 1] + rh[i]));
            G[2].push_back (rh[i + 1]);
        }
        std::vector<std::vector<double>> dG (3);
        for (size_t j = 0; j < 3; ++j)
            for (size_t i = 0; i < G[j].size(); ++i) dG[j].push_back (G[j][i] * dv[i + j]);
        std::vector<double> d2 (dv.size());
        for (size_t i = 0; i < dv.size(); ++i) d2[i] = dv[i] * dv[i];

        std::vector<double> h6 (L);
        for (size_t i = 0; i < L; ++i) h6[i] = h[i] / 6;
        std::vector<std::vector<double>> M (3);
        for (size_t i = 0; i + 1 < L; ++i) M[0].push_back (2 * (h6[i + 1] + h6[i]));
        for (size_t i = 1; i + 1 < L; ++i) M[1].push_back (h6[i]);
        for (size_t i = 3; i < L; ++i) M[2].push_back (0);

        for (size_t k = 0; k < 3; ++k)
            for (size_t i = 0; k + i < 3; ++i)
            {
                const auto& g = dG[k + i];
                const auto& row = dG[i];
                for (size_t j = 0; k + j < row.size(); ++j)
                {
                    const double a = row[k + j];
                    if (j < M[k].size()) M[k][j] += a * at (g, (long) j);
                }
            }

        SmoothParam p;
        p.G = G;
        p.d2 = d2;
        p.md.push_back (M[0][0]);
        p.ml = { { M[1][0] / M[0][0] }, { M[2][0] / M[0][0] } };
        for (size_t j = 1; j < M[0].size(); ++j)
        {
            const size_t n = p.ml.size();
            std::vector<double> pv;
            const size_t take = std::min (n, p.md.size());
            for (size_t i = 0; i < take; ++i)
                pv.push_back (p.md[p.md.size() - 1 - i] * at (p.ml[i], (long) j - 1 - (long) i));
            std::vector<double> a (3);
            for (size_t k = 0; k < 3; ++k)
            {
                double s = 0;
                const size_t lim = std::min (pv.size(), n - std::min (n, k));
                for (size_t i = 0; i < lim; ++i)
                    s += pv[i] * at (p.ml[k + i], (long) j - 1 - (long) i);
                a[k] = at (M[k], (long) j) - s;
            }
            p.md.push_back (a[0]);
            for (size_t jj = 0; jj < p.ml.size(); ++jj) p.ml[jj].push_back (a[jj + 1] / a[0]);
        }
        return p;
    }

    std::vector<double> smoothEval (const SmoothParam& p, const std::vector<double>& y)
    {
        const size_t n = p.G[0].size();
        std::vector<double> Gy (n, 0.0);
        for (size_t j = 0; j < 3; ++j)
            for (size_t i = 0; i < p.G[j].size(); ++i) Gy[i] += p.G[j][i] * y[i + j];
        for (size_t i = 0; i < n; ++i)
        {
            const double yi = Gy[i];
            for (size_t k = 0; k < p.ml.size(); ++k)
            {
                const size_t j = i + k + 1;
                if (j < n) Gy[j] -= p.ml[k][i] * yi;
            }
            Gy[i] /= p.md[i];
        }
        for (size_t i = n; i-- > 0;)
        {
            const double yi = Gy[i];
            for (size_t k = 0; k < p.ml.size(); ++k)
            {
                const long j = (long) i - (long) k - 1;
                if (j >= 0) Gy[(size_t) j] -= p.ml[k][(size_t) j] * yi;
            }
        }
        std::vector<double> u = y;
        for (size_t j = 0; j < 3; ++j)
            for (size_t i = 0; i < p.G[j].size(); ++i) u[i + j] -= p.G[j][i] * p.d2[i + j] * Gy[i];
        return u;
    }

    SmoothParam smoothParamFor (const std::vector<double>& fv, double level)
    {
        const size_t N = fv.size();
        std::vector<double> x (N), h (N - 1), dv (N);
        for (size_t i = 0; i < N; ++i) x[i] = std::log (fv[i]);
        for (size_t i = 0; i + 1 < N; ++i) h[i] = x[i + 1] - x[i];
        const double s = level * 0.01;
        for (size_t i = 0; i < N; ++i) dv[i] = s * std::pow (1.0 / 80, std::pow ((double) i / (double) N, 2));
        return smoothPrep (h, dv);
    }

    // ---- normalização ISO 226 ----
    const double isoF[]  = { 20, 25, 31.5, 40, 50, 63, 80, 100, 125, 160, 200, 250, 315, 400, 500, 630, 800, 1000, 1250, 1600, 2000, 2500, 3150, 4000, 5000, 6300, 8000, 10000, 12500 };
    const double isoAF[] = { 0.532, 0.506, 0.48, 0.455, 0.432, 0.409, 0.387, 0.367, 0.349, 0.33, 0.315, 0.301, 0.288, 0.276, 0.267, 0.259, 0.253, 0.25, 0.246, 0.244, 0.243, 0.243, 0.243, 0.242, 0.242, 0.245, 0.254, 0.271, 0.301 };
    const double isoLU[] = { -31.6, -27.2, -23, -19.1, -15.9, -13, -10.3, -8.1, -6.2, -4.5, -3.1, -2, -1.1, -0.4, 0, 0.3, 0.5, 0, -2.7, -4.1, -1, 1.7, 2.5, 1.2, -2.1, -7.1, -11.2, -10.7, -3.1 };
    const double isoTF[] = { 78.5, 68.7, 59.5, 51.1, 44, 37.5, 31.5, 26.5, 22.1, 17.9, 14.4, 11.4, 8.6, 6.2, 4.4, 3, 2.2, 2.4, 3.5, 1.7, -1.3, -4.2, -6, -5.4, -1.5, 6, 12.6, 13.9, 12.3 };
    const double freeFieldRaw[] = { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0.0725, 0.1, 0.1, 0.1, 0.1, 0.1, 0.1, 0.1, 0.1, 0.1, 0.1, 0.1, 0.1, 0.1, 0.1, 0.1, 0.1, 0.1, 0.1, 0.1, 0.1, 0.1, 0.1, 0.1, 0.1, 0.1, 0.1, 0.1, 0.1, 0.1, 0.1, 0.1, 0.1, 0.1, 0.1, 0.1, 0.1, 0.1, 0.1, 0.1, 0.1, 0.1, 0.1, 0.1, 0.1, 0.1, 0.1, 0.1, 0.1, 0.1, 0.1, 0.1, 0.1, 0.1, 0.1, 0.1, 0.1, 0.1, 0.1, 0.1, 0.1, 0.1, 0.1, 0.1, 0.1, 0.1, 0.1, 0.1, 0.1, 0.1, 0.1, 0.1, 0.1, 0.1, 0.1, 0.1, 0.1, 0.1, 0.1, 0.1, 0.1, 0.1, 0.1, 0.1, 0.1, 0.1, 0.1, 0.1, 0.0896, 0, 0, 0, 0, 0, 0.1, 0.1, 0.1, 0.1, 0.1, 0.1, 0.1, 0.1, 0.1, 0.1, 0.0967, 0, 0, 0, 0, 0, 0, 0, 0.0886, 0.1, 0.1, 0.1, 0.1, 0.1, 0.1, 0.1, 0.0656, 0, 0, 0, 0, 0, 0.024, 0.1, 0.1, 0.1, 0.1, 0.1, 0.1, 0.1, 0.1, 0.045, 0, 0, 0, 0, 0, 0, 0.029, 0.1, 0.1, 0.1, 0.1, 0.1, 0.1, 0.1, 0.1, 0.1, 0.1, 0.1, 0.1, 0.1524, 0.2, 0.2, 0.2386, 0.3395, 0.4, 0.437, 0.5, 0.5287, 0.6225, 0.7, 0.7063, 0.7962, 0.8, 0.8941, 0.9, 0.9863, 1, 1.0729, 1.1, 1.1544, 1.2, 1.2504, 1.3, 1.3, 1.3, 1.3, 1.3163, 1.4, 1.4, 1.4, 1.4, 1.4017, 1.4846, 1.5, 1.5, 1.5748, 1.6, 1.6, 1.653, 1.7, 1.7, 1.7487, 1.8, 1.8341, 1.9, 1.9, 1.9229, 2, 2, 2, 2.1, 2.1, 2.1897, 2.2, 2.2, 2.2674, 2.3, 2.3, 2.3567, 2.4, 2.4, 2.4446, 2.5, 2.5262, 2.6, 2.6234, 2.7149, 2.8, 2.8038, 2.9011, 2.9969, 3.0913, 3.1845, 3.2762, 3.3757, 3.4649, 3.5617, 3.657, 3.751, 3.8, 3.8432, 3.9332, 4, 4, 4, 4.0121, 4.1, 4.1, 4.1, 4.0079, 4, 4, 4, 4, 3.9334, 3.9, 3.9, 3.9, 3.8541, 3.8, 3.8, 3.768, 3.7, 3.6761, 3.6, 3.6, 3.5927, 3.5, 3.5, 3.5, 3.5, 3.5, 3.5761, 3.6, 3.6, 3.6604, 3.7, 3.7514, 3.8, 3.8, 3.8349, 3.9, 3.9218, 4.0199, 4.1123, 4.2076, 4.3016, 4.3985, 4.6816, 5.0515, 5.4222, 5.8036, 6.1097, 6.4656, 6.8461, 7.3316, 7.9083, 8.4305, 8.9369, 9.5105, 10.0759, 10.6024, 11.0027, 11.4847, 12.0482, 12.5152, 12.8994, 13.2776, 13.7381, 14.1303, 14.5168, 14.8858, 15.273, 15.6547, 15.9731, 16.2596, 16.542, 16.7857, 17.0111, 17.2325, 17.3532, 17.522, 17.6, 17.6, 17.6, 17.6, 17.5044, 17.41, 17.3145, 17.2205, 17.1255, 17.0318, 16.9373, 16.784, 16.6459, 16.4536, 16.2578, 16.1234, 15.967, 15.8736, 15.7552, 15.566, 15.3879, 15.2881, 15.0958, 14.9064, 14.8099, 14.6287, 14.5201, 14.3477, 14.2307, 14.0709, 13.9399, 13.7916, 13.6514, 13.5552, 13.4604, 13.367, 13.2718, 13.1766, 13.0812, 12.9743, 12.7916, 12.6975, 12.602, 12.5078, 12.3247, 12.0547, 11.7686, 11.4154, 11.1009, 10.9385, 10.7344, 10.3998, 10.0163, 9.6382, 9.2957, 8.9799, 8.6248, 8.3404, 8.0424, 7.674, 7.3851, 7.0061, 6.5307, 6.1484, 5.7696, 5.4662, 5.1084, 4.7302, 4.3498, 3.971, 3.6455, 3.4075, 3.1343, 2.7917, 2.5376, 2.3484, 2.1585, 1.9849, 1.9107, 2, 2, 2, 2.0894, 2.1844, 2.2787, 2.374, 2.6057, 2.8265, 3.0161, 3.2057, 3.3954, 3.5851, 3.8122, 4.0967, 4.354, 4.5651, 4.8509, 5.1459, 5.5259, 5.9041, 6.1881, 6.5643, 6.8561, 7.1418, 7.4251, 7.7093, 8.0593, 8.3192, 8.4541, 8.5493, 8.6437, 8.7, 8.7336, 8.8, 8.8, 8.8, 8.8, 8.7926, 8.7, 8.7, 8.6079, 8.5133, 8.5, 8.4237, 8.1863, 7.968, 7.7786, 7.4219, 6.948, 6.4299, 5.8212, 5.1563, 4.4634, 3.7042, 2.8897, 1.9005, 1.2368, 0.5651, -0.2856, -0.8593, -2.9 };
    constexpr int isoN = 29;

    struct NormPar { double a, k, c; };

    void initNormalize (const std::vector<double>& fv, std::vector<NormPar>& par, std::vector<double>& ff)
    {
        par.clear(); ff.clear();
        int i = 0;
        for (double f : fv)
        {
            if (i < isoN && f >= isoF[i]) ++i;
            const int i0 = std::max (0, i - 1), i1 = std::min (i, isoN - 1);
            auto g = [&] (const double* v)
            {
                if (i0 == i1) return v[i0];
                const double l0 = std::log (isoF[i0]), l1 = std::log (isoF[i1]), l2 = std::log (f);
                const double l = (l2 - l0) / (l1 - l0);
                return v[i0] + l * (v[i1] - v[i0]);
            };
            const double a = g (isoAF);
            const double m = a * (std::log10 (4.0) - 10 + g (isoLU) / 10);
            const double k = (0.005076 / std::pow (10, m)) - std::pow (10, a * g (isoTF) / 10);
            const double c = std::pow (10, 9.4 + 4 * m) / (double) fv.size();
            par.push_back ({ a, k, c });
            const int ffi = (int) std::floor (0.5 + 48 * std::log2 (f / 19.4806));
            ff.push_back (freeFieldRaw[std::max (0, std::min (479, ffi))] - 7);
        }
    }
}

const std::vector<double>& fValues()
{
    static const std::vector<double> f = []
    {
        std::vector<double> v { 20 };
        const double s = std::pow (2.0, 1.0 / 48);
        while (v.back() < 20000) v.push_back (v.back() * s);
        return v;
    }();
    return f;
}

Curve interp (const std::vector<double>& fv, const Curve& fr)
{
    Curve out;
    out.reserve (fv.size());
    size_t i = 0;
    for (double f : fv)
    {
        bool done = false;
        for (; fr.size() > 0 && i < fr.size() - 1; ++i)
        {
            const auto [f0, v0] = fr[i];
            const auto [f1, v1] = fr[i + 1];
            if (i == 0 && f < f0) { out.push_back ({ f, v0 }); done = true; break; }
            if (f >= f0 && f < f1) { out.push_back ({ f, v0 + (v1 - v0) * (f - f0) / (f1 - f0) }); done = true; break; }
        }
        if (! done) out.push_back ({ f, fr.empty() ? 0.0 : fr.back().second });
    }
    return out;
}

Curve tsvParse (const std::string& text)
{
    Curve c;
    std::istringstream in (text);
    std::string line;
    while (std::getline (in, line))
    {
        size_t a = line.find_first_not_of (" \t\r");
        if (a == std::string::npos || line[a] == '*') continue;
        for (auto& ch : line) if (ch == ',' || ch == '\t' || ch == '\r' || ch == ';') ch = ' ';
        const char* s = line.c_str() + a;
        char* e1 = nullptr;
        const double f = std::strtod (s, &e1);
        if (e1 == s) continue;
        char* e2 = nullptr;
        const double v = std::strtod (e1, &e2);
        if (e2 == e1 || std::isnan (f) || std::isnan (v)) continue;
        c.push_back ({ f, v });
    }
    return c;
}

std::vector<double> toGrid (const std::vector<Curve>& curves)
{
    const auto& fv = fValues();
    std::vector<std::vector<double>> on;
    for (auto c : curves)
    {
        c.erase (std::remove_if (c.begin(), c.end(), [] (auto& p) { return ! (p.first > 0); }), c.end());
        std::stable_sort (c.begin(), c.end(), [] (auto& a, auto& b) { return a.first < b.first; });
        auto g = interp (fv, c);
        std::vector<double> v;
        for (auto& p : g) v.push_back (p.second);
        on.push_back (v);
    }
    std::vector<double> out (fv.size(), 0.0);
    for (size_t i = 0; i < fv.size(); ++i)
    {
        double v;
        if (on.size() == 1) v = on[0][i];
        else
        {
            double s = 0;
            for (auto& c : on) s += std::pow (10, c[i] / 20);
            v = 20 * std::log10 (s / (double) on.size());
        }
        out[i] = std::round (v * 1000) / 1000;
    }
    return out;
}

std::vector<double> smooth (const std::vector<double>& y, double level)
{
    if (level == 0 || y.size() < 5) return y;
    static std::mutex m;
    static std::map<std::pair<size_t, double>, SmoothParam> cache;
    SmoothParam p;
    {
        std::lock_guard<std::mutex> lock (m);
        auto key = std::make_pair (y.size(), level);
        auto it = cache.find (key);
        if (it == cache.end())
        {
            std::vector<double> fv = fValues();
            if (fv.size() != y.size())
                return y;   // só usamos a grade padrão
            it = cache.emplace (key, smoothParamFor (fv, level)).first;
        }
        p = it->second;
    }
    return smoothEval (p, y);
}

double findOffset (const std::vector<double>& fr, double target)
{
    static std::mutex m;
    static std::vector<NormPar> par;
    static std::vector<double> ff;
    {
        std::lock_guard<std::mutex> lock (m);
        if (par.empty()) initNormalize (fValues(), par, ff);
    }
    if (fr.size() != par.size()) return 0;

    const double l10 = std::log (10.0) / 10;
    auto getStep = [&] (double o)
    {
        double v = 0, d = 0;
        for (size_t i = 0; i < par.size(); ++i)
        {
            const double a = par[i].a, k = par[i].k, c = par[i].c;
            double v0 = std::exp (l10 * (fr[i] + o - ff[i]));
            double ds = l10 * v0;
            double v1 = k + std::pow (v0, a);
            ds *= a * std::pow (v0, a - 1);
            v += c * std::pow (v1, 4);
            ds *= c * 4 * std::pow (v1, 3);
            d += ds;
        }
        return (std::log (v) - target * l10) * (v / d);
    };
    double x = 0, dx;
    int guard = 0;
    do
    {
        dx = getStep (x);
        x -= dx;
    } while (std::abs (dx) > 0.01 && ++guard < 200);
    return x;
}

Normalized normalize (const std::vector<double>& raw, const Normalize& nv)
{
    Normalized n;
    n.raw = raw;
    n.smoothed = smooth (raw, nv.smooth);
    if (! nv.byHz)
        n.offset = findOffset (n.smoothed, nv.db);
    else
    {
        const auto& fv = fValues();
        size_t i = 0;
        while (i < n.smoothed.size() - 1 && fv[i] <= nv.hz) ++i;
        n.offset = 60 - n.smoothed[i];
    }
    return n;
}

Curve apply (const Curve& fr, const std::vector<Filter>& filters, double sampleRate)
{
    return applyCfg (fr, filters, sampleRate);
}

double calcPreamp (const Curve& fr1, const Curve& fr2)
{
    double maxGain = -std::numeric_limits<double>::infinity();
    for (size_t i = 0; i < fr1.size(); ++i) maxGain = std::max (maxGain, fr2[i].second - fr1[i].second);
    return -maxGain;
}

std::vector<Filter> autoeq (const Curve& fr, const Curve& frTarget, int maxFilters, const Config& cfg)
{
    maxFilters = std::max (1, maxFilters);
    if (cfg.eqMaxBands > 0) maxFilters = std::max (1, std::min (maxFilters, cfg.eqMaxBands));
    const int firstBatchSize = std::max (maxFilters / 2 - 1, 1);

    auto byQ = [] (const Filter& a, const Filter& b) { return a.q < b.q; };
    auto byF = [] (const Filter& a, const Filter& b) { return a.freq < b.freq; };

    auto firstCandidates = searchCandidates (fr, frTarget, 1, cfg);
    std::vector<Filter> firstFilters;
    for (auto& c : firstCandidates) if (c.freq <= cfg.trebleStartFrom) firstFilters.push_back (c);
    std::stable_sort (firstFilters.begin(), firstFilters.end(), byQ);
    if ((int) firstFilters.size() > firstBatchSize) firstFilters.resize ((size_t) firstBatchSize);
    std::stable_sort (firstFilters.begin(), firstFilters.end(), byF);
    for (int i = 0; i < (int) cfg.optimizeDeltas.size(); ++i)
        firstFilters = optimize (fr, frTarget, firstFilters, i, 0, cfg);

    const Curve secondFR = applyCfg (fr, firstFilters, cfg.defaultSampleRate);
    const int secondBatchSize = maxFilters - (int) firstFilters.size();
    auto secondFilters = searchCandidates (secondFR, frTarget, 0.5, cfg);
    std::stable_sort (secondFilters.begin(), secondFilters.end(), byQ);
    secondFilters.resize ((size_t) std::max (0, std::min ((int) secondFilters.size(), secondBatchSize)));
    std::stable_sort (secondFilters.begin(), secondFilters.end(), byF);
    for (int i = 0; i < (int) cfg.optimizeDeltas.size(); ++i)
        secondFilters = optimize (secondFR, frTarget, secondFilters, i, 0, cfg);

    auto all = firstFilters;
    all.insert (all.end(), secondFilters.begin(), secondFilters.end());
    for (int i = 0; i < (int) cfg.optimizeDeltas.size(); ++i)
        all = optimize (fr, frTarget, all, i, 0, cfg);
    return strip (all, cfg);
}

const std::vector<int>& waveletFrequencies()
{
    static const std::vector<int> f = []
    {
        std::vector<int> v;
        const int n = (int) std::ceil (std::log (20000.0 / 20) / std::log (1.0563));
        for (int i = 0; i < n; ++i) v.push_back ((int) std::floor (20 * std::pow (1.0563, i)));
        std::sort (v.begin(), v.end());
        v.erase (std::unique (v.begin(), v.end()), v.end());
        return v;
    }();
    return f;
}

Curve asGraphicEq (const std::vector<Filter>& filters, double sampleRate)
{
    std::vector<double> rawFS;
    const int nRaw = (int) std::ceil (std::log (20000.0 / 20) / std::log (1.0072));
    for (int i = 0; i < nRaw; ++i) rawFS.push_back (20 * std::pow (1.0072, i));
    const auto gains = calcGains (rawFS, filtersToCoeffs (filters, sampleRate), sampleRate);
    const auto& fs = waveletFrequencies();

    Curve result;
    size_t i = 0;
    for (size_t j = 0; j < fs.size(); ++j)
    {
        const double freqTo = (j < fs.size() - 1) ? std::sqrt ((double) fs[j] * fs[j + 1]) : 20000;
        double sum = 0; int n = 0;
        for (; i < rawFS.size(); ++i)
        {
            if (rawFS[i] < freqTo) { sum += gains[i]; ++n; }
            else break;
        }
        result.push_back ({ (double) fs[j], n ? sum / n : NaN });
    }
    double maxGain = -std::numeric_limits<double>::infinity();
    for (auto& p : result) if (! std::isnan (p.second)) maxGain = std::max (maxGain, p.second);
    for (auto& p : result) p.second -= maxGain;
    return result;
}

} // namespace squig
