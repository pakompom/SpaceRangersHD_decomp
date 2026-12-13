unit GR_Music;

interface

uses EC_Thread, EC_FileStream, VorbisFile, GR_Sound, SyncObjs;

type
  TMusicUnit = class(TThreadEC) // @size $54
  public
    Decoder: TOggWorker; // @offset $2C
    BuiltinVorbis: Boolean; // @offset $30
    RequestedFileName: WideString; // @offset $34
    ImmediateStop: Boolean; // @offset $38
    Buffer: TSoundBuffer; // @offset $3C
    DecodeLock: TCriticalSection; // @offset $40
    DecoderLibrary: Cardinal; // @offset $44
    Stream: TFileStreamEC; // @offset $48
    StartPlaybackEvent: Cardinal; // @offset $4C
    CompletionEvent: Cardinal; // @offset $50
    procedure Execute; override; // @addr $4C54A8
    constructor Create(LibraryName: PWideChar); // @addr $4C4E94
    destructor Destroy; override; // @addr $4C5194
    procedure Clear; // @addr $4C5214
    procedure LoadFile(const FileName: WideString; Deferred: Boolean); // @addr $4C5258
    function GetFileName: WideString; // @addr $4C5360
    function IsIntroTrack: Boolean; // @addr $4C53A8
  end;
  TMusicControl = class(TThreadEC) // @size $48
  public
    CompletionEvent: Cardinal; // @offset $2C
    ControlLock: TCriticalSection; // @offset $30
    Current: TMusicUnit; // @offset $34
    Queued: TMusicUnit; // @offset $38
    Gap3C: array[0..3] of Byte; { @offset 60 }
    CurrentFileName: WideString; // @offset $40
    CategoryOverride: WideString; // @offset $44
    procedure Execute; override; // @addr $4C5928
    constructor Create; // @addr $4C56D0
    destructor Destroy; override; // @addr $4C581C
    procedure Clear; // @addr $4C5894
    procedure PlayFile(const FileName: WideString); // @addr $4C59F0
    procedure PlayCategory(const Category: WideString); // @addr $4C5AC4
    procedure RequestFadeOut; // @addr $4C5C24
    procedure StopImmediately; // @addr $4C5C48
    function HasSelectedMusic: Boolean; // @addr $4C5C74
    function IsPlaying: Boolean; // @addr $4C5D34
  end;
function ChooseMusicFile(const Category: WideString; const CurrentFile: WideString): WideString; // @addr $4C5DC4

implementation

uses GlobalsV, Windows, SysUtils, DirectSound, EC_Str, EC_BlockPar, GR_Main;

const
  MusicChunkBytes = 2 * VorbisOutputBytesPerSecond;
  MusicEndFadeThresholdBytes = $C800;

{ @routine $4C4E94 TMusicUnit_Create }
constructor TMusicUnit.Create(LibraryName: PWideChar);
begin
  inherited Create;
  Buffer := nil;
  DecodeLock := nil;
  BuiltinVorbis := False;
  DecodeLock := TCriticalSection.Create;
  if AnsiString(LibraryName) = 'vorbisfile.dll' then
  begin
    Decoder := TOggWorker.Create(DecodeLock, False);
    BuiltinVorbis := True;
    Buffer := SoundManager.AddBuffer;
  end
  else
  begin
    Decoder := TOggWorker.Create(DecodeLock, True);
    if not BuiltinVorbis then
    begin
      AppendLogTextThreadSafe('Load ' + AnsiString(LibraryName) + ' .... ');
      try
        DecoderLibrary := LoadLibraryW(LibraryName);
      except
        AppendLogLineThreadSafe('fail');
        raise;
      end;
      if DecoderLibrary = 0 then
      begin
        AppendLogLineThreadSafe('fail GetLastError=' + IntToWideString(GetLastError));
        raise Exception.Create(WideString('Error load=' + AnsiString(LibraryName) + '  GetLastError=') + IntToWideString(GetLastError));
      end;
      AppendLogLineThreadSafe('ok');
    end;
    Buffer := SoundManager.AddBuffer;
  end;
