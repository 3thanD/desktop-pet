; Inno Setup 6 script for the Desktop Pet Windows preview.
;
; Per-user install, no administrator rights:
;   program files  -> %LOCALAPPDATA%\Programs\DesktopPet
;   Start Menu     -> "Desktop Pet" shortcut (+ uninstall entry in Settings > Apps)
;   optional task  -> start with Windows (HKCU Run key), unchecked by default
; Uninstall removes the program files, shortcut and Run key, then asks whether to also
; delete the pet's save data (%USERPROFILE%\.config\desktop-pet and
; %USERPROFILE%\.local\state\desktop-pet). A silent uninstall always keeps the data.
;
; Built by .github/workflows/windows.yml:
;   ISCC /DSourceDir=<windeployqt output> /DAppVersion=0.1.0-preview+abc1234
;        /DAppVersionNumeric=0.1.0.0 /DOutputDir=dist /DOutputBaseName=... DesktopPet.iss
; SourceDir must contain DesktopPet.exe (and pet-helper.exe next to it).

#ifndef SourceDir
  #error Pass /DSourceDir=<folder with DesktopPet.exe and its Qt runtime>
#endif
#ifndef AppVersion
  #define AppVersion "0.0.0-dev"
#endif
#ifndef AppVersionNumeric
  #define AppVersionNumeric "0.0.0.0"
#endif
#ifndef OutputDir
  #define OutputDir "Output"
#endif
#ifndef OutputBaseName
  #define OutputBaseName "DesktopPet-setup"
#endif

#define AppName "Desktop Pet"
#define AppExe "DesktopPet.exe"
#define AppUrl "https://github.com/3thanD/desktop-pet"

[Setup]
; Fixed AppId so upgrades replace the previous install. Never change it.
AppId={{6F1C9E2A-4B7D-4E3A-9C55-2D8B0F4A7E61}
AppName={#AppName}
AppVersion={#AppVersion}
AppVerName={#AppName} {#AppVersion}
AppPublisher=3thanD
AppPublisherURL={#AppUrl}
AppSupportURL={#AppUrl}/issues
AppUpdatesURL={#AppUrl}/releases
VersionInfoVersion={#AppVersionNumeric}
VersionInfoDescription={#AppName} installer (unsigned preview)
; per-user, no UAC prompt
PrivilegesRequired=lowest
DefaultDirName={localappdata}\Programs\DesktopPet
DisableDirPage=yes
DefaultGroupName={#AppName}
DisableProgramGroupPage=yes
UsedUserAreasWarning=no
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0.17763
OutputDir={#OutputDir}
OutputBaseFilename={#OutputBaseName}
Compression=lzma2/max
SolidCompression=yes
WizardStyle=modern
UninstallDisplayIcon={app}\{#AppExe}
UninstallDisplayName={#AppName}
; close a running pet (Restart Manager) before replacing its files
CloseApplications=yes
RestartApplications=no
SetupLogging=yes

[Languages]
Name: "english"; MessagesFile: "compiler:Default.isl"

[Tasks]
Name: "startup"; Description: "Start Desktop Pet when I sign in to Windows"; GroupDescription: "Optional:"; Flags: unchecked

[Files]
Source: "{#SourceDir}\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs createallsubdirs

[Icons]
Name: "{userprograms}\{#AppName}"; Filename: "{app}\{#AppExe}"; WorkingDir: "{app}"; Comment: "A tiny pixel pet for your desktop"

[Registry]
Root: HKCU; Subkey: "Software\Microsoft\Windows\CurrentVersion\Run"; ValueType: string; ValueName: "DesktopPet"; ValueData: """{app}\{#AppExe}"""; Flags: uninsdeletevalue; Tasks: startup
; the tray's "Launch at login" writes the same value: always remove it on uninstall
Root: HKCU; Subkey: "Software\Microsoft\Windows\CurrentVersion\Run"; ValueName: "DesktopPet"; ValueType: none; Flags: uninsdeletevalue

[Run]
Filename: "{app}\{#AppExe}"; Description: "Start Desktop Pet now"; Flags: nowait postinstall skipifsilent

[UninstallRun]
; ask the pet to save and quit first, then make sure it and its helper are gone
Filename: "{app}\{#AppExe}"; Parameters: "quit"; Flags: runhidden waituntilterminated; RunOnceId: "QuitPet"
Filename: "{sys}\ping.exe"; Parameters: "-n 3 127.0.0.1"; Flags: runhidden; RunOnceId: "WaitPet"
Filename: "{sys}\taskkill.exe"; Parameters: "/F /T /IM {#AppExe}"; Flags: runhidden; RunOnceId: "StopPet"
Filename: "{sys}\taskkill.exe"; Parameters: "/F /IM pet-helper.exe"; Flags: runhidden; RunOnceId: "StopHelper"

[UninstallDelete]
; runtime files (IPC/locks) the app creates under %LOCALAPPDATA%\desktop-pet\run
Type: filesandordirs; Name: "{localappdata}\desktop-pet\run"
Type: dirifempty; Name: "{localappdata}\desktop-pet"

[Code]
function ConfigDir: String;
begin
  Result := ExpandConstant('{%USERPROFILE}\.config\desktop-pet');
end;

function StateDir: String;
begin
  Result := ExpandConstant('{%USERPROFILE}\.local\state\desktop-pet');
end;

procedure CurUninstallStepChanged(CurUninstallStep: TUninstallStep);
var
  HasData: Boolean;
begin
  if CurUninstallStep <> usPostUninstall then
    exit;
  HasData := DirExists(ConfigDir) or DirExists(StateDir);
  if not HasData then
    exit;
  { Silent uninstalls never delete user data. Default answer is "No" (keep). }
  if UninstallSilent then
    exit;
  if MsgBox('Also delete your pet and its settings?' + #13#10 + #13#10 +
            'Yes: remove the save data for good:' + #13#10 +
            '  ' + ConfigDir + #13#10 +
            '  ' + StateDir + #13#10 + #13#10 +
            'No: keep it, so a reinstall brings the same pet back.',
            mbConfirmation, MB_YESNO or MB_DEFBUTTON2) = IDYES then
  begin
    if DirExists(ConfigDir) and not DelTree(ConfigDir, True, True, True) then
      MsgBox('Could not delete ' + ConfigDir + '. You can remove it by hand.', mbError, MB_OK);
    if DirExists(StateDir) and not DelTree(StateDir, True, True, True) then
      MsgBox('Could not delete ' + StateDir + '. You can remove it by hand.', mbError, MB_OK);
    { tidy the parent folders only if nothing else lives there }
    RemoveDir(ExpandConstant('{%USERPROFILE}\.config'));
    RemoveDir(ExpandConstant('{%USERPROFILE}\.local\state'));
    RemoveDir(ExpandConstant('{%USERPROFILE}\.local'));
  end;
end;
