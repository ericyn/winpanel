; Inno Setup script for WinPanel (https://jrsoftware.org/isinfo.php).
; Per-user install by default: no administrator rights needed, installs to %LOCALAPPDATA%\Programs.
; Setup also offers "Install for all users" (Program Files, needs administrator rights).
; Build with installer/build-installer.ps1. Both downloads share the same staged files.
#ifndef Payload
  #error Run installer/build-installer.ps1 to prepare the runtimes.
#endif
#define Root ".."

[Setup]
AppId={{9884985B-99DA-436B-A13C-C7B14B5D9581}
AppName=WinPanel
AppVersion={#AppVersion}
AppVerName=WinPanel {#AppVersion}
AppPublisher=WinPanel contributors
AppCopyright=Copyright (C) 2026 WinPanel contributors
VersionInfoVersion={#AppVersion}
VersionInfoDescription=WinPanel Setup
VersionInfoProductName=WinPanel
VersionInfoProductVersion={#AppVersion}
DefaultDirName={autopf}\WinPanel
DisableProgramGroupPage=yes
DisableDirPage=auto
PrivilegesRequired=lowest
PrivilegesRequiredOverridesAllowed=dialog
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0.22000
OutputDir={#Root}\dist
OutputBaseFilename=WinPanel-Setup-{#AppVersion}
SetupIconFile={#Root}\res\winpanel.ico
UninstallDisplayIcon={app}\WinPanel.exe
UninstallDisplayName=WinPanel
Compression=lzma2/max
SolidCompression=yes
WizardStyle=modern
CloseApplications=no
; Authenticode signing, only when build-installer.ps1 gets -SignCommand (it defines Sign and the "sign" tool).
#ifdef Sign
SignTool=sign
SignedUninstaller=yes
#endif

[Languages]
Name: "english"; MessagesFile: "compiler:Default.isl"
#if FileExists(AddBackslash(CompilerPath) + "Languages\ChineseSimplified.isl")
Name: "chinesesimp"; MessagesFile: "compiler:Languages\ChineseSimplified.isl"
#endif

[CustomMessages]
english.AutostartTask=Start WinPanel when I sign in to Windows
#if FileExists(AddBackslash(CompilerPath) + "Languages\ChineseSimplified.isl")
chinesesimp.AutostartTask=登录 Windows 时启动 WinPanel
#endif
[Tasks]
Name: "autostart"; Description: "{cm:AutostartTask}"

[Files]
Source: "{#Payload}\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs

[Icons]
Name: "{autoprograms}\WinPanel"; Filename: "{app}\WinPanel.exe"

[Run]
Filename: "{app}\WinPanel.exe"; Description: "Start WinPanel now"; Flags: nowait postinstall skipifsilent

[UninstallRun]
Filename: "{app}\WinPanel.exe"; Parameters: "--quit"; Flags: runhidden waituntilterminated; RunOnceId: "QuitApp"

[Code]
const
  RunKey = 'Software\Microsoft\Windows\CurrentVersion\Run';

function PrepareToInstall(var NeedsRestart: Boolean): String;
var
  Code: Integer;
  Exe: String;
begin
  Result := '';
  Exe := ExpandConstant('{app}\WinPanel.exe');
  if FileExists(Exe) then
    if not Exec(Exe, '--quit', '', SW_HIDE, ewWaitUntilTerminated, Code) or (Code <> 0) then
      Result := 'Close WinPanel from the taskbar and try again.';
end;

function InstalledRunValue(): String;
begin
  Result := '"' + ExpandConstant('{app}\WinPanel.exe') + '"';
end;

{ Leave other copies, user settings and battery history alone. }
procedure RemoveOwnAutostart(Name: String);
var
  Value: String;
begin
  if RegQueryStringValue(HKCU, RunKey, Name, Value) and
     (CompareText(Value, InstalledRunValue()) = 0) then
    RegDeleteValue(HKCU, RunKey, Name);
end;

procedure CurStepChanged(CurStep: TSetupStep);
begin
  if CurStep = ssPostInstall then
  begin
    if WizardIsTaskSelected('autostart') then
    begin
      if RegWriteStringValue(HKCU, RunKey, 'WinPanel', InstalledRunValue()) then
        RemoveOwnAutostart('WirelessBattery');
    end
    else
    begin
      RemoveOwnAutostart('WinPanel');
      RemoveOwnAutostart('WirelessBattery');
    end;
  end;
end;

procedure CurUninstallStepChanged(CurUninstallStep: TUninstallStep);
begin
  if CurUninstallStep = usPostUninstall then
    RemoveOwnAutostart('WinPanel');
end;
