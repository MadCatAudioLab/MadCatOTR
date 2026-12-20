#include "Theme.h"
#include "PawEgg.h"

MadCatLookAndFeel::MadCatLookAndFeel()
{
   #if JUCE_WINDOWS
    setDefaultSansSerifTypefaceName ("Segoe UI");
   #endif
    setPalette (Palette::light());
}

juce::Font MadCatLookAndFeel::uiFont (float h, bool bold)
{
    return juce::Font (juce::FontOptions (h, bold ? juce::Font::bold : juce::Font::plain));
}

void MadCatLookAndFeel::setPalette (const Palette& p)
{
    pal = p;
    dark = p.bg.getBrightness() < 0.5f;

    setColour (juce::ResizableWindow::backgroundColourId, pal.bg);
    setColour (juce::DocumentWindow::textColourId, pal.fg);
    setColour (juce::Label::textColourId, pal.fg);
    setColour (juce::TextButton::buttonColourId, juce::Colours::transparentBlack);
    setColour (juce::TextButton::buttonOnColourId, pal.ac);
    setColour (juce::TextButton::textColourOffId, pal.fg);
    setColour (juce::TextButton::textColourOnId, pal.acf);
    setColour (juce::ComboBox::backgroundColourId, juce::Colours::transparentBlack);
    setColour (juce::ComboBox::textColourId, pal.fg);
    setColour (juce::ComboBox::outlineColourId, pal.bd);
    setColour (juce::ComboBox::arrowColourId, pal.mut);
    setColour (juce::PopupMenu::backgroundColourId, pal.bg);
    setColour (juce::PopupMenu::textColourId, pal.fg);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, pal.ac);
    setColour (juce::PopupMenu::highlightedTextColourId, pal.acf);
    setColour (juce::TextEditor::backgroundColourId, juce::Colours::transparentBlack);
    setColour (juce::TextEditor::textColourId, pal.fg);
    setColour (juce::TextEditor::outlineColourId, pal.bd);
    setColour (juce::TextEditor::focusedOutlineColourId, pal.ac);
    setColour (juce::TextEditor::highlightColourId, pal.ac.withAlpha (0.3f));
    setColour (juce::TextEditor::highlightedTextColourId, pal.fg);
    setColour (juce::CaretComponent::caretColourId, pal.fg);
    setColour (juce::Slider::thumbColourId, pal.ac);
    setColour (juce::Slider::trackColourId, pal.ac);
    setColour (juce::Slider::backgroundColourId, pal.bd);
    setColour (juce::ScrollBar::thumbColourId, pal.mut.withAlpha (0.5f));
    setColour (juce::ToggleButton::textColourId, pal.fg);
    setColour (juce::ToggleButton::tickColourId, pal.acf);
    setColour (juce::ToggleButton::tickDisabledColourId, pal.mut);
    setColour (juce::AlertWindow::backgroundColourId, pal.bg);
    setColour (juce::AlertWindow::textColourId, pal.fg);
    setColour (juce::AlertWindow::outlineColourId, pal.bd);
    setColour (juce::TooltipWindow::backgroundColourId, pal.fg);
    setColour (juce::TooltipWindow::textColourId, pal.bg);
    setColour (juce::TooltipWindow::outlineColourId, juce::Colours::transparentBlack);
    setColour (juce::ListBox::backgroundColourId, juce::Colours::transparentBlack);
}

void MadCatLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced (0.5f);
    const bool round = b.getProperties()["round"];
    const bool filled = (bool) b.getProperties()["primary"] || b.getToggleState();
    const bool dashed = b.getProperties()["dashed"];
    const float radius = round ? juce::jmin (r.getWidth(), r.getHeight()) * 0.5f : r.getHeight() * 0.5f;

    if (b.getProperties()["solid"])
    {
        g.setColour (pal.bg);
        g.fillRoundedRectangle (r, radius);
    }

    if (filled)
    {
        g.setColour (pal.ac.withAlpha (b.isEnabled() ? 1.0f : 0.4f));
        g.fillRoundedRectangle (r, radius);
        if (over || down)
        {
            g.setColour (pal.acf.withAlpha (down ? 0.18f : 0.10f));
            g.fillRoundedRectangle (r, radius);
        }
        return;
    }

    if (over || down)
    {
        g.setColour (pal.gr.withMultipliedAlpha (down ? 2.0f : 1.0f));
        g.fillRoundedRectangle (r, radius);
    }

    g.setColour (pal.bd.withAlpha (b.isEnabled() ? 1.0f : 0.4f));
    if (dashed)
    {
        juce::Path p;
        p.addRoundedRectangle (r, radius);
        juce::Path d;
        const float dash[] = { 4.0f, 3.0f };
        juce::PathStrokeType (1.0f).createDashedStroke (d, p, dash, 2);
        g.fillPath (d);
    }
    else
        g.drawRoundedRectangle (r, radius, 1.0f);
}

juce::Font MadCatLookAndFeel::getTextButtonFont (juce::TextButton& b, int h)
{
    const bool bold = b.getProperties()["bold"];
    const float maxSize = b.getProperties().contains ("fontSize") ? (float) b.getProperties()["fontSize"] : 15.0f;   // abas no celular
    return uiFont (juce::jmin (maxSize, h * 0.48f), bold);
}

void MadCatLookAndFeel::drawButtonText (juce::Graphics& g, juce::TextButton& b, bool, bool)
{
    const bool filled = (bool) b.getProperties()["primary"] || b.getToggleState();
    auto c = filled ? pal.acf : pal.fg;
    if (! b.isEnabled()) c = c.withAlpha (0.45f);

    auto r = b.getLocalBounds().toFloat();
    const auto icon = b.getProperties()["icon"].toString();
    const auto text = b.getButtonText();

    if (icon.isNotEmpty() && text.isEmpty())
    {
        const float s = juce::jmin (r.getWidth(), r.getHeight()) * 0.55f;
        drawIcon (g, icon, r.withSizeKeepingCentre (s, s), c);
        return;
    }

    auto font = getTextButtonFont (b, b.getHeight());
    g.setFont (font);
    g.setColour (c);

    const juce::String just = b.getProperties()["align"].toString();
    auto tr = r.reduced (b.getProperties()["tight"] ? 4.0f : juce::jmin (14.0f, r.getHeight() * 0.4f), 0);

    tr.removeFromRight ((float) b.getProperties()["trimRight"]);   // espaço dos botões por cima (lápis e x)

    if (icon.isNotEmpty())
    {
        const float s = 16.0f;
        const float tw = juce::GlyphArrangement::getStringWidth (font, text);
        const float total = s + 8 + tw;
        float x = just == "left" ? tr.getX() : r.getCentreX() - total / 2;
        drawIcon (g, icon, { x, r.getCentreY() - s / 2, s, s }, c);
        g.drawText (text, juce::Rectangle<float> (x + s + 8, r.getY(), tw + 4, r.getHeight()), juce::Justification::centredLeft, false);
        return;
    }

    if (b.getProperties()["claw"])   // aba Presets do celular depois da pata (garras ao lado do nome, como no MadCatEQ)
    {
        const float ch = juce::jmin (16.0f, r.getHeight() * 0.5f), cw = ch * 30.0f / 26.0f, gap = 5.0f;
        const float tw = juce::jmin (juce::GlyphArrangement::getStringWidth (font, text), tr.getWidth() - cw - gap);
        const float x = r.getCentreX() - (tw + gap + cw) / 2;
        g.drawFittedText (text, juce::Rectangle<float> (x, r.getY(), tw + 1, r.getHeight()).toNearestInt(), juce::Justification::centredLeft, 1, 0.9f);
        auto p = paw::clawPath();
        p.applyTransform (juce::AffineTransform::scale (cw / 30.0f).translated (x + tw + gap, r.getCentreY() - ch / 2));
        g.fillPath (p);
        return;
    }

    g.drawFittedText (text, tr.toNearestInt(), just == "left" ? juce::Justification::centredLeft : juce::Justification::centred, 1, 0.9f);
}

