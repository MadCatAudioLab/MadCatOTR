#include "AutoEqService.h"
#include "I18n.h"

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
    c.bands = juce::jlimit (0, maxLimit, (int) numOr (v["n"], d.bands));
    // até a 0.7.0 o padrão dos presets era o da DAC do MadCatEQ (5 bandas, Q até 2): quem não mexeu passa ao novo
    if (c.bands == 5 && c.f0 == 20 && c.f1 == 15000 && c.g0 == -12 && c.g1 == 12 && c.q0 == 0.5 && c.q1 == 2 && c.lsq && c.hsq) return d;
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

// Auto EQ com limite de bandas, ou sem (limit = 0): repete sobre o que sobrou enquanto o erro cair.
static std::vector<squig::Filter> fitFilters (const squig::Curve& fr, const squig::Curve& tg, int limit, const squig::Config& cfg,
                                              const std::function<bool()>& cancelled = {})
{
    if (limit > 0) return squig::autoeq (fr, tg, limit, cfg);
    auto error = [&] (const squig::Curve& c)
    {
        double e = 0; int n = 0;
        for (size_t i = 0; i < c.size() && i < tg.size(); ++i)
            if (c[i].first >= cfg.autoEQRange[0] && c[i].first <= cfg.autoEQRange[1]) { const double d = c[i].second - tg[i].second; e += d * d; ++n; }
        return std::sqrt (e / juce::jmax (1, n));
    };
    std::vector<squig::Filter> out;
    auto cur = fr;
    double last = error (cur);
    for (int pass = 0; pass < 8; ++pass)
    {
        if (cancelled && cancelled()) return {};
        const auto fl = squig::autoeq (cur, tg, 12, cfg);
        const auto next = squig::apply (cur, fl);
        const double e = error (next);
        if (fl.empty() || e > last - 0.02) break;
        out.insert (out.end(), fl.begin(), fl.end());
        cur = next;
        last = e;
    }
    return out;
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
    rushPool.removeAllJobs (true, 10000);
    pool.removeAllJobs (true, 10000);
}

juce::String PresetCalculator::makeSignature (const FrData& fr, const AqConstraints& c, const NvOverride& nvo)
{
    return fr.hash() + "|" + c.signature() + "|" + nvo.signature() + "|v2";
}

void PresetCalculator::stop()
{
    ++generation;
    pool.removeAllJobs (true, 0);
    busy = false;
}

void PresetCalculator::start (const FrData& f, const AqConstraints& c, const NvOverride& nvo)
{
    stop();
    results.clear();
    signature = makeSignature (f, c, nvo);
    doneCount = 0;
    totalCount = (int) targets::all().size();
    {
        const juce::ScopedLock sl (lock);
        taken.clear();
        pending.clear();
        fr = f; cons = c; nv = nvo;
    }
    if (f.empty()) return;

    busy = true;
    const int gen = generation.load();
    for (auto& t : targets::all())
        pool.addJob ([this, gen, tp = &t] { compute (*tp, gen); });
}

void PresetCalculator::rush (const juce::String& targetId)
{
    if (! busy) return;
    const int gen = generation.load();
    for (auto& t : targets::all())
        if (t.id() == targetId) { rushPool.addJob ([this, gen, tp = &t] { compute (*tp, gen); }); return; }
}

// Auto EQ de um target para a FR (o mesmo para os presets e para os ocultos).
static eq::Preset fitTarget (const targets::Target& t, const std::vector<double>& grid, const squig::Config& cfg,
                             const squig::Normalize& n, int limit, const std::function<bool()>& cancelled)
{
    const auto frC = curveWithOffset (grid, n);
    const auto tgC = curveWithOffset (t.v, n);
    const auto fl = fitFilters (frC, tgC, limit, cfg, cancelled);

    eq::Preset p;
    p.name = t.name.toStdString();
    p.bands = toBands (fl);
    p.preamp = fl.empty() ? 0.0 : std::round (squig::calcPreamp (frC, squig::apply (frC, fl)) * 10.0) / 10.0;
    return p;
}

