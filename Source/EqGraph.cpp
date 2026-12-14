#include "EqGraph.h"
#include "I18n.h"

namespace
{
    constexpr float padL = 34, padR = 10, padT = 10, padB = 20;
    double roundTo (double v, double step) { return std::round (v / step) * step; }
}

EqGraph::EqGraph()
{
    setRepaintsOnMouseActivity (false);
    setTooltip (u8 ("Arraste um ponto: na horizontal muda a frequência, na vertical o ganho.\n")
                + u8 ("Roda do mouse sobre o ponto = Q.  Duplo clique no ponto = ganho 0.\n")
                + u8 ("Duplo clique no vazio = nova banda.  Clique direito = mais opções."));
}

const Palette& EqGraph::pal() const
{
    return static_cast<MadCatLookAndFeel&> (getLookAndFeel()).palette();
}

juce::Rectangle<float> EqGraph::plotArea() const
{
    auto r = getLocalBounds().toFloat();
    return { r.getX() + padL, r.getY() + padT, r.getWidth() - padL - padR, r.getHeight() - padT - padB };
}

float EqGraph::xOf (double f) const
{
    auto a = plotArea();
    return a.getX() + (float) (std::log (f / fMin) / std::log (fMax / fMin)) * a.getWidth();
}

double EqGraph::fOf (float x) const
{
    auto a = plotArea();
    return fMin * std::pow (fMax / fMin, (double) ((x - a.getX()) / a.getWidth()));
}

float EqGraph::yOf (double db) const
{
    auto a = plotArea();
    return a.getY() + (float) ((1.0 - (db - lo) / (hi - lo)) * a.getHeight());
}

double EqGraph::dbOf (float y) const
{
    auto a = plotArea();
    return lo + (1.0 - (double) ((y - a.getY()) / a.getHeight())) * (hi - lo);
}

void EqGraph::computeRange()
{
    double mn = 0, mx = 0;
    const auto grid = eq::logGrid (200, fMin, fMax);
    const bool withFr = fr != nullptr && ! fr->empty();
    if (withFr) { lo = frLo; hi = frHi; step = 5; labelStep = 10; return; }

    if (preset != nullptr)
        for (double f : grid)
        {
            const double e = eqOn ? eq::presetResponseDb (*preset, f, rate) : 0.0;
            const double v = withFr ? fr->at (f) + e : e;
            mn = std::min (mn, v);
            mx = std::max (mx, v);
            if (withFr) { mn = std::min (mn, fr->at (f)); mx = std::max (mx, fr->at (f)); }
        }

    if (! withFr)
    {
        const double m = std::max ({ 15.0, std::ceil (std::max (-mn, mx) / 5.0) * 5.0 });
        lo = -std::min (m, 40.0);
        hi = std::min (m, 40.0);
        step = hi > 20 ? 5 : 3;
        labelStep = hi > 20 ? 10 : 6;
    }
    else
    {
        // como o MadCatEQ com a FR: dB absolutos, centrado na normalização (60 dB por padrão)
        lo = frLo;
        hi = frHi;
        step = 5;
        labelStep = 10;
    }
}

double EqGraph::nodeDb (int i) const
{
    const auto& b = preset->bands[(size_t) i];
    const double f = juce::jlimit (fMin, fMax, b.fc);
    if (fr != nullptr && ! fr->empty())
        return fr->at (f) + (eqOn ? eq::presetResponseDb (*preset, f, rate) : 0.0);
    const double g = eqOn ? eq::graphicAt (preset->graphic, f) : 0.0;
    if (b.type == eq::Type::PK) return g + b.gain;
    return g + eq::magnitudeDb (eq::coefsFor (b, rate), f, rate);
}

int EqGraph::hit (juce::Point<float> p, float radius) const
{
    if (preset == nullptr) return -1;
    int best = -1;
    float bestD = radius * radius;
    for (int i = 0; i < (int) preset->bands.size(); ++i)
    {
        const juce::Point<float> n (xOf (juce::jlimit (fMin, fMax, preset->bands[(size_t) i].fc)),
                                    yOf (juce::jlimit (lo, hi, nodeDb (i))));
        const float d = n.getDistanceSquaredFrom (p);
        if (d <= bestD) { bestD = d; best = i; }
    }
    return best;
}

