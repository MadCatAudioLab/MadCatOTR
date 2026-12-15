#include "Panels.h"
#include "I18n.h"

namespace
{
    const Palette& palOf (const juce::Component& c) { return static_cast<MadCatLookAndFeel&> (c.getLookAndFeel()).palette(); }

    void setupNum (NumberField& f, double mn, double mx, double step)
    {
        f.minV = mn; f.maxV = mx; f.step = step;
    }

    // pinta o fundo dos painéis como o #aeq do MadCatEQ
    void panelBg (juce::Graphics& g, const juce::Component& c, juce::Rectangle<int> r)
    {
        const auto& p = palOf (c);
        g.setColour (p.cv);
        g.fillRoundedRectangle (r.toFloat(), 10.0f);
        g.setColour (p.bd);
        g.drawRoundedRectangle (r.toFloat().reduced (0.5f), 10.0f, 1.0f);
    }
}

// ---------------------------------------------------------------------------------------------

OptField::OptField()
{
    setJustification (juce::Justification::centred);
    setInputRestrictions (10, "0123456789.,-");
    setTextToShowWhenEmpty ("auto", juce::Colours::grey);
    setFont (MadCatLookAndFeel::uiFont (13.0f));
    setIndents (4, 0);
    onReturnKey = [this] { giveAwayKeyboardFocus(); };
    onFocusLost = [this] { if (onCommit) onCommit(); if (! hasKeyboardFocus (true)) setHighlightedRegion ({}); };
}

void OptField::setOpt (double v)
{
    setText (std::isnan (v) ? juce::String() : juce::String (v, std::abs (v - std::round (v)) < 1e-9 ? 0 : 1), false);
}

void OptField::makeBandLimit()
{
    setInputRestrictions (3, "0123456789");
    setTextToShowWhenEmpty (u8 ("sem limite"), juce::Colours::grey);
}

int OptField::getLimit() const { return juce::jlimit (0, AqConstraints::maxLimit, getText().getIntValue()); }

double OptField::getOpt() const
{
    const auto t = getText().trim().replaceCharacter (',', '.');
    if (t.isEmpty() || ! t.containsAnyOf ("0123456789")) return std::numeric_limits<double>::quiet_NaN();
    return t.getDoubleValue();
}

Caption::Caption (const juce::String& t)
{
    setText (t, juce::dontSendNotification);
    setFont (MadCatLookAndFeel::uiFont (11.0f));
    setJustificationType (juce::Justification::centredLeft);
    setInterceptsMouseClicks (false, false);
}

void Caption::paint (juce::Graphics& g)
{
    g.setColour (palOf (*this).mut);
    g.setFont (MadCatLookAndFeel::uiFont (11.0f));
    g.drawText (getText(), getLocalBounds(), getJustificationType(), true);
}

Segmented::Segmented (juce::StringArray labels)
{
    for (int i = 0; i < labels.size(); ++i)
    {
        auto* b = buttons.add (new juce::TextButton (labels[i]));
        b->setConnectedEdges ((i > 0 ? juce::Button::ConnectedOnLeft : 0) | (i < labels.size() - 1 ? juce::Button::ConnectedOnRight : 0));
        b->onClick = [this, i] { setIndex (i); if (onChange) onChange (i); };
        addAndMakeVisible (b);
    }
    setIndex (0);
}

void Segmented::setIndex (int i)
{
    index = i;
    for (int k = 0; k < buttons.size(); ++k) buttons[k]->setToggleState (k == i, juce::dontSendNotification);
}

void Segmented::resized()
{
    auto r = getLocalBounds();
    const int w = r.getWidth() / juce::jmax (1, buttons.size());
    for (auto* b : buttons) b->setBounds (r.removeFromLeft (w).reduced (1, 0));
}

ChoiceRow::ChoiceRow (const juce::StringArray& labels)
{
    for (int i = 0; i < labels.size(); ++i)
    {
        auto* b = buttons.add (new juce::TextButton (labels[i]));
        b->getProperties().set ("fontSize", 12.5f);
        b->getProperties().set ("tight", true);
        b->onClick = [this, i] { if (onPick) onPick (index == i ? -1 : i); };
        addAndMakeVisible (b);
    }
}

void ChoiceRow::setIndex (int i)
{
    index = i;
    for (int k = 0; k < buttons.size(); ++k) buttons[k]->setToggleState (k == i, juce::dontSendNotification);
}

void ChoiceRow::resized()
{
    if (buttons.isEmpty()) return;
    constexpr float gap = 4.0f;
    std::vector<float> w;
    float sum = 0;
    for (auto* b : buttons)
    {
        w.push_back (juce::GlyphArrangement::getStringWidth (MadCatLookAndFeel::uiFont (12.5f), b->getButtonText()) + 12.0f);
        sum += w.back();
    }
    const float extra = ((float) getWidth() - gap * (float) (buttons.size() - 1) - sum) / (float) buttons.size();
    float x = 0;
    for (int i = 0; i < buttons.size(); ++i)
    {
        const float bw = w[(size_t) i] + extra;
        buttons[i]->setBounds (juce::Rectangle<float> (x, 0, bw, (float) getHeight()).toNearestInt());
        x += bw + gap;
    }
}

// Normalização a partir dos campos (vazio = auto); usada na aba Auto EQ e na janela do celular.
static NvOverride nvFrom (const Segmented& mode, const OptField& db, const OptField& hz, const OptField& smooth, const OptField& y)
{
    NvOverride n;
    n.db = db.getOpt(); n.hz = hz.getOpt(); n.smooth = smooth.getOpt(); n.y = y.getOpt();
    // o modo só vale como escolha se algum valor foi preenchido ou se o usuário mudou para Hz
    n.mode = mode.getIndex() == 1 ? 1 : (std::isnan (n.db) && std::isnan (n.hz) ? -1 : 0);
    if (! std::isnan (n.db)) n.db = juce::jlimit (0.0, 100.0, n.db);
    if (! std::isnan (n.hz)) n.hz = juce::jlimit (20.0, 20000.0, n.hz);
    if (! std::isnan (n.smooth)) n.smooth = juce::jlimit (0.0, 100.0, n.smooth);
    if (! std::isnan (n.y)) n.y = juce::jlimit (10.0, 120.0, n.y);
    return n;
}

// ---------------------------------------------------------------------------------------------
// Auto EQ