end;
{ @end $4C4E94 }

{ @routine $4C5194 TMusicUnit_Destroy }
destructor TMusicUnit.Destroy;
begin
  if IsRunning then
  begin
    RequestStop;
    if StartPlaybackEvent <> 0 then SetEvent(StartPlaybackEvent);
    WaitForIdle(INFINITE);
  end;
  Clear;
  if Buffer <> nil then
  begin
    SoundManager.RemoveBuffer(Buffer);
    Buffer := nil;
  end;
  if DecodeLock <> nil then
  begin
    DecodeLock.Free;
    DecodeLock := nil;
  end;
  // The native destructor leaves Decoder and DecoderLibrary allocated.
  inherited Destroy;
end;
{ @end $4C5194 }

{ @routine $4C5214 TMusicUnit_Clear }
procedure TMusicUnit.Clear;
begin
  ImmediateStop := False;
  Buffer.Clear;
  if StartPlaybackEvent <> 0 then
  begin
    CloseHandle(StartPlaybackEvent);
    StartPlaybackEvent := 0;
  end;
  DecodeLock.Enter;
  if Stream <> nil then
  begin
    Stream.Free;
    Stream := nil;
  end;
  DecodeLock.Leave;
end;
{ @end $4C5214 }

{ @routine $4C5258 TMusicUnit_LoadFile }
procedure TMusicUnit.LoadFile(const FileName: WideString; Deferred: Boolean);
begin
  if GetFileName = FileName then Exit;
  RequestedFileName := FileName;
  if IsRunning then
  begin
    RequestStop;
    if StartPlaybackEvent <> 0 then SetEvent(StartPlaybackEvent);
    WaitForIdle(INFINITE);
  end;
  Clear;
  Stream := TFileStreamEC.Create($400FF, FileName);
  if Deferred then
  begin
    SetPriority(priority_lowest);
    StartPlaybackEvent := CreateEvent(nil, False, False, nil);
    if StartPlaybackEvent = 0 then raise Exception.Create('CreateEvent');
  end
  else SetPriority(priority_above_normal);
  Start;
end;
{ @end $4C5258 }

{ @routine $4C5360 TMusicUnit_GetFileName }
function TMusicUnit.GetFileName: WideString;
begin
  if not IsRunning then Result := '';
  DecodeLock.Enter;
  if Stream = nil then Result := ''
  else Result := Stream.SourceFile.GetFileName;
  DecodeLock.Leave;
end;
{ @end $4C5360 }

{ @routine $4C53A8 TMusicUnit_IsIntroTrack }
function TMusicUnit.IsIntroTrack: Boolean;
begin
  Result := (GetFileName = 'music\1c.dat') or
    (GetFileName = 'music\logo.dat') or (GetFileName = 'music\intro.dat');
end;
{ @end $4C53A8 }

{ @routine $4C54A8 TMusicUnit_Execute }
procedure TMusicUnit.Execute;
var
  Ended: Boolean;
  Format: TSoundWaveFormat;
  Chunk: Integer;
begin
  if OpenVorbisStream(Decoder, Format, Stream) = 0 then
  begin
    Clear;
    SetEvent(CompletionEvent);
    Exit;
  end;
  try
    Buffer.InitStream(MusicChunkBytes, @Format);
    if not Buffer.WriteStream(SoundStreamPrimeAll, Decoder) then
    begin
      Clear;
      SetEvent(CompletionEvent);
      Exit;
    end;
    if StartPlaybackEvent <> 0 then
    begin
      WaitForSingleObject(StartPlaybackEvent, INFINITE);
      if IsStopRequested then
      begin
        Clear;
        SetEvent(CompletionEvent);
        Exit;
      end;
      SetPriority(priority_above_normal);
      SysUtils.Sleep(100);
      SysUtils.Sleep(100);
    end;
    Ended := False;
    if IsIntroTrack then Buffer.SetVolumeScale(1)
    else Buffer.SetVolumeScale(0);
    if not IsIntroTrack then Buffer.StartVolumeRamp(100, 0.1);
    Buffer.Play(False);
    repeat
      Chunk := Buffer.WaitForChunk;
    until Chunk <> 0;
    while not Ended do
    begin
      if ImmediateStop then Break;
      if IsStopRequested then
      begin
        SetStopRequested(False);
        if not IsIntroTrack then Buffer.StartVolumeRamp(100, -0.1);
      end;
      Ended := not Buffer.WriteStream(Chunk, Decoder);
      if (Stream.EndOfFile) and (Stream.FillAvailable + Stream.ReadAvailable <= MusicEndFadeThresholdBytes) then RequestStop;
      Chunk := Buffer.WaitForChunk;
      if Chunk < 0 then Break;
    end;
  except
  end;
  Clear;
  SetEvent(CompletionEvent);
