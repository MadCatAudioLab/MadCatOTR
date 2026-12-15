; MadCatOTR - instalador (Inno Setup 6)
; O GitHub Actions compila com:  iscc /DAppVersion=0.1.0 /DBuildDir=<pasta do .exe> installer\MadCatOTR.iss
; O que ele faz além de copiar o app:
;   - se o Equalizer APO não estiver instalado, instala junto (instalador oficial 1.4.2 embutido, modo silencioso);
;     a única tela dele é o Device Selector, para marcar o fone/saída, e no fim pede para reiniciar o Windows;
;   - dá permissão de escrita na pasta config do APO para os usuários (assim o app nunca pede UAC);
;   - na desinstalação, roda "MadCatOTR.exe --remove-apo-include" para tirar o app do config.txt do APO.

#ifndef AppVersion
  #define AppVersion "0.5.3"
#endif
#ifndef ApoSetup
  #define ApoSetup "..\build\EqualizerAPO-x64-1.4.2.exe"
#endif
#ifndef RnnoiseDir
  #define RnnoiseDir "..\build\rnnoise"
#endif
#ifndef BuildDir
  #define BuildDir "..\build\MadCatOTR_artefacts\Release"
#endif

[Setup]
AppId={{6E3C2F7A-4B1D-4C8E-9A57-5D2B7C0E1F93}
AppName=MadCatOTR
AppVersion={#AppVersion}
AppVerName=MadCatOTR {#AppVersion} (test version)
AppPublisher=MadCat Audio Lab
AppPublisherURL=https://github.com/MadCatAudioLab/MadCatOTR
DefaultDirName={autopf}\MadCatOTR
DefaultGroupName=MadCatOTR
DisableProgramGroupPage=yes
OutputDir=..\dist
OutputBaseFilename=MadCatOTR-{#AppVersion}-setup
SetupIconFile=..\Resources\icon.ico
UninstallDisplayIcon={app}\MadCatOTR.exe
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
CloseApplications=yes

[Languages]
Name: "pt"; MessagesFile: "compiler:Languages\BrazilianPortuguese.isl"
Name: "en"; MessagesFile: "compiler:Default.isl"

[CustomMessages]
pt.DesktopIcon=Criar atalho na área de trabalho
en.DesktopIcon=Create a desktop shortcut
pt.Shortcuts=Atalhos:
en.Shortcuts=Shortcuts:
pt.Uninstall=Desinstalar MadCatOTR
en.Uninstall=Uninstall MadCatOTR
pt.Unlocking=Liberando a pasta do Equalizer APO para o app...
en.Unlocking=Unlocking the Equalizer APO folder for the app...
pt.OpenApp=Abrir o MadCatOTR
en.OpenApp=Open MadCatOTR
pt.InstallingApo=Instalando o Equalizer APO. Na janela dele, marque o seu fone ou saída de áudio e clique em OK.
en.InstallingApo=Installing Equalizer APO. In its window, tick your headphones or audio output and click OK.
pt.ApoInfo=O MadCatOTR usa o Equalizer APO para processar o áudio, e ele não está instalado neste computador. Ele será instalado junto agora.%n%nVai aparecer uma janela dele (Device Selector): marque o seu fone ou saída de áudio e clique em OK. No fim, reinicie o Windows.
en.ApoInfo=MadCatOTR uses Equalizer APO to process audio, and it is not installed on this computer. It will be installed now as well.%n%nA window from it (Device Selector) will appear: tick your headphones or audio output and click OK. At the end, restart Windows.

[Tasks]
Name: "desktopicon"; Description: "{cm:DesktopIcon}"; GroupDescription: "{cm:Shortcuts}"

[InstallDelete]
; até a 0.7.0 ia a versão mono, que só tratava um canal do microfone
Type: files; Name: "{app}\rnnoise_mono.dll"

[Files]
Source: "{#BuildDir}\MadCatOTR.exe"; DestDir: "{app}"; Flags: ignoreversion
; supressão de ruído do microfone: RNNoise suppression for voice (werman, GPL v3), carregado pelo Equalizer APO
; o APO (audiodg) mantém a DLL aberta enquanto o microfone está em uso: mesma versão = não copia; versão nova
; ocupada = troca no próximo reinício, sem travar a instalação
Source: "{#RnnoiseDir}\rnnoise_stereo.dll"; DestDir: "{app}"; Flags: restartreplace uninsrestartdelete
Source: "{#RnnoiseDir}\LICENSE-noise-suppression-for-voice.txt"; DestDir: "{app}\licenses"; Flags: ignoreversion
Source: "{#RnnoiseDir}\SOURCE.txt"; DestDir: "{app}\licenses"; DestName: "SOURCE-noise-suppression-for-voice.txt"; Flags: ignoreversion
Source: "third_party\EqualizerAPO-License.txt"; DestDir: "{app}\licenses"; Flags: ignoreversion
Source: "..\Resources\rooms\LICENSE-RealRoomBRIRs.txt"; DestDir: "{app}\licenses"; Flags: ignoreversion
; Equalizer APO (GPL v2, de Jonas Thedering; código-fonte em https://sourceforge.net/projects/equalizerapo/files/)
Source: "{#ApoSetup}"; DestDir: "{tmp}"; DestName: "EqualizerAPO-setup.exe"; Flags: deleteafterinstall; Check: not ApoInstalled

[Icons]
Name: "{group}\MadCatOTR"; Filename: "{app}\MadCatOTR.exe"
Name: "{group}\{cm:Uninstall}"; Filename: "{uninstallexe}"
Name: "{autodesktop}\MadCatOTR"; Filename: "{app}\MadCatOTR.exe"; Tasks: desktopicon

[Run]
; Equalizer APO, só se ainda não estiver instalado. Ele abre o Device Selector para marcar o fone/saída.
Filename: "{tmp}\EqualizerAPO-setup.exe"; Parameters: "/S"; StatusMsg: "{cm:InstallingApo}"; Flags: waituntilterminated; Check: InstallApoNow
; permissão de escrita (Modificar) para o grupo Usuários na pasta config do APO
Filename: "{sys}\icacls.exe"; Parameters: """{code:ApoConfigDir}"" /grant *S-1-5-32-545:(OI)(CI)M"; Flags: runhidden; Check: ApoInstalled; StatusMsg: "{cm:Unlocking}"
; APO recém-instalado: já liga o MadCatOTR e desativa o exemplo que vem no config.txt (com backup)
Filename: "{app}\MadCatOTR.exe"; Parameters: "--setup-apo"; Flags: runhidden waituntilterminated; Check: ApoWasMissingNow
Filename: "{app}\MadCatOTR.exe"; Description: "{cm:OpenApp}"; Flags: nowait postinstall skipifsilent

[UninstallRun]
Filename: "{app}\MadCatOTR.exe"; Parameters: "--remove-apo-include"; Flags: runhidden waituntilterminated; RunOnceId: "RemoveApoInclude"

[Code]
var
  ApoWasMissing: Boolean;

function ApoConfigDir(Param: String): String;
begin
  Result := '';
  if not RegQueryStringValue(HKLM64, 'SOFTWARE\EqualizerAPO', 'ConfigPath', Result) then
    Result := ExpandConstant('{commonpf64}\EqualizerAPO\config');
end;

function ApoInstalled: Boolean;
begin
  Result := FileExists(AddBackslash(ApoConfigDir('')) + 'config.txt');
end;

function InstallApoNow: Boolean;
begin
  Result := ApoWasMissing and not ApoInstalled;
end;

function ApoWasMissingNow: Boolean;
begin
  Result := ApoWasMissing and ApoInstalled;
end;

function InitializeSetup: Boolean;
begin
  Result := True;
  ApoWasMissing := not ApoInstalled;
  if ApoWasMissing and not WizardSilent then
    MsgBox(CustomMessage('ApoInfo'), mbInformation, MB_OK);
end;

// Depois de instalar o Equalizer APO o Windows precisa reiniciar para ele começar a processar o áudio.
function NeedRestart: Boolean;
begin
  Result := ApoWasMissing;
end;