AutoEqPanel::AutoEqPanel()
{
    auto cap = [this] (const juce::String& t) { auto* c = caps.add (new Caption (t)); addAndMakeVisible (c); return c; };
    juce::ignoreUnused (cap);

    // lista de targets embutidos, por marca
    int id = 1;
    for (auto& b : targets::brands())
    {
        bool heading = false;
        for (auto& t : targets::all())
        {
            bool inBrand = t.group == b.id;
            juce::String sub;
            for (auto& s : b.subs) if (s.group == t.group) { inBrand = true; sub = s.label; }
            if (! inBrand) continue;
            if (! heading) { target.addSectionHeading (b.label); heading = true; }
            target.addItem ((sub.isNotEmpty() ? sub + " / " : juce::String()) + t.name, id);
            target.getProperties().set ("id" + juce::String (id), t.id());
            ++id;
        }
    }
    target.setTextWhenNothingSelected (u8 ("Escolha um target"));
    target.onChange = [this]
    {
        if (filling) return;
        const auto tid = target.getProperties()["id" + juce::String (target.getSelectedId())].toString();
        if (tid.isNotEmpty() && onTargetPicked) onTargetPicked (tid);
        tgClear.setVisible (target.getSelectedId() != 0);
        resized();
    };
    addAndMakeVisible (target);

    loadTg.setTooltip (u8 ("Target em .txt ou .csv (frequência e dB)."));
    loadTg.onClick = [this] { if (onLoadTarget) onLoadTarget(); };
    addAndMakeVisible (loadTg);
    tgClear.getProperties().set ("round", true);
    tgClear.getProperties().set ("icon", "x");
    tgClear.setTooltip (u8 ("Remover o target."));
    tgClear.onClick = [this] { if (onClearTarget) onClearTarget(); };
    addChildComponent (tgClear);

    constraints.addItem ("Default (squiglink)", 1);
    constraints.addItem ("Auto EQ", 2);
    constraints.addItem ("MadCat (presets)", 3);
    constraints.addItem (u8 ("Custom"), 4);
    constraints.onChange = [this]
    {
        if (filling) return;
        static const char* modes[] = { "def", "auto", "mc", "cus" };
        mode = modes[juce::jlimit (0, 3, constraints.getSelectedId() - 1)];
        if (mode == "def") setManual (AqConstraints::squigDefault(), mode);
        if (mode == "auto") setManual (AqConstraints::autoEqDefault(), mode);
        if (mode == "mc") setManual (presetsConstraints(), mode);
        if (onChanged) onChanged();
    };
    addAndMakeVisible (constraints);

    for (auto* s : { &mLs, &mHs, &pLs, &pHs }) addAndMakeVisible (s);
    mLs.onClick = mHs.onClick = [this] { markCustom(); };
    pLs.onClick = pHs.onClick = [this] { if (onChanged) onChanged(); };

    for (auto* f : { &mN, &pN }) { f->makeBandLimit(); addAndMakeVisible (f); }
    mN.onCommit = [this] { if (mN.getLimit() != mLast) { mLast = mN.getLimit(); markCustom(); } };
    pN.onCommit = [this] { if (onChanged) onChanged(); };
    for (auto* f : { &mF0, &mF1, &pF0, &pF1 }) setupNum (*f, 20, 20000, 10);
    for (auto* f : { &mG0, &mG1, &pG0, &pG1 }) setupNum (*f, -40, 40, 0.5);
    for (auto* f : { &mQ0, &mQ1, &pQ0, &pQ1 }) setupNum (*f, 0.1, 10, 0.1);
    for (auto* f : { &mF0, &mF1, &mG0, &mG1, &mQ0, &mQ1 })
    {
        f->onCommit = [this] (double) { markCustom(); };
        addAndMakeVisible (f);
    }
    for (auto* f : { &pF0, &pF1, &pG0, &pG1, &pQ0, &pQ1 })
    {
        f->onCommit = [this] (double) { if (onChanged) onChanged(); };
        addAndMakeVisible (f);
    }
    pN.setTooltip (u8 ("Vazio = quantas bandas forem precisas para chegar ao target. Ponha um número só se quiser limitar."));
    mN.setTooltip (pN.getTooltip());

    run.getProperties().set ("primary", true);
    run.getProperties().set ("bold", true);
    run.onClick = [this] { if (onRunManual) onRunManual(); };
    addAndMakeVisible (run);

    nvMode.onChange = [this] (int) { if (onNvChanged) onNvChanged(); };
    nvMode.setTooltip (u8 ("dB: mesmo volume percebido (phon). Hz: as curvas passam por 60 dB nessa frequência."));
    addAndMakeVisible (nvMode);
    for (auto* f : { &nvDb, &nvHz, &nvSm, &nvY })
    {
        f->onCommit = [this] { if (onNvChanged) onNvChanged(); };
        addAndMakeVisible (f);
    }
    nvDb.setTooltip (u8 ("Normalizar em dB (phon). Vazio = o do squiglink de cada preset."));
    nvHz.setTooltip (u8 ("Normalizar em Hz. Vazio = o do squiglink de cada preset."));
    nvSm.setTooltip (u8 ("Suavização do squiglink (0 = sem). Vazio = a de cada preset."));
    nvY.setTooltip (u8 ("Altura do eixo vertical do gráfico com a FR (dB)."));
    nvAuto.setTooltip (u8 ("Volta tudo para auto: cada preset usa os valores do squiglink de onde veio."));
    nvAuto.onClick = [this] { setNv ({}); if (onNvChanged) onNvChanged(); };
    addAndMakeVisible (nvAuto);

    recalc.getProperties().set ("bold", true);
    recalc.setTooltip (u8 ("Recalcula os presets de todos os targets com as restrições e a normalização acima."));
    recalc.onClick = [this] { if (onRecalc) onRecalc(); };
    addAndMakeVisible (recalc);

    status.setFont (MadCatLookAndFeel::uiFont (12.5f));
    status.setJustificationType (juce::Justification::centredLeft);
    addAndMakeVisible (status);

    for (auto t : { "Target", "Restrições", "Limitar quantidade de bandas", "LSQ", "HSQ", "Freq (Hz)", "Ganho (dB)", "Q",
                    "Freq (Hz)", "Ganho (dB)", "Q", "Limitar quantidade de bandas", "LSQ", "HSQ", "Normalizar", "dB", "Hz", "Suav.", "Eixo Y" })
        addAndMakeVisible (caps.add (new Caption (u8 (t))));
}

void AutoEqPanel::fillFields (NumberField* f[6], const AqConstraints& c)
{
    f[0]->setValue (c.f0, 0); f[1]->setValue (c.f1, 0);
    f[2]->setValue (c.g0, 1); f[3]->setValue (c.g1, 1);
    f[4]->setValue (c.q0, 2); f[5]->setValue (c.q1, 2);
}

void AutoEqPanel::setManual (const AqConstraints& c, const juce::String& m)
{
    filling = true;
    mode = m;
    NumberField* f[6] = { &mF0, &mF1, &mG0, &mG1, &mQ0, &mQ1 };
    fillFields (f, c);
    mN.setLimit (c.bands);
    mLast = c.bands;
    mLs.setToggleState (c.lsq, juce::dontSendNotification);
    mHs.setToggleState (c.hsq, juce::dontSendNotification);
    constraints.setSelectedId (m == "def" ? 1 : m == "auto" ? 2 : m == "mc" ? 3 : 4, juce::dontSendNotification);
    filling = false;
}

void AutoEqPanel::setPresetsConstraints (const AqConstraints& c)
{
    NumberField* f[6] = { &pF0, &pF1, &pG0, &pG1, &pQ0, &pQ1 };
    fillFields (f, c);
    pN.setLimit (c.bands);
    pLs.setToggleState (c.lsq, juce::dontSendNotification);
    pHs.setToggleState (c.hsq, juce::dontSendNotification);
}

void AutoEqPanel::setNv (const NvOverride& n)
{
    nvMode.setIndex (n.mode == 1 ? 1 : 0);
    nvDb.setOpt (n.db); nvHz.setOpt (n.hz); nvSm.setOpt (n.smooth); nvY.setOpt (n.y);
}

void AutoEqPanel::setTargetChoice (const juce::String& tgId, const juce::String& fileName)
{
    filling = true;
    fileTgName = fileName;
    target.setSelectedId (0, juce::dontSendNotification);
    for (int i = 1; i <= target.getNumItems() + 1; ++i)
        if (target.getProperties()["id" + juce::String (i)].toString() == tgId && tgId.isNotEmpty())
            target.setSelectedId (i, juce::dontSendNotification);
    if (target.getSelectedId() == 0)
        target.setTextWhenNothingSelected (fileName.isNotEmpty() ? u8 ("Arquivo: ") + fileName : u8 ("Escolha um target"));
    tgClear.setVisible (target.getSelectedId() != 0 || fileName.isNotEmpty());
    filling = false;
    resized();
}

void AutoEqPanel::setStatus (const juce::String& s) { status.setText (s, juce::dontSendNotification); }

void AutoEqPanel::markCustom()
{
    if (filling) return;
    mode = "cus";
    constraints.setSelectedId (4, juce::dontSendNotification);
    if (onChanged) onChanged();
}

AqConstraints AutoEqPanel::manual() const
{
    AqConstraints c;
    c.f0 = mF0.getText().getDoubleValue(); c.f1 = mF1.getText().getDoubleValue();
    c.g0 = mG0.getText().getDoubleValue(); c.g1 = mG1.getText().getDoubleValue();
    c.q0 = mQ0.getText().getDoubleValue(); c.q1 = mQ1.getText().getDoubleValue();
    c.lsq = mLs.getToggleState(); c.hsq = mHs.getToggleState();
    c.bands = mN.getLimit();
    return AqConstraints::fromVar (c.toVar(), AqConstraints::squigDefault());
}

