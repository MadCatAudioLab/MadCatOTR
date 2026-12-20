#include "PawEgg.h"
#include "AndroidEq.h"
#include "I18n.h"
#include "Theme.h"

namespace paw
{

juce::Path pawPath()
{
    juce::Path p;
    auto toe = [&] (float cx, float cy, float rx, float ry, float deg)
    {
        juce::Path e;
        e.addEllipse (cx - rx, cy - ry, rx * 2, ry * 2);
        e.applyTransform (juce::AffineTransform::rotation (juce::degreesToRadians (deg), cx, cy));
        p.addPath (e);
    };
    toe (5.2f, 10.2f, 2.0f, 2.6f, -20.0f);
    toe (9.3f, 5.9f, 2.1f, 2.8f, -8.0f);
    toe (14.7f, 5.9f, 2.1f, 2.8f, 8.0f);
    toe (18.8f, 10.2f, 2.0f, 2.6f, 20.0f);
    p.addPath (juce::Drawable::parseSVGPath ("M12 11.2c-2.9 0-6.3 3.9-6.3 6.6 0 1.9 1.4 2.9 3.1 2.9 1.3 0 2.1-.6 3.2-.6s1.9.6 3.2.6c1.7 0 3.1-1 3.1-2.9 0-2.7-3.4-6.6-6.3-6.6z"));
    return p;
}

juce::Path clawPath()
{
    // CLAW do MadCatEQ (viewBox 0 0 30 26)
    return juce::Drawable::parseSVGPath (
        "M3 17L3.8 16.5L4.6 15.9L5.3 15.3L6.1 14.8L6.5 14L7.3 13.4L8.2 12.9L8.3 11.9L9 11.3L10.1 10.9L9.9 9.7L10.4 8.9L11.4 8.5L11.4 7.4L11.8 6.5L12.2 5.7L12.5 4.8L13 4L13 4L12.4 4.7L11.7 5.3L11 5.9L10.4 6.6L10.1 7.5L9.1 7.9L8.5 8.6L8.4 9.7L7.4 10.1L6.8 10.7L6.6 11.7L5.8 12.3L5.2 13L4.9 13.9L4.3 14.6L3.8 15.3L3.3 16.1L3 17Z"
        "M6 23L7.2 22.1L8.2 21.2L9.2 20.2L10.5 19.4L11.2 18.2L12.1 17.1L13.1 16.1L13.8 15L14.6 13.9L16 13.2L16.2 11.5L17 10.4L18.1 9.5L18.4 8L19.1 6.7L19.7 5.5L20.3 4.2L21 3L21 3L20.1 4.1L19.1 5L18.1 6L17.2 7.1L16.6 8.4L15.4 9.2L14.5 10.2L14.1 11.7L12.8 12.5L12 13.6L11.2 14.8L10.4 15.9L9.6 17L9 18.3L8 19.3L7.3 20.5L6.6 21.7L6 23Z"
        "M11 24L12.1 23.2L13 22.4L13.9 21.5L15.3 21L15.8 19.7L16.7 18.8L18.2 18.4L18.2 16.7L19.1 15.8L20.4 15.2L20.5 13.8L21.2 12.7L22.2 11.8L22.6 10.5L23.2 9.4L23.8 8.3L24.3 7.1L25 6L25 6L24.2 7L23.2 7.8L22.3 8.7L21.4 9.6L20.8 10.7L19.7 11.5L18.9 12.5L18.5 13.8L17.3 14.5L16.4 15.4L16.4 16.9L15.1 17.5L14.3 18.5L13.9 19.9L12.8 20.6L12.2 21.7L11.5 22.8L11 24Z"
        "M17 23L17.8 22.5L18.6 21.9L19.4 21.3L20.5 21L20.7 19.9L21.5 19.4L22.5 19L22.7 17.9L23.4 17.2L24.3 16.8L24.6 15.8L25.1 15L25.7 14.3L26.1 13.4L26.6 12.5L27 11.7L27.5 10.8L28 10L28 10L27.4 10.7L26.6 11.3L25.9 11.9L25.2 12.6L24.7 13.4L23.9 14L23.3 14.7L22.9 15.6L22 16.1L21.4 16.8L21.1 17.8L20.2 18.3L19.6 19L19.4 20.1L18.5 20.6L17.9 21.3L17.4 22.1L17 23Z");
}

// duração de cada gravação (XS do MadCatEQ)
static double durationOf (char k)
{
    switch (k)
    {
        case 'a': return 0.53; case 'b': return 0.74; case 'c': return 0.90; case 'd': return 1.08; case 'e': return 1.12;
        case 'f': return 2.20; case 'h': return 0.84; case 'x': return 2.30; case 'r': return 0.78; default: return 0.0;
    }
}

static const void* dataOf (char k, int& size)
{
    const juce::String name = juce::String ("paw_") + juce::String::charToString ((juce::juce_wchar) k) + "_mp3";
    return BinaryData::getNamedResource (name.toRawUTF8(), size);
}

#if JUCE_ANDROID
double play (char k)
{
    int size = 0;
    const void* d = dataOf (k, size);
    if (d == nullptr || size <= 0) return 0.0;
    // o MediaPlayer lê de um arquivo: cada gravação vai uma vez para a pasta temporária do app
    auto f = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile (juce::String ("paw_") + juce::String::charToString ((juce::juce_wchar) k) + ".mp3");
    if (f.getSize() != size && ! f.replaceWithData (d, (size_t) size)) return 0.0;
    return androideq::playSound (f.getFullPathName()).startsWith ("!") ? 0.0 : durationOf (k);
}
#else
// Toca pelo dispositivo de saída padrão, aberto só enquanto o som dura (como o AudioContext do MadCatEQ).
class Player : public juce::AudioIODeviceCallback, private juce::Timer
{
public:
    ~Player() override { closeNow(); }