void MadCatLookAndFeel::drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& cb)
{
    auto r = juce::Rectangle<float> (0, 0, (float) w, (float) h).reduced (0.5f);
    g.setColour (cb.isMouseOver (true) ? pal.gr : juce::Colours::transparentBlack);
    g.fillRoundedRectangle (r, 6.0f);
    g.setColour (pal.bd);
    g.drawRoundedRectangle (r, 6.0f, 1.0f);

    juce::Path arrow;
    const float ax = (float) w - 14.0f, ay = h * 0.5f;
    arrow.startNewSubPath (ax - 4, ay - 2);
    arrow.lineTo (ax, ay + 2);
    arrow.lineTo (ax + 4, ay - 2);
    g.setColour (pal.mut.withAlpha (cb.isEnabled() ? 1.0f : 0.4f));
    g.strokePath (arrow, juce::PathStrokeType (1.5f));
}

juce::Font MadCatLookAndFeel::getComboBoxFont (juce::ComboBox&) { return uiFont (14.0f); }
juce::Font MadCatLookAndFeel::getPopupMenuFont() { return uiFont (15.0f); }

void MadCatLookAndFeel::positionComboBoxText (juce::ComboBox& cb, juce::Label& l)
{
    l.setBounds (4, 1, cb.getWidth() - 24, cb.getHeight() - 2);
    l.setFont (getComboBoxFont (cb));
}

void MadCatLookAndFeel::fillTextEditorBackground (juce::Graphics& g, int w, int h, juce::TextEditor& te)
{
    if (te.getProperties()["flat"]) return;
    g.setColour (te.findColour (juce::TextEditor::backgroundColourId));
    g.fillRoundedRectangle (juce::Rectangle<float> (0, 0, (float) w, (float) h), 6.0f);
}

void MadCatLookAndFeel::drawTextEditorOutline (juce::Graphics& g, int w, int h, juce::TextEditor& te)
{
    if (te.getProperties()["flat"]) return;
    const bool focus = te.hasKeyboardFocus (true) && ! te.isReadOnly();
    g.setColour ((focus ? pal.ac : pal.bd).withAlpha (te.isEnabled() ? 1.0f : 0.4f));
    g.drawRoundedRectangle (juce::Rectangle<float> (0, 0, (float) w, (float) h).reduced (0.5f), 6.0f, focus ? 1.5f : 1.0f);
}

void MadCatLookAndFeel::drawLinearSlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float, float,
                                          juce::Slider::SliderStyle style, juce::Slider& s)
{
    const bool vertical = style == juce::Slider::LinearVertical;
    const float alpha = s.isEnabled() ? 1.0f : 0.4f;
    auto r = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h);

    if (vertical)
    {
        const float cx = r.getCentreX();
        g.setColour (pal.bd.withAlpha (alpha));
        g.fillRoundedRectangle (cx - 2, r.getY(), 4, r.getHeight(), 2);
        const float zeroY = (float) s.getPositionOfValue (juce::jlimit (s.getMinimum(), s.getMaximum(), 0.0));
        g.setColour (pal.ac.withAlpha (alpha));
        g.fillRoundedRectangle (cx - 2, juce::jmin (zeroY, pos), 4, std::abs (zeroY - pos), 2);
        g.fillEllipse (cx - 8, pos - 8, 16, 16);
        g.setColour (pal.bg);
        g.fillEllipse (cx - 3, pos - 3, 6, 6);
    }
    else
    {
        const float cy = r.getCentreY();
        g.setColour (pal.bd.withAlpha (alpha));
        g.fillRoundedRectangle (r.getX(), cy - 2, r.getWidth(), 4, 2);
        g.setColour (pal.ac.withAlpha (alpha));
        g.fillRoundedRectangle (r.getX(), cy - 2, pos - r.getX(), 4, 2);
        g.fillEllipse (pos - 8, cy - 8, 16, 16);
    }
}

void MadCatLookAndFeel::drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool over, bool down)
{
    // só o interruptor, centrado no botão
    auto r = b.getLocalBounds().toFloat();
    drawTickBox (g, b, r.getX(), r.getY(), r.getWidth(), r.getHeight(), b.getToggleState(), b.isEnabled(), over, down);
}

