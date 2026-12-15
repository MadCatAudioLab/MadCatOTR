// MadCatOTR - ponto de entrada.
#include <JuceHeader.h>
#include "MainComponent.h"
#include "ApoBridge.h"
#include "I18n.h"
#include "PresetStore.h"
#include "RoomEngine.h"

#ifndef MADCAT_PREVIEW_MOBILE
 #define MADCAT_PREVIEW_MOBILE 0
#endif

class MadCatOTRApplication : public juce::JUCEApplication
{
public:
    const juce::String getApplicationName() override { return JUCE_APPLICATION_NAME_STRING; }
    const juce::String getApplicationVersion() override { return JUCE_APPLICATION_VERSION_STRING; }
    bool moreThanOneInstanceAllowed() override
    {
        const auto c = getCommandLineParameters();
        return c.contains ("--remove-apo-include") || c.contains ("--setup-apo") || c.contains ("--device-selector");
    }

    void initialise (const juce::String& commandLine) override
    {
        // Usado pelo desinstalador: desfaz as mudanças no Equalizer APO e sai, sem abrir janela.
        // Usado pelo instalador logo depois de instalar o Equalizer APO do zero: liga o MadCatOTR
        // e desativa o exemplo que vem no config.txt do APO (com backup), sem abrir janela.
        if (commandLine.contains ("--setup-apo"))
        {
            ApoBridge apo;
            juce::String err;
            const bool ok = apo.ensureInclude (err) && apo.disableOthers (err);
            setApplicationReturnValue (ok ? 0 : 1);
            quit();
            return;
        }
        // Aberto pelo próprio app, como administrador: só abre o Device Selector do APO e sai.
        if (commandLine.contains ("--device-selector"))
        {
            ApoBridge apo;
            setApplicationReturnValue (apo.launchDeviceSelectorNow() ? 0 : 1);
            quit();
            return;
        }
        if (commandLine.contains ("--room-selftest"))
        {
            // Teste do motor do Android no PC: ruído rosa-ish em A e em B, nível de saída por canal.
            auto run = [] (bool roomOn)
            {
                RoomEngine::Settings s;
                s.preset.bands = { { eq::Type::PK, 1000.0, 6.0, 1.0, true } };
                s.preset.preamp = -6.0;
                s.roomId = "B";
                s.amount = 1.0;
                s.roomOn = roomOn;
                juce::String err;
                const double h = RoomEngine::get().configure (s, err);
                juce::Thread::sleep (800);   // a convolução carrega numa thread própria
                juce::Random rnd (1);
                std::vector<float> buf (2 * 48000);
                double sum[2] {}, peak = 0;
                for (int pass = 0; pass < 3; ++pass)
                {
                    for (auto& v : buf) v = rnd.nextFloat() * 0.5f - 0.25f;
                    for (int off = 0; off < 48000; off += 960) RoomEngine::get().process (buf.data() + off * 2, 960);
                    if (pass == 2)
                        for (int i = 0; i < 48000; ++i)
                            for (int c = 0; c < 2; ++c) { sum[c] += buf[(size_t) (i * 2 + c)] * buf[(size_t) (i * 2 + c)]; peak = juce::jmax (peak, (double) std::abs (buf[(size_t) (i * 2 + c)])); }
                }
                std::printf ("room %s: headroom %.1f dB, rms L %.2f dB R %.2f dB, peak %.3f %s\n", roomOn ? "B" : "A", h,
                             10 * std::log10 (sum[0] / 48000), 10 * std::log10 (sum[1] / 48000), peak, err.toRawUTF8());
            };
            run (false);
            run (true);
            run (false);
            setApplicationReturnValue (0);
            quit();
            return;
        }
        if (commandLine.contains ("--remove-apo-include"))
        {
            ApoBridge apo;
            juce::String err;
            const bool ok = apo.removeEverything (err);
            setApplicationReturnValue (ok ? 0 : 1);
            quit();
            return;
        }
        mainWindow = std::make_unique<MainWindow> (getApplicationName());
    }

    void shutdown() override { mainWindow = nullptr; }
    void systemRequestedQuit() override { quit(); }

    void anotherInstanceStarted (const juce::String&) override
    {
        if (mainWindow != nullptr)
        {
            mainWindow->setMinimised (false);
            mainWindow->toFront (true);
        }
    }

    class MainWindow : public juce::DocumentWindow
    {
    public:
        explicit MainWindow (const juce::String& name)
            : DocumentWindow (name, juce::Colour (0xffececec), DocumentWindow::allButtons)
        {
            setUsingNativeTitleBar (true);
            store::applyLanguage (store::savedLanguage());
            setContentOwned (makeContent(), true);
            if (auto* mc = dynamic_cast<MainComponent*> (getContentComponent()))
                setBackgroundColour (mc->getLookAndFeel().findColour (juce::ResizableWindow::backgroundColourId));
           #if JUCE_ANDROID || JUCE_IOS
            setFullScreen (true);   // celular: a tela toda (o layout se adapta à largura)
           #else
            setResizable (true, true);
            setResizeLimits (MADCAT_PREVIEW_MOBILE ? 360 : 900, MADCAT_PREVIEW_MOBILE ? 600 : 700, 8000, 6000);
            centreWithSize (MADCAT_PREVIEW_MOBILE ? 400 : getWidth(), MADCAT_PREVIEW_MOBILE ? 840 : getHeight());
           #endif
            setVisible (true);
        }

        MainComponent* makeContent()
        {
            auto* mc = new MainComponent();
            mc->onLanguageChanged = [this]
            {
                // monta a janela de novo, já no outro idioma (fora do callback do menu)
                juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<MainWindow> (this)]
                {
                    if (safe == nullptr) return;
                    const auto bounds = safe->getBounds();
                    safe->clearContentComponent();
                    store::applyLanguage (store::savedLanguage());
                    safe->setContentOwned (safe->makeContent(), false);
                    safe->setBounds (bounds);
                });
            };
            return mc;
        }

        void closeButtonPressed() override
        {
            JUCEApplication::getInstance()->systemRequestedQuit();
        }

    private:
        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MainWindow)
    };

private:
    std::unique_ptr<MainWindow> mainWindow;
};

START_JUCE_APPLICATION (MadCatOTRApplication)
