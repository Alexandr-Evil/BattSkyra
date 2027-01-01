; Inno Setup script for BattSkyra (https://jrsoftware.org/isinfo.php).
; Per-user install by default: no administrator rights needed, installs to %LOCALAPPDATA%\Programs.
; Setup also offers "Install for all users" (Program Files, needs administrator rights).
; Build with installer\build-installer.ps1 (or: ISCC /DAppVersion=0.9.1 installer\BattSkyra.iss).

#ifndef AppVersion
  #define AppVersion "0.9.1"
#endif
#define Root ".."

[Setup]
AppId={{A7B9C9A1-18E3-4E31-91A8-5A1B5F8C0D22}
AppName=BattSkyra
AppVersion={#AppVersion}
AppVerName=BattSkyra {#AppVersion} RC2 (Setup 4)
AppPublisher=BattSkyra project
DefaultDirName={autopf}\BattSkyra
DisableProgramGroupPage=yes
DisableDirPage=auto
PrivilegesRequired=lowest
PrivilegesRequiredOverridesAllowed=dialog commandline
UsePreviousPrivileges=yes
UsePreviousAppDir=yes
UsePreviousSetupType=yes
UsePreviousTasks=yes
ArchitecturesAllowed=x64
ArchitecturesInstallIn64BitMode=x64
MinVersion=10.0
OutputDir={#Root}\dist
OutputBaseFilename=BattSkyra-Setup-{#AppVersion}
SetupIconFile={#Root}\res\app.ico
UninstallDisplayIcon={app}\BattSkyra.exe
UninstallDisplayName=BattSkyra
Compression=lzma2/max
SolidCompression=yes
WizardStyle=modern
WizardImageFile={#Root}\res\wizard.bmp
WizardSmallImageFile={#Root}\res\wizard-small.bmp
CloseApplications=no
; Do not inherit unchecked shutdown commands from old uninstall logs.
UninstallLogMode=overwrite
LicenseFile={#Root}\LICENSE

[Languages]
Name: "english"; MessagesFile: "compiler:Default.isl"
Name: "russian"; MessagesFile: "compiler:Languages\Russian.isl"

[CustomMessages]
russian.MissingApp=Не найдена предыдущая установка в выбранном режиме. Запустите мастер отдельно и выберите исходную папку.
english.MissingApp=Previous installation not found in this mode. Run Setup separately and select the original folder.
russian.WrongScope=В этой папке есть BattSkyra.exe, но установка не зарегистрирована в выбранном режиме. Для Program Files выберите установку для всех пользователей. Не устанавливайте поверх ZIP-копии.
english.WrongScope=Existing BattSkyra.exe is not registered in this mode. Use all-users mode for Program Files. Do not overwrite a portable copy.
russian.WrongDir=Папка не совпадает с зарегистрированной установкой. Выберите исходную папку BattSkyra.
english.WrongDir=Folder does not match the registered installation. Select the original BattSkyra folder.
russian.BadReceipt=Не удалось подтвердить контрольную сумму установленной BattSkyra. Замена заблокирована. Проверьте файл и источник установки.
english.BadReceipt=Installed BattSkyra checksum could not be confirmed. Replacement blocked. Check the file and installation source.
russian.ReadError=Не удалось прочитать BattSkyra.exe. Проверьте права доступа и повторите попытку.
english.ReadError=Cannot read BattSkyra.exe. Check access permissions and retry.
russian.OtherCopy=Запущена другая копия BattSkyra (например, из ZIP) или не удалось определить её путь. Закройте её через значок у часов → Выйти и нажмите «Повторить».
english.OtherCopy=Another copy may be running or its path could not be confirmed. Exit BattSkyra from the system tray and click Retry.
russian.CloseTray=Закройте BattSkyra через значок у часов → Выйти, затем нажмите «Повторить».
english.CloseTray=Exit BattSkyra from the system tray, then click Retry.
russian.LockedFile=Не удалось получить доступ на запись к BattSkyra.exe. Проверьте права на папку и закройте программу во всех сеансах Windows. Нажмите «Повторить».
english.LockedFile=Cannot open BattSkyra.exe for exclusive writing. Check folder permissions and close BattSkyra in all Windows sessions, then retry.
russian.StartApp=Запустить BattSkyra
english.StartApp=Start BattSkyra now
russian.RestartApp=Перезапустить BattSkyra
english.RestartApp=Restart BattSkyra
russian.AutoRun=Запускать BattSkyra при входе в Windows
english.AutoRun=Start BattSkyra when I sign in to Windows
russian.NoWrite=Нет доступа на запись. Выберите доступную папку или режим установки для всех пользователей:
english.NoWrite=Cannot write here. Choose a writable folder or install for all users:
russian.SaveReceipt=Не удалось сохранить контрольную сумму установки BattSkyra.
english.SaveReceipt=Unable to save BattSkyra installation receipt.
english.FullType=Full installation
russian.FullType=Полная установка
english.BasicType=BattSkyra only
russian.BasicType=Только BattSkyra
english.CustomType=Custom installation
russian.CustomType=Выборочная установка
english.Headsets=Extra USB headset support (HeadsetControl 4.4.0)
russian.Headsets=Поддержка дополнительных USB-гарнитур (HeadsetControl 4.4.0)

[Types]
Name: "full"; Description: "{cm:FullType}"
Name: "basic"; Description: "{cm:BasicType}"
Name: "custom"; Description: "{cm:CustomType}"; Flags: iscustom

[Components]
Name: "main"; Description: "BattSkyra"; Types: full basic custom; Flags: fixed
Name: "headsets"; Description: "{cm:Headsets}"; Types: full

[Tasks]
Name: "autostart"; Description: "{cm:AutoRun}"; Flags: unchecked; Check: not IsAppUpdate

[InstallDelete]
Type: files; Name: "{app}\HeadsetControl\headsetcontrol.exe"; Components: not headsets; Check: OwnComponent('headsetcontrol.exe', '{#GetSHA1OfFile(Root + "\third_party\headsetcontrol\headsetcontrol.exe")}')
Type: files; Name: "{app}\HeadsetControl\headsetcontrol-4.4.0.tar.gz"; Components: not headsets; Check: OwnComponent('headsetcontrol-4.4.0.tar.gz', '{#GetSHA1OfFile(Root + "\third_party\headsetcontrol\headsetcontrol-4.4.0.tar.gz")}')
Type: files; Name: "{app}\HeadsetControl\LICENSE.txt"; Components: not headsets; Check: OwnComponent('LICENSE.txt', '{#GetSHA1OfFile(Root + "\third_party\headsetcontrol\LICENSE.txt")}')

[Files]
Source: "{#Root}\third_party\headsetcontrol\headsetcontrol.exe"; DestDir: "{app}\HeadsetControl"; Components: headsets; Flags: ignoreversion
Source: "{#Root}\third_party\headsetcontrol\headsetcontrol-4.4.0.tar.gz"; DestDir: "{app}\HeadsetControl"; Components: headsets; Flags: ignoreversion
Source: "{#Root}\third_party\headsetcontrol\LICENSE.txt"; DestDir: "{app}\HeadsetControl"; Components: headsets; Flags: ignoreversion
Source: "{#Root}\docs\SUPPORTED-DEVICES.md"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#Root}\docs\FERLOOM-DEVICE-COMPARISON.md"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#Root}\BattSkyra.exe"; DestDir: "{app}"; Flags: ignoreversion

Source: "{#Root}\vendor\json-LICENSE.txt"; DestDir: "{app}"; DestName: "json-LICENSE.txt"; Flags: ignoreversion
Source: "{#Root}\LICENSE"; DestDir: "{app}"; DestName: "LICENSE.txt"; Flags: ignoreversion
Source: "{#Root}\installer\THIRD_PARTY_NOTICES.txt"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#Root}\installer\README.txt"; DestDir: "{app}"; DestName: "README.txt"; Flags: ignoreversion

[Icons]
Name: "{autoprograms}\BattSkyra"; Filename: "{app}\BattSkyra.exe"

[Run]
Filename: "{app}\BattSkyra.exe"; Description: "{cm:StartApp}"; Flags: nowait postinstall skipifsilent unchecked; Check: not IsAppUpdate
Filename: "{app}\BattSkyra.exe"; Description: "{cm:RestartApp}"; Flags: nowait postinstall skipifsilent runasoriginaluser; Check: IsAppUpdate

[Code]
const
  RunKey = 'Software\Microsoft\Windows\CurrentVersion\Run';
  InstallKey = 'Software\Microsoft\Windows\CurrentVersion\Uninstall\{A7B9C9A1-18E3-4E31-91A8-5A1B5F8C0D22}_is1';

{ Inno Setup 6 runs a 32-bit script host even in 64-bit install mode. }
type
  TStartup = record
    Size: Cardinal;
    Reserved, Desktop, Title, X, Y, Width, Height, XCount, YCount, Fill: Cardinal;
    Flags: Cardinal;
    ShowAndPadding: Cardinal;
    Reserved2, StdIn, StdOut, StdErr: Cardinal;
  end;
  TProcessInfo = record
    ProcessHandle, ThreadHandle, ProcessId, ThreadId: Cardinal;
  end;

var
  ModeFixed, Updating: Boolean;

function RequestedUpdate(): Boolean;
begin
  Result := ExpandConstant('{param:BattSkyraUpdate|0}') = '1';
end;

function IsAppUpdate(): Boolean;
var
  Previous: String;
begin
  if ModeFixed then begin
    Result := Updating;
    exit;
  end;
  Result := RequestedUpdate();
  if not Result then
    if RegQueryStringValue(HKA, InstallKey, 'InstallLocation', Previous) then
      Result := (Previous <> '') and (CompareText(AddBackslash(Previous), AddBackslash(WizardDirValue())) = 0);

end;

function ShellWindow: Cardinal; external 'GetShellWindow@user32.dll stdcall';
function WindowPid(Wnd: Cardinal; var Pid: Cardinal): Cardinal; external 'GetWindowThreadProcessId@user32.dll stdcall';
function OpenProc(Access: Cardinal; Inherit: Boolean; Pid: Cardinal): Cardinal; external 'OpenProcess@kernel32.dll stdcall';
function OpenToken(Proc, Access: Cardinal; var Token: Cardinal): Boolean; external 'OpenProcessToken@advapi32.dll stdcall';
function TokenInfo(Token, InfoClass: Cardinal; var Data: Cardinal; Size: Cardinal; var Count: Cardinal): Boolean;
  external 'GetTokenInformation@advapi32.dll stdcall';
function CopyToken(Token, Access, Attr, Level, Kind: Cardinal; var NewToken: Cardinal): Boolean; external 'DuplicateTokenEx@advapi32.dll stdcall';
function CloseObject(Handle: Cardinal): Boolean; external 'CloseHandle@kernel32.dll stdcall';
function StartUserProcess(Token, Logon: Cardinal; Exe, Cmd: String; Flags, Env: Cardinal; Dir: String;
  var Startup: TStartup; var Info: TProcessInfo): Boolean; external 'CreateProcessWithTokenW@advapi32.dll stdcall';
function StartProcess(Exe, Cmd: String; PAttr, TAttr, Inherit, Flags, Env: Cardinal; Dir: String;
  var Startup: TStartup; var Info: TProcessInfo): Boolean; external 'CreateProcessW@kernel32.dll stdcall';
function WaitProcess(Handle, Timeout: Cardinal): Cardinal; external 'WaitForSingleObject@kernel32.dll stdcall';
function ExitStatus(Handle: Cardinal; var Code: Cardinal): Boolean; external 'GetExitCodeProcess@kernel32.dll stdcall';
function OpenFileHandle(Path: String; Access, Share, Attr, Disposition, Flags, Template: Cardinal): Integer;
  external 'CreateFileW@kernel32.dll stdcall';

{ No elevated fallback. ExecAsOriginalUser isn't available in the uninstaller.
  Use the interactive shell's primary token for both commands under UAC. }
function DesktopToken(): Cardinal;
var
  Pid, Proc, Token, Copy, Elevated, Count: Cardinal;
begin
  Result := 0;
  if WindowPid(ShellWindow(), Pid) = 0 then exit;
  Proc := OpenProc($1000, False, Pid);
  if Proc = 0 then exit;
  if OpenToken(Proc, $A, Token) then begin
    if TokenInfo(Token, 20, Elevated, 4, Count) and (Elevated = 0) then
      if CopyToken(Token, $B, 0, 2, 1, Copy) then Result := Copy;
    CloseObject(Token);
  end;
  CloseObject(Proc);
end;

function RunChecked(Exe, Param: String): Boolean;
var
  Startup: TStartup;
  Info: TProcessInfo;
  Token, Code: Cardinal;
  Started: Boolean;
  Cmd, Dir: String;
begin
  Result := False;
  Startup.Size := 68;
  Startup.Flags := 1;
  Startup.ShowAndPadding := SW_HIDE;
  Cmd := '"' + Exe + '" ' + Param;
  Dir := ExtractFileDir(Exe);
  if IsAdmin() then begin
    Token := DesktopToken();
    if Token = 0 then exit;
    Started := StartUserProcess(Token, 0, Exe, Cmd, 0, 0, Dir, Startup, Info);
    CloseObject(Token);
  end else
    Started := StartProcess(Exe, Cmd, 0, 0, 0, 0, 0, Dir, Startup, Info);
  if not Started then exit;
  CloseObject(Info.ThreadHandle);
  if WaitProcess(Info.ProcessHandle, 35000) = 0 then
    if ExitStatus(Info.ProcessHandle, Code) then Result := Code = 0;
  CloseObject(Info.ProcessHandle);
  if not Result then Log('BattSkyra command timed out or failed: ' + Param);
end;

function Stopped(Exe: String): Boolean;
var
  Handle: Integer;
begin
  Result := False;
  if CheckForMutexes('Local\BattSkyTray') or (FindWindowByClassName('BattSkyWnd') <> 0) then exit;
  { OPEN_EXISTING, exclusive write access, no truncation. Also catches legacy
    copies still mapped into memory in another session despite exit code 0. }
  Handle := OpenFileHandle(Exe, $40000000, 0, 0, 3, 0, 0);
  if Handle = -1 then exit;
  CloseObject(Handle);
  Result := True;
end;

function OwnComponent(Name, Digest: String): Boolean;
var
  Path, Previous: String;
begin
  Result := False;
  if not RegQueryStringValue(HKA, InstallKey, 'InstallLocation', Previous) then exit;
  if CompareText(AddBackslash(Previous), AddBackslash(ExpandConstant('{app}'))) <> 0 then exit;
  Path := ExpandConstant('{app}\HeadsetControl\') + Name;
  if FileExists(Path) then Result := CompareText(GetSHA1OfFile(Path), Digest) = 0;
end;

function TrayRunning(): Boolean;
begin
  Result := CheckForMutexes('Local\BattSkyTray') or (FindWindowByClassName('BattSkyWnd') <> 0);
end;

function ProcessPath(Handle, Flags: Cardinal; Buffer: String; var Size: Cardinal): Boolean;
  external 'QueryFullProcessImageNameW@kernel32.dll stdcall';

function SameTrayPath(Exe: String): Boolean;
var
  Pid, Proc, Size: Cardinal;
  Path: String;
begin
  Result := False;
  if WindowPid(FindWindowByClassName('BattSkyWnd'), Pid) = 0 then exit;
  Proc := OpenProc($1000, False, Pid);
  if Proc = 0 then exit;
  try
    Size := 32768;
    SetLength(Path, Size);
    if ProcessPath(Proc, 0, Path, Size) then begin
      SetLength(Path, Size);
      Result := CompareText(Path, Exe) = 0;
    end;
  finally
    CloseObject(Proc);
  end;
end;

#include "upgrade-check.iss"

function PrepareRemoval(): Boolean;
var
  Exe, Dir, Digest: String;
begin
  Result := False;
  Exe := ExpandConstant('{app}\BattSkyra.exe');
  if not FileExists(Exe) then exit;
  { Never launch a portable copy from an arbitrary user-selected directory. }
  if not RegQueryStringValue(HKA, InstallKey, 'InstallLocation', Dir) then exit;
  if CompareText(AddBackslash(Dir), AddBackslash(ExtractFileDir(Exe))) <> 0 then exit;
  if RegQueryStringValue(HKA, InstallKey, 'BattSkyraSHA256', Digest) then begin
    if CompareText(GetSHA256OfFile(Exe), Digest) <> 0 then exit;
  end else exit;
  if not RunChecked(Exe, '--quit') then exit;
  if not Stopped(Exe) then exit;
  if not RunChecked(Exe, '--restore-lockscreen') then exit;
  if not Stopped(Exe) then exit;
  Result := True;
end;

function PrepareToInstall(var NeedsRestart: Boolean): String;
var
  Exe, Reason: String;
  Retryable: Boolean;
begin
  Exe := ExpandConstant('{app}\BattSkyra.exe');
  Log(Format('BattSkyra RC2 Setup 4: admin mode %d; file %s', [Ord(IsAdminInstallMode()), Exe]));
  repeat
    Reason := CheckUpgrade(Exe, Retryable);
    Result := '';
    if Reason = '' then begin
      Updating := IsAppUpdate();
      ModeFixed := True;
      exit;
    end;
    Log('BattSkyra: ' + Reason);
    Result := CustomMessage(Reason) + #13#10 + Exe + ' [' + Reason + ']';
    if WizardSilent() or not Retryable then exit;
  until MsgBox(Result, mbError, MB_RETRYCANCEL) <> IDRETRY;
end;

function InstalledRunValue(): String;
begin
  Result := '"' + ExpandConstant('{app}\BattSkyra.exe') + '"';
end;

{ Removes the startup entry only if it points at this installed copy, so a portable copy's
  "Start with Windows" setting is left alone. }
procedure RemoveOwnAutostart();
var
  Value: String;
begin
  if RegQueryStringValue(HKCU, RunKey, 'BattSky', Value) and (CompareText(Value, InstalledRunValue()) = 0) then
    RegDeleteValue(HKCU, RunKey, 'BattSky');
end;

{ True if this account can create the chosen folder (or write to it if it already exists).
  Without administrator rights, folders such as D:\Programs or Program Files are often read-only. }
function CanWriteTo(Dir: String): Boolean;
var
  Parent, Probe: String;
  Handle: Integer;
begin
  Dir := RemoveBackslashUnlessRoot(Dir);
  if DirExists(Dir) then
  begin
    Probe := AddBackslash(Dir) + '~wirelessbattery-write-test.tmp';
    Handle := OpenFileHandle(Probe, $40000000, 0, 0, 1, $04000000, 0); { CREATE_NEW, delete on close }
    Result := Handle <> -1;
    if Result then CloseObject(Handle);
    exit;
  end;
  { Find the nearest folder that exists and check that a new folder can be created in it. }
  Parent := Dir;
  while not DirExists(Parent) do
  begin
    if ExtractFileDir(Parent) = Parent then
    begin
      Result := False;  { the drive itself does not exist }
      exit;
    end;
    Parent := ExtractFileDir(Parent);
  end;
  Probe := AddBackslash(Parent) + '~wirelessbattery-write-test';
  Result := CreateDir(Probe);
  if Result then
    RemoveDir(Probe);
end;

function NextButtonClick(CurPageID: Integer): Boolean;
begin
  Result := True;
  { Not in silent installs: there the wizard would wait on a hidden page forever. }
  if (CurPageID = wpSelectDir) and not WizardSilent() and not CanWriteTo(WizardDirValue()) then
  begin
    MsgBox(CustomMessage('NoWrite') + #13#10 + WizardDirValue(), mbError, MB_OK);
    Result := False;
  end;
end;

procedure CurStepChanged(CurStep: TSetupStep);
begin
  if CurStep = ssPostInstall then
  begin
    if not RegWriteStringValue(HKA, InstallKey, 'BattSkyraSHA256', GetSHA256OfFile(ExpandConstant('{app}\BattSkyra.exe'))) then
      RaiseException(CustomMessage('SaveReceipt'));
    { Same value the app's own "Start with Windows" menu item writes, so the two stay in sync. }
    { Leave the user's actual Run entry alone on update. }
    if IsAppUpdate() then exit;
    if WizardIsTaskSelected('autostart') then
      RegWriteStringValue(HKCU, RunKey, 'BattSky', InstalledRunValue())
    else
      RemoveOwnAutostart();
  end;
end;

procedure CurUninstallStepChanged(CurUninstallStep: TUninstallStep);
begin
  if CurUninstallStep = usUninstall then begin
    if not PrepareRemoval() then begin
      SuppressibleMsgBox('Unable to close BattSkyra or restore the lock screen safely. Uninstall cancelled.', mbError, MB_OK, IDOK);
      Abort;
    end;
  end;
  if CurUninstallStep = usPostUninstall then
  begin
    RemoveOwnAutostart();

  end;
end;
