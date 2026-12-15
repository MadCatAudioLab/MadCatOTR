#include "BandList.h"
#include "I18n.h"
#include "Theme.h"

static const Palette& palOf (juce::Component& c)
{
    return static_cast<MadCatLookAndFeel&> (c.getLookAndFeel()).palette();
}

// ---------------------------------------------------------------------------------------------

namespace fieldux
{
void recolour (juce::TextEditor& te)
{
    te.applyColourToAllText (te.getLookAndFeel().findColour (juce::TextEditor::textColourId), false);
}

int keyboardHeight()
{
   #if JUCE_ANDROID
    if (auto* d = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay()) return d->keyboardInsets.getBottom();
   #endif
    return 0;
}

void openKeyboard (juce::TextEditor& te)
{
   #if JUCE_ANDROID
    juce::Timer::callAfterDelay (350, [safe = juce::Component::SafePointer<juce::TextEditor> (&te)]
    {
        if (safe == nullptr || safe->isReadOnly() || ! safe->hasKeyboardFocus (true) || keyboardHeight() > 0) return;
        safe->setReadOnly (true);    // solta e pede de novo a entrada de texto
        safe->setReadOnly (false);
    });
   #else
    juce::ignoreUnused (te);
   #endif
}

juce::TextInputTarget::VirtualKeyboardType keyboardFor (bool negative)
{
    return negative ? juce::TextInputTarget::textKeyboard : juce::TextInputTarget::decimalKeyboard;
}
}

NumberField::NumberField()
{
    setJustification (juce::Justification::centred);
    setInputRestrictions (12, "0123456789.,-+");
    setSelectAllWhenFocused (true);
    setFont (MadCatLookAndFeel::uiFont (14.0f));
    setIndents (4, 0);
    onReturnKey = [this] { commit(); };
    onFocusLost = [this] { commit(); if (! hasKeyboardFocus (true)) setHighlightedRegion ({}); };
    onEscapeKey = [this] { setValue (last, dec); };
}

void NumberField::setValue (double v, int decimals)
{
    last = v;
    dec = decimals;
    if (! hasKeyboardFocus (true))
        setText (juce::String (v, decimals), juce::dontSendNotification);
}

void NumberField::commit()
{
    const auto t = getText().trim().replaceCharacter (',', '.');
    if (t.isEmpty() || ! t.containsAnyOf ("0123456789")) { setText (juce::String (last, dec), false); return; }
    const double v = juce::jlimit (minV, maxV, t.getDoubleValue());
    setText (juce::String (v, dec), false);
    if (std::abs (v - last) > 1e-12)
    {
        last = v;
        if (onCommit) onCommit (v);
    }
}

bool NumberField::keyPressed (const juce::KeyPress& k)
{
    // setas: ajuste fino (Shift = 10x)
    if (k.getKeyCode() == juce::KeyPress::upKey || k.getKeyCode() == juce::KeyPress::downKey)
    {
        const double s = step * (k.getModifiers().isShiftDown() ? 10 : 1) * (k.getKeyCode() == juce::KeyPress::upKey ? 1 : -1);
        const double v = juce::jlimit (minV, maxV, last + s);
        setText (juce::String (v, dec), false);
        selectAll();
        last = v;
        if (onCommit) onCommit (v);
        return true;
    }
    return TextEditor::keyPressed (k);
}

void NumberField::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    if (! hasKeyboardFocus (true)) { Component::mouseWheelMove (e, w); return; }
    const double v = juce::jlimit (minV, maxV, last + (w.deltaY > 0 ? step : -step));
    setText (juce::String (v, dec), false);
    last = v;
    if (onCommit) onCommit (v);
}

// ---------------------------------------------------------------------------------------------

