// MadCatOTR - ponto de entrada.
#include <JuceHeader.h>
#include "MainComponent.h"
#include "ApoBridge.h"

class MadCatOTRApplication : public juce::JUCEApplication
{
public:
    const juce::String getApplicationName() override { return JUCE_APPLICATION_NAME_STRING; }
    const juce::String getApplicationVersion() override { return JUCE_APPLICATION_VERSION_STRING; }
    bool moreThanOneInstanceAllowed() override
    {
        return getCommandLineParameters().contains ("--remove-apo-include");
    }

    void initialise (const juce::String& commandLine) override
    {
        // Usado pelo desinstalador: desfaz as mudanças no Equalizer APO e sai, sem abrir janela.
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
            setContentOwned (new MainComponent(), true);
            setResizable (true, true);
            setResizeLimits (900, 700, 8000, 6000);
            if (auto* mc = dynamic_cast<MainComponent*> (getContentComponent()))
                setBackgroundColour (mc->getLookAndFeel().findColour (juce::ResizableWindow::backgroundColourId));
            centreWithSize (getWidth(), getHeight());
            setVisible (true);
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
