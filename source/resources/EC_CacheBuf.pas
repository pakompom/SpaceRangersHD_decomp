unit EC_CacheBuf;

interface

uses Classes, EC_Buf, EC_Cache;

type
  TCBufControlEC = class;
  TCBufEC = class;

  TCBufControlEC = class(TCacheControlEC) // @size 0x18
  public
    procedure QueueLoadIfMissing(PendingLoads: TList); override; // @addr 0x004D7684
    function CreateData: TCacheDataEC; override; // @addr 0x004D76F0
    function AcquireData: TCacheDataEC; override; // @addr 0x004D772C
  end;

  TCBufEC = class(TCacheDataEC) // @size 0x24
  public
    Buffer: TBufEC; // @offset 0x20
    procedure LoadFromConfigBuffer(SourceBuffer: TBufEC; const LoadOption: WideString); override; // @addr 0x004D77A4 @note "Ignores LoadOption; ResidentBytes is not updated."
    constructor Create; // @addr 0x004D7734
    destructor Destroy; override; // @addr 0x004D776C
  end;

function AcquireOrCreateBuffer(Control: TCacheControlEC): TCBufEC; // @addr 0x004D7700 @note "Rewinds the shared buffer."

implementation

uses GR_Main;

{ @routine $4D7684 TCBufControlEC_QueueLoadIfMissing }
procedure TCBufControlEC.QueueLoadIfMissing(PendingLoads: TList);
var
  Control: TCBufControlEC;
begin
  if RetainCount > 0 then Exit;
  if BoundData <> nil then Exit;
  if HasEmptyCacheKey then Exit;
  if GlobalCache.FindDataByKeyAndClass(CacheKey, TCBufEC) <> nil then Exit;
  Control := TCBufControlEC.Create;
  GlobalCache.ResetControl(Control);
  Control.SetCacheKey(CacheKey);
  PendingLoads.Add(Control);
end;
{ @end $4D7684 }

{ @routine $4D76F0 TCBufControlEC_CreateData }
function TCBufControlEC.CreateData: TCacheDataEC;
begin
  Result := TCBufEC.Create;
end;
{ @end $4D76F0 }

{ @routine $4D7700 AcquireOrCreateBuffer }
function AcquireOrCreateBuffer(Control: TCacheControlEC): TCBufEC;
begin
  Result := Control.AcquireDataFromConfig(TCBufEC) as TCBufEC;
  Result.Buffer.SetPosition(0);
end;
{ @end $4D7700 }

{ @routine $4D772C TCBufControlEC_AcquireData }
function TCBufControlEC.AcquireData: TCacheDataEC;
begin
  Result := AcquireOrCreateBuffer(Self);
end;
{ @end $4D772C }

{ @routine $4D7734 TCBufEC_Create }
constructor TCBufEC.Create;
begin
  inherited Create;
end;
{ @end $4D7734 }

{ @routine $4D776C TCBufEC_Destroy }
destructor TCBufEC.Destroy;
begin
  if Buffer <> nil then
  begin
    Buffer.Free;
    Buffer := nil;
  end;
  inherited Destroy;
end;
{ @end $4D776C }

{ @routine $4D77A4 TCBufEC_LoadFromConfigBuffer }
procedure TCBufEC.LoadFromConfigBuffer(SourceBuffer: TBufEC; const LoadOption: WideString);
begin
  Buffer := TBufEC.Create;
  Buffer.AddBytes(SourceBuffer.Data, SourceBuffer.DataSize);
end;
{ @end $4D77A4 }

end.
