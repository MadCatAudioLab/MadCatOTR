#include "Targets.h"
#include "I18n.h"

namespace targets
{

namespace
{
}

// targets.json inteiro (como o TGTS_ALL do MadCatEQ): os do grupo tjm são os IEMs da Tanchjim que só a pata libera.
static const std::vector<Target>& everything()
{
    static const std::vector<Target> list = []
    {
        std::vector<Target> out;
        const auto json = juce::JSON::parse (juce::String::fromUTF8 (BinaryData::targets_json, BinaryData::targets_jsonSize));
        if (auto* arr = json.getArray())
            for (auto& t : *arr)
            {
                Target x;
                x.group = t["g"].toString();
                x.name = t["n"].toString();
                if (auto* v = t["v"].getArray())
                    for (auto& d : *v) x.v.push_back ((double) d);
                if (x.v.size() == squig::fValues().size()) out.push_back (std::move (x));
            }
        return out;
    }();
    return list;
}

const std::vector<Target>& all()
{
    static const std::vector<Target> list = []
    {
        std::vector<Target> out;
        for (auto& t : everything()) if (t.group != "tjm") out.push_back (t);
        return out;
    }();
    return list;
}

const Target* find (const juce::String& group, const juce::String& name)
{
    for (auto& t : all())
        if (t.group == group && t.name == name) return &t;
    return nullptr;
}

// Bloco "crv" do MadCatEQ (Resources/iems.bin): gzip de [tamanho do índice (uint32)][índice JSON][curvas].
// Cada curva: 2ª diferença por ponto da grade (int8; -128 = vem um int32), passo H.s dB.
const std::vector<Target>& hidden()
{
    static const std::vector<Target> list = []
    {
        std::vector<Target> out;
        for (auto& t : everything()) if (t.group == "tjm") out.push_back (t);

        juce::MemoryInputStream src (BinaryData::iems_bin, BinaryData::iems_binSize, false);
        juce::GZIPDecompressorInputStream gz (&src, false, juce::GZIPDecompressorInputStream::gzipFormat);
        juce::MemoryBlock mb;
        gz.readIntoMemoryBlock (mb);
        const auto* u = static_cast<const juce::uint8*> (mb.getData());
        const size_t size = mb.getSize();
        if (size < 4) return out;
        auto rd32 = [&] (size_t p) { return (juce::int32) ((juce::uint32) u[p] | ((juce::uint32) u[p + 1] << 8) | ((juce::uint32) u[p + 2] << 16) | ((juce::uint32) u[p + 3] << 24)); };
        const size_t hl = (size_t) rd32 (0);
        if (4 + hl > size) return out;
        const auto H = juce::JSON::parse (juce::String::fromUTF8 ((const char*) u + 4, (int) hl));
        const int N = (int) H["n"];
        const double step = (double) H["s"];
        if (N != (int) squig::fValues().size()) return out;
        size_t p = 4 + hl;
        bool bad = false;
        auto next = [&]
        {
            std::vector<double> v ((size_t) N);
            juce::int64 a = 0, d = 0;
            for (int i = 0; i < N; ++i)
            {
                if (p >= size) { bad = true; break; }
                juce::int64 x = (juce::int8) u[p++];
                if (x == -128) { if (p + 4 > size) { bad = true; break; } x = rd32 (p); p += 4; }
                d += x; a += d;
                v[(size_t) i] = std::round ((double) a * step * 100.0) / 100.0;
            }
            return v;
        };
        auto add = [&] (const char* g, const juce::String& f, const juce::String& n)
        {
            Target t; t.group = g; t.folder = f; t.name = n; t.v = next();
            if (! bad) out.push_back (std::move (t));
        };
        auto names = [&] (const char* g)
        {
            if (auto* a = H[g].getArray()) for (auto& n : *a) add (g, {}, n.toString());
        };
        names ("crim");
        names ("mdm");
        if (auto* a = H["mdh"].getArray())   // [[marca, [nomes]], ...]
            for (auto& fl : *a)
                if (auto* l = fl[1].getArray())
                    for (auto& n : *l) add ("mdh", fl[0].toString(), n.toString());
        names ("c7m");
        names ("eam");
        names ("prm");
        return out;
    }();
    return list;
}

const Target* findById (const juce::String& id)
{
    for (auto& t : all()) if (t.id() == id) return &t;
    for (auto& t : hidden()) if (t.id() == id) return &t;
    return nullptr;
}

const std::vector<RawPreset>& raws()
{
    // Presets fixos do MadCatEQ (RAWP): [frequência, ganho, Q], todos PK.
    struct R { const char* g; const char* n; double p; std::vector<std::array<double, 3>> b; };
    static const std::vector<R> src = {
        // os 4 modos do botão das DACs KZ, emparelhados pela cor do LED (do MadCatEQ): 1 = KZ AM02, 2 = KZ M2 (e a KZ AM02 nova)
        { "kz", "Music Balanced 1", 0, {} },
        { "kz", "Music Balanced 2", 0, { { 400, 1, 2 }, { 6000, 1, 2 }, { 10000, 1, 3 } } },
        { "kz", "Bass Boost 1", -8, { { 15, -1, 3 }, { 50, 3, 2.2 }, { 100, -1.5, 3 }, { 4000, -1.5, 5 }, { 6000, 3, 2 } } },
        { "kz", "Bass Boost 2", -6, { { 30, -1, 2 }, { 100, 2, 2 }, { 300, 2, 2 }, { 3000, -1, 2 } } },
        { "kz", "Standard Gaming 1", -6, { { 27, -4, 1 }, { 4000, -2, 5 }, { 48, -4, 3 }, { 1900, 2, 1.2 }, { 6000, 1, 1.5 } } },
        { "kz", "Standard Gaming 2", -6, { { 30, -2, 1 }, { 200, 1, 2 }, { 400, 1, 2 }, { 2000, 1, 3 }, { 5000, 1, 2 } } },
        { "kz", "Immersive Gaming 1", -6, { { 27, -4, 1 }, { 4000, -3, 5 }, { 48, -4, 3 }, { 1900, 6, 1.2 }, { 6000, 1, 1.5 } } },
        { "kz", "Immersive Gaming 2", -6, { { 30, -3, 1 }, { 300, 2, 2 }, { 2000, 2, 2 }, { 5000, 2, 2 }, { 6000, 1, 2 } } },
        // KZ ACOUSTICS V1.1 (Windows), aba Earbuds (do MadCatEQ)
        { "kz", "Delta 1", -1.1, { { 99, 1, 2 }, { 3000, -2.5, 2 }, { 12000, -4.7, 2 }, { 6300, -4.7, 2 }, { 460, 1.1, 2 } } },
        { "kz", "Delta 2", -2, { { 100, 1.5, 2 }, { 3000, -2.6, 2 }, { 12000, -4.7, 2 }, { 7200, -4.7, 2 }, { 472, 2, 2 } } },
        { "kz", "Valorant 1", -2.1, { { 105, 2, 2 }, { 466, 2, 2 }, { 1200, 0, 2 }, { 8300, -2, 2 }, { 12200, -2, 2 } } },
        { "kz", "Valorant 2", -2.3, { { 271, 2, 2 }, { 575, 2.1, 2 }, { 3000, 1.5, 2 }, { 8500, -2.5, 2 }, { 12800, -2.5, 2 } } },
        { "kz", "CrossFire 1", -3.9, { { 48, 0, 2 }, { 1500, 0.4, 2 }, { 12200, -2, 2 }, { 4800, -5, 2 }, { 340, 3.9, 2 } } },
        { "kz", "CrossFire 2", -3.9, { { 51, 1, 2 }, { 1400, -2.2, 2 }, { 12900, -2.3, 2 }, { 4800, -5, 2 }, { 340, 3.9, 2 } } },
        { "kz", "CSGO 1", -2.5, { { 23, 0, 2 }, { 105, -5, 2 }, { 782, 2.5, 2 }, { 157, 0.1, 2 }, { 4400, -2.9, 2 } } },
        { "kz", "CSGO 2", -2.1, { { 23, 0, 2 }, { 103, -2, 2 }, { 1400, 2.2, 2 }, { 193, 0.8, 2 }, { 4400, -4, 2 } } },
        { "kz", "Game for Peace", -2.1, { { 228, 2, 2 }, { 842, 2, 2 }, { 3100, 2, 2 }, { 6000, -1.3, 2 }, { 11600, -1.3, 2 } } },
        { "kz", "PUBG", -3.9, { { 34, 0, 2 }, { 400, 2.7, 2 }, { 1000, 3.7, 2 }, { 4500, -2.7, 2 }, { 20000, -0.2, 2 } } },
        { "kz", "APEX", -0.7, { { 99, 0, 2 }, { 3000, 0.7, 2 }, { 12300, -2.8, 2 }, { 6300, 0, 2 }, { 386, -2, 2 } } },
        { "fiio", "Vocal", -6, { { 40, -1.9, 1 }, { 180, -4.9, 0.6 }, { 600, 5, 0.7 }, { 2200, 6, 0.6 }, { 7000, -2.9, 1 } } },
        { "fiio", "Classical", -1, { { 230, -4.9, 1 }, { 80, 2.5, 1 }, { 2500, 2.5, 1 }, { 6000, -2.9, 1 } } },
        { "fiio", "Bass", -5, { { 32, 3, 1 }, { 64, 3.5, 1 }, { 100, 2.5, 1 }, { 2500, 2.5, 1 }, { 6000, -2.9, 1 } } },
        { "fiio", "Custom", 0, { { 29, 6, 0.7 }, { 81, 3.8, 0.7 }, { 600, -0.4, 0.7 }, { 7460, 5.1, 0.7 }, { 15660, 5.4, 0.7 } } },
    };
    static const std::vector<RawPreset> list = []
    {
        std::vector<RawPreset> out;
        for (auto& r : src)
        {
            RawPreset p;
            p.group = r.g;
            p.name = r.n;
            p.preset.name = r.n;
            p.preset.preamp = r.p;
            for (auto& b : r.b) p.preset.bands.push_back ({ eq::Type::PK, b[0], b[1], b[2], true });
            out.push_back (p);
        }
        return out;
    }();
    return list;
}

const std::vector<Brand>& brands()
{
    static const std::vector<Brand> list = {
        { "kz",   u8 ("Knowledge Zenith\xc2\xae"), {}, {} },
        { "tj",   u8 ("Tanchjim\xc2\xae"), { { "dev", "Device" }, { "game", "Game EQ" }, { "iem", "Targets" } }, { { "tjm", "IEMs" } } },
        { "md",   u8 ("Moondrop\xc2\xae"), { { "mdt", "Targets" } }, { { "mdm", "IEMs" }, { "mdh", "HuiHiFi" } } },
        { "fiio", u8 ("FiiO\xc2\xae"), {}, {} },
        { "cri",  u8 ("Crinacle\xc2\xae 5128"), {}, { { "crim", "IEMs" } } },
        { "cri7", u8 ("Crinacle\xc2\xae 711"), {}, { { "c7m", "IEMs" } } },
        { "epz",  u8 ("EPZ\xc2\xae"), { { "epzm", "Music" }, { "epzg", "Game" } }, {} },
        { "prc",  u8 ("Practiphile\xc2\xae 711"), {}, { { "prm", "IEMs" } } },
        { "sr",   u8 ("Super Review\xc2\xae 711"), {}, {} },
        { "ank",  u8 ("Ankramutt\xc2\xae 711"), {}, {} },
        { "ea",   u8 ("EarphoneArchive\xc2\xae 5128"), {}, { { "eam", "IEMs" } } },
    };
    return list;
}

juce::String groupLabel (const juce::String& g)
{
    for (auto& b : brands())
    {
        if (b.id == g) return b.label;
        for (auto& s : b.subs)
            if (s.group == g) return b.label + " " + s.label;
        for (auto& s : b.hidden)
            if (s.group == g) return b.label + " " + s.label;
    }
    return g;
}

Nv nvDefault()
{
    Nv n;
    n.y = 40;
    n.n.byHz = false; n.n.db = 60; n.n.hz = 800; n.n.smooth = 5;
    return n;
}

Nv nvForGroup (const juce::String& g)
{
    Nv n = nvDefault();
    if (g == "prc" || g == "prm" || g == "sr") n.n.hz = 500;   // prm: IEMs do Practiphile (mesmo squig.link)
    if (g == "ank") { n.n.byHz = true; n.n.hz = 1000; n.n.smooth = 10; }
    return n;
}

const std::vector<EzArea>& easyEq()
{
    static const std::vector<EzArea> list = {
        { "subs", "Subs", {
            { "deep", "Profundo", "ank", "Bassy Warm", "cri", "Harman IE 2019" },
            { "flat", "Plano", "prc", "Crinacle", "cri", "5128 DF" } } },
        { "bass", "Grave", {
            { "lean", "Enxuto", "prc", "Crinacle", "cri", "PopAvg DF JM-1" },
            { "regular", "Regular", "ank", "Bass Boosted Neutral", "cri", "IEF Preference 2025" },
            { "heavy", "Pesado", "prc", "Harman", "cri", "Harman 2025 MoA Average" } } },
        { "mid", u8 ("M\xc3\xa9" "dios"), {
            { "warm", "Quente", "ank", u8 ("\xe2\x88\x86 JM-1 for 711 - 10dB Tilt"), "cri", "LMG 0.6" },
            { "clean", "Limpo", "ank", "Neutral", "cri", "5128 DF" } } },
        { "voc", "Vozes", {
            { "clear", "Claras", "prc", "Etymotic", "cri", "PopAvg DF Headphones.com" },
            { "recessed", "Recuadas", "ank", "Bassy Warm", "cri", "Harman 2025 MoA Average" },
            { "texturized", "Texturizadas", "prc", "Sonarworks", "cri", "SoundGuys" } } },
    };
    return list;
}

} // namespace targets
