unit EC_CacheBitmap;

interface

uses Classes, EC_Buf, EC_Cache, GR_GraphBuf;

const
  // Cache paths pass the option after '?' to LoadFromConfigBuffer.
  RgbaImagePathSuffix = '?RGBA';

type
  TCBitmapControlEC = class;
  TCBitmapEC = class;

  TCBitmapControlEC = class(TCacheControlEC) // @size 0x18
  public
    procedure QueueLoadIfMissing(PendingLoads: TList); override; // @addr 0x0047C31C
    function CreateData: TCacheDataEC; override; // @addr 0x0047C388
    function AcquireData: TCacheDataEC; override; // @addr 0x0047C3B8
  end;

  TCBitmapEC = class(TCacheDataEC) // @size 0x24
  public
    Bitmap: TGraphBufGR; // @offset 0x20
    procedure LoadFromConfigBuffer(SourceBuffer: TBufEC; const LoadOption: WideString); override; // @addr 0x0047C440 @note "LoadOption accepts RGBA, Gray and RGB; other values select default decoding."
    constructor Create; // @addr 0x0047C3C0
    destructor Destroy; override; // @addr 0x0047C408
  end;

function AcquireOrCreateBitmap(Control: TCacheControlEC): TCBitmapEC; // @addr 0x0047C398

implementation

uses GR_Main;

{ @routine $47C31C TCBitmapControlEC_QueueLoadIfMissing }
procedure TCBitmapControlEC.QueueLoadIfMissing(PendingLoads: TList);
var Control: TCBitmapControlEC;
begin
  if RetainCount > 0 then Exit;
  if BoundData <> nil then Exit;
  if HasEmptyCacheKey then Exit;
  if GlobalCache.FindDataByKeyAndClass(CacheKey, TCBitmapEC) <> nil then Exit;
  Control := TCBitmapControlEC.Create;
  GlobalCache.ResetControl(Control);
  Control.SetCacheKey(CacheKey);
  PendingLoads.Add(Control);
end;
{ @end $47C31C }

{ @routine $47C388 TCBitmapControlEC_CreateData }
function TCBitmapControlEC.CreateData: TCacheDataEC;
begin
  Result := TCBitmapEC.Create;
end;
{ @end $47C388 }

{ @routine $47C398 AcquireOrCreateBitmap }
function AcquireOrCreateBitmap(Control: TCacheControlEC): TCBitmapEC;
begin
  Result := Control.AcquireDataFromConfig(TCBitmapEC) as TCBitmapEC;
end;
{ @end $47C398 }

{ @routine $47C3B8 TCBitmapControlEC_AcquireData }
function TCBitmapControlEC.AcquireData: TCacheDataEC;
begin
  Result := AcquireOrCreateBitmap(Self);
end;
{ @end $47C3B8 }

{ @routine $47C3C0 TCBitmapEC_Create }
constructor TCBitmapEC.Create;
begin
  inherited Create;
  Bitmap := TGraphBufGR.Create(False);
end;
{ @end $47C3C0 }

{ @routine $47C408 TCBitmapEC_Destroy }
destructor TCBitmapEC.Destroy;
begin
  if Bitmap <> nil then
  begin
    Bitmap.Free;
    Bitmap := nil;
  end;
  inherited Destroy;
end;
{ @end $47C408 }

{ @routine $47C440 TCBitmapEC_LoadFromConfigBuffer }
procedure TCBitmapEC.LoadFromConfigBuffer(SourceBuffer: TBufEC; const LoadOption: WideString);
begin
  if LoadOption = 'RGBA' then Bitmap.LoadImageRgba(SourceBuffer)
  else if LoadOption = 'Gray' then Bitmap.LoadImageGrayscale(SourceBuffer)
  else if LoadOption = 'RGB' then Bitmap.LoadImageRgb(SourceBuffer)
  else Bitmap.LoadImage(SourceBuffer);
  ResidentBytes := Bitmap.PitchBytes * Bitmap.Height;
end;
{ @end $47C440 }

end.
