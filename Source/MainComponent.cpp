#include "MainComponent.h"
#include "RoomSim.h"
#include "Updater.h"
#include "I18n.h"
#include "IrStore.h"
#include "FilePick.h"

namespace
{
    // Celular: o Android não deixa um app aplicar convolução no áudio dos outros apps, então as abas IR e
    // Sala ficam só no Windows (ver AndroidEq.h). MADCAT_PREVIEW_MOBILE=1 mostra a tela do celular no PC.
   #if JUCE_ANDROID || MADCAT_PREVIEW_MOBILE
    constexpr bool kMobile = true;
   #else
    constexpr bool kMobile = false;
   #endif

    const double rates[] = { 44100, 48000, 88200, 96000, 176400, 192000 };

    juce::String cleanName (const juce::File& f)
    {
        auto n = f.getFileNameWithoutExtension().replaceCharacter ('_', ' ').trim();
        while (n.contains ("  ")) n = n.replace ("  ", " ");
        n = n.substring (0, 48).trim();
        return n.isEmpty() ? "Preset" : n;
    }

    void pill (juce::TextButton& b, const juce::String& icon = {}, bool primary = false)
    {
        if (icon.isNotEmpty()) b.getProperties().set ("icon", icon);
        b.getProperties().set ("primary", primary);
        b.getProperties().set ("bold", true);
    }

    void roundIcon (juce::TextButton& b, const juce::String& icon, const juce::String& tip)
    {
        b.getProperties().set ("round", true);
        b.getProperties().set ("icon", icon);
        b.setTooltip (tip);
    }

    eq::FrCurve toFrCurve (const juce::String& name, const std::vector<double>& v, double offset)
    {
        eq::FrCurve c;
        c.name = name.toStdString();
        const auto& fv = squig::fValues();
        for (size_t i = 0; i < fv.size() && i < v.size(); ++i) c.points.emplace_back (fv[i], v[i] + offset);
        return c;
    }

    // Wavelet: média da curva do preset nas 127 bandas do Wavelet (como o as_graphic_eq do squiglink), pico em 0 dB
    std::vector<std::pair<double, double>> toWavelet (const eq::Preset& p)
    {
        std::vector<double> raw;
        const int nRaw = (int) std::ceil (std::log (20000.0 / 20) / std::log (1.0072));
        for (int i = 0; i < nRaw; ++i) raw.push_back (20 * std::pow (1.0072, i));
        const auto& fs = squig::waveletFrequencies();
        std::vector<std::pair<double, double>> out;
        size_t i = 0;
        for (size_t j = 0; j < fs.size(); ++j)
        {
            const double to = j < fs.size() - 1 ? std::sqrt ((double) fs[j] * fs[j + 1]) : 20000;
            double s = 0; int n = 0;
            for (; i < raw.size() && raw[i] < to; ++i) { s += eq::presetResponseDb (p, raw[i], 48000.0); ++n; }
            out.emplace_back ((double) fs[j], n ? s / n : eq::presetResponseDb (p, fs[j], 48000.0));
        }
        double mx = -1e9;
        for (auto& o : out) mx = std::max (mx, o.second);
        for (auto& o : out) o.second = std::round ((o.second - mx) * 10.0) / 10.0;
        return out;
    }
}

// =============================================================================================
// PresetList

PresetList::PresetList()
{
    view.setViewedComponent (&content, false);
    view.setScrollBarsShown (true, false);
    view.setScrollBarThickness (6);
    addAndMakeVisible (view);
}

SearchField::SearchField()
{
    setTextToShowWhenEmpty (u8 ("Buscar\xe2\x80\xa6"), juce::Colours::grey);
    setIndents (12, 0);
    setJustification (juce::Justification::centredLeft);
    setFont (MadCatLookAndFeel::uiFont (14.0f));
    setSelectAllWhenFocused (false);
    setTitle (u8 ("Buscar\xe2\x80\xa6"));
}

void SearchField::lookAndFeelChanged()
{
    TextEditor::lookAndFeelChanged();
    fieldux::recolour (*this);
    if (auto* l = dynamic_cast<MadCatLookAndFeel*> (&getLookAndFeel()))
        setTextToShowWhenEmpty (u8 ("Buscar\xe2\x80\xa6"), l->palette().mut);
}

void PresetList::setEntries (std::vector<Entry> e)
{
    const int scroll = view.getViewPositionY();
    entries = std::move (e);
    buttons.clear();
    counts.clear();
    notes.clear();
    ren.reset();
    del.reset();
    plus.reset();
    content.removeChildComponent (&emptyNote);
    // os campos de busca que continuam na lista ficam onde estão (com o foco e o cursor); os outros saem
    for (auto it = searches.begin(); it != searches.end();)
    {
        const bool keep = std::any_of (entries.begin(), entries.end(), [&] (const Entry& x) { return x.search && x.id == it->first; });
        if (keep) ++it; else it = searches.erase (it);
    }

    for (auto& en : entries)
    {
        if (en.search)
        {
            auto& f = searches[en.id];
            if (f == nullptr)
            {
                f = std::make_unique<SearchField>();
                f->onTextChange = [this, id = en.id, ed = f.get()]
                {
                    if (onSearch) onSearch (id.fromFirstOccurrenceOf ("xq:", false, false), ed->getText());
                };
            }
            if (f->getText() != en.label) f->setText (en.label, false);
            if (f->getParentComponent() != &content) content.addAndMakeVisible (*f);
            buttons.add (nullptr);
            counts.add (nullptr);
            continue;
        }
        if (en.note)
        {
            auto* l = notes.add (new juce::Label ({}, en.label));
            l->setFont (MadCatLookAndFeel::uiFont (12.5f));
            l->setInterceptsMouseClicks (false, false);
            content.addAndMakeVisible (l);
            buttons.add (nullptr);
            counts.add (nullptr);
            continue;
        }

        auto* b = buttons.add (new juce::TextButton (en.label + (en.modified ? "  *" : "")));
        b->getProperties().set ("align", "left");
        if (en.header)
        {
            b->getProperties().set ("bold", true);
            b->getProperties().set ("trimRight", 34);   // o nome não passa por cima da contagem
            b->setToggleState (en.open, juce::dontSendNotification);
            b->setEnabled (en.enabled);
            b->onClick = [this, id = en.id] { if (onToggleGroup) onToggleGroup (id); };
        }
        else
        {
            b->getProperties().set ("dashed", en.user);
            b->setToggleState (en.selected, juce::dontSendNotification);
            b->setEnabled (en.enabled);
            b->onClick = [this, id = en.id] { if (onPick) onPick (id); };
        }
        if (en.tip.isNotEmpty()) b->setTooltip (en.tip);
        content.addAndMakeVisible (b);

        if (en.count.isNotEmpty() || en.header)
        {
            auto* c = counts.add (new juce::Label ({}, en.count));
            c->setFont (MadCatLookAndFeel::uiFont (12.0f));
            c->setJustificationType (juce::Justification::centredRight);
            c->setInterceptsMouseClicks (false, false);
            content.addAndMakeVisible (c);
        }
        else counts.add (nullptr);   // presets: sem contagem (listas grandes dos ocultos montam bem mais rápido)

        if (en.user && en.selected)
        {
            ren = std::make_unique<juce::TextButton>();
            roundIcon (*ren, "pencil", u8 ("Renomear"));
            ren->getProperties().set ("solid", true);
            ren->onClick = [this, id = en.id] { if (onRename) onRename (id); };
            del = std::make_unique<juce::TextButton>();
            roundIcon (*del, "x", u8 ("Apagar"));
            del->getProperties().set ("solid", true);
            del->onClick = [this, id = en.id] { if (onDelete) onDelete (id); };
            content.addAndMakeVisible (*ren);
            content.addAndMakeVisible (*del);
            ren->getProperties().set ("row", buttons.size() - 1);
            b->getProperties().set ("trimRight", 44);
        }
        if (inPage && en.header && en.id == "grp:cus")
        {
            plus = std::make_unique<juce::TextButton>();
            roundIcon (*plus, "plus", u8 ("Salva como um preset novo, com nome."));
            plus->getProperties().set ("solid", true);
            plus->onClick = [this] { if (onAddCustom) onAddCustom(); };
            plus->getProperties().set ("row", buttons.size() - 1);
            content.addAndMakeVisible (*plus);
        }
    }
    const bool noCustom = inPage && ! entries.empty() && entries.back().id == "grp:cus" && entries.back().open;
    if (noCustom)
    {
        emptyNote.setText (u8 ("Nenhum Custom ainda: use o + ou o Salvar."), juce::dontSendNotification);
        emptyNote.setFont (MadCatLookAndFeel::uiFont (12.5f));
        content.addAndMakeVisible (emptyNote);
    }
    layout();
    view.setViewPosition (0, scroll);
}

void PresetList::layout()
{
    const int w = view.getWidth() - (inPage ? 0 : 8);
    int y = 0, nt = 0;
    const auto& pal = static_cast<MadCatLookAndFeel&> (getLookAndFeel()).palette();
    for (int i = 0; i < (int) entries.size(); ++i)
    {
        const auto& en = entries[(size_t) i];
        const int indent = en.level * 10;
        if (en.search)
        {
            if (auto it = searches.find (en.id); it != searches.end())
                it->second->setBounds (indent, y, w - indent, 32);
            y += 32 + 4;
            continue;
        }
        if (en.note)
        {
            if (auto* l = notes[nt++])
            {
                l->setColour (juce::Label::textColourId, pal.mut);
                l->setBounds (indent, y, w - indent, 22);
            }
            y += 22 + 4;
            continue;
        }
        const int h = en.header ? (en.level == 0 ? 38 : 32) : 32;
        auto r = juce::Rectangle<int> (indent, y, w - indent, h);
        buttons[i]->setBounds (r);
        if (auto* c = counts[i])
        {
            c->setBounds (r.withTrimmedRight (12).removeFromRight (40));
            c->setColour (juce::Label::textColourId, (en.open ? pal.acf : pal.mut).withAlpha (0.8f));
        }
        if (ren != nullptr && (int) ren->getProperties()["row"] == i)
        {
            del->setBounds (r.getRight() - 27, y + 5, 22, 22);
            ren->setBounds (r.getRight() - 53, y + 5, 22, 22);
        }
        if (plus != nullptr && (int) plus->getProperties()["row"] == i)
        {
            plus->setBounds (r.getRight() - 34, y + 4, 30, 30);
            if (auto* c = counts[i]) c->setBounds (r.withTrimmedRight (42).removeFromRight (40));
        }
        y += h + 4;
    }
    if (emptyNote.getParentComponent() != nullptr)
    {
        emptyNote.setColour (juce::Label::textColourId, pal.mut);
        emptyNote.setBounds (10, y, w - 10, 22);
        y += 26;
    }
    content.setSize (juce::jmax (0, w), y);
}

void PresetList::resized()
{
    view.setBounds (getLocalBounds());
    layout();
}

// =============================================================================================
// MainComponent

