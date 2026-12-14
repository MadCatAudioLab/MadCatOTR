// MadCatOTR - gráfico da resposta em frequência, com as bandas arrastáveis.
#pragma once

#include <JuceHeader.h>
#include "EqCore.h"
#include "FrCurve.h"
#include "Theme.h"

class EqGraph : public juce::Component, public juce::SettableTooltipClient
{
public:
    EqGraph();

    void setPreset (eq::Preset* p) { preset = p; repaint(); }
    void setSampleRate (double fs) { rate = fs; repaint(); }
    void setFr (const eq::FrCurve* c) { fr = c; repaint(); }
    void setTarget (const eq::FrCurve* c) { target = c; repaint(); }
    void setFrRange (double low, double high) { frLo = low; frHi = high; repaint(); }
    void setEqOn (bool on) { eqOn = on; repaint(); }
    void setTitle (const juce::String& t) { title = t; repaint(); }
    void setSelected (int i) { selected = i; repaint(); }
    int getSelected() const { return selected; }

    std::function<void (int)> onSelect;
    std::function<void (bool finalChange)> onEdit;            // banda alterada (final = soltou o mouse)
    std::function<void (double fc, double gain)> onAdd;        // duplo clique no vazio
    std::function<void (int band, juce::Point<int>)> onMenu;   // clique direito numa banda

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

    static constexpr double fMin = 20.0, fMax = 20000.0;

private:
    juce::Rectangle<float> plotArea() const;
    float xOf (double f) const;
    double fOf (float x) const;
    float yOf (double db) const;
    double dbOf (float y) const;
    void computeRange();
    double nodeDb (int i) const;
    int hit (juce::Point<float> p, float radius) const;
    const Palette& pal() const;

    eq::Preset* preset = nullptr;
    const eq::FrCurve* fr = nullptr;
    const eq::FrCurve* target = nullptr;
    double frLo = 40, frHi = 80;
    double rate = 48000.0;
    bool eqOn = true;
    juce::String title;
    int selected = 0;

    double lo = -15, hi = 15, step = 3, labelStep = 6;
    int dragging = -1;
    double dragGain0 = 0, dragDb0 = 0;
    bool moved = false;
};