void MadCatLookAndFeel::drawTickBox (juce::Graphics& g, juce::Component& c, float x, float y, float w, float h,
                                     bool ticked, bool enabled, bool, bool)
{
    // interruptor no estilo do MadCatEQ (.sw)
    juce::ignoreUnused (c);
    auto r = juce::Rectangle<float> (x, y, w, h).withSizeKeepingCentre (34, 18);
    const float a = enabled ? 1.0f : 0.4f;
    if (ticked)
    {
        g.setColour (pal.ac.withAlpha (a));
        g.fillRoundedRectangle (r, 9);
        g.setColour (pal.acf.withAlpha (a));
        g.fillEllipse (r.getRight() - 15, r.getY() + 3, 12, 12);
    }
    else
    {
        g.setColour (pal.bd.withAlpha (a));
        g.drawRoundedRectangle (r.reduced (0.5f), 9, 1);
        g.setColour (pal.mut.withAlpha (a));
        g.fillEllipse (r.getX() + 3, r.getY() + 3, 12, 12);
    }
}

void MadCatLookAndFeel::drawScrollbar (juce::Graphics& g, juce::ScrollBar&, int x, int y, int w, int h, bool vertical,
                                       int thumbStart, int thumbSize, bool over, bool down)
{
    auto t = vertical ? juce::Rectangle<int> (x, thumbStart, w, thumbSize) : juce::Rectangle<int> (thumbStart, y, thumbSize, h);
    g.setColour (pal.mut.withAlpha (over || down ? 0.6f : 0.35f));
    g.fillRoundedRectangle (t.toFloat().reduced (3), 3);
}