MainComponent::MainComponent()
{
    setLookAndFeel (&lnf);
    juce::LookAndFeel::setDefaultLookAndFeel (&lnf);
    filepick::onError() = [this] (const juce::String& m) { toast (m, true); };
    // Android: .csv e .madcatotr não estão na tabela de tipos do JUCE; sem isso a tela de salvar recebia "*/*".
    juce::FileChooser::registerCustomMimeTypeForFileExtension ("text/csv", "csv");
    juce::FileChooser::registerCustomMimeTypeForFileExtension ("application/octet-stream", "madcatotr");
    state = store::load();
    setWantsKeyboardFocus (true);

    // imagem do gato ao fundo, como no MadCatEQ
    {
        auto img = juce::ImageCache::getFromMemory (BinaryData::cat_jpg, BinaryData::cat_jpgSize);
        if (img.isValid())
        {
            catMask = juce::Image (juce::Image::ARGB, img.getWidth(), img.getHeight(), true);
            for (int y = 0; y < img.getHeight(); ++y)
                for (int x = 0; x < img.getWidth(); ++x)
                {
                    const auto c = img.getPixelAt (x, y);
                    const int a = juce::jlimit (0, 255, (int) ((255.0f - c.getBrightness() * 255.0f - 28.0f) * 255.0f / 227.0f));
                    catMask.setPixelAt (x, y, juce::Colour::fromRGBA (255, 255, 255, (juce::uint8) a));
                }
        }
    }

    // cabeçalho
    roundIcon (themeLight, "sun", u8 ("Modo claro (clique de novo para seguir o Windows)."));
    roundIcon (themeDark, "moon", u8 ("Modo escuro (clique de novo para seguir o Windows)."));
    roundIcon (gear, "gear", u8 ("Configurações."));
    themeLight.onClick = [this] { state.theme = state.theme == "light" ? "system" : "light"; applyTheme(); savePending = true; };
    themeDark.onClick = [this] { state.theme = state.theme == "dark" ? "system" : "dark"; applyTheme(); savePending = true; };
    gear.onClick = [this] { showGearMenu(); };
    for (auto* b : { &themeLight, &themeDark, &gear }) addAndMakeVisible (*b);

    // linha de estado
    pill (apoBtn, "power");
    apoBtn.onClick = [this] { onApoButton(); };
    pill (eqOnBtn);
    eqOnBtn.setClickingTogglesState (true);
    eqOnBtn.setToggleState (state.eqOn, juce::dontSendNotification);
    eqOnBtn.setTooltip (u8 ("Liga e desliga o EQ e as IRs (bypass) sem perder os ajustes."));
    eqOnBtn.onClick = [this]
    {
        state.eqOn = eqOnBtn.getToggleState();
        eqOnBtn.setButtonText (state.eqOn ? u8 ("EQ ligado") : u8 ("EQ desligado"));
        graph.setEqOn (state.eqOn);
        workChanged (false);
    };
    eqOnBtn.setButtonText (state.eqOn ? u8 ("EQ ligado") : u8 ("EQ desligado"));
    othersBtn.getProperties().set ("dashed", true);
    othersBtn.onClick = [this] { onOthersButton(); };
    for (auto* b : { &apoBtn, &eqOnBtn, &othersBtn }) addAndMakeVisible (*b);
    pill (outBtn, "headphones");
    outBtn.onClick = [this] { onOutButton(); };
    addChildComponent (outBtn);

    for (int i = 0; i < (int) std::size (rates); ++i)
        rateBox.addItem (u8 ("Taxa ") + juce::String (rates[i] / 1000.0, ((int) rates[i] % 1000) != 0 ? 1 : 0) + " kHz", i + 1);
    for (int i = 0; i < (int) std::size (rates); ++i)
        if (std::abs (rates[i] - state.graphRate) < 1) rateBox.setSelectedId (i + 1, juce::dontSendNotification);
    if (rateBox.getSelectedId() == 0) rateBox.setSelectedId (2, juce::dontSendNotification);
    rateBox.setTooltip (u8 ("Taxa de amostragem do dispositivo no Windows (Configurações de som > dispositivo > Formato).\n")
                            + u8 ("O Equalizer APO calcula os filtros nessa taxa e as IRs precisam dela; o gráfico usa a mesma."));
    rateBox.onChange = [this]
    {
        state.graphRate = rates[rateBox.getSelectedId() - 1];
        graph.setSampleRate (state.graphRate);
        irPanel.setItems (&state.irs, state.graphRate);
        refreshPreamp();
        applyPending = true;
        savePending = true;
    };
    addAndMakeVisible (rateBox);

    // lateral
    pill (frBtn, "headphones", true);
    frBtn.onClick = [this] { loadFr(); };
    roundIcon (frClear, "x", u8 ("Tirar a FR do fone."));
    frClear.onClick = [this] { clearFr(); };
    addAndMakeVisible (frBtn);
    addChildComponent (frClear);
    imgSlot.onClick = [this] { if (imgSlot.image.isValid()) phoneImageMenu(); else pickPhoneImage(); };
    imgSlot.onDrop = [this] (const juce::File& f) { setPhoneImage (f); };
    addAndMakeVisible (imgSlot);
    refreshPhoneImage();

    presets.onPick = [this] (const juce::String& id)
    {
        // tocar no preset ligado desliga (não há o item Flat na lista; o reset do gráfico também zera)
        selectPreset (id == state.selectedId ? store::builtIns().front().id : id);
    };
    presets.onAddCustom = [this] { savePreset (true); };
    presets.setInPage (kMobile);
    presets.onRename = [this] (const juce::String& id) { renamePreset (id); };
    presets.onDelete = [this] (const juce::String& id) { deletePreset (id); };
    presets.onToggleGroup = [this] (const juce::String& id)
    {
        const auto g = id.fromFirstOccurrenceOf ("grp:", false, false);
        if (g.startsWith ("xf:"))   // pasta de marca do HuiHiFi (ocultos): não fica gravada, como no MadCatEQ
        {
            if (xfOpen.count (g) > 0) xfOpen.erase (g); else xfOpen.insert (g);
            refreshPresetList();
            return;
        }
        if (state.openGroups.contains (g)) state.openGroups.removeString (g); else state.openGroups.add (g);
        refreshPresetList();
        savePending = true;
    };
    presets.onSearch = [this] (const juce::String& g, const juce::String& text)
    {
        xQuery[g] = text;
        refreshPresetList();
    };
    addAndMakeVisible (presets);

    // pata do título (easter egg do MadCatEQ): libera os presets ocultos
    egg.isMad = [this] { return state.mad; };
    egg.onUnlock = [this]
    {
        state.mad = true;
        savePending = true;
        targets::hidden();
        refreshMad();
    };
    addAndMakeVisible (egg.button);

    // gráfico
    graph.setPreset (&state.work);
    graph.setSampleRate (state.graphRate);
    graph.setEqOn (state.eqOn);
    graph.onSelect = [this] (int i) { bands.setSelected (i); };
    graph.onEdit = [this] (bool) { bands.refresh(); workChanged (false); };
    graph.onAdd = [this] (double f, double gdb) { addBand (f, gdb); };
    graph.onMenu = [this] (int i, juce::Point<int> p) { showBandMenu (i, p); };
    addAndMakeVisible (graph);
    roundIcon (csvBtn, "download", u8 ("Baixar a curva do gráfico (.csv): EQ, EQ com preamp e, com a FR carregada, o fone com o EQ.\n")
                                       + u8 ("Use para comparar com a medição em loopback (REW)."));
    csvBtn.onClick = [this] { if (frDisp.empty()) exportCurveCsv(); else exportResultCsv(); };
    addAndMakeVisible (csvBtn);

    // âncora do preset (volta ao original do preset selecionado) e reset (flat, preamp 0), como no MadCatEQ
    roundIcon (anchorBtn, "anchor", u8 ("Âncora do preset: volta aos parâmetros originais do preset. Clique de novo para voltar à sua última edição (A/B, no mesmo volume)."));
    anchorBtn.setClickingTogglesState (false);
    anchorBtn.onClick = [this] { toggleAnchor(); };
    addChildComponent (anchorBtn);
    roundIcon (resetBtn, "undo", u8 ("Reset: bandas zeradas (flat) e preamp 0 dB. A âncora volta ao original."));
    resetBtn.onClick = [this]
    {
        easyCancel();
        auto flat = store::builtIns().front().preset;
        state.work.bands = flat.bands;
        state.work.graphic.clear();
        state.work.preamp = 0;
        graph.setSelected (0);
        workChanged (true);
        toast (u8 ("Flat e preamp 0. A âncora volta ao original."));
    };
    addAndMakeVisible (resetBtn);
    roundIcon (diskBtn, "save", u8 ("Salva em Custom o que está no gráfico, já com nome.\nCom um Custom selecionado, atualiza esse Custom."));
    diskBtn.getProperties().set ("solid", true);
    diskBtn.onClick = [this] { quickSave(); };
    addAndMakeVisible (diskBtn);

    // preamp
    preSlider.setSliderStyle (kMobile ? juce::Slider::LinearHorizontal : juce::Slider::LinearVertical);
    preSlider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    preSlider.setRange (-30.0, 6.0, 0.1);
    preSlider.setDoubleClickReturnValue (true, 0.0);
    preSlider.setTooltip (u8 ("Preamp (ganho antes do EQ). Duplo clique = 0 dB.\nUse Auto para evitar clipping."));
    preSlider.onValueChange = [this]
    {
        state.work.preamp = std::round (preSlider.getValue() * 10.0) / 10.0;
        preNum.setValue (state.work.preamp, 1);
        workChanged (false);
    };
    preNum.minV = -30; preNum.maxV = 6; preNum.step = 0.1;
    preNum.onCommit = [this] (double v) { preSlider.setValue (v, juce::sendNotificationSync); };
    preAuto.setTooltip (u8 ("Preamp automático: o suficiente para o pico da curva ficar em 0 dB."));
    preAuto.onClick = [this] { preSlider.setValue (eq::autoPreamp (state.work, state.graphRate), juce::sendNotificationSync); };
    for (juce::Component* c : { (juce::Component*) &preSlider, (juce::Component*) &preNum, (juce::Component*) &preAuto }) addAndMakeVisible (c);

    // abas
    for (auto* t : { &tabBands, &tabAuto, &tabEasy, &tabIr, &tabRoom })
    {
        t->getProperties().set ("bold", true);
        addAndMakeVisible (*t);
    }
    tabBands.onClick = [this] { setTab ("bands"); };
    tabAuto.onClick = [this] { setTab ("auto"); };
    tabEasy.onClick = [this] { setTab ("easy"); };
    tabIr.onClick = [this] { setTab ("ir"); };
    tabRoom.onClick = [this] { setTab ("room"); };
    tabRoom.setTooltip (u8 ("Simulação de monitores: ouça o fone como duas caixas de som em uma sala real."));
    tabAuto.setTooltip (u8 ("Auto EQ (o mesmo do squiglink): gera bandas a partir da FR do fone e de um target.\n")
                            + u8 ("Também ajusta as restrições e a normalização dos presets dos targets."));
    tabEasy.setTooltip (u8 ("EasyEQ: escolha o estilo de cada região; o clique já aplica, e outro clique desliga."));
    tabIr.setTooltip (u8 ("Respostas ao impulso (.wav) aplicadas pelo Equalizer APO antes do EQ."));
    if (kMobile)   // no Android não há IRs nem salas (só o EQ global)
    {
        tabIr.setVisible (false);
        tabRoom.setVisible (false);
    }

    // bandas
    bands.setPreset (&state.work);
    bands.onSelect = [this] (int i) { graph.setSelected (i); };
    bands.onEdit = [this] { bands.refresh(); workChanged (false); };
    bands.onAdd = [this] { addBand (1000.0, 0.0); };
    addAndMakeVisible (bands);
    waveletLbl.setFont (MadCatLookAndFeel::uiFont (13.0f));
    addChildComponent (waveletLbl);
    waveletDel.setTooltip (u8 ("Tira a curva Wavelet (GraphicEQ) e deixa só as bandas."));
    waveletDel.onClick = [this] { state.work.graphic.clear(); workChanged (true); };
    addChildComponent (waveletDel);

    // Auto EQ
    if (state.aqManualMode == "def") state.aqManual = AqConstraints::squigDefault();      // padrões sem limite de bandas
    if (state.aqManualMode == "auto") state.aqManual = AqConstraints::autoEqDefault();
    autoPanel.setManual (state.aqManual, state.aqManualMode);
    autoPanel.setPresetsConstraints (state.aqPresets);
    autoPanel.setNv (state.nvo);
    autoPanel.setTargetChoice (state.tgId, state.tgId.isEmpty() ? state.tgName : juce::String());
    autoPanel.onTargetPicked = [this] (const juce::String& id)
    {
        for (auto& t : targets::all())
            if (t.id() == id) { state.tgId = id; state.tgName = t.name; state.tgGrid = t.v; }
        refreshTargetOverlay();
        savePending = true;
    };
    autoPanel.onLoadTarget = [this] { loadTargetFile(); };
    autoPanel.onClearTarget = [this]
    {
        state.tgId.clear(); state.tgName.clear(); state.tgGrid.clear();
        autoPanel.setTargetChoice ({}, {});
        refreshTargetOverlay();
        savePending = true;
    };
    autoPanel.onRunManual = [this] { runManualAutoEq(); };
    autoPanel.onChanged = [this]
    {
        state.aqManual = autoPanel.manual();
        state.aqManualMode = autoPanel.manualMode();
        state.aqPresets = autoPanel.presetsConstraints();
        refreshAutoEqStatus();
        savePending = true;
    };
    autoPanel.onNvChanged = [this]
    {
        state.nvo = autoPanel.nv();
        refreshFrDisplay();
        refreshAutoEqStatus();
        savePending = true;
    };
    autoPanel.onRecalc = [this]
    {
        state.aqPresets = autoPanel.presetsConstraints();
        state.nvo = autoPanel.nv();
        if (state.fr.empty()) { toast (u8 ("Carregue a FR do seu fone primeiro."), true); return; }
        startPresetCalc (true);
    };
    autoPanel.setPresetsBlockVisible (! kMobile);
    addChildComponent (autoPanel);

    // EasyEQ
    easyPanel.onPick = [this] (int area, int option) { easyPick (area, option); };
    easyPanel.onRig = [this] (bool r5128) { state.ez5128 = r5128; savePending = true; easyReapply(); startEasyCalc(); refreshEasy(); };
    easyPanel.onAdd = [this] (bool on) { easySetAdd (on); };
    addChildComponent (easyPanel);

    // IR
    irPanel.setItems (&state.irs, state.graphRate);
    irPanel.onAdd = [this] { addIr(); };
    irPanel.onChanged = [this] { applyPending = true; savePending = true; lastChangeMs = juce::Time::getMillisecondCounter(); };
    addChildComponent (irPanel);

    roomPanel.setState (state.roomId, state.roomAmount, state.roomOn);
    roomPanel.onChanged = [this]
    {
        state.roomId = roomPanel.roomId();
        state.roomAmount = roomPanel.amount();
        state.roomOn = roomPanel.roomOn();
        applyPending = true; savePending = true; lastChangeMs = juce::Time::getMillisecondCounter();
    };
    addChildComponent (roomPanel);

    // barra
    pill (saveBtn, {}, true);
    saveBtn.setTooltip (u8 ("Salva o que está na tela.\nCom um preset seu selecionado, atualiza esse preset; senão cria um novo.  (Ctrl+S)"));
    // celular: o Salvar sempre cria um Custom novo; quem salva por cima é o disquete do gráfico
    saveBtn.onClick = [this] { if (kMobile) saveAsNew(); else savePreset (false); };
    saveAsBtn.setTooltip (u8 ("Salva como um preset novo, com nome."));
    saveAsBtn.onClick = [this] { savePreset (true); };
    importBtn.setTooltip (u8 (".txt de PEQ (AutoEQ ParametricEQ, Squiglink, Equalizer APO) ou Wavelet (GraphicEQ).\nCada arquivo vira um preset."));
    importBtn.onClick = [this] { importFiles(); };
    exportBtn.setTooltip (u8 ("Exporta o que está na tela: PEQ (Equalizer APO) ou Wavelet (GraphicEQ)."));
    exportBtn.onClick = [this] { exportMenu(); };
    for (auto* b : { &saveBtn, &saveAsBtn, &importBtn, &exportBtn }) { b->getProperties().set ("bold", true); addAndMakeVisible (*b); }

    clipLbl.setFont (MadCatLookAndFeel::uiFont (13.0f));
    clipLbl.setJustificationType (juce::Justification::centredRight);
    addAndMakeVisible (clipLbl);

    toastLbl.setJustificationType (juce::Justification::centred);
    toastLbl.setFont (MadCatLookAndFeel::uiFont (14.0f));
    addChildComponent (toastLbl);
    busyLbl.setJustificationType (juce::Justification::centred);
    busyLbl.setFont (MadCatLookAndFeel::uiFont (16.0f, true));
    busyLbl.setColour (juce::Label::backgroundColourId, juce::Colour (0x99000000));
    busyLbl.setColour (juce::Label::textColourId, juce::Colours::white);
    addChildComponent (busyLbl);

    if (kMobile) setupPage();
    egg.attach (*this);   // tela escura e balão por cima de tudo (fora da página do celular)

    calc.onProgress = [this] { onCalcProgress(); };
    calc.onOne = [this] (const juce::String& id, const eq::Preset& p, const juce::String& sig) { onOneDone (id, p, sig); };
    easyCalc.onProgress = [this] { onEasyProgress(); };

    juce::Desktop::getInstance().addDarkModeSettingListener (this);
    applyTheme();

    // presets dos targets: usa o cache se a FR e as restrições não mudaram
    if (! state.fr.empty())
    {
        const auto sig = PresetCalculator::makeSignature (state.fr, state.aqPresets, state.nvo);
        const bool allThere = std::all_of (targets::all().begin(), targets::all().end(), [this] (const targets::Target& t) { return state.tgCache.count (t.id()) > 0; });
        if (sig == state.tgCacheSig && allThere)
        {
            calc.results = state.tgCache;
            calc.signature = sig;
        }
        else
            startPresetCalc (true);

        const auto ezSig = EasyCalculator::makeSignature (state.fr);
        if (ezSig == state.ezCacheSig && ! state.ezCache.empty())
        {
            easyCalc.results = state.ezCache;
            easyCalc.signature = ezSig;
        }
        startEasyCalc();
    }
    refreshFrDisplay();

    graph.setSelected (0);
    bands.setSelected (0);
    setTab (state.tab);

    if (state.updMode == "auto" && juce::Time::currentTimeMillis() - state.updLast >= updater::kAutoIntervalMs)
        juce::Timer::callAfterDelay (1500, [safe = juce::Component::SafePointer<MainComponent> (this)]
        {
            if (safe != nullptr) safe->checkUpdate (false);
        });
    refreshMad();
    refreshTitle();
    refreshPreamp();
    refreshWaveletBar();
    refreshAutoEqStatus();
    refreshEasy();
    apo.refresh();
    refreshApoUi();
    applyPending = true;

    setSize (1080, 860);
    startTimer (20);
}

MainComponent::~MainComponent()
{
    filepick::onError() = nullptr;
    stopTimer();
    calc.stop();
    easyCalc.stop();
    saveNow();
    juce::Desktop::getInstance().removeDarkModeSettingListener (this);
    juce::LookAndFeel::setDefaultLookAndFeel (nullptr);
    setLookAndFeel (nullptr);
}

void MainComponent::saveNow()
{
    store::save (state);
    savePending = false;
}

// ---------------------------------------------------------------------------------------------
// estado

std::optional<StoredPreset> MainComponent::findPreset (const juce::String& id) const
{
    for (auto& p : store::builtIns()) if (p.id == id) return p;
    for (auto& r : targets::raws())
        if (r.id() == id) { StoredPreset s; s.id = id; s.builtIn = true; s.preset = r.preset; return s; }
    if (id.startsWith ("tg:"))
    {
        auto it = calc.results.find (id);
        if (it == calc.results.end()) return std::nullopt;
        StoredPreset s; s.id = id; s.builtIn = true; s.preset = it->second;
        return s;
    }
    for (auto& p : state.presets) if (p.id == id) return p;
    return std::nullopt;
}

StoredPreset* MainComponent::findUser (const juce::String& id)
{
    for (auto& p : state.presets) if (p.id == id) return &p;
    return nullptr;
}

bool MainComponent::isModified() const
{
    const auto p = findPreset (state.selectedId);
    if (! p) return true;
    return ! (p->preset.bands == state.work.bands) || p->preset.graphic != state.work.graphic
           || std::abs (p->preset.preamp - state.work.preamp) > 0.005;
}

void MainComponent::workChanged (bool structural)
{
    // editar com a âncora ligada: isso vira a nova "última edição"; a âncora continua sendo o preset original
    if (anchorOn && ! anchorApplying)
    {
        anchorOn = false;
        anchorBtn.setToggleState (false, juce::dontSendNotification);
    }
    // mudança feita pela pessoa: a tela passa a valer para a saída atual
    if (! outApplying && outDev.key.isNotEmpty()) state.outKey = outDev.key;
    if (structural)
    {
        bands.setPreset (&state.work);
        graph.setSelected (juce::jlimit (0, juce::jmax (0, (int) state.work.bands.size() - 1), graph.getSelected()));
        bands.setSelected (graph.getSelected());
        refreshWaveletBar();
        if (kMobile) layoutPage();   // a tabela cresce com as bandas
    }
    graph.repaint();
    refreshTitle();
    refreshPreamp();
    refreshEasy();
    applyPending = true;
    savePending = true;
    lastChangeMs = juce::Time::getMillisecondCounter();
}

static double levelDb (const eq::Preset& p, double fs)
{
    // volume percebido aproximado: média de potência da curva (com preamp) entre 200 Hz e 8 kHz
    double sum = 0; int n = 0;
    for (double f = 200.0; f <= 8000.0; f *= std::pow (2.0, 1.0 / 12.0), ++n)
        sum += std::pow (10.0, (eq::presetResponseDb (p, f, fs) + p.preamp) / 10.0);
    return 10.0 * std::log10 (sum / juce::jmax (1, n));
}

double MainComponent::anchorMatchDb() const
{
    if (! anchorOn) return 0.0;
    double g = levelDb (anchorEdit, state.graphRate) - levelDb (state.work, state.graphRate);
    // só sobe até onde o original não clipa
    const double room = -(eq::peakDb (state.work, state.graphRate) + state.work.preamp);
    return juce::jmin (g, juce::jmax (0.0, room));
}

void MainComponent::toggleAnchor()
{
    const auto p = findPreset (state.selectedId);
    if (! p) return;
    const juce::ScopedValueSetter<bool> applying (anchorApplying, true);
    easyCancel();
    if (! anchorOn)
    {
        anchorEdit = state.work;
        state.work = p->preset;
        anchorOn = true;
    }
    else
    {
        state.work = anchorEdit;
        anchorOn = false;
    }
    anchorBtn.setToggleState (anchorOn, juce::dontSendNotification);
    graph.setSelected (0);
    workChanged (true);
    if (anchorOn)
    {
        const double g = anchorMatchDb();
        toast (u8 ("Âncora: preset original") + (std::abs (g) >= 0.1 ? u8 (" (volume igualado à edição: ") + juce::String (g, 1) + " dB)" : juce::String())
               + u8 (". Clique de novo para voltar à sua edição."));
    }
    else toast (u8 ("De volta à sua última edição."));
}

void MainComponent::selectPreset (const juce::String& id)
{
    const auto p = findPreset (id);
    wantPreset.clear();
    if (! p)
    {
        // oculto (pata do título): o PEQ só é calculado no toque
        if (id.startsWith ("tg:") && targets::find (id.fromFirstOccurrenceOf ("tg:", false, false).upToFirstOccurrenceOf (":", false, false),
                                                    id.fromFirstOccurrenceOf ("tg:", false, false).fromFirstOccurrenceOf (":", false, false)) == nullptr)
        {
            if (state.fr.empty() || xJob == id) return;
            if (auto* t = targets::findById (id))
            {
                xJob = wantPreset = id;
                calc.computeOne (*t, state.fr, state.aqPresets, state.nvo);
                refreshPresetList();
            }
            return;
        }
        // target ainda não calculado: passa na frente e entra assim que ficar pronto
        if (id.startsWith ("tg:") && calc.running())
        {
            wantPreset = id;
            calc.rush (id);
            toast (u8 ("Calculando: ") + id.fromLastOccurrenceOf (":", false, false));
        }
        return;
    }
    easyCancel();
    state.selectedId = id;
    genName.clear();
    state.work = p->preset;
    graph.setSelected (0);
    workChanged (true);
    refreshPresetList();
    refreshTargetOverlay();
}

