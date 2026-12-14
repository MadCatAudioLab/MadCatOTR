#include "Targets.h"
#include "I18n.h"

namespace targets
{

namespace
{
}

const std::vector<Target>& all()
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

const Target* find (const juce::String& group, const juce::String& name)
{
    for (auto& t : all())
        if (t.group == group && t.name == name) return &t;
    return nullptr;
}

const std::vector<RawPreset>& raws()
{
    // Presets fixos do MadCatEQ (RAWP): [frequência, ganho, Q], todos PK.
    struct R { const char* g; const char* n; double p; std::vector<std::array<double, 3>> b; };
    static const std::vector<R> src = {
        { "kz", "Music Balanced", 0, {} },
        { "kz", "Bass Boost", -8, { { 15, -1, 3 }, { 50, 3, 2.2 }, { 100, -1.5, 3 }, { 4000, -1.5, 5 }, { 6000, 3, 2 } } },
        { "kz", "Standard Gaming", -6, { { 27, -4, 1 }, { 4000, -2, 5 }, { 48, -4, 3 }, { 1900, 2, 1.2 }, { 6000, 1, 1.5 } } },
        { "kz", "Immersive Gaming", -6, { { 27, -4, 1 }, { 4000, -3, 5 }, { 48, -4, 3 }, { 1900, 6, 1.2 }, { 6000, 1, 1.5 } } },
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
        { "kz",   u8 ("Knowledge Zenith\xc2\xae"), {} },
        { "tj",   u8 ("Tanchjim\xc2\xae"), { { "dev", "Device" }, { "game", "Game EQ" }, { "iem", "Targets" } } },
        { "fiio", u8 ("FiiO\xc2\xae"), {} },
        { "cri",  u8 ("Crinacle\xc2\xae 5128"), {} },
        { "cri7", u8 ("Crinacle\xc2\xae 711"), {} },
        { "epz",  u8 ("EPZ\xc2\xae"), { { "epzm", "Music" }, { "epzg", "Game" } } },
        { "prc",  u8 ("Practiphile\xc2\xae 711"), {} },
        { "sr",   u8 ("Super Review\xc2\xae 711"), {} },
        { "ank",  u8 ("Ankramutt\xc2\xae 711"), {} },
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
    if (g == "prc" || g == "sr") n.n.hz = 500;
    if (g == "ank") { n.n.byHz = true; n.n.hz = 1000; n.n.smooth = 10; }
    return n;
}

const std::vector<EzArea>& easyEq()
{
    static const std::vector<EzArea> list = {
        { "subs", "Subs", {
            { "deep", "Profundo", "ank", "Bassy Warm", "cri", "Harman IE 2019", 20, 100 },
            { "flat", "Plano", "prc", "Crinacle", "cri", "5128 DF", 20, 150 } } },
        { "bass", "Grave", {
            { "lean", "Enxuto", "prc", "Crinacle", "cri", "PopAvg DF JM-1", 20, "norm" },
            { "regular", "Regular", "ank", "Bass Boosted Neutral", "cri", "IEF Preference 2025", 20, "norm" },
            { "heavy", "Pesado", "prc", "Harman", "cri", "Harman 2025 MoA Average", 20, 250 } } },
        { "mid", u8 ("M\xc3\xa9" "dios"), {
            { "warm", "Quente", "ank", u8 ("\xe2\x88\x86 JM-1 for 711 - 10dB Tilt"), "cri", "LMG 0.6", 150, 2000 },
            { "clean", "Limpo", "ank", "Neutral", "cri", "5128 DF", 100, 3000 } } },
        { "voc", "Vozes", {
            { "clear", "Claras", "prc", "Etymotic", "cri", "PopAvg DF Headphones.com", "norm", 8000 },
            { "recessed", "Recuadas", "ank", "Bassy Warm", "cri", "Harman 2025 MoA Average", 250, 6000 },
            { "texturized", "Texturizadas", "prc", "Sonarworks", "cri", "SoundGuys", "norm", 8000 } } },
    };
    return list;
}

} // namespace targets