    double play (char k)
    {
        int size = 0;
        const void* d = dataOf (k, size);
        if (d == nullptr || size <= 0) return 0.0;
        if (! open)
        {
            if (dm.initialiseWithDefaultDevices (0, 2).isNotEmpty() || dm.getCurrentAudioDevice() == nullptr) return 0.0;
            dm.addAudioCallback (this);
            open = true;
        }
        const double rate = dm.getCurrentAudioDevice()->getCurrentSampleRate();
        auto& b = cache[{ k, (int) rate }];
        if (b.getNumSamples() == 0) b = decode (d, size, rate);
        if (b.getNumSamples() == 0) return 0.0;
        {
            const juce::ScopedLock sl (lock);
            cur = b;   // o novo corta o anterior
            pos = 0;
        }
        const double t = durationOf (k);
        startTimer ((int) (t * 1000.0) + 1500);
        return t;
    }

    void audioDeviceIOCallbackWithContext (const float* const*, int, float* const* out, int numOut, int n,
                                           const juce::AudioIODeviceCallbackContext&) override
    {
        for (int c = 0; c < numOut; ++c) if (out[c] != nullptr) juce::FloatVectorOperations::clear (out[c], n);
        const juce::ScopedTryLock sl (lock);
        if (! sl.isLocked() || pos >= cur.getNumSamples()) return;
        const int m = juce::jmin (n, cur.getNumSamples() - pos);
        for (int c = 0; c < numOut; ++c)
            if (out[c] != nullptr) juce::FloatVectorOperations::copy (out[c], cur.getReadPointer (0, pos), m);
        pos += m;
    }
    void audioDeviceAboutToStart (juce::AudioIODevice*) override {}
    void audioDeviceStopped() override {}

private:
    static juce::AudioBuffer<float> decode (const void* d, int size, double rate)
    {
        juce::AudioFormatManager fm;
        fm.registerBasicFormats();
        std::unique_ptr<juce::AudioFormatReader> r (fm.createReaderFor (std::make_unique<juce::MemoryInputStream> (d, (size_t) size, false)));
        if (r == nullptr || r->lengthInSamples <= 0 || r->sampleRate <= 0) return {};
        juce::AudioBuffer<float> src (1, (int) r->lengthInSamples);
        r->read (&src, 0, src.getNumSamples(), 0, true, false);
        const double ratio = r->sampleRate / rate;
        juce::AudioBuffer<float> dst (1, juce::jmax (1, (int) (src.getNumSamples() / ratio)));
        juce::LagrangeInterpolator li;
        li.process (ratio, src.getReadPointer (0), dst.getWritePointer (0), dst.getNumSamples());
        return dst;
    }
    void timerCallback() override { closeNow(); }
    void closeNow()
    {
        stopTimer();
        if (! open) return;
        dm.removeAudioCallback (this);
        dm.closeAudioDevice();
        open = false;
    }