void MainComponent::refreshPresetList()
{
    std::vector<PresetList::Entry> e;
    const bool hasFr = ! state.fr.empty();
    const bool mod = isModified();

    auto item = [&] (const juce::String& id, const juce::String& label, int level, bool enabled, bool user, const juce::String& tip = {})
    {
        PresetList::Entry x;
        x.id = id; x.label = label; x.level = level; x.enabled = enabled; x.user = user; x.tip = tip;
        x.selected = id == state.selectedId;
        x.modified = x.selected && mod;
        e.push_back (x);
    };
    auto header = [&] (const juce::String& g, const juce::String& label, int level, int count, const juce::String& extra = {}, bool enabled = true)
    {
        PresetList::Entry x;
        x.id = "grp:" + g; x.label = label; x.level = level; x.header = true; x.enabled = enabled;
        x.open = enabled && (g.startsWith ("xf:") ? xfOpen.count (g) > 0 : state.openGroups.contains (g));
        x.count = extra.isNotEmpty() ? extra : juce::String (count);
        e.push_back (x);
        return x.open;
    };

    const juce::String lockTip = hasFr ? u8 ("Ainda calculando. Clique para calcular este agora.") : u8 ("Carregue a FR do seu fone para calcular este preset.");
    auto targetItems = [&] (const juce::String& g, int level)
    {
        for (auto& t : targets::all())
            if (t.group == g)
            {
                const bool ready = calc.results.count (t.id()) > 0;
                item (t.id(), t.name, level, hasFr, false, ready ? u8 ("Auto EQ da sua FR para o target ") + t.name + "." : lockTip);
            }
    };
    auto countGroup = [&] (const juce::String& g)
    {
        int n = 0;
        for (auto& t : targets::all()) if (t.group == g) ++n;
        for (auto& r : targets::raws()) if (r.group == g) ++n;
        return n;
    };

    // ocultos (pata do título): por grupo, na ordem do arquivo
    static std::map<juce::String, std::vector<const targets::Target*>> byGroup;
    if (state.mad && byGroup.empty())
        for (auto& t : targets::hidden()) byGroup[t.group].push_back (&t);
    auto hiddenCount = [&] (const juce::String& g) { auto it = byGroup.find (g); return it == byGroup.end() ? 0 : (int) it->second.size(); };
    auto hiddenItem = [&] (const targets::Target* t, int level)
    {
        const bool busy = xJob == t->id();
        item (t->id(), t->name + (busy ? u8 (" \xe2\x80\xa6") : juce::String()), level, hasFr, false,
              (t->folder.isNotEmpty() ? t->folder + "\n" : juce::String()) + t->name + "\n" + u8 ("PEQ calculado da FR do seu fone ao tocar."));
    };
    auto hiddenSub = [&] (const targets::Sub& s, int level)
    {
        const auto& L = byGroup[s.group];
        if (! header (s.group, s.label, level, (int) L.size(), hasFr ? juce::String() : juce::String (" "), hasFr)) return;
        const auto q = xQuery[s.group];
        if (L.size() > 40)
        {
            PresetList::Entry x;
            x.id = "xq:" + s.group; x.label = q; x.level = level + 1; x.search = true;
            e.push_back (x);
        }
        juce::StringArray words;
        words.addTokens (q.toLowerCase(), " \t", "");
        words.removeEmptyStrings();
        if (! words.isEmpty())
        {
            int n = 0;
            for (auto* t : L)
            {
                const auto txt = (t->folder + " " + t->name).toLowerCase();
                bool all = true;
                for (auto& w : words) if (! txt.contains (w)) { all = false; break; }
                if (! all) continue;
                hiddenItem (t, level + 1);
                if (++n >= 300) break;
            }
            if (n == 0)
            {
                PresetList::Entry x;
                x.id = "xn:" + s.group; x.label = u8 ("Nada encontrado."); x.level = level + 1; x.note = true;
                e.push_back (x);
            }
            return;
        }
        if (s.group != "mdh") { for (auto* t : L) hiddenItem (t, level + 1); return; }
        // HuiHiFi: por marca
        std::vector<std::pair<juce::String, std::vector<const targets::Target*>>> F;
        for (auto* t : L)
        {
            if (F.empty() || F.back().first != t->folder) F.push_back ({ t->folder, {} });
            F.back().second.push_back (t);
        }
        for (auto& [f, l] : F)
            if (header ("xf:" + f, f, level + 1, (int) l.size()))
                for (auto* t : l) hiddenItem (t, level + 2);
    };

    for (auto& b : targets::brands())
    {
        const auto xs = state.mad ? b.hidden : std::vector<targets::Sub>();
        int total = 0;
        if (b.subs.empty()) total = countGroup (b.id);
        else for (auto& s : b.subs) total += countGroup (s.group);
        for (auto& s : xs) total += hiddenCount (s.group);
        if (total == 0) continue;
        juce::String progress;   // celular, como no MadCatEQ: prontos/total enquanto calcula
        if (kMobile && calc.running())
        {
            int ready = total, pend = 0;
            for (auto& t : targets::all())
            {
                const bool in = t.group == b.id || std::any_of (b.subs.begin(), b.subs.end(), [&] (auto& x) { return x.group == t.group; });
                if (in && calc.results.count (t.id()) == 0) ++pend;
            }
            if (pend > 0) progress = juce::String (ready - pend) + "/" + juce::String (total);
        }
        if (! header (b.id, b.label, 0, total, progress)) continue;

        if (b.subs.empty())
        {
            for (auto& r : targets::raws()) if (r.group == b.id) item (r.id(), r.name, 1, true, false);
            const int own = countGroup (b.id);
            if (xs.empty() || own == 0) targetItems (b.id, 1);
            else if (header (b.id + ":t", "Targets", 1, own))   // liberados os ocultos: os targets da marca numa subaba, como no MadCatEQ
                targetItems (b.id, 2);
        }
        else
            for (auto& s : b.subs)
                if (header (s.group, s.label, 1, countGroup (s.group)))
                    targetItems (s.group, 2);
        for (auto& s : xs) hiddenSub (s, 1);
    }

    if (header ("cus", u8 ("Custom"), 0, (int) state.presets.size()))
        for (auto& p : state.presets)
            item (p.id, u8 (p.preset.name), 1, true, true, u8 ("Clique para carregar. Lápis = renomear, x = apagar."));

    presets.setEntries (std::move (e));
    if (kMobile) layoutPage();   // a altura da lista muda a página
}

void MainComponent::refreshMad()
{
    if (kMobile && tabPresets.getProperties()["claw"] != juce::var (state.mad))
    {
        tabPresets.getProperties().set ("claw", state.mad);
        tabPresets.repaint();
    }
    refreshPresetList();
}

void MainComponent::onOneDone (const juce::String& id, const eq::Preset& p, const juce::String& sig)
{
    if (xJob == id) xJob.clear();
    // trocou a FR, as restrições ou a normalização no meio: vale o próximo toque
    if (sig != PresetCalculator::makeSignature (state.fr, state.aqPresets, state.nvo)) { refreshPresetList(); return; }
    if (sig == calc.signature) calc.results[id] = p;
    if (sig == state.tgCacheSig) { state.tgCache[id] = p; savePending = true; }
    if (wantPreset == id)
    {
        if (calc.results.count (id) > 0) { selectPreset (id); return; }
        // sem o cálculo dos targets valendo (ainda não começou): aplica direto
        wantPreset.clear();
        easyCancel();
        state.selectedId = {};
        genName = p.name;
        state.work = p;
        graph.setSelected (0);
        workChanged (true);
    }
    refreshPresetList();
}

void MainComponent::refreshTitle()
{
    const auto p = findPreset (state.selectedId);
    juce::String t;
    if (p) t = p->builtIn && state.selectedId.startsWith ("tg:") ? targets::groupLabel (state.selectedId.fromFirstOccurrenceOf ("tg:", false, false).upToFirstOccurrenceOf (":", false, false)) + " / " + u8 (p->preset.name)
                                                                 : u8 (p->preset.name);
    else t = genName.isNotEmpty() ? genName : u8 (state.work.name);
    if (state.selectedId.startsWith ("builtin:") && ! isModified()) t = u8 ("Sem EQ");
    if (! p) t << u8 (" (não salvo)");
    else if (isModified()) t << u8 (" (alterado, não salvo)");
    if (! state.work.graphic.empty()) t << u8 ("  ·  Wavelet");
    graph.setTitle (t);

    anchorBtn.setVisible ((anchorOn || isModified()) && findPreset (state.selectedId).has_value());

    static int lastMod = -1;
    const int m = isModified() ? 1 : 0;
    if (lastMod != m) { lastMod = m; refreshPresetList(); }
}

void MainComponent::refreshPreamp()
{
    preSlider.setValue (state.work.preamp, juce::dontSendNotification);
    preNum.setValue (state.work.preamp, 1);
    const double peak = eq::peakDb (state.work, state.graphRate) + state.work.preamp;
    const auto& pal = lnf.palette();
    if (! state.eqOn)
        clipLbl.setText ({}, juce::dontSendNotification);
    else if (peak > 0.05)
    {
        clipLbl.setText (u8 ("Pico +") + juce::String (peak, 1) + (kMobile ? u8 (" dB: clipa") : u8 (" dB: pode clipar (use Auto)")), juce::dontSendNotification);
        clipLbl.setColour (juce::Label::textColourId, pal.warn);
    }
    else
    {
        // celular: texto curto, para não cair em cima da legenda do gráfico
        const auto pk = juce::String (std::abs (peak) < 0.05 ? 0.0 : peak, 1);
        clipLbl.setText (kMobile ? u8 ("Pico ") + pk + " dB" : u8 ("Sem clipping (pico ") + pk + " dB)", juce::dontSendNotification);
        clipLbl.setColour (juce::Label::textColourId, pal.mut);
    }
}

void MainComponent::setTab (const juce::String& t)
{
    if (kMobile)
    {
        state.tab = (t == "presets" || t == "bands" || t == "auto" || t == "easy") ? t : "";
        savePending = true;
        refreshPage();
        refreshTargetOverlay();
        return;
    }
    state.tab = (t == "auto" || t == "easy" || (! kMobile && t == "room") || (! kMobile && t == "ir")) ? t : "bands";
    tabBands.setToggleState (state.tab == "bands", juce::dontSendNotification);
    tabAuto.setToggleState (state.tab == "auto", juce::dontSendNotification);
    tabEasy.setToggleState (state.tab == "easy", juce::dontSendNotification);
    tabIr.setToggleState (state.tab == "ir", juce::dontSendNotification);
    tabRoom.setToggleState (state.tab == "room", juce::dontSendNotification);
    bands.setVisible (state.tab == "bands");
    autoPanel.setVisible (state.tab == "auto");
    easyPanel.setVisible (state.tab == "easy");
    irPanel.setVisible (state.tab == "ir");
    roomPanel.setVisible (state.tab == "room");
    frClear.setVisible (! state.fr.empty());
    refreshWaveletBar();
    refreshTargetOverlay();
    savePending = true;
    resized();
}

void MainComponent::refreshWaveletBar()
{
    const bool show = state.tab == "bands" && ! state.work.graphic.empty();
    waveletLbl.setVisible (show);
    waveletDel.setVisible (show);
    if (show)
        waveletLbl.setText (u8 ("Inclui uma curva Wavelet (GraphicEQ, ") + juce::String ((int) state.work.graphic.size())
                                + u8 (" pontos). As bandas abaixo somam com ela."), juce::dontSendNotification);
    resized();
}

void MainComponent::addBand (double fc, double gain)
{
    if ((int) state.work.bands.size() >= BandList::maxBands) { toast (u8 ("Limite de bandas atingido."), true); return; }
    state.work.bands.push_back ({ eq::Type::PK, fc, gain, 1.0, true });
    graph.setSelected ((int) state.work.bands.size() - 1);
    workChanged (true);
}

void MainComponent::applyGenerated (const eq::Preset& p, const juce::String& message)
{
    easyCancel();
    state.work = p;
    state.selectedId.clear();
    genName = u8 (p.name);
    graph.setSelected (0);
    workChanged (true);
    refreshPresetList();
    refreshTargetOverlay();
    toast (message);
}

// ---------------------------------------------------------------------------------------------
// FR, targets e Auto EQ

targets::Nv MainComponent::nvGraph() const
{
    return state.nvo.apply (targets::nvDefault());
}

void MainComponent::refreshFrDisplay()
{
    if (state.fr.empty())
    {
        frDisp = {};
        graph.setFr (nullptr);
        frBtn.setButtonText (u8 ("Carregar FR do fone"));
        frBtn.setTooltip (u8 ("Resposta em frequência do seu fone (.txt ou .csv com frequência e dB).\n")
                              + u8 ("Dois arquivos (L e R) viram a média. O app calcula o Auto EQ de cada target e mostra o fone com o EQ."));
        frClear.setVisible (false);
    }
    else
    {
        const auto nv = nvGraph();
        const auto n = squig::normalize (state.fr.grid, nv.n);
        frDisp = toFrCurve (state.fr.name, n.smoothed, n.offset);   // como o squiglink desenha: suavizada e normalizada
        graph.setFr (&frDisp);
        const double c = nv.n.byHz ? 60.0 : nv.n.db;
        graph.setFrRange (c - nv.y / 2, c + nv.y / 2);
        frBtn.setButtonText (state.fr.name);
        frBtn.setTooltip (u8 ("FR do fone carregada. Clique para trocar."));
        frClear.setVisible (true);
    }
    refreshTargetOverlay();
    resized();
}

void MainComponent::refreshTargetOverlay()
{
    tgDisp = {};
    if (! state.fr.empty())
    {
        if (state.selectedId.startsWith ("tg:"))
        {
            if (auto* tp = targets::findById (state.selectedId))
                {
                    const auto& t = *tp;
                    // alinha o target como o Auto EQ viu (normalização do squiglink do grupo) com a FR desenhada
                    const auto nvT = state.nvo.apply (targets::nvForGroup (t.group)).n;
                    const double offT = squig::normalize (t.v, nvT).offset;
                    const double offFrT = squig::normalize (state.fr.grid, nvT).offset;
                    const double offFrG = squig::normalize (state.fr.grid, nvGraph().n).offset;
                    tgDisp = toFrCurve (t.name, t.v, offT - offFrT + offFrG);
                }
        }
        else if (state.tab == "auto" && state.tgGrid.size() == squig::fValues().size())
        {
            const auto n = squig::normalize (state.tgGrid, nvGraph().n);
            tgDisp = toFrCurve (state.tgName, state.tgGrid, n.offset);
        }
    }
    graph.setTarget (tgDisp.empty() ? nullptr : &tgDisp);
}

void MainComponent::startPresetCalc (bool force)
{
    const auto sig = PresetCalculator::makeSignature (state.fr, state.aqPresets, state.nvo);
    if (! force && sig == calc.signature) return;
    calc.start (state.fr, state.aqPresets, state.nvo);
    refreshPresetList();
    refreshAutoEqStatus();
}

void MainComponent::onCalcProgress()
{
    if (wantPreset.isNotEmpty() && calc.results.count (wantPreset) > 0) selectPreset (juce::String (wantPreset));
    if (! calc.running())
    {
        state.tgCache = calc.results;
        state.tgCacheSig = calc.signature;
        savePending = true;
        startEasyCalc();   // só agora, para não disputar o processador com os presets
        // o preset selecionado foi recalculado (restrições novas): mostra a versão nova
        if (state.selectedId.startsWith ("tg:"))
            if (auto p = findPreset (state.selectedId)) { state.work = p->preset; workChanged (true); }
    }
    refreshPresetList();
    refreshAutoEqStatus();
}

void MainComponent::refreshAutoEqStatus()
{
    juce::String s;
    if (state.fr.empty()) s = u8 ("Sem FR do fone: os presets dos targets ficam travados.");
    else if (calc.running()) s = u8 ("Calculando: ") + juce::String (calc.done()) + "/" + juce::String (calc.total());
    else
    {
        s = juce::String ((int) calc.results.size()) + u8 (" presets prontos");
        if (PresetCalculator::makeSignature (state.fr, state.aqPresets, state.nvo) != calc.signature)
            s << u8 (" (restrições mudaram: recalcule)");
    }
    autoPanel.setStatus (s);
    if (kMobile)
    {
        const bool was = calcLbl.isVisible();
        calcLbl.setText (u8 ("Calculando os presets: ") + juce::String (calc.done()) + "/" + juce::String (calc.total()), juce::dontSendNotification);
        calcLbl.setVisible (calc.running());
        if (was != calcLbl.isVisible()) layoutPage();
    }
}

// Celular: a mesma janela que abre ao carregar a FR, para mudar os ajustes depois.
void MainComponent::tunePresets()
{
    PresetParamsDialog::show (this, { state.aqPresets, state.nvo }, kMobile, state.fr.name,
                              [safe = juce::Component::SafePointer<MainComponent> (this)] (std::optional<PresetParams> p)
    {
        if (safe == nullptr || ! p) return;
        safe->state.aqPresets = p->constraints;
        safe->state.nvo = p->nv;
        safe->autoPanel.setPresetsConstraints (p->constraints);
        safe->autoPanel.setNv (p->nv);
        safe->refreshFrDisplay();
        safe->startPresetCalc (true);
        safe->savePending = true;
    });
}

void MainComponent::setBusy (const juce::String& text)
{
    busyLbl.setText (text, juce::dontSendNotification);
    busyLbl.setVisible (text.isNotEmpty());
    if (text.isNotEmpty()) busyLbl.toFront (false);
    resized();
}

