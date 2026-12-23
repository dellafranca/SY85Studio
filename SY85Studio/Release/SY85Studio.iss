; Private candidate: compile from the verified portable staging tree only.
; Requires Inno Setup 6.3+ (6.x). The user does not need Inno Setup.
#ifndef AppVersion
  #error AppVersion must be supplied by Package.ps1
#endif
#ifndef PayloadDir
  #error PayloadDir must be supplied by Package.ps1
#endif
#ifndef OutputDir
  #error OutputDir must be supplied by Package.ps1
#endif
#ifndef StandaloneSHA
  #error StandaloneSHA must be supplied by Package.ps1
#endif
#ifndef VstSHA
  #error VstSHA must be supplied by Package.ps1
#endif
#ifndef BridgeSHA
  #error BridgeSHA must be supplied by Package.ps1
#endif

#ifndef RuntimeVersion
  #error RuntimeVersion must be supplied by Package.ps1
#endif

#define OwnerKey "Software\SY85Studio\Installer"
#define RegistrationKey "Software\Microsoft\Windows\CurrentVersion\Uninstall\SY85Studio.Windows_is1"

[Setup]
AppId=SY85Studio.Windows
AppName=SY85 Studio
AppVersion={#AppVersion}
AppPublisher=SY85 Studio
VersionInfoVersion={#AppVersion}.0
VersionInfoProductName=SY85 Studio Setup
VersionInfoProductVersion={#AppVersion}.0
DefaultDirName={autopf}\SY85 Studio
DefaultGroupName=SY85 Studio
DisableProgramGroupPage=yes
DisableDirPage=yes
UsePreviousAppDir=no
PrivilegesRequired=admin
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0
OutputDir={#OutputDir}
OutputBaseFilename=SY85Studio-v{#AppVersion}-win-x64-setup
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
UninstallDisplayIcon={app}\SY85 Studio.exe
InfoBeforeFile={#PayloadDir}\READ-ME.txt
CloseApplications=no
RestartApplications=no
SetupLogging=yes
; No post-install execution or automatic MIDI access.
[Files]
Source: "{#PayloadDir}\Prerequisites\vc_redist.x64.exe"; Flags: dontcopy
Source: "{#PayloadDir}\Standalone\SY85 Studio.exe"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#PayloadDir}\VST3\SY85 Studio.vst3\*"; DestDir: "{commoncf64}\VST3\SY85 Studio.vst3"; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "{#PayloadDir}\Docs\*"; DestDir: "{app}\Docs"; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "{#PayloadDir}\READ-ME.txt"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#PayloadDir}\PAYLOAD-SHA256.txt"; DestDir: "{app}"; Flags: ignoreversion
[Icons]
Name: "{group}\SY85 Studio"; Filename: "{app}\SY85 Studio.exe"
Name: "{group}\Quick start"; Filename: "{app}\Docs\QuickStart.txt"
Name: "{group}\Uninstall SY85 Studio"; Filename: "{uninstallexe}"
[Registry]
; Machine-owned installer tracking only; never touch user-specific settings.
Root: HKLM64; Subkey: "{#OwnerKey}"; Flags: uninsdeletekeyifempty
Root: HKLM64; Subkey: "{#OwnerKey}"; ValueType: string; ValueName: "Version"; ValueData: "{#AppVersion}.0"; Flags: uninsdeletevalue
Root: HKLM64; Subkey: "{#OwnerKey}"; ValueType: string; ValueName: "AppDir"; ValueData: "{app}"; Flags: uninsdeletevalue
Root: HKLM64; Subkey: "{#OwnerKey}"; ValueType: string; ValueName: "VstDir"; ValueData: "{commoncf64}\VST3\SY85 Studio.vst3"; Flags: uninsdeletevalue
Root: HKLM64; Subkey: "{#OwnerKey}"; ValueType: string; ValueName: "StandaloneSHA"; ValueData: "{#StandaloneSHA}"; Flags: uninsdeletevalue
Root: HKLM64; Subkey: "{#OwnerKey}"; ValueType: string; ValueName: "VstSHA"; ValueData: "{#VstSHA}"; Flags: uninsdeletevalue
Root: HKLM64; Subkey: "{#OwnerKey}"; ValueType: string; ValueName: "BridgeSHA"; ValueData: "{#BridgeSHA}"; Flags: uninsdeletevalue

[Code]
function GetAttrs(Name: String): DWORD;
  external 'GetFileAttributesW@kernel32.dll stdcall';
function OpenExistingFile(Name: String; Access, Share: DWORD; Security: Longint;
  Creation, Flags: DWORD; Template: THandle): THandle;
  external 'CreateFileW@kernel32.dll stdcall';
function CloseFileHandle(Handle: THandle): BOOL;
  external 'CloseHandle@kernel32.dll stdcall';

// Do not follow symlinks/junctions in a directory used by the elevated setup.
function SafePath(P: String): Boolean;
var
  Parent: String;
  Attr: DWORD;
begin
  Result := True;
  while P <> '' do
  begin
    Attr := GetAttrs(P);
    if (Attr <> $FFFFFFFF) and ((Attr and $400) <> 0) then
    begin
      Result := False;
      Exit;
    end;
    Parent := ExtractFileDir(P);
    if Parent = P then Exit;
    P := Parent;
  end;
end;

function SafeTree(P: String): Boolean;
var
  F: TFindRec;
  Child: String;
begin
  Result := False;
  if not SafePath(P) then Exit;
  if not DirExists(P) then
  begin
    Result := True;
    Exit;
  end;
  if FindFirst(AddBackslash(P) + '*', F) then
  try
    repeat
      if (F.Name <> '.') and (F.Name <> '..') then
      begin
        Child := AddBackslash(P) + F.Name;
        if (F.Attributes and $400) <> 0 then Exit;
        if (F.Attributes and $10) <> 0 then
          if not SafeTree(Child) then Exit;
      end;
    until not FindNext(F);
  finally
    FindClose(F);
  end;
  Result := True;
end;

function OwnerValue(Name: String; var Value: String): Boolean;
begin
  Result := RegQueryStringValue(HKLM64, '{#OwnerKey}', Name, Value);
end;

// Verify any existing executable belongs to the previous installer and can be
// opened exclusively for write, without writing a byte. A missing file can
// be repaired. Refuse foreign files instead of deleting or moving them.
function CheckCore(Path, HashName: String): String;
var
  Expected: String;
  H: THandle;
begin
  Result := 'Missing installer ownership information: ' + HashName;
  if not OwnerValue(HashName, Expected) or (Length(Expected) <> 64) then Exit;
  Result := 'Unexpected directory at binary path: ' + Path;
  if DirExists(Path) then Exit;
  Result := '';
  if not FileExists(Path) then Exit;
  if CompareText(GetSHA256OfFile(Path), Expected) <> 0 then
  begin
    Result := 'A binary was replaced outside setup: ' + Path +
      '. Back it up outside the install folders before continuing.';
    Exit;
  end;
  // OPEN_EXISTING, GENERIC_READ | GENERIC_WRITE, no sharing. No truncation.
  H := OpenExistingFile(Path, $C0000000, 0, 0, 3, $80, 0);
  if H = THandle(-1) then
    Result := 'Could not obtain exclusive access to ' + Path +
      '. Save and close all DAWs, standalone and MIDI Setup; wait 15 seconds.'
  else
    CloseFileHandle(H);
end;

function Guard(Uninstalling: Boolean): String;
var
  App, Bundle, Legacy, PreviousApp, PreviousVst, Version: String;
  InstalledVersion, CandidateVersion: Int64;
  Managed: Boolean;
begin
  App := ExpandConstant('{autopf}\SY85 Studio');
  Bundle := ExpandConstant('{commoncf64}\VST3\SY85 Studio.vst3');
  Legacy := ExpandConstant('{commoncf64}\VST3\SY85 Studio Audio.vst3');
  Result := 'Only the standard SY85 Studio installation directory is supported.';
  if CompareText(ExpandConstant('{app}'), App) <> 0 then Exit;
  Result := 'A link or junction was found in the installation path. Use ordinary local directories.';
  if not SafeTree(App) or not SafeTree(Bundle) or not SafePath(Legacy) then Exit;
  if not Uninstalling then
  begin
    Result := 'An older SY85 Studio Audio VST3 exists. Close your DAW and move the whole bundle outside its scan folders.';
    if DirExists(Legacy) or FileExists(Legacy) then Exit;
  end;
  Managed := RegKeyExists(HKLM64, '{#OwnerKey}');
  if not Managed then
  begin
    Result := 'Existing manual or incomplete installation found. Back up the entire SY85 Studio VST3 bundle and any existing program folder outside the install locations before running setup. No files have been moved.';
    if Uninstalling or DirExists(App) or FileExists(App) or DirExists(Bundle) or FileExists(Bundle) or
       RegKeyExists(HKLM64, '{#RegistrationKey}') then Exit;
    Result := '';
    Exit;
  end;
  Result := 'Installer ownership record is incomplete or belongs to another location. Back up your installation and inspect it before retrying.';
  if not RegKeyExists(HKLM64, '{#RegistrationKey}') then Exit;
  if not OwnerValue('AppDir', PreviousApp) or (CompareText(PreviousApp, App) <> 0) then Exit;
  if not OwnerValue('VstDir', PreviousVst) or (CompareText(PreviousVst, Bundle) <> 0) then Exit;
  if not OwnerValue('Version', Version) or not StrToVersion(Version, InstalledVersion) then Exit;
  if not StrToVersion('{#AppVersion}.0', CandidateVersion) then Exit;
  if Uninstalling then
  begin
    Result := 'This uninstaller belongs to a different version. Use the current Windows Apps entry.';
    if ComparePackedVersion(InstalledVersion, CandidateVersion) <> 0 then Exit;
  end
  else
  begin
    Result := 'A newer installer-managed version is present. Uninstall it before deliberately downgrading.';
    if ComparePackedVersion(InstalledVersion, CandidateVersion) > 0 then Exit;
  end;
  Result := CheckCore(App + '\SY85 Studio.exe', 'StandaloneSHA');
  if Result <> '' then Exit;
  Result := CheckCore(Bundle + '\Contents\x86_64-win\SY85 Studio.vst3', 'VstSHA');
  if Result <> '' then Exit;
  Result := CheckCore(Bundle + '\Contents\Resources\SY85Bridge.exe', 'BridgeSHA');
end;

function CheckedGuard(Uninstalling: Boolean): String;
begin
  try
    Result := Guard(Uninstalling);
  except
    Result := 'Could not verify installation safety: ' + GetExceptionMessage;
  end;
  if Result <> '' then Log(Result);
end;

function RuntimeReady(): Boolean;
var
  Installed: Cardinal;
  V: String;
  Current, Required: Int64;
begin
  Result := False;
  if not RegQueryDWordValue(HKLM64, 'SOFTWARE\Microsoft\VisualStudio\14.0\VC\Runtimes\x64', 'Installed', Installed) then Exit;
  if Installed <> 1 then Exit;
  if not RegQueryStringValue(HKLM64, 'SOFTWARE\Microsoft\VisualStudio\14.0\VC\Runtimes\x64', 'Version', V) then Exit;
  if Copy(V, 1, 1) = 'v' then Delete(V, 1, 1);
  if not StrToVersion(V, Current) or not StrToVersion('{#RuntimeVersion}', Required) then Exit;
  Result := ComparePackedVersion(Current, Required) >= 0;
end;

function PrepareToInstall(var NeedsRestart: Boolean): String;
var
  Code: Integer;
begin
  Result := CheckedGuard(False);
  if Result <> '' then Exit;
  if RuntimeReady() then Exit;
  try
    ExtractTemporaryFile('vc_redist.x64.exe');
    if not Exec(ExpandConstant('{tmp}\vc_redist.x64.exe'), '/install /quiet /norestart', '', SW_HIDE, ewWaitUntilTerminated, Code) then
    begin
      Result := 'Could not start Microsoft Visual C++ runtime installer: ' + IntToStr(Code);
      Exit;
    end;
    Log('Visual C++ runtime installer exit code: ' + IntToStr(Code));
    if (Code = 3010) or (Code = 1641) then
    begin
      NeedsRestart := True;
      Result := 'Microsoft Visual C++ runtime requires a restart. Restart Windows and run SY85 Studio setup again.';
      Exit;
    end;
    if (Code <> 0) and (Code <> 1638) then
    begin
      Result := 'Microsoft Visual C++ runtime installation failed: ' + IntToStr(Code);
      Exit;
    end;
    if not RuntimeReady() then
      Result := 'Microsoft Visual C++ runtime could not be verified. Setup cannot continue.';
  except
    Result := 'Microsoft Visual C++ prerequisite error: ' + GetExceptionMessage;
  end;
  if Result = '' then Result := CheckedGuard(False);
end;

function InitializeUninstall(): Boolean;
var
  ErrorText: String;
begin
  ErrorText := CheckedGuard(True);
  Result := ErrorText = '';
  if not Result then
    SuppressibleMsgBox(ErrorText, mbError, MB_OK, IDOK);
end;

procedure CurUninstallStepChanged(CurUninstallStep: TUninstallStep);
var
  ErrorText: String;
begin
  if CurUninstallStep = usUninstall then
  begin
    ErrorText := CheckedGuard(True);
    if ErrorText <> '' then
    begin
      SuppressibleMsgBox(ErrorText, mbError, MB_OK, IDOK);
      Abort;
    end;
  end;
end;

// Inno's normal uninstall log tracks the installed files and shortcuts.
// No broad deletes, profile changes, auto-close, or MIDI commands.
