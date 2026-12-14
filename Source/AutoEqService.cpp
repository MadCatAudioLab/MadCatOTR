#include "AutoEqService.h"

namespace
{
    bool isSet (double v) { return ! std::isnan (v); }
    juce::var num (double v) { return isSet (v) ? juce::var (v) : juce::var(); }
    double numOr (const juce::var& v, double d) { return v.isVoid() || v.isUndefined() ? d : (double) v; }
}

// ---------------------------------------------------------------------------------------------

squig::Config AqConstraints::toConfig() const
{
    squig::Config c;
    c.autoEQRange[0] = juce::jmin (f0, f1); c.autoEQRange[1] = juce::jmax (f0, f1);
    c.optimizeGainRange[0] = juce::jmin (g0, g1); c.optimizeGainRange[1] = juce::jmax (g0, g1);
    const double qa = juce::jmin (q0, q1), qb = juce::jmax (q0, q1);
    c.optimizeQRange[0] = qa; c.optimizeQRange[1] = juce::jmax (qa, juce::jmin (qb, 10.0));
    c.allowPK = true;   // o motor só cria PK; LSQ/HSQ entram pelo strip
    c.allowLSQ = lsq;
    c.allowHSQ = hsq;
    return c;
}

juce::String AqConstraints::signature() const
{
    return juce::String (f0) + "," + juce::String (f1) + "|" + juce::String (g0) + "," + juce::String (g1) + "|"
         + juce::String (q0) + "," + juce::String (q1) + "|" + (lsq ? "L" : "") + (hsq ? "H" : "") + "|" + juce::String (bands);
}

juce::var AqConstraints::toVar() const
{
    auto* o = new juce::DynamicObject();
    o->setProperty ("f0", f0); o->setProperty ("f1", f1);
    o->setProperty ("g0", g0); o->setProperty ("g1", g1);
    o->setProperty ("q0", q0); o->setProperty ("q1", q1);
    o->setProperty ("pk", pk); o->setProperty ("lsq", lsq); o->setProperty ("hsq", hsq);
    o->setProperty ("n", bands);
    return juce::var (o);
}

AqConstraints AqConstraints::fromVar (const juce::var& v, const AqConstraints& d)
{
    if (! v.isObject()) return d;
    AqConstraints c;
    c.f0 = juce::jlimit (20.0, 20000.0, numOr (v["f0"], d.f0));
    c.f1 = juce::jlimit (20.0, 20000.0, numOr (v["f1"], d.f1));
    c.g0 = juce::jlimit (-40.0, 40.0, numOr (v["g0"], d.g0));
    c.g1 = juce::jlimit (-40.0, 40.0, numOr (v["g1"], d.g1));
    c.q0 = juce::jlimit (0.1, 10.0, numOr (v["q0"], d.q0));
    c.q1 = juce::jlimit (0.1, 10.0, numOr (v["q1"], d.q1));
    c.pk = true;
    c.lsq = (bool) v.getProperty ("lsq", d.lsq);
    c.hsq = (bool) v.getProperty ("hsq", d.hsq);
    c.bands = juce::jlimit (1, 20, (int) numOr (v["n"], d.bands));
    return c;
}

// ---------------------------------------------------------------------------------------------

targets::Nv NvOverride::apply (targets::Nv b) const
{
    if (isSet (y)) b.y = y;
    if (mode >= 0) b.n.byHz = mode == 1;
    if (isSet (db)) b.n.db = db;
    if (isSet (hz)) b.n.hz = hz;
    if (isSet (smooth)) b.n.smooth = smooth;
    return b;
}

juce::String NvOverride::signature() const
{
    auto s = [] (double v) { return isSet (v) ? juce::String (v) : juce::String ("-"); };
    return juce::String (mode) + "/" + s (db) + "/" + s (hz) + "/" + s (smooth);
}

juce::var NvOverride::toVar() const
{
    auto* o = new juce::DynamicObject();
    o->setProperty ("y", num (y));
    o->setProperty ("m", mode);
    o->setProperty ("db", num (db));
    o->setProperty ("hz", num (hz));
    o->setProperty ("sm", num (smooth));
    return juce::var (o);
}

