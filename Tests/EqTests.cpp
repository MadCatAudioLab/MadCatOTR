// Testes do núcleo do EQ (sem JUCE). Saída: "OK" ou a lista de falhas.
// Com o argumento --dump, imprime as respostas para conferência externa (Tests/check_apo.py).
#include "../Source/EqCore.h"
#include "../Source/FrCurve.h"
#include "../Source/EasyFit.h"
#include "../Source/Squig.h"
#include "../Source/MicInfo.h"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>

static int failures = 0;
#define CHECK(cond) do { if (! (cond)) { ++failures; std::printf ("FALHOU %s:%d  %s\n", __FILE__, __LINE__, #cond); } } while (0)
static bool near (double a, double b, double tol) { return std::abs (a - b) <= tol; }

static std::vector<eq::Band> sampleBands()
{
    using eq::Type;
    return {
        { Type::PK,  100,   6.0,  1.41, true },
        { Type::PK,  3000, -4.5,  3.0,  true },
        { Type::LSC, 105,   5.5,  0.7,  true },
        { Type::HSC, 10000,-3.0,  0.7,  true },
        { Type::LS,  200,   4.0,  0.9,  true },
        { Type::HS,  6000, -6.0,  0.707,true },
        { Type::LP,  16000, 0.0,  0.707,true },
        { Type::HP,  25,    0.0,  0.5,  true },
        { Type::NO,  1000,  0.0,  5.0,  true },
        { Type::BP,  1000,  0.0,  1.0,  true },
    };
}