void MadCatLookAndFeel::drawIcon (juce::Graphics& g, const juce::String& name, juce::Rectangle<float> r, juce::Colour c)
{
    // ícones no estilo "feather" do MadCatEQ: traço 2 px numa grade de 24 x 24
    const float k = r.getWidth() / 24.0f;
    auto P = [&] (float px, float py) { return juce::Point<float> (r.getX() + px * k, r.getY() + py * k); };
    juce::Path p;
    auto line = [&] (float x1, float y1, float x2, float y2) { p.startNewSubPath (P (x1, y1)); p.lineTo (P (x2, y2)); };
    auto circle = [&] (float cx, float cy, float rad) { p.addEllipse (P (cx - rad, cy - rad).x, P (cx - rad, cy - rad).y, 2 * rad * k, 2 * rad * k); };

    if (name == "sun")
    {
        circle (12, 12, 4);
        for (int i = 0; i < 8; ++i)
        {
            const float a = i * juce::MathConstants<float>::pi / 4;
            line (12 + 7.5f * std::cos (a), 12 + 7.5f * std::sin (a), 12 + 10 * std::cos (a), 12 + 10 * std::sin (a));
        }
    }
    else if (name == "moon")
    {
        // feather "moon": M21 12.8A9 9 0 1 1 11.2 3a7 7 0 0 0 9.8 9.8z
        p = juce::Drawable::parseSVGPath ("M21 12.8A9 9 0 1 1 11.2 3a7 7 0 0 0 9.8 9.8z");
        p.applyTransform (juce::AffineTransform::scale (k).translated (r.getX(), r.getY()));
    }
    else if (name == "gear")
    {
        circle (12, 12, 3);
        circle (12, 12, 7.5f);
        for (int i = 0; i < 8; ++i)
        {
            const float a = i * juce::MathConstants<float>::pi / 4;
            line (12 + 7.5f * std::cos (a), 12 + 7.5f * std::sin (a), 12 + 10.5f * std::cos (a), 12 + 10.5f * std::sin (a));
        }
    }
    else if (name == "download")
    {
        line (12, 3, 12, 15); line (7, 10, 12, 15); line (12, 15, 17, 10); line (5, 21, 19, 21);
    }
    else if (name == "plus")   { line (12, 5, 12, 19); line (5, 12, 19, 12); }
    else if (name == "x")      { line (6, 6, 18, 18); line (18, 6, 6, 18); }
    else if (name == "pencil")
    {
        p.startNewSubPath (P (16.5f, 3.5f)); p.lineTo (P (20.5f, 7.5f)); p.lineTo (P (7, 21));
        p.lineTo (P (3, 21)); p.lineTo (P (3, 17)); p.closeSubPath();
    }
    else if (name == "power")
    {
        p.addCentredArc (P (12, 13).x, P (12, 13).y, 8 * k, 8 * k, 0, 0.7f, juce::MathConstants<float>::twoPi - 0.7f, true);
        line (12, 2, 12, 12);
    }
    else if (name == "headphones")
    {
        p.addCentredArc (P (12, 14).x, P (12, 14).y, 9 * k, 9 * k, 0, -juce::MathConstants<float>::halfPi, juce::MathConstants<float>::halfPi, true);
        p.addRoundedRectangle (P (2, 14).x, P (2, 14).y, 5 * k, 7 * k, 2 * k);
        p.addRoundedRectangle (P (17, 14).x, P (17, 14).y, 5 * k, 7 * k, 2 * k);
    }
    else if (name == "save")
    {
        p.startNewSubPath (P (5, 3)); p.lineTo (P (16, 3)); p.lineTo (P (21, 8)); p.lineTo (P (21, 21));
        p.lineTo (P (3, 21)); p.lineTo (P (3, 3)); p.closeSubPath();
        p.startNewSubPath (P (17, 21)); p.lineTo (P (17, 13)); p.lineTo (P (7, 13)); p.lineTo (P (7, 21));
        p.startNewSubPath (P (7, 3)); p.lineTo (P (7, 8)); p.lineTo (P (15, 8));
    }
    else if (name == "folder")
    {
        p.startNewSubPath (P (3, 6)); p.lineTo (P (9, 6)); p.lineTo (P (11, 8)); p.lineTo (P (21, 8));
        p.lineTo (P (21, 19)); p.lineTo (P (3, 19)); p.closeSubPath();
    }
    else if (name == "anchor")
    {
        circle (12, 5, 2.5f);
        line (12, 7.5f, 12, 21); line (8, 11, 16, 11);
        p.addCentredArc (P (12, 13).x, P (12, 13).y, 8 * k, 8 * k, 0, juce::MathConstants<float>::halfPi, juce::MathConstants<float>::pi * 1.5f, true);
    }
    else if (name == "lock" || name == "unlock")
    {
        p.addRoundedRectangle (P (4, 11).x, P (4, 11).y, 16 * k, 10 * k, 2 * k);
        const auto c0 = P (12, 8);
        p.addCentredArc (c0.x, c0.y, 4.5f * k, 4.5f * k, 0, -juce::MathConstants<float>::halfPi,
                         juce::MathConstants<float>::halfPi * (name == "lock" ? 1.0f : 0.5f), true);
        line (7.5f, 8, 7.5f, 11);
        if (name == "lock") line (16.5f, 8, 16.5f, 11);
    }
    else if (name == "autoeq")
    {
        p.startNewSubPath (P (2, 18)); p.cubicTo (P (6, 6), P (9, 8), P (12, 14)); p.quadraticTo (P (15, 19), P (18, 12));
        line (19, 2, 19, 8); line (16, 5, 22, 5);
    }
    else if (name == "wand")
    {
        line (3, 21, 12, 12); line (15, 4, 15, 2); line (15, 16, 15, 14); line (8, 9, 10, 9); line (20, 9, 22, 9);
        line (17.8f, 11.8f, 19, 13); line (17.8f, 6.2f, 19, 5); line (12.2f, 6.2f, 11, 5);
    }
    else if (name == "undo")
    {
        p.addCentredArc (P (13, 13).x, P (13, 13).y, 7 * k, 7 * k, 0, -2.2f, 2.4f, true);
        line (4, 6, 7.5f, 8.5f); line (4, 6, 4, 10.5f);
    }

    g.setColour (c);
    g.strokePath (p, juce::PathStrokeType (juce::jmax (1.2f, 2.0f * k), juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}