NvOverride NvOverride::fromVar (const juce::var& v)
{
    NvOverride o;
    if (! v.isObject()) return o;
    const double nan = std::numeric_limits<double>::quiet_NaN();
    o.y = numOr (v["y"], nan);
    o.mode = juce::jlimit (-1, 1, (int) numOr (v["m"], -1));
    o.db = numOr (v["db"], nan);
    o.hz = numOr (v["hz"], nan);
    o.smooth = numOr (v["sm"], nan);
    return o;
}

juce::String FrData::hash() const
{
    juce::MemoryOutputStream m;
    for (double d : grid) m.writeDouble (d);
    return juce::String::toHexString ((juce::int64) juce::DefaultHashFunctions::generateHash (
        juce::String::toHexString (m.getData(), (int) m.getDataSize(), 0), std::numeric_limits<int>::max()));
}

std::vector<eq::Band> toBands (const std::vector<squig::Filter>& fl)
{
    std::vector<eq::Band> out;
    for (auto& f : fl)
    {
        eq::Band b;
        b.type = f.type == "LSQ" ? eq::Type::LSC : f.type == "HSQ" ? eq::Type::HSC : eq::Type::PK;
        b.fc = f.freq;
        b.gain = std::round (f.gain * 10.0) / 10.0;
        b.q = std::round (f.q * 1000.0) / 1000.0;
        out.push_back (b);
    }
    return out;
}

squig::Curve curveWithOffset (const std::vector<double>& grid, const squig::Normalize& n, bool smoothed)
{
    const auto nn = squig::normalize (grid, n);
    const auto& fv = squig::fValues();
    squig::Curve c;
    const auto& src = smoothed ? nn.smoothed : nn.raw;
    for (size_t i = 0; i < fv.size() && i < src.size(); ++i) c.push_back ({ fv[i], src[i] + nn.offset });
    return c;
}

// ---------------------------------------------------------------------------------------------

PresetCalculator::PresetCalculator()
    : pool (juce::ThreadPoolOptions{}.withThreadName ("AutoEQ")
                .withNumberOfThreads (juce::jlimit (1, 8, juce::SystemStats::getNumCpus() - 1)))
{
}

PresetCalculator::~PresetCalculator()
{
    stop();
    pool.removeAllJobs (true, 10000);
}

juce::String PresetCalculator::makeSignature (const FrData& fr, const AqConstraints& c, const NvOverride& nvo)
{
    return fr.hash() + "|" + c.signature() + "|" + nvo.signature() + "|v1";
}

void PresetCalculator::stop()
{
    ++generation;
    pool.removeAllJobs (true, 0);
    busy = false;
}

void PresetCalculator::start (const FrData& fr, const AqConstraints& c, const NvOverride& nvo)
{
    stop();
    results.clear();
    signature = makeSignature (fr, c, nvo);
    doneCount = 0;
    totalCount = (int) targets::all().size();
    if (fr.empty()) return;

    busy = true;
    const int gen = generation.load();
    const auto cfg = c.toConfig();
    const int n = c.bands;

    for (auto& t : targets::all())
    {
        const auto* tp = &t;
        const auto frGrid = fr.grid;
        pool.addJob ([this, gen, tp, frGrid, cfg, n, nvo]
        {
            if (generation.load() != gen) return;
            const auto nv = nvo.apply (targets::nvForGroup (tp->group)).n;
            const auto frC = curveWithOffset (frGrid, nv);
            const auto tgC = curveWithOffset (tp->v, nv);
            const auto fl = squig::autoeq (frC, tgC, n, cfg);
            if (generation.load() != gen) return;

            eq::Preset p;
            p.name = tp->name.toStdString();
            p.bands = toBands (fl);
            p.preamp = fl.empty() ? 0.0 : std::round (squig::calcPreamp (frC, squig::apply (frC, fl)) * 10.0) / 10.0;
            {
                const juce::ScopedLock sl (lock);
                pending.emplace_back (tp->id(), p);
            }
            if (++doneCount >= totalCount) busy = false;
            triggerAsyncUpdate();
        });
    }
}

void PresetCalculator::handleAsyncUpdate()
{
    std::vector<std::pair<juce::String, eq::Preset>> got;
    {
        const juce::ScopedLock sl (lock);
        got.swap (pending);
    }
    for (auto& [id, p] : got) results[id] = p;
    if (onProgress) onProgress();
}

// ---------------------------------------------------------------------------------------------

