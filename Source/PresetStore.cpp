#include "PresetStore.h"
#include "I18n.h"

namespace store
{

juce::File stateFile()
{
    return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
               .getChildFile ("MadCatOTR").getChildFile ("state.json");
}

juce::var bandToVar (const eq::Band& b)
{
    auto* o = new juce::DynamicObject();
    o->setProperty ("type", juce::String (eq::typeName (b.type)));
    o->setProperty ("fc", b.fc);
    o->setProperty ("gain", b.gain);
    o->setProperty ("q", b.q);
    o->setProperty ("on", b.enabled);
    if (b.easy != 0) o->setProperty ("easy", b.easy);
    return juce::var (o);
}

eq::Band bandFromVar (const juce::var& v)
{
    eq::Band b;
    if (auto t = eq::typeFromName (v.getProperty ("type", "PK").toString().toStdString())) b.type = *t;
    b.fc = juce::jlimit (1.0, 100000.0, (double) v.getProperty ("fc", 1000.0));
    b.gain = juce::jlimit (-40.0, 40.0, (double) v.getProperty ("gain", 0.0));
    b.q = juce::jlimit (0.01, 100.0, (double) v.getProperty ("q", 0.707));
    b.enabled = (bool) v.getProperty ("on", true);
    b.easy = easyeq::validTag ((int) v.getProperty ("easy", 0));
    return b;
}

juce::var presetToVar (const eq::Preset& p)
{
    auto* o = new juce::DynamicObject();
    o->setProperty ("name", juce::String (juce::CharPointer_UTF8 (p.name.c_str())));
    o->setProperty ("preamp", p.preamp);
    juce::Array<juce::var> bands;
    for (auto& b : p.bands) bands.add (bandToVar (b));
    o->setProperty ("bands", bands);
    if (! p.graphic.empty())
    {
        juce::Array<juce::var> g;
        for (auto& [f, db] : p.graphic) g.add (juce::Array<juce::var> { f, db });
        o->setProperty ("graphic", g);
    }
    return juce::var (o);
}

eq::Preset presetFromVar (const juce::var& v)
{
    eq::Preset p;
    p.name = v.getProperty ("name", "Preset").toString().toStdString();
    p.preamp = juce::jlimit (-60.0, 20.0, (double) v.getProperty ("preamp", 0.0));
    if (auto* arr = v.getProperty ("bands", {}).getArray())
        for (auto& b : *arr) p.bands.push_back (bandFromVar (b));
    if (auto* g = v.getProperty ("graphic", {}).getArray())
        for (auto& x : *g)
            if (x.size() == 2) p.graphic.emplace_back ((double) x[0], (double) x[1]);
    return p;
}

std::vector<StoredPreset> builtIns()
{
    StoredPreset flat;
    flat.id = "builtin:flat";
    flat.builtIn = true;
    flat.preset.name = "Flat";
    const double f[] = { 60, 250, 1000, 4000, 12000 };
    for (double fc : f) flat.preset.bands.push_back ({ eq::Type::PK, fc, 0.0, 0.707, true });
    return { flat };
}

juce::String newId()
{
    return "u" + juce::String::toHexString (juce::Time::currentTimeMillis())
               + juce::String::toHexString (juce::Random::getSystemRandom().nextInt (0xffff));
}

AppState load()
{
    const auto f = stateFile();
    return fromVar (f.existsAsFile() ? juce::JSON::parse (f) : juce::var());
}

AppState fromVar (const juce::var& v)
{
    AppState s;
    s.work = builtIns().front().preset;
    s.selectedId = builtIns().front().id;
    if (! v.isObject()) return s;

    if (v.hasProperty ("work")) s.work = presetFromVar (v["work"]);
    s.selectedId = v.getProperty ("selected", s.selectedId).toString();
    s.eqOn = (bool) v.getProperty ("eqOn", true);
    s.graphRate = juce::jlimit (8000.0, 768000.0, (double) v.getProperty ("graphRate", 48000.0));
    s.theme = v.getProperty ("theme", "system").toString();
    s.lang = v.getProperty ("lang", "").toString();
    s.phoneImg = v.getProperty ("phoneImg", "").toString();
    auto grid = [] (const juce::var& g)
    {
        std::vector<double> out;
        if (auto* a = g.getArray()) for (auto& x : *a) out.push_back ((double) x);
        if (out.size() != squig::fValues().size()) out.clear();
        return out;
    };
    s.fr.name = v["frName"].toString();
    s.fr.grid = grid (v["frGrid"]);
    s.tgName = v["tgName"].toString();
    s.tgId = v["tgId"].toString();
    s.tgGrid = grid (v["tgGrid"]);
    s.aqPresets = AqConstraints::fromVar (v["aqPresets"], AqConstraints::presetsDefault());
    s.aqManual = AqConstraints::fromVar (v["aqManual"], AqConstraints::squigDefault());
    s.aqManualMode = v.getProperty ("aqManualMode", "def").toString();
    s.nvo = NvOverride::fromVar (v["nvo"]);
    s.ez5128 = (bool) v.getProperty ("ez5128", false);
    s.ezAdd = (bool) v.getProperty ("ezAdd", false);
    s.ezBaseName = v["ezBaseName"].toString();
    s.ezCacheSig = v["ezCacheSig"].toString();
    if (auto* o = v["ezCache"].getDynamicObject())
        for (auto& p : o->getProperties())
        {
            auto& list = s.ezCache[p.name.toString()];
            if (auto* a = p.value.getArray()) for (auto& b : *a) list.push_back (bandFromVar (b));
        }
    s.roomId = v.getProperty ("roomId", "").toString();
    s.roomAmount = juce::jlimit (0.0, 1.0, (double) v.getProperty ("roomAmount", 0.7));
    s.roomOn = (bool) v.getProperty ("roomOn", true);
    s.updMode = v.getProperty ("updMode", "auto").toString();
    s.updLast = (juce::int64) v.getProperty ("updLast", 0);
    s.mad = (bool) v.getProperty ("mad", false);
    if (auto* a = v["outBinds"].getArray())
        for (auto& x : *a)
        {
            OutBind b;
            b.key = x["key"].toString();
            b.name = x["name"].toString();
            b.presetId = x["preset"].toString();
            b.off = (bool) x.getProperty ("off", false);
            b.preset = presetFromVar (x["eq"]);
            if (b.key.isNotEmpty()) s.outBinds.push_back (b);
        }
    s.outKey = v["outKey"].toString();
    if (v["outStash"].isObject())
    {
        StoredPreset sp;
        sp.id = v["outStash"]["id"].toString();
        sp.preset = presetFromVar (v["outStash"]);
        s.outStash = sp;
    }
    s.tab = v.getProperty ("tab", "bands").toString();
    if (auto* a = v["irs"].getArray()) for (auto& x : *a) s.irs.push_back (IrItem::fromVar (x));
    if (auto* a = v["openGroups"].getArray()) { s.openGroups.clear(); for (auto& x : *a) s.openGroups.add (x.toString()); }
    s.tgCacheSig = v["tgCacheSig"].toString();
    if (auto* o = v["tgCache"].getDynamicObject())
        for (auto& p : o->getProperties()) s.tgCache[p.name.toString()] = presetFromVar (p.value);

    if (auto* arr = v.getProperty ("presets", {}).getArray())
        for (auto& p : *arr)
        {
            StoredPreset sp;
            sp.id = p.getProperty ("id", newId()).toString();
            sp.preset = presetFromVar (p);
            s.presets.push_back (sp);
        }
    return s;
}

juce::var toVar (const AppState& s)
{
    auto* o = new juce::DynamicObject();
    o->setProperty ("version", 1);
    o->setProperty ("work", presetToVar (s.work));
    o->setProperty ("selected", s.selectedId);
    o->setProperty ("eqOn", s.eqOn);
    o->setProperty ("graphRate", s.graphRate);
    o->setProperty ("theme", s.theme);
    o->setProperty ("lang", s.lang);
    o->setProperty ("phoneImg", s.phoneImg);
    auto grid = [] (const std::vector<double>& g) { juce::Array<juce::var> a; for (double d : g) a.add (std::round (d * 1000.0) / 1000.0); return a; };
    o->setProperty ("frName", s.fr.name);
    o->setProperty ("frGrid", grid (s.fr.grid));
    o->setProperty ("tgName", s.tgName);
    o->setProperty ("tgId", s.tgId);
    o->setProperty ("tgGrid", s.tgId.isEmpty() ? grid (s.tgGrid) : juce::Array<juce::var>());
    o->setProperty ("aqPresets", s.aqPresets.toVar());
    o->setProperty ("aqManual", s.aqManual.toVar());
    o->setProperty ("aqManualMode", s.aqManualMode);
    o->setProperty ("nvo", s.nvo.toVar());
    o->setProperty ("ez5128", s.ez5128);
    o->setProperty ("ezAdd", s.ezAdd);
    o->setProperty ("ezBaseName", s.ezBaseName);
    o->setProperty ("ezCacheSig", s.ezCacheSig);
    auto* ez = new juce::DynamicObject();
    for (auto& [key, list] : s.ezCache)
    {
        juce::Array<juce::var> arr;
        for (auto& b : list) arr.add (bandToVar (b));
        ez->setProperty (key, arr);
    }
    o->setProperty ("ezCache", juce::var (ez));
    o->setProperty ("roomId", s.roomId);
    o->setProperty ("roomAmount", s.roomAmount);
    o->setProperty ("roomOn", s.roomOn);
    o->setProperty ("updMode", s.updMode);
    o->setProperty ("updLast", s.updLast);
    o->setProperty ("mad", s.mad);
    juce::Array<juce::var> binds;
    for (auto& b : s.outBinds)
    {
        auto* x = new juce::DynamicObject();
        x->setProperty ("key", b.key);
        x->setProperty ("name", b.name);
        x->setProperty ("preset", b.presetId);
        x->setProperty ("off", b.off);
        x->setProperty ("eq", presetToVar (b.preset));
        binds.add (juce::var (x));
    }
    o->setProperty ("outBinds", binds);
    o->setProperty ("outKey", s.outKey);
    if (s.outStash)
    {
        auto sv = presetToVar (s.outStash->preset);
        sv.getDynamicObject()->setProperty ("id", s.outStash->id);
        o->setProperty ("outStash", sv);
    }
    o->setProperty ("tab", s.tab);
    juce::Array<juce::var> irl;
    for (auto& i : s.irs) irl.add (i.toVar());
    o->setProperty ("irs", irl);
    juce::Array<juce::var> og;
    for (auto& g : s.openGroups) og.add (g);
    o->setProperty ("openGroups", og);
    o->setProperty ("tgCacheSig", s.tgCacheSig);
    auto* cache = new juce::DynamicObject();
    for (auto& [id, p] : s.tgCache) cache->setProperty (id, presetToVar (p));
    o->setProperty ("tgCache", juce::var (cache));

    juce::Array<juce::var> arr;
    for (auto& p : s.presets)
    {
        auto pv = presetToVar (p.preset);
        pv.getDynamicObject()->setProperty ("id", p.id);
        arr.add (pv);
    }
    o->setProperty ("presets", arr);
    return juce::var (o);
}

bool save (const AppState& s)
{
    const auto f = stateFile();
    f.getParentDirectory().createDirectory();
    juce::TemporaryFile tmp (f);
    if (! tmp.getFile().replaceWithText (juce::JSON::toString (toVar (s)), false, false, "\n")) return false;
    return tmp.overwriteTargetFileWithTemporary();
}

// Pacote do fone: o que é deste fone (FR, imagem, target, Auto EQ, presets calculados, Customs e o EQ atual).
// Fica de fora o que é do computador: tema, idioma, taxa, IRs (apontam para arquivos locais), sala e abas.
static const char* kPhoneKeys[] = { "work", "selected", "phoneImg", "frName", "frGrid", "tgName", "tgId", "tgGrid",
                                    "aqPresets", "aqManual", "aqManualMode", "nvo", "ez5128", "ezAdd",
                                    "ezBaseName", "ezCacheSig", "ezCache", "tgCacheSig", "tgCache", "presets" };

juce::String exportPhone (const AppState& s)
{
    const auto all = toVar (s);
    auto* o = new juce::DynamicObject();
    o->setProperty ("format", "madcatotr-phone");
    o->setProperty ("version", 1);
    o->setProperty ("app", juce::JUCEApplication::getInstance() != nullptr ? juce::JUCEApplication::getInstance()->getApplicationVersion() : juce::String());
    for (auto* k : kPhoneKeys) if (all.hasProperty (k)) o->setProperty (k, all[k]);
    return juce::JSON::toString (juce::var (o));
}

bool importPhone (AppState& s, const juce::String& json, juce::String& error)
{
    const auto v = juce::JSON::parse (json);
    if (! v.isObject() || v["format"].toString() != "madcatotr-phone")
    {
        error = u8 ("O arquivo não é um fone exportado pelo MadCatOTR.");
        return false;
    }
    auto merged = toVar (s);
    auto* mo = merged.getDynamicObject();
    for (auto* k : kPhoneKeys) mo->removeProperty (k);
    for (auto* k : kPhoneKeys) if (v.hasProperty (k)) mo->setProperty (k, v[k]);
    s = fromVar (merged);
    return true;
}

} // namespace store

namespace store
{
void applyLanguage (const juce::String& lang)
{
    i18n::setEnglish (lang == "en" || (lang != "pt" && ! i18n::systemPrefersPortuguese()));
}

juce::String savedLanguage()
{
    const auto v = juce::JSON::parse (stateFile());
    return v.getProperty ("lang", "").toString();
}
}