AqConstraints AutoEqPanel::presetsConstraints() const
{
    AqConstraints c;
    c.f0 = pF0.getText().getDoubleValue(); c.f1 = pF1.getText().getDoubleValue();
    c.g0 = pG0.getText().getDoubleValue(); c.g1 = pG1.getText().getDoubleValue();
    c.q0 = pQ0.getText().getDoubleValue(); c.q1 = pQ1.getText().getDoubleValue();
    c.lsq = pLs.getToggleState(); c.hsq = pHs.getToggleState();
    c.bands = pN.getLimit();
    return AqConstraints::fromVar (c.toVar(), AqConstraints::presetsDefault());
}

NvOverride AutoEqPanel::nv() const { return nvFrom (nvMode, nvDb, nvHz, nvSm, nvY); }

void AutoEqPanel::setPresetsBlockVisible (bool v)
{
    presetsBlock = v;
    for (juce::Component* c : std::initializer_list<juce::Component*> { &pF0, &pF1, &pG0, &pG1, &pQ0, &pQ1, &pN, &pLs, &pHs, &nvMode,
                                                                        &nvDb, &nvHz, &nvSm, &nvY, &nvAuto, &recalc, &status })
        c->setVisible (v);
    for (int i = 8; i < caps.size(); ++i) caps[i]->setVisible (v);   // os 8 primeiros são do Auto EQ com um target
    resized();
}

void AutoEqPanel::paint (juce::Graphics& g)
{
    panelBg (g, *this, leftArea);
    if (presetsBlock) panelBg (g, *this, rightArea);
    const auto& p = palOf (*this);
    g.setColour (p.fg);
    g.setFont (MadCatLookAndFeel::uiFont (13.5f, true));
    g.drawText (u8 ("Auto EQ com um target"), leftArea.reduced (12, 8).removeFromTop (18), juce::Justification::centredLeft);
    if (presetsBlock) g.drawText (u8 ("Presets dos targets"), rightArea.reduced (12, 8).removeFromTop (18), juce::Justification::centredLeft);
}

void AutoEqPanel::resized()
{
    auto r = getLocalBounds();
    if (r.getWidth() < 600)   // celular: um bloco embaixo do outro
    {
        leftArea = r.removeFromTop (228);
        r.removeFromTop (8);
    }
    else
    {
        leftArea = r.removeFromLeft ((r.getWidth() - 10) / 2);
        r.removeFromLeft (10);
    }
    rightArea = r;

    const int rowH = 28, gap = 6, capH = 14;
    int c = 0;
    auto nextCap = [&] { return caps[c++]; };
    auto nextSwitchCap = [&] (int i, juce::Rectangle<int>& title) { caps[i]->setBounds (title.removeFromRight (30)); };   // LSQ/HSQ ao lado do título

    // ---- esquerda
    {
        auto a = leftArea.reduced (12, 8);
        a.removeFromTop (22);
        auto row = a.removeFromTop (capH);
        nextCap()->setBounds (row);   // Target
        row = a.removeFromTop (rowH);
        loadTg.setBounds (row.removeFromRight (130));
        row.removeFromRight (6);
        if (tgClear.isVisible())
        {
            tgClear.setBounds (row.removeFromRight (28).withSizeKeepingCentre (26, 26));
            row.removeFromRight (4);
        }
        target.setBounds (row);
        a.removeFromTop (gap);

        row = a.removeFromTop (capH);
        const int w4 = row.getWidth() / 4;
        nextCap()->setBounds (row.removeFromLeft (w4 * 2));   // Restrições
        nextCap()->setBounds (row);                            // Limitar quantidade de bandas
        auto title = leftArea.reduced (12, 8).removeFromTop (20);
        mHs.setBounds (title.removeFromRight (36)); nextSwitchCap (c + 1, title);
        title.removeFromRight (8);
        mLs.setBounds (title.removeFromRight (36)); nextSwitchCap (c, title);
        c += 2;
        row = a.removeFromTop (rowH);
        constraints.setBounds (row.removeFromLeft (w4 * 2 - 8));
        row.removeFromLeft (8);
        mN.setBounds (row);
        a.removeFromTop (gap);

        row = a.removeFromTop (capH);
        const int w3 = (row.getWidth() - 16) / 3;
        nextCap()->setBounds (row.removeFromLeft (w3)); row.removeFromLeft (8);
        nextCap()->setBounds (row.removeFromLeft (w3)); row.removeFromLeft (8);
        nextCap()->setBounds (row);
        row = a.removeFromTop (rowH);
        auto pair = [&] (NumberField& x, NumberField& y, juce::Rectangle<int> b)
        {
            x.setBounds (b.removeFromLeft (b.getWidth() / 2 - 2));
            b.removeFromLeft (4);
            y.setBounds (b);
        };
        pair (mF0, mF1, row.removeFromLeft (w3)); row.removeFromLeft (8);
        pair (mG0, mG1, row.removeFromLeft (w3)); row.removeFromLeft (8);
        pair (mQ0, mQ1, row);
        a.removeFromTop (gap + 4);
        run.setBounds (a.removeFromTop (34));
    }

    // ---- direita
    if (presetsBlock)
    {
        auto a = rightArea.reduced (12, 8);
        a.removeFromTop (22);
        auto row = a.removeFromTop (capH);
        const int w3 = (row.getWidth() - 16) / 3;
        nextCap()->setBounds (row.removeFromLeft (w3)); row.removeFromLeft (8);
        nextCap()->setBounds (row.removeFromLeft (w3)); row.removeFromLeft (8);
        nextCap()->setBounds (row);
        row = a.removeFromTop (rowH);
        auto pair = [&] (NumberField& x, NumberField& y, juce::Rectangle<int> b)
        {
            x.setBounds (b.removeFromLeft (b.getWidth() / 2 - 2));
            b.removeFromLeft (4);
            y.setBounds (b);
        };
        pair (pF0, pF1, row.removeFromLeft (w3)); row.removeFromLeft (8);
        pair (pG0, pG1, row.removeFromLeft (w3)); row.removeFromLeft (8);
        pair (pQ0, pQ1, row);
        a.removeFromTop (gap);

        {
            auto title = rightArea.reduced (12, 8).removeFromTop (20);
            pHs.setBounds (title.removeFromRight (36)); nextSwitchCap (c + 2, title);
            title.removeFromRight (8);
            pLs.setBounds (title.removeFromRight (36)); nextSwitchCap (c + 1, title);
        }
        const int half = (a.getWidth() - 8) / 2, segW = 84, fw = (a.getWidth() - segW - 4 * 6) / 4;
        row = a.removeFromTop (rowH);   // Limitar quantidade de bandas, numa linha só
        caps[c]->setBounds (row.removeFromLeft (half)); row.removeFromLeft (8);
        pN.setBounds (row);
        c += 3;
        a.removeFromTop (gap);

        row = a.removeFromTop (capH);
        nextCap()->setBounds (row.removeFromLeft (segW)); row.removeFromLeft (6);   // Normalizar
        for (int i = 0; i < 4; ++i) { nextCap()->setBounds (row.removeFromLeft (fw)); row.removeFromLeft (6); }   // dB, Hz, Suav., Eixo Y
        row = a.removeFromTop (rowH);
        nvMode.setBounds (row.removeFromLeft (segW)); row.removeFromLeft (6);
        for (auto* f : { &nvDb, &nvHz, &nvSm, &nvY }) { f->setBounds (row.removeFromLeft (fw)); row.removeFromLeft (6); }
        a.removeFromTop (gap + 4);
        row = a.removeFromTop (34);
        recalc.setBounds (row.removeFromLeft (180));
        row.removeFromLeft (8);
        nvAuto.setBounds (row.removeFromLeft (70));
        row.removeFromLeft (10);
        status.setBounds (row);
    }
}

// ---------------------------------------------------------------------------------------------
// EasyEQ