void MainComponent::runManualAutoEq()
{
    state.aqManual = autoPanel.manual();
    if (state.fr.empty()) { toast (u8 ("Carregue a FR do seu fone primeiro."), true); return; }
    if (state.tgGrid.size() != squig::fValues().size()) { toast (u8 ("Escolha ou carregue um target."), true); return; }

    setBusy (u8 ("Gerando Auto EQ…"));
    auto fr = state.fr;
    auto tg = state.tgGrid;
    auto name = state.tgName;
    auto c = state.aqManual;
    auto nvo = state.nvo;
    juce::Thread::launch ([safe = juce::Component::SafePointer<MainComponent> (this), fr, tg, name, c, nvo]
    {
        juce::String err;
        auto p = autoeqx::manual (fr, tg, name, c, nvo, err);
        juce::MessageManager::callAsync ([safe, p, err]
        {
            if (safe == nullptr) return;
            safe->setBusy ({});
            if (err.isNotEmpty()) { safe->toast (err, true); return; }
            safe->applyGenerated (p, u8 ("Auto EQ na tela (") + juce::String ((int) p.bands.size())
                                         + u8 (" bandas). Use Salvar para guardar como preset."));
        });
    });
}

// ---------------------------------------------------------------------------------------------
// EasyEQ

static bool isFlat (const std::vector<eq::Band>& bands)
{
    return std::none_of (bands.begin(), bands.end(), [] (auto& b) { return b.enabled && (! eq::typeHasGain (b.type) || std::abs (b.gain) >= 0.05); });
}

static std::vector<eq::Band> plainBands (const std::vector<eq::Band>& bands)   // sem as do EasyEQ
{
    std::vector<eq::Band> out;
    for (auto& b : bands) if (b.easy == 0) out.push_back (b);
    return out;
}

bool MainComponent::easyActive() const
{
    return std::any_of (state.work.bands.begin(), state.work.bands.end(), [] (auto& b) { return b.easy != 0; });
}

void MainComponent::easyCancel()
{
    for (auto& t : ezToken) ++t;
    ezWant.fill (-1);
}

void MainComponent::easyPick (int area, int option)
{
    if (option < 0) { easyClear (area); return; }
    if (state.fr.empty()) { toast (u8 ("Carregue a FR do seu fone primeiro."), true); refreshEasy(); return; }
    easyRequest (area, option);
    refreshEasy();
}

// Sem nada por baixo, usa o estilo já calculado (ou o calcula na hora, se ainda não ficou pronto). Com Somar sobre um EQ, calcula a partir da FR já equalizada por ele.
void MainComponent::easyRequest (int area, int option)
{
    const auto a = (size_t) area;
    const int token = ++ezToken[a];
    ezWant[a] = option;

    eq::Preset under;
    under.bands = plainBands (state.work.bands);
    under.graphic = state.work.graphic;
    const bool direct = ! state.ezAdd || (isFlat (under.bands) && under.graphic.empty());
    if (direct)
    {
        const auto it = easyCalc.results.find (easyeq::key (state.ez5128, area, option));
        if (it != easyCalc.results.end()) { const auto b = it->second; easyCommit (area, option, b); return; }
        under = {};   // ainda não está pronto: calcula só este estilo agora, na frente dos outros
    }

    auto grid = state.fr.grid;
    const auto& fv = squig::fValues();
    for (size_t i = 0; i < grid.size(); ++i) grid[i] += eq::presetResponseDb (under, fv[i], 48000.0);
    juce::Thread::launch ([safe = juce::Component::SafePointer<MainComponent> (this), grid, r5 = state.ez5128, area, option, token, direct, sig = EasyCalculator::makeSignature (state.fr)]
    {
        juce::String err;
        auto b = easyeq::compute (grid, r5, area, option, err);
        juce::MessageManager::callAsync ([safe, b, err, r5, area, option, token, direct, sig]
        {
            if (safe == nullptr || safe->ezToken[(size_t) area] != token) return;
            if (err.isNotEmpty()) { safe->ezWant[(size_t) area] = -1; safe->toast (err, true); safe->refreshEasy(); return; }
            if (direct && safe->easyCalc.signature == sig) safe->easyCalc.results[easyeq::key (r5, area, option)] = b;
            safe->easyCommit (area, option, b);
        });
    });
}

void MainComponent::easyCommit (int area, int option, const std::vector<eq::Band>& add)
{
    ezWant[(size_t) area] = -1;
    ++ezToken[(size_t) area];   // um segundo resultado do mesmo toque não entra de novo
    auto& w = state.work;
    if (add.empty())
    {
        easyClear (area);
        toast (easyeq::label (area, option) + u8 (": o seu fone já está nesse alvo."));
        return;
    }
    if (! easyActive())
    {
        const auto p = findPreset (state.selectedId);
        EasyBase b { w, state.selectedId, genName, p ? u8 (p->preset.name) : genName.isNotEmpty() ? genName : u8 (w.name) };
        const bool keep = state.ezAdd && ! (isFlat (w.bands) && w.graphic.empty());
        state.ezBaseName = keep ? b.name : juce::String();
        ezBase = std::move (b);
        if (! keep) { w.bands.clear(); w.graphic.clear(); }
        state.selectedId.clear();   // vira um EQ novo: o Salvar não pode gravar por cima do preset
    }
    std::erase_if (w.bands, [area] (auto& b) { return easyeq::areaOf (b.easy) == area; });
    w.bands.insert (w.bands.end(), add.begin(), add.end());
    easyFinish();
}

void MainComponent::easyClear (int area)
{
    ++ezToken[(size_t) area];
    ezWant[(size_t) area] = -1;
    if (std::erase_if (state.work.bands, [area] (auto& b) { return easyeq::areaOf (b.easy) == area; }) > 0) easyFinish();
    else refreshEasy();
}

// Depois de ligar ou desligar regiões: preamp, nome e, se não sobrou nenhuma, o que havia antes.
void MainComponent::easyFinish()
{
    auto& w = state.work;
    if (! easyActive())
    {
        if (state.selectedId.isEmpty())
        {
            if (state.ezAdd && ezBase && w.bands == plainBands (ezBase->work.bands) && w.graphic == ezBase->work.graphic)
            {
                w = ezBase->work;
                state.selectedId = ezBase->selectedId;
                genName = ezBase->genName;
            }
            else if (isFlat (w.bands) && w.graphic.empty())
            {
                const auto flat = store::builtIns().front();
                w = flat.preset;
                state.selectedId = flat.id;
                genName.clear();
            }
            else
            {
                w.preamp = eq::autoPreamp (w, state.graphRate);
                genName = state.ezBaseName.isNotEmpty() ? state.ezBaseName : juce::String ("Custom");
                w.name = genName.toStdString();
            }
        }
        else w.preamp = eq::autoPreamp (w, state.graphRate);
        ezBase.reset();
        state.ezBaseName.clear();
    }
    else
    {
        w.preamp = eq::autoPreamp (w, state.graphRate);
        if (state.selectedId.isEmpty())
        {
            juce::StringArray n;
            if (state.ezBaseName.isNotEmpty()) n.add (state.ezBaseName);
            for (int a = 0; a < easyfit::numAreas; ++a)
                for (auto& b : w.bands)
                    if (easyeq::areaOf (b.easy) == a) { n.add (easyeq::label (a, easyeq::optionOf (b.easy))); break; }
            genName = n.joinIntoString (" + ");
            w.name = genName.toStdString();
        }
    }
    graph.setSelected (0);
    workChanged (true);
    refreshPresetList();
    refreshTargetOverlay();
}

// Refaz as regiões ligadas (mudou a FR, o equipamento ou o que está por baixo). As antigas soam até as novas chegarem.
void MainComponent::easyReapply()
{
    std::array<int, easyfit::numAreas> on = ezWant;
    for (auto& b : state.work.bands)
        if (const int a = easyeq::areaOf (b.easy); a >= 0 && on[(size_t) a] < 0) on[(size_t) a] = easyeq::optionOf (b.easy);
    if (state.fr.empty()) return;
    for (int a = 0; a < easyfit::numAreas; ++a)
        if (on[(size_t) a] >= 0) easyRequest (a, on[(size_t) a]);
}

void MainComponent::easySetAdd (bool on)
{
    state.ezAdd = on;
    savePending = true;
    if (easyActive())
    {
        auto& w = state.work;
        const auto plain = plainBands (w.bands);
        if (! on && ! (isFlat (plain) && w.graphic.empty()))
        {
            // tira o que estava por baixo, mas guarda: ligar de novo o Somar traz de volta
            if (! ezBase || ! (plainBands (ezBase->work.bands) == plain) || ezBase->work.graphic != w.graphic)
            {
                EasyBase b;
                b.work.bands = plain;
                b.work.graphic = w.graphic;
                b.name = b.genName = state.ezBaseName.isNotEmpty() ? state.ezBaseName : juce::String ("Custom");
                b.work.name = b.name.toStdString();
                b.work.preamp = eq::autoPreamp (b.work, state.graphRate);
                ezBase = std::move (b);
            }
            std::erase_if (w.bands, [] (auto& b) { return b.easy == 0; });
            w.graphic.clear();
            state.ezBaseName.clear();
            easyFinish();
            easyReapply();
        }
        else if (on && ezBase && plain.empty() && ! (isFlat (ezBase->work.bands) && ezBase->work.graphic.empty()))
        {
            const auto base = plainBands (ezBase->work.bands);
            w.bands.insert (w.bands.begin(), base.begin(), base.end());
            w.graphic = ezBase->work.graphic;
            state.ezBaseName = ezBase->name;
            easyFinish();
            easyReapply();
        }
    }
    refreshEasy();
}

// Deixa prontos os estilos do equipamento em uso. Espera os presets dos targets terminarem (onCalcProgress chama de novo).
void MainComponent::startEasyCalc()
{
    if (state.fr.empty()) return;
    if (easyCalc.signature != EasyCalculator::makeSignature (state.fr))
    {
        easyCalc.stop();
        easyCalc.results.clear();
        easyCalc.signature = EasyCalculator::makeSignature (state.fr);
    }
    if (calc.running() || easyCalc.has (state.ez5128)) return;
    easyCalc.start (state.fr, state.ez5128);
}

void MainComponent::onEasyProgress()
{
    if (! easyCalc.running())
    {
        state.ezCache = easyCalc.results;
        state.ezCacheSig = easyCalc.signature;
        savePending = true;
    }
    // quem foi tocado antes de ficar pronto entra agora
    const bool direct = ! state.ezAdd || (isFlat (plainBands (state.work.bands)) && state.work.graphic.empty());
    if (direct)
        for (int a = 0; a < easyfit::numAreas; ++a)
            if (const int o = ezWant[(size_t) a]; o >= 0)
                if (auto it = easyCalc.results.find (easyeq::key (state.ez5128, a, o)); it != easyCalc.results.end())
                {
                    const auto b = it->second;
                    easyCommit (a, o, b);
                }
    refreshEasy();
}

void MainComponent::refreshEasy()
{
    std::array<int, easyfit::numAreas> on { -1, -1, -1, -1 };
    for (auto& b : state.work.bands)
        if (const int a = easyeq::areaOf (b.easy); a >= 0) on[(size_t) a] = easyeq::optionOf (b.easy);
    juce::StringArray waiting;
    for (int a = 0; a < easyfit::numAreas; ++a)
        if (const int o = ezWant[(size_t) a]; o >= 0) { on[(size_t) a] = o; waiting.add (easyeq::label (a, o)); }
    easyPanel.show (on, state.ez5128, state.ezAdd);

    juce::String s;
    if (state.fr.empty()) s = u8 ("Carregue a FR do seu fone para usar o EasyEQ.");
    else if (! waiting.isEmpty()) s = u8 ("Calculando: ") + waiting.joinIntoString (", ");
    else if (easyCalc.running()) s = u8 ("Preparando os estilos: ") + juce::String (easyCalc.done()) + "/" + juce::String (easyCalc.total());
    else if (state.ezAdd) s = u8 ("Somar ligado: mantém o que está na tela e corrige por cima.");
    else s = u8 ("Somar desligado: o EasyEQ entra no lugar do que está na tela.");
    easyPanel.setInfo (s);
}

void MainComponent::loadTargetFile()
{
    chooser = std::make_unique<juce::FileChooser> (u8 ("Target (.txt / .csv)"), juce::File(), filepick::openFilter ("*.txt;*.csv"));
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                          [this] (const juce::FileChooser& fc)
    {
        const auto f = filepick::result (fc);
        if (f == juce::File()) return;
        const auto text = f.loadFileAsString();
        if (text.isEmpty()) { toast (f.getFileName() + u8 (": não foi possível ler o arquivo (vazio ou sem permissão)."), true); return; }
        auto c = squig::tsvParse (text.toStdString());
        if (c.size() < 10) { toast (f.getFileName() + u8 (": não parece um target (frequência, dB)."), true); return; }
        state.tgGrid = squig::toGrid ({ c });
        state.tgName = cleanName (f);
        state.tgId.clear();
        autoPanel.setTargetChoice ({}, state.tgName);
        refreshTargetOverlay();
        savePending = true;
        toast (u8 ("Target carregado: ") + state.tgName);
    });
}

void MainComponent::loadFr()
{
    chooser = std::make_unique<juce::FileChooser> (u8 ("FR do fone"), juce::File(), filepick::openFilter ("*.txt;*.csv"));
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles
                              | juce::FileBrowserComponent::canSelectMultipleItems,
                          [this] (const juce::FileChooser& fc)
    {
        const auto files = filepick::results (fc);
        if (! files.isEmpty()) setFrFromFiles (files);
    });
}

void MainComponent::setFrFromFiles (const juce::Array<juce::File>& files)
{
    std::vector<squig::Curve> curves;
    for (auto& f : files)
    {
        auto c = squig::tsvParse (f.loadFileAsString().toStdString());
        c.erase (std::remove_if (c.begin(), c.end(), [] (auto& p) { return ! (p.first > 0); }), c.end());
        if (c.size() < 10) { toast (f.getFileName() + u8 (": não parece uma FR (frequência, dB)."), true); return; }
        curves.push_back (c);
    }
    if (curves.empty()) return;

    auto name = cleanName (files[0]);
    if (name.endsWithIgnoreCase (" L") || name.endsWithIgnoreCase (" R")) name = name.dropLastCharacters (2).trim();
    const int nFiles = files.size();

    // como no MadCatEQ: antes de calcular, pergunta os parâmetros dos presets deste fone
    juce::Component::SafePointer<MainComponent> safe (this);
    PresetParamsDialog::show (this, { state.aqPresets, state.nvo }, kMobile, name,
                              [safe, curves, name, nFiles] (std::optional<PresetParams> p)
    {
        if (safe == nullptr) return;
        if (! p) { safe->toast (u8 ("Carregamento da FR cancelado.")); return; }
        safe->state.aqPresets = p->constraints;
        safe->state.nvo = p->nv;
        safe->autoPanel.setPresetsConstraints (p->constraints);
        safe->autoPanel.setNv (p->nv);
        safe->finishFr (curves, name, nFiles);
    });
}

void MainComponent::finishFr (const std::vector<squig::Curve>& curves, const juce::String& name, int nFiles)
{
    state.fr.name = name;
    state.fr.grid = squig::toGrid (curves);
    state.openGroups.addIfNotAlreadyThere ("tj");
    state.openGroups.addIfNotAlreadyThere ("dev");
    refreshFrDisplay();
    startPresetCalc (true);
    startEasyCalc();
    easyReapply();
    refreshEasy();
    resized();
    savePending = true;

    const auto& c = state.aqPresets;
    toast (u8 ("FR carregada: ") + name + (nFiles > 1 ? u8 (" (média de ") + juce::String (nFiles) + u8 (" arquivos)") : juce::String())
           + u8 (". Calculando os presets (") + (c.bands > 0 ? u8 ("até ") + juce::String (c.bands) + u8 (" bandas, ") : u8 ("sem limite de bandas, ")) + juce::String (c.f0, 0) + u8 ("–")
           + juce::String (c.f1, 0) + " Hz, " + juce::String (c.g0, 0) + " a " + juce::String (c.g1, 0) + " dB, Q "
           + juce::String (c.q0, 1) + " a " + juce::String (c.q1, 1) + ")…");
}

void MainComponent::clearFr()
{
    calc.stop();
    calc.results.clear();
    calc.signature.clear();
    easyCancel();
    easyCalc.stop();
    easyCalc.results.clear();
    easyCalc.signature.clear();
    state.ezCache.clear();
    state.ezCacheSig.clear();
    state.fr = {};
    state.tgCache.clear();
    state.tgCacheSig.clear();
    refreshFrDisplay();
    refreshPresetList();
    refreshAutoEqStatus();
    refreshEasy();
    savePending = true;
}

void MainComponent::addIr()
{
    chooser = std::make_unique<juce::FileChooser> (u8 ("IR (.wav)"), juce::File(), "*.wav");
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles
                              | juce::FileBrowserComponent::canSelectMultipleItems,
                          [this] (const juce::FileChooser& fc)
    {
        juce::StringArray errs;
        int ok = 0;
        for (auto& f : filepick::results (fc))
        {
            juce::String err;
            auto it = irs::import (f, err);
            if (err.isNotEmpty()) { errs.add (err); continue; }
            state.irs.push_back (it);
            ++ok;
        }
        irPanel.setItems (&state.irs, state.graphRate);
        applyPending = true;
        saveNow();
        if (ok) toast (juce::String (ok) + u8 (" IR(s) adicionada(s). O Equalizer APO aplica antes do EQ."));
        if (! errs.isEmpty()) toast (errs.joinIntoString (" "), true);
    });
}

// ---------------------------------------------------------------------------------------------
// Equalizer APO

