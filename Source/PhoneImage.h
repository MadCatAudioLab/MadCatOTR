// MadCatOTR - imagem do fone (como no MadCatEQ): acha o fone na foto, sugere um recorte quadrado,
// deixa ajustar (arrastar move, roda dá zoom) e guarda um JPEG de até 600 px.
#pragma once

#include <JuceHeader.h>
#include "I18n.h"

namespace phoneimg
{
    struct Analysis
    {
        juce::Image img;          // a foto (RGB, fundo branco onde era transparente)
        juce::Colour bg;          // cor mediana do fundo (completa o quadrado quando ele passa da foto)
        juce::Rectangle<float> autoSquare;   // sugestão: quadrado em pixels da foto (pode passar da borda)
    };

    Analysis analyze (const juce::Image& src);
    juce::Image render (const Analysis& a, juce::Rectangle<float> square);   // até 600 x 600
    juce::String toBase64Jpeg (const juce::Image& img);
    juce::Image fromBase64 (const juce::String& b64);
}

// Editor de enquadramento (modal). OK devolve o quadrado escolhido; Cancelar, nada.
class ImageCropDialog : public juce::Component
{
public:
    ImageCropDialog (phoneimg::Analysis a, juce::Rectangle<float> start,
                     std::function<void (std::optional<juce::Rectangle<float>>)> done);
    ~ImageCropDialog() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

    static void show (juce::Component* parent, phoneimg::Analysis a, juce::Rectangle<float> start,
                      std::function<void (std::optional<juce::Rectangle<float>>)> done);

private:
    void finish (bool ok);
    void clampSquare();
    juce::Rectangle<int> viewArea() const;

    phoneimg::Analysis an;
    juce::Rectangle<float> sq, dragStart;
    juce::Point<float> downPos;
    std::function<void (std::optional<juce::Rectangle<float>>)> onDone;
    juce::Slider zoom;
    juce::Label hint;
    juce::TextButton autoBtn { "Auto" }, cancel { u8 ("Cancelar") }, ok { "OK" };
    bool finished = false, settingZoom = false;
};