    juce::AudioDeviceManager dm;
    bool open = false;
    juce::CriticalSection lock;
    juce::AudioBuffer<float> cur;
    int pos = 0;
    std::map<std::pair<char, int>, juce::AudioBuffer<float>> cache;
};

double play (char k)
{
    static Player p;
    return p.play (k);
}
#endif

} // namespace paw

// ---------------------------------------------------------------------------------------------
// falas (XW do MadCatEQ): [frase, som]; as duas últimas são o fim ("Mad") e a desistência

namespace { struct Fala { const char* s; char k; }; }
static const std::vector<Fala>& lines()
{
    static const std::vector<Fala> pt {
        { "Ei! Isso é a minha pata. Restam 6 vidas.", 'a' }, { "De novo? Cinco. E eu estou contando.", 'b' },
        { "Você pisa assim em todo mundo? Quatro.", 'c' }, { "Três. Essa era a minha vida favorita.", 'd' },
        { "Duas. Já estou afiando as unhas.", 'f' }, { "Última vida. Quer mesmo me ver Mad?", 'h' },
        { "Agora eu fiquei Mad.", 0 }, { "Foi o que eu pensei.", 0 } };
    static const std::vector<Fala> en {
        { "Hey! That's my paw. 8 lives left.", 'a' }, { "Again? Seven. And yes, I'm counting.", 'b' },
        { "Six. Curiosity was supposed to kill me, not you.", 'c' }, { "Five. Do you step on everyone like this?", 'e' },
        { "Four. That one was my favorite.", 'd' }, { "Three. I know where you keep your IEMs.", 'e' },
        { "Two. Claws are out.", 'f' }, { "Last life. Do you really want me to go Mad?", 'h' },
        { "Now I'm Mad.", 0 }, { "That's what I thought.", 0 } };
    return i18n::english() ? en : pt;
}
static juce::String say (const Fala& l) { return juce::String::fromUTF8 (l.s); }

// 25%: -a, 75%: +a, linear (as @keyframes do MadCatEQ)
static float wave (double t)
{
    t -= std::floor (t);
    if (t < 0.25) return (float) (-t / 0.25);
    if (t < 0.75) return (float) (-1.0 + (t - 0.25) / 0.25);
    return (float) (1.0 - (t - 0.75) / 0.25);
}

static double nowSec() { return juce::Time::getMillisecondCounterHiRes() / 1000.0; }

// ---------------------------------------------------------------------------------------------

PawButton::PawButton()
{
    setMouseCursor (juce::MouseCursor::NormalCursor);
    setRepaintsOnMouseActivity (false);
}

void PawButton::paint (juce::Graphics& g)
{
    auto r = iconArea().toFloat();
    float a = 0;
    if (isTimerRunning())
    {
        const double t = (nowSec() - t0) / 0.12;
        if (t < 3.0) a = wave (t) * 14.0f;
    }
    auto p = paw::pawPath();
    p.applyTransform (juce::AffineTransform::scale (r.getWidth() / 24.0f).translated (r.getX(), r.getY())
                          .rotated (juce::degreesToRadians (a), r.getCentreX(), r.getCentreY()));
    g.setColour (colour);
    g.fillPath (p);
}