void MainComponent::applyToApo()
{
   #if JUCE_ANDROID || MADCAT_PREVIEW_MOBILE
    // Android: o EQ global (DynamicsProcessing) recebe a curva da tela já amostrada; sem IRs nem sala.
    refreshBindPresets();
    if (const auto b = outputs::toService (state.outBinds); b != outPushed) { outPushed = b; androideq::setBinds (b); }
    androideq::apply (state.eqOn, state.work, anchorMatchDb(), state.outKey);
    refreshAndroidUi();
    return;
   #endif
    const auto& s = apo.status();
    if (! s.installed || ! s.writable || ! s.includePresent) return;

    juce::String text;
    juce::StringArray irErrors;
    if (state.eqOn)
    {
        // Sala: a folga entra no preamp com e sem sala (A e B no mesmo volume, sem clipar).
        room::Prepared rp;
        juce::String roomErr;
        if (state.roomId.isNotEmpty())
        {
            rp = room::prepare (state.roomId, state.roomAmount, state.graphRate, state.roomOn ? s.configDir : juce::File(), roomErr);
            if (roomErr.isNotEmpty()) irErrors.add (u8 ("Sala: ") + roomErr);
        }
        refreshRoomInfo (rp.headroomDb, roomErr);

        const auto irLines = irs::apoLines (state.irs, s.configDir, state.graphRate, irErrors);
        auto compose = [&] (eq::Preset p, double extraDb)
        {
            p.preamp += extraDb - rp.headroomDb;
            auto lines = juce::StringArray::fromLines (u8 (eq::toApo (p)));
            // ordem: preamp, IRs, EQ do fone, sala (EQ e sala são lineares, a ordem entre eles não muda o som)
            if (irLines.isNotEmpty()) lines.insert (1, irLines.trimEnd());
            if (state.roomOn && rp.lines.length() > 1) lines.add (rp.lines.trimEnd());
            return lines.joinIntoString ("\n");
        };
        // Perfil por saída: cada dispositivo vinculado tem o seu trecho; os outros (e o que está na tela) levam a tela.
        refreshBindPresets();
        std::vector<std::pair<juce::String, juce::String>> sections;
        for (auto& b : state.outBinds)
        {
            if (b.off) sections.emplace_back (b.key, "# sem EQ nesta saida");
            else if (b.key != state.outKey) sections.emplace_back (b.key, compose (b.preset, 0.0));
        }
        text = outputs::perDevice (sections, compose (state.work, anchorMatchDb()));   // A/B da âncora no mesmo volume
    }
    else
        text = "# EQ e IRs desligados no MadCatOTR (bypass)\n";

    text = ApoBridge::composeText (text);

    juce::String err;
    if (! apo.writeEq (text, err)) { apoError = err; apo.refresh(); }
    else apoError = irErrors.joinIntoString ("\n");
    refreshApoUi();
}


void MainComponent::refreshRoomInfo (double headroomDb, const juce::String& err)
{
    if (err.isNotEmpty()) { roomPanel.setInfo (err); return; }
    if (kMobile) return;   // no Android não há sala
    if (state.roomId.isEmpty()) { roomPanel.setInfo ({}); return; }
    juce::String t = state.roomOn ? u8 ("Ouvindo B: com sala.") : u8 ("Ouvindo A: sem sala.");
    if (headroomDb > 0.05)
        t << " " << u8 ("O preamp enviado ao APO desce mais ") << juce::String (headroomDb, 1)
          << u8 (" dB, em A e em B, para não clipar e manter o mesmo volume.");
    roomPanel.setInfo (t);
}

void MainComponent::refreshAndroidUi()
{
    droidStatus = androideq::status();
    const auto& s = droidStatus;
    juce::String text, tip;
    bool ok = false;
    if (! state.eqOn)
        text = u8 ("EQ global: desligado");
    else if (! s.running)
    {
        text = u8 ("EQ global: iniciando…");
        tip = s.error;
    }
    else
    {
        ok = true;
        text = s.global ? u8 ("EQ global: todos os apps")
                        : u8 ("EQ global: ") + juce::String (s.sessions) + (s.sessions == 1 ? u8 (" app") : u8 (" apps"));
    }
    if (s.error.isNotEmpty()) text << " (!)";
    apoBtn.setButtonText (text);
    apoBtn.setTooltip (tip);
    apoBtn.getProperties().set ("primary", ok);
    apoBtn.repaint();
    othersBtn.setVisible (false);
    resized();
}

void MainComponent::refreshApoUi()
{
    if (kMobile) { refreshAndroidUi(); return; }
    // o exemplo que vem com o Equalizer APO muda o EQ e o microfone: sai sozinho (com cópia do config.txt)
    if (apo.status().includePresent && apo.status().writable && apo.onlyStockExample())
    {
        juce::String err;
        if (apo.disableOthers (err)) { toast (u8 ("Exemplo do Equalizer APO desativado: ele mudava o seu EQ.")); applyPending = true; }
    }
    const auto& s = apo.status();
    juce::String text, tip;
    bool ok = false;

    if (! s.installed)
    {
        text = u8 ("Equalizer APO não encontrado");
        tip = s.error + u8 ("\nClique para baixar o Equalizer APO (1.4.2 ou mais novo).");
    }
    else if (! s.writable)
    {
        text = u8 ("Dar permissão de escrita");
        tip = u8 ("O Windows não deixa o app gravar na pasta do Equalizer APO:\n") + s.configDir.getFullPathName()
            + u8 ("\nClique para liberar (pede confirmação de administrador uma vez).");
    }
    else if (! s.includePresent)
    {
        text = u8 ("Ativar no Equalizer APO");
        tip = u8 ("Clique para o Equalizer APO passar a usar o EQ do app.\nO app acrescenta uma linha no config.txt (com backup).");
    }
    else if (apoError.isNotEmpty())
    {
        text = u8 ("Erro ao gravar");
        tip = apoError;
    }
    else if (s.devices == 0)
    {
        text = u8 ("Escolher o fone no APO");
        tip = u8 ("O Equalizer APO está instalado, mas não está ligado em nenhum dispositivo de áudio, então o EQ não soa.\n")
            + u8 ("Clique para abrir o Device Selector, marque o seu fone ou saída de áudio, clique em OK e reinicie o Windows.");
    }
    else
    {
        ok = true;
        text = u8 ("Equalizer APO: ativo");
        tip = u8 ("O EQ da tela é gravado em ") + apo.ourFile().getFullPathName()
            + u8 ("\nO Equalizer APO aplica na hora, nos dispositivos escolhidos no Device Selector dele.");
    }

    apoBtn.setButtonText (text);
    apoBtn.setTooltip (tip);
    apoBtn.getProperties().set ("primary", ok);
    apoBtn.repaint();

    const int others = s.otherActiveLines.size();
    othersBtn.setVisible (s.installed && s.includePresent && others > 0);
    othersBtn.setButtonText (juce::String (others) + (others == 1 ? u8 (" outra linha ativa no APO") : u8 (" outras linhas ativas no APO")));
    othersBtn.setTooltip (u8 ("O config.txt do Equalizer APO tem outros comandos ativos além do MadCatOTR:\n")
                          + s.otherActiveLines.joinIntoString ("\n").substring (0, 600)
                          + u8 ("\n\nEles somam com o EQ do app. Clique para ver as opções."));
    resized();
}

void MainComponent::onApoButton()
{
    if (kMobile)
    {
        const auto st = droidStatus;
        juce::PopupMenu m;
        m.addSectionHeader (st.global ? u8 ("Modo global: o EQ vai na saída de todos os apps.")
                                      : u8 ("O EQ vai nos players que se anunciam ao Android (Spotify, YouTube Music, Poweramp, Deezer…)."));
        if (st.error.isNotEmpty()) m.addItem (st.error.substring (0, 90), false, false, nullptr);
        m.addItem (u8 ("Modo global (todos os apps; nem todo aparelho aceita)"), true, st.global, [this, st]
        {
            androideq::setGlobalMode (! st.global);
            juce::Timer::callAfterDelay (400, [safe = juce::Component::SafePointer<MainComponent> (this)] { if (safe != nullptr) safe->refreshAndroidUi(); });
        });
        m.addItem (u8 ("Como funciona"), [this]
        {
            juce::AlertWindow::showAsync (juce::MessageBoxOptions()
                .withIconType (juce::MessageBoxIconType::NoIcon)
                .withTitle (u8 ("EQ global no Android"))
                .withMessage (u8 ("O app manda a curva da tela para o equalizador do próprio Android (DynamicsProcessing), que roda com o app fechado.\n\n")
                              + u8 ("Normal: o EQ entra em cada player que se anuncia ao Android, como Spotify, YouTube Music, Poweramp e Deezer. Se um app não pegar o EQ, ligue o modo global.\n\n")
                              + u8 ("Use um só equalizador por vez: desligue o Wavelet e outros EQs para os efeitos não somarem."))
                .withButton ("OK", 1)
                .withAssociatedComponent (this), nullptr);
        });
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (apoBtn));
        return;
    }
    const auto& s = apo.status();
    if (! s.installed)
    {
        juce::URL ("https://sourceforge.net/projects/equalizerapo/").launchInDefaultBrowser();
        return;
    }
    if (! s.writable)
    {
        confirm (u8 ("Permissão de escrita"),
                 u8 ("Para o app gravar o EQ, a pasta do Equalizer APO precisa aceitar escrita do seu usuário:\n\n")
                     + s.configDir.getFullPathName()
                     + u8 ("\n\nO Windows vai pedir confirmação de administrador uma única vez."),
                 u8 ("Liberar"),
                 [this]
                 {
                     juce::String err;
                     if (apo.grantWriteAccess (err)) { toast (u8 ("Permissão concedida.")); applyPending = true; }
                     else toast (err, true);
                     refreshApoUi();
                 });
        return;
    }
    if (! s.includePresent)
    {
        confirm (u8 ("Ativar no Equalizer APO"),
                 u8 ("O app vai acrescentar a linha\n\n    Include: MadCatOTR.txt\n\nno topo do config.txt do Equalizer APO. ")
                     + u8 ("Antes, ele guarda uma cópia do config.txt atual (dá para voltar pela engrenagem)."),
                 u8 ("Ativar"),
                 [this]
                 {
                     juce::String err;
                     if (apo.ensureInclude (err)) { toast (u8 ("Ativado. O EQ já está soando.")); applyPending = true; }
                     else toast (err, true);
                     refreshApoUi();
                 });
        return;
    }

    if (s.devices == 0)
    {
        if (! apo.openDeviceSelector()) toast (u8 ("Device Selector do Equalizer APO não encontrado."), true);
        return;
    }

    juce::PopupMenu m;
    m.addSectionHeader (apo.ourFile().getFullPathName());
    m.addItem (1, u8 ("Abrir a pasta do Equalizer APO"));
    m.addItem (2, u8 ("Gravar de novo agora"));
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (apoBtn), [this] (int r)
    {
        if (r == 1) apo.status().configDir.startAsProcess();
        if (r == 2) { apo.refresh(); applyToApo(); toast (u8 ("Gravado.")); }
    });
}

void MainComponent::onOthersButton()
{
    juce::PopupMenu m;
    m.addSectionHeader (u8 ("Linhas ativas no config.txt além do MadCatOTR"));
    for (auto& l : apo.status().otherActiveLines)
        m.addItem (l.substring (0, 80), false, false, nullptr);
    m.addSeparator();
    m.addItem (u8 ("Deixar só o MadCatOTR ativo (comenta as outras, com backup)"), [this]
    {
        confirm (u8 ("Deixar só o MadCatOTR"),
                 u8 ("As outras linhas do config.txt viram comentário (#). O app guarda uma cópia do config.txt ")
                     + u8 ("e dá para voltar pela engrenagem > Restaurar o config.txt original."),
                 u8 ("Continuar"),
                 [this]
                 {
                     juce::String err;
                     if (apo.disableOthers (err)) toast (u8 ("Pronto: só o MadCatOTR está ativo no APO."));
                     else toast (err, true);
                     applyPending = true;
                     refreshApoUi();
                 });
    });
    m.addItem (u8 ("Abrir o config.txt"), [this] { apo.configFile().startAsProcess(); });
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (othersBtn));
}


void MainComponent::showBandMenu (int band, juce::Point<int>)
{
    if (! juce::isPositiveAndBelow (band, (int) state.work.bands.size())) return;
    juce::PopupMenu types;
    const auto cur = state.work.bands[(size_t) band].type;
    for (auto t : eq::allTypes())
        types.addItem (eq::typeName (t), true, t == cur, [this, band, t]
        {
            auto& b = state.work.bands[(size_t) band];
            b.type = t;
            if (! eq::typeHasGain (t)) b.gain = 0.0;
            bands.refresh();
            workChanged (false);
        });

    juce::PopupMenu m;
    const bool en = state.work.bands[(size_t) band].enabled;
    m.addSectionHeader (u8 ("Banda ") + juce::String (band + 1));
    m.addSubMenu (u8 ("Tipo"), types);
    m.addItem (en ? u8 ("Desligar") : u8 ("Ligar"), [this, band] { state.work.bands[(size_t) band].enabled ^= true; bands.refresh(); workChanged (false); });
    m.addItem (u8 ("Zerar o ganho"), [this, band] { state.work.bands[(size_t) band].gain = 0.0; bands.refresh(); workChanged (false); });
    m.addItem (u8 ("Remover"), [this, band]
    {
        state.work.bands.erase (state.work.bands.begin() + band);
        workChanged (true);
    });
    m.showMenuAsync (juce::PopupMenu::Options().withMousePosition());
}

