// MadCatOTR - janela principal (layout no modelo do MadCatEQ: presets à esquerda, editor à direita).
#pragma once

#include <JuceHeader.h>
#include "I18n.h"
#include "PhoneImage.h"
#include "ApoBridge.h"
#include "MicEngine.h"
#include "CableInstaller.h"
#include "AndroidEq.h"
#include "AutoEqService.h"
#include "BandList.h"
#include "EqGraph.h"
#include "FrCurve.h"
#include "Panels.h"
#include "PresetStore.h"
#include "Targets.h"
#include "Theme.h"

// Lista lateral: grupos por marca (como o MadCatEQ), com subgrupos e os presets do usuário.
// Imagem do fone ao lado do nome da FR (clique ou arraste uma imagem aqui).
class PhoneImageSlot : public juce::Component, public juce::FileDragAndDropTarget, public juce::SettableTooltipClient
{
public:
    void paint (juce::Graphics&) override;
    void mouseUp (const juce::MouseEvent&) override;
    bool isInterestedInFileDrag (const juce::StringArray&) override;
    void filesDropped (const juce::StringArray&, int, int) override;
    void fileDragEnter (const juce::StringArray&, int, int) override { hover = true; repaint(); }
    void fileDragExit (const juce::StringArray&) override { hover = false; repaint(); }

    juce::Image image;
    std::function<void()> onClick;
    std::function<void (const juce::File&)> onDrop;

private:
    bool hover = false;
};

class PresetList : public juce::Component
{
public:
    struct Entry
    {
        juce::String id, label;
        int level = 0;            // 0 = grupo, 1 = subgrupo/preset, 2 = preset em subgrupo
        bool header = false, open = false, enabled = true, user = false, selected = false, modified = false;
        juce::String count, tip;
    };

    PresetList();
    void setEntries (std::vector<Entry> e);
    void resized() override;

    std::function<void (const juce::String&)> onPick, onRename, onDelete, onToggleGroup;

    // Celular (como no MadCatEQ): a lista inteira na página, sem rolagem própria, e o + no grupo Custom.
    std::function<void()> onAddCustom;
    void setInPage (bool b) { inPage = b; view.setScrollBarsShown (! b, false); }
    int contentHeight() const { return content.getHeight(); }

private:
    bool inPage = false;
    std::unique_ptr<juce::TextButton> plus;
    juce::Label emptyNote;
    void layout();
    juce::Viewport view;
    juce::Component content;
    std::vector<Entry> entries;
    juce::OwnedArray<juce::TextButton> buttons;
    juce::OwnedArray<juce::Label> counts;
    std::unique_ptr<juce::TextButton> ren, del;
};

class MainComponent : public juce::Component,
                      private juce::Timer,
                      private juce::DarkModeSettingListener
{
public:
    // Chamado depois de trocar o idioma: a janela monta um MainComponent novo com os textos no outro idioma.
    std::function<void()> onLanguageChanged;

    MainComponent();
    ~MainComponent() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress&) override;

    void saveNow();