BandRow::BandRow()
{
    num.setJustificationType (juce::Justification::centred);
    num.setFont (MadCatLookAndFeel::uiFont (13.0f));
    num.setInterceptsMouseClicks (false, false);
    addAndMakeVisible (num);

    on.setTooltip (u8 ("Liga ou desliga esta banda."));
    addAndMakeVisible (on);

    int id = 1;
    for (auto t : eq::allTypes())
    {
        juce::String label = eq::typeName (t);
        switch (t)
        {
            case eq::Type::PK:  label = u8 ("PK (pico)"); break;
            case eq::Type::LSC: label = u8 ("LSC (shelf grave)"); break;
            case eq::Type::HSC: label = u8 ("HSC (shelf agudo)"); break;
            case eq::Type::LS:  label = u8 ("LS (shelf grave, canto)"); break;
            case eq::Type::HS:  label = u8 ("HS (shelf agudo, canto)"); break;
            case eq::Type::LP:  label = u8 ("LP (passa-baixas)"); break;
            case eq::Type::HP:  label = u8 ("HP (passa-altas)"); break;
            case eq::Type::NO:  label = u8 ("NO (notch)"); break;
            case eq::Type::AP:  label = u8 ("AP (all-pass)"); break;
            case eq::Type::BP:  label = u8 ("BP (passa-banda)"); break;
        }
        type.addItem (label, id++);
    }
    addAndMakeVisible (type);

    fc.minV = 10; fc.maxV = 24000; fc.step = 1;
    gain.minV = -30; gain.maxV = 30; gain.step = 0.1;
    q.minV = 0.1; q.maxV = 20; q.step = 0.01;
    for (auto* f : { &fc, &gain, &q })
    {
        addAndMakeVisible (*f);
        f->onFocusIn = [this] { if (onFocus) onFocus(); };
    }

    del.getProperties().set ("round", true);
    del.getProperties().set ("icon", "x");
    del.setTooltip (u8 ("Remover a banda."));
    addAndMakeVisible (del);
}

void BandRow::show (int index, const eq::Band& b, bool sel)
{
    isSelected = sel;
    num.setText (juce::String (index + 1), juce::dontSendNotification);
    on.setToggleState (b.enabled, juce::dontSendNotification);

    const auto types = eq::allTypes();
    for (int i = 0; i < (int) types.size(); ++i)
        if (types[(size_t) i] == b.type) type.setSelectedId (i + 1, juce::dontSendNotification);

    fc.setValue (b.fc, b.fc < 100 ? 1 : 0);
    gain.setValue (eq::typeHasGain (b.type) ? b.gain : 0.0, 1);
    gain.setEnabled (eq::typeHasGain (b.type));
    q.setValue (b.q, 2);
    repaint();
}

void BandRow::resized()
{
    auto r = getLocalBounds().reduced (0, 3);
    num.setBounds (r.removeFromLeft (28));
    on.setBounds (r.removeFromLeft (44));
    r.removeFromLeft (4);
    del.setBounds (r.removeFromRight (r.getHeight()).reduced (2));
    r.removeFromRight (6);
    const int w = (r.getWidth() - 3 * 6) / 4;
    type.setBounds (r.removeFromLeft (w + 20)); r.removeFromLeft (6);
    const int w2 = (r.getWidth() - 2 * 6) / 3;
    fc.setBounds (r.removeFromLeft (w2)); r.removeFromLeft (6);
    gain.setBounds (r.removeFromLeft (w2)); r.removeFromLeft (6);
    q.setBounds (r);
}

void BandRow::paint (juce::Graphics& g)
{
    if (isSelected)
    {
        g.setColour (palOf (*this).gr);
        g.fillRoundedRectangle (getLocalBounds().toFloat(), 6.0f);
    }
}

void BandRow::mouseDown (const juce::MouseEvent&)
{
    if (onFocus) onFocus();
}

// ---------------------------------------------------------------------------------------------

BandList::BandList()
{
    view.setViewedComponent (&content, false);
    view.setScrollBarsShown (true, false);
    view.setScrollBarThickness (8);
    addAndMakeVisible (view);

    add.getProperties().set ("icon", "plus");
    add.setTooltip (u8 ("Acrescentar uma banda PK em 1 kHz (ou dê duplo clique no gráfico)."));
    add.onClick = [this] { if (onAdd) onAdd(); };
    addAndMakeVisible (add);
}

void BandList::setSelected (int i)
{
    selected = i;
    for (int k = 0; k < rows.size(); ++k)
    {
        rows[k]->isSelected = k == i;
        rows[k]->repaint();
    }
    if (auto* r = rows[i])
        view.autoScroll (0, r->getBottom() - view.getViewPositionY() > view.getHeight() ? view.getHeight() + 20 : 0, 30, 30);
}