void MainComponent::askText (const juce::String& title, const juce::String& message, const juce::String& initial,
                             std::function<void (juce::String)> onOk)
{
    auto* w = new juce::AlertWindow (title, message, juce::MessageBoxIconType::NoIcon, this);
    w->addTextEditor ("t", initial);
    w->addButton ("OK", 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton (u8 ("Cancelar"), 0, juce::KeyPress (juce::KeyPress::escapeKey));
    if (auto* te = w->getTextEditor ("t")) te->selectAll();
    w->enterModalState (true, juce::ModalCallbackFunction::create ([w, onOk] (int r)
    {
        if (r == 1 && onOk) onOk (w->getTextEditorContents ("t"));
    }), true);
}

void MainComponent::confirm (const juce::String& title, const juce::String& message, const juce::String& okText,
                             std::function<void()> onOk)
{
    juce::AlertWindow::showAsync (juce::MessageBoxOptions()
        .withIconType (juce::MessageBoxIconType::NoIcon)
        .withTitle (title)
        .withMessage (message)
        .withButton (okText, 1)
        .withButton (u8 ("Cancelar"), 0)
        .withAssociatedComponent (this),
        [safe = juce::Component::SafePointer<MainComponent> (this), onOk] (int r)
        {
            if (safe != nullptr && r == 1 && onOk) onOk();
        });
}

void MainComponent::toast (const juce::String& text, bool warn)
{
    const auto& p = lnf.palette();
    toastLbl.setText (text, juce::dontSendNotification);
    toastLbl.setColour (juce::Label::backgroundColourId, warn ? p.ac : p.fg);
    toastLbl.setColour (juce::Label::textColourId, warn ? p.acf : p.bg);
    toastLbl.setVisible (true);
    toastLbl.toFront (false);
    toastUntil = juce::Time::getMillisecondCounter() + (warn ? 6000u : 2800u);
    resized();
}


void MainComponent::darkModeSettingChanged()
{
    if (state.theme == "system") applyTheme();
}

bool MainComponent::keyPressed (const juce::KeyPress& k)
{
    if (k == juce::KeyPress ('s', juce::ModifierKeys::commandModifier, 0)) { savePreset (false); return true; }
    if (k == juce::KeyPress::spaceKey && state.tab == "room") { roomPanel.toggleAB(); return true; }
    return false;
}

// ---------------------------------------------------------------------------------------------
// ações

void MainComponent::savePreset (bool askName)
{
    auto* cur = findUser (state.selectedId);
    if (cur != nullptr && ! askName)
    {
        cur->preset.bands = state.work.bands;
        cur->preset.graphic = state.work.graphic;
        cur->preset.preamp = state.work.preamp;
        refreshPresetList();
        refreshTitle();
        saveNow();
        toast (u8 ("Preset \"") + u8 (cur->preset.name) + u8 ("\" salvo."));
        return;
    }

    const auto suggestion = suggestedName();
    if (askName || genName.isNotEmpty() || state.selectedId.startsWith ("tg:") || state.selectedId.startsWith ("raw:"))
        askText (u8 ("Salvar como"), u8 ("Nome do preset:"), suggestion, [this] (juce::String name) { createCustom (name); });
    else
        createCustom (suggestion);
}

juce::String MainComponent::suggestedName() const
{
    juce::String suggestion = genName;
    if (suggestion.isEmpty() && state.selectedId.isNotEmpty() && ! state.selectedId.startsWith ("builtin:"))
        if (auto p = findPreset (state.selectedId)) suggestion = u8 (p->preset.name);
    if (suggestion.isEmpty())
    {
        int n = 0;
        for (auto& p : state.presets)
        {
            auto nm = u8 (p.preset.name);
            if (nm.startsWith ("Custom ")) n = juce::jmax (n, nm.fromFirstOccurrenceOf ("Custom ", false, false).getIntValue());
        }
        suggestion = "Custom " + juce::String (n + 1);
    }
    return suggestion;
}

void MainComponent::createCustom (const juce::String& wanted)
{
    const auto name = wanted.trim().substring (0, 80);
    if (name.isEmpty()) return;
    StoredPreset sp;
    sp.id = store::newId();
    sp.preset = state.work;
    sp.preset.name = name.toStdString();
    state.presets.push_back (sp);
    state.selectedId = sp.id;
    state.work.name = sp.preset.name;
    genName.clear();
    state.openGroups.addIfNotAlreadyThere ("cus");
    refreshPresetList();
    refreshTitle();
    saveNow();
    toast (u8 ("Salvo em Custom: ") + name);
}

// "Subs Profundo + Vozes Claras"; vazio se houver bandas que não são do EasyEQ.
static juce::String easyName (const std::vector<eq::Band>& bands)
{
    juce::StringArray n;
    if (! plainBands (bands).empty()) return {};
    for (int a = 0; a < easyfit::numAreas; ++a)
        for (auto& b : bands)
            if (easyeq::areaOf (b.easy) == a) { n.add (easyeq::label (a, easyeq::optionOf (b.easy))); break; }
    return n.joinIntoString (" + ");
}

// Celular: sempre um Custom novo (nunca por cima). Pede o nome nos mesmos casos do Salvar; senão usa o
// nome sugerido, com número no fim se já existir.
void MainComponent::saveAsNew()
{
    if (genName.isNotEmpty() || state.selectedId.startsWith ("tg:") || state.selectedId.startsWith ("raw:"))
    {
        savePreset (true);
        return;
    }
    const auto base = suggestedName();
    auto taken = [this] (const juce::String& n)
    {
        return std::any_of (state.presets.begin(), state.presets.end(), [&] (auto& p) { return u8 (p.preset.name) == n; });
    };
    auto name = base;
    for (int i = 2; taken (name); ++i) name = base + " " + juce::String (i);
    createCustom (name);
}

void MainComponent::quickSave()
{
    if (auto* cur = findUser (state.selectedId))
    {
        // nome automático do EasyEQ acompanha as regiões; nome escolhido pela pessoa não muda
        const auto before = easyName (cur->preset.bands), now = easyName (state.work.bands);
        if (before.isNotEmpty() && now.isNotEmpty() && u8 (cur->preset.name) == before)
            cur->preset.name = state.work.name = now.toStdString();
        savePreset (false);
        return;
    }
    const auto base = suggestedName();
    auto taken = [this] (const juce::String& n)
    {
        return std::any_of (state.presets.begin(), state.presets.end(), [&] (auto& p) { return u8 (p.preset.name) == n; });
    };
    auto name = base;
    for (int i = 2; taken (name); ++i) name = base + " " + juce::String (i);
    createCustom (name);
}

void MainComponent::renamePreset (const juce::String& id)
{
    auto* p = findUser (id);
    if (p == nullptr) return;
    askText (u8 ("Renomear"), u8 ("Novo nome:"), u8 (p->preset.name), [this, id] (juce::String name)
    {
        name = name.trim().substring (0, 48);
        auto* q = findUser (id);
        if (name.isEmpty() || q == nullptr) return;
        q->preset.name = name.toStdString();
        if (state.selectedId == id) state.work.name = q->preset.name;
        refreshPresetList();
        refreshTitle();
        saveNow();
    });
}

void MainComponent::deletePreset (const juce::String& id)
{
    auto* p = findUser (id);
    if (p == nullptr) return;
    confirm (u8 ("Apagar preset"), u8 ("Apagar \"") + u8 (p->preset.name) + u8 ("\"? O que está na tela continua igual."), u8 ("Apagar"), [this, id]
    {
        auto& v = state.presets;
        v.erase (std::remove_if (v.begin(), v.end(), [&] (const StoredPreset& s) { return s.id == id; }), v.end());
        if (state.selectedId == id) { state.selectedId.clear(); genName = u8 (state.work.name); }
        refreshPresetList();
        refreshTitle();
        saveNow();
    });
}

void MainComponent::importFiles()
{
    chooser = std::make_unique<juce::FileChooser> (u8 ("Importar presets (.txt)"), juce::File(), filepick::openFilter ("*.txt"));
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles
                              | juce::FileBrowserComponent::canSelectMultipleItems,
                          [this] (const juce::FileChooser& fc)
    {
        int ok = 0, wavelets = 0;
        juce::StringArray bad, warnings;
        juce::String firstId;
        for (auto& f : filepick::results (fc))
        {
            auto r = eq::parseApo (f.loadFileAsString().toStdString());
            if (r.preset.bands.empty() && r.preset.graphic.empty()) { bad.add (f.getFileName()); continue; }
            StoredPreset sp;
            sp.id = store::newId();
            sp.preset = r.preset;
            sp.preset.name = cleanName (f).toStdString();
            if ((int) sp.preset.bands.size() > BandList::maxBands) sp.preset.bands.resize ((size_t) BandList::maxBands);
            if (! sp.preset.graphic.empty()) ++wavelets;
            state.presets.push_back (sp);
            if (firstId.isEmpty()) firstId = sp.id;
            for (auto& w : r.warnings) warnings.addIfNotAlreadyThere (u8 (w));
            ++ok;
        }
        state.openGroups.addIfNotAlreadyThere ("cus");
        if (firstId.isNotEmpty()) selectPreset (firstId);
        refreshPresetList();
        saveNow();

        if (ok == 0 && bad.isEmpty()) return;
        juce::String msg = juce::String (ok) + u8 (" arquivo(s) importado(s)");
        if (wavelets) msg << " (" << wavelets << " Wavelet)";
        msg << ".";
        if (! bad.isEmpty()) msg << u8 (" Sem filtros: ") << bad.joinIntoString (", ") << ".";
        if (! warnings.isEmpty()) msg << " " << warnings.joinIntoString (" ");
        toast (msg, ! bad.isEmpty() || ! warnings.isEmpty());
    });
}

void MainComponent::exportMenu()
{
    juce::PopupMenu m;
    m.addItem (u8 ("PEQ (.txt do Equalizer APO / Squiglink)"), [this] { exportPreset (false); });
    m.addItem (u8 ("Wavelet (GraphicEQ .txt)"), [this] { exportPreset (true); });
    m.addSeparator();
    m.addItem (u8 ("Curva resultante: FR do fone + EQ (.csv)"), ! frDisp.empty(), false, [this] { exportResultCsv(); });
    m.addItem (u8 ("Curva do EQ (.csv)"), [this] { exportCurveCsv(); });
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (exportBtn));
}

void MainComponent::exportPreset (bool wavelet)
{
    const auto p = findPreset (state.selectedId);
    const auto base = juce::File::createLegalFileName (p ? u8 (p->preset.name) : genName.isNotEmpty() ? genName : juce::String ("preset"));
    const auto name = base + (wavelet ? " Wavelet" : "");
    chooser = std::make_unique<juce::FileChooser> (wavelet ? u8 ("Exportar Wavelet") : u8 ("Exportar PEQ"),
        juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile (name + ".txt"), "*.txt");
    chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles
                              | juce::FileBrowserComponent::warnAboutOverwriting,
                          [this, wavelet] (const juce::FileChooser& fc)
    {
        auto f = filepick::saveTarget (fc, "MadCatOTR.txt");
        if (f == juce::File()) return;
        if (! f.hasFileExtension ("txt")) f = f.withFileExtension ("txt");
        const auto text = wavelet ? u8 (eq::graphicLine (toWavelet (state.work))) + "\n" : u8 (eq::toApo (state.work, false));
        if (f.replaceWithText (text) && filepick::commit (fc, f)) toast (u8 ("Exportado: ") + f.getFileName());
        else toast (u8 ("Não foi possível gravar ") + f.getFullPathName(), true);
    });
}

void MainComponent::exportCurveCsv()
{
    chooser = std::make_unique<juce::FileChooser> (u8 ("Baixar curva"),
        juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("MadCatOTR curva.csv"), "*.csv");
    chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles
                              | juce::FileBrowserComponent::warnAboutOverwriting,
                          [this] (const juce::FileChooser& fc)
    {
        auto f = filepick::saveTarget (fc, "MadCatOTR.txt");
        if (f == juce::File()) return;
        if (! f.hasFileExtension ("csv")) f = f.withFileExtension ("csv");
        const double fs = state.graphRate;
        const bool withFr = ! frDisp.empty();
        juce::String out;
        out << "frequency,eq_db,eq_with_preamp_db" << (withFr ? ",fr_db,fr_plus_eq_db" : "") << "\n";
        for (double hz = 20.0; hz <= 20000.0 * 1.0001; hz *= std::pow (2.0, 1.0 / 48.0))
        {
            const double e = state.eqOn ? eq::presetResponseDb (state.work, hz, fs) : 0.0;
            out << juce::String (hz, 2) << "," << juce::String (e, 4) << "," << juce::String (e + (state.eqOn ? state.work.preamp : 0.0), 4);
            if (withFr) out << "," << juce::String (frDisp.at (hz), 4) << "," << juce::String (frDisp.at (hz) + e, 4);
            out << "\n";
        }
        if (f.replaceWithText (out) && filepick::commit (fc, f)) toast (u8 ("Curva salva: ") + f.getFileName());
        else toast (u8 ("Não foi possível gravar ") + f.getFullPathName(), true);
    });
}

// Curva resultante, como no MadCatEQ: a FR do gráfico (suavizada e normalizada) + EQ, sem o preamp, na grade do squiglink.
void MainComponent::exportResultCsv()
{
    if (frDisp.empty()) { toast (u8 ("Nenhuma FR carregada."), true); return; }
    const auto p = findPreset (state.selectedId);
    const auto eqName = p ? u8 (p->preset.name) : genName.isNotEmpty() ? genName : juce::String ("EQ");
    const auto name = juce::File::createLegalFileName (state.fr.name + " + " + eqName);
    chooser = std::make_unique<juce::FileChooser> (u8 ("Baixar a curva resultante (.csv)"),
        juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile (name + ".csv"), "*.csv");
    chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles
                              | juce::FileBrowserComponent::warnAboutOverwriting,
                          [this] (const juce::FileChooser& fc)
    {
        auto f = filepick::saveTarget (fc, "MadCatOTR.txt");
        if (f == juce::File()) return;
        if (! f.hasFileExtension ("csv")) f = f.withFileExtension ("csv");
        const double fs = state.graphRate;
        juce::String out = "Frequency,dB\r\n";
        for (double hz : squig::fValues())
        {
            const double e = state.eqOn ? eq::presetResponseDb (state.work, hz, fs) : 0.0;
            out << juce::String (hz, 4) << "," << juce::String (frDisp.at (hz) + e, 3) << "\r\n";
        }
        if (f.replaceWithText (out, false, false, "\r\n") && filepick::commit (fc, f)) toast (u8 ("Curva resultante baixada: ") + f.getFileName());
        else toast (u8 ("Não foi possível gravar ") + f.getFullPathName(), true);
    });
}

void MainComponent::exportFrCsv()
{
    if (state.fr.empty()) { toast (u8 ("Nenhuma FR carregada."), true); return; }
    chooser = std::make_unique<juce::FileChooser> (u8 ("Baixar FR"),
        juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile (state.fr.name + ".csv"), "*.csv");
    chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles
                              | juce::FileBrowserComponent::warnAboutOverwriting,
                          [this] (const juce::FileChooser& fc)
    {
        auto f = filepick::saveTarget (fc, "MadCatOTR.txt");
        if (f == juce::File()) return;
        juce::String out = "Frequency,dB\r\n";
        const auto& fv = squig::fValues();
        for (size_t i = 0; i < fv.size(); ++i) out << juce::String (fv[i], 4) << "," << juce::String (state.fr.grid[i], 3) << "\r\n";
        if (f.replaceWithText (out) && filepick::commit (fc, f)) toast (u8 ("FR salva: ") + f.getFileName());
    });
}

void MainComponent::showGearMenu()
{
    juce::PopupMenu m;
    m.addItem (i18n::english() ? juce::String::fromUTF8 ("Português") : juce::String ("English"), [this]
    {
        state.lang = i18n::english() ? "pt" : "en";
        saveNow();
        if (onLanguageChanged) onLanguageChanged();
    });
    m.addSeparator();
    if (kMobile) m.addItem (u8 ("Ajustar predefinições dos targets"), ! state.fr.empty(), false, [this] { tunePresets(); });
    m.addItem (u8 ("Baixar a FR do fone (.csv)"), ! state.fr.empty(), false, [this] { exportFrCsv(); });
    m.addItem (u8 ("Exportar o fone completo (.madcatotr)"), ! state.fr.empty() || ! state.presets.empty(), false, [this] { exportPhone(); });
    m.addItem (u8 ("Importar um fone (.madcatotr)"), [this] { importPhone(); });
    m.addSeparator();
    if (! kMobile) {
    m.addItem (u8 ("Abrir a pasta de config do Equalizer APO"), apo.status().installed, false,
               [this] { apo.status().configDir.startAsProcess(); });
    m.addItem (u8 ("Escolher dispositivos no Equalizer APO (Device Selector)"), apo.status().installed, false, [this]
    {
        if (! apo.openDeviceSelector()) toast (u8 ("Device Selector do Equalizer APO não encontrado."), true);
    });
    m.addItem (u8 ("Deixar só o MadCatOTR ativo no config.txt"), apo.status().installed, false, [this]
    {
        confirm (u8 ("Deixar só o MadCatOTR"),
                 u8 ("As outras linhas do config.txt viram comentário (#), com backup."), u8 ("Continuar"), [this]
        {
            juce::String err;
            if (apo.disableOthers (err)) toast (u8 ("Pronto.")); else toast (err, true);
            applyPending = true;
            refreshApoUi();
        });
    });
    m.addItem (u8 ("Restaurar o config.txt original"), apo.hasBackup(), false, [this]
    {
        confirm (u8 ("Restaurar o config.txt"),
                 u8 ("Volta o config.txt do Equalizer APO para como estava antes do app mexer nele. ")
                     + u8 ("O EQ do app deixa de soar até você ativar de novo."), u8 ("Restaurar"), [this]
        {
            juce::String err;
            if (apo.restoreBackup (err)) toast (u8 ("config.txt restaurado.")); else toast (err, true);
            refreshApoUi();
        });
    });
    }
    m.addSeparator();
    {
        juce::String when = u8 ("nunca");
        if (state.updLast > 0)
        {
            const auto d = (int) ((juce::Time::currentTimeMillis() - state.updLast) / (24 * 3600 * 1000LL));
            when = d < 1 ? u8 ("hoje") : d == 1 ? u8 ("ontem") : u8 ("há ") + juce::String (d) + u8 (" dias");
        }
        m.addItem (u8 ("Versão ") + juce::JUCEApplication::getInstance()->getApplicationVersion()
                       + u8 (" · última verificação: ") + when, false, false, nullptr);
        m.addItem (u8 ("Verificar atualização agora"), ! updBusy, false, [this] { checkUpdate (true); });
        m.addItem (u8 ("Verificar ao abrir, a cada 7 dias"), true, state.updMode == "auto", [this]
        {
            state.updMode = state.updMode == "auto" ? "manual" : "auto";
            saveNow();
        });
    }
    m.addSeparator();
    if (! kMobile)
        m.addItem (u8 ("Abrir a pasta de dados do app (presets e IRs)"), [] { store::stateFile().getParentDirectory().startAsProcess(); });
    m.addItem (u8 ("Sobre o MadCatOTR"), [this]
    {
        juce::AlertWindow::showAsync (juce::MessageBoxOptions()
            .withIconType (juce::MessageBoxIconType::NoIcon)
            .withTitle ("MadCatOTR " + juce::JUCEApplication::getInstance()->getApplicationVersion())
            .withMessage (u8 ("EQ paramétrico e Wavelet para fones, com Auto EQ, EasyEQ e IRs, usando o Equalizer APO como motor.\n")
                              + u8 ("Os filtros são calculados como no APO, então o gráfico bate com a medição.\n\n")
                              + u8 ("Auto EQ: motor do squiglink (BSD Zero Clause), o mesmo do MadCatEQ.\n")
                              + u8 ("Salas: RealRoomBRIRs, Universidade de Surrey (licença MIT)."))
            .withButton ("OK", 1)
            .withAssociatedComponent (this), nullptr);
    });
    m.addSeparator();
    m.addItem (u8 ("Resetar o MadCatOTR…"), [this] { resetAll(); });
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (gear));
}

// troca o estado inteiro e remonta a janela (como na troca de idioma)
void MainComponent::replaceState (AppState s)
{
    calc.stop();
    easyCancel();
    easyCalc.stop();
    state = std::move (s);
    saveNow();
    if (onLanguageChanged) onLanguageChanged();
}

void MainComponent::exportPhone()
{
    const auto base = (state.fr.name.isNotEmpty() ? state.fr.name : juce::String ("fone")).replaceCharacters ("\\/:*?\"<>|", "         ").trim();
    chooser = std::make_unique<juce::FileChooser> (u8 ("Exportar o fone"),
        juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("MadCatOTR " + base + ".madcatotr"), "*.madcatotr");
    chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles
                              | juce::FileBrowserComponent::warnAboutOverwriting,
                          [this] (const juce::FileChooser& fc)
    {
        auto f = filepick::saveTarget (fc, "MadCatOTR.txt");
        if (f == juce::File()) return;
        if (! f.hasFileExtension ("madcatotr")) f = f.withFileExtension ("madcatotr");
        f.getParentDirectory().createDirectory();
        if (f.replaceWithText (store::exportPhone (state)) && filepick::commit (fc, f))
            toast (u8 ("Fone exportado: \"") + f.getFileName() + "\"" + (state.presets.empty() ? juce::String()
                       : u8 (", com ") + juce::String ((int) state.presets.size()) + u8 (" Custom(s)")) + ".");
        else toast (u8 ("Não foi possível gravar ") + f.getFullPathName(), true);
    });
}

void MainComponent::importPhone()
{
    chooser = std::make_unique<juce::FileChooser> (u8 ("Importar um fone"),
        juce::File::getSpecialLocation (juce::File::userDocumentsDirectory), "*.madcatotr");
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                          [this] (const juce::FileChooser& fc)
    {
        const auto f = filepick::result (fc);
        if (f == juce::File()) return;
        const auto json = f.loadFileAsString();
        confirm (u8 ("Importar o fone"),
                 u8 ("Troca a FR, a imagem, o target, os presets calculados, os Customs e o EQ atual pelos do arquivo \"")
                     + f.getFileName() + u8 ("\". O que está no app agora se perde (exporte antes, se quiser guardar)."),
                 u8 ("Importar"), [this, json]
        {
            auto s = state;
            juce::String err;
            if (! store::importPhone (s, json, err)) { toast (err, true); return; }
            replaceState (std::move (s));
        });
    });
}