EasyEqPanel::EasyEqPanel()
    : rigCap (u8 ("Medição da FR")), addCap (u8 ("Somar"))
{
    int area = 0;
    for (auto& a : targets::easyEq())
    {
        auto* l = names.add (new juce::Label ({}, u8 (a.name)));
        l->setFont (MadCatLookAndFeel::uiFont (13.0f, true));
        l->setBorderSize ({});
        l->setMinimumHorizontalScale (0.8f);
        addAndMakeVisible (l);
        juce::StringArray opts;
        for (auto& o : a.options) opts.add (u8 (o.name));
        auto* c = choices.add (new ChoiceRow (opts));
        c->onPick = [this, area] (int o) { if (onPick) onPick (area, o); };
        addAndMakeVisible (c);
        ++area;
    }
    rig.onChange = [this] (int i) { if (onRig) onRig (i == 1); };
    rig.setTooltip (u8 ("Equipamento em que a FR do seu fone foi medida.\n711: targets do AnkraMutt/Practiphile. 5128: targets do Crinacle."));
    addSw.onClick = [this] { if (onAdd) onAdd (addSw.getToggleState()); };
    addSw.setTooltip (u8 ("Desligado: o EasyEQ entra no lugar do que está na tela.\nLigado: mantém o preset ou as suas bandas e corrige por cima."));
    info.setFont (MadCatLookAndFeel::uiFont (12.0f));
    info.setBorderSize ({});
    info.setJustificationType (juce::Justification::centredLeft);
    for (juce::Component* c : std::initializer_list<juce::Component*> { &rig, &addSw, &info, &rigCap, &addCap }) addAndMakeVisible (c);
    show ({ -1, -1, -1, -1 }, false, false);
}

void EasyEqPanel::show (const std::array<int, easyfit::numAreas>& options, bool r5128, bool add)
{
    for (int i = 0; i < choices.size(); ++i)
    {
        const int o = options[(size_t) i];
        choices[i]->setIndex (o);
        names[i]->setAlpha (o >= 0 ? 1.0f : 0.55f);
    }
    rig.setIndex (r5128 ? 1 : 0);
    addSw.setToggleState (add, juce::dontSendNotification);
}

void EasyEqPanel::setInfo (const juce::String& s) { info.setText (s, juce::dontSendNotification); }

void EasyEqPanel::paint (juce::Graphics& g)
{
    panelBg (g, *this, getLocalBounds());
    if (getWidth() < 560) return;   // celular: a aba já diz o nome
    g.setColour (palOf (*this).fg);
    g.setFont (MadCatLookAndFeel::uiFont (13.5f, true));
    const auto head = getLocalBounds().reduced (12, 8).removeFromTop (18);
    g.drawText ("EasyEQ", head, juce::Justification::centredLeft);
    g.setColour (palOf (*this).mut);
    g.setFont (MadCatLookAndFeel::uiFont (12.0f));
    g.drawText (u8 ("Um clique liga o estilo da região; outro clique desliga. Região desligada fica como está."),
                head.withTrimmedLeft (70), juce::Justification::centredLeft, true);
}

void EasyEqPanel::resized()
{
    auto a = getLocalBounds().reduced (12, 8);
    const bool wide = getWidth() >= 560;
    if (wide) a.removeFromTop (26);
    auto left = wide ? a.removeFromLeft (a.getWidth() * 62 / 100) : a;

    auto hz = [] (double f) { return f >= 1000 ? juce::String (f / 1000.0) + " kHz" : juce::String (f) + " Hz"; };
    for (int i = 0; i < choices.size(); ++i)
    {
        auto r = left.removeFromTop (wide ? 28 : 34);
        left.removeFromTop (6);
        const auto name = u8 (targets::easyEq()[(size_t) i].name);
        names[i]->setText (wide ? name + "   " + hz (easyfit::edges[i]) + u8 ("–") + hz (easyfit::edges[i + 1]) : name, juce::dontSendNotification);
        names[i]->setBounds (r.removeFromLeft (wide ? 160 : 58));
        choices[i]->setBounds (r);
    }

    if (wide)
    {
        a.removeFromLeft (24);
        rigCap.setText (u8 ("Medição da FR"), juce::dontSendNotification);
        addCap.setText (u8 ("Somar ao que está na tela"), juce::dontSendNotification);
        rigCap.setBounds (a.removeFromTop (14));
        rig.setBounds (a.removeFromTop (28).removeFromLeft (150));
        a.removeFromTop (8);
        auto r = a.removeFromTop (26);
        addSw.setBounds (r.removeFromLeft (46));
        r.removeFromLeft (4);
        addCap.setBounds (r);
        a.removeFromTop (8);
        info.setBounds (a.removeFromTop (34));
        return;
    }
    left.removeFromTop (2);
    auto r = left.removeFromTop (28);
    rigCap.setText (u8 ("Medição"), juce::dontSendNotification);
    addCap.setText (u8 ("Somar"), juce::dontSendNotification);
    rigCap.setBounds (r.removeFromLeft (58));
    rig.setBounds (r.removeFromLeft (110));
    r.removeFromLeft (24);
    addSw.setBounds (r.removeFromLeft (46));
    r.removeFromLeft (4);
    addCap.setBounds (r);
    left.removeFromTop (6);
    info.setBounds (left.removeFromTop (32));
}

// ---------------------------------------------------------------------------------------------
// Sala

static juce::StringArray roomLabels()
{
    juce::StringArray l { u8 ("Sem sala") };
    for (auto& r : room::list()) l.add (u8 (r.desc).upToFirstOccurrenceOf (":", false, false));
    return l;
}

RoomPanel::RoomPanel()
    : rooms (roomLabels()), ab ({ u8 ("A: sem sala"), u8 ("B: com sala") })
{
    rooms.setTooltip (u8 ("Sala simulada: um par de caixas a 30 graus, medido em salas reais com cabeça artificial."));
    rooms.onChange = [this] (int) { refreshDesc(); if (onChanged) onChanged(); };
    ab.setTooltip (u8 ("Compara com e sem a sala, no mesmo volume (atalho: tecla espaço nesta aba)."));
    ab.onChange = [this] (int) { if (onChanged) onChanged(); };
    amountSlider.setRange (0.0, 100.0, 5.0);
    amountSlider.setTooltip (u8 ("Quanto da reflexão da sala entra. 0% = só o som direto das caixas."));
    // durante o arrasto só atualiza o número; grava ao soltar (cada mudança regrava os .wav da sala)
    amountSlider.onValueChange = [this]
    {
        amountLbl.setText (juce::String (juce::roundToInt (amountSlider.getValue())) + " %", juce::dontSendNotification);
        if (! amountSlider.isMouseButtonDown() && onChanged) onChanged();
    };
    amountSlider.onDragEnd = [this] { if (onChanged) onChanged(); };
    amountLbl.setFont (MadCatLookAndFeel::uiFont (13.0f, true));
    amountLbl.setJustificationType (juce::Justification::centredRight);
    addAndMakeVisible (amountLbl);
    for (auto* l : { &desc, &info, &credits })
    {
        l->setFont (MadCatLookAndFeel::uiFont (12.5f));
        l->setJustificationType (juce::Justification::topLeft);
    }
    credits.setFont (MadCatLookAndFeel::uiFont (11.5f));
    credits.setText (u8 ("Salas: RealRoomBRIRs, Institute of Sound Recording, Universidade de Surrey (licença MIT). ")
                     + u8 ("Funciona em saída estéreo (fone). O timbre da cabeça artificial é compensado, então o seu EQ do fone continua valendo."),
                     juce::dontSendNotification);
    for (juce::Component* c : { (juce::Component*) &rooms, (juce::Component*) &desc, (juce::Component*) &amountSlider,
                                 (juce::Component*) &ab, (juce::Component*) &info, (juce::Component*) &credits })
        addAndMakeVisible (c);
    for (auto t : { u8 ("Sala"), u8 ("Quantidade de sala"), u8 ("Comparação A/B (volume igualado)") })
        addAndMakeVisible (caps.add (new Caption (t)));
    refreshDesc();
}

void RoomPanel::setState (const juce::String& id, double amount, bool on)
{
    int idx = 0;
    for (int i = 0; i < (int) room::list().size(); ++i) if (room::list()[(size_t) i].id == id) idx = i + 1;
    rooms.setIndex (idx);
    amountSlider.setValue (juce::roundToInt (amount * 20.0) * 5.0, juce::dontSendNotification);
    amountLbl.setText (juce::String (juce::roundToInt (amountSlider.getValue())) + " %", juce::dontSendNotification);
    ab.setIndex (on ? 1 : 0);
    refreshDesc();
}

