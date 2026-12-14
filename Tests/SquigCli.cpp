// Lê um caso gerado por squig_compare.js e imprime o resultado do motor C++ no mesmo formato.
#include "../Source/Squig.h"
#include <chrono>
#include <cstdio>
#include <fstream>
#include <sstream>

int main (int argc, char** argv)
{
    if (argc < 2) return 2;
    std::ifstream in (argv[1]);
    std::string l1, l2, l3;
    std::getline (in, l1); std::getline (in, l2); std::getline (in, l3);
    auto nums = [] (const std::string& s) { std::vector<double> v; std::istringstream is (s); double x; while (is >> x) v.push_back (x); return v; };
    auto fr = nums (l1), tg = nums (l2), p = nums (l3);
    squig::Normalize nv; nv.byHz = p[1] != 0; nv.db = p[2]; nv.hz = p[3]; nv.smooth = p[4];
    squig::Config cfg;
    cfg.autoEQRange[0] = p[5]; cfg.autoEQRange[1] = p[6];
    cfg.optimizeGainRange[0] = p[7]; cfg.optimizeGainRange[1] = p[8];
    cfg.optimizeQRange[0] = p[9]; cfg.optimizeQRange[1] = p[10];
    cfg.allowPK = p[11] != 0; cfg.allowLSQ = p[12] != 0; cfg.allowHSQ = p[13] != 0;

    auto a = squig::normalize (fr, nv), b = squig::normalize (tg, nv);
    const auto& fv = squig::fValues();
    squig::Curve c1, c2;
    for (size_t i = 0; i < fv.size(); ++i) { c1.push_back ({ fv[i], fr[i] + a.offset }); c2.push_back ({ fv[i], tg[i] + b.offset }); }
    auto t0 = std::chrono::steady_clock::now();
    auto fl = squig::autoeq (c1, c2, (int) p[0], cfg);
    auto ms = std::chrono::duration<double, std::milli> (std::chrono::steady_clock::now() - t0).count();
    std::printf ("offsets %.17g %.17g\nsmooth", a.offset, b.offset);
    for (double v : a.smoothed) std::printf (" %.17g", v);
    std::printf ("\npreamp %.17g\n", squig::calcPreamp (c1, squig::apply (c1, fl)));
    for (auto& f : fl) std::printf ("filter %s %.17g %.17g %.17g\n", f.type.c_str(), f.freq, f.q, f.gain);
    std::printf ("geq");
    for (auto& g : squig::asGraphicEq (fl)) std::printf (" %.17g", g.second);
    std::printf ("\n");
    std::fprintf (stderr, "%.0f ms (C++)\n", ms);
}
