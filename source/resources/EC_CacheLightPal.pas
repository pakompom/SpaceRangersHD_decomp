unit EC_CacheLightPal;

interface

uses Windows, Classes, EC_Buf, EC_Cache;

type
  TCLightPalControlEC = class;
  TCLightPalEC = class;

  TCLightPalControlEC = class(TCacheControlEC) // @size 0x18
  public
    procedure QueueLoadIfMissing(PendingLoads: TList); override; // @addr 0x0047BB64
    function CreateData: TCacheDataEC; override; // @addr 0x0047BBD0
    function AcquireData: TCacheDataEC; override; // @addr 0x0047BC00
  end;

  TCLightPalEC = class(TCacheDataEC) // @size 0x24
  public
    PaletteData: PWord; // @offset 0x20
    procedure LoadFromConfigBuffer(SourceBuffer: TBufEC; const LoadOption: WideString); override; // @addr 0x0047BE30
    constructor Create; // @addr 0x0047BDBC
    destructor Destroy; override; // @addr 0x0047BDF8
  end;

function AcquireOrCreateLightPalette(Control: TCacheControlEC): TCLightPalEC; // @addr 0x0047BBE0
procedure GetLightPaletteMaskInfo(Mask: Cardinal; Shift: PCardinal; BitCount: PCardinal; LevelCount: PCardinal); // @addr $47BC08
function BuildLightPalette(Palette: PCardinal; ColorCount: Integer; RedMask: Cardinal; GreenMask: Cardinal; BlueMask: Cardinal): PWord; // @addr $47BC48 @note "Returns 64 packed 16-bit brightness levels per source color."
procedure FreeLightPalette(Palette: PWord); // @addr $47BDB0

implementation

uses GR_Main, GR_GraphBufPal, EC_Mem, SysUtils;

{ @routine $47BB64 TCLightPalControlEC_QueueLoadIfMissing }
procedure TCLightPalControlEC.QueueLoadIfMissing(PendingLoads: TList);
var Control: TCLightPalControlEC;
begin
  if RetainCount > 0 then Exit;
  if BoundData <> nil then Exit;
  if HasEmptyCacheKey then Exit;
  if GlobalCache.FindDataByKeyAndClass(CacheKey, TCLightPalEC) <> nil then Exit;
  Control := TCLightPalControlEC.Create;
  GlobalCache.ResetControl(Control);
  Control.SetCacheKey(CacheKey);
  PendingLoads.Add(Control);
end;
{ @end $47BB64 }

{ @routine $47BBD0 TCLightPalControlEC_CreateData }
function TCLightPalControlEC.CreateData: TCacheDataEC;
begin
  Result := TCLightPalEC.Create;
end;
{ @end $47BBD0 }

{ @routine $47BBE0 AcquireOrCreateLightPalette }
function AcquireOrCreateLightPalette(Control: TCacheControlEC): TCLightPalEC;
begin
  Result := Control.AcquireDataFromConfig(TCLightPalEC) as TCLightPalEC;
end;
{ @end $47BBE0 }

{ @routine $47BC00 TCLightPalControlEC_AcquireData }
function TCLightPalControlEC.AcquireData: TCacheDataEC;
begin
  Result := AcquireOrCreateLightPalette(Self);
end;
{ @end $47BC00 }

{ @routine $47BC08 GetLightPaletteMaskInfo }
procedure GetLightPaletteMaskInfo(Mask: Cardinal; Shift, BitCount, LevelCount: PCardinal);
begin
  Shift^ := 0; BitCount^ := 0; LevelCount^ := 0;
  if Mask = 0 then Exit;
  while Mask and 1 = 0 do
  begin
    Inc(Shift^); Mask := Mask shr 1;
  end;
  while Mask and 1 <> 0 do
  begin
    Inc(BitCount^); Mask := Mask shr 1;
  end;
  LevelCount^ := 1 shl BitCount^;
