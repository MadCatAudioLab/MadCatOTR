// MadCatOTR - ponte com o Equalizer APO.
//
// O app não processa áudio: grava o EQ em <config do APO>\MadCatOTR.txt e garante que o
// config.txt tenha "Include: MadCatOTR.txt". O APO percebe a mudança do arquivo e recarrega
// sozinho, então cada edição soa em tempo real.
#pragma once

#include <JuceHeader.h>
#include "MicInfo.h"

struct MicSettings;

class ApoBridge
{
public:
    static constexpr const char* ourFileName = "MadCatOTR.txt";
    static constexpr const char* includeLine = "Include: MadCatOTR.txt";

    struct Status
    {
        bool installed = false;        // pasta de config com config.txt encontrada
        bool writable = false;         // dá para gravar na pasta sem ser administrador
        bool includePresent = false;   // config.txt já inclui o nosso arquivo
        juce::File configDir;
        int devices = -1;              // dispositivos marcados no Device Selector do APO (-1 = não sabe)
        juce::StringArray otherActiveLines;   // linhas ativas do config.txt que não são nossas
        juce::String error;
    };

    ApoBridge();

    // probe = cria um arquivo de teste para conferir a escrita. Na conferência periódica não: qualquer arquivo
    // criado ali faz o APO recarregar tudo (e reiniciar a supressão de ruído do microfone).
    Status refresh (bool probe = true);
    const Status& status() const { return st; }

    // Grava o EQ (texto do APO). Escrita atômica: o APO nunca lê um arquivo pela metade.
    bool writeEq (const juce::String& apoText, juce::String& error);

    // Acrescenta o Include no topo do config.txt (faz backup na primeira vez).
    bool ensureInclude (juce::String& error);

    // Comenta as outras linhas ativas do config.txt (com backup) para só o MadCatOTR atuar.
    bool disableOthers (juce::String& error);

    // Volta o config.txt do backup feito pelo app.
    bool restoreBackup (juce::String& error);
    bool hasBackup() const;

    // Desinstalação: tira o Include e o comentário do app, reativa as linhas que o app desativou
    // e apaga MadCatOTR.txt e a pasta MadCatOTR-IR. Não mexe em mais nada do config.txt.
    bool removeEverything (juce::String& error);

    // Windows: pede elevação (UAC) uma vez e dá permissão de escrita na pasta para os usuários.
    bool grantWriteAccess (juce::String& error);

    juce::File ourFile() const { return st.configDir.getChildFile (ourFileName); }
    juce::File configFile() const { return st.configDir.getChildFile ("config.txt"); }
    juce::File backupFile() const { return st.configDir.getChildFile ("config.txt.madcatotr-backup"); }

    static juce::File findConfigDir();

    // Plugin RNNoise (VST2 do werman, noise-suppression-for-voice) instalado junto com o app.
    static juce::File rnnoiseDll();

    // Monta o arquivo inteiro: o EQ só nas saídas ("Stage: post-mix") e o microfone só na captura
    // ("Stage: capture", o único estágio dos dispositivos de entrada). No fim volta ao estágio padrão,
    // para as linhas do config.txt que vêm depois do Include não mudarem de comportamento.
    static juce::String rnnoiseChunk (const MicSettings& mic);
    static juce::String composeText (const juce::String& eqText, const MicSettings& mic, const juce::File& dll);

    // Microfones do Windows (nome, taxa, se o APO está neles).
    static std::vector<MadcatMic> listMics();

    // Device Selector do APO (onde se marcam os dispositivos). Pede administrador ao abrir.
    juce::File deviceSelectorExe() const;
    // As outras linhas ativas são só o exemplo que o Equalizer APO instala (-6 dB, example.txt e um GraphicEQ plano)?
    bool onlyStockExample() const;
    bool openDeviceSelector();
    bool launchDeviceSelectorNow();   // já elevado (MadCatOTR.exe --device-selector)

private:
    bool makeBackupOnce (juce::String& error);
    static bool isOurInclude (const juce::String& trimmedLine);
    static bool writeAtomically (const juce::File& f, const juce::String& text, juce::String& error);

    Status st;
};