void PawButton::mouseUp (const juce::MouseEvent& e)
{
    if (e.mouseWasClicked() && onClick) onClick();
}

void PawButton::jig()
{
    t0 = nowSec();
    startTimerHz (60);
}

void PawButton::timerCallback()
{
    if (nowSec() - t0 > 0.36) stopTimer();
    repaint();
}

// ---------------------------------------------------------------------------------------------

PawBubble::PawBubble()
{
    setInterceptsMouseClicks (false, false);
    setAlwaysOnTop (true);
}

void PawBubble::say (const juce::String& s, juce::Rectangle<int> r)
{
    text = s;
    auto* parent = getParentComponent();
    if (parent == nullptr) return;
    const int cw = parent->getWidth();
    const int maxW = juce::jmin (270, cw - 24);
    juce::AttributedString as;
    as.append (text, MadCatLookAndFeel::uiFont (14.0f, true), fg);
    as.setLineSpacing (14.0f * 0.35f);
    layout.createLayout (as, (float) (maxW - 26));
    const int w = juce::jmin (maxW, (int) std::ceil (layout.getWidth()) + 26 + 2);
    const int h = (int) std::ceil (layout.getHeight()) + 18 + 2;
    const int x = juce::jmax (12, juce::jmin (r.getX() + r.getWidth() / 2 - 28, cw - w - 12));
    setBounds (x, r.getBottom() + 2, w, h);
    setVisible (true);
    toFront (false);
    repaint();
    startTimer (4000);
}

void PawBubble::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (bg);
    g.fillRoundedRectangle (r, 14.0f);
    g.setColour (border);
    g.drawRoundedRectangle (r, 14.0f, 1.0f);
    layout.draw (g, r.reduced (13.0f, 9.0f));
}

// ---------------------------------------------------------------------------------------------

PawOverlay::PawOverlay()
{
    setWantsKeyboardFocus (true);
    setAlwaysOnTop (true);
    big.onClick = [this] { if (onPaw) onPaw(); };
    big.setMouseCursor (juce::MouseCursor::PointingHandCursor);
    addAndMakeVisible (big);
}

void PawOverlay::open (const juce::String& s)
{
    text = s;
    going = false;
    big.colour = juce::Colours::white;
    big.scale = 1;
    t0 = nowSec();
    setVisible (true);
    toFront (true);
    resized();
    startTimerHz (60);
    grabKeyboardFocus();
}

void PawOverlay::go (const juce::String& s)
{
    text = s;
    going = true;
    tGo = nowSec();
    big.colour = juce::Colour (0xffe5484d);
    big.scale = 0.8f;
    resized();
    repaint();
}

void PawOverlay::close()
{
    stopTimer();
    going = false;
    setVisible (false);
}

bool PawOverlay::early() const { return going || nowSec() - t0 < 0.5; }

void PawOverlay::resized()
{
    const auto b = getLocalBounds().reduced (16);
    const int ps = juce::jmin (210, (int) (getWidth() * 0.52f));
    const float tw = (float) juce::jmin (440, b.getWidth());
    juce::AttributedString as;
    as.append (text, MadCatLookAndFeel::uiFont (22.0f, true), juce::Colours::white);
    as.setJustification (juce::Justification::centred);
    as.setLineSpacing (22.0f * 0.35f);
    juce::TextLayout tl;
    tl.createLayout (as, tw);
    const float th = tl.getHeight();
    const float total = th + 22.0f + (float) ps;
    const float y = (float) b.getCentreY() - total / 2;
    textArea = { (float) b.getCentreX() - tw / 2, y, tw, th };
    big.setBounds (b.getCentreX() - ps / 2, (int) (y + th + 22.0f), ps, ps);
}