end;
{ @end $47BC08 }

{ @routine $47BC48 BuildLightPalette }
function BuildLightPalette(Palette: PCardinal; ColorCount: Integer; RedMask, GreenMask, BlueMask: Cardinal): PWord;
const
  BrightnessBits = 6;
  BrightnessLevels = 1 shl BrightnessBits;
var RShift, RBits, RLevels, RDiscard, GShift, GBits, GLevels, GDiscard, BShift, BBits, BLevels, BDiscard: Cardinal;
  First, Dest: PWord;
  Red, Green, Blue: Double;
  ColorIndex, Brightness: Integer;
  R, G, B: Cardinal;
  Factor: Double;
begin
  GetLightPaletteMaskInfo(RedMask, @RShift, @RBits, @RLevels); RDiscard := 8 - RBits;
  GetLightPaletteMaskInfo(GreenMask, @GShift, @GBits, @GLevels); GDiscard := 8 - GBits;
  GetLightPaletteMaskInfo(BlueMask, @BShift, @BBits, @BLevels); BDiscard := 8 - BBits;
  First := AllocEC((ColorCount shl BrightnessBits) * SizeOf(First^));
  Dest := First;
  for ColorIndex := 0 to ColorCount - 1 do
  begin
    Red := Palette^ and $FF;
    Green := (Palette^ shr 8) and $FF;
    Blue := (Palette^ shr 16) and $FF;
    Brightness := 0;
    repeat
      Factor := Brightness / (BrightnessLevels - 1);
      R := Trunc(Red * Factor); G := Trunc(Green * Factor); B := Trunc(Blue * Factor);
      Dest^ := (Word(R shr RDiscard) shl RShift) or (Word(G shr GDiscard) shl GShift) or (Word(B shr BDiscard) shl BShift);
      Inc(Dest);
      Inc(Brightness);
    until Brightness = BrightnessLevels;
    Palette := PCardinal(PAnsiChar(Palette) + SizeOf(Cardinal));
  end;
  Result := First;
end;
{ @end $47BC48 }

{ @routine $47BDB0 FreeLightPalette }
procedure FreeLightPalette(Palette: PWord);
begin
  if Palette <> nil then FreeEC(Palette);
end;
{ @end $47BDB0 }

{ @routine $47BDBC TCLightPalEC_Create }
constructor TCLightPalEC.Create;
begin
  inherited Create;
  PaletteData := nil;
end;
{ @end $47BDBC }

{ @routine $47BDF8 TCLightPalEC_Destroy }
destructor TCLightPalEC.Destroy;
begin
  if PaletteData <> nil then
  begin
    FreeLightPalette(PaletteData);
    PaletteData := nil;
  end;
  inherited Destroy;
end;
{ @end $47BDF8 }

{ @routine $47BE30 TCLightPalEC_LoadFromConfigBuffer }
procedure TCLightPalEC.LoadFromConfigBuffer(SourceBuffer: TBufEC; const LoadOption: WideString);
var Bitmap: TGraphBufPalGR;
begin
  Bitmap := nil;
  try
    Bitmap := TGraphBufPalGR.Create;
    Bitmap.LoadImage(SourceBuffer);
    if (Bitmap.PaletteCount < 1) or (Bitmap.PaletteCount > 256) or (Bitmap.Palette = nil) then
      raise Exception.Create('TCLightPalEC.Load. In error create light palette. ');
    PaletteData := BuildLightPalette(PCardinal(Bitmap.Palette), Bitmap.PaletteCount, CurrentPixelFormat.RedMask, CurrentPixelFormat.GreenMask, CurrentPixelFormat.BlueMask);
    if PaletteData = nil then
      raise Exception.Create('TCLightPalEC.Load. Out error create light palette.');
  finally
    if Bitmap <> nil then Bitmap.Free;
  end;
end;
{ @end $47BE30 }

end.
