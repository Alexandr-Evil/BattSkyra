# Exercise the actual Pascal Script logic. No files/registry entries to install;
# InitializeSetup always returns False before the wizard or installation starts.
param([string]$Compiler = 'C:\Program Files (x86)\Inno Setup 6\ISCC.exe')
$ErrorActionPreference='Stop'
$work=Join-Path $PSScriptRoot ('../build/check-'+[guid]::NewGuid().ToString('N'))
[void][IO.Directory]::CreateDirectory($work)
$logic=Get-Content "$PSScriptRoot/../installer/upgrade-check.iss" -Raw
foreach($name in 'FileExists','RegQueryStringValue','RegValueExists','GetSHA256OfFile'){
  $logic=$logic.Replace($name+'(', 'Mock'+$name+'(')
}
$script=@'
[Setup]
AppName=Upgrade logic test
AppVersion=1
PrivilegesRequired=lowest
CreateAppDir=no
Uninstallable=no
OutputDir=.
OutputBaseFilename=MockCheck
[Code]
const InstallKey = 'test';
var Present, Requested, Registered, Receipt, Busy, Same, Writable, QuitOK: Boolean;
    Folder, Digest, Actual: String;
    Runs, Count: Integer;
function MockFileExists(S:String):Boolean; begin Result:=Present; end;
function RequestedUpdate():Boolean; begin Result:=Requested; end;
function MockRegQueryStringValue(R:Integer; K,N:String; var V:String):Boolean;
begin Result:=Registered; if N='InstallLocation' then V:=Folder else V:=Digest; end;
function MockRegValueExists(R:Integer; K,N:String):Boolean; begin Result:=Receipt; end;
function MockGetSHA256OfFile(S:String):String;
begin if Actual='error' then RaiseException('mock read error'); Result:=Actual; end;
function TrayRunning():Boolean; begin Result:=Busy; end;
function SameTrayPath(S:String):Boolean; begin Result:=Same; end;
function Stopped(S:String):Boolean; begin Result:=Writable and not Busy; end;
function RunChecked(S,P:String):Boolean;
begin Runs:=Runs+1; Result:=QuitOK and (P='--quit'); if Result then Busy:=False; end;
%LOGIC%
procedure Expect(Expected:String; Retry:Boolean; Calls:Integer);
var Code:String; Again:Boolean;
begin
  Count:=Count+1; Runs:=0;
  Code:=CheckUpgrade('C:\Program Files\BattSkyra\BattSkyra.exe',Again);
  if (Code<>Expected) or (Again<>Retry) or (Runs<>Calls) then
    RaiseException(Format('Case %d failed: %s, calls %d',[Count,Code,Runs]));
end;
function InitializeSetup():Boolean;
begin
  Result:=False;
  try
    Writable:=True; Same:=True;
    Expect('',False,0);
    Requested:=True; Expect('MissingApp',False,0);
    Present:=True; Requested:=False; Expect('WrongScope',False,0);
    Registered:=True; Folder:='C:\Other'; Expect('WrongDir',False,0);
    Folder:='C:\Program Files\BattSkyra\'; Expect('',False,0);
    Busy:=True; Same:=False; Expect('OtherCopy',True,0);
    Same:=True; Expect('CloseTray',True,0);
    Busy:=False; Expect('',False,0);
    Writable:=False; Expect('LockedFile',True,0);
    Writable:=True; Receipt:=True; Expect('BadReceipt',False,0);
    Digest:='0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef';
    Actual:='error'; Expect('ReadError',True,0);
    Actual:='wrong'; Expect('BadReceipt',False,0);
    Actual:=Digest; Expect('',False,0);
    Busy:=True; Same:=False; Expect('OtherCopy',True,0);
    Same:=True; Expect('CloseTray',True,1);
    QuitOK:=True; Expect('',False,1);
    SaveStringToFile(ExpandConstant('{src}\results.txt'), 'OK '+IntToStr(Count), False);
  except
    SaveStringToFile(ExpandConstant('{src}\results.txt'),GetExceptionMessage,False);
  end;
end;
'@
Set-Content "$work/mock.iss" ($script.Replace('%LOGIC%',$logic)) -Encoding utf8BOM
& $Compiler /Q "$work/mock.iss"
if($LASTEXITCODE){throw 'Mock compilation failed'}
$p=Start-Process "$work/MockCheck.exe" -ArgumentList '/VERYSILENT','/SUPPRESSMSGBOXES','/NORESTART' -PassThru -Wait
$result=Get-Content "$work/results.txt" -Raw
if($result -ne 'OK 16'){throw $result}
"Upgrade-check mocks: $result"