void MainComponent::resetAll()
{
    confirm (u8 ("Resetar o MadCatOTR?"),
             u8 ("Apaga tudo o que o app guardou (Customs, FR, imagem, target, presets calculados, IRs, sala e tema) e volta ao estado inicial, ")
                 + u8 ("para trocar de fone. O Equalizer APO continua instalado.\n\nAntes, se quiser, exporte o fone completo pela engrenagem."),
             u8 ("Resetar"), [this]
    {
        irs::storeDir().deleteRecursively();
        if (apo.status().installed)
        {
            apo.status().configDir.getChildFile ("MadCatOTR-IR").deleteRecursively();
            room::removeFiles (apo.status().configDir);
        }
        AppState s = store::fromVar ({});
        s.lang = state.lang;   // o idioma escolhido continua
        s.updMode = state.updMode;
        s.updLast = state.updLast;
        replaceState (std::move (s));
    });
}

void MainComponent::checkUpdate (bool manual)
{
    if (updBusy) return;
    updBusy = true;
    if (manual) toast (u8 ("Verificando atualização…"));
    updater::check ([safe = juce::Component::SafePointer<MainComponent> (this), manual] (updater::Result r)
    {
        if (safe == nullptr) return;
        auto& self = *safe;
        self.updBusy = false;
        if (! r.ok)
        {
            if (manual) self.toast (u8 ("Não foi possível verificar: ") + u8 (r.error), true);
            return;
        }
        self.state.updLast = juce::Time::currentTimeMillis();
        self.saveNow();
        if (! r.newer)
        {
            if (manual) self.toast (u8 ("Você já está na versão mais recente (") + r.current + ").");
            return;
        }
        self.confirm (u8 ("Nova versão disponível"),
                      "MadCatOTR " + r.latest + u8 (" (você tem a ") + r.current + ").\n"
                          + u8 ("Customs, FR e presets continuam guardados."),
                      u8 ("Atualizar"), [safe, r]
        {
            if (safe == nullptr) return;
           #if JUCE_ANDROID
            if (r.setupUrl.isNotEmpty())
            {
                // baixa o APK e abre o instalador do Android sozinho
                const auto err = androideq::installUpdate (r.setupUrl);
                if (err.isEmpty()) { safe->toast (u8 ("Baixando a atualização… Ao terminar, toque em Instalar.")); return; }
                safe->toast (u8 ("Não foi possível baixar a atualização. Abrindo a página da versão."), true);
                juce::URL (r.pageUrl).launchInDefaultBrowser();
                return;
            }
           #endif
            if (r.setupUrl.isEmpty() || kMobile) { juce::URL (r.setupUrl.isNotEmpty() ? r.setupUrl : r.pageUrl).launchInDefaultBrowser(); return; }
            safe->toast (u8 ("Baixando a atualização…"));
            updater::download (r.setupUrl, [safe, r] (juce::File f, juce::String err)
            {
                if (safe == nullptr) return;
                if (f == juce::File())
                {
                    safe->toast (u8 (err) + u8 (" Abrindo a página da versão."), true);
                    juce::URL (r.pageUrl).launchInDefaultBrowser();
                    return;
                }
                if (f.startAsProcess()) juce::JUCEApplication::getInstance()->systemRequestedQuit();
                else safe->toast (u8 ("Não foi possível abrir o instalador: ") + f.getFullPathName(), true);
            });
        });
    });
}

// ---------------------------------------------------------------------------------------------
// visual

void MainComponent::applyTheme()
{
    const bool dark = state.theme == "dark" || (state.theme != "light" && juce::Desktop::getInstance().isDarkModeActive());
    lnf.setPalette (dark ? Palette::dark() : Palette::light());
    themeLight.setToggleState (state.theme == "light", juce::dontSendNotification);
    themeDark.setToggleState (state.theme == "dark", juce::dontSendNotification);
    if (auto* w = findParentComponentOfClass<juce::DocumentWindow>())
        w->setBackgroundColour (lnf.palette().bg);
    sendLookAndFeelChange();
    egg.setColours (lnf.palette().fg, lnf.palette().bg, lnf.palette().bd);
    irPanel.setItems (&state.irs, state.graphRate);
    refreshPresetList();
    refreshPreamp();
    repaint();
}

void MainComponent::timerCallback()
{
    const auto now = juce::Time::getMillisecondCounter();

    // saída de áudio: na abertura (antes de aplicar o EQ) e a cada segundo
    if (! outSeen || ticks % 50 == 25) { outSeen = true; syncOutput(); }

    // grava no APO no máximo a cada 40 ms, inclusive durante o arrasto (o APO recarrega em ~10 ms
    // depois de perceber a mudança do arquivo), então o som acompanha a mão
    if (applyPending && now - lastApplyMs >= 40)
    {
        applyPending = false;
        lastApplyMs = now;
        applyToApo();
    }
    if (savePending && now - lastChangeMs > 1500 && ! calc.running()) saveNow();

    if (toastLbl.isVisible() && now > toastUntil) toastLbl.setVisible (false);

    // a cada 3 s, confere se o APO ou o config.txt mudaram por fora
    if (kMobile)
    {
        followKeyboard();
        if (++ticks % 100 == 0) refreshAndroidUi();
        return;
    }
    if (++ticks % 150 == 0)
    {
        const auto before = apo.status();
        apo.refresh (false);
        const auto& after = apo.status();
        if (before.installed != after.installed || before.writable != after.writable
            || before.includePresent != after.includePresent || before.otherActiveLines != after.otherActiveLines)
        {
            refreshApoUi();
            if (after.includePresent && after.writable) applyPending = true;
        }
        if (after.installed && after.includePresent && after.writable && ! apo.ourFile().existsAsFile())
            applyPending = true;
    }
}

// Celular: sobe a tela o bastante para o campo em edição não ficar atrás do teclado.
void MainComponent::followKeyboard()
{
    int shift = 0;
    if (const int kb = fieldux::keyboardHeight(); kb > 0)
        if (auto* te = dynamic_cast<juce::TextEditor*> (juce::Component::getCurrentlyFocusedComponent()))
            if (isParentOf (te))
                if (auto* d = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay())
                {
                    const int bottom = te->getScreenBounds().getBottom() + keyboardShift;
                    shift = juce::jlimit (0, kb, bottom + 14 - ((int) d->userBounds.getBottom() - kb));
                }
    if (shift == keyboardShift) return;
    keyboardShift = shift;
    setTransform (juce::AffineTransform::translation (0.0f, (float) -shift));
}

void MainComponent::paint (juce::Graphics& g)
{
    const auto& p = lnf.palette();
    g.fillAll (p.bg);

    if (catMask.isValid())
    {
        // o gato de fundo é montado uma vez por tamanho/tema (desenhar a imagem escalada a cada repaint pesava no celular)
        const auto colour = p.fg.withAlpha (lnf.isDark() ? 0.07f : 0.08f);
        const float scale = g.getInternalContext().getPhysicalPixelScaleFactor();
        if (catCache.getWidth() != juce::roundToInt (getWidth() * scale) || catCache.getHeight() != juce::roundToInt (getHeight() * scale)
            || catCacheColour != colour)
        {
            catCache = juce::Image (juce::Image::ARGB, juce::jmax (1, juce::roundToInt (getWidth() * scale)),
                                    juce::jmax (1, juce::roundToInt (getHeight() * scale)), true);
            juce::Graphics cg (catCache);
            cg.addTransform (juce::AffineTransform::scale (scale));
            auto area = getLocalBounds().toFloat().reduced (getWidth() * 0.1f, getHeight() * 0.1f);
            auto t = juce::RectanglePlacement (juce::RectanglePlacement::centred).getTransformToFit (catMask.getBounds().toFloat(), area);
            cg.setColour (colour);
            cg.drawImageTransformed (catMask, t, true);
            catCacheColour = colour;
        }
        g.drawImage (catCache, getLocalBounds().toFloat());
    }

    if (! kMobile) paintHeader (g);   // no celular, rola com a página
}

void MainComponent::paintHeader (juce::Graphics& g)
{
    const auto& p = lnf.palette();
    g.setColour (p.fg);
    g.setFont (MadCatLookAndFeel::uiFont (20.0f, true));
    g.drawText ("MadCatOTR", headerArea, juce::Justification::centredLeft);
    const float tw = juce::GlyphArrangement::getStringWidth (MadCatLookAndFeel::uiFont (20.0f, true), "MadCatOTR");
    g.setColour (p.mut);
    g.setFont (MadCatLookAndFeel::uiFont (13.0f));
    g.drawText (kMobile ? u8 ("EQ para Android") : u8 ("EQ para Equalizer APO"), headerArea.withTrimmedLeft ((int) tw + 6 + 18 + 10), juce::Justification::centredLeft);   // depois da pata
    if (kMobile) g.drawText ("Preamp", preLblArea, juce::Justification::centredLeft);
    else g.drawFittedText ("Preamp\ndB", preLblArea, juce::Justification::centredTop, 2);
}

// pata logo depois de "MadCatOTR" (18 px, com 8 px de folga para o toque), como no h1 do MadCatEQ
void MainComponent::placePaw()
{
    const int tw = (int) std::ceil (juce::GlyphArrangement::getStringWidth (MadCatLookAndFeel::uiFont (20.0f, true), "MadCatOTR"));
    egg.button.setBounds (headerArea.getX() + tw + 6 - 8, headerArea.getCentreY() - 17 + 1, 34, 34);
    egg.layoutOverlay();
}

void MainComponent::resized()
{
    if (kMobile) { layoutPage(); return; }

    auto all = getLocalBounds().reduced (16);
    if (all.getWidth() > 1040) all = all.withSizeKeepingCentre (1040, all.getHeight());

    auto head = all.removeFromTop (32);
    headerArea = head;
    placePaw();
    gear.setBounds (head.removeFromRight (28).withSizeKeepingCentre (28, 28));
    head.removeFromRight (10);
    themeDark.setBounds (head.removeFromRight (28).withSizeKeepingCentre (28, 28));
    head.removeFromRight (6);
    themeLight.setBounds (head.removeFromRight (28).withSizeKeepingCentre (28, 28));
    all.removeFromTop (10);

    auto row = all.removeFromTop (38);
    {
        const auto f = MadCatLookAndFeel::uiFont (15.0f, true);
        auto width = [&] (const juce::String& s) { return (int) juce::GlyphArrangement::getStringWidth (f, s) + 64; };
        apoBtn.setBounds (row.removeFromLeft (width (apoBtn.getButtonText())));
        row.removeFromLeft (8);
        eqOnBtn.setBounds (row.removeFromLeft (width (eqOnBtn.getButtonText()) - 24));
        row.removeFromLeft (8);
        rateBox.setBounds (row.removeFromRight (130).reduced (0, 4));
        row.removeFromRight (8);
        if (outBtn.isVisible())
        {
            const int room = row.getWidth() - (othersBtn.isVisible() ? width (othersBtn.getButtonText()) - 12 : 0);
            outBtn.setBounds (row.removeFromLeft (juce::jlimit (120, juce::jmax (120, room), width (outBtn.getButtonText()))));
            row.removeFromLeft (8);
        }
        if (othersBtn.isVisible())
            othersBtn.setBounds (row.removeFromLeft (juce::jmin (row.getWidth(), width (othersBtn.getButtonText()) - 20)));
    }
    all.removeFromTop (12);

    // lateral
    auto side = all.removeFromLeft (210);
    all.removeFromLeft (16);
    auto frRow = side.removeFromTop (38);
    imgSlot.setBounds (frRow.removeFromLeft (frRow.getHeight()));
    frRow.removeFromLeft (6);
    if (frClear.isVisible())
    {
        frClear.setBounds (frRow.removeFromRight (24).withSizeKeepingCentre (24, 24));
        frRow.removeFromRight (6);
    }
    frBtn.setBounds (frRow);
    side.removeFromTop (10);
    presets.setBounds (side);

    // editor
    auto bar = all.removeFromBottom (38);
    all.removeFromBottom (10);
    const int graphH = juce::jlimit (250, 460, (int) (all.getHeight() * 0.48));
    auto top = all.removeFromTop (graphH);
    auto pre = top.removeFromRight (64);
    top.removeFromRight (8);
    graph.setBounds (top);
    csvBtn.setBounds (top.getRight() - 36, top.getY() + 6, 30, 30);
    resetBtn.setBounds (csvBtn.getBounds().translated (-34, 0));
    anchorBtn.setBounds (resetBtn.getBounds().translated (-34, 0));
    diskBtn.setBounds (top.getRight() - 38, top.getBottom() - 56, 32, 32);

    preAuto.setBounds (pre.removeFromBottom (28));
    pre.removeFromBottom (6);
    preNum.setBounds (pre.removeFromBottom (28));
    pre.removeFromBottom (4);
    preLblArea = pre.removeFromTop (34);
    preSlider.setBounds (pre);

    all.removeFromTop (10);
    auto tabs = all.removeFromTop (32);
    const int tw = 104;
    for (auto* t : { &tabBands, &tabAuto, &tabEasy, &tabIr, &tabRoom }) { t->setBounds (tabs.removeFromLeft (tw)); tabs.removeFromLeft (6); }
    all.removeFromTop (8);

    auto content = all;
    if (waveletLbl.isVisible())
    {
        auto wr = content.removeFromTop (28);
        waveletDel.setBounds (wr.removeFromRight (150));
        waveletLbl.setBounds (wr);
        content.removeFromTop (4);
    }
    bands.setBounds (content);
    autoPanel.setBounds (all);
    easyPanel.setBounds (all.withHeight (juce::jmin (all.getHeight(), 180)));
    irPanel.setBounds (all);
    roomPanel.setBounds (all.withHeight (juce::jmin (all.getHeight(), 190)));

    const int bw = 112;
    saveBtn.setBounds (bar.removeFromLeft (bw)); bar.removeFromLeft (8);
    saveAsBtn.setBounds (bar.removeFromLeft (bw + 18)); bar.removeFromLeft (8);
    importBtn.setBounds (bar.removeFromLeft (bw)); bar.removeFromLeft (8);
    exportBtn.setBounds (bar.removeFromLeft (bw)); bar.removeFromLeft (8);
    clipLbl.setBounds (bar);

    busyLbl.setBounds (getLocalBounds());
    if (toastLbl.isVisible())
    {
        const auto f = MadCatLookAndFeel::uiFont (14.0f);
        const int textW = (int) juce::GlyphArrangement::getStringWidth (f, toastLbl.getText());
        const int w = juce::jmin (getWidth() - 40, textW + 36);
        const int lines = juce::jmin (5, textW / juce::jmax (1, w - 36) + 1);
        const int h = 18 * lines + 18;
        toastLbl.setBounds ((getWidth() - w) / 2, getHeight() - h - 20, w, h);
    }
}

// ---------------------------------------------------------------------------------------------
// Celular: a página

void MainComponent::setupPage()
{
    tabPresets.getProperties().set ("bold", true);
    addAndMakeVisible (tabPresets);
    for (auto [b, id] : { std::pair<juce::TextButton*, const char*> { &tabPresets, "presets" }, { &tabBands, "bands" }, { &tabAuto, "auto" }, { &tabEasy, "easy" } })
        b->onClick = [this, id = juce::String (id)] { setTab (state.tab == id ? juce::String() : id); };
    state.tab.clear();
    roundIcon (lockBtn, "lock", u8 ("Liberar edição"));
    lockBtn.onClick = [this] { editing = ! editing; refreshPage(); };
    calcLbl.setFont (MadCatLookAndFeel::uiFont (12.5f));
    calcLbl.setJustificationType (juce::Justification::centred);
    addAndMakeVisible (lockBtn);
    addChildComponent (calcLbl);

    // tudo o que está na tela passa para dentro da página; aviso e "calculando" ficam por cima
    const auto children = getChildren();
    for (auto* c : children)
        if (c != &toastLbl && c != &busyLbl && c != &tooltips) page.addChildComponent (c);
    for (juce::Component* c : std::initializer_list<juce::Component*> { &tabIr, &tabRoom, &saveAsBtn, &rateBox,
                                                                        &othersBtn, &irPanel, &roomPanel })
        c->setVisible (false);

    preSlider.setViewportIgnoreDragFlag (true);   // arrastar o preamp não rola a página
    graph.setViewportIgnoreDragFlag (true);
    page.onPaint = [this] (juce::Graphics& g) { paintHeader (g); };
    pageView.setViewedComponent (&page, false);
    pageView.setScrollBarsShown (false, false, true, false);
   #if MADCAT_PREVIEW_MOBILE
    pageView.setScrollOnDragMode (juce::Viewport::ScrollOnDragMode::all);
   #endif
    addAndMakeVisible (pageView, 0);
}

void MainComponent::toggleOpen (const char* id)
{
    if (isOpen (id)) state.openGroups.removeString (id); else state.openGroups.add (id);
    savePending = true;
    refreshPage();
    refreshTargetOverlay();
}

