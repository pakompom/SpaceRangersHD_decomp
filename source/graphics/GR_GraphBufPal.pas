unit GR_GraphBufPal;

interface

uses EC_OKGF, EC_Buf, EC_Struct, GR_GraphBuf;

type
  TGraphBufPalGR = class(TObjectEx) // @size 0x20
  public
    Width: Integer; // @offset 0x04
    Height: Integer; // @offset 0x08
    PitchBytes: Integer; // @offset 0x0C
    BytesPerPixel: Integer; // @offset 0x10
    Pixels: Pointer; // @offset 0x14
    PaletteCount: Integer; // @offset 0x18
    Palette: PColorRGBA; // @offset 0x1C

    constructor Create; // @addr 0x007A2100
    destructor Destroy; override; // @addr 0x007A2138
    procedure Clear; // @addr 0x007A2164
    procedure AllocateTight(AWidth: Integer; AHeight: Integer; APaletteCount: Integer); // @addr 0x007A21A0 @note "Discards existing pixels and palette; uses one byte per pixel with no row padding."
    procedure AllocateBuffer(AWidth: Integer; AHeight: Integer; APaletteCount: Integer; APitchBytes: Integer); // @addr 0x007A21EC @note "Discards existing pixels and palette; rounds pitch up to a multiple of four."
    function GetPaletteColor(Index: Integer): TColorRGBA; // @addr 0x007A2290 @note "Index is unchecked."
    procedure SetPalette(Source: PColorRGBA; Count: Integer); // @addr $7A22B8
    function GetPixelIndex(X: Integer; Y: Integer): Byte; // @addr 0x007A22F4 @note "Coordinates are unchecked."
    procedure LoadImage(Buffer: TBufEC); // @addr 0x007A2304 @note "Decodes the entire payload, ignoring Position; retains the codec's one- or two-byte indexed pixel width. Failures raise."
    procedure ClearPixels; // @addr $7A23CC
    procedure FillPixels(Value: Byte); // @addr 0x007A23E0 @note "Includes row padding."
  end;

implementation

uses EC_Mem, GR_Main, SysUtils, Windows;

{ @routine $7A2100 TGraphBufPalGR_Create }
constructor TGraphBufPalGR.Create;
begin
  inherited Create;
end;
{ @end $7A2100 }

{ @routine $7A2138 TGraphBufPalGR_Destroy }
destructor TGraphBufPalGR.Destroy;
begin
  Clear;
  inherited Destroy;
end;
{ @end $7A2138 }

{ @routine $7A2164 TGraphBufPalGR_Clear }
procedure TGraphBufPalGR.Clear;
begin
  if Pixels <> nil then begin FreeEC(Pixels); Pixels := nil; end;
  Width := 0; Height := 0; PitchBytes := 0;
  if Palette <> nil then begin FreeEC(Palette); Palette := nil; end;
  PaletteCount := 0;
end;
{ @end $7A2164 }

{ @routine $7A21A0 TGraphBufPalGR_AllocateTight }
procedure TGraphBufPalGR.AllocateTight(AWidth, AHeight, APaletteCount: Integer);
begin
  Clear;
  Width := AWidth; Height := AHeight; PitchBytes := AWidth;
  PaletteCount := APaletteCount;
  Pixels := AllocEC(PitchBytes * Height);
  Palette := AllocEC(APaletteCount * SizeOf(Palette^));
end;
{ @end $7A21A0 }

{ @routine $7A21EC TGraphBufPalGR_AllocateBuffer }
procedure TGraphBufPalGR.AllocateBuffer(AWidth, AHeight, APaletteCount, APitchBytes: Integer);
begin
  Clear;
  Width := AWidth; Height := AHeight; PitchBytes := APitchBytes;
  if PitchBytes and 3 <> 0 then PitchBytes := PitchBytes + 4 - (PitchBytes and 3);
  PaletteCount := APaletteCount;
  Pixels := AllocEC(PitchBytes * Height);
  Palette := AllocEC(APaletteCount * SizeOf(Palette^));
  if (PitchBytes and 3 <> 0) or (Cardinal(Pixels) and 3 <> 0) then
    raise Exception.Create('TGraphBufPalGR.CreateN');
end;
{ @end $7A21EC }

{ @routine $7A2290 TGraphBufPalGR_GetPaletteColor }
function TGraphBufPalGR.GetPaletteColor(Index: Integer): TColorRGBA;
begin
  Result := PColorRGBA(AddPointerOffset(Palette, Index * SizeOf(TColorRGBA)))^;
end;
{ @end $7A2290 }

{ @routine $7A22B8 TGraphBufPalGR_SetPalette }
procedure TGraphBufPalGR.SetPalette(Source: PColorRGBA; Count: Integer);
begin
  if PaletteCount <> Count then
  begin
    PaletteCount := Count;
    Palette := ReAllocREC(Palette, PaletteCount * SizeOf(Palette^));
  end;
  CopyMemory(Palette, Source, Count * SizeOf(Source^));
end;
{ @end $7A22B8 }

{ @routine $7A22F4 TGraphBufPalGR_GetPixelIndex }
function TGraphBufPalGR.GetPixelIndex(X, Y: Integer): Byte;
var Data: PByteArray;
begin
  Data := Pixels;
  Result := Data^[Y * PitchBytes + X];
end;
{ @end $7A22F4 }

{ @routine $7A2304 TGraphBufPalGR_LoadImage }
procedure TGraphBufPalGR.LoadImage(Buffer: TBufEC);
var Context: POkgfReadContext;
begin
  Clear;
  Context := BeginIndexedImageRead(Buffer.Data, Buffer.DataSize, Width, Height, PaletteCount, BytesPerPixel);
  if Context = nil then raise Exception.Create('TGraphBufPalGR.LoadFromFile. Error load file');
  AllocateBuffer(Width, Height, PaletteCount, Width * BytesPerPixel);
  Context := Pointer(ReadIndexedImagePixels(Context, Pixels, PitchBytes, Palette));
  if Context = nil then raise Exception.Create('TGraphBufPalGR.LoadFromFile. Error load file');
end;
{ @end $7A2304 }

{ @routine $7A23CC TGraphBufPalGR_ClearPixels }
procedure TGraphBufPalGR.ClearPixels;
begin
  FillChar(Pixels^, PitchBytes * Height, 0);
end;
{ @end $7A23CC }

{ @routine $7A23E0 TGraphBufPalGR_FillPixels }
procedure TGraphBufPalGR.FillPixels(Value: Byte);
begin
  FillMemory(Pixels, PitchBytes * Height, Value);
end;
{ @end $7A23E0 }

end.
