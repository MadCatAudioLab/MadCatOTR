; MadCatOTR - instalador (Inno Setup 6)
; O GitHub Actions compila com:  iscc /DAppVersion=0.1.0 /DBuildDir=<pasta do .exe> installer\MadCatOTR.iss
; O que ele faz além de copiar o app:
;   - avisa se o Equalizer APO não estiver instalado e oferece abrir a página de download;
;   - dá permissão de escrita na pasta config do APO para os usuários (assim o app nunca pede UAC);
;   - na desinstalação, roda "MadCatOTR.exe --remove-apo-include" para tirar o app do config.txt do APO.

#ifndef AppVersion
  #define AppVersion "0.1.0"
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
pt.ApoMissing=O Equalizer APO não foi encontrado neste computador.%n%nO MadCatOTR usa o Equalizer APO para processar o áudio. Instale-o primeiro (no Configurator dele, marque o seu fone/saída e reinicie o PC), depois rode este instalador de novo.%n%nAbrir a página de download do Equalizer APO agora?
en.ApoMissing=Equalizer APO was not found on this computer.%n%nMadCatOTR uses Equalizer APO to process audio. Install it first (in its Configurator, tick your headphones/output and restart the PC), then run this installer again.%n%nOpen the Equalizer APO download page now?
pt.ContinueAnyway=Continuar a instalação do MadCatOTR mesmo assim?
en.ContinueAnyway=Continue installing MadCatOTR anyway?

[Tasks]
Name: "desktopicon"; Description: "{cm:DesktopIcon}"; GroupDescription: "{cm:Shortcuts}"

[Files]
Source: "{#BuildDir}\MadCatOTR.exe"; DestDir: "{app}"; Flags: ignoreversion

[Icons]
Name: "{group}\MadCatOTR"; Filename: "{app}\MadCatOTR.exe"
Name: "{group}\{cm:Uninstall}"; Filename: "{uninstallexe}"
Name: "{autodesktop}\MadCatOTR"; Filename: "{app}\MadCatOTR.exe"; Tasks: desktopicon

[Run]
; permissão de escrita (Modificar) para o grupo Usuários na pasta config do APO
Filename: "{sys}\icacls.exe"; Parameters: """{code:ApoConfigDir}"" /grant *S-1-5-32-545:(OI)(CI)M"; Flags: runhidden; Check: ApoInstalled; StatusMsg: "{cm:Unlocking}"
Filename: "{app}\MadCatOTR.exe"; Description: "{cm:OpenApp}"; Flags: nowait postinstall skipifsilent

[UninstallRun]
Filename: "{app}\MadCatOTR.exe"; Parameters: "--remove-apo-include"; Flags: runhidden waituntilterminated; RunOnceId: "RemoveApoInclude"

[Code]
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

function InitializeSetup: Boolean;
var
  Code: Integer;
begin
  Result := True;
  if not ApoInstalled then
  begin
    if MsgBox(CustomMessage('ApoMissing'), mbConfirmation, MB_YESNO) = IDYES then
      ShellExec('open', 'https://sourceforge.net/projects/equalizerapo/files/', '', '', SW_SHOWNORMAL, ewNoWait, Code);
    Result := MsgBox(CustomMessage('ContinueAnyway'), mbConfirmation, MB_YESNO) = IDYES;
  end;
end;