end;
{ @end $4C54A8 }

{ @routine $4C56D0 TMusicControl_Create }
constructor TMusicControl.Create;
begin
  inherited Create;
  Current := nil;
  Queued := nil;
  ControlLock := TCriticalSection.Create;
  if MusicEnabled then
  begin
    if MusicEnabled then
    begin
      Current := TMusicUnit.Create('vorbisfile.dll');
      Queued := TMusicUnit.Create('vorbisfile.dll');
      // Native order: Current receives the still-zero handle before creation.
      Current.CompletionEvent := CompletionEvent;
      Queued.CompletionEvent := 0;
    end;
    SetPriority(priority_above_normal);
    CompletionEvent := CreateEvent(nil, False, False, nil);
    if CompletionEvent = 0 then raise Exception.Create('CreateEvent');
    if MusicEnabled then Start;
    AppendLogLineThreadSafe('Pre-fetching music.... ok!');
  end;
end;
{ @end $4C56D0 }

{ @routine $4C581C TMusicControl_Destroy }
destructor TMusicControl.Destroy;
begin
  RequestStop;
  if CompletionEvent <> 0 then SetEvent(CompletionEvent);
  if IsRunning then WaitForIdle(INFINITE);
  Clear;
  if CompletionEvent <> 0 then
  begin
    CloseHandle(CompletionEvent);
    CompletionEvent := 0;
  end;
  if ControlLock <> nil then
  begin
    ControlLock.Free;
    ControlLock := nil;
  end;
  inherited Destroy;
end;
{ @end $4C581C }

{ @routine $4C5894 TMusicControl_Clear }
procedure TMusicControl.Clear;
begin
  if Current <> nil then
  begin
    Current.RequestStop;
    SetEvent(Current.StartPlaybackEvent);
  end;
  if Queued <> nil then
  begin
    Queued.RequestStop;
    SetEvent(Queued.StartPlaybackEvent);
  end;
  if Current <> nil then
    if Current.IsRunning then Current.WaitForIdle(INFINITE);
  if Queued <> nil then
    if Queued.IsRunning then Queued.WaitForIdle(INFINITE);
  if Current <> nil then
  begin
    Current.Free;
    Current := nil;
  end;
  if Queued <> nil then
  begin
    Queued.Free;
    Queued := nil;
  end;
end;
{ @end $4C5894 }

{ @routine $4C5928 TMusicControl_Execute }
procedure TMusicControl.Execute;
var Previous: TMusicUnit;
begin
  while not IsStopRequested do
  begin
    WaitForSingleObject(CompletionEvent, INFINITE);
    if IsStopRequested then Break;
    SysUtils.Sleep(10);
    ControlLock.Enter;
    if Queued.IsRunning then
    begin
      Previous := Current;
      Current := Queued;
      Queued := Previous;
      CurrentFileName := Current.GetFileName;
      Current.CompletionEvent := CompletionEvent;
      Queued.CompletionEvent := 0;
      if Current.StartPlaybackEvent <> 0 then SetEvent(Current.StartPlaybackEvent);
    end;
    ControlLock.Leave;
  end;
end;
{ @end $4C5928 }

