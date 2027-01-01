# Compile the same messages, then read them back without installing anything.
param([string]$Compiler = 'C:\Program Files (x86)\Inno Setup 6\ISCC.exe')
$ErrorActionPreference='Stop'
$work=Join-Path $PSScriptRoot ('../build/strings-'+[guid]::NewGuid().ToString('N'))
[void][IO.Directory]::CreateDirectory($work)
$file=(Resolve-Path "$PSScriptRoot/../installer/BattSkyra.iss").Path
$bytes=[IO.File]::ReadAllBytes($file)
if([BitConverter]::ToString($bytes,0,3) -ne 'EF-BB-BF'){throw 'Missing UTF-8 BOM'}
$src=[IO.File]::ReadAllText($file)
$section=$src.Substring($src.IndexOf('[Languages]'),$src.IndexOf('[Types]')-$src.IndexOf('[Languages]'))
$script=@'
[Setup]
AppName=Strings test
AppVersion=1
PrivilegesRequired=lowest
CreateAppDir=no
Uninstallable=no
OutputDir=.
OutputBaseFilename=StringsTest
%MESSAGES%
[Code]
function InitializeSetup():Boolean;
var Lines:TArrayOfString;
begin
  Result:=False;
%CHECK%
  SaveStringsToUTF8File(ExpandConstant('{src}\actual.txt'),Lines,False);
end;
'@
$expected=@(); $calls=@()
foreach($line in $section -split '\r?\n'){
  if($line -match '^russian\.(\w+)=(.+)$'){
    $calls+="  Lines[$($expected.Count)] := CustomMessage('$($Matches[1])');"
    $expected+=$Matches[2]
  }
}
if($expected.Count -lt 16){throw 'Missing Russian messages'}
$code="  SetArrayLength(Lines, $($expected.Count));"+[Environment]::NewLine+($calls -join [Environment]::NewLine)
$mock=$script.Replace('%MESSAGES%',$section).Replace('%CHECK%',$code)
[IO.File]::WriteAllText("$work/test.iss",$mock,[Text.UTF8Encoding]::new($true))
& $Compiler /Q "$work/test.iss"
if($LASTEXITCODE){throw 'Test compilation failed'}
Start-Process "$work/StringsTest.exe" -ArgumentList '/LANG=russian','/VERYSILENT','/SUPPRESSMSGBOXES','/NORESTART' -Wait
$actual=[IO.File]::ReadAllLines("$work/actual.txt")
if($expected.Count -ne $actual.Count){throw 'Wrong number of messages'}
for($i=0;$i -lt $actual.Count;$i++){
  if($actual[$i] -cne $expected[$i]){throw "Message $i mismatch: $($actual[$i])"}
}
"Russian messages: $($actual.Count) passed"
$actual|select -Last 4
