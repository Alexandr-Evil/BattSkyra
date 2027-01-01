{ No process is started for closed or unverified legacy copies. }
function CheckUpgrade(Exe: String; var Retryable: Boolean): String;
var
  Dir, Digest: String;
  HasReceipt: Boolean;
begin
  Retryable := False;
  Result := '';
  if not FileExists(Exe) then begin
    if RequestedUpdate() then Result := 'MissingApp';
    exit;
  end;
  Result := 'WrongScope';
  if not RegQueryStringValue(HKA, InstallKey, 'InstallLocation', Dir) then exit;
  Result := 'WrongDir';
  if (Dir = '') or (CompareText(AddBackslash(Dir), AddBackslash(ExtractFileDir(Exe))) <> 0) then exit;
  HasReceipt := RegValueExists(HKA, InstallKey, 'BattSkyraSHA256');
  if HasReceipt then begin
    Result := 'BadReceipt';
    if not RegQueryStringValue(HKA, InstallKey, 'BattSkyraSHA256', Digest) then exit;
    if Length(Digest) <> 64 then exit;
    Retryable := True;
    Result := 'ReadError';
    try
      if CompareText(GetSHA256OfFile(Exe), Digest) <> 0 then begin
        Retryable := False;
        Result := 'BadReceipt';
        exit;
      end;
    except
      Log(GetExceptionMessage);
      exit;
    end;
  end;
  Retryable := True;
  if TrayRunning() then begin
    Result := 'OtherCopy';
    if not SameTrayPath(Exe) then exit;
    Result := 'CloseTray';
    if not HasReceipt then exit;
    if not RunChecked(Exe, '--quit') then exit;
    if TrayRunning() then exit;
  end;
  Result := 'LockedFile';
  if not Stopped(Exe) then exit;
  Retryable := False;
  Result := '';
end;