void PresetCalculator::compute (const targets::Target& t, int gen)
{
    auto old = [this, gen] { return generation.load() != gen; };
    std::vector<double> grid;
    squig::Config cfg;
    squig::Normalize n;
    int limit = 0;
    {
        const juce::ScopedLock sl (lock);
        if (old() || ! taken.insert (t.id()).second) return;   // outro já pegou este
        grid = fr.grid; cfg = cons.toConfig(); limit = cons.bands;
        n = nv.apply (targets::nvForGroup (t.group)).n;
    }
    const auto p = fitTarget (t, grid, cfg, n, limit, old);
    {
        const juce::ScopedLock sl (lock);
        if (old()) return;
        pending.emplace_back (t.id(), p);
        if (++doneCount >= totalCount) busy = false;
    }
    triggerAsyncUpdate();
}

void PresetCalculator::computeOne (const targets::Target& t, const FrData& f, const AqConstraints& c, const NvOverride& nvo)
{
    if (f.empty()) return;
    rushPool.addJob ([this, tp = &t, f, c, nvo]
    {
        const auto p = fitTarget (*tp, f.grid, c.toConfig(), nvo.apply (targets::nvForGroup (tp->group)).n, c.bands, {});
        {
            const juce::ScopedLock sl (lock);
            onePending.push_back ({ tp->id(), makeSignature (f, c, nvo), p });
        }
        triggerAsyncUpdate();
    });
}

void PresetCalculator::handleAsyncUpdate()
{
    std::vector<std::pair<juce::String, eq::Preset>> got;
    std::vector<One> ones;
    {
        const juce::ScopedLock sl (lock);
        got.swap (pending);
        ones.swap (onePending);
    }
    for (auto& [id, p] : got) results[id] = p;
    if (! got.empty() && onProgress) onProgress();
    for (auto& o : ones) if (onOne) onOne (o.id, o.p, o.sig);
}

// ---------------------------------------------------------------------------------------------

namespace autoeqx
{

eq::Preset manual (const FrData& fr, const std::vector<double>& tg, const juce::String& targetName,
                   const AqConstraints& c, const NvOverride& nvo, juce::String& error)
{
    eq::Preset p;
    if (fr.empty()) { error = u8 ("Carregue a FR do seu fone primeiro."); return p; }
    if (tg.size() != squig::fValues().size()) { error = u8 ("Escolha ou carregue um target."); return p; }

    const auto nv = nvo.apply (targets::nvDefault()).n;
    const auto frC = curveWithOffset (fr.grid, nv);
    const auto tgC = curveWithOffset (tg, nv);
    const auto fl = fitFilters (frC, tgC, c.bands, c.toConfig());
    if (fl.empty()) { error = u8 ("O Auto EQ não encontrou o que corrigir dentro das restrições."); return p; }

    p.name = (targetName + " AutoEQ").toStdString();
    p.bands = toBands (fl);
    p.preamp = std::round (squig::calcPreamp (frC, squig::apply (frC, fl)) * 10.0) / 10.0;
    return p;
}

} // namespace autoeqx

// ---------------------------------------------------------------------------------------------