juce::String RoomPanel::roomId() const
{
    const int i = rooms.getIndex();
    return i > 0 && i <= (int) room::list().size() ? room::list()[(size_t) i - 1].id : juce::String();
}

void RoomPanel::toggleAB()
{
    if (roomId().isEmpty()) return;
    ab.setIndex (roomOn() ? 0 : 1);
    if (onChanged) onChanged();
}

void RoomPanel::refreshDesc()
{
    const auto* r = room::find (roomId());
    const bool has = r != nullptr;
    amountSlider.setEnabled (has);
    amountLbl.setEnabled (has);
    ab.setEnabled (has);
    if (! has) { desc.setText (u8 ("Sem simulação: o som vai direto para o fone, como antes."), juce::dontSendNotification); return; }
    desc.setText (u8 (r->desc) + u8 (". Tempo de reverberação: ") + juce::String (r->rt60, 2) + " s.", juce::dontSendNotification);
}

void RoomPanel::paint (juce::Graphics& g)
{
    panelBg (g, *this, getLocalBounds());
    g.setColour (palOf (*this).fg);
    g.setFont (MadCatLookAndFeel::uiFont (13.5f, true));
    const auto head = getLocalBounds().reduced (12, 8).removeFromTop (18);
    const auto title = u8 ("Simulação de monitores");
    g.drawText (title, head, juce::Justification::centredLeft);
    g.setColour (palOf (*this).mut);
    g.setFont (MadCatLookAndFeel::uiFont (12.0f));
    const int tw = juce::GlyphArrangement::getStringWidthInt (MadCatLookAndFeel::uiFont (13.5f, true), title) + 14;
    g.drawText (u8 ("Ouça o fone como se fossem duas caixas de som em uma sala."), head.withTrimmedLeft (tw), juce::Justification::centredLeft, true);
}

void RoomPanel::resized()
{
    auto a = getLocalBounds().reduced (12, 8);
    a.removeFromTop (26);
    juce::Rectangle<int> left, right;
    if (a.getWidth() < 560)   // celular: sala em cima, A/B e textos embaixo
    {
        left = a.removeFromTop (14 + 30 + 6 + 20 + 8 + 14 + 30);
        a.removeFromTop (10);
        right = a;
    }
    else
    {
        left = a.removeFromLeft (a.getWidth() / 2 - 8);
        a.removeFromLeft (16);
        right = a;
    }

    caps[0]->setBounds (left.removeFromTop (14));
    rooms.setBounds (left.removeFromTop (30));
    left.removeFromTop (6);
    desc.setBounds (left.removeFromTop (20));
    left.removeFromTop (8);
    caps[1]->setBounds (left.removeFromTop (14));
    auto ar = left.removeFromTop (30);
    amountLbl.setBounds (ar.removeFromRight (56));
    amountSlider.setBounds (ar);

    caps[2]->setBounds (right.removeFromTop (14));
    ab.setBounds (right.removeFromTop (30));
    right.removeFromTop (6);
    info.setBounds (right.removeFromTop (right.getWidth() < 520 ? 64 : 36));
    right.removeFromTop (6);
    credits.setBounds (right);
}

// ---------------------------------------------------------------------------------------------
// IR

IrPanel::IrPanel()
{
    view.setViewedComponent (&content, false);
    view.setScrollBarsShown (true, false);
    view.setScrollBarThickness (8);
    addAndMakeVisible (view);
    add.getProperties().set ("icon", "plus");
    add.getProperties().set ("bold", true);
    add.onClick = [this] { if (onAdd) onAdd(); };
    addAndMakeVisible (add);
    note.setFont (MadCatLookAndFeel::uiFont (12.0f));
    note.setJustificationType (juce::Justification::topLeft);
    addAndMakeVisible (note);
}

void IrPanel::Row::resized()
{
    auto r = getLocalBounds().reduced (0, 3);
    on.setBounds (r.removeFromLeft (48));
    del.setBounds (r.removeFromRight (r.getHeight()).reduced (2));
    r.removeFromRight (8);
    gain.setBounds (r.removeFromRight (80));
    r.removeFromRight (8);
    meta.setBounds (r.removeFromRight (juce::jmin (260, r.getWidth() / 2)));
    name.setBounds (r);
}

void IrPanel::setItems (std::vector<IrItem>* list, double r)
{
    items = list;
    rate = r;
    rebuild();
}

void IrPanel::rebuild()
{
    rows.clear();
    if (items == nullptr) return;
    for (size_t i = 0; i < items->size(); ++i)
    {
        auto& it = (*items)[i];
        auto* row = rows.add (new Row());
        row->on.setToggleState (it.enabled, juce::dontSendNotification);
        row->on.setTooltip (u8 ("Liga ou desliga esta IR."));
        row->on.onClick = [this, i, row] { (*items)[i].enabled = row->on.getToggleState(); if (onChanged) onChanged(); };
        row->name.setText (it.name, juce::dontSendNotification);
        row->name.setFont (MadCatLookAndFeel::uiFont (14.0f, true));
        juce::String meta;
        meta << juce::String (it.sourceRate / 1000.0, 1) << " kHz, " << it.channels << (it.channels == 1 ? u8 (" canal, ") : u8 (" canais, "))
             << juce::String (it.lengthMs, 0) << " ms";
        if (std::abs (it.sourceRate - rate) > 0.5) meta << u8 (" \xe2\x86\x92 ") << juce::String (rate / 1000.0, 1) << " kHz";
        row->meta.setText (meta, juce::dontSendNotification);
        row->meta.setFont (MadCatLookAndFeel::uiFont (12.5f));
        row->meta.setColour (juce::Label::textColourId, palOf (*this).mut);
        row->gain.minV = -40; row->gain.maxV = 20; row->gain.step = 0.5;
        row->gain.setValue (it.gainDb, 1);
        row->gain.setTooltip (u8 ("Ganho da IR em dB (entra no .wav gravado para o APO)."));
        row->gain.onCommit = [this, i] (double v) { (*items)[i].gainDb = v; if (onChanged) onChanged(); };
        row->del.getProperties().set ("round", true);
        row->del.getProperties().set ("icon", "x");
        row->del.setTooltip (u8 ("Remover a IR."));
        row->del.onClick = [this, i]
        {
            juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<IrPanel> (this), i]
            {
                if (safe == nullptr || safe->items == nullptr || i >= safe->items->size()) return;
                juce::File ((*safe->items)[i].file).deleteFile();
                safe->items->erase (safe->items->begin() + (long) i);
                safe->rebuild();
                if (safe->onChanged) safe->onChanged();
            });
        };
        for (juce::Component* c : { (juce::Component*) &row->on, (juce::Component*) &row->name, (juce::Component*) &row->meta,
                                     (juce::Component*) &row->gain, (juce::Component*) &row->del })
            row->addAndMakeVisible (c);
        content.addAndMakeVisible (row);
    }
    resized();
}

void IrPanel::paint (juce::Graphics& g)
{
    panelBg (g, *this, getLocalBounds());
    const auto& p = palOf (*this);
    auto a = getLocalBounds().reduced (12, 8);
    g.setColour (p.fg);
    g.setFont (MadCatLookAndFeel::uiFont (13.5f, true));
    g.drawText (u8 ("Respostas ao impulso (IR)"), a.removeFromTop (18), juce::Justification::centredLeft);
    if (rows.isEmpty())
    {
        g.setColour (p.mut);
        g.setFont (MadCatLookAndFeel::uiFont (13.0f));
        g.drawText (u8 ("Nenhuma IR. Adicione um .wav (mono ou estéreo)."), view.getBounds(), juce::Justification::centred);
    }
}

void IrPanel::resized()
{
    auto a = getLocalBounds().reduced (12, 8);
    a.removeFromTop (24);
    auto bottom = a.removeFromBottom (34);
    add.setBounds (bottom.removeFromLeft (200));
    bottom.removeFromLeft (12);
    note.setBounds (bottom);
    a.removeFromBottom (6);
    view.setBounds (a);
    const int w = view.getWidth() - (rows.size() * 36 > view.getHeight() ? 10 : 0);
    content.setSize (w, rows.size() * 36);
    for (int i = 0; i < rows.size(); ++i) rows[i]->setBounds (0, i * 36, w, 36);
}

