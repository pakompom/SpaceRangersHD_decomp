unit EC_CacheTBitmap;

interface

uses Types, Classes, EC_Buf, EC_Cache;

type
  TCTBitmapControlEC = class;
  TCTBitmapEC = class;

  TCTBitmapControlEC = class(TCacheControlEC) // @size 0x18
  public
    procedure QueueLoadIfMissing(PendingLoads: TList); override; // @addr 0x0047C060
    function CreateData: TCacheDataEC; override; // @addr 0x0047C0CC
    function AcquireData: TCacheDataEC; override; // @addr 0x0047C0FC
  end;
  TCTBitmapEC = class(TCacheDataEC) // @size 0x2C
  public
    TransBuffer: Pointer; // @offset 0x20
    PixelSize: TPoint; // @offset $24  Native controls copy these dimensions as one point.
    procedure LoadFromConfigBuffer(SourceBuffer: TBufEC; const LoadOption: WideString); override; // @addr 0x0047C174 @note "Applies LoadOption image operations before building the transparent buffer."
    constructor Create; // @addr 0x0047C104
    destructor Destroy; override; // @addr 0x0047C13C
  end;

function AcquireCachedTransBitmap(Control: TCacheControlEC): TCTBitmapEC; // @addr 0x0047C0DC

implementation

uses SysUtils, EC_Str, GR_Main, GR_GraphBuf;

{ @routine $47C060 TCTBitmapControlEC_QueueLoadIfMissing }
procedure TCTBitmapControlEC.QueueLoadIfMissing(PendingLoads: TList);
var Control: TCTBitmapControlEC;
begin
  if RetainCount > 0 then Exit;
  if BoundData <> nil then Exit;
  if HasEmptyCacheKey then Exit;
  if GlobalCache.FindDataByKeyAndClass(CacheKey, TCTBitmapEC) <> nil then Exit;
  Control := TCTBitmapControlEC.Create;
  GlobalCache.ResetControl(Control);
  Control.SetCacheKey(CacheKey);
  PendingLoads.Add(Control);
end;
{ @end $47C060 }

{ @routine $47C0CC TCTBitmapControlEC_CreateData }
function TCTBitmapControlEC.CreateData: TCacheDataEC;
begin
  Result := TCTBitmapEC.Create;
end;
{ @end $47C0CC }

{ @routine $47C0DC AcquireCachedTransBitmap }
function AcquireCachedTransBitmap(Control: TCacheControlEC): TCTBitmapEC;
begin
  Result := Control.AcquireDataFromConfig(TCTBitmapEC) as TCTBitmapEC;
end;
{ @end $47C0DC }

{ @routine $47C0FC TCTBitmapControlEC_AcquireData }
function TCTBitmapControlEC.AcquireData: TCacheDataEC;
begin
  Result := AcquireCachedTransBitmap(Self);
end;
{ @end $47C0FC }

{ @routine $47C104 TCTBitmapEC_Create }
constructor TCTBitmapEC.Create;
begin
  inherited Create;
end;
{ @end $47C104 }

{ @routine $47C13C TCTBitmapEC_Destroy }
destructor TCTBitmapEC.Destroy;
begin
  if TransBuffer <> nil then
  begin
    FreeMem(TransBuffer);
    TransBuffer := nil;
  end;
  inherited Destroy;
end;
{ @end $47C13C }

{ @routine $47C174 TCTBitmapEC_LoadFromConfigBuffer }
procedure TCTBitmapEC.LoadFromConfigBuffer(SourceBuffer: TBufEC; const LoadOption: WideString);
var Bitmap: TGraphBufGR; ByteCount: Cardinal;
begin
  Bitmap := TGraphBufGR.Create(False);
  Bitmap.LoadImage(SourceBuffer);
  Bitmap.ApplyOperations(LoadOption);
  ByteCount := Ex_OKGR_TransBuf_Build_WORD(Bitmap.GetPixels, Bitmap.PitchBytes, Bitmap.Width, Bitmap.Height, nil, 0);
  if ByteCount < 1 then raise Exception.Create('TCTBitmapEC.Load. Error load file.');
  GetMem(TransBuffer, ByteCount);
  Ex_OKGR_TransBuf_Build_WORD(Bitmap.GetPixels, Bitmap.PitchBytes, Bitmap.Width, Bitmap.Height, TransBuffer, 0);
  ResidentBytes := ByteCount;
  PixelSize.X := Bitmap.Width;
  PixelSize.Y := Bitmap.Height;
  Bitmap.Free;
end;
{ @end $47C174 }

end.