void PawOverlay::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour (0xdd000000));
    juce::AttributedString as;
    as.append (text, MadCatLookAndFeel::uiFont (22.0f, true), juce::Colours::white);
    as.setJustification (juce::Justification::centred);
    as.setLineSpacing (22.0f * 0.35f);
    juce::TextLayout tl;
    tl.createLayout (as, textArea.getWidth());
    tl.draw (g, textArea);
}

void PawOverlay::mouseDown (const juce::MouseEvent& e)
{
    if (e.eventComponent == this && onQuit) onQuit();
}

bool PawOverlay::keyPressed (const juce::KeyPress& k)
{
    if (k == juce::KeyPress::escapeKey && onQuit) onQuit();
    return true;   // nada passa para a janela por baixo (nem o Tab)
}

void PawOverlay::timerCallback()
{
    const double now = nowSec();
    if (going)
    {
        const double t = (now - tGo) / 0.12;   // treme 8 vezes
        big.angle = t < 8.0 ? wave (t) * 14.0f : 0.0f;
        big.dx = big.dy = 0;
    }
    else
    {
        const float w = wave ((now - t0) / 0.22);   // tremor contínuo
        big.angle = w * 1.2f;
        big.dx = w * 1.5f;
        big.dy = -w * 1.0f;
    }
    big.repaint();
}

void PawOverlay::Big::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    const float s = r.getWidth() * scale;
    auto p = paw::pawPath();
    p.applyTransform (juce::AffineTransform::scale (s / 24.0f)
                          .translated (r.getCentreX() - s / 2 + dx, r.getCentreY() - s / 2 + dy)
                          .rotated (juce::degreesToRadians (angle), r.getCentreX(), r.getCentreY()));
    g.setColour (colour);
    g.fillPath (p);
}

// ---------------------------------------------------------------------------------------------

PawEgg::PawEgg()
{
    button.setTitle ("MadCat");
    button.onClick = [this] { click(); };
    overlay.onPaw = [this]
    {
        if (overlay.early()) return;
        ending = true;
        overlay.go (say (lines()[lines().size() - 2]));
        const double t = paw::play ('x');
        if (onUnlock) onUnlock();
        juce::Timer::callAfterDelay ((int) (juce::jmax (1.6, t) * 1000.0), [this, safe = juce::Component::SafePointer<PawOverlay> (&overlay)]
        {
            if (safe == nullptr) return;   // a janela foi refeita (troca de idioma) no meio
            overlay.close();
            ending = false;
            n = 0;
        });
    };
    overlay.onQuit = [this] { quit(); };
}

void PawEgg::attach (juce::Component& h)
{
    host = &h;
    h.addChildComponent (overlay);
    h.addChildComponent (bubble);
    layoutOverlay();
}

void PawEgg::layoutOverlay()
{
    if (host != nullptr) overlay.setBounds (host->getLocalBounds());
}

void PawEgg::setColours (juce::Colour fg, juce::Colour bg, juce::Colour border)
{
    button.colour = fg;
    bubble.fg = fg;
    bubble.bg = bg;
    bubble.border = border;
    button.repaint();
}

void PawEgg::click()
{
    if (host == nullptr || ending) return;
    if (isMad && isMad()) { button.jig(); paw::play ('r'); return; }
    const int lg = i18n::english() ? 1 : 0;
    if (lg != lang) { lang = lg; n = 0; }
    const auto& x = lines();
    const auto& l = x[(size_t) n++];
    paw::play (l.k);
    if (n < (int) x.size() - 2)
    {
        button.jig();
        bubble.say (say (l), host->getLocalArea (button.getParentComponent(), button.getBounds()));
        return;
    }
    bubble.hide();
    layoutOverlay();
    overlay.open (say (l));
}

void PawEgg::quit()
{
    if (overlay.early()) return;
    overlay.close();
    n = 0;
    bubble.say (say (lines().back()), host->getLocalArea (button.getParentComponent(), button.getBounds()));
    paw::play ('b');
}