// ---------------------------------------------------------------------------------------------

// Celular: escurece a tela e põe a janela no centro (uma janela do sistema abria fora do lugar).
class CentreOverlay : public juce::Component
{
public:
    CentreOverlay (juce::Component& parent, PresetParamsDialog* c) : content (c)
    {
        addAndMakeVisible (*content);
        parent.addAndMakeVisible (this);
        parentSizeChanged();
        toFront (false);   // sem dar foco a um campo: no celular o teclado subiria
    }

    // some no próximo ciclo: quem chama ainda está dentro de um botão da janela
    void dismiss()
    {
        setVisible (false);
        juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<CentreOverlay> (this)] { delete safe.getComponent(); });
    }

    void parentSizeChanged() override { if (auto* p = getParentComponent()) setBounds (p->getLocalBounds()); }
    void paint (juce::Graphics& g) override { g.fillAll (juce::Colours::black.withAlpha (0.62f)); }
    void resized() override { content->setBounds (getLocalBounds().withSizeKeepingCentre (juce::jmin (getWidth() - 24, 420), 444)); }

private:
    std::unique_ptr<PresetParamsDialog> content;
};

PresetParamsDialog::PresetParamsDialog (const PresetParams& start, bool isMobile, const juce::String& phoneName, Done done)
    : initial (start), mobile (isMobile), phone (phoneName), onDone (std::move (done))
{
    for (auto t : { "Frequência (Hz)", "Ganho (dB)", "Q", "Limitar quantidade de bandas", "LSQ", "HSQ", "Mín.", "Máx.", "Normalizar", "dB", "Hz", "Suav.", "Eixo Y" })
        caps.add (new Caption (u8 (t)));
    for (int i = 0; i < (mobile ? caps.size() : 8); ++i) addAndMakeVisible (caps[i]);
    n.makeBandLimit();
    for (auto* f : { &f0, &f1 }) setupNum (*f, 20, 20000, 10);
    for (auto* f : { &g0, &g1 }) setupNum (*f, -40, 40, 0.5);
    for (auto* f : { &q0, &q1 }) setupNum (*f, 0.1, 10, 0.1);
    for (auto* f : { &f0, &f1, &g0, &g1, &q0, &q1 }) addAndMakeVisible (f);
    addAndMakeVisible (n);
    for (auto* s : { &ls, &hs }) addAndMakeVisible (s);
    if (mobile)
        for (juce::Component* c : std::initializer_list<juce::Component*> { &nvMode, &nvDb, &nvHz, &nvSm, &nvY }) addAndMakeVisible (c);
    info.setText (mobile ? u8 ("Valem para os presets de todos os targets deste fone. Vazio na normalização = automático.")
                         : u8 ("Restrições do Auto EQ dos presets dos targets deste fone. O Auto EQ do squiglink cria bandas PK; ")
                               + u8 ("LSQ e HSQ liberam shelves. Normalização e suavização ficam na aba Auto EQ."), juce::dontSendNotification);
    info.setFont (MadCatLookAndFeel::uiFont (mobile ? 12.0f : 12.5f));
    if (mobile) { info.setBorderSize ({}); info.setMinimumHorizontalScale (1.0f); }
    addAndMakeVisible (info);
    ok.getProperties().set ("primary", true);
    ok.getProperties().set ("bold", true);
    if (mobile) ok.setButtonText (u8 ("Calcular"));
    def.onClick = [this] { fill ({ AqConstraints::presetsDefault(), {} }); };
    cancel.onClick = [this] { finish (false); };
    ok.onClick = [this] { finish (true); };
    for (auto* b : { &def, &cancel, &ok }) addAndMakeVisible (b);
    fill (start);
    if (! mobile) setSize (460, 300);
}

PresetParamsDialog::~PresetParamsDialog()
{
    // fechada pelo X ou Esc: conta como Cancelar
    if (! finished && onDone)
    {
        auto cb = onDone;
        juce::MessageManager::callAsync ([cb] { cb (std::nullopt); });
    }
}

void PresetParamsDialog::fill (const PresetParams& p)
{
    const auto& c = p.constraints;
    f0.setValue (c.f0, 0); f1.setValue (c.f1, 0);
    g0.setValue (c.g0, 1); g1.setValue (c.g1, 1);
    q0.setValue (c.q0, 2); q1.setValue (c.q1, 2);
    n.setLimit (c.bands);
    ls.setToggleState (c.lsq, juce::dontSendNotification);
    hs.setToggleState (c.hsq, juce::dontSendNotification);
    nvMode.setIndex (p.nv.mode == 1 ? 1 : 0);
    nvDb.setOpt (p.nv.db); nvHz.setOpt (p.nv.hz); nvSm.setOpt (p.nv.smooth); nvY.setOpt (p.nv.y);
}

void PresetParamsDialog::finish (bool accepted)
{
    if (finished) return;
    std::optional<PresetParams> r;
    if (accepted)
    {
        AqConstraints c;
        c.f0 = f0.getText().getDoubleValue(); c.f1 = f1.getText().getDoubleValue();
        c.g0 = g0.getText().getDoubleValue(); c.g1 = g1.getText().getDoubleValue();
        c.q0 = q0.getText().getDoubleValue(); c.q1 = q1.getText().getDoubleValue();
        c.lsq = ls.getToggleState(); c.hsq = hs.getToggleState();
        c.bands = n.getLimit();
        if (std::abs (c.f0 - c.f1) < 1e-9 || std::abs (c.q0 - c.q1) < 1e-9) return;   // mín. = máx.: não aceita
        r = PresetParams { AqConstraints::fromVar (c.toVar(), AqConstraints::presetsDefault()),
                           mobile ? nvFrom (nvMode, nvDb, nvHz, nvSm, nvY) : initial.nv };
    }
    finished = true;
    auto cb = onDone;
    if (auto* o = dynamic_cast<CentreOverlay*> (getParentComponent())) o->dismiss();
    else if (auto* dw = findParentComponentOfClass<juce::DialogWindow>()) dw->exitModalState (0);
    if (cb) cb (r);
}

void PresetParamsDialog::paint (juce::Graphics& g)
{
    const auto& p = palOf (*this);
    if (! mobile) { g.fillAll (p.bg); return; }
    g.setColour (p.bg);
    g.fillRoundedRectangle (getLocalBounds().toFloat(), 16.0f);
    g.setColour (p.bd);
    g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (0.5f), 16.0f, 1.0f);
    auto t = getLocalBounds().reduced (16, 14);
    g.setColour (p.fg);
    g.setFont (MadCatLookAndFeel::uiFont (17.0f, true));
    g.drawText (u8 ("Predefinições dos targets"), t.removeFromTop (22), juce::Justification::centredLeft);
    g.setColour (p.mut);
    g.setFont (MadCatLookAndFeel::uiFont (12.5f));
    g.drawText (u8 ("Fone: ") + phone, t.removeFromTop (20), juce::Justification::centredLeft, true);
}

