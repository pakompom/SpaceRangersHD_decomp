unit EC_CachePalBitmap;

interface

uses EC_Buf, GR_GraphBufPal, EC_Cache, Classes;

type
  TCPalBitmapControlEC = class;
  TCPalBitmapEC = class;

  TCPalBitmapControlEC = class(TCacheControlEC) // @size 0x18
  public
    procedure QueueLoadIfMissing(PendingLoads: TList); override; // @addr 0x0047B1FC
    function CreateData: TCacheDataEC; override; // @addr 0x0047B268
    function AcquireData: TCacheDataEC; override; // @addr 0x0047B298
  end;

  TCPalBitmapEC = class(TCacheDataEC) // @size 0x24
  public
    Bitmap: TGraphBufPalGR; // @offset 0x20
    procedure LoadFromConfigBuffer(SourceBuffer: TBufEC; const LoadOption: WideString); override; // @addr 0x0047B31C
    constructor Create; // @addr 0x0047B2A0
    destructor Destroy; override; // @addr 0x0047B2E4
  end;

function AcquireOrCreatePalBitmap(Control: TCacheControlEC): TCPalBitmapEC; // @addr 0x0047B278

implementation

uses GR_Main;

{ @routine $47B1FC TCPalBitmapControlEC_QueueLoadIfMissing }
procedure TCPalBitmapControlEC.QueueLoadIfMissing(PendingLoads: TList);
var Control: TCPalBitmapControlEC;
begin
  if RetainCount > 0 then Exit;
  if BoundData <> nil then Exit;
  if HasEmptyCacheKey then Exit;
  if GlobalCache.FindDataByKeyAndClass(CacheKey, TCPalBitmapEC) <> nil then Exit;
  Control := TCPalBitmapControlEC.Create;
  GlobalCache.ResetControl(Control);
  Control.SetCacheKey(CacheKey);
  PendingLoads.Add(Control);
end;
{ @end $47B1FC }

{ @routine $47B268 TCPalBitmapControlEC_CreateData }
function TCPalBitmapControlEC.CreateData: TCacheDataEC;
begin
  Result := TCPalBitmapEC.Create;
end;
{ @end $47B268 }

{ @routine $47B278 AcquireOrCreatePalBitmap }
function AcquireOrCreatePalBitmap(Control: TCacheControlEC): TCPalBitmapEC;
begin
  Result := Control.AcquireDataFromConfig(TCPalBitmapEC) as TCPalBitmapEC;
end;
{ @end $47B278 }

{ @routine $47B298 TCPalBitmapControlEC_AcquireData }
function TCPalBitmapControlEC.AcquireData: TCacheDataEC;
begin
  Result := AcquireOrCreatePalBitmap(Self);
end;
{ @end $47B298 }

{ @routine $47B2A0 TCPalBitmapEC_Create }
constructor TCPalBitmapEC.Create;
begin
  inherited Create;
  Bitmap := TGraphBufPalGR.Create;
end;
{ @end $47B2A0 }

{ @routine $47B2E4 TCPalBitmapEC_Destroy }
destructor TCPalBitmapEC.Destroy;
begin
  if Bitmap <> nil then
  begin
    Bitmap.Free;
    Bitmap := nil;
  end;
  inherited Destroy;
end;
{ @end $47B2E4 }

{ @routine $47B31C TCPalBitmapEC_LoadFromConfigBuffer }
procedure TCPalBitmapEC.LoadFromConfigBuffer(SourceBuffer: TBufEC; const LoadOption: WideString);
begin
  Bitmap.LoadImage(SourceBuffer);
  ResidentBytes := Bitmap.PitchBytes * Bitmap.Height + Bitmap.PaletteCount * SizeOf(Bitmap.Palette^);
end;
{ @end $47B31C }

end.
