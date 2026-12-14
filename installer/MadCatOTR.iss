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
AppVerName=MadCatOTR {#AppVersion} (versão de testes)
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

[Tasks]
Name: "desktopicon"; Description: "Criar atalho na área de trabalho"; GroupDescription: "Atalhos:"

[Files]
Source: "{#BuildDir}\MadCatOTR.exe"; DestDir: "{app}"; Flags: ignoreversion

[Icons]
Name: "{group}\MadCatOTR"; Filename: "{app}\MadCatOTR.exe"
Name: "{group}\Desinstalar MadCatOTR"; Filename: "{uninstallexe}"
Name: "{autodesktop}\MadCatOTR"; Filename: "{app}\MadCatOTR.exe"; Tasks: desktopicon

[Run]
; permissão de escrita (Modificar) para o grupo Usuários na pasta config do APO
Filename: "{sys}\icacls.exe"; Parameters: """{code:ApoConfigDir}"" /grant *S-1-5-32-545:(OI)(CI)M"; Flags: runhidden; Check: ApoInstalled; StatusMsg: "Liberando a pasta do Equalizer APO para o app..."
Filename: "{app}\MadCatOTR.exe"; Description: "Abrir o MadCatOTR"; Flags: nowait postinstall skipifsilent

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
    if MsgBox('O Equalizer APO não foi encontrado neste computador.' + #13#10 + #13#10 +
              'O MadCatOTR usa o Equalizer APO para processar o áudio. Instale-o primeiro ' +
              '(no Configurator dele, marque o seu fone/saída e reinicie o PC), depois rode este instalador de novo.' + #13#10 + #13#10 +
              'Abrir a página de download do Equalizer APO agora?', mbConfirmation, MB_YESNO) = IDYES then
      ShellExec('open', 'https://sourceforge.net/projects/equalizerapo/files/', '', '', SW_SHOWNORMAL, ewNoWait, Code);
    Result := MsgBox('Continuar a instalação do MadCatOTR mesmo assim?', mbConfirmation, MB_YESNO) = IDYES;
  end;
end;