void BandList::refresh()
{
    if (preset == nullptr) return;
    const int n = (int) preset->bands.size();

    if (rows.size() != n)
    {
        rows.clear();
        for (int i = 0; i < n; ++i)
        {
            auto* r = rows.add (new BandRow());
            content.addAndMakeVisible (r);

            auto select = [this, i] { selected = i; setSelected (i); if (onSelect) onSelect (i); };
            r->onFocus = select;

            r->on.onClick = [this, i, r]
            {
                preset->bands[(size_t) i].enabled = r->on.getToggleState();
                if (onEdit) onEdit();
            };
            r->type.onChange = [this, i, r]
            {
                const auto t = eq::allTypes()[(size_t) r->type.getSelectedId() - 1];
                auto& b = preset->bands[(size_t) i];
                if (b.type == t) return;
                b.type = t;
                if (! eq::typeHasGain (t)) b.gain = 0.0;
                if (t == eq::Type::LP || t == eq::Type::HP) b.q = 0.707;
                if (eq::isShelf (t) && b.q > 2) b.q = 0.707;
                if (onSelect) onSelect (i);
                if (onEdit) onEdit();
            };
            r->fc.onCommit   = [this, i] (double v) { preset->bands[(size_t) i].fc = v;   if (onEdit) onEdit(); };
            r->gain.onCommit = [this, i] (double v) { preset->bands[(size_t) i].gain = v; if (onEdit) onEdit(); };
            r->q.onCommit    = [this, i] (double v) { preset->bands[(size_t) i].q = v;    if (onEdit) onEdit(); };
            r->del.onClick = [this, i]
            {
                // adiado: a linha (e este botão) é recriada quando o número de bandas muda
                juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<BandList> (this), i]
                {
                    if (safe == nullptr || safe->preset == nullptr || i >= (int) safe->preset->bands.size()) return;
                    safe->preset->bands.erase (safe->preset->bands.begin() + i);
                    safe->selected = juce::jmax (0, juce::jmin (safe->selected, (int) safe->preset->bands.size() - 1));
                    if (safe->onSelect) safe->onSelect (safe->selected);
                    if (safe->onEdit) safe->onEdit();
                });
            };
        }
        layoutRows();
    }

    for (int i = 0; i < n; ++i)
        rows[i]->show (i, preset->bands[(size_t) i], i == selected);

    add.setEnabled (n < maxBands);
}

void BandList::layoutRows()
{
    const int w = view.getWidth() - (rows.size() * rowH > view.getHeight() ? 10 : 0);
    content.setSize (juce::jmax (0, w), rows.size() * rowH);
    for (int i = 0; i < rows.size(); ++i)
        rows[i]->setBounds (0, i * rowH, content.getWidth(), rowH);
}

void BandList::resized()
{
    auto r = getLocalBounds();
    r.removeFromTop (headH);
    add.setBounds (r.removeFromBottom (34).removeFromLeft (120).reduced (0, 2));
    r.removeFromBottom (4);
    view.setBounds (r);
    layoutRows();
}

void BandList::paint (juce::Graphics& g)
{
    // cabeçalho, alinhado com as colunas da BandRow
    const auto& p = palOf (*this);
    g.setFont (MadCatLookAndFeel::uiFont (13.0f, true));
    g.setColour (p.fg);
    auto r = getLocalBounds().removeFromTop (headH).withTrimmedRight (rows.size() * rowH > view.getHeight() ? 10 : 0);
    g.drawText ("#", r.removeFromLeft (28), juce::Justification::centred);
    g.drawText (u8 ("Ligada"), r.removeFromLeft (44), juce::Justification::centred);
    r.removeFromLeft (4);
    r.removeFromRight (r.getHeight() + 10 + 6);
    const int w = (r.getWidth() - 3 * 6) / 4;
    g.drawText (u8 ("Tipo"), r.removeFromLeft (w + 20).withTrimmedLeft (6), juce::Justification::centredLeft); r.removeFromLeft (6);
    const int w2 = (r.getWidth() - 2 * 6) / 3;
    g.drawText (u8 ("Freq (Hz)"), r.removeFromLeft (w2), juce::Justification::centred); r.removeFromLeft (6);
    g.drawText (u8 ("Ganho (dB)"), r.removeFromLeft (w2), juce::Justification::centred); r.removeFromLeft (6);
    g.drawText ("Q", r, juce::Justification::centred);
}
