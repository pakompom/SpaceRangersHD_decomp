unit EC_CacheRotateBuf;

interface

uses Classes, EC_Cache;

type
  TCRotateBufControlEC = class;
  TCRotateBufEC = class;

  TCRotateBufControlEC = class(TCacheControlEC) // @size 0x18
  public
    procedure QueueLoadIfMissing(PendingLoads: TList); override; // @addr 0x0047B420
    function CreateData: TCacheDataEC; override; // @addr 0x0047B48C
    function AcquireData: TCacheDataEC; override; // @addr 0x0047B4BC
  end;

  TCRotateBufEC = class(TCacheDataEC) // @size 0x24
  public
    Buffer: Pointer; // @offset 0x20
    procedure LoadFromKey(const Key: WideString); override; // @addr 0x0047B538 @note "Key contains width,height,source width,source height,center X,center Y as comma-delimited integers."
    constructor Create; // @addr 0x0047B4C4
    destructor Destroy; override; // @addr 0x0047B500
  end;

function AcquireOrCreateRotateBuf(Control: TCacheControlEC): TCRotateBufEC; // @addr 0x0047B49C

implementation

uses SysUtils, EC_Str, GR_Main, GR_GraphBuf;

{ @routine $47B420 TCRotateBufControlEC_QueueLoadIfMissing }
procedure TCRotateBufControlEC.QueueLoadIfMissing(PendingLoads: TList);
var Control: TCRotateBufControlEC;
begin
  if RetainCount > 0 then Exit;
  if BoundData <> nil then Exit;
  if HasEmptyCacheKey then Exit;
  if GlobalCache.FindDataByKeyAndClass(CacheKey, TCRotateBufEC) <> nil then Exit;
  Control := TCRotateBufControlEC.Create;
  GlobalCache.ResetControl(Control);
  Control.SetCacheKey(CacheKey);
  PendingLoads.Add(Control);
end;
{ @end $47B420 }

{ @routine $47B48C TCRotateBufControlEC_CreateData }
function TCRotateBufControlEC.CreateData: TCacheDataEC;
begin
  Result := TCRotateBufEC.Create;
end;
{ @end $47B48C }

{ @routine $47B49C AcquireOrCreateRotateBuf }
function AcquireOrCreateRotateBuf(Control: TCacheControlEC): TCRotateBufEC;
begin
  Result := Control.AcquireDataFromDirectKey(TCRotateBufEC) as TCRotateBufEC;
end;
{ @end $47B49C }

{ @routine $47B4BC TCRotateBufControlEC_AcquireData }
function TCRotateBufControlEC.AcquireData: TCacheDataEC;
begin
  Result := AcquireOrCreateRotateBuf(Self);
end;
{ @end $47B4BC }

{ @routine $47B4C4 TCRotateBufEC_Create }
constructor TCRotateBufEC.Create;
begin
  inherited Create;
  Buffer := nil;
end;
{ @end $47B4C4 }

{ @routine $47B500 TCRotateBufEC_Destroy }
destructor TCRotateBufEC.Destroy;
begin
  if Buffer <> nil then
  begin
    Ex_OKGR_RotateBuf_Free(Buffer);
    Buffer := nil;
  end;
  inherited Destroy;
end;
{ @end $47B500 }

{ @routine $47B538 TCRotateBufEC_LoadFromKey }
procedure TCRotateBufEC.LoadFromKey(const Key: WideString);
begin
  if CountDelimitedPartsW(Key, ',') <> 6 then
    raise Exception.Create('TCRotateBufEC.Load. Error create rotate buf.');
  Buffer := Ex_OKGR_RotateBuf_Build(
    StrToInt(ExtractDelimitedPartW(Key, 0, ',')),
    StrToInt(ExtractDelimitedPartW(Key, 1, ',')),
    StrToInt(ExtractDelimitedPartW(Key, 2, ',')),
    StrToInt(ExtractDelimitedPartW(Key, 3, ',')),
    StrToInt(ExtractDelimitedPartW(Key, 4, ',')),
    StrToInt(ExtractDelimitedPartW(Key, 5, ',')));
  if Buffer = nil then
    raise Exception.Create('TCRotateBufEC.Load. Error create rotate buf.');
end;
{ @end $47B538 }

end.