void MainComponent::refreshPage()
{
    if (state.tab != "presets" && state.tab != "bands" && state.tab != "auto" && state.tab != "easy") state.tab.clear();
    for (auto [b, id] : { std::pair<juce::TextButton*, const char*> { &tabPresets, "presets" }, { &tabBands, "bands" }, { &tabAuto, "auto" }, { &tabEasy, "easy" } })
    {
        b->setVisible (true);
        b->setToggleState (state.tab == id, juce::dontSendNotification);
    }
    presets.setVisible (state.tab == "presets");
    autoPanel.setVisible (state.tab == "auto");
    easyPanel.setVisible (state.tab == "easy");
    bands.setVisible (state.tab == "bands");
    lockBtn.getProperties().set ("icon", editing ? "unlock" : "lock");
    lockBtn.setToggleState (editing, juce::dontSendNotification);
    // travado, o dedo no gráfico rola a página em vez de arrastar uma banda
    graph.setInterceptsMouseClicks (editing, editing);
    frClear.setVisible (! state.fr.empty());
    refreshWaveletBar();
    layoutPage();
}

void MainComponent::layoutPage()
{
    if (getWidth() <= 0 || pageView.getViewedComponent() == nullptr) return;
    auto screen = getLocalBounds();
    if (auto* d = juce::Desktop::getInstance().getDisplays().getDisplayForRect (getScreenBounds()))
    {
        // não desenha embaixo da barra de status e da barra de navegação do Android
        const auto safe = d->safeAreaInsets;
        screen = screen.withTrimmedTop ((int) safe.getTop()).withTrimmedBottom ((int) safe.getBottom())
                       .withTrimmedLeft ((int) safe.getLeft()).withTrimmedRight ((int) safe.getRight());
    }
    pageView.setBounds (screen);

    const int w = juce::jmin (screen.getWidth() - 24, 600), x = (screen.getWidth() - w) / 2;
    int y = 10;
    auto take = [&] (int h, int gap) { const juce::Rectangle<int> b (x, y, w, h); y += h + gap; return b; };

    auto head = take (32, 10);
    headerArea = head;
    placePaw();
    gear.setBounds (head.removeFromRight (32));
    head.removeFromRight (6);
    themeDark.setBounds (head.removeFromRight (32));
    head.removeFromRight (6);
    themeLight.setBounds (head.removeFromRight (32));

    auto row = take (38, 8);
    eqOnBtn.setBounds (row.removeFromRight (juce::jmin (130, row.getWidth() / 3)));
    row.removeFromRight (6);
    apoBtn.setBounds (row);
    if (outBtn.isVisible()) outBtn.setBounds (take (34, 8));

    row = take (38, calcLbl.isVisible() ? 4 : 10);
    imgSlot.setBounds (row.removeFromLeft (38));
    row.removeFromLeft (6);
    if (! state.fr.empty())
    {
        frClear.setBounds (row.removeFromRight (28).withSizeKeepingCentre (28, 28));
        row.removeFromRight (6);
    }
    frBtn.setBounds (row);
    if (calcLbl.isVisible()) calcLbl.setBounds (take (20, 6));

    const auto g = take (juce::jlimit (230, 340, w * 80 / 100), 6);
    graph.setBounds (g);
    auto corner = juce::Rectangle<int> (g.getRight() - 36, g.getY() + 6, 30, 30);
    for (auto* b : { &lockBtn, &csvBtn, &resetBtn, &anchorBtn }) { b->setBounds (corner); corner.translate (-34, 0); }
    diskBtn.setBounds (g.getRight() - 38, g.getBottom() - 56, 32, 32);
    clipLbl.setBounds (g.getX() + 8, g.getBottom() - 48, g.getWidth() - 52, 20);

    row = take (30, 12);
    preLblArea = row.removeFromLeft (56);
    preAuto.setBounds (row.removeFromRight (58));
    row.removeFromRight (6);
    preNum.setBounds (row.removeFromRight (58));
    row.removeFromRight (8);
    preSlider.setBounds (row);

    row = take (38, 14);
    {
        const int gap = 6, bw = (w - gap * 2) / 3;
        for (auto* b : { &saveBtn, &importBtn, &exportBtn }) { b->setBounds (row.removeFromLeft (bw)); row.removeFromLeft (gap); }
    }

    row = take (34, 10);
    {
        juce::Array<juce::TextButton*> shown { &tabPresets, &tabBands, &tabAuto, &tabEasy };
        const int gap = 4, tw = (row.getWidth() - gap * (shown.size() - 1)) / shown.size();
        for (auto* t : shown) { t->getProperties().set ("fontSize", 12.5f); t->setBounds (row.removeFromLeft (tw)); row.removeFromLeft (gap); }
    }

    if (state.tab == "bands")
    {
        if (waveletLbl.isVisible())
        {
            row = take (44, 4);
            waveletDel.setBounds (row.removeFromRight (120));
            waveletLbl.setBounds (row);
        }
        bands.setBounds (take (BandList::headH + BandList::rowH * (int) state.work.bands.size() + 38, 12));
    }

    if (state.tab == "presets")
    {
        presets.setBounds (x, y, w, juce::jmax (1, presets.getHeight()));   // a largura define a altura do conteúdo
        presets.setBounds (take (presets.contentHeight(), 12));
    }
    if (state.tab == "auto") autoPanel.setBounds (take (228, 12));
    if (state.tab == "easy") easyPanel.setBounds (take (246, 12));

    page.setSize (screen.getWidth(), y + 10);
    page.repaint();

    busyLbl.setBounds (getLocalBounds());
    if (toastLbl.isVisible())
    {
        const auto f = MadCatLookAndFeel::uiFont (14.0f);
        const int textW = (int) juce::GlyphArrangement::getStringWidth (f, toastLbl.getText());
        const int tw = juce::jmin (getWidth() - 24, textW + 36);
        const int lines = juce::jmin (6, textW / juce::jmax (1, tw - 36) + 1);
        const int h = 18 * lines + 18;
        toastLbl.setBounds ((getWidth() - tw) / 2, screen.getBottom() - h - 24, tw, h);
    }
}

// ---------------------------------------------------------------------------------------------
// Perfil por saída

OutBind* MainComponent::findBind (const juce::String& key)
{
    for (auto& b : state.outBinds) if (b.key == key) return &b;
    return nullptr;
}

juce::String MainComponent::bindName (const OutBind& b) const
{
    if (b.off) return u8 ("sem EQ");
    if (const auto p = findPreset (b.presetId)) return p->id.startsWith ("builtin:") ? u8 ("sem EQ") : u8 (p->preset.name);
    return u8 (b.preset.name);
}

// Os presets vinculados mudam (editados e salvos, recalculados com outra FR): a cópia acompanha.
void MainComponent::refreshBindPresets()
{
    for (auto& b : state.outBinds)
        if (! b.off)
            if (const auto p = findPreset (b.presetId)) b.preset = p->preset;
}

void MainComponent::syncOutput()
{
    const auto now = outputs::current();
    const bool changed = ! (now == outDev);
    outDev = now;
    if (outDev.key.isNotEmpty() && outDev.key != state.outKey)
        if (auto* b = findBind (outDev.key); b != nullptr && ! b->off) applyBind (*b);
    if (changed) refreshOutUi();
}

void MainComponent::applyBind (const OutBind& b)
{
    const juce::ScopedValueSetter<bool> applying (outApplying, true);
    const auto p = findPreset (b.presetId);
    const auto next = p ? p->preset : b.preset;
    easyCancel();
    wantPreset.clear();

    // o que estava na tela sem salvar não se perde
    const auto& cur = anchorOn ? anchorEdit : state.work;
    const bool unsaved = (anchorOn || isModified())
                         && ! (cur.bands == next.bands && cur.graphic == next.graphic && std::abs (cur.preamp - next.preamp) < 0.005);
    if (unsaved)
    {
        StoredPreset sp;
        sp.id = state.selectedId;
        sp.preset = cur;
        if (genName.isNotEmpty()) sp.preset.name = genName.toStdString();
        state.outStash = sp;
    }
    anchorOn = false;
    anchorBtn.setToggleState (false, juce::dontSendNotification);

    state.outKey = b.key;
    state.work = next;
    state.selectedId = p ? b.presetId : juce::String();
    genName = p ? juce::String() : u8 (b.preset.name);
    graph.setSelected (0);
    workChanged (true);
    refreshPresetList();
    refreshTargetOverlay();
    toast (outputs::label (b.key, b.name) + ": " + bindName (b)
           + (unsaved ? u8 (". O ajuste que não estava salvo ficou guardado no botão da saída.") : juce::String()));
}

void MainComponent::bindOutput (bool off)
{
    if (outDev.key.isEmpty()) return;
    if (! off && (isModified() || anchorOn))
    {
        if (anchorOn) toggleAnchor();   // vale a edição, não o original
        if (isModified()) quickSave();
    }
    OutBind b;
    b.key = outDev.key;
    b.name = outDev.name;
    b.off = off;
    if (! off)
    {
        b.presetId = state.selectedId;
        b.preset = state.work;
    }
    if (auto* old = findBind (b.key)) *old = b; else state.outBinds.push_back (b);
    state.outKey = outDev.key;
    bindsChanged();
    toast (outputs::label (b.key, b.name) + ": " + bindName (b));
}

void MainComponent::unbindOutput (const juce::String& key)
{
    auto& v = state.outBinds;
    v.erase (std::remove_if (v.begin(), v.end(), [&] (const OutBind& b) { return b.key == key; }), v.end());
    bindsChanged();
}

void MainComponent::bindsChanged()
{
    applyPending = true;
    saveNow();
    refreshOutUi();
}

void MainComponent::refreshOutUi()
{
    outBtn.setVisible (outDev.key.isNotEmpty());
    const auto name = outputs::label (outDev.key, outDev.name);
    juce::String t;
    if (auto* b = findBind (outDev.key)) t = name + juce::String::fromUTF8 (" \xe2\x86\x92 ") + bindName (*b);
    else if (outDev.speaker && ! state.outBinds.empty()) t = name + juce::String::fromUTF8 (" \xe2\x86\x92 ") + u8 ("sem EQ");
    else t = u8 ("Saída: ") + name;
    outBtn.setButtonText (t);
    outBtn.setTooltip (u8 ("Perfil por saída: o preset vinculado a este fone, DAC ou caixa entra sozinho quando ele é a saída de áudio."));
    resized();
}

void MainComponent::onOutButton()
{
    syncOutput();
    if (outDev.key.isEmpty()) return;
    auto* b = findBind (outDev.key);
    juce::PopupMenu m;
    if (! kMobile && ! outDev.apo)
        m.addItem (u8 ("O Equalizer APO não está nesta saída: abrir o Device Selector"), [this]
        {
            if (! apo.openDeviceSelector()) toast (u8 ("Device Selector do Equalizer APO não encontrado."), true);
        });
    const bool unsaved = anchorOn || isModified();
    const auto current = findPreset (state.selectedId);
    juce::String use;
    if (unsaved) use = u8 ("Salvar o ajuste da tela e usar nesta saída");
    else use = u8 ("Usar nesta saída: ") + (state.selectedId.startsWith ("builtin:") || ! current ? u8 ("sem EQ") : u8 (current->preset.name));
    m.addItem (use, true, b != nullptr && ! b->off && ! unsaved && b->presetId == state.selectedId,
               [this] { bindOutput (state.selectedId.startsWith ("builtin:") && ! isModified()); });
    if (! (state.selectedId.startsWith ("builtin:") && ! unsaved))
        m.addItem (u8 ("Sem EQ nesta saída"), true, b != nullptr && b->off, [this] { bindOutput (true); });
    if (b != nullptr) m.addItem (u8 ("Desvincular esta saída"), [this, key = outDev.key] { unbindOutput (key); });

    if (state.outStash)
    {
        m.addSeparator();
        m.addItem (u8 ("Voltar ao ajuste não salvo: ") + u8 (state.outStash->preset.name), [this]
        {
            if (! state.outStash) return;
            const auto s = *state.outStash;
            state.outStash.reset();
            easyCancel();
            state.selectedId = findPreset (s.id) ? s.id : juce::String();
            genName = state.selectedId.isEmpty() ? u8 (s.preset.name) : juce::String();
            state.work = s.preset;
            graph.setSelected (0);
            workChanged (true);
            refreshPresetList();
            refreshTargetOverlay();
        });
    }

    juce::PopupMenu others;
    for (auto& o : state.outBinds)
        if (o.key != outDev.key)
        {
            const auto label = outputs::label (o.key, o.name);
            others.addItem (label + ": " + bindName (o), [this, key = o.key, label]
            {
                confirm (u8 ("Desvincular"), label, u8 ("Desvincular"), [this, key] { unbindOutput (key); });
            });
        }
    if (others.getNumItems() > 0) { m.addSeparator(); m.addSubMenu (u8 ("Outras saídas vinculadas"), others); }
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (outBtn));
}

// ---------------------------------------------------------------------------------------------
// Imagem do fone

void PhoneImageSlot::paint (juce::Graphics& g)
{
    const auto& p = static_cast<MadCatLookAndFeel&> (getLookAndFeel()).palette();
    const auto r = getLocalBounds().toFloat().reduced (1.0f);
    juce::Path clip;
    clip.addRoundedRectangle (r, 10.0f);
    if (image.isValid())
    {
        g.saveState();
        g.reduceClipRegion (clip);
        g.drawImage (image, r, juce::RectanglePlacement::centred | juce::RectanglePlacement::fillDestination);
        g.restoreState();
    }
    else
    {
        g.setColour (p.mut);
        const float c = r.getWidth() * 0.5f;
        juce::Path pic;
        const auto in = r.reduced (r.getWidth() * 0.28f);
        pic.addRoundedRectangle (in, 3.0f);
        g.strokePath (pic, juce::PathStrokeType (1.4f));
        g.fillEllipse (in.getX() + in.getWidth() * 0.62f, in.getY() + in.getHeight() * 0.18f, c * 0.16f, c * 0.16f);
        juce::Path m;
        m.startNewSubPath (in.getX() + 2, in.getBottom() - 2);
        m.lineTo (in.getX() + in.getWidth() * 0.38f, in.getY() + in.getHeight() * 0.45f);
        m.lineTo (in.getX() + in.getWidth() * 0.62f, in.getBottom() - in.getHeight() * 0.25f);
        m.lineTo (in.getRight() - 2, in.getY() + in.getHeight() * 0.55f);
        g.strokePath (m, juce::PathStrokeType (1.4f));
    }
    g.setColour (hover ? p.ac : p.bd);
    const float dash[] = { 4.0f, 3.0f };
    juce::Path border;
    juce::PathStrokeType (1.2f).createDashedStroke (border, clip, image.isValid() ? nullptr : dash, image.isValid() ? 0 : 2);
    g.strokePath (image.isValid() ? clip : border, juce::PathStrokeType (1.2f));
}

void PhoneImageSlot::mouseUp (const juce::MouseEvent& e)
{
    if (e.mouseWasClicked() && onClick) onClick();
}

bool PhoneImageSlot::isInterestedInFileDrag (const juce::StringArray& files)
{
    for (auto& f : files)
        if (juce::File (f).hasFileExtension ("jpg;jpeg;png;gif;bmp")) return true;
    return false;
}

void PhoneImageSlot::filesDropped (const juce::StringArray& files, int, int)
{
    hover = false;
    repaint();
    for (auto& f : files)
        if (juce::File (f).hasFileExtension ("jpg;jpeg;png;gif;bmp")) { if (onDrop) onDrop (juce::File (f)); return; }
}

void MainComponent::refreshPhoneImage()
{
    imgSlot.image = phoneimg::fromBase64 (state.phoneImg);
    imgSlot.setTooltip (imgSlot.image.isValid()
        ? u8 ("Imagem do fone. Clique para trocar, ajustar o enquadramento ou remover.")
        : u8 ("Imagem do fone (JPEG ou PNG): vai junto ao exportar o fone.\nClique ou arraste a imagem aqui."));
    imgSlot.repaint();
}

void MainComponent::pickPhoneImage()
{
    chooser = std::make_unique<juce::FileChooser> (u8 ("Imagem do fone"), juce::File(), "*.jpg;*.jpeg;*.png;*.gif;*.bmp");
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                          [this] (const juce::FileChooser& fc)
    {
        if (auto f = filepick::result (fc); f != juce::File()) setPhoneImage (f);
    });
}

void MainComponent::setPhoneImage (const juce::File& f)
{
    const auto img = juce::ImageFileFormat::loadFrom (f);
    if (! img.isValid()) { toast (f.getFileName() + u8 (": não é uma imagem válida."), true); return; }
    auto a = phoneimg::analyze (img);
    const auto start = a.autoSquare;
    juce::Component::SafePointer<MainComponent> safe (this);
    ImageCropDialog::show (this, a, start, [safe, a] (std::optional<juce::Rectangle<float>> r)
    {
        if (safe == nullptr || ! r) return;
        safe->state.phoneImg = phoneimg::toBase64Jpeg (phoneimg::render (a, *r));
        safe->refreshPhoneImage();
        safe->savePending = true;
        safe->toast (u8 ("Imagem carregada."));
    });
}

void MainComponent::adjustPhoneImage()
{
    const auto img = phoneimg::fromBase64 (state.phoneImg);
    if (! img.isValid()) return;
    auto a = phoneimg::analyze (img);
    const float s = (float) std::max (img.getWidth(), img.getHeight());
    juce::Component::SafePointer<MainComponent> safe (this);
    ImageCropDialog::show (this, a, { 0, 0, s, s }, [safe, a] (std::optional<juce::Rectangle<float>> r)
    {
        if (safe == nullptr || ! r) return;
        safe->state.phoneImg = phoneimg::toBase64Jpeg (phoneimg::render (a, *r));
        safe->refreshPhoneImage();
        safe->savePending = true;
    });
}

void MainComponent::phoneImageMenu()
{
    juce::PopupMenu m;
    m.addItem (u8 ("Trocar a imagem"), [this] { pickPhoneImage(); });
    m.addItem (u8 ("Ajustar o enquadramento (mover e dar zoom)"), [this] { adjustPhoneImage(); });
    m.addItem (u8 ("Remover a imagem"), [this] { state.phoneImg.clear(); refreshPhoneImage(); savePending = true; });
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (imgSlot));
}