{ @routine $4C59F0 TMusicControl_PlayFile }
procedure TMusicControl.PlayFile(const FileName: WideString);
begin
  if not MusicEnabled then Exit;
  if FileName = '' then Exit;
  ControlLock.Enter;
  try
    if Queued.IsRunning then
    begin
      Queued.RequestStop;
      SetEvent(Queued.StartPlaybackEvent);
      Queued.WaitForIdle(INFINITE);
    end;
    Queued.LoadFile(FileName, True);
    if Current.IsRunning then Current.RequestStop
    else SetEvent(CompletionEvent);
  finally
    ControlLock.Leave;
  end;
end;
{ @end $4C59F0 }

{ @routine $4C5AC4 TMusicControl_PlayCategory }
procedure TMusicControl.PlayCategory(const Category: WideString);
var
  Attempts: Integer;
  Chosen: WideString;
begin
  if not MusicEnabled then Exit;
  ControlLock.Enter;
  try
    if CategoryOverride = '' then
    begin
      Chosen := ChooseMusicFile(Category, Current.GetFileName);
      if (Chosen <> '') and (Chosen = CurrentFileName) then
        Chosen := ChooseMusicFile('All', Current.GetFileName);
    end
    else
    begin
      Attempts := 0;
      repeat
        Chosen := ChooseMusicFile(CategoryOverride, Current.GetFileName);
        Inc(Attempts);
        if Attempts > 20 then Break;
      until (Chosen = '') or (Chosen <> CurrentFileName);
    end;
    if Chosen <> '' then PlayFile(Chosen);
  finally
    ControlLock.Leave;
  end;
end;
{ @end $4C5AC4 }

{ @routine $4C5C24 TMusicControl_RequestFadeOut }
procedure TMusicControl.RequestFadeOut;
begin
  if MusicEnabled and Current.IsRunning then Current.RequestStop;
end;
{ @end $4C5C24 }

{ @routine $4C5C48 TMusicControl_StopImmediately }
procedure TMusicControl.StopImmediately;
begin
  if not MusicEnabled or not Current.IsRunning then Exit;
  Current.RequestStop;
  Current.ImmediateStop := True;
end;
{ @end $4C5C48 }

{ @routine $4C5C74 TMusicControl_HasSelectedMusic }
function TMusicControl.HasSelectedMusic: Boolean;
begin
  ControlLock.Enter;
  try
    Result := (Current.GetFileName <> '') or (Queued.GetFileName <> '');
  finally
    ControlLock.Leave;
  end;
end;
{ @end $4C5C74 }

{ @routine $4C5D34 TMusicControl_IsPlaying }
function TMusicControl.IsPlaying: Boolean;
begin
  ControlLock.Enter;
  try
    Result := ((Current <> nil) and (Current.Buffer <> nil) and Current.Buffer.IsPlaying) or
      ((Queued <> nil) and (Queued.Buffer <> nil) and Queued.Buffer.IsPlaying);
  finally
    ControlLock.Leave;
  end;
end;
{ @end $4C5D34 }

{ @routine $4C5DC4 ChooseMusicFile }
function ChooseMusicFile(const Category, CurrentFile: WideString): WideString;
var
  Block: TBlockParEC;
  Count, Index, Weight: Integer;
begin
  try
    Block := MainDataConfig.GetBlockByPath('Music.' + Category);
    Count := Block.GetParamCount;
    for Index := 0 to Count - 1 do
      if (Block.GetParamValue(Index) <> '') and
        (TrimWideString(LowerCaseWideString(Block.GetParamValue(Index))) = CurrentFile) then
      begin
        Result := '';
        Exit;
      end;
    Weight := 0;
    for Index := 0 to Count - 1 do
      if Block.GetParamValue(Index) <> '' then
        Inc(Weight, ExtractDigitsToIntW(Block.GetParamName(Index)));
    Weight := Random(Weight);
    for Index := 0 to Count - 1 do
      if Block.GetParamValue(Index) <> '' then
      begin
        Dec(Weight, ExtractDigitsToIntW(Block.GetParamName(Index)));
        if Weight < 0 then
        begin
          Result := TrimWideString(LowerCaseWideString(Block.GetParamValue(Index)));
          AppendLogLineThreadSafe(Result);
          Exit;
        end;
      end;
  except
    Result := '';
  end;
end;
{ @end $4C5DC4 }

end.
