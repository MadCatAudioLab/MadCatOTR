#include "PhoneImage.h"
#include "Theme.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <optional>
#include <vector>

namespace phoneimg
{
using Rgb = std::array<float, 3>;

// Porte do imgAnalyze do MadCatEQ: estima o fundo pelas faixas logo para dentro das bordas (liso ou degradê),
// marca o que difere do fundo, corta linhas/colunas de ruído e devolve um quadrado com um respiro em volta.
Analysis analyze (const juce::Image& src)
{
    Analysis a;
    const int W = src.getWidth(), H = src.getHeight();
    a.img = juce::Image (juce::Image::RGB, W, H, true);
    {
        juce::Graphics g (a.img);
        g.fillAll (juce::Colours::white);
        g.drawImageAt (src, 0, 0);
    }
    a.autoSquare = { 0, 0, (float) std::max (W, H), (float) std::max (W, H) };
    a.bg = juce::Colours::white;
    if (W < 8 || H < 8) return a;

    const juce::Image::BitmapData bd (a.img, juce::Image::BitmapData::readOnly);
    auto px = [&] (int x, int y) -> Rgb { const auto c = bd.getPixelColour (x, y); return { (float) c.getRed(), (float) c.getGreen(), (float) c.getBlue() }; };

    const int I = (int) std::round (std::min (W, H) * 0.012), B = std::max (1, (int) std::round (std::min (W, H) * 0.006));
    auto band = [&] (int n, auto f)
    {
        std::vector<Rgb> o ((size_t) n);
        for (int i = 0; i < n; ++i)
        {
            Rgb s { 0, 0, 0 };
            for (int j = 0; j < B; ++j) { const auto q = f (i, I + j); for (int k = 0; k < 3; ++k) s[(size_t) k] += q[(size_t) k]; }
            for (auto& v : s) v /= (float) B;
            o[(size_t) i] = s;
        }
        return o;
    };
    const auto L = band (H, [&] (int y, int j) { return px (j, y); });
    const auto R = band (H, [&] (int y, int j) { return px (W - 1 - j, y); });
    const auto T = band (W, [&] (int x, int j) { return px (x, j); });
    const auto Bo = band (W, [&] (int x, int j) { return px (x, H - 1 - j); });

    auto bgAt = [&] (int x, int y) -> Rgb
    {
        const float u = (float) x / (float) std::max (1, W - 1), v = (float) y / (float) std::max (1, H - 1);
        Rgb r;
        for (size_t k = 0; k < 3; ++k)
            r[k] = 0.5f * ((L[(size_t) y][k] + (R[(size_t) y][k] - L[(size_t) y][k]) * u) + (T[(size_t) x][k] + (Bo[(size_t) x][k] - T[(size_t) x][k]) * v));
        return r;
    };
    auto dist = [&] (int x, int y) { const auto p = px (x, y), q = bgAt (x, y); return std::abs (p[0] - q[0]) + std::abs (p[1] - q[1]) + std::abs (p[2] - q[2]); };

    std::vector<float> bdv;
    for (int x = 0; x < W; x += 3) { bdv.push_back (dist (x, I)); bdv.push_back (dist (x, H - 1 - I)); }
    for (int y = 0; y < H; y += 3) { bdv.push_back (dist (I, y)); bdv.push_back (dist (W - 1 - I, y)); }
    std::sort (bdv.begin(), bdv.end());
    const float tol = std::max (48.0f, (bdv.empty() ? 0.0f : bdv[(size_t) std::floor (bdv.size() * 0.95)]) + 24.0f);

    const int st = std::max (1, (int) std::round (std::max (W, H) / 800.0));
    const int nx = (W + st - 1) / st, ny = (H + st - 1) / st;
    std::vector<int> rows ((size_t) ny, 0), cols ((size_t) nx, 0);
    for (int j = 0; j < ny; ++j)
        for (int i = 0; i < nx; ++i)
            if (dist (std::min (W - 1, i * st), std::min (H - 1, j * st)) > tol) { rows[(size_t) j]++; cols[(size_t) i]++; }

    auto lim = [] (const std::vector<int>& v, int n)
    {
        const int k = std::max (1, (int) std::round (v.size() * 0.05));
        std::vector<int> e (v.begin(), v.begin() + std::min ((int) v.size(), k));
        e.insert (e.end(), v.end() - std::min ((int) v.size(), k), v.end());
        std::sort (e.begin(), e.end());
        const int m = e[(size_t) std::floor (e.size() * 0.9)];
        return std::min (std::max ({ 2, (int) std::ceil (n * 0.006), (int) std::ceil (1.5 * m) + 2 }), std::max (2, (int) std::ceil (n * 0.03)));
    };
    const int minR = lim (rows, nx), minC = lim (cols, ny);
    auto isR = [&] (int j) { return rows[(size_t) j] >= minR && rows[(size_t) j] < nx * 0.97; };
    auto isC = [&] (int i) { return cols[(size_t) i] >= minC && cols[(size_t) i] < ny * 0.97; };
    int j0 = 0, j1 = ny - 1, i0 = 0, i1 = nx - 1;
    while (j0 < j1 && ! isR (j0)) j0++;
    while (j1 > j0 && ! isR (j1)) j1--;
    while (i0 < i1 && ! isC (i0)) i0++;
    while (i1 > i0 && ! isC (i1)) i1--;
    int y0 = std::max (0, (j0 - 1) * st), y1 = std::min (H - 1, (j1 + 1) * st);
    int x0 = std::max (0, (i0 - 1) * st), x1 = std::min (W - 1, (i1 + 1) * st);
    if (x1 - x0 < W * 0.02 || y1 - y0 < H * 0.02) { x0 = 0; y0 = 0; x1 = W - 1; y1 = H - 1; }
    const int m = (int) std::round (0.04 * std::max (x1 - x0, y1 - y0));
    const int cw = x1 - x0 + 1, ch = y1 - y0 + 1;
    const int side = std::max ({ cw, ch, std::min (std::max (cw, ch) + 2 * m, std::max (W, H)) });
    int sx = (int) std::round (x0 + cw / 2.0 - side / 2.0), sy = (int) std::round (y0 + ch / 2.0 - side / 2.0);
    if (side <= W) sx = juce::jlimit (0, W - side, sx);
    if (side <= H) sy = juce::jlimit (0, H - side, sy);
    a.autoSquare = { (float) sx, (float) sy, (float) side, (float) side };

    std::array<std::vector<float>, 3> ch3;
    for (const auto* v : { &L, &R, &T, &Bo })
        for (auto& c : *v) for (size_t k = 0; k < 3; ++k) ch3[k].push_back (c[k]);
    for (auto& v : ch3) std::sort (v.begin(), v.end());
    const auto mid = ch3[0].size() / 2;
    a.bg = juce::Colour ((juce::uint8) ch3[0][mid], (juce::uint8) ch3[1][mid], (juce::uint8) ch3[2][mid]);
    return a;
}

juce::Image render (const Analysis& a, juce::Rectangle<float> r)
{
    const int S = juce::jlimit (1, 600, (int) std::round (r.getWidth()));
    juce::Image out (juce::Image::RGB, S, S, true);
    juce::Graphics g (out);
    g.fillAll (a.bg);
    g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
    const float k = (float) S / r.getWidth();
    g.drawImageTransformed (a.img, juce::AffineTransform::translation (-r.getX(), -r.getY()).scaled (k));
    return out;
}

juce::String toBase64Jpeg (const juce::Image& img)
{
    if (! img.isValid()) return {};
    juce::MemoryOutputStream mo;
    juce::JPEGImageFormat jpg;
    jpg.setQuality (0.88f);
    jpg.writeImageToStream (img, mo);
    return juce::Base64::toBase64 (mo.getData(), mo.getDataSize());
}

juce::Image fromBase64 (const juce::String& b64)
{
    if (b64.isEmpty()) return {};
    juce::MemoryOutputStream mo;
    if (! juce::Base64::convertFromBase64 (mo, b64)) return {};
    return juce::ImageFileFormat::loadFrom (mo.getData(), mo.getDataSize());
}
} // namespace phoneimg

