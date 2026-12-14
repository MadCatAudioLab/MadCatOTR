// MadCatOTR - ponto de entrada.
#include <JuceHeader.h>
#include "MainComponent.h"
#include "ApoBridge.h"
#include "I18n.h"
#include "PresetStore.h"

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
        return c.contains ("--remove-apo-include") || c.contains ("--setup-apo");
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