int main (int argc, char** argv)
{
    if (argc > 1 && std::strcmp (argv[1], "--dump") == 0)
    {
        for (double fs : { 44100.0, 48000.0, 96000.0 })
            for (const auto& b : sampleBands())
                for (double f : eq::logGrid (40, 20, 20000))
                    std::printf ("%s %.17g %.17g %.17g %.17g %.17g %.17g\n", eq::typeName (b.type), b.fc, b.gain, b.q, fs, f,
                                 eq::magnitudeDb (eq::coefsFor (b, fs), f, fs));
        return 0;
    }

    // PK: ganho exato no centro, 0 dB longe
    {
        eq::Band b { eq::Type::PK, 1000, 6, 1, true };
        CHECK (near (eq::magnitudeDb (eq::coefsFor (b, 48000), 1000, 48000), 6.0, 1e-9));
        CHECK (near (eq::magnitudeDb (eq::coefsFor (b, 48000), 20, 48000), 0.0, 0.01));
    }
    // LSC: metade do ganho na frequência central; ganho cheio no grave
    {
        eq::Band b { eq::Type::LSC, 200, 8, 0.707, true };
        CHECK (near (eq::magnitudeDb (eq::coefsFor (b, 48000), 200, 48000), 4.0, 1e-6));
        CHECK (near (eq::magnitudeDb (eq::coefsFor (b, 48000), 10, 48000), 8.0, 0.05));
    }
    // LP: -3 dB no corte com Q 0,707
    {
        eq::Band b { eq::Type::LP, 1000, 0, 0.70710678, true };
        CHECK (near (eq::magnitudeDb (eq::coefsFor (b, 48000), 1000, 48000), -3.0103, 1e-3));
    }
    // banda desligada não conta
    {
        std::vector<eq::Band> v { { eq::Type::PK, 1000, 6, 1, false } };
        CHECK (near (eq::responseDb (v, 1000, 48000), 0.0, 1e-12));
    }
    // preamp automático cobre o pico
    {
        std::vector<eq::Band> v { { eq::Type::PK, 100, 6, 1, true }, { eq::Type::PK, 120, 3, 1, true } };
        eq::Preset pr; pr.bands = v;
        const double p = eq::autoPreamp (pr, 48000);
        CHECK (p < -6.0 && p > -10.0);
        CHECK (eq::peakDb (pr, 48000) + p <= 1e-9);
    }

    // ---- leitura do formato AutoEQ / Squiglink / APO ----
    {
        const char* autoeq =
            "Preamp: -6.4 dB\n"
            "Filter 1: ON LSC Fc 105 Hz Gain 5.5 dB Q 0.70\n"
            "Filter 2: ON PK Fc 2,5 Hz Gain -1,2 dB Q 1.41\n"   // vírgula decimal
            "Filter 3: OFF PK Fc 4000 Hz Gain 3 dB Q 2\n"
            "Filter 4: ON HSC Fc 10000 Hz Gain -2.1 dB Q 0.70\n"
            "Filter: ON LP Fc 18000 Hz\n"
            "Filter 6: ON LS Fc 300 Hz Gain 4 dB\n"
            "Filter 7: ON HS 6dB Fc 8000 Hz Gain -3 dB\n"
            "Filter 8: ON PK Fc 1000 Hz Gain 3 dB BW Oct 1\n"
            "Filter 9: ON PK Fc 1000 Hz Gain 3 dB\n"             // sem Q: ignorado
            "GraphicEQ: 20 0; 100 1\n"
            "Channel: L\n";
        auto r = eq::parseApo (autoeq);
        CHECK (r.hasPreamp);
        CHECK (near (r.preset.preamp, -6.4, 1e-12));
        CHECK (r.preset.bands.size() == 8);
        if (r.preset.bands.size() == 8)
        {
            auto& b = r.preset.bands;
            CHECK (b[0].type == eq::Type::LSC && b[0].fc == 105 && b[0].gain == 5.5 && b[0].q == 0.7);
            CHECK (near (b[1].fc, 2.5, 1e-12) && near (b[1].gain, -1.2, 1e-12));
            CHECK (! b[2].enabled);
            CHECK (b[4].type == eq::Type::LP && near (b[4].q, 0.70710678, 1e-6));
            CHECK (b[5].type == eq::Type::LS && b[5].q > 0.5 && b[5].q < 0.8);   // S 0,9 em Q
            CHECK (b[6].type == eq::Type::HS);
            CHECK (near (b[7].q, 1.41, 0.02));                                  // 1 oitava ~ Q 1,41
        }
        CHECK (r.ignoredLines == 1);
        CHECK (r.preset.graphic.size() == 2);
        CHECK (r.warnings.size() >= 2);

        // ida e volta pelo texto do APO
        auto again = eq::parseApo (eq::toApo (r.preset));
        CHECK (again.preset.bands.size() == r.preset.bands.size());
        for (size_t i = 0; i < std::min (again.preset.bands.size(), r.preset.bands.size()); ++i)
            for (double f : eq::logGrid (60))
                CHECK (near (eq::magnitudeDb (eq::coefsFor (again.preset.bands[i], 48000), f, 48000),
                             eq::magnitudeDb (eq::coefsFor (r.preset.bands[i], 48000), f, 48000), 1e-3));
    }

    // ---- FR ----
    {
        auto c = eq::parseFr ("frequency,raw\n20,70\n1000,80\n20000,60\n", "fone");
        CHECK (c.points.size() == 3);
        CHECK (near (c.at (1000), 80, 1e-12));
        auto n = eq::normalizeAt (c, 1000);
        CHECK (near (n.at (1000), 0, 1e-12));
        auto a = eq::averageFr ({ c, eq::normalizeAt (c, 1000, 80) }, "m");
        CHECK (near (a.at (1000), 80, 1e-9));
    }

    // ---- taxa do microfone no registro do Windows ----
    {
        const unsigned char blob[] = { 0x41,0,0,0, 1,0,0,0, 40,0,0,0, 0xfe,0xff, 2,0, 0x80,0xbb,0,0, 0,0xee,2,0, 4,0, 16,0, 22,0, 16,0 };
        CHECK (madcatRateFromFormat (blob, sizeof (blob)) == 48000);            // com cabeçalho e tamanho
        CHECK (madcatRateFromFormat (blob + 4, sizeof (blob) - 4) == 48000);
        CHECK (madcatRateFromFormat (blob + 12, sizeof (blob) - 12) == 48000);  // só o WAVEFORMATEX
        CHECK (madcatRateFromFormat (blob, 10) == 0);
    }

    // ---- EasyEQ por região ----
    {
        const auto& fv = squig::fValues();
        for (double f : fv)
            if (f <= 6500)
            {
                double w = 0;
                for (int a = 0; a < easyfit::numAreas; ++a) w += easyfit::weight (a, f);
                CHECK (near (w, 1.0, 1e-9));   // as emendas se completam
            }

        auto bump = [] (double f, double c, double w, double g) { const double x = std::log2 (f / c) / w; return g * std::exp (-x * x); };
        std::vector<double> fr, tg;
        for (double f : fv)
        {
            fr.push_back (60 + bump (f, 120, 1.3, 6) + bump (f, 900, 0.8, -3) + bump (f, 4200, 0.2, -4));
            tg.push_back (90 + bump (f, 30, 1.5, 7) + bump (f, 2800, 0.7, 9));
        }
        std::vector<double> sum = fr, want = fr;
        for (int a = 0; a < easyfit::numAreas; ++a)
        {
            const auto g = easyfit::goal (fr, tg, a);
            CHECK (g.size() == fv.size());
            if (g.size() != fv.size()) break;
            const auto b = easyfit::fit (fr, g);
            CHECK (! b.empty());
            double leak = 0;
            for (size_t i = 0; i < fv.size(); ++i)
            {
                const double r = eq::responseDb (b, fv[i], 48000);
                sum[i] += r;
                want[i] += g[i] - fr[i];
                if (easyfit::weight (a, fv[i]) == 0) leak = std::max (leak, std::abs (r));
            }
            CHECK (leak < 1.0);                // quase não mexe fora da região
        }
        double e = 0; int n = 0;
        for (size_t i = 0; i < fv.size(); ++i) if (fv[i] <= 8000) { e += (sum[i] - want[i]) * (sum[i] - want[i]); ++n; }
        CHECK (std::sqrt (e / n) < 0.35);      // as 4 somadas chegam ao alvo
        CHECK (easyfit::fit (fr, fr).empty()); // nada a corrigir
    }

    if (failures == 0) std::printf ("OK\n");
    return failures == 0 ? 0 : 1;
}