// ---------------------------------------------------------------------------------------------

namespace
{
    const Palette& palOf (const juce::Component& c) { return static_cast<MadCatLookAndFeel&> (c.getLookAndFeel()).palette(); }
}

ImageCropDialog::ImageCropDialog (phoneimg::Analysis a, juce::Rectangle<float> start,
                                  std::function<void (std::optional<juce::Rectangle<float>>)> done)
    : an (std::move (a)), sq (start), onDone (std::move (done))
{
    zoom.setSliderStyle (juce::Slider::LinearHorizontal);
    zoom.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    zoom.setRange (0.0, 1.0);
    zoom.onValueChange = [this]
    {
        if (settingZoom) return;
        const float big = (float) std::max (an.img.getWidth(), an.img.getHeight());
        const float sMin = std::max (16.0f, std::min (an.img.getWidth(), an.img.getHeight()) / 12.0f), sMax = big * 1.6f;
        const float side = sMax * std::pow (sMin / sMax, (float) zoom.getValue());
        const auto c = sq.getCentre();
        sq = juce::Rectangle<float> (side, side).withCentre (c);
        clampSquare();
        repaint();
    };
    addAndMakeVisible (zoom);
    hint.setText (u8 ("Arraste para mover; roda do mouse ou a barra para zoom."), juce::dontSendNotification);
    hint.setFont (MadCatLookAndFeel::uiFont (12.5f));
    addAndMakeVisible (hint);
    ok.getProperties().set ("primary", true);
    ok.getProperties().set ("bold", true);
    autoBtn.setTooltip (u8 ("Volta ao enquadramento automático."));
    autoBtn.onClick = [this] { sq = an.autoSquare; clampSquare(); repaint(); };
    cancel.onClick = [this] { finish (false); };
    ok.onClick = [this] { finish (true); };
    for (auto* b : { &autoBtn, &cancel, &ok }) addAndMakeVisible (b);
    clampSquare();
    setSize (520, 600);
}