void EqGraph::paint (juce::Graphics& g)
{
    const auto& c = pal();
    computeRange();
    auto bounds = getLocalBounds().toFloat();
    auto a = plotArea();

    g.setColour (c.cv);
    g.fillRoundedRectangle (bounds.reduced (0.5f), 6.0f);
    g.setColour (c.bd);
    g.drawRoundedRectangle (bounds.reduced (0.5f), 6.0f, 1.0f);

    const bool withFr = fr != nullptr && ! fr->empty();
    g.setFont (MadCatLookAndFeel::uiFont (11.0f));

    // grade horizontal (dB)
    for (double v = std::ceil (lo / step) * step; v <= hi + 1e-9; v += step)
    {
        const float y = std::round (yOf (v)) + 0.5f;
        const bool zero = ! withFr && std::abs (v) < 1e-9;
        g.setColour (zero ? c.mut.withAlpha (0.8f) : c.bd.withAlpha (0.45f));
        g.drawHorizontalLine ((int) y, a.getX(), a.getRight());
        if (std::fmod (std::abs (v), labelStep) < 1e-9)
        {
            g.setColour (c.mut);
            const auto txt = withFr ? juce::String ((int) v) : (v > 0 ? "+" : "") + juce::String ((int) v);
            g.drawText (txt, juce::Rectangle<float> (0, y - 7, padL - 5, 14), juce::Justification::centredRight);
        }
    }

    // grade vertical (Hz)
    for (double f : { 20.0, 50.0, 100.0, 200.0, 500.0, 1000.0, 2000.0, 5000.0, 10000.0, 20000.0 })
    {
        const float x = std::round (xOf (f)) + 0.5f;
        g.setColour (c.bd.withAlpha (0.45f));
        g.drawVerticalLine ((int) x, a.getY(), a.getBottom());
        g.setColour (c.mut);
        const auto txt = f >= 1000 ? juce::String ((int) (f / 1000)) + "k" : juce::String ((int) f);
        g.drawText (txt, juce::Rectangle<float> (x - 20, a.getBottom() + 3, 40, 14), juce::Justification::centredTop);
    }

    if (preset == nullptr) return;

    const int n = juce::jmax (200, (int) a.getWidth() / 2);
    std::vector<eq::Coefs> ks;
    if (eqOn)
        for (auto& b : preset->bands)
            if (b.enabled) ks.push_back (eq::coefsFor (b, rate));

    auto eqAt = [&] (double f)
    {
        double s = eqOn ? eq::graphicAt (preset->graphic, f) : 0.0;
        for (auto& k : ks) s += eq::magnitudeDb (k, f, rate);
        return s;
    };

    auto curvePath = [&] (auto fn)
    {
        juce::Path p;
        for (int i = 0; i <= n; ++i)
        {
            const double f = fMin * std::pow (fMax / fMin, (double) i / n);
            const float x = xOf (f), y = yOf (juce::jlimit (lo, hi, fn (f)));
            if (i == 0) p.startNewSubPath (x, y); else p.lineTo (x, y);
        }
        return p;
    };

    g.saveState();
    g.reduceClipRegion (a.expanded (2).toNearestInt());

    if (withFr && target != nullptr && ! target->empty())
    {
        juce::Path tp = curvePath ([&] (double f) { return target->at (f); });
        g.setColour (c.mut.withAlpha (0.8f));
        g.strokePath (tp, juce::PathStrokeType (1.2f));
    }

    if (withFr)
    {
        juce::Path frPath = curvePath ([&] (double f) { return fr->at (f); });
        juce::Path dashed;
        const float dash[] = { 2.0f, 4.0f };
        juce::PathStrokeType (2.0f).createDashedStroke (dashed, frPath, dash, 2);
        g.setColour (c.mut);
        g.fillPath (dashed);
    }
    else if (eqOn && std::abs (preset->preamp) > 0.05)
    {
        // curva com o preamp: é o nível que uma medição em loopback mostra
        juce::Path pre = curvePath ([&] (double f) { return eqAt (f) + preset->preamp; });
        juce::Path dashed;
        const float dash[] = { 5.0f, 4.0f };
        juce::PathStrokeType (1.2f).createDashedStroke (dashed, pre, dash, 2);
        g.setColour (c.ac.withAlpha (0.45f));
        g.fillPath (dashed);
    }

    juce::Path main = curvePath ([&] (double f) { return (withFr ? fr->at (f) : 0.0) + eqAt (f); });
    g.setColour (c.ac.withAlpha (eqOn ? 1.0f : 0.35f));
    g.strokePath (main, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.restoreState();

    // pontos das bandas
    g.setFont (MadCatLookAndFeel::uiFont (11.0f, true));
    for (int i = 0; i < (int) preset->bands.size(); ++i)
    {
        const auto& b = preset->bands[(size_t) i];
        const float x = xOf (juce::jlimit (fMin, fMax, b.fc)), y = yOf (juce::jlimit (lo, hi, nodeDb (i)));
        const bool sel = i == selected;
        const float r = sel ? 9.0f : 7.0f;
        const bool on = b.enabled && eqOn;

        if (on)
        {
            g.setColour (c.ac);
            g.fillEllipse (x - r, y - r, 2 * r, 2 * r);
        }
        else
        {
            g.setColour (c.cv.withAlpha (1.0f));
            g.fillEllipse (x - r, y - r, 2 * r, 2 * r);
        }
        g.setColour (on ? c.ac : c.mut);
        if (b.enabled)
            g.drawEllipse (x - r, y - r, 2 * r, 2 * r, sel ? 2.0f : 1.5f);
        else
        {
            juce::Path e, d;
            e.addEllipse (x - r, y - r, 2 * r, 2 * r);
            const float dash[] = { 3.0f, 2.0f };
            juce::PathStrokeType (1.5f).createDashedStroke (d, e, dash, 2);
            g.fillPath (d);
        }
        if (sel && on)
        {
            g.setColour (c.bg);
            g.drawEllipse (x - r - 2, y - r - 2, 2 * r + 4, 2 * r + 4, 1.5f);
        }
        g.setColour (on ? c.acf : c.mut);
        g.drawText (juce::String (i + 1), juce::Rectangle<float> (x - 10, y - 7, 20, 14), juce::Justification::centred);
    }

    // textos: título e a banda selecionada
    g.setFont (MadCatLookAndFeel::uiFont (11.0f));
    float ty = a.getY() + 3;
    g.setColour (c.mut);
    juce::String t1 = eqOn ? title : u8 ("EQ desligado (bypass)");
    g.drawText (t1, juce::Rectangle<float> (a.getX() + 6, ty, a.getWidth() - 60, 14), juce::Justification::centredLeft);

    if (juce::isPositiveAndBelow (selected, (int) preset->bands.size()))
    {
        const auto& b = preset->bands[(size_t) selected];
        juce::String t2;
        t2 << (selected + 1) << ": " << eq::typeName (b.type) << "  " << juce::String (b.fc, b.fc < 100 ? 1 : 0) << " Hz  ";
        if (eq::typeHasGain (b.type)) t2 << (b.gain > 0 ? "+" : "") << juce::String (b.gain, 1) << " dB  ";
        t2 << "Q " << juce::String (b.q, 2);
        if (! b.enabled) t2 << u8 ("  (desligada)");
        if (b.fc >= rate / 2) t2 << u8 ("  (acima de ") << juce::String (rate / 2000.0, 1) << u8 (" kHz: sem efeito nesta taxa)");
        g.setColour (c.fg);
        g.drawText (t2, juce::Rectangle<float> (a.getX() + 6, ty + 14, a.getWidth() - 12, 14), juce::Justification::centredLeft);
    }

    // legenda com FR
    if (withFr)
    {
        const float ly = a.getBottom() - 10, lx = a.getX() + 8;
        juce::Path l1;
        l1.startNewSubPath (lx, ly - 14);
        l1.lineTo (lx + 22, ly - 14);
        juce::Path d;
        const float dash[] = { 2.0f, 4.0f };
        juce::PathStrokeType (2.0f).createDashedStroke (d, l1, dash, 2);
        g.setColour (c.mut);
        g.fillPath (d);
        g.setColour (c.ac);
        g.drawLine (lx, ly, lx + 22, ly, 2.0f);
        g.setColour (c.mut);
        const auto nm = juce::String::fromUTF8 (fr->name.c_str());
        g.drawText (nm, juce::Rectangle<float> (lx + 28, ly - 21, 400, 14), juce::Justification::centredLeft);
        g.drawText (nm + " + EQ", juce::Rectangle<float> (lx + 28, ly - 7, 400, 14), juce::Justification::centredLeft);
        if (target != nullptr && ! target->empty())
        {
            g.setColour (c.mut.withAlpha (0.8f));
            g.drawLine (lx, ly - 28, lx + 22, ly - 28, 1.2f);
            g.setColour (c.mut);
            g.drawText ("Target: " + juce::String::fromUTF8 (target->name.c_str()), juce::Rectangle<float> (lx + 28, ly - 35, 400, 14), juce::Justification::centredLeft);
        }
    }
}

void EqGraph::mouseDown (const juce::MouseEvent& e)
{
    if (preset == nullptr) return;
    const int i = hit (e.position, 16.0f);
    moved = false;

    if (e.mods.isPopupMenu())
    {
        if (i >= 0)
        {
            selected = i;
            if (onSelect) onSelect (i);
            if (onMenu) onMenu (i, e.getScreenPosition());
        }
        return;
    }

    if (i < 0) { dragging = -1; return; }
    selected = i;
    dragging = i;
    dragGain0 = preset->bands[(size_t) i].gain;
    dragDb0 = dbOf (e.position.y);
    if (onSelect) onSelect (i);
    repaint();
}

void EqGraph::mouseDrag (const juce::MouseEvent& e)
{
    if (preset == nullptr || dragging < 0 || dragging >= (int) preset->bands.size()) return;
    auto& b = preset->bands[(size_t) dragging];
    const auto a = plotArea();
    const float x = juce::jlimit (a.getX(), a.getRight(), e.position.x);
    const float y = juce::jlimit (a.getY(), a.getBottom(), e.position.y);

    const double f = fOf (x);
    b.fc = juce::jlimit (fMin, fMax, f < 100 ? roundTo (f, 0.5) : std::round (f));

    if (eq::typeHasGain (b.type))
    {
        const bool shelf = eq::isShelf (b.type);
        const bool withFr = fr != nullptr && ! fr->empty();
        double gnew;
        if (withFr || shelf)
            gnew = dragGain0 + (shelf ? 2.0 : 1.0) * (dbOf (y) - dragDb0);
        else
            gnew = dbOf (y);
        b.gain = juce::jlimit (-30.0, 30.0, roundTo (gnew, 0.1));
    }

    setMouseCursor (juce::MouseCursor::DraggingHandCursor);
    moved = true;
    if (onEdit) onEdit (false);
    repaint();
}

void EqGraph::mouseUp (const juce::MouseEvent&)
{
    if (dragging >= 0 && moved && onEdit) onEdit (true);
    dragging = -1;
    moved = false;
    setMouseCursor (juce::MouseCursor::NormalCursor);
}

void EqGraph::mouseMove (const juce::MouseEvent& e)
{
    setMouseCursor (hit (e.position, 16.0f) >= 0 ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
}

void EqGraph::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (preset == nullptr) return;
    const int i = hit (e.position, 16.0f);
    if (i >= 0)
    {
        auto& b = preset->bands[(size_t) i];
        if (eq::typeHasGain (b.type))
        {
            b.gain = 0.0;
            if (onEdit) onEdit (true);
            repaint();
        }
        return;
    }
    if (! plotArea().contains (e.position)) return;

    const double f = std::round (fOf (e.position.x));
    const bool withFr = fr != nullptr && ! fr->empty();
    const double g = withFr ? 0.0 : roundTo (dbOf (e.position.y), 0.1);
    if (onAdd) onAdd (juce::jlimit (fMin, fMax, f), juce::jlimit (-30.0, 30.0, g));
}

void EqGraph::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    if (preset == nullptr) return;
    const int i = hit (e.position, 22.0f);
    if (i < 0) { Component::mouseWheelMove (e, w); return; }

    selected = i;
    auto& b = preset->bands[(size_t) i];
    const double k = w.deltaY > 0 ? 1.1 : 1.0 / 1.1;
    b.q = juce::jlimit (0.1, 20.0, std::round (b.q * k * 100.0) / 100.0);
    if (onSelect) onSelect (i);
    if (onEdit) onEdit (true);
    repaint();
}