private:
    // estado
    void workChanged (bool structural);
    void selectPreset (const juce::String& id);
    std::optional<StoredPreset> findPreset (const juce::String& id) const;
    StoredPreset* findUser (const juce::String& id);
    bool isModified() const;
    void refreshPresetList();
    void refreshTitle();
    void refreshPreamp();
    void setTab (const juce::String& t);
    void refreshWaveletBar();

    // FR, targets e Auto EQ
    targets::Nv nvGraph() const;
    void refreshFrDisplay();
    void refreshTargetOverlay();
    void startPresetCalc (bool force);
    void onCalcProgress();
    void runManualAutoEq();
    // EasyEQ: o toque liga, troca ou desliga o estilo de uma região, sem mexer nas outras
    bool easyActive() const;
    void easyPick (int area, int option);
    void easyRequest (int area, int option);
    void easyCommit (int area, int option, const std::vector<eq::Band>& b);
    void easyClear (int area);
    void easyReapply();
    void easyCancel();
    void easySetAdd (bool on);
    void easyFinish();
    void startEasyCalc();
    void onEasyProgress();
    void loadTargetFile();
    void refreshAutoEqStatus();
    void refreshEasy();

    // Equalizer APO
    void applyToApo();
    void refreshApoUi();
    void onApoButton();
    void onOthersButton();

    // ações
    void savePreset (bool askName);
    void createCustom (const juce::String& name);
    juce::String suggestedName() const;
    void renamePreset (const juce::String& id);
    void deletePreset (const juce::String& id);
    void importFiles();
    void exportMenu();
    void exportPreset (bool wavelet);
    void exportCurveCsv();
    void exportFrCsv();
    void exportResultCsv();
    void pickPhoneImage();
    void setPhoneImage (const juce::File& f);
    void adjustPhoneImage();
    void phoneImageMenu();
    void refreshPhoneImage();
    void finishFr (const std::vector<squig::Curve>& curves, const juce::String& name, int nFiles);
    void loadFr();
    void setFrFromFiles (const juce::Array<juce::File>& files);
    void clearFr();
    void addIr();
    void showGearMenu();
    void showBandMenu (int band, juce::Point<int> screenPos);
    void addBand (double fc, double gain);
    void applyGenerated (const eq::Preset& p, const juce::String& message);

    // visual
    void applyTheme();
    void darkModeSettingChanged() override;
    void timerCallback() override;

    void askText (const juce::String& title, const juce::String& message, const juce::String& initial,
                  std::function<void (juce::String)> onOk);
    void confirm (const juce::String& title, const juce::String& message, const juce::String& okText,
                  std::function<void()> onOk);
    void toast (const juce::String& text, bool warn = false);
    void setBusy (const juce::String& text);

    MadCatLookAndFeel lnf;
    AppState state;
    ApoBridge apo;
    PresetCalculator calc;
    EasyCalculator easyCalc;
    // O que estava na tela antes do EasyEQ: volta ao desligar a última região (com Somar) ou ao ligar o Somar.
    struct EasyBase { eq::Preset work; juce::String selectedId, genName, name; };
    std::optional<EasyBase> ezBase;
    std::array<int, easyfit::numAreas> ezWant { -1, -1, -1, -1 };   // estilo tocado que ainda está sendo calculado
    std::array<int, easyfit::numAreas> ezToken { 0, 0, 0, 0 };
    eq::FrCurve frDisp, tgDisp;
    juce::Image catMask, catCache;
    juce::Colour catCacheColour;
    std::unique_ptr<juce::FileChooser> chooser;
    juce::TooltipWindow tooltips { this, 700 };

    // cabeçalho
    juce::TextButton themeLight, themeDark, gear;
    // linha de estado
    juce::TextButton apoBtn, eqOnBtn, othersBtn;
    juce::ComboBox rateBox;
    // lateral
    juce::TextButton frBtn, frClear;
    PhoneImageSlot imgSlot;
    PresetList presets;
    // Celular: uma página só que rola, na ordem do MadCatEQ (FR, gráfico, preamp, salvar, presets, Auto EQ, EasyEQ).
    struct Page : public juce::Component
    {
        std::function<void (juce::Graphics&)> onPaint;
        void paint (juce::Graphics& g) override { if (onPaint) onPaint (g); }
    };
    Page page;
    juce::Viewport pageView;
    juce::TextButton lockBtn, tabPresets { u8 ("Presets") };
    juce::Label calcLbl;
    bool editing = false;   // cadeado aberto: pontos do gráfico e tabela de bandas
    void setupPage();
    void refreshPage();
    void layoutPage();
    void paintHeader (juce::Graphics&);
    bool isOpen (const char* id) const { return state.openGroups.contains (id); }
    void toggleOpen (const char* id);
    void tunePresets();
    void followKeyboard();
    int keyboardShift = 0;
    // editor
    EqGraph graph;
    juce::TextButton csvBtn, anchorBtn, resetBtn, diskBtn;
    void quickSave();   // disquete: salva o gráfico em Custom, sem perguntar o nome
    void saveAsNew();   // Salvar no celular: sempre um Custom novo
    // Âncora como A/B: ligada = preset original na tela; desligar volta à última edição (anchorEdit).
    bool anchorOn = false, anchorApplying = false;
    eq::Preset anchorEdit;
    double anchorMatchDb() const;   // ganho para o original soar no volume da edição
    void toggleAnchor();
    juce::Slider preSlider;
    NumberField preNum;
    juce::TextButton preAuto { "Auto" };
    androideq::Status droidStatus;
    void refreshAndroidUi();
    juce::TextButton tabBands { u8 ("Bandas") }, tabAuto { "Auto EQ" }, tabEasy { "EasyEQ" }, tabIr { "IR" }, tabRoom { u8 ("Sala") }, tabMic { u8 ("Microfone") };
    BandList bands;
    juce::Label waveletLbl;
    juce::TextButton waveletDel { u8 ("Remover Wavelet") };
    AutoEqPanel autoPanel;
    EasyEqPanel easyPanel;
    IrPanel irPanel;
    RoomPanel roomPanel;
    MicPanel micPanel;
    MicEngine micEngine;
    MicSettings micApplied;
    bool micAppliedValid = false;
    void refreshMicDevices();
    void installCable();
    void watchCableAfterInstall();
    CableInstaller cableInstaller;
    bool cableBusy = false;
    int cableWatchLeft = 0;      // varreduras que ainda faltam depois de instalar (uma a cada ~2 s)
    bool cableMissing = false;
    void refreshMicStatus();
    void refreshRoomInfo (double headroomDb, const juce::String& err);
    // engrenagem: fone completo, atualização e reset (paridade com o MadCatEQ)
    void exportPhone();
    void importPhone();
    void resetAll();
    void checkUpdate (bool manual);
    void replaceState (AppState s);
    bool updBusy = false;
    juce::TextButton saveBtn { u8 ("Salvar") }, saveAsBtn { u8 ("Salvar como\xe2\x80\xa6") },
                     importBtn { u8 ("Importar") }, exportBtn { u8 ("Exportar") };
    juce::Label clipLbl, toastLbl, busyLbl;

    juce::String apoError, genName;
    juce::String wantPreset;   // preset de target tocado antes de ficar pronto
    bool applyPending = false, savePending = false;
    juce::uint32 lastChangeMs = 0, lastApplyMs = 0, toastUntil = 0;
    int ticks = 0;
    juce::Rectangle<int> headerArea, preLblArea;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MainComponent)
};