ImageCropDialog::~ImageCropDialog()
{
    if (! finished && onDone)
    {
        auto cb = onDone;
        juce::MessageManager::callAsync ([cb] { cb (std::nullopt); });
    }
}

void ImageCropDialog::clampSquare()
{
    const float W = (float) an.img.getWidth(), H = (float) an.img.getHeight(), big = std::max (W, H);
    const float sMin = std::max (16.0f, std::min (W, H) / 12.0f), sMax = big * 1.6f;
    const float side = juce::jlimit (sMin, sMax, sq.getWidth());
    sq = juce::Rectangle<float> (side, side).withCentre (sq.getCentre());
    // o centro do quadrado fica dentro da foto
    const auto c = sq.getCentre();
    sq.setCentre (juce::jlimit (0.0f, W, c.x), juce::jlimit (0.0f, H, c.y));
    settingZoom = true;
    zoom.setValue (std::log (side / sMax) / std::log (sMin / sMax), juce::dontSendNotification);
    settingZoom = false;
}

juce::Rectangle<int> ImageCropDialog::viewArea() const
{
    auto a = getLocalBounds().reduced (16).withTrimmedBottom (100);
    const int s = std::min (a.getWidth(), a.getHeight());
    return a.withSizeKeepingCentre (s, s);
}

void ImageCropDialog::paint (juce::Graphics& g)
{
    g.fillAll (palOf (*this).bg);
    const auto v = viewArea().toFloat();
    g.saveState();
    g.reduceClipRegion (v.toNearestInt());
    g.setColour (an.bg);
    g.fillRect (v);
    const float k = v.getWidth() / sq.getWidth();
    g.drawImageTransformed (an.img, juce::AffineTransform::translation (-sq.getX(), -sq.getY()).scaled (k).translated (v.getX(), v.getY()));
    g.restoreState();
    g.setColour (palOf (*this).fg.withAlpha (0.6f));
    g.drawRect (v, 1.5f);
}

void ImageCropDialog::resized()
{
    auto a = getLocalBounds().reduced (16);
    auto btns = a.removeFromBottom (34);
    ok.setBounds (btns.removeFromRight (90)); btns.removeFromRight (8);
    cancel.setBounds (btns.removeFromRight (100));
    autoBtn.setBounds (btns.removeFromLeft (80));
    a.removeFromBottom (8);
    hint.setBounds (a.removeFromBottom (20));
    zoom.setBounds (a.removeFromBottom (28));
}

void ImageCropDialog::mouseDown (const juce::MouseEvent& e) { downPos = e.position; dragStart = sq; }

void ImageCropDialog::mouseDrag (const juce::MouseEvent& e)
{
    if (! viewArea().contains (e.getMouseDownPosition())) return;
    const float k = sq.getWidth() / (float) viewArea().getWidth();
    sq = dragStart.translated (-(e.position.x - downPos.x) * k, -(e.position.y - downPos.y) * k);
    clampSquare();
    repaint();
}

void ImageCropDialog::mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w)
{
    const float f = std::pow (0.9f, w.deltaY * 4.0f);
    sq = juce::Rectangle<float> (sq.getWidth() * f, sq.getHeight() * f).withCentre (sq.getCentre());
    clampSquare();
    repaint();
}

void ImageCropDialog::finish (bool accepted)
{
    if (finished) return;
    finished = true;
    auto cb = onDone;
    const auto r = sq;
    if (auto* dw = findParentComponentOfClass<juce::DialogWindow>()) dw->exitModalState (0);
    if (cb) cb (accepted ? std::optional<juce::Rectangle<float>> (r) : std::nullopt);
}

void ImageCropDialog::show (juce::Component* parent, phoneimg::Analysis a, juce::Rectangle<float> start,
                            std::function<void (std::optional<juce::Rectangle<float>>)> done)
{
    juce::DialogWindow::LaunchOptions o;
    o.content.setOwned (new ImageCropDialog (std::move (a), start, std::move (done)));
    o.dialogTitle = u8 ("Imagem do fone");
    o.componentToCentreAround = parent;
    o.dialogBackgroundColour = palOf (*parent).bg;
    o.escapeKeyTriggersCloseButton = true;
    o.useNativeTitleBar = true;
    o.resizable = false;
    if (auto* w = o.launchAsync()) w->setLookAndFeel (&parent->getLookAndFeel());
}