namespace easyeq
{

int tag (int area, int option) { return (area + 1) * 10 + option + 1; }
int areaOf (int t) { return t > 0 ? t / 10 - 1 : -1; }
int optionOf (int t) { return t > 0 ? t % 10 - 1 : -1; }

int validTag (int t)
{
    const auto& L = targets::easyEq();
    const int a = areaOf (t), o = optionOf (t);
    return juce::isPositiveAndBelow (a, (int) L.size()) && juce::isPositiveAndBelow (o, (int) L[(size_t) a].options.size()) ? t : 0;
}

juce::String label (int area, int option)
{
    const auto& a = targets::easyEq()[(size_t) area];
    return u8 (a.name) + " " + u8 (a.options[(size_t) option].name);
}

juce::String key (bool rig5128, int area, int option)
{
    return juce::String (rig5128 ? "5128-" : "711-") + juce::String (tag (area, option));
}

std::vector<eq::Band> compute (const std::vector<double>& fr, bool rig5128, int area, int option, juce::String& error,
                               const std::function<bool()>& cancelled)
{
    const auto& o = targets::easyEq()[(size_t) area].options[(size_t) option];
    const auto* t = rig5128 ? targets::find (o.g5128, o.t5128) : targets::find (o.g711, o.t711);
    if (t == nullptr) { error = u8 ("Target do EasyEQ não encontrado."); return {}; }
    const auto goal = easyfit::goal (fr, t->v, area);
    if (goal.empty()) { error = u8 ("O EasyEQ não conseguiu alinhar o target à FR."); return {}; }
    auto out = easyfit::fit (fr, goal, cancelled);
    for (auto& b : out) b.easy = tag (area, option);
    return out;
}

} // namespace easyeq

EasyCalculator::EasyCalculator()
    : pool (juce::ThreadPoolOptions{}.withThreadName ("EasyEQ")
                .withNumberOfThreads (juce::jlimit (1, 4, juce::SystemStats::getNumCpus() / 2))
                .withDesiredThreadPriority (juce::Thread::Priority::low))
{
}

EasyCalculator::~EasyCalculator()
{
    stop();
    pool.removeAllJobs (true, 10000);
    cancelPendingUpdate();
}

juce::String EasyCalculator::makeSignature (const FrData& fr) { return fr.hash() + "|ez1"; }

void EasyCalculator::stop()
{
    ++generation;
    pool.removeAllJobs (true, 0);
    const juce::ScopedLock sl (lock);
    pending.clear();
    busy = false;
}

bool EasyCalculator::has (bool rig) const
{
    const auto& areas = targets::easyEq();
    for (int a = 0; a < (int) areas.size(); ++a)
        for (int o = 0; o < (int) areas[(size_t) a].options.size(); ++o)
            if (results.count (easyeq::key (rig, a, o)) == 0) return false;
    return true;
}

void EasyCalculator::start (const FrData& fr, bool rig)
{
    stop();
    const auto sig = makeSignature (fr);
    if (sig != signature) results.clear();
    signature = sig;
    doneCount = 0;
    totalCount = 0;
    if (fr.empty()) return;

    std::vector<std::pair<int, int>> todo;
    const auto& areas = targets::easyEq();
    for (int a = 0; a < (int) areas.size(); ++a)
        for (int o = 0; o < (int) areas[(size_t) a].options.size(); ++o)
            if (results.count (easyeq::key (rig, a, o)) == 0) todo.emplace_back (a, o);
    if (todo.empty()) return;

    totalCount = (int) todo.size();
    busy = true;
    const int gen = generation.load(), n = totalCount;
    for (auto [a, o] : todo)
        pool.addJob ([this, gen, n, rig, a = a, o = o, grid = fr.grid]
        {
            auto old = [this, gen] { return generation.load() != gen; };
            if (old()) return;
            juce::String err;
            auto b = easyeq::compute (grid, rig, a, o, err, old);
            {
                const juce::ScopedLock sl (lock);
                if (old()) return;
                pending.emplace_back (easyeq::key (rig, a, o), std::move (b));
                if (++doneCount >= n) busy = false;
            }
            triggerAsyncUpdate();
        });
}

void EasyCalculator::handleAsyncUpdate()
{
    std::vector<std::pair<juce::String, std::vector<eq::Band>>> got;
    {
        const juce::ScopedLock sl (lock);
        got.swap (pending);
    }
    for (auto& [k, b] : got) results[k] = std::move (b);
    if (! got.empty() && onProgress) onProgress();
}