void PresetParamsDialog::resizedMobile()
{
    auto a = getLocalBounds().reduced (16, 14);
    a.removeFromTop (46);
    const int capW = 100, rowH = 34, colW = (a.getWidth() - capW - 8) / 2;
    auto head = a.removeFromTop (16);
    head.removeFromLeft (capW);
    caps[6]->setBounds (head.removeFromLeft (colW)); head.removeFromLeft (8);
    caps[7]->setBounds (head);
    auto row = [&] (Caption* cap, NumberField& lo, NumberField& hi)
    {
        auto r = a.removeFromTop (rowH);
        cap->setBounds (r.removeFromLeft (capW));
        lo.setBounds (r.removeFromLeft (colW)); r.removeFromLeft (8);
        hi.setBounds (r);
        a.removeFromTop (6);
    };
    row (caps[0], f0, f1);
    row (caps[1], g0, g1);
    row (caps[2], q0, q1);

    auto r = a.removeFromTop (rowH);
    caps[3]->setBounds (r.removeFromLeft (r.getWidth() - colW)); n.setBounds (r);
    a.removeFromTop (6);
    r = a.removeFromTop (28);
    auto l = r.removeFromLeft (r.getWidth() / 2);
    caps[4]->setBounds (l.removeFromLeft (28)); ls.setBounds (l.removeFromLeft (46));
    caps[5]->setBounds (r.removeFromLeft (28)); hs.setBounds (r.removeFromLeft (46));
    a.removeFromTop (6);

    auto c = a.removeFromTop (14);
    r = a.removeFromTop (30);
    const int segW = 84, w = (r.getWidth() - segW - 4 * 6) / 4;
    caps[8]->setBounds (c.removeFromLeft (segW)); c.removeFromLeft (6);
    nvMode.setBounds (r.removeFromLeft (segW)); r.removeFromLeft (6);
    OptField* fields[] = { &nvDb, &nvHz, &nvSm, &nvY };
    for (int i = 0; i < 4; ++i)
    {
        caps[9 + i]->setBounds (c.removeFromLeft (w)); c.removeFromLeft (6);
        fields[i]->setBounds (r.removeFromLeft (w)); r.removeFromLeft (6);
    }

    auto btns = a.removeFromBottom (38);
    def.setBounds (btns.removeFromLeft (84)); btns.removeFromLeft (6);
    ok.setBounds (btns.removeFromRight (100)); btns.removeFromRight (6);
    cancel.setBounds (btns);
    a.removeFromTop (6);
    info.setBounds (a.removeFromTop (32));
}

void PresetParamsDialog::resized()
{
    if (mobile) { resizedMobile(); return; }
    auto a = getLocalBounds().reduced (16, 12);
    const int rowH = 30, capW = 120, colW = 100;
    int c = 0;
    auto head = a.removeFromTop (18);
    head.removeFromLeft (capW);
    caps[6]->setBounds (head.removeFromLeft (colW)); head.removeFromLeft (8);
    caps[7]->setBounds (head.removeFromLeft (colW));
    juce::ignoreUnused (c);
    auto row = [&] (Caption* cap, NumberField& lo, NumberField& hi)
    {
        auto r = a.removeFromTop (rowH);
        cap->setBounds (r.removeFromLeft (capW));
        lo.setBounds (r.removeFromLeft (colW)); r.removeFromLeft (8);
        hi.setBounds (r.removeFromLeft (colW));
        a.removeFromTop (6);
    };
    row (caps[0], f0, f1);
    row (caps[1], g0, g1);
    row (caps[2], q0, q1);
    auto r = a.removeFromTop (rowH);
    caps[3]->setBounds (r.removeFromLeft (164));
    n.setBounds (r.removeFromLeft (76)); r.removeFromLeft (14);
    caps[4]->setBounds (r.removeFromLeft (36)); ls.setBounds (r.removeFromLeft (48)); r.removeFromLeft (10);
    caps[5]->setBounds (r.removeFromLeft (36)); hs.setBounds (r.removeFromLeft (48));
    a.removeFromTop (8);
    auto btns = a.removeFromBottom (34);
    ok.setBounds (btns.removeFromRight (90)); btns.removeFromRight (8);
    cancel.setBounds (btns.removeFromRight (100));
    def.setBounds (btns.removeFromLeft (90));
    info.setBounds (a);
}

void PresetParamsDialog::show (juce::Component* parent, const PresetParams& start, bool mobile, const juce::String& phone, Done done)
{
    auto* content = new PresetParamsDialog (start, mobile, phone, std::move (done));
    if (mobile) { new CentreOverlay (*parent, content); return; }   // a janela se apaga sozinha ao fechar
    juce::DialogWindow::LaunchOptions o;
    o.content.setOwned (content);
    o.dialogTitle = u8 ("Parâmetros dos presets");
    o.componentToCentreAround = parent;
    o.dialogBackgroundColour = palOf (*parent).bg;
    o.escapeKeyTriggersCloseButton = true;
    o.useNativeTitleBar = true;
    o.resizable = false;
    if (auto* w = o.launchAsync())
        w->setLookAndFeel (&parent->getLookAndFeel());
}

// ---------------------------------------------------------------------------------------------
// Aba Microfone

MicPanel::MicPanel()
{
    for (auto* l : { &masterLbl, &nsLbl })
    {
        l->setFont (MadCatLookAndFeel::uiFont (13.0f, true));
        addAndMakeVisible (*l);
    }
    masterLbl.setJustificationType (juce::Justification::centredRight);
    nsLbl.setText (u8 ("Supressão de ruído (RNNoise)"), juce::dontSendNotification);
    master.setButtonText (u8 ("Ligado"));
    master.setTooltip (u8 ("Liga ou desliga o microfone limpo: o MadCatOTR abre o microfone, limpa a voz e manda para o cabo virtual."));
    master.onClick = [this] { refreshEnabled(); if (onChanged) onChanged(); };
    master.getProperties().set ("bold", true);
    addAndMakeVisible (master);

    ns.setButtonText (u8 ("Supressão de ruído (RNNoise)"));
    ns.setTooltip (u8 ("Tira do microfone o que não é voz: ventilador, teclado, ar-condicionado, rua. Roda na CPU, não precisa de placa de vídeo especial."));
    ns.onClick = [this] { refreshEnabled(); if (onChanged) onChanged(); };
    addAndMakeVisible (ns);

    auto db = [] (double v) { return (v > 0 ? "+" : "") + juce::String (v, 1) + " dB"; };
    auto pct = [] (double v) { return juce::String (juce::roundToInt (v)) + " %"; };
    auto ms = [] (double v) { return juce::String (juce::roundToInt (v)) + " ms"; };
    setupRow (gain, -20.0, 20.0, 0.5, 0.0, db, u8 ("Volume do microfone, antes da supressão. Vale mesmo com a supressão desligada. Duplo clique = 0 dB."));
    setupRow (vad, 50.0, 99.0, 1.0, 85.0, pct, u8 ("Abaixo desta probabilidade de ser voz, o som é silenciado. Mais alto = corta mais ruído, mas pode comer o começo das palavras. Entre 85% e 95% costuma ir bem. Duplo clique = 85%."));
    setupRow (grace, 0.0, 1000.0, 10.0, 200.0, ms, u8 ("Quanto tempo o microfone fica aberto depois da última voz, para não cortar o fim das palavras. Duplo clique = 200 ms."));
    setupRow (retro, 0.0, 100.0, 10.0, 0.0, ms, u8 ("Abre um pouco antes do começo da fala. Atenção: acrescenta esse tempo de atraso na sua voz. Duplo clique = 0 ms."));
    setupRow (mix, 0.0, 100.0, 1.0, 100.0, pct, u8 ("100% = só o som limpo. Menos que isso mistura um pouco do som original, se a voz ficar artificial. Duplo clique = 100%."));

    for (auto* l : { &status, &note })
    {
        l->setFont (MadCatLookAndFeel::uiFont (12.5f));
        l->setJustificationType (juce::Justification::topLeft);
        addAndMakeVisible (*l);
    }
    note.setFont (MadCatLookAndFeel::uiFont (11.5f));
    setCableInstall (false, false);   // monta o texto da nota (sem o aviso do cabo)
    refreshBtn.onClick = [this] { if (onRefresh) onRefresh(); };
    refreshBtn.setTooltip (u8 ("Procura de novo os microfones e saídas do Windows (por exemplo, depois de instalar o cabo virtual)."));
    addAndMakeVisible (refreshBtn);
    installBtn.getProperties().set ("icon", "download");
    installBtn.getProperties().set ("primary", true);
    installBtn.getProperties().set ("bold", true);
    installBtn.setTooltip (u8 ("Baixa o VB-CABLE, o cabo de áudio virtual da VB-Audio (grátis, aceita doações), e o instala. O Windows vai pedir permissão de administrador."));
    installBtn.onClick = [this] { if (onInstallCable) onInstallCable(); };
    addChildComponent (installBtn);
    inBox.onChange = [this]
    {
        const int id = inBox.getSelectedId();
        selIn = id == 1 ? juce::String() : (id >= 2 && id - 2 < ins.size() ? ins[id - 2] : selIn);
        if (onChanged) onChanged();
    };
    outBox.onChange = [this]
    {
        const int id = outBox.getSelectedId();
        selOut = id == 1 ? juce::String() : (id >= 2 && id - 2 < outs.size() ? outs[id - 2] : selOut);
        if (onChanged) onChanged();
    };
    inBox.setTooltip (u8 ("O microfone que o MadCatOTR vai limpar."));
    outBox.setTooltip (u8 ("Para onde vai o som limpo: o cabo de áudio virtual. Em Automático, o MadCatOTR acha o cabo sozinho."));
    addAndMakeVisible (inBox);
    addAndMakeVisible (outBox);

    for (auto t : { u8 ("Volume do microfone"), u8 ("Limiar de voz"), u8 ("Segurar depois da fala"), u8 ("Abrir antes da fala (atrasa a voz)"),
                    u8 ("Mistura"), u8 ("Microfone"), u8 ("Saída do som limpo (cabo virtual)") })
        addAndMakeVisible (caps.add (new Caption (t)));
    refreshEnabled();
}

