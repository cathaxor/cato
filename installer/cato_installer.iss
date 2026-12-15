; Cato Desktop Pet Companion - Inno Setup Script
; Developer: Abdur Rahaman Abdulla (CatHaxor)
; Website: https://cathaxor.com
; GitHub: https://github.com/cathaxor

#define MyAppName "Cato"
#define MyAppVersion "1.3.2"
#define MyAppPublisher "Abdur Rahaman Abdulla (CatHaxor)"
#define MyAppURL "https://cathaxor.com"
#define MyAppSupportURL "https://github.com/cathaxor"
#define MyAppExeName "Cato.exe"

[Setup]
AppId={{4A8D6F68-2DC1-4D10-834D-FEED6D0E765C}
AppName={#MyAppName}
AppVersion={#MyAppVersion}
AppVerName={#MyAppName} {#MyAppVersion}
AppPublisher={#MyAppPublisher}
AppPublisherURL={#MyAppURL}
AppSupportURL={#MyAppSupportURL}
AppUpdatesURL={#MyAppSupportURL}
DefaultDirName={localappdata}\Programs\Cato
DefaultGroupName={#MyAppName}
DisableProgramGroupPage=yes
PrivilegesRequired=lowest
OutputDir=..\release
OutputBaseFilename=Cato-v1.3.2-Setup-x64
SetupIconFile=..\resources\cato.ico
UninstallDisplayIcon={app}\Cato.exe
Compression=lzma2/ultra
SolidCompression=yes
WizardStyle=modern
CloseApplications=yes
CloseApplicationsFilter=Cato.exe

[Languages]
Name: "english"; MessagesFile: "compiler:Default.isl"

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; GroupDescription: "{cm:AdditionalIcons}"; Flags: unchecked

[Files]
Source: "..\build\bin\Cato.exe"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\resources\cato.ico"; DestDir: "{app}"; Flags: ignoreversion

[Icons]
Name: "{group}\{#MyAppName}"; Filename: "{app}\{#MyAppExeName}"; IconFilename: "{app}\cato.ico"
Name: "{group}\{cm:UninstallProgram,{#MyAppName}}"; Filename: "{uninstallexe}"
Name: "{autodesktop}\{#MyAppName}"; Filename: "{app}\{#MyAppExeName}"; IconFilename: "{app}\cato.ico"; Tasks: desktopicon

[Run]
Filename: "{app}\{#MyAppExeName}"; Description: "{cm:LaunchProgram,{#StringChange(MyAppName, '&', '&&')}}"; Flags: nowait postinstall skipifsilent

[UninstallRun]
Filename: "taskkill.exe"; Parameters: "/F /IM Cato.exe"; Flags: runhidden; RunOnceId: "KillCato"

[Code]
// Custom prompt to preserve user settings by default unless explicitly chosen
procedure CurUninstallStepChanged(CurUninstallStep: TUninstallStep);
var
  AppDataDir: string;
begin
  if CurUninstallStep = usPostUninstall then
  begin
    AppDataDir := ExpandConstant('{userappdata}\Cato');
    if (not UninstallSilent) and DirExists(AppDataDir) then
    begin
      if MsgBox('Do you also want to remove your Cato pet configuration and settings?' + #13#10 +
                '(' + AppDataDir + ')', mbConfirmation, MB_YESNO or MB_DEFBUTTON2) = IDYES then
      begin
        DelTree(AppDataDir, True, True, True);
      end;
    end;
    // Clean up startup registry entry
    RegDeleteValue(HKCU, 'Software\Microsoft\Windows\CurrentVersion\Run', 'Cato');
    RegDeleteValue(HKCU, 'Software\Microsoft\Windows\CurrentVersion\Run', 'CatoPet');
  end;
end;