namespace autoeqx
{

eq::Preset manual (const FrData& fr, const std::vector<double>& tg, const juce::String& targetName,
                   const AqConstraints& c, const NvOverride& nvo, juce::String& error)
{
    eq::Preset p;
    if (fr.empty()) { error = "Carregue a FR do seu fone primeiro."; return p; }
    if (tg.size() != squig::fValues().size()) { error = "Escolha ou carregue um target."; return p; }

    const auto nv = nvo.apply (targets::nvDefault()).n;
    const auto frC = curveWithOffset (fr.grid, nv);
    const auto tgC = curveWithOffset (tg, nv);
    const auto fl = squig::autoeq (frC, tgC, c.bands, c.toConfig());
    if (fl.empty()) { error = juce::String::fromUTF8 ("O Auto EQ não encontrou o que corrigir dentro das restrições."); return p; }

    p.name = (targetName + " AutoEQ").toStdString();
    p.bands = toBands (fl);
    p.preamp = std::round (squig::calcPreamp (frC, squig::apply (frC, fl)) * 10.0) / 10.0;
    return p;
}

eq::Preset easy (const FrData& fr, const targets::EzOption& o, bool rig5128, const std::vector<eq::Band>& base,
                 bool add, juce::String& info, juce::String& error)
{
    eq::Preset p;
    if (fr.empty()) { error = "Carregue a FR do seu fone primeiro."; return p; }
    const auto* t = rig5128 ? targets::find (o.g5128, o.t5128) : targets::find (o.g711, o.t711);
    if (t == nullptr) { error = juce::String::fromUTF8 ("Target do EasyEQ não encontrado."); return p; }

    const auto& fv = squig::fValues();
    // Somar: parte da FR já equalizada pelas bandas atuais
    squig::Curve frC;
    for (size_t i = 0; i < fv.size(); ++i)
        frC.push_back ({ fv[i], fr.grid[i] + (add ? eq::responseDb (base, fv[i], 48000.0) : 0.0) });

    // findBestNormalizationPoint: o deslocamento (FR - target) com a menor diferença média, de 60 Hz a 4 kHz
    struct S { double hz, d; };
    std::vector<S> s;
    for (size_t i = 0; i < fv.size(); ++i)
        if (fv[i] >= 60 && fv[i] <= 4000 && std::isfinite (frC[i].second) && std::isfinite (t->v[i]))
            s.push_back ({ fv[i], frC[i].second - t->v[i] });
    if (s.size() < 2) { error = juce::String::fromUTF8 ("O EasyEQ não conseguiu alinhar o target à FR."); return p; }
    S best { 0, 0 };
    double bestM = 1e300;
    for (auto& c : s)
    {
        double m = 0;
        for (auto& q : s) m += std::abs (q.d - c.d);
        m /= (double) s.size();
        if (m < bestM) { bestM = m; best = c; }
    }

    auto rv = [&] (const juce::var& v) { return v.toString() == "norm" ? best.hz : juce::jlimit (20.0, 8000.0, (double) v); };
    double r0 = juce::jlimit (20.0, 8000.0, rv (o.r0)), r1 = juce::jlimit (20.0, 8000.0, rv (o.r1));
    if (r0 > r1) std::swap (r0, r1);
    if (r1 - r0 < 10) r1 = juce::jmin (8000.0, r0 + 10);

    squig::Curve tgC;
    for (size_t i = 0; i < fv.size(); ++i) tgC.push_back ({ fv[i], t->v[i] + best.d });

    squig::Config cfg;
    cfg.optimizeGainRange[0] = -10; cfg.optimizeGainRange[1] = 10;
    cfg.optimizeQRange[0] = 0.1; cfg.optimizeQRange[1] = 5;
    cfg.allowLSQ = cfg.allowHSQ = false;
    cfg.autoEQRange[0] = r0; cfg.autoEQRange[1] = r1;

    const auto fl = squig::autoeq (frC, tgC, 5, cfg);
    if (fl.empty()) { error = juce::String::fromUTF8 ("O EasyEQ não encontrou o que corrigir nessa região."); return p; }

    p.bands = add ? base : std::vector<eq::Band>();
    for (auto& b : toBands (fl)) p.bands.push_back (b);
    p.preamp = eq::autoPreamp (p, 48000.0);
    info = juce::String (fl.size()) + " bandas, " + juce::String (juce::roundToInt (r0)) + "-" + juce::String (juce::roundToInt (r1))
         + " Hz, target " + (rig5128 ? o.t5128 : o.t711);
    return p;
}

} // namespace autoeqx