void MicPanel::setupRow (Row& r, double lo, double hi, double step, double dbl, std::function<juce::String (double)> fmt,
                         const juce::String& tip)
{
    r.fmt = fmt;
    r.s.setRange (lo, hi, step);
    r.s.setDoubleClickReturnValue (true, dbl);
    r.s.setTooltip (tip);
    r.s.onValueChange = [this, &r]
    {
        r.val.setText (r.fmt (r.s.getValue()), juce::dontSendNotification);
        if (onChanged) onChanged();
    };
    r.val.setFont (MadCatLookAndFeel::uiFont (13.0f, true));
    r.val.setJustificationType (juce::Justification::centredRight);
    addAndMakeVisible (r.s);
    addAndMakeVisible (r.val);
}

void MicPanel::refreshEnabled()
{
    const bool on = master.getToggleState();
    masterLbl.setText (on ? u8 ("Ligado") : u8 ("Desligado"), juce::dontSendNotification);
    nsLbl.setEnabled (on);
    ns.setEnabled (on);
    gain.s.setEnabled (on);
    gain.val.setEnabled (on);
    for (auto* r : { &vad, &grace, &retro, &mix })
    {
        r->s.setEnabled (on && ns.getToggleState());
        r->val.setEnabled (on && ns.getToggleState());
    }
}

void MicPanel::setSettings (const MicSettings& m)
{
    master.setToggleState (m.on, juce::dontSendNotification);
    ns.setToggleState (m.nsOn, juce::dontSendNotification);
    selIn = m.inName;
    selOut = m.outName;
    fillBoxes();
    const std::pair<Row*, double> rows[] = { { &gain, m.gainDb }, { &vad, m.vadPct }, { &grace, m.graceMs },
                                             { &retro, m.retroMs }, { &mix, m.mixPct } };
    for (auto& [r, v] : rows)
    {
        r->s.setValue (v, juce::dontSendNotification);
        r->val.setText (r->fmt (r->s.getValue()), juce::dontSendNotification);
    }
    refreshEnabled();
}

MicSettings MicPanel::settings() const
{
    MicSettings m;
    m.on = master.getToggleState();
    m.nsOn = ns.getToggleState();
    m.gainDb = gain.s.getValue();
    m.vadPct = vad.s.getValue();
    m.graceMs = grace.s.getValue();
    m.retroMs = retro.s.getValue();
    m.mixPct = mix.s.getValue();
    m.inName = selIn;
    m.outName = selOut;
    return m;
}

static void fillBox (juce::ComboBox& b, const juce::StringArray& names, const juce::String& autoText, const juce::String& sel)
{
    b.clear (juce::dontSendNotification);
    b.addItem (autoText, 1);
    for (int i = 0; i < names.size(); ++i) b.addItem (names[i], i + 2);
    int id = 1;
    if (sel.isNotEmpty())
    {
        const int i = names.indexOf (sel);
        if (i >= 0) id = i + 2;
        else { b.addItem (sel + u8 (" (desconectado)"), 1000); id = 1000; }
    }
    b.setSelectedId (id, juce::dontSendNotification);
}

void MicPanel::fillBoxes()
{
    fillBox (inBox, ins, u8 ("Padrão do Windows"), selIn);
    fillBox (outBox, outs, cableName.isNotEmpty() ? u8 ("Automático: ") + cableName : u8 ("Automático (cabo virtual)"), selOut);
}

void MicPanel::setDevices (const juce::StringArray& inputs, const juce::StringArray& outputs, const juce::String& cable)
{
    ins = inputs;
    outs = outputs;
    cableName = cable;
    fillBoxes();
}

void MicPanel::setStatus (const juce::String& text, bool warn)
{
    statusWarn = warn;
    status.setText (text, juce::dontSendNotification);
    status.setColour (juce::Label::textColourId, warn ? palOf (*this).warn : palOf (*this).fg);
    repaint();
}

void MicPanel::setCableInstall (bool show, bool busy)
{
    showInstall = show;
    installBtn.setVisible (show);
    installBtn.setEnabled (! busy);
    installBtn.setButtonText (busy ? u8 ("Instalando...") : u8 ("Instalar o cabo"));
    note.setText ((show ? u8 ("Precisa de um cabo de áudio virtual (VB-Cable, grátis). ") : juce::String())
                  + u8 ("Nas chamadas, escolha o \"CABLE Output\" como microfone. ")
                  + u8 ("O MadCatOTR precisa ficar aberto (pode minimizar). Supressão: RNNoise, da Xiph."),
                  juce::dontSendNotification);
    resized();
}

void MicPanel::paint (juce::Graphics& g)
{
    panelBg (g, *this, getLocalBounds());
    g.setColour (palOf (*this).fg);
    g.setFont (MadCatLookAndFeel::uiFont (13.5f, true));
    const auto head = getLocalBounds().reduced (12, 8).removeFromTop (18);
    const auto title = u8 ("Microfone");
    g.drawText (title, head, juce::Justification::centredLeft);
    g.setColour (palOf (*this).mut);
    g.setFont (MadCatLookAndFeel::uiFont (12.0f));
    const int tw = juce::GlyphArrangement::getStringWidthInt (MadCatLookAndFeel::uiFont (13.5f, true), title) + 14;
    g.drawText (u8 ("Volume e supressão de ruído na sua voz, enviados a um cabo de áudio virtual."), head.withTrimmedLeft (tw).withTrimmedRight (140),
                juce::Justification::centredLeft, true);
}

void MicPanel::resized()
{
    auto a = getLocalBounds().reduced (12, 8);
    {
        auto top = a.removeFromTop (20);
        master.setBounds (top.removeFromRight (40));
        masterLbl.setBounds (top.removeFromRight (90));
    }
    a.removeFromTop (6);
    auto left = a.removeFromLeft (a.getWidth() / 2 - 8);
    a.removeFromLeft (16);
    auto right = a;

    auto row = [] (juce::Rectangle<int>& area, Caption* cap, Row& r)
    {
        cap->setBounds (area.removeFromTop (14));
        auto rr = area.removeFromTop (26);
        r.val.setBounds (rr.removeFromRight (64));
        r.s.setBounds (rr);
        area.removeFromTop (6);
    };
    {
        auto r = left.removeFromTop (26);
        ns.setBounds (r.removeFromLeft (40));
        r.removeFromLeft (8);
        nsLbl.setBounds (r);
    }
    left.removeFromTop (6);
    row (left, caps[1], vad);
    row (left, caps[2], grace);
    row (left, caps[3], retro);
    row (left, caps[4], mix);

    row (right, caps[0], gain);
    caps[5]->setBounds (right.removeFromTop (14));
    inBox.setBounds (right.removeFromTop (24));
    right.removeFromTop (6);
    caps[6]->setBounds (right.removeFromTop (14));
    outBox.setBounds (right.removeFromTop (24));
    right.removeFromTop (6);
    status.setBounds (right.removeFromTop (46));
    {
        auto btnRow = right.removeFromTop (26);
        refreshBtn.setBounds (btnRow.removeFromLeft (150));
        btnRow.removeFromLeft (8);
        installBtn.setBounds (btnRow.removeFromLeft (150));
    }
    right.removeFromTop (4);
    note.setBounds (right);
}
