[Setup]
AppId=Murchiz.AutoClicker
AppName=AutoClicker
AppVersion={#AppVersion}
VersionInfoVersion={#AppVersion}.0
AppPublisher=Murchiz
DefaultDirName={localappdata}\Programs\AutoClicker
PrivilegesRequired=lowest
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0.17763
DisableProgramGroupPage=yes
UninstallDisplayIcon={app}\bin\autoclicker.exe
Compression=lzma2/max
SolidCompression=yes
OutputBaseFilename=AutoClicker-v{#AppVersion}-Setup
CloseApplications=no
RestartApplications=no
SetupMutex=Murchiz.AutoClicker.Setup

[Files]
Source: "{#Bundle}\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs

[Icons]
Name: "{userprograms}\AutoClicker"; Filename: "{app}\bin\autoclicker.exe"

[Registry]
Root: HKCU; Subkey: "Software\Murchiz\AutoClicker"; ValueType: string; ValueName: "Executable"; ValueData: "{app}\bin\autoclicker.exe"; Flags: uninsdeletevalue uninsdeletekeyifempty
Root: HKCU; Subkey: "Software\Murchiz\AutoClicker"; ValueType: string; ValueName: "Version"; ValueData: "{#AppVersion}"; Flags: uninsdeletevalue

[Code]
const
  InstallKey = 'Software\Murchiz\AutoClicker';
  Running = 'Murchiz.AutoClicker.Running';

function InitializeSetup(): Boolean;
var
  I: Integer;
  Installed: String;
  OldVersion, NewVersion: Int64;
begin
  Result := False;
  if ExpandConstant('{param:AUTOUPDATE|0}') = '1' then begin
    if not RegValueExists(HKCU, InstallKey, 'Executable') then exit;
    for I := 1 to 100 do begin
      if not CheckForMutexes(Running) then break;
      Sleep(100);
    end;
  end;
  if RegQueryStringValue(HKCU, InstallKey, 'Version', Installed) and
     StrToVersion(Installed, OldVersion) and StrToVersion('{#AppVersion}', NewVersion) and
     (ComparePackedVersion(OldVersion, NewVersion) > 0) then begin
    SuppressibleMsgBox('A newer AutoClicker version is already installed.', mbError, MB_OK, IDOK);
    exit;
  end;
  Result := True;
end;

function RuntimeReady(): Boolean;
var
  Current, Required: Int64;
begin
  Result := StrToVersion('{#RuntimeVersion}', Required) and
    GetPackedVersion(ExpandConstant('{sys}\vcruntime140.dll'), Current) and
    (ComparePackedVersion(Current, Required) >= 0) and
    FileExists(ExpandConstant('{sys}\vcruntime140_1.dll')) and
    FileExists(ExpandConstant('{sys}\msvcp140.dll'));
end;

function PrepareToInstall(var NeedsRestart: Boolean): String;
var
  Code: Integer;
begin
  Result := '';
  if CheckForMutexes(Running) then begin
    Result := 'Close AutoClicker before installing this update.';
    exit;
  end;
  if not RuntimeReady() then begin
    Result := 'Install the Microsoft Visual C++ x64 Redistributable, then retry setup.';
    if not WizardSilent then
      if MsgBox(Result + #13#10 + 'Open the Microsoft download now?', mbConfirmation, MB_YESNO) = IDYES then
        ShellExec('open', 'https://aka.ms/vc14/vc_redist.x64.exe', '', '', SW_SHOWNORMAL, ewNoWait, Code);
  end;
end;

function InitializeUninstall(): Boolean;
begin
  Result := not CheckForMutexes(Running);
  if not Result then
    SuppressibleMsgBox('Close AutoClicker before uninstalling.', mbError, MB_OK, IDOK);
end;
