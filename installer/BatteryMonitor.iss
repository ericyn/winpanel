; Inno Setup script for Battery Monitor (https://jrsoftware.org/isinfo.php).
; Per-user install by default: no administrator rights needed, installs to %LOCALAPPDATA%\Programs.
; Setup also offers "Install for all users" (Program Files, needs administrator rights).
; Build with installer\build-installer.ps1 (or: ISCC /DAppVersion=1.2.3 installer\BatteryMonitor.iss).

#ifndef AppVersion
  #define AppVersion "1.0.0"
#endif
#define Root ".."

[Setup]
AppId={{9884985B-99DA-436B-A13C-C7B14B5D9581}
AppName=Battery Monitor
AppVersion={#AppVersion}
AppVerName=Battery Monitor {#AppVersion}
AppPublisher=Battery Monitor contributors
AppCopyright=Copyright (C) 2026 Battery Monitor contributors
VersionInfoVersion={#AppVersion}
VersionInfoDescription=Battery Monitor Setup
VersionInfoProductName=Battery Monitor
VersionInfoProductVersion={#AppVersion}
DefaultDirName={autopf}\Battery Monitor
DisableProgramGroupPage=yes
DisableDirPage=auto
PrivilegesRequired=lowest
PrivilegesRequiredOverridesAllowed=dialog
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0
OutputDir={#Root}\dist
OutputBaseFilename=BatteryMonitor-Setup-{#AppVersion}
SetupIconFile={#Root}\res\battery-monitor.ico
UninstallDisplayIcon={app}\BatteryMonitor.exe
UninstallDisplayName=Battery Monitor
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
english.AutostartTask=Start Battery Monitor when I sign in to Windows
#if FileExists(AddBackslash(CompilerPath) + "Languages\ChineseSimplified.isl")
chinesesimp.AutostartTask=登录 Windows 时启动 Battery Monitor
#endif
[Tasks]
Name: "autostart"; Description: "{cm:AutostartTask}"

[Files]
Source: "{#Root}\BatteryMonitor.exe"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#Root}\History\*"; DestDir: "{app}\History"; Excludes: "*.pdb"; Flags: ignoreversion recursesubdirs
Source: "{#Root}\LICENSE"; DestDir: "{app}"; DestName: "LICENSE.txt"; Flags: ignoreversion
Source: "{#Root}\installer\THIRD_PARTY_NOTICES.txt"; DestDir: "{app}"; Flags: ignoreversion

[Icons]
Name: "{autoprograms}\Battery Monitor"; Filename: "{app}\BatteryMonitor.exe"

[Run]
Filename: "{app}\BatteryMonitor.exe"; Description: "Start Battery Monitor now"; Flags: nowait postinstall skipifsilent

[UninstallRun]
Filename: "{app}\BatteryMonitor.exe"; Parameters: "--quit"; Flags: runhidden waituntilterminated; RunOnceId: "QuitApp"

[Code]
const
  RunKey = 'Software\Microsoft\Windows\CurrentVersion\Run';

function PrepareToInstall(var NeedsRestart: Boolean): String;
var
  Code: Integer;
  Exe: String;
begin
  Result := '';
  Exe := ExpandConstant('{app}\BatteryMonitor.exe');
  if FileExists(Exe) then
    if not Exec(Exe, '--quit', '', SW_HIDE, ewWaitUntilTerminated, Code) or (Code <> 0) then
      Result := 'Close Battery Monitor from the taskbar and try again.';
end;

function InstalledRunValue(): String;
begin
  Result := '"' + ExpandConstant('{app}\BatteryMonitor.exe') + '"';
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
      if RegWriteStringValue(HKCU, RunKey, 'Battery Monitor', InstalledRunValue()) then
        RemoveOwnAutostart('WirelessBattery');
    end
    else
    begin
      RemoveOwnAutostart('Battery Monitor');
      RemoveOwnAutostart('WirelessBattery');
    end;
  end;
end;

procedure CurUninstallStepChanged(CurUninstallStep: TUninstallStep);
begin
  if CurUninstallStep = usPostUninstall then
    RemoveOwnAutostart('Battery Monitor');
end;
