unit GR_GraphBuf;

interface

uses jpeg, EC_Buf, EC_Struct, Direct3D9, Types;

type
  PColorRGBA = ^TColorRGBA;
  PColorBGRA = ^TColorBGRA;
  PColorRGB = ^TColorRGB;
  PColorRGBAArray = ^TColorRGBAArray;
  TPixelFormatGR = class(TObject) // @size 0x4C
  public
    RedMask: Cardinal; // @offset 0x04
    GreenMask: Cardinal; // @offset 0x08
    BlueMask: Cardinal; // @offset 0x0C
    AlphaMask: Cardinal; // @offset 0x10
    RedShift: Cardinal; // @offset 0x14
    GreenShift: Cardinal; // @offset 0x18
    BlueShift: Cardinal; // @offset 0x1C
    AlphaShift: Cardinal; // @offset 0x20
    RedLevels: Cardinal; // @offset 0x24
    GreenLevels: Cardinal; // @offset 0x28
    BlueLevels: Cardinal; // @offset 0x2C
    AlphaLevels: Cardinal; // @offset 0x30
    RedBits: Cardinal; // @offset 0x34
    GreenBits: Cardinal; // @offset 0x38
    BlueBits: Cardinal; // @offset 0x3C
    AlphaBits: Cardinal; // @offset 0x40
    BytesPerPixel: Integer; // @offset 0x44
    TotalChannelBits: Cardinal; // @offset 0x48
    procedure RebuildChannelMetrics; // @addr 0x007B9078 @note "Ignores disjoint bits after each mask's first contiguous run; BytesPerPixel is unchanged."
    function PackRgbBytes(Red: Byte; Green: Byte; Blue: Byte): Cardinal; // @addr 0x007B9174
    function PackRgb(Red: Integer; Green: Integer; Blue: Integer): Cardinal; // @addr 0x007B91D4
    function PackNormalizedRgb(Red: Double; Green: Double; Blue: Double): Cardinal; // @addr 0x007B9228 @note "Does not clamp inputs or include alpha."
    function InterpolateRgb(First: Cardinal; Second: Cardinal; Amount: Single): Cardinal; // @addr $7B9298
    function UnpackRed(Color: Cardinal): Byte; // @addr $7B936C
    function UnpackGreen(Color: Cardinal): Byte; // @addr $7B9380
    function UnpackBlue(Color: Cardinal): Byte; // @addr $7B9394
  end;

  TColorRGB = packed record // @size $03
    R: Byte; // @offset $00
    G: Byte; // @offset $01
    B: Byte; // @offset $02
  end;
  TColorRGBA = packed record // @size 0x04
    R: Byte; // @offset 0x00
    G: Byte; // @offset 0x01
    B: Byte; // @offset 0x02
    A: Byte; // @offset 0x03
  end;
  TColorRGBAArray = array[0..0] of TColorRGBA;
  // Screen/texture byte order used by the brightness and grayscale routines.
  TColorBGRA = packed record // @size $04
    B: Byte; // @offset $00
    G: Byte; // @offset $01
    R: Byte; // @offset $02
    A: Byte; // @offset $03
  end;
  TGraphBufGR = class(TObjectEx) // @size 0x2C
  public
    Width: Cardinal; // @offset 0x04
    Height: Cardinal; // @offset 0x08
    PitchBytes: Integer; // @offset 0x0C
    Pixels: Pointer; // @offset 0x10
    // Zero owns software pixels; one borrows them.
    StorageKind: Integer; // @offset $14
    BitsPerPixel: Integer; // @offset 0x18
    BytesPerPixel: Integer; // @offset 0x1C
    UseTexture: Boolean; // @offset 0x20
    UsesTextureStorage: Boolean; // @offset 0x21
    // Skips the explicit nil assignment before resize/crop replaces Texture.
    KeepTextureUntilReplacement: Boolean; // @offset $22 All retained writes clear this flag.
    Texture: IDirect3DTexture9; // @offset 0x24
    TextureLocked: Boolean; // @offset 0x28
    TextureLockedReadOnly: Boolean; // @offset 0x29
    constructor Create(AUseTexture: Boolean); // @addr 0x007B93A0
    destructor Destroy; override; // @addr 0x007B941C
    procedure Clear; // @addr 0x007B9448
    function GetPixels: Pointer; // @addr 0x007B94A4 @note "Locks texture storage for writing if necessary."
    procedure AllocateNative(Width: Integer; Height: Integer); // @addr 0x007B94B8 @note "Records 16-bit pixels; software pitch uses CurrentPixelFormat.BytesPerPixel and four-byte alignment."
    procedure AllocateNativePitch(Width: Integer; Height: Integer; PitchBytes: Integer); // @addr $7B95DC
    procedure AttachPixels(Width: Integer; Height: Integer; PitchBytes: Integer; Data: Pointer); // @addr $7B96A8
    procedure AllocateRgbaTight(Width: Integer; Height: Integer); // @addr 0x007B96F4 @note "Software storage uses Width*4 pitch; texture storage uses the returned surface pitch."
    procedure AllocateRgba(Width: Integer; Height: Integer; PitchBytes: Integer); // @addr 0x007B97C0
    procedure AllocateRgbTight(Width: Integer; Height: Integer); // @addr 0x007B988C
    procedure AllocateRgb(Width: Integer; Height: Integer; PitchBytes: Integer); // @addr 0x007B98C8 @note "Always allocates software storage, even when UseTexture is enabled."
    procedure AllocateGrayscale(Width: Integer; Height: Integer); // @addr 0x007B990C @note "Eight-bit software pixels with four-byte-aligned pitch."
    // Decode the entire file payload, ignoring Buffer.Position. Failures raise.
    procedure LoadImage(Buffer: TBufEC); // @addr 0x007B999C @note "Uses CurrentPixelFormat masks and byte width."
    procedure LoadImageRgba(Buffer: TBufEC); // @addr 0x007B9BF0 @note "Produces BGRA byte order, with alpha in the high byte."
    procedure LoadImageRgb(Buffer: TBufEC); // @addr 0x007B9CB8 @note "Produces RGB byte order."
    procedure LoadImageGrayscale(Buffer: TBufEC); // @addr 0x007B9D7C
    function GetPixel16(X: Integer; Y: Integer): Cardinal; // @addr $7B9E40
    procedure SetPixel16(X: Integer; Y: Integer; Color: Cardinal); // @addr $7B9E68
    function GetBrightness16(X: Integer; Y: Integer): Cardinal; // @addr $7B9E9C
    procedure BlendPixel16(X: Integer; Y: Integer; Color: Cardinal; Alpha: Byte); // @addr $7B9F20
    procedure DrawAlphaLine16(X1: Integer; Y1: Integer; X2: Integer; Y2: Integer; Color: Word; Alpha: Byte; Clip: TRect); // @addr $7B9F6C
    function GetPixel32(X: Integer; Y: Integer): Cardinal; // @addr $7B9FBC
    procedure DrawHorizontalLine16(X: Integer; Y: Integer; Count: Integer; Color: Cardinal); // @addr $7B9FF4
    procedure DrawVerticalLine16(X: Integer; Y: Integer; Count: Integer; Color: Cardinal); // @addr $7BA054
    procedure DrawHorizontalLine16Clipped(X: Integer; Y: Integer; Count: Integer; Color: Cardinal; Clip: TRect); // @addr $7BA0B8
    procedure DrawVerticalLine16Clipped(X: Integer; Y: Integer; Count: Integer; Color: Cardinal; Clip: TRect); // @addr $7BA124
    procedure DrawLine16(First: TPoint; Last: TPoint; Color: Cardinal); // @addr $7BA190
    procedure DrawAnimatedLine16(First: TPoint; Last: TPoint; Color: Cardinal; Phase: Integer; Clip: TRect); // @addr $7BA218
    procedure DrawShadowLine16(First: TPoint; Last: TPoint; Color: Cardinal; Phase: Integer; Clip: TRect; ShadowPixels: Pointer; ShadowPitch: Integer); // @addr $7BA274
    procedure DrawAlphaTrapezium16(X1: Integer; Y1: Integer; X2: Integer; Y2: Integer; X3: Integer; X4: Integer; Color: Word; Alpha: Byte; Clip: TRect); // @addr $7BA2D8
    procedure DrawLine16Clipped(First: TPoint; Last: TPoint; Color: Cardinal; Clip: TRect); // @addr $7BA368
    procedure DrawAntialiasedLine(FirstPoint: TPoint; SecondPoint: TPoint; Color: Cardinal); // @addr 0x007BA65C @note "RGBA pixels; coverage replaces the color alpha. Blending preserves an existing pixel's alpha unless coverage is fully opaque."
    procedure ClearPixels; // @addr $7BABE4
    procedure FillPixels(Value: Byte); // @addr $7BAC04
    procedure FillPixels16(Color: Word); // @addr $7BAC28
    procedure FillRect32(Rect: TRect; Color: Cardinal); // @addr $7BAC50
    procedure ScaleAlpha(Rect: TRect; Alpha: Byte); // @addr $7BACD8 @ida "void __userpurge $name(TGraphBufGR *Self@<eax>, TRect *Rect@<edx>, unsigned __int8 Alpha@<cl>);"
    procedure FlipHorizontal16; // @addr $7BAD78
    procedure RotateLeft16; // @addr $7BADFC
    procedure Stretch16(Width: Cardinal; Height: Cardinal); // @addr $7BAF5C
    procedure ConvertRgbTo565; // @addr $7BAFC8
    procedure Convert565ToRgb; // @addr $7BB0C4
    procedure ShiftLight16(Shift: Integer; Rect: TRect); // @addr $7BB150 @ida "void __userpurge $name(TGraphBufGR *Self@<eax>, int Shift@<edx>, TRect *Rect@<ecx>);"
    procedure DrawCircle16(Center: TPoint; Radius: Integer; OutlineColor: Cardinal; FillColor: Cardinal; Clip: TRect); // @addr $7BB1B0
    procedure DrawCircle8(Center: TPoint; Radius: Integer; OutlineColor: Cardinal; FillColor: Cardinal; Clip: TRect); // @addr $7BB238
    procedure ApplyOperations(const Operations: WideString); // @addr $7BB2C0
    procedure RescaleRgb(Width: Integer; Height: Integer); // @addr $7BB470
    procedure RescaleRgba(Width: Integer; Height: Integer; Filter: Integer); // @addr $7BB4F4
    procedure RescaleBilinearRgba(Width: Integer; Height: Integer); // @addr $7BB590
    procedure FillPolygon32(Points: array of TPoint; Color: Cardinal); // @addr $7BB858
    function GetPixelCentroid: TPoint; // @addr $7BBACC
    procedure CopyRect32(Dest: TPoint; Source: TGraphBufGR; Rect: TRect); // @addr $7BBB80
    procedure BlendRect32(Dest: TPoint; Source: TGraphBufGR; Rect: TRect); // @addr $7BBC50
    procedure MakeShadow; // @addr $7BBDD0
    procedure SaveToBuffer(Buffer: TBufEC); // @addr 0x007BBE38 @note "Replaces Buffer with width, height, pitch and raw pixels. Leaves Position at 12, before the pixel data."
    procedure LoadFromBuffer(Buffer: TBufEC); // @addr 0x007BBE9C @note "Accepts zlib-packed or raw buffer data. Allocates software pixels and leaves Position immediately after the 12-byte image header."
    procedure SavePng(FileName: WideString); // @addr 0x007BBF48 @note "Assumes four-byte BGRA pixels. Converts FileName to ANSI and ignores the writer's status."
    procedure SaveBmp(FileName: WideString); // @addr 0x007BBFD4 @note "Assumes 32-bit BGRA pixels; alpha is excluded. Converts FileName to ANSI and ignores the writer's status."
    procedure SaveJpeg(FileName: WideString; Quality: Integer); // @addr 0x007BC070 @note "Writes an intermediate BMP to FileName, then replaces it with JPEG. Quality is truncated to one byte; exceptions after the BMP write are swallowed."
    procedure DrawNinePatch(X: Integer; Y: Integer; Width: Integer; Height: Integer; Source: TGraphBufGR; SourceRect: TRect; Borders: TRect); // @addr $7BC2C0
    procedure RescaleWithAspect(Width: Cardinal; Height: Cardinal; CropToAspect: Boolean; HorizontalAlign: Integer; VerticalAlign: Integer; Filter: Integer); // @addr $7BC57C
    procedure RescaleRGBA_HW(Width: Cardinal; Height: Cardinal; CropToAspect: Boolean; HorizontalAlign: Integer; VerticalAlign: Integer); // @addr 0x007BC834 @note "Alignment values: 0=start, 1=center, 2=end."
    procedure Crop(Rect: TRect); // @addr $7BCD34
    procedure AdjustBrightness(Percent: Integer); // @addr $7BCF18
    procedure ConvertToGrayscale; // @addr $7BD088
    function GetTexture: IDirect3DTexture9; // @addr $7BD2F4
    procedure LoadFromScreen(UnusedOption: Byte); // @addr $7BD4C0 @note "The byte-sized option is ignored in this build."
    procedure LockTexture(ReadOnly: Boolean); // @addr 0x007BDA34
    procedure UnlockTexture; // @addr 0x007BDAB0
    procedure ConvertBgraToRgb24; // @addr $7BDADC
    procedure DrawAntialiasedCircle16(Center: TPoint; Radius: Integer; Color: Cardinal; Clip: TRect); // @addr $7BDCA0
    procedure DrawAntialiasedLine16(X1: Integer; Y1: Integer; X2: Integer; Y2: Integer; Color: Cardinal; Alpha: Integer; Clip: TRect); // @addr $7BDF34
  end;

implementation

uses EC_OKGF, EC_Mem, GR_DX, GR_Main, EC_Str, GlobalsV, Math, SysUtils, Classes, Windows, Graphics;

{ @routine $7B9078 TPixelFormatGR_RebuildChannelMetrics }
procedure TPixelFormatGR.RebuildChannelMetrics;
var Mask: Cardinal;
begin
  RedShift := 0; RedBits := 0; RedLevels := 0;
  GreenShift := 0; GreenBits := 0; GreenLevels := 0;
  BlueShift := 0; BlueBits := 0; BlueLevels := 0;
  AlphaShift := 0; AlphaBits := 0; AlphaLevels := 0;
  if RedMask <> 0 then
  begin
    Mask := RedMask;
    while Mask and 1 = 0 do begin Inc(RedShift); Mask := Mask shr 1; end;
    while Mask and 1 <> 0 do begin Inc(RedBits); Mask := Mask shr 1; end;
    RedLevels := 1 shl RedBits;
  end;
  if GreenMask <> 0 then
  begin
    Mask := GreenMask;
    while Mask and 1 = 0 do begin Inc(GreenShift); Mask := Mask shr 1; end;
    while Mask and 1 <> 0 do begin Inc(GreenBits); Mask := Mask shr 1; end;
    GreenLevels := 1 shl GreenBits;
  end;
  if BlueMask <> 0 then
  begin
    Mask := BlueMask;
    while Mask and 1 = 0 do begin Inc(BlueShift); Mask := Mask shr 1; end;
    while Mask and 1 <> 0 do begin Inc(BlueBits); Mask := Mask shr 1; end;
    BlueLevels := 1 shl BlueBits;
  end;
  if AlphaMask <> 0 then
  begin
    Mask := AlphaMask;
    while Mask and 1 = 0 do begin Inc(AlphaShift); Mask := Mask shr 1; end;
    while Mask and 1 <> 0 do begin Inc(AlphaBits); Mask := Mask shr 1; end;
    AlphaLevels := 1 shl AlphaBits;
  end;
  TotalChannelBits := RedBits + GreenBits + BlueBits + AlphaBits;
end;
{ @end $7B9078 }

{ @routine $7B9174 TPixelFormatGR_PackRgbBytes }
function TPixelFormatGR.PackRgbBytes(Red, Green, Blue: Byte): Cardinal;
begin
  Result := PackNormalizedRgb(Red / 255, Green / 255, Blue / 255);
end;
{ @end $7B9174 }

{ @routine $7B91D4 TPixelFormatGR_PackRgb }
function TPixelFormatGR.PackRgb(Red, Green, Blue: Integer): Cardinal;
begin
  Result := PackNormalizedRgb(Red / 255, Green / 255, Blue / 255);
end;
{ @end $7B91D4 }

{ @routine $7B9228 TPixelFormatGR_PackNormalizedRgb }
function TPixelFormatGR.PackNormalizedRgb(Red, Green, Blue: Double): Cardinal;
begin
  Result := (Cardinal(Trunc(Red * (RedLevels - 1))) shl RedShift) or
    (Cardinal(Trunc(Green * (GreenLevels - 1))) shl GreenShift) or
    (Cardinal(Trunc(Blue * (BlueLevels - 1))) shl BlueShift);
end;
{ @end $7B9228 }

{ @routine $7B9298 TPixelFormatGR_InterpolateRgb }
function TPixelFormatGR.InterpolateRgb(First, Second: Cardinal; Amount: Single): Cardinal;
var R1, G1, B1, R2, G2, B2: Integer;
begin
  R1 := (First shr RedShift) mod RedLevels;
  G1 := (First shr GreenShift) mod GreenLevels;
  B1 := (First shr BlueShift) mod BlueLevels;
  R2 := (Second shr RedShift) mod RedLevels;
  G2 := (Second shr GreenShift) mod GreenLevels;
  B2 := (Second shr BlueShift) mod BlueLevels;
  Result := (Cardinal(Trunc(R1 + (R2 - R1) * Amount)) shl RedShift) or
    (Cardinal(Trunc(G1 + (G2 - G1) * Amount)) shl GreenShift) or
    (Cardinal(Trunc(B1 + (B2 - B1) * Amount)) shl BlueShift);
end;
{ @end $7B9298 }

{ @routine $7B936C TPixelFormatGR_UnpackRed }
function TPixelFormatGR.UnpackRed(Color: Cardinal): Byte;
begin
  if TotalChannelBits = 16 then Result := Color shr 8 else Result := Color shr 7;
end;
{ @end $7B936C }

{ @routine $7B9380 TPixelFormatGR_UnpackGreen }
function TPixelFormatGR.UnpackGreen(Color: Cardinal): Byte;
begin
  if TotalChannelBits = 16 then Result := Color shr 3 else Result := Color shr 2;
end;
{ @end $7B9380 }

{ @routine $7B9394 TPixelFormatGR_UnpackBlue }
function TPixelFormatGR.UnpackBlue(Color: Cardinal): Byte;
begin
  Result := Byte(Color) shl 3;
end;
{ @end $7B9394 }

{ @routine $7B93A0 TGraphBufGR_Create }
constructor TGraphBufGR.Create(AUseTexture: Boolean);
begin
  inherited Create;
  Width := 0; Height := 0; PitchBytes := 0; StorageKind := 0;
  BitsPerPixel := 0; BytesPerPixel := 0;
  UseTexture := AUseTexture; UsesTextureStorage := False; KeepTextureUntilReplacement := False;
  Texture := nil; TextureLocked := False; TextureLockedReadOnly := False;
end;
{ @end $7B93A0 }

{ @routine $7B941C TGraphBufGR_Destroy }
destructor TGraphBufGR.Destroy;
begin
  Clear;
  inherited Destroy;
end;
{ @end $7B941C }

{ @routine $7B9448 TGraphBufGR_Clear }
procedure TGraphBufGR.Clear;
begin
  UnlockTexture;
  if StorageKind = 0 then
  begin
    if not UsesTextureStorage and (Pixels <> nil) then FreeEC(Pixels);
    Pixels := nil;
  end;
  Texture := nil; UsesTextureStorage := False; KeepTextureUntilReplacement := False;
  Width := 0; Height := 0; PitchBytes := 0; StorageKind := 0;
  BitsPerPixel := 0; BytesPerPixel := 0;
end;
{ @end $7B9448 }

{ @routine $7B94A4 TGraphBufGR_GetPixels }
function TGraphBufGR.GetPixels: Pointer;
begin
  LockTexture(False);
  Result := Pixels;
end;
{ @end $7B94A4 }

{ @routine $7B94B8 TGraphBufGR_AllocateNative }
procedure TGraphBufGR.AllocateNative(Width, Height: Integer);
var Locked: TD3DLockedRect;
begin
  Clear;
  Self.Width := Width; Self.Height := Height;
  BitsPerPixel := 16; BytesPerPixel := SizeOf(Word);
  if UseTexture then
  begin
    Texture := GR_CreateTexture(Width, Height, D3DFMT_R5G6B5, D3DPOOL_MANAGED);
    if Texture <> nil then
    begin
      Texture.LockRect(0, Locked, nil, D3DLOCK_READONLY);
      Self.PitchBytes := Locked.Pitch;
      Texture.UnlockRect(0);
      UsesTextureStorage := True;
    end;
  end
  else
  begin
  Self.PitchBytes := CurrentPixelFormat.BytesPerPixel * Width;
  if Self.PitchBytes and 3 <> 0 then Self.PitchBytes := Self.PitchBytes + 4 - (Self.PitchBytes and 3);
  Pixels := AllocEC(Self.PitchBytes * Self.Height);
  if (Self.PitchBytes and 3 <> 0) or (Cardinal(Pixels) and 3 <> 0) then raise Exception.Create('TGraphBufGR.CreateN');
  end;
end;
{ @end $7B94B8 }

{ @routine $7B95DC TGraphBufGR_AllocateNativePitch }
procedure TGraphBufGR.AllocateNativePitch(Width, Height, PitchBytes: Integer);
var Locked: TD3DLockedRect;
begin
  Clear;
  Self.Width := Width; Self.Height := Height;
  BitsPerPixel := 16; BytesPerPixel := SizeOf(Word);
  if UseTexture then
  begin
    Texture := GR_CreateTexture(Width, Height, D3DFMT_R5G6B5, D3DPOOL_MANAGED);
    if Texture <> nil then
    begin
      Texture.LockRect(0, Locked, nil, D3DLOCK_READONLY);
      Self.PitchBytes := Locked.Pitch;
      Texture.UnlockRect(0);
      UsesTextureStorage := True;
    end;
  end
  else
  begin
  Self.PitchBytes := PitchBytes;
  Pixels := AllocEC(Self.PitchBytes * Self.Height);
  end;
end;
{ @end $7B95DC }

{ @routine $7B96A8 TGraphBufGR_AttachPixels }
procedure TGraphBufGR.AttachPixels(Width, Height, PitchBytes: Integer; Data: Pointer);
begin
  Clear;
  Pixels := Data; Self.Width := Width; Self.Height := Height; Self.PitchBytes := PitchBytes;
  StorageKind := 1;
  BytesPerPixel := Cardinal(Self.PitchBytes) div Self.Width;
  BitsPerPixel := BytesPerPixel * 8;
end;
{ @end $7B96A8 }

{ @routine $7B96F4 TGraphBufGR_AllocateRgbaTight }
procedure TGraphBufGR.AllocateRgbaTight(Width, Height: Integer);
var Locked: TD3DLockedRect;
begin
  Clear;
  Self.Width := Width; Self.Height := Height;
  BitsPerPixel := 32; BytesPerPixel := SizeOf(TColorRGBA);
  if UseTexture then
  begin
    Texture := GR_CreateTexture(Width, Height, D3DFMT_A8R8G8B8, D3DPOOL_MANAGED);
    if Texture <> nil then
    begin
      Texture.LockRect(0, Locked, nil, D3DLOCK_READONLY);
      Self.PitchBytes := Locked.Pitch;
      Texture.UnlockRect(0);
      UsesTextureStorage := True;
    end;
  end
  else
  begin
  Self.PitchBytes := Width * SizeOf(TColorRGBA);
  Pixels := AllocEC(Self.PitchBytes * Self.Height);
  end;
end;
{ @end $7B96F4 }

{ @routine $7B97C0 TGraphBufGR_AllocateRgba }
procedure TGraphBufGR.AllocateRgba(Width, Height, PitchBytes: Integer);
var Locked: TD3DLockedRect;
begin
  Clear;
  Self.Width := Width; Self.Height := Height;
  BitsPerPixel := 32; BytesPerPixel := SizeOf(TColorRGBA);
  if UseTexture then
  begin
    Texture := GR_CreateTexture(Width, Height, D3DFMT_A8R8G8B8, D3DPOOL_MANAGED);
    if Texture <> nil then
    begin
      Texture.LockRect(0, Locked, nil, D3DLOCK_READONLY);
      Self.PitchBytes := Locked.Pitch;
      Texture.UnlockRect(0);
      UsesTextureStorage := True;
    end;
  end
  else
  begin
  Self.PitchBytes := PitchBytes;
  Pixels := AllocEC(Self.PitchBytes * Self.Height);
  end;
end;
{ @end $7B97C0 }

{ @routine $7B988C TGraphBufGR_AllocateRgbTight }
procedure TGraphBufGR.AllocateRgbTight(Width, Height: Integer);
begin
  Clear;
  Self.Width := Width; Self.Height := Height;
  BitsPerPixel := 24; BytesPerPixel := 3;
  Self.PitchBytes := Width * 3;
  Pixels := AllocEC(Self.PitchBytes * Self.Height);
end;
{ @end $7B988C }

{ @routine $7B98C8 TGraphBufGR_AllocateRgb }
procedure TGraphBufGR.AllocateRgb(Width, Height, PitchBytes: Integer);
begin
  Clear;
  Self.Width := Width; Self.Height := Height;
  BitsPerPixel := 24; BytesPerPixel := 3;
  Self.PitchBytes := PitchBytes;
  Pixels := AllocEC(Self.PitchBytes * Self.Height);
end;
{ @end $7B98C8 }

{ @routine $7B990C TGraphBufGR_AllocateGrayscale }
procedure TGraphBufGR.AllocateGrayscale(Width, Height: Integer);
begin
  Clear;
  Self.Width := Width; Self.Height := Height;
  BitsPerPixel := 8; BytesPerPixel := 1;
  Self.PitchBytes := Width;
  if Self.PitchBytes and 3 <> 0 then Self.PitchBytes := Self.PitchBytes + 4 - (Self.PitchBytes and 3);
  Pixels := AllocEC(Self.PitchBytes * Self.Height);
  if (Self.PitchBytes and 3 <> 0) or (Cardinal(Pixels) and 3 <> 0) then raise Exception.Create('TGraphBufGR.CreateBYTE');
end;
{ @end $7B990C }

{ @routine $7B999C TGraphBufGR_LoadImage }
procedure TGraphBufGR.LoadImage(Buffer: TBufEC);
var Context: POkgfReadContext;
begin
  Clear;
  Context := BeginImageRead(Buffer.Data, Buffer.DataSize, Width, Height);
  if Context = nil then raise Exception.Create('TGraphBufGR.LoadFromBuf. Error load file 1 (buf size=' + IntToWideString(Buffer.DataSize) + ')');
  AllocateNative(Width, Height);
  Context := Pointer(ReadImagePixels(Context, GetPixels, PitchBytes, CurrentPixelFormat.RedMask,
    CurrentPixelFormat.GreenMask, CurrentPixelFormat.BlueMask, CurrentPixelFormat.AlphaMask, CurrentPixelFormat.BytesPerPixel));
  if Context = nil then raise Exception.Create('TGraphBufGR.LoadFromBuf. Error load file 2 (buf size=' + IntToWideString(Buffer.DataSize) + ')');
end;
{ @end $7B999C }

{ @routine $7B9BF0 TGraphBufGR_LoadImageRgba }
procedure TGraphBufGR.LoadImageRgba(Buffer: TBufEC);
var Context: POkgfReadContext;
begin
  Clear;
  Context := BeginImageRead(Buffer.Data, Buffer.DataSize, Width, Height);
  if Context = nil then raise Exception.Create('TGraphBufGR.LoadFromBufRGBA. Error load file');
  AllocateRgbaTight(Width, Height);
  Context := Pointer(ReadImagePixels(Context, GetPixels, PitchBytes, $FF0000, $FF00, $FF, $FF000000, 4));
  if Context = nil then raise Exception.Create('TGraphBufGR.LoadFromBufRGBA. Error load file');
end;
{ @end $7B9BF0 }

{ @routine $7B9CB8 TGraphBufGR_LoadImageRgb }
procedure TGraphBufGR.LoadImageRgb(Buffer: TBufEC);
var Context: POkgfReadContext;
begin
  Clear;
  Context := BeginImageRead(Buffer.Data, Buffer.DataSize, Width, Height);
  if Context = nil then raise Exception.Create('TGraphBufGR.LoadFromBufRGB. Error load file');
  AllocateRgbTight(Width, Height);
  Context := Pointer(ReadImagePixels(Context, GetPixels, PitchBytes, $FF, $FF00, $FF0000, 0, 3));
  if Context = nil then raise Exception.Create('TGraphBufGR.LoadFromBufRGB. Error load file');
end;
{ @end $7B9CB8 }

{ @routine $7B9D7C TGraphBufGR_LoadImageGrayscale }
procedure TGraphBufGR.LoadImageGrayscale(Buffer: TBufEC);
var Context: POkgfReadContext;
begin
  Clear;
  Context := BeginImageRead(Buffer.Data, Buffer.DataSize, Width, Height);
  if Context = nil then raise Exception.Create('TGraphBufGR.LoadFromBufGrayscale. Error load file');
  AllocateGrayscale(Width, Height);
  Context := Pointer(ReadImagePixels(Context, GetPixels, PitchBytes, $FF, 0, 0, 0, 1));
  if Context = nil then raise Exception.Create('TGraphBufGR.LoadFromBufGrayscale. Error load file');
end;
{ @end $7B9D7C }

{ @routine $7B9E40 TGraphBufGR_GetPixel16 }
function TGraphBufGR.GetPixel16(X, Y: Integer): Cardinal;
var
  Data: PByteArray; Pixel: PWord;
begin
  LockTexture(True);
  Data := Pixels;
  Pixel := @Data^[Y * PitchBytes + X * SizeOf(Word)];
  Result := Pixel^;
end;
{ @end $7B9E40 }

{ @routine $7B9E68 TGraphBufGR_SetPixel16 }
procedure TGraphBufGR.SetPixel16(X, Y: Integer; Color: Cardinal);
var
  Data: PByteArray; Pixel: PWord;
begin
  LockTexture(False);
  Data := Pixels;
  Pixel := @Data^[Y * PitchBytes + X * SizeOf(Word)];
  Pixel^ := Color;
end;
{ @end $7B9E68 }

{ @routine $7B9E9C TGraphBufGR_GetBrightness16 }
function TGraphBufGR.GetBrightness16(X, Y: Integer): Cardinal;
var
  Color: Cardinal;
  Data: PByteArray; Pixel: PWord;
begin
  LockTexture(True);
  Result := 0;
  if (X < 0) or (Y < 0) or (Integer(Width) - 1 < X) or (Integer(Height) - 1 < Y) then Exit;
  Data := Pixels;
  Pixel := @Data^[Y * PitchBytes + X * SizeOf(Word)];
  Color := Pixel^;
  if CurrentPixelFormat.TotalChannelBits = 16 then
    Result := (Color and 31) + ((Color shr 6) and 31) + ((Color shr 11) and 31)
  else
    Result := (Color and 31) + ((Color shr 5) and 31) + ((Color shr 10) and 31);
end;
{ @end $7B9E9C }

{ @routine $7B9F20 TGraphBufGR_BlendPixel16 }
procedure TGraphBufGR.BlendPixel16(X, Y: Integer; Color: Cardinal; Alpha: Byte);
begin
  LockTexture(False);
  GR_Main.BlendPixel16(AddPointerOffset(Pixels, Y * PitchBytes + X * SizeOf(Word)), Color, Alpha);
end;
{ @end $7B9F20 }

{ @routine $7B9F6C TGraphBufGR_DrawAlphaLine16 }
procedure TGraphBufGR.DrawAlphaLine16(X1, Y1, X2, Y2: Integer; Color: Word; Alpha: Byte; Clip: TRect);
begin
  LockTexture(False);
  Ex_OKGR_Line_DrawClip_Alpha_16(Pixels, PitchBytes, X1, Y1, X2, Y2, Color, Alpha, Clip);
end;
{ @end $7B9F6C }

{ @routine $7B9FBC TGraphBufGR_GetPixel32 }
function TGraphBufGR.GetPixel32(X, Y: Integer): Cardinal;
begin
  LockTexture(True);
  Result := ReadDWordEC(AddPointerOffset(Pixels, Y * PitchBytes + X * SizeOf(TColorRGBA)));
end;
{ @end $7B9FBC }

{ @routine $7B9FF4 TGraphBufGR_DrawHorizontalLine16 }
procedure TGraphBufGR.DrawHorizontalLine16(X, Y, Count: Integer; Color: Cardinal);
var Data: Pointer;
begin
  if Count = 0 then Exit;
  if Count < 0 then
  begin
    X := X + Count + 1;
    Count := -Count;
  end;
  LockTexture(False);
  X := Y * PitchBytes + X * SizeOf(Word);
  Data := Pixels;
  // EDI is clobbered without saving/restoring it, violating the callee-save convention.
  // Callers retaining a destination pointer in EDI may write through the advanced pointer.
  asm
    MOV EDI, X
    MOV ECX, Count
    ADD EDI, Data
    MOV EAX, Color
    CLD
    REP STOSW
  end;
end;
{ @end $7B9FF4 }

{ @routine $7BA054 TGraphBufGR_DrawVerticalLine16 }
procedure TGraphBufGR.DrawVerticalLine16(X, Y, Count: Integer; Color: Cardinal);
var Data: Pointer; Step: Integer;
begin
  if Count = 0 then Exit;
  if Count < 0 then
  begin
    Y := Y + Count + 1;
    Count := -Count;
  end;
  LockTexture(False);
  X := Y * PitchBytes + X * SizeOf(Word);
  Data := Pixels;
  Step := PitchBytes;
  // EDI is clobbered without saving/restoring it, violating the callee-save convention.
  // Callers retaining a destination pointer in EDI may write through the advanced pointer.
  asm
    MOV EDI, X
    MOV ECX, Count
    ADD EDI, Data
    MOV EAX, Color
    MOV EBX, Step
  @@Next:
    MOV [EDI], AX
    ADD EDI, EBX
    LOOP @@Next
  end;
end;
{ @end $7BA054 }

{ @routine $7BA0B8 TGraphBufGR_DrawHorizontalLine16Clipped }
procedure TGraphBufGR.DrawHorizontalLine16Clipped(X, Y, Count: Integer; Color: Cardinal; Clip: TRect);
begin
  if Count = 0 then Exit;
  if Count < 0 then begin X := X + Count + 1; Count := -Count; end;
  if (Y < Clip.Top) or (Y >= Clip.Bottom) or (X >= Clip.Right) or (X + Count <= Clip.Left) then Exit;
  if X < Clip.Left then begin Dec(Count, Clip.Left - X); X := Clip.Left; end;
  if X + Count > Clip.Right then Dec(Count, X + Count - Clip.Right);
  DrawHorizontalLine16(X, Y, Count, Color);
end;
{ @end $7BA0B8 }

{ @routine $7BA124 TGraphBufGR_DrawVerticalLine16Clipped }
procedure TGraphBufGR.DrawVerticalLine16Clipped(X, Y, Count: Integer; Color: Cardinal; Clip: TRect);
begin
  if Count = 0 then Exit;
  if Count < 0 then begin Y := Y + Count + 1; Count := -Count; end;
  if (X < Clip.Left) or (X >= Clip.Right) or (Y >= Clip.Bottom) or (Y + Count <= Clip.Top) then Exit;
  if Y < Clip.Top then begin Dec(Count, Clip.Top - Y); Y := Clip.Top; end;
  if Y + Count > Clip.Bottom then Dec(Count, Y + Count - Clip.Bottom);
  DrawVerticalLine16(X, Y, Count, Color);
end;
{ @end $7BA124 }

{ @routine $7BA190 TGraphBufGR_DrawLine16 }
procedure TGraphBufGR.DrawLine16(First, Last: TPoint; Color: Cardinal);
begin
  if First.Y = Last.Y then
  begin
    DrawHorizontalLine16(First.X, First.Y, Last.X - First.X + 1, Color);
    Exit;
  end;
  if First.X = Last.X then
  begin
    DrawVerticalLine16(First.X, First.Y, Last.Y - First.Y + 1, Color);
    Exit;
  end;
  LockTexture(False);
  Ex_OKGR_Line_Draw_WORD(Pixels, PitchBytes, First.X, First.Y, Last.X, Last.Y, Color);
end;
{ @end $7BA190 }

{ @routine $7BA218 TGraphBufGR_DrawAnimatedLine16 }
procedure TGraphBufGR.DrawAnimatedLine16(First, Last: TPoint; Color: Cardinal; Phase: Integer; Clip: TRect);
begin
  LockTexture(False);
  Ex_OKGR_AnimLine_Draw_16(Pixels, PitchBytes, First.X, First.Y, Last.X, Last.Y, Color, Phase, Clip);
end;
{ @end $7BA218 }

{ @routine $7BA274 TGraphBufGR_DrawShadowLine16 }
procedure TGraphBufGR.DrawShadowLine16(First, Last: TPoint; Color: Cardinal; Phase: Integer; Clip: TRect; ShadowPixels: Pointer; ShadowPitch: Integer);
begin
  LockTexture(False);
  Ex_OKGR_AnimShadowLine_Draw_16(Pixels, PitchBytes, First.X, First.Y, Last.X, Last.Y, Color, Phase, Clip, ShadowPixels, ShadowPitch);
end;
{ @end $7BA274 }

{ @routine $7BA2D8 TGraphBufGR_DrawAlphaTrapezium16 }
procedure TGraphBufGR.DrawAlphaTrapezium16(X1, Y1, X2, Y2, X3, X4: Integer; Color: Word; Alpha: Byte; Clip: TRect);
begin
  LockTexture(False);
  if Alpha = 64 then Ex_OKGR_Alpha64Trapezium_16(Pixels, PitchBytes, X1, Y1, X2, Y2, X3, X4, Color, Clip)
  else if Alpha = 128 then Ex_OKGR_Alpha128Trapezium_16(Pixels, PitchBytes, X1, Y1, X2, Y2, X3, X4, Color, Clip);
end;
{ @end $7BA2D8 }

{ @routine $7BA368 TGraphBufGR_DrawLine16Clipped }
procedure TGraphBufGR.DrawLine16Clipped(First, Last: TPoint; Color: Cardinal; Clip: TRect);
var InclusiveClip: TRect;
begin
  if (First.X >= Clip.Left) and (First.Y >= Clip.Top) and (First.X < Clip.Right) and (First.Y < Clip.Bottom) and
    (Last.X >= Clip.Left) and (Last.Y >= Clip.Top) and (Last.X < Clip.Right) and (Last.Y < Clip.Bottom) then
  begin
    DrawLine16(First, Last, Color);
    Exit;
  end;
  if First.Y = Last.Y then
  begin
    DrawHorizontalLine16Clipped(First.X, First.Y, Last.X - First.X + 1, Color, Clip);
    Exit;
  end;
  if First.X = Last.X then
  begin
    DrawVerticalLine16Clipped(First.X, First.Y, Last.Y - First.Y + 1, Color, Clip);
    Exit;
  end;
  InclusiveClip.Left := Clip.Left; InclusiveClip.Top := Clip.Top;
  InclusiveClip.Right := Clip.Right - 1; InclusiveClip.Bottom := Clip.Bottom - 1;
  LockTexture(False);
  Ex_OKGR_Line_DrawClip_WORD(Pixels, PitchBytes, First.X, First.Y, Last.X, Last.Y, Color, InclusiveClip);
end;
{ @end $7BA368 }

{ @routine $7BA65C TGraphBufGR_DrawAntialiasedLine }
procedure TGraphBufGR.DrawAntialiasedLine(FirstPoint, SecondPoint: TPoint; Color: Cardinal);
var
  Slope, DX, DY, Gap, EndX, EndY, InterY, Coverage1, Coverage2: Double;
  X, FirstX, LastX, FirstY, LastY: Integer;
  Steep: Boolean;
  Temp, X1, Y1, X2, Y2: Double;

  // @nested $7BA470 LineFraction
  function LineFraction(Value: Double): Double; // @addr $7BA470 @calls "0x007BA86C,0x007BA8A9,0x007BA8C1,0x007BA9BF,0x007BAA05,0x007BAA1A,0x007BAB0D,0x007BAB25"
  begin
    Result := Value - Floor(Value);
  end;

  // @nested $7BA4CC PlotLinePixel
  procedure PlotLinePixel(X, Y: Integer; Color: Cardinal; Alpha: Integer); // @addr $7BA4CC @calls "0x007BA8F0,0x007BA914,0x007BA939,0x007BA95D,0x007BAA53,0x007BAA84,0x007BAAB8,0x007BAAEB,0x007BAB55,0x007BAB7A,0x007BABA0,0x007BABC5"
  var Source, Dest: PColorRGBA; Denominator: Cardinal;

    // @nested $7BA49C BlendLineChannel
    function BlendLineChannel(DestColor, DestAlpha, SourceColor, SourceAlpha, Denominator: Cardinal): Cardinal; // @addr $7BA49C @calls "0x007BA617,0x007BA630,0x007BA64A"
    begin
      Result := ((255 - SourceAlpha) * DestColor * DestAlpha + SourceAlpha * SourceColor * 255) div Denominator;
    end;

  begin
    if (Alpha = 0) or (X < 0) or (Y < 0) or
      (Width <= Cardinal(X)) or (Height <= Cardinal(Y)) then Exit;
    Source := @Color;
    Source.A := Alpha;
    Dest := AddPointerOffset(Pixels, PitchBytes * Y + X * SizeOf(TColorRGBA));
    if (Dest.A = 0) or (Source.A = 255) then Dest^ := Source^
    else if Dest.A = 255 then
    begin
      Dest.R := ((255 - Source.A) * Dest.R + Source.R * Source.A) div 255;
      Dest.G := ((255 - Source.A) * Dest.G + Source.G * Source.A) div 255;
      Dest.B := ((255 - Source.A) * Dest.B + Source.B * Source.A) div 255;
    end
    else
    begin
      Denominator := 255 * 255 - (255 - Source.A) * (255 - Dest.A);
      Dest.R := BlendLineChannel(Dest.R, Dest.A, Source.R, Source.A, Denominator);
      Dest.G := BlendLineChannel(Dest.G, Dest.A, Source.G, Source.A, Denominator);
      Dest.B := BlendLineChannel(Dest.B, Dest.A, Source.B, Source.A, Denominator);
    end;
  end;

begin
  LockTexture(False);
  X1 := FirstPoint.X; Y1 := FirstPoint.Y; X2 := SecondPoint.X; Y2 := SecondPoint.Y;
  DX := X2 - X1; DY := Y2 - Y1;
  if (DX = 0) and (DY = 0) then Exit;
  if Abs(DX) > Abs(DY) then Steep := False
  else
  begin
    Steep := True;
    Temp := X1; X1 := Y1; Y1 := Temp;
    Temp := X2; X2 := Y2; Y2 := Temp;
    Temp := DX; DX := DY; DY := Temp;
  end;
  if X1 > X2 then
  begin
    Temp := X1; X1 := X2; X2 := Temp;
    Temp := Y1; Y1 := Y2; Y2 := Temp;
    DX := X2 - X1; DY := Y2 - Y1;
  end;
  Slope := DY / DX;
  EndX := Floor(X1 + 0.5);
  EndY := Y1 + (EndX - X1) * Slope;
  Gap := 1 - LineFraction(X1 + 0.5);
  FirstX := Floor(X1 + 0.5); FirstY := Floor(EndY);
  Coverage1 := (1 - LineFraction(EndY)) * Gap;
  Coverage2 := LineFraction(EndY) * Gap;
  if Steep then
  begin
    PlotLinePixel(FirstY, FirstX, Color, Ceil(Coverage1 * 255));
    PlotLinePixel(FirstY + 1, FirstX, Color, Ceil(Coverage2 * 255));
  end
  else
  begin
    PlotLinePixel(FirstX, FirstY, Color, Ceil(Coverage1 * 255));
    PlotLinePixel(FirstX, FirstY + 1, Color, Ceil(Coverage2 * 255));
  end;
  X := FirstX + 1;
  InterY := EndY + Slope;
  EndX := Floor(X2 + 0.5);
  EndY := Y2 + (EndX - X2) * Slope;
  Gap := 1 - LineFraction(X2 - 0.5);
  LastX := Floor(X2 + 0.5); LastY := Floor(EndY);
  while LastX - 1 >= X do
  begin
    Coverage1 := 1 - LineFraction(InterY); Coverage2 := LineFraction(InterY);
    if Steep then
    begin
      PlotLinePixel(Floor(InterY), X, Color, Ceil(Coverage1 * 255));
      PlotLinePixel(Floor(InterY) + 1, X, Color, Ceil(Coverage2 * 255));
    end
    else
    begin
      PlotLinePixel(X, Floor(InterY), Color, Ceil(Coverage1 * 255));
      PlotLinePixel(X, Floor(InterY) + 1, Color, Ceil(Coverage2 * 255));
    end;
    InterY := InterY + Slope;
    Inc(X);
  end;
  Coverage1 := (1 - LineFraction(EndY)) * Gap;
  Coverage2 := LineFraction(EndY) * Gap;
  if Steep then
  begin
    PlotLinePixel(LastY, LastX, Color, Ceil(Coverage1 * 255));
    PlotLinePixel(LastY + 1, LastX, Color, Ceil(Coverage2 * 255));
  end
  else
  begin
    PlotLinePixel(LastX, LastY, Color, Ceil(Coverage1 * 255));
    PlotLinePixel(LastX, LastY + 1, Color, Ceil(Coverage2 * 255));
  end;
end;
{ @end $7BA65C }

{ @routine $7BABE4 TGraphBufGR_ClearPixels }
procedure TGraphBufGR.ClearPixels;
begin
  LockTexture(False);
  FillChar(Pixels^, PitchBytes * Integer(Height), 0);
end;
{ @end $7BABE4 }

{ @routine $7BAC04 TGraphBufGR_FillPixels }
procedure TGraphBufGR.FillPixels(Value: Byte);
begin
  LockTexture(False);
  FillMemory(Pixels, PitchBytes * Height, Value);
end;
{ @end $7BAC04 }

{ @routine $7BAC28 TGraphBufGR_FillPixels16 }
procedure TGraphBufGR.FillPixels16(Color: Word);
begin
  LockTexture(False);
  Ex_OKGR_Fill_WORD(Pixels, PitchBytes, Width, Height, Color);
end;
{ @end $7BAC28 }

{ @routine $7BAC50 TGraphBufGR_FillRect32 }
procedure TGraphBufGR.FillRect32(Rect: TRect; Color: Cardinal);
var Data: Pointer; Rows, Columns, RowSkip: Integer;
begin
  LockTexture(False);
  Columns := Rect.Right - Rect.Left;
  Rows := Rect.Bottom - Rect.Top;
  RowSkip := PitchBytes - Columns * SizeOf(TColorRGBA);
  Data := Rect.Top * PitchBytes + Rect.Left * SizeOf(TColorRGBA) + PAnsiChar(Pixels);
  // Native precondition: Columns and Rows must be positive. Neither is checked
  // before writing; zero wraps on DEC and the loop writes beyond the rectangle.
  asm
    PUSH ESI
    PUSH EDI
    PUSH EAX
    PUSH ECX
    PUSH EBX
    PUSH EDX
    MOV EAX, Color
    MOV EDI, Data
    MOV EDX, Rows
    MOV ECX, Columns
    MOV EBX, ECX
    MOV ESI, RowSkip
  @@Pixel:
    MOV [EDI], EAX
    ADD EDI, 4
    DEC ECX
    JNZ @@Pixel
    MOV ECX, EBX
    ADD EDI, ESI
    DEC EDX
    JNZ @@Pixel
    POP EDX
    POP EBX
    POP ECX
    POP EAX
    POP EDI
    POP ESI
  end;
end;
{ @end $7BAC50 }

{ @routine $7BACD8 TGraphBufGR_ScaleAlpha }
procedure TGraphBufGR.ScaleAlpha(Rect: TRect; Alpha: Byte);
var Data: Pointer; Rows, Columns: Integer; Table: Pointer; RowSkip: Integer;
begin
  LockTexture(False);
  Columns := Rect.Right - Rect.Left; Rows := Rect.Bottom - Rect.Top;
  RowSkip := PitchBytes - Columns * SizeOf(TColorRGBA);
  // Data addresses the alpha byte (offset 3) of the rectangle's first pixel.
  Data := PAnsiChar(Pixels) + (Rect.Top * PitchBytes + Rect.Left * SizeOf(TColorRGBA) + 3);
  Table := PAnsiChar(Ex_OKGF_MulTable256x256) + Integer(Alpha) shl 8;
  // Native precondition: Columns and Rows must be positive. Neither is checked
  // before writing; zero wraps on DEC and the loop writes beyond the rectangle.
  asm
    PUSH ESI
    PUSH EDI
    PUSH EAX
    PUSH ECX
    PUSH EBX
    PUSH EDX
    MOV EDI, Data
    MOV EDX, Rows
    MOV ECX, Columns
    MOV EBX, ECX
    MOV ESI, Table
  @@Pixel:
    XOR EAX, EAX
    MOV AL, [EDI]
    MOV AL, [ESI + EAX]
    MOV [EDI], AL
    ADD EDI, 4
    DEC ECX
    JNZ @@Pixel
    MOV ECX, EBX
    ADD EDI, RowSkip
    DEC EDX
    JNZ @@Pixel
    POP EDX
    POP EBX
    POP ECX
    POP EAX
    POP EDI
    POP ESI
  end;
end;
{ @end $7BACD8 }

{ @routine $7BAD78 TGraphBufGR_FlipHorizontal16 }
procedure TGraphBufGR.FlipHorizontal16;
var LeftRow, RightRow, LeftPixel, RightPixel: Pointer; Temp: Word; X, Y: Integer;
begin
  LockTexture(False);
  LeftRow := Pixels;
  RightRow := PAnsiChar(Pixels) + (Width - 1) * SizeOf(Word);
  for Y := 0 to Height - 1 do
  begin
    LeftPixel := LeftRow; RightPixel := RightRow;
    for X := 0 to (Width shr 1) - 1 do
    begin
      Temp := PWord(RightPixel)^; PWord(RightPixel)^ := PWord(LeftPixel)^; PWord(LeftPixel)^ := Temp;
      Inc(PByte(LeftPixel), SizeOf(Word)); Dec(PByte(RightPixel), SizeOf(Word));
    end;
    Inc(PByte(LeftRow), PitchBytes); Inc(PByte(RightRow), PitchBytes);
  end;
end;
{ @end $7BAD78 }

{ @routine $7BADFC TGraphBufGR_RotateLeft16 }
procedure TGraphBufGR.RotateLeft16;
var X, Y: Integer; Source: Pointer; DestRows: Integer; Dest, NewPixels: Pointer; NewWidth, NewHeight, NewPitch: Integer;
begin
  if (StorageKind = 1) or (Width < 1) or (Height < 1) then Exit;
  NewWidth := Height; NewHeight := Width; NewPitch := NewWidth * SizeOf(Word);
  NewPixels := AllocEC(NewHeight * NewPitch);
  Source := Pixels; Y := Height; DestRows := NewHeight;
  Dest := AddPointerOffset(NewPixels, (NewHeight - 1) * NewPitch);
  while Y > 0 do
  begin
    X := Width;
    while X > 0 do
    begin
      WriteWordEC(Dest, ReadWordEC(Source));
      Dec(DestRows);
      Dest := AddPointerOffset(Dest, -NewPitch);
      if DestRows <= 0 then
      begin
        DestRows := NewHeight;
        Dest := AddPointerOffset(Dest, NewPitch * NewHeight + SizeOf(Word));
      end;
      Source := AddPointerOffset(Source, SizeOf(Word));
      Dec(X);
    end;
    Source := AddPointerOffset(Source, PitchBytes - Width * SizeOf(Word));
    Dec(Y);
  end;
  FreeEC(Pixels);
  Pixels := NewPixels; Width := NewWidth; Height := NewHeight; PitchBytes := NewPitch;
end;
{ @end $7BADFC }

{ @routine $7BAF5C TGraphBufGR_Stretch16 }
procedure TGraphBufGR.Stretch16(Width, Height: Cardinal);
var Data: Pointer;
begin
  if (Width = Self.Width) and (Height = Self.Height) then Exit;
  if (Self.Width < 1) or (Self.Height < 1) or (Width < 1) or (Height < 1) then Exit;
  Data := AllocEC(Width * Height * SizeOf(Word));
  Ex_OKGR_StretchGdi_WORD(Data, Width, Height, Pixels, Self.Width, Self.Height);
  FreeEC(Pixels);
  Pixels := Data; Self.Width := Width; Self.Height := Height; PitchBytes := Width * SizeOf(Word);
end;
{ @end $7BAF5C }

{ @routine $7BAFC8 TGraphBufGR_ConvertRgbTo565 }
procedure TGraphBufGR.ConvertRgbTo565;
var Data: Pointer; NewPitch: Integer; NewTexture: IDirect3DTexture9; Locked: TD3DLockedRect;
begin
  if (Width < 1) or (Height < 1) then Exit;
  if UseTexture then
  begin
    NewTexture := GR_CreateTexture(Width, Height, D3DFMT_A8R8G8B8, D3DPOOL_MANAGED);
    NewTexture.LockRect(0, Locked, nil, 0);
    NewPitch := Locked.Pitch; Data := Locked.Bits;
  end
  else
  begin
    NewPitch := Width * SizeOf(Word); Data := AllocEC(Height * NewPitch);
  end;
  Ex_OKGF_ConvertRGBto565(Pixels, Data, NewPitch, Width, Height);
  if (StorageKind = 0) and (Pixels <> nil) then FreeEC(Pixels);
  if UseTexture then
  begin
    NewTexture.UnlockRect(0); Texture := NewTexture;
  end
  else Pixels := Data;
  PitchBytes := NewPitch; BitsPerPixel := 16; BytesPerPixel := SizeOf(Word);
end;
{ @end $7BAFC8 }

{ @routine $7BB0C4 TGraphBufGR_Convert565ToRgb }
procedure TGraphBufGR.Convert565ToRgb;
var Data: Pointer; NewPitch: Integer;
begin
  if (Width < 1) or (Height < 1) then Exit;
  LockTexture(True);
  NewPitch := Width * 3; Data := AllocEC(Height * NewPitch);
  Ex_OKGF_Convert565toRGB(Pixels, PitchBytes, Data, NewPitch, Width, Height);
  UnlockTexture;
  if UsesTextureStorage then
  begin Texture := nil; UsesTextureStorage := False; end
  else if (StorageKind = 0) and (Pixels <> nil) then FreeEC(Pixels);
  Pixels := Data; PitchBytes := NewPitch; BitsPerPixel := 24; BytesPerPixel := 3;
end;
{ @end $7BB0C4 }

{ @routine $7BB150 TGraphBufGR_ShiftLight16 }
procedure TGraphBufGR.ShiftLight16(Shift: Integer; Rect: TRect);
begin
  LockTexture(False);
  if Pixels = nil then Exit;
  Ex_OKGR_ShrLight_16(AddPointerOffset(Pixels, Rect.Left * SizeOf(Word) + Rect.Top * PitchBytes), PitchBytes,
    Rect.Right - Rect.Left, Rect.Bottom - Rect.Top, Shift);
end;
{ @end $7BB150 }

{ @routine $7BB1B0 TGraphBufGR_DrawCircle16 }
procedure TGraphBufGR.DrawCircle16(Center: TPoint; Radius: Integer; OutlineColor, FillColor: Cardinal; Clip: TRect);
var InclusiveClip: TRect;
begin
  LockTexture(False);
  InclusiveClip.Left := Clip.Left; InclusiveClip.Top := Clip.Top;
  InclusiveClip.Right := Clip.Right - 1; InclusiveClip.Bottom := Clip.Bottom - 1;
  Ex_OKGR_Circle_DrawFillClip_WORD(Pixels, PitchBytes, Center.X, Center.Y, Radius, FillColor, InclusiveClip);
  if OutlineColor <> FillColor then
    Ex_OKGR_Circle_DrawClip_WORD(Pixels, PitchBytes, Center.X, Center.Y, Radius, OutlineColor, InclusiveClip);
end;
{ @end $7BB1B0 }

{ @routine $7BB238 TGraphBufGR_DrawCircle8 }
procedure TGraphBufGR.DrawCircle8(Center: TPoint; Radius: Integer; OutlineColor, FillColor: Cardinal; Clip: TRect);
var InclusiveClip: TRect;
begin
  LockTexture(False);
  InclusiveClip.Left := Clip.Left; InclusiveClip.Top := Clip.Top;
  InclusiveClip.Right := Clip.Right - 1; InclusiveClip.Bottom := Clip.Bottom - 1;
  Ex_OKGR_Circle_DrawFillClip_BYTE(Pixels, PitchBytes, Center.X, Center.Y, Radius, FillColor, InclusiveClip);
  if OutlineColor <> FillColor then
    Ex_OKGR_Circle_DrawClip_BYTE(Pixels, PitchBytes, Center.X, Center.Y, Radius, OutlineColor, InclusiveClip);
end;
{ @end $7BB238 }

{ @routine $7BB2C0 TGraphBufGR_ApplyOperations }
procedure TGraphBufGR.ApplyOperations(const Operations: WideString);
var Count, i: Integer; Part, Value: WideString;
begin
  Count := CountDelimitedPartsW(Operations, '&');
  for i := 0 to Count - 1 do
  begin
    Part := ExtractDelimitedPartW(Operations, i, '&');
    if CountDelimitedPartsW(Part, '=') <= 1 then
    begin
      if Part = '270' then RotateLeft16;
    end
    else
    begin
      Value := ExtractDelimitedPartW(Part, 0, '=');
      if Value = 'Stretch' then
      begin
        Value := ExtractDelimitedPartW(Part, 1, '=');
        if CountDelimitedPartsW(Value, ',') > 1 then
          Stretch16(StrToInt(ExtractDelimitedPartW(Value, 0, ',')), StrToInt(ExtractDelimitedPartW(Value, 1, ',')));
      end;
    end;
  end;
end;
{ @end $7BB2C0 }

{ @routine $7BB470 TGraphBufGR_RescaleRgb }
procedure TGraphBufGR.RescaleRgb(Width, Height: Integer);
var Data: Pointer;
begin
  if (Self.Width < 1) or (Self.Height < 1) or (Width < 1) or (Height < 1) then Exit;
  if (Self.Width = Cardinal(Width)) and (Self.Height = Cardinal(Height)) then Exit;
  Data := AllocEC(Width * 3 * Height);
  Ex_OKGF_Rescale(Data, Width, Height, Width * 3, Pixels, Self.Width, Self.Height, PitchBytes, 3, 5);
  if StorageKind = 0 then FreeEC(Pixels);
  StorageKind := 0;
  Pixels := Data; Self.Width := Width; Self.Height := Height; PitchBytes := Width * 3;
end;
{ @end $7BB470 }

{ @routine $7BB4F4 TGraphBufGR_RescaleRgba }
procedure TGraphBufGR.RescaleRgba(Width, Height, Filter: Integer);
var Data: Pointer;
begin
  if (Self.Width < 1) or (Self.Height < 1) or (Width < 1) or (Height < 1) then Exit;
  if (Self.Width = Cardinal(Width)) and (Self.Height = Cardinal(Height)) then Exit;
  Data := AllocEC(Width * SizeOf(TColorRGBA) * Height);
  Ex_OKGF_Rescale(Data, Width, Height, Width * SizeOf(TColorRGBA), Pixels, Self.Width, Self.Height, PitchBytes, 4, Filter);
  if StorageKind = 0 then FreeEC(Pixels);
  StorageKind := 0;
  Pixels := Data; Self.Width := Width; Self.Height := Height; PitchBytes := Width * SizeOf(TColorRGBA);
end;
{ @end $7BB4F4 }

{ @routine $7BB590 TGraphBufGR_RescaleBilinearRgba }
procedure TGraphBufGR.RescaleBilinearRgba(Width, Height: Integer);
var
  X, Y, SourceX, YPosition, YStep, XStep, PixelX, FractionX: Integer;
  BottomWeight, TopWeight, TopLeftWeight, TopRightWeight, BottomLeftWeight, BottomRightWeight: Integer;
  TopRow, BottomRow: PColorRGBAArray;
  Dest: PColorRGBA;
  Data: Pointer;
begin
  if (Self.Width < 1) or (Self.Height < 1) or (Width < 1) or (Height < 1) then Exit;
  if (Integer(Self.Width) = Width) and (Integer(Self.Height) = Height) then Exit;
  Data := AllocEC(Width * SizeOf(TColorRGBA) * Height);
  YPosition := 0;
  XStep := ((Integer(Self.Width) - 1) shl 16) div Width;
  YStep := ((Integer(Self.Height) - 1) shl 16) div Height;
  Dest := Data;
  for Y := 0 to Height - 1 do
  begin
    SourceX := YPosition shr 16;
    TopRow := AddPointerOffset(Pixels, PitchBytes * SourceX);
    if Integer(Self.Height) - 1 > SourceX then Inc(SourceX);
    BottomRow := AddPointerOffset(Pixels, PitchBytes * SourceX);
    SourceX := 0;
    BottomWeight := (YPosition and $FFFF) + 1;
    TopWeight := ((not YPosition) and $FFFF) + 1;
    for X := 0 to Width - 1 do
    begin
      PixelX := SourceX shr 16;
      FractionX := SourceX and $FFFF;
      TopRightWeight := (TopWeight * FractionX) shr 16;
      TopLeftWeight := TopWeight - TopRightWeight;
      BottomRightWeight := (BottomWeight * FractionX) shr 16;
      BottomLeftWeight := BottomWeight - BottomRightWeight;
      Dest.R := (TopRow^[PixelX].R * TopLeftWeight + TopRow^[PixelX + 1].R * TopRightWeight +
        BottomRow^[PixelX].R * BottomLeftWeight + BottomRow^[PixelX + 1].R * BottomRightWeight) shr 16;
      Dest.G := (TopRow^[PixelX].G * TopLeftWeight + TopRow^[PixelX + 1].G * TopRightWeight +
        BottomRow^[PixelX].G * BottomLeftWeight + BottomRow^[PixelX + 1].G * BottomRightWeight) shr 16;
      Dest.B := (TopRow^[PixelX].B * TopLeftWeight + TopRow^[PixelX + 1].B * TopRightWeight +
        BottomRow^[PixelX].B * BottomLeftWeight + BottomRow^[PixelX + 1].B * BottomRightWeight) shr 16;
      Dest.A := (TopRow^[PixelX].A * TopLeftWeight + TopRow^[PixelX + 1].A * TopRightWeight +
        BottomRow^[PixelX].A * BottomLeftWeight + BottomRow^[PixelX + 1].A * BottomRightWeight) shr 16;
      Inc(SourceX, XStep);
      Inc(Dest);
    end;
    Inc(YPosition, YStep);
  end;
  if StorageKind = 0 then FreeEC(Pixels);
  StorageKind := 0;
  Pixels := Data; Self.Width := Width; Self.Height := Height; PitchBytes := Width * SizeOf(TColorRGBA);
end;
{ @end $7BB590 }

{ @routine $7BB858 TGraphBufGR_FillPolygon32 }
procedure TGraphBufGR.FillPolygon32(Points: array of TPoint; Color: Cardinal);
var
  i, Count, Y, NextY, LeftX, NextLeftX, RightX, NextRightX: Integer;
  Top, Bottom, LeftStart, RightStart, LeftEnd, RightEnd: Integer;
  Clip: TRect;
begin
  Count := Length(Points);
  if Count < 3 then Exit;
  Clip := Classes.Rect(0, 0, Width, Height);
  Top := 0; Bottom := 0;
  for i := 1 to Count - 1 do
  begin
    if Points[i].Y < Points[Top].Y then Top := i;
    if Points[i].Y > Points[Bottom].Y then Bottom := i;
  end;
  if Points[Top].Y = Points[Bottom].Y then Exit;
  LeftStart := Top; RightStart := Top; LeftEnd := Top; RightEnd := Top;
  LeftX := Points[Top].X; RightX := LeftX; Y := Points[Top].Y;
  while True do
  begin
    if Points[LeftEnd].Y = Y then
    begin
      while Points[LeftEnd].Y = Y do
      begin
        LeftStart := LeftEnd;
        Dec(LeftEnd);
        if LeftEnd < 0 then LeftEnd := Count - 1;
      end;
      if Points[Top].Y = Y then LeftX := Points[LeftStart].X;
    end;
    if Points[RightEnd].Y = Y then
    begin
      while Points[RightEnd].Y = Y do
      begin
        RightStart := RightEnd;
        Inc(RightEnd);
        if RightEnd >= Count then RightEnd := 0;
      end;
      if Points[Top].Y = Y then RightX := Points[RightStart].X;
    end;
    if Points[RightEnd].Y < Points[LeftEnd].Y then
    begin
      NextY := Points[RightEnd].Y;
      NextRightX := Points[RightEnd].X;
      NextLeftX := (Points[RightEnd].Y - Points[LeftStart].Y) *
        (Points[LeftEnd].X - Points[LeftStart].X) div (Points[LeftEnd].Y - Points[LeftStart].Y) + Points[LeftStart].X;
    end
    else
    begin
      NextY := Points[LeftEnd].Y;
      NextLeftX := Points[LeftEnd].X;
      NextRightX := (Points[RightEnd].X - Points[RightStart].X) *
        (Points[LeftEnd].Y - Points[RightStart].Y) div (Points[RightEnd].Y - Points[RightStart].Y) + Points[RightStart].X;
    end;
    if (LeftX < RightX) = (NextLeftX < NextRightX) then
      Ex_OKGR_FillTrapezium_DWORD(Pixels, PitchBytes, RightX, LeftX, Y, NextRightX, NextLeftX, NextY, Color, Clip)
    else
      Ex_OKGR_FillTrapezium_DWORD(Pixels, PitchBytes, LeftX, RightX, Y, NextLeftX, NextRightX, NextY, Color, Clip);
    LeftX := NextLeftX; RightX := NextRightX; Y := NextY;
  if Points[Bottom].Y = Y then Break;
  end;
end;
{ @end $7BB858 }

{ @routine $7BBACC TGraphBufGR_GetPixelCentroid }
function TGraphBufGR.GetPixelCentroid: TPoint;
var X, Y, Count: Integer;
begin
  Result.X := 0; Result.Y := 0; Count := 0;
  for Y := 0 to Height - 1 do
    for X := 0 to Width - 1 do
      if GetPixel32(X, Y) <> 0 then
      begin
        Inc(Result.X, X); Inc(Result.Y, Y); Inc(Count);
      end;
  if Count < 1 then Result := Classes.Point(0, 0)
  else Result := Classes.Point(Result.X div Count, Result.Y div Count);
end;
{ @end $7BBACC }

{ @routine $7BBB80 TGraphBufGR_CopyRect32 }
procedure TGraphBufGR.CopyRect32(Dest: TPoint; Source: TGraphBufGR; Rect: TRect);
var Src, Dst: Pointer; Columns: Integer; Rows, SrcSkip, DstSkip: Integer;
begin
  Src := PAnsiChar(Source.GetPixels) + (Rect.Top * Source.PitchBytes + Rect.Left * SizeOf(TColorRGBA));
  Columns := Rect.Right - Rect.Left; Rows := Rect.Bottom - Rect.Top;
  if (Columns = 0) or (Rows = 0) then Exit;
  SrcSkip := Source.PitchBytes - Columns * SizeOf(TColorRGBA);
  Dst := PAnsiChar(GetPixels) + (Dest.Y * PitchBytes + Dest.X * SizeOf(TColorRGBA));
  DstSkip := PitchBytes - Columns * SizeOf(TColorRGBA);
  asm
    PUSH EAX
    PUSH ECX
    PUSH EBX
    PUSH EDX
    PUSH ESI
    PUSH EDI
    MOV ESI, Src
    MOV EDI, Dst
    MOV ECX, Columns
    MOV EDX, Rows
    MOV EBX, ECX
  @@Pixel:
    MOV EAX, [ESI]
    MOV [EDI], EAX
    ADD ESI, 4
    ADD EDI, 4
    DEC ECX
    JNZ @@Pixel
    MOV ECX, EBX
    ADD ESI, SrcSkip
    ADD EDI, DstSkip
    DEC EDX
    JNZ @@Pixel
    POP EDI
    POP ESI
    POP EDX
    POP EBX
    POP ECX
    POP EAX
  end;
end;
{ @end $7BBB80 }

{ @routine $7BBC50 TGraphBufGR_BlendRect32 }
procedure TGraphBufGR.BlendRect32(Dest: TPoint; Source: TGraphBufGR; Rect: TRect);
var Src, Dst: Pointer; Columns: Integer; Table: Pointer; SrcSkip, DstSkip, Rows: Integer;
begin
  Src := PAnsiChar(Source.GetPixels) + (Rect.Top * Source.PitchBytes + Rect.Left * SizeOf(TColorRGBA));
  Columns := Rect.Right - Rect.Left; Rows := Rect.Bottom - Rect.Top;
  SrcSkip := Source.PitchBytes - Columns * SizeOf(TColorRGBA);
  Dst := PAnsiChar(GetPixels) + (Dest.Y * PitchBytes + Dest.X * SizeOf(TColorRGBA));
  DstSkip := PitchBytes - Columns * SizeOf(TColorRGBA);
  Table := Ex_OKGF_MulTable256x256;
  // Native precondition: Columns and Rows must be positive. Neither is checked
  // before access; zero wraps on DEC and the loop overruns the rectangle buffers.
  asm
    PUSH EAX
    PUSH ECX
    PUSH EBX
    PUSH EDX
    PUSH ESI
    PUSH EDI
    MOV ESI, Src
    MOV EDI, Dst
    MOV EDX, Columns
  @@Pixel:
    MOV EAX, [ESI]
    MOV EBX, EAX
    SHR EBX, 24
    AND EAX, $FF
    SHL EAX, 8
    ADD EAX, EBX
    ADD EAX, Table
    MOV AL, [EAX]
    MOV ECX, [EDI]
    AND ECX, $FF
    SHL ECX, 8
    ADD ECX, $FF
    SUB ECX, EBX
    ADD ECX, Table
    MOV CL, [ECX]
    ADD EAX, ECX
    MOV [EDI].TColorBGRA.B, AL
    MOV EAX, [ESI]
    MOV EBX, EAX
    SHR EBX, 24
    SHR EAX, 8
    AND EAX, $FF
    SHL EAX, 8
    ADD EAX, EBX
    ADD EAX, Table
    MOV AL, [EAX]
    MOV ECX, [EDI]
    SHR ECX, 8
    AND ECX, $FF
    SHL ECX, 8
    ADD ECX, $FF
    SUB ECX, EBX
    ADD ECX, Table
    MOV CL, [ECX]
    ADD EAX, ECX
    MOV [EDI].TColorBGRA.G, AL
    MOV EAX, [ESI]
    MOV EBX, EAX
    SHR EBX, 24
    SHR EAX, 16
    AND EAX, $FF
    SHL EAX, 8
    ADD EAX, EBX
    ADD EAX, Table
    MOV AL, [EAX]
    MOV ECX, [EDI]
    SHR ECX, 16
    AND ECX, $FF
    SHL ECX, 8
    ADD ECX, $FF
    SUB ECX, EBX
    ADD ECX, Table
    MOV CL, [ECX]
    ADD EAX, ECX
    MOV [EDI].TColorBGRA.R, AL
    MOV AL, [ESI].TColorBGRA.A
    ADD AL, [EDI].TColorBGRA.A
    JNC @@Alpha
    MOV AL, $FF
  @@Alpha:
    MOV [EDI].TColorBGRA.A, AL
    ADD ESI, 4
    ADD EDI, 4
    DEC EDX
    JNZ @@Pixel
    MOV EDX, Columns
    ADD ESI, SrcSkip
    ADD EDI, DstSkip
    DEC Rows
    JNZ @@Pixel
    POP EDI
    POP ESI
    POP EDX
    POP EBX
    POP ECX
    POP EAX
  end;
end;
{ @end $7BBC50 }

{ @routine $7BBDD0 TGraphBufGR_MakeShadow }
procedure TGraphBufGR.MakeShadow;
var Data: Pointer; Columns, RowSkip, Rows: Integer;
begin
  Data := GetPixels; Columns := Width; Rows := Height;
  RowSkip := PitchBytes - Columns * SizeOf(TColorRGBA);
  // Native precondition: Width and Height must be positive. Neither is checked
  // before access; zero wraps on DEC and the loop overruns the pixel buffer.
  asm
    PUSH EAX
    PUSH ECX
    PUSH EBX
    PUSH EDX
    PUSH ESI
    PUSH EDI
    MOV ESI, Data
    MOV EDX, Columns
  @@Pixel:
    MOV EAX, [ESI]
    SHR EAX, 2
    AND EAX, $FF000000
    MOV [ESI], EAX
    ADD ESI, 4
    ADD EDI, 4
    DEC EDX
    JNZ @@Pixel
    MOV EDX, Columns
    ADD ESI, RowSkip
    DEC Rows
    JNZ @@Pixel
    POP EDI
    POP ESI
    POP EDX
    POP EBX
    POP ECX
    POP EAX
  end;
end;
{ @end $7BBDD0 }

{ @routine $7BBE38 TGraphBufGR_SaveToBuffer }
procedure TGraphBufGR.SaveToBuffer(Buffer: TBufEC);
var Size: Integer;
begin
  Buffer.Clear;
  Buffer.AddDWord(Width); Buffer.AddDWord(Height); Buffer.AddDWord(PitchBytes);
  Size := PitchBytes * Height;
  Buffer.SetSize(Buffer.DataSize + Size);
  CopyMemory(AddPointerOffset(Buffer.Data, Buffer.Position), GetPixels, Size);
end;
{ @end $7BBE38 }

{ @routine $7BBE9C TGraphBufGR_LoadFromBuffer }
procedure TGraphBufGR.LoadFromBuffer(Buffer: TBufEC);
var Size: Integer;
begin
  Clear;
  Buffer.ExpandZlibPayloadInPlace;
  Width := Buffer.GetUInt32; Height := Buffer.GetUInt32; PitchBytes := Buffer.GetUInt32;
  Size := PitchBytes * Height;
  if Buffer.DataSize - Buffer.Position < Size then RaiseWideMessage('load bin');
  Pixels := AllocEC(Size);
  CopyMemory(GetPixels, AddPointerOffset(Buffer.Data, Buffer.Position), Size);
  BytesPerPixel := Cardinal(PitchBytes) div Width;
  BitsPerPixel := BytesPerPixel * 8;
end;
{ @end $7BBE9C }

{ @routine $7BBF48 TGraphBufGR_SavePng }
procedure TGraphBufGR.SavePng(FileName: WideString);
begin
  LockTexture(True);
  WritePngFile(PAnsiChar(AnsiString(FileName)), GetPixels, PitchBytes, Width, Height, 1, 1);
end;
{ @end $7BBF48 }

{ @routine $7BBFD4 TGraphBufGR_SaveBmp }
procedure TGraphBufGR.SaveBmp(FileName: WideString);
begin
  LockTexture(True);
  WriteBmpFile(PAnsiChar(AnsiString(FileName)), GetPixels, PitchBytes, 32, $FF0000, $FF00, $FF, 0, Width, Height);
end;
{ @end $7BBFD4 }

{ @routine $7BC070 TGraphBufGR_SaveJpeg }
procedure TGraphBufGR.SaveJpeg(FileName: WideString; Quality: Integer);
var Bitmap: TBitmap; Image: TJPEGImage;
begin
  SaveBmp(FileName);
  try
    Image := TJPEGImage.Create;
    try
      Bitmap := TBitmap.Create;
      try
        Bitmap.LoadFromFile(FileName);
        Image.Assign(Bitmap);
      finally
        Bitmap.Free;
      end;
      Image.CompressionQuality := Quality;
      Image.Compress;
      Image.SaveToFile(FileName);
    finally
      Image.Free;
    end;
  except
  end;
end;
{ @end $7BC070 }

{ @routine $7BC2C0 TGraphBufGR_DrawNinePatch }
procedure TGraphBufGR.DrawNinePatch(X, Y, Width, Height: Integer; Source: TGraphBufGR; SourceRect, Borders: TRect);
var TileRect: TRect;

  // @nested $7BC1BC TilePatch
  procedure TilePatch(X, Y, Width, Height: Integer; Rect: TRect); // @addr $7BC1BC @calls "0x007BC45E,0x007BC4A1,0x007BC4DE,0x007BC522,0x007BC56B"
  var TileX, TileY, TileWidth, TileHeight: Integer;
  begin
    TileWidth := Rect.Right - Rect.Left;
    if TileWidth <= 0 then Exit;
    TileHeight := Rect.Bottom - Rect.Top;
    if TileHeight <= 0 then Exit;
    TileY := 0;
    while TileY < Height do
    begin
      if TileY + TileHeight > Height then Rect.Bottom := Height - TileY + Rect.Top;
      TileX := 0;
      while TileX < Width do
      begin
        if TileX + TileWidth > Width then
          CopyRect32(Classes.Point(X + TileX, Y + TileY), Source,
            Classes.Rect(Rect.Left, Rect.Top, Width - TileX + Rect.Left, Rect.Bottom))
        else CopyRect32(Classes.Point(X + TileX, Y + TileY), Source, Rect);
        Inc(TileX, TileWidth);
      end;
      Inc(TileY, TileHeight);
    end;
  end;

begin
  if Width <= 0 then Width := Self.Width - X;
  if Height <= 0 then Height := Self.Height - Y;
  if SourceRect.Right <= SourceRect.Left then SourceRect.Right := Source.Width;
  if SourceRect.Bottom <= SourceRect.Top then SourceRect.Bottom := Source.Height;
  TileRect := Classes.Rect(SourceRect.Left, SourceRect.Top, SourceRect.Left + Borders.Left, SourceRect.Top + Borders.Top);
  CopyRect32(Classes.Point(X, Y), Source, TileRect);
  TileRect := Classes.Rect(SourceRect.Right - Borders.Right, SourceRect.Top, SourceRect.Right, SourceRect.Top + Borders.Top);
  CopyRect32(Classes.Point(X + Width - Borders.Right, Y), Source, TileRect);
  TileRect := Classes.Rect(SourceRect.Left, SourceRect.Bottom - Borders.Bottom, SourceRect.Left + Borders.Left, SourceRect.Bottom);
  CopyRect32(Classes.Point(X, Y + Height - Borders.Bottom), Source, TileRect);
  TileRect := Classes.Rect(SourceRect.Right - Borders.Right, SourceRect.Bottom - Borders.Bottom, SourceRect.Right, SourceRect.Bottom);
  CopyRect32(Classes.Point(X + Width - Borders.Right, Y + Height - Borders.Bottom), Source, TileRect);
  TileRect := Classes.Rect(SourceRect.Left + Borders.Left, SourceRect.Top, SourceRect.Right - Borders.Right, SourceRect.Top + Borders.Top);
  TilePatch(X + Borders.Left, Y, Width - Borders.Left - Borders.Right, Borders.Top, TileRect);
  TileRect := Classes.Rect(SourceRect.Left + Borders.Left, SourceRect.Bottom - Borders.Bottom, SourceRect.Right - Borders.Right, SourceRect.Bottom);
  TilePatch(X + Borders.Left, Y + Height - Borders.Bottom, Width - Borders.Left - Borders.Right, Borders.Bottom, TileRect);
  TileRect := Classes.Rect(SourceRect.Left, SourceRect.Top + Borders.Top, SourceRect.Left + Borders.Left, SourceRect.Bottom - Borders.Bottom);
  TilePatch(X, Y + Borders.Top, Borders.Left, Height - Borders.Top - Borders.Bottom, TileRect);
  TileRect := Classes.Rect(SourceRect.Right - Borders.Right, SourceRect.Top + Borders.Top, SourceRect.Right, SourceRect.Bottom - Borders.Bottom);
  TilePatch(X + Width - Borders.Right, Y + Borders.Top, Borders.Right, Height - Borders.Top - Borders.Bottom, TileRect);
  TileRect := Classes.Rect(SourceRect.Left + Borders.Left, SourceRect.Top + Borders.Top, SourceRect.Right - Borders.Right, SourceRect.Bottom - Borders.Bottom);
  TilePatch(X + Borders.Left, Y + Borders.Top, Width - Borders.Left - Borders.Right, Height - Borders.Top - Borders.Bottom, TileRect);
end;
{ @end $7BC2C0 }

{ @routine $7BC57C TGraphBufGR_RescaleWithAspect }
procedure TGraphBufGR.RescaleWithAspect(Width, Height: Cardinal; CropToAspect: Boolean; HorizontalAlign, VerticalAlign, Filter: Integer);
var
  Left, Top, CropWidth, CropHeight: Cardinal;
  Source, Dest: Pointer;
  SourcePitch, DestPitch: Integer;
  NewTexture: IDirect3DTexture9;
  Locked: TD3DLockedRect;
begin
  if (Width = Self.Width) and (Height = Self.Height) then Exit;
  Left := 0; Top := 0;
  if CropToAspect then
  begin
    CropWidth := Self.Width;
    CropHeight := Round((Height / Width) * Self.Width);
    if CropHeight > Self.Height then
    begin
      CropWidth := Round((Width / Height) * Self.Height);
      CropHeight := Self.Height;
    end;
    if HorizontalAlign = 1 then Left := (Self.Width - CropWidth) shr 1
    else if HorizontalAlign = 2 then Left := Self.Width - CropWidth
    else Left := 0;
    if VerticalAlign = 1 then Top := (Self.Height - CropHeight) shr 1
    else if VerticalAlign = 2 then Top := Self.Height - CropHeight
    else Top := 0;
    if ((Width = Self.Width) and (Height < Self.Height)) or
      ((Height = Self.Height) and (Width < Self.Width)) then
    begin
      Crop(Classes.Rect(Left, Top, Left + CropWidth, Top + CropHeight));
      Exit;
    end;
  end
  else
  begin
    CropWidth := Self.Width; CropHeight := Self.Height;
  end;
  if UseTexture and (BitsPerPixel = 32) then
  begin
    NewTexture := GR_CreateTexture(Width, Height, D3DFMT_A8R8G8B8, D3DPOOL_MANAGED);
    NewTexture.LockRect(0, Locked, nil, 0);
    Dest := Locked.Bits; DestPitch := Locked.Pitch;
  end
  else
  begin
    DestPitch := Width * BytesPerPixel;
    Dest := AllocEC(Height * DestPitch);
  end;
  if UsesTextureStorage and (Texture <> nil) then
  begin
    Texture.LockRect(0, Locked, nil, D3DLOCK_READONLY);
    Source := Locked.Bits; SourcePitch := Locked.Pitch;
  end
  else
  begin
    Source := Pixels; SourcePitch := PitchBytes;
  end;
  Ex_OKGF_Rescale(Dest, Width, Height, DestPitch,
    AddPointerOffset(Source, Top * SourcePitch + Left * BytesPerPixel), CropWidth, CropHeight, SourcePitch, BytesPerPixel, Filter);
  if UseTexture and (BitsPerPixel = 32) then
  begin
    if not KeepTextureUntilReplacement then Texture := nil;
    NewTexture.UnlockRect(0); Texture := NewTexture;
    TextureLocked := False; UsesTextureStorage := True; Pixels := nil;
  end
  else
  begin
    if StorageKind = 0 then FreeEC(Pixels);
    StorageKind := 0; Pixels := Dest; Texture := nil;
  end;
  Self.Width := Width; Self.Height := Height; PitchBytes := DestPitch;
end;
{ @end $7BC57C }

{ @routine $7BC834 TGraphBufGR_RescaleRGBA_HW }
procedure TGraphBufGR.RescaleRGBA_HW(Width, Height: Cardinal; CropToAspect: Boolean; HorizontalAlign, VerticalAlign: Integer);
var
  Left, Top, CropWidth, CropHeight: Cardinal;
  Dest: Pointer; DestPitch: Integer;
  Staging, DeviceTexture: IDirect3DTexture9;
  SourceSurface, TargetSurface: IDirect3DSurface9;
  Locked: TD3DLockedRect;
  SourceRect: TRect;
begin
  if (Width = Self.Width) and (Height = Self.Height) then Exit;
  if CropToAspect then
  begin
    CropWidth := Self.Width;
    CropHeight := Round((Height / Width) * Self.Width);
    if CropHeight > Self.Height then
    begin
      CropWidth := Round((Width / Height) * Self.Height);
      CropHeight := Self.Height;
    end;
    if HorizontalAlign = 1 then Left := (Self.Width - CropWidth) shr 1
    else if HorizontalAlign = 2 then Left := Self.Width - CropWidth
    else Left := 0;
    if VerticalAlign = 1 then Top := (Self.Height - CropHeight) shr 1
    else if VerticalAlign = 2 then Top := Self.Height - CropHeight
    else Top := 0;
    SourceRect := Classes.Rect(Left, Top, Left + CropWidth, Top + CropHeight);
    if ((Width = Self.Width) and (Height < Self.Height)) or
      ((Height = Self.Height) and (Width < Self.Width)) then
    begin
      Crop(SourceRect);
      Exit;
    end;
  end
  else SourceRect := Classes.Rect(0, 0, Self.Width, Self.Height);
  LockTexture(True);
  Direct3DDevice.CreateTexture(Self.Width, Self.Height, 1, 0, D3DFMT_A8R8G8B8, D3DPOOL_SYSTEMMEM, Staging, nil);
  Staging.LockRect(0, Locked, nil, 0);
  CopyMemory(Locked.Bits, Pixels, Self.Height * PitchBytes);
  Staging.UnlockRect(0);
  UnlockTexture;
  if UsesTextureStorage and (Texture <> nil) then Texture.UnlockRect(0);
  Direct3DDevice.CreateTexture(Self.Width, Self.Height, 1, 0, D3DFMT_A8R8G8B8, D3DPOOL_DEFAULT, DeviceTexture, nil);
  if Direct3DDevice.UpdateTexture(Staging, DeviceTexture) <> 0 then AppendLogLineThreadSafe('TGraphBufGR.RescaleRGBA_HW(...)::UpdateTexture fail');
  Staging := nil;
  Direct3DDevice.CreateRenderTarget(Width, Height, D3DFMT_A8R8G8B8, D3DMULTISAMPLE_NONE, 0, False, TargetSurface, nil);
  DeviceTexture.GetSurfaceLevel(0, SourceSurface);
  if Direct3DDevice.StretchRect(SourceSurface, @SourceRect, TargetSurface, nil, D3DTEXF_LINEAR) <> 0 then AppendLogLineThreadSafe('TGraphBufGR.RescaleRGBA_HW(...)::StretchRect fail');
  SourceSurface := nil; DeviceTexture := nil;
  Direct3DDevice.CreateTexture(Width, Height, 1, 0, D3DFMT_A8R8G8B8, D3DPOOL_SYSTEMMEM, Staging, nil);
  Staging.GetSurfaceLevel(0, SourceSurface);
  if Direct3DDevice.GetRenderTargetData(TargetSurface, SourceSurface) <> 0 then AppendLogLineThreadSafe('TGraphBufGR.RescaleRGBA_HW(...)::GetRenderTargetData fail');
  SourceSurface := nil; TargetSurface := nil;
  if UseTexture then
  begin
    if not KeepTextureUntilReplacement then Texture := nil;
    Texture := GR_CreateTexture(Width, Height, D3DFMT_A8R8G8B8, D3DPOOL_MANAGED);
    Texture.LockRect(0, Locked, nil, 0);
    Dest := Locked.Bits; DestPitch := Locked.Pitch; UsesTextureStorage := True;
  end
  else
  begin
    DestPitch := Width * SizeOf(TColorRGBA);
    Dest := AllocEC(Height * DestPitch);
  end;
  Staging.LockRect(0, Locked, nil, D3DLOCK_READONLY);
  CopyMemory(Dest, Locked.Bits, Height * DestPitch);
  Staging.UnlockRect(0); Staging := nil;
  if UsesTextureStorage then
  begin
    Texture.UnlockRect(0); TextureLocked := False;
  end;
  if not UseTexture then
  begin
    if StorageKind = 0 then FreeEC(Pixels);
    StorageKind := 0; Pixels := Dest;
  end;
  Self.Width := Width; Self.Height := Height; PitchBytes := DestPitch;
end;
{ @end $7BC834 }

{ @routine $7BCD34 TGraphBufGR_Crop }
procedure TGraphBufGR.Crop(Rect: TRect);
var Y, NewWidth, NewHeight: Integer; Source, Dest: Pointer; NewPitch: Integer;
  NewTexture: IDirect3DTexture9; Locked: TD3DLockedRect;
begin
  NewWidth := Rect.Right - Rect.Left; NewHeight := Rect.Bottom - Rect.Top;
  if (NewWidth <= 0) or (NewHeight <= 0) then Exit;
  if (Rect.Left < 0) or (Rect.Left >= Integer(Width)) or (Rect.Right > Integer(Width)) then Exit;
  if (Rect.Top < 0) or (Rect.Top >= Integer(Height)) or (Rect.Bottom > Integer(Height)) then Exit;
  if UseTexture then
  begin
    if BitsPerPixel = 16 then NewTexture := GR_CreateTexture(NewWidth, NewHeight, D3DFMT_R5G6B5, D3DPOOL_MANAGED)
    else if BitsPerPixel = 32 then NewTexture := GR_CreateTexture(NewWidth, NewHeight, D3DFMT_A8R8G8B8, D3DPOOL_MANAGED);
    NewTexture.LockRect(0, Locked, nil, 0);
    Dest := Locked.Bits; NewPitch := Locked.Pitch;
  end
  else
  begin
    NewPitch := NewWidth * BytesPerPixel;
    Dest := AllocEC(NewHeight * NewPitch);
  end;
  LockTexture(True);
  Source := AddPointerOffset(Pixels, Rect.Top * PitchBytes + Rect.Left * BytesPerPixel);
  Y := 0;
  while Y < NewHeight do
  begin
    CopyMemory(AddPointerOffset(Dest, Y * NewPitch), AddPointerOffset(Source, Y * PitchBytes), NewWidth * BytesPerPixel);
    Inc(Y);
  end;
  UnlockTexture;
  if UseTexture then
  begin
    NewTexture.UnlockRect(0);
    if not KeepTextureUntilReplacement then Texture := nil;
    Texture := NewTexture;
  end
  else
  begin
    if StorageKind = 0 then FreeEC(Pixels);
    StorageKind := 0; Pixels := Dest;
  end;
  Width := NewWidth; Height := NewHeight; PitchBytes := NewPitch;
end;
{ @end $7BCD34 }

{ @routine $7BCF18 TGraphBufGR_AdjustBrightness }
procedure TGraphBufGR.AdjustBrightness(Percent: Integer);
var X, Y, C, B, G, R: Integer; Pixel: PAnsiChar; Table: array[0..255] of SmallInt;
begin
  for C := Low(Table) to High(Table) do
  begin
    Table[C] := (Percent + 100) * C div 100;
    Table[C] := Max(0, Min(255, Table[C]));
  end;
  if BitsPerPixel = 16 then
  begin
    for Y := 0 to Height - 1 do
    begin
      Pixel := PAnsiChar(GetPixels) + PitchBytes * Y;
      for X := 0 to Width - 1 do
      begin
        C := PWord(Pixel)^;
        B := (C and 31) shl 3; G := (C shr 3) and $FC; R := (C shr 8) and $F8;
        B := Table[B]; G := Table[G]; R := Table[R];
        C := (B shr 3) or ((G shr 2) shl 5) or ((R shr 3) shl 11);
        PWord(Pixel)^ := C;
        Inc(Pixel, SizeOf(Word));
      end;
    end;
  end
  else if BitsPerPixel = 32 then
  begin
    for Y := 0 to Height - 1 do
    begin
      Pixel := PAnsiChar(GetPixels) + PitchBytes * Y;
      for X := 0 to Width - 1 do
      begin
        PByte(Pixel + 0)^ := Table[PByte(Pixel + 0)^];
        PByte(Pixel + 1)^ := Table[PByte(Pixel + 1)^];
        PByte(Pixel + 2)^ := Table[PByte(Pixel + 2)^];
        Inc(Pixel, SizeOf(TColorRGBA));
      end;
    end;
  end;
end;
{ @end $7BCF18 }

{ @routine $7BD088 TGraphBufGR_ConvertToGrayscale }
procedure TGraphBufGR.ConvertToGrayscale;
var X, Y: Integer; Pixel: PAnsiChar; C, R, G, B, RWeight, GWeight, BWeight: Cardinal;
begin
  if BitsPerPixel = 16 then
  begin
    RWeight := 19595; GWeight := 38469; BWeight := 7471;
    for Y := 0 to Height - 1 do
    begin
      Pixel := PAnsiChar(GetPixels) + PitchBytes * Y;
      for X := 0 to Width - 1 do
      begin
        C := PWord(Pixel)^;
        R := (C shr 11) and 31; G := ((C shr 5) and 63) shr 1; B := C and 31;
        R := (R * RWeight + G * GWeight + B * BWeight) shr 16;
        G := R * 2; B := R;
        C := (R shl 11) or (G shl 5) or B;
        PWord(Pixel)^ := C;
        Inc(Pixel, SizeOf(Word));
      end;
    end;
  end
  else if BitsPerPixel = 32 then
  begin
    for Y := 0 to Height - 1 do
    begin
      Pixel := PAnsiChar(GetPixels) + PitchBytes * Y;
      for X := 0 to Width - 1 do
      begin
        B := PByte(Pixel + 0)^;
        G := PByte(Pixel + 1)^;
        R := PByte(Pixel + 2)^;
        C := Trunc(R * 0.299 + G * 0.587 + B * 0.114);
        PByte(Pixel + 0)^ := C;
        PByte(Pixel + 1)^ := C;
        PByte(Pixel + 2)^ := C;
        Inc(Pixel, SizeOf(TColorRGBA));
      end;
    end;
  end;
end;
{ @end $7BD088 }

{ @routine $7BD2F4 TGraphBufGR_GetTexture }
function TGraphBufGR.GetTexture: IDirect3DTexture9;
var Locked: TD3DLockedRect; Y: Cardinal; RowBytes: Integer;

  // @nested $7BD254 CopyRgbToOpaqueRgba
  procedure CopyRgbToOpaqueRgba(Dest: Pointer; DestPitch: Integer; Source: Pointer; SourcePitch, Width, Height: Integer); // @addr $7BD254 @calls "0x007BD380"
  var X, Y: Integer;
  begin
    Y := 0;
    while Y < Height do
    begin
      X := 0;
      while X < Width do
      begin
        CopyMemory(AddPointerOffset(Dest, X * SizeOf(TColorRGBA)), AddPointerOffset(Source, X * SizeOf(TColorRGB)), SizeOf(TColorRGB));
        PByte(AddPointerOffset(Dest, X * SizeOf(TColorRGBA) + SizeOf(TColorRGB)))^ := 255;
        Inc(X);
      end;
      Dest := AddPointerOffset(Dest, DestPitch);
      Source := AddPointerOffset(Source, SourcePitch);
      Inc(Y);
    end;
  end;

begin
  if not UsesTextureStorage and (Texture = nil) then
  begin
    if BitsPerPixel = 24 then
    begin
      Texture := GR_CreateTexture(Width, Height, D3DFMT_A8R8G8B8, D3DPOOL_MANAGED);
      Texture.LockRect(0, Locked, nil, 0);
      CopyRgbToOpaqueRgba(Locked.Bits, Locked.Pitch, Pixels, PitchBytes, Width, Height);
      Texture.UnlockRect(0);
    end
    else
    begin
      if BitsPerPixel = 16 then Texture := GR_CreateTexture(Width, Height, D3DFMT_R5G6B5, D3DPOOL_MANAGED)
      else if BitsPerPixel = 32 then Texture := GR_CreateTexture(Width, Height, D3DFMT_A8R8G8B8, D3DPOOL_MANAGED);
      Texture.LockRect(0, Locked, nil, 0);
      RowBytes := Width * BytesPerPixel;
      Y := 0;
      while Y < Height do
      begin
        CopyMemory(AddPointerOffset(Locked.Bits, Locked.Pitch * Y), AddPointerOffset(Pixels, PitchBytes * Y), RowBytes);
        Inc(Y);
      end;
      Texture.UnlockRect(0);
    end;
  end;
  UnlockTexture;
  Result := Texture;
end;
{ @end $7BD2F4 }

{ @routine $7BD4C0 TGraphBufGR_LoadFromScreen }
procedure TGraphBufGR.LoadFromScreen(UnusedOption: Byte);
var
  Offscreen, RenderTarget: IDirect3DSurface9;
  Locked: TD3DLockedRect;
  Y: Cardinal;
  ErrorCode: Integer;
  Desc: TD3DSurfaceDesc;

  // @nested $7BD480 SetRowAlpha
  procedure SetRowAlpha(Pixels: Pointer; Count, Alpha: Integer); // @addr $7BD480
  var X: Integer;
  begin
    Alpha := Alpha and $FF;
    for X := 0 to Count - 1 do
      PByte(AddPointerOffset(Pixels, X * SizeOf(TColorRGBA) + SizeOf(TColorRGB)))^ := Alpha;
  end;

begin
  try
    if HardwareRenderingEnabled then
    begin
      ErrorCode := Direct3DDevice.GetRenderTarget(0, RenderTarget);
      if ErrorCode = 0 then
      begin
        ErrorCode := RenderTarget.GetDesc(Desc);
        if ErrorCode = 0 then
        begin
          ErrorCode := Direct3DDevice.CreateOffscreenPlainSurface(Desc.Width, Desc.Height, Desc.Format, D3DPOOL_SYSTEMMEM, Offscreen, nil);
          if ErrorCode = 0 then
          begin
            ErrorCode := Direct3DDevice.GetRenderTargetData(RenderTarget, Offscreen);
            if ErrorCode = 0 then
            begin
              Clear;
              Width := Desc.Width; Height := Desc.Height;
              BitsPerPixel := 32; BytesPerPixel := SizeOf(TColorRGBA);
              if UseTexture then
              begin
                Texture := GR_CreateTexture(GameScreenWidth, GameScreenHeight, D3DFMT_A8R8G8B8, D3DPOOL_MANAGED);
                UsesTextureStorage := True; LockTexture(False);
              end
              else
              begin
                PitchBytes := Width * SizeOf(TColorRGBA);
                Pixels := AllocEC(Height * PitchBytes);
              end;
              if Pixels <> nil then
              begin
                Offscreen.LockRect(Locked, nil, 0);
                for Y := 0 to Height - 1 do
                begin
                  CopyMemory(AddPointerOffset(Pixels, PitchBytes * Y), AddPointerOffset(Locked.Bits, Locked.Pitch * Y), Width * SizeOf(TColorRGBA));
                  SetRowAlpha(AddPointerOffset(Pixels, PitchBytes * Y), Width, 255);
                end;
                Offscreen.UnlockRect;
              end;
              UnlockTexture;
            end
            else raise Exception.Create('TGraphBufGR.LoadFromScreen()::GetRenderTargetData fail (' + IntToStr(ErrorCode) + ')');
            Offscreen := nil;
          end
          else raise Exception.Create('TGraphBufGR.LoadFromScreen()::CreateOffscreenPlainSurface fail (' + IntToStr(ErrorCode) + ')');
        end
        else raise Exception.Create('TGraphBufGR.LoadFromScreen()::GetDesc fail (' + IntToStr(ErrorCode) + ')');
        RenderTarget := nil;
      end
      else raise Exception.Create('TGraphBufGR.LoadFromScreen()::GetRenderTarget fail (' + IntToStr(ErrorCode) + ')');
    end
    else
    begin
      AllocateNative(GameScreenWidth, GameScreenHeight);
      try
        Ex_OKGR_Copy_XY_XY_WORD(GetPixels, PitchBytes, 0, 0, ScreenRenderBuffer.GetPixels,
          ScreenRenderBuffer.PitchBytes, 0, 0, GameScreenWidth, GameScreenHeight);
      except
        raise Exception.Create('Error in TGraphBufGR.LoadFromScreen()::OKGR_Copy_XY_XY_WORD');
      end;
    end;
  except
    Clear;
    AllocateNative(GameScreenWidth, GameScreenHeight);
  end;
end;
{ @end $7BD4C0 }

{ @routine $7BDA34 TGraphBufGR_LockTexture }
procedure TGraphBufGR.LockTexture(ReadOnly: Boolean);
var Locked: TD3DLockedRect;
begin
  if TextureLockedReadOnly and not ReadOnly then UnlockTexture;
  if TextureLocked then Exit;
  if not UsesTextureStorage or (Texture = nil) then
  begin
    TextureLocked := False;
    Exit;
  end;
  if ReadOnly then Texture.LockRect(0, Locked, nil, D3DLOCK_READONLY)
  else Texture.LockRect(0, Locked, nil, 0);
  Pixels := Locked.Bits; PitchBytes := Locked.Pitch;
  TextureLockedReadOnly := ReadOnly; TextureLocked := True;
end;
{ @end $7BDA34 }

{ @routine $7BDAB0 TGraphBufGR_UnlockTexture }
procedure TGraphBufGR.UnlockTexture;
begin
  if not TextureLocked then Exit;
  TextureLocked := False; TextureLockedReadOnly := False;
  if UsesTextureStorage and (Texture <> nil) then
  begin
    Pixels := nil;
    Texture.UnlockRect(0);
  end;
end;
{ @end $7BDAB0 }

{ @routine $7BDADC TGraphBufGR_ConvertBgraToRgb24 }
procedure TGraphBufGR.ConvertBgraToRgb24;
var NewPixels, Dest, Source: Pointer; NewPitch: Integer; X, Y: Cardinal;
begin
  if Width < 1 then Exit;
  if Height < 1 then Exit;
  LockTexture(True);
  NewPitch := Width * SizeOf(TColorRGB);
  NewPixels := AllocEC(NewPitch * Height);
  Dest := NewPixels;
  Source := Pixels;
  Y := 0;
  while Y < Height do
  begin
    X := 0;
    while X < Width do
    begin
      PColorRGB(AddPointerOffset(Dest, X * SizeOf(TColorRGB))).R :=
        PByte(AddPointerOffset(Source, X * SizeOf(TColorBGRA) + 2))^;
      PByte(AddPointerOffset(Dest, X * SizeOf(TColorRGB) + 1))^ :=
        PByte(AddPointerOffset(Source, X * SizeOf(TColorBGRA) + 1))^;
      PByte(AddPointerOffset(Dest, X * SizeOf(TColorRGB) + 2))^ :=
        PColorBGRA(AddPointerOffset(Source, X * SizeOf(TColorBGRA))).B;
      Inc(X);
    end;
    Dest := AddPointerOffset(Dest, NewPitch);
    Source := AddPointerOffset(Source, PitchBytes);
    Inc(Y);
  end;
  UnlockTexture;
  if UsesTextureStorage then
  begin
    Texture := nil;
    UsesTextureStorage := False;
  end
  else if (StorageKind = 0) and (Pixels <> nil) then FreeEC(Pixels);
  Pixels := NewPixels;
  PitchBytes := NewPitch;
  BitsPerPixel := 24;
  BytesPerPixel := 3;
end;
{ @end $7BDADC }

{ @routine $7BDCA0 TGraphBufGR_DrawAntialiasedCircle16 }
procedure TGraphBufGR.DrawAntialiasedCircle16(Center: TPoint; Radius: Integer; Color: Cardinal; Clip: TRect);
var X, Y, SignX, SignY, Quadrant: Integer; PreviousCoverage, Coverage: Single; PreviousX: Integer;

  // @nested $7BDC60 PlotCirclePixel16
  procedure PlotCirclePixel16(X, Y, Alpha: Integer); // @addr $7BDC60 @calls "0x007BDD19,0x007BDD37,0x007BDE07,0x007BDE36,0x007BDE67,0x007BDE91"
  begin
    if (X >= Clip.Left) and (X < Clip.Right) and (Y >= Clip.Top) and (Y < Clip.Bottom) then
      BlendPixel16(X, Y, Color, Alpha);
  end;

begin
  X := Radius;
  PreviousX := Radius;
  Y := 0;
  PreviousCoverage := 0;
  Quadrant := 0;
  while Quadrant < 4 do
  begin
    SignX := 2 * (Quadrant mod 2) - 1;
    SignY := 2 * (Quadrant div 2 mod 2) - 1;
    PlotCirclePixel16(Center.X + SignX * X, Center.Y + SignY * Y, 255);
    PlotCirclePixel16(Center.X + SignX * Y, Center.Y + SignY * X, 255);
    Inc(Quadrant);
  end;
  while X > Y do
  begin
    Inc(Y);
    Coverage := Sqrt(Sqr(Radius) - Sqr(Y));
    Coverage := Ceil(Coverage) - Coverage;
    if Coverage < PreviousCoverage then Dec(X);
    if X < Y then Break;
    if (X = Y) and (PreviousX = X) then Break;
    Quadrant := 0;
    while Quadrant < 4 do
    begin
      SignX := 2 * (Quadrant mod 2) - 1;
      SignY := 2 * (Quadrant div 2 mod 2) - 1;
      PlotCirclePixel16(Center.X + SignX * X, Center.Y + SignY * Y, Trunc((1 - Coverage) * 255));
      PlotCirclePixel16(Center.X + SignX * Y, Center.Y + SignY * X, Trunc((1 - Coverage) * 255));
      if X - 1 >= Y then
      begin
        PlotCirclePixel16(Center.X + (X - 1) * SignX, Center.Y + SignY * Y, Trunc(255 * Coverage));
        PlotCirclePixel16(Center.X + SignX * Y, Center.Y + (X - 1) * SignY, Trunc(255 * Coverage));
      end;
      Inc(Quadrant);
    end;
    PreviousCoverage := Coverage;
    PreviousX := X;
  end;
end;
{ @end $7BDCA0 }

{ @routine $7BDF34 TGraphBufGR_DrawAntialiasedLine16 }
procedure TGraphBufGR.DrawAntialiasedLine16(X1, Y1, X2, Y2: Integer; Color: Cardinal; Alpha: Integer; Clip: TRect);
var
  Slope, DX, DY, Gap, EndX, EndY, InterY, Coverage1, Coverage2: Double;
  X, FirstX, LastX, FirstY, LastY: Integer;
  Steep: Boolean;
  Temp, StartX, StartY, FinishX, FinishY: Double;

  // @nested $7BDEC4 LineFraction16
  function LineFraction16(Value: Double): Double; // @addr $7BDEC4 @calls "0x007BE142,0x007BE17F,0x007BE197,0x007BE2A9,0x007BE2EF,0x007BE304,0x007BE40B,0x007BE423"
  begin
    Result := Value - Floor(Value);
  end;

  // @nested $7BDEF0 PlotLinePixel16
  procedure PlotLinePixel16(X, Y, Alpha: Integer); // @addr $7BDEF0 @calls "0x007BE1CB,0x007BE1F4,0x007BE21E,0x007BE247,0x007BE342,0x007BE378,0x007BE3B1,0x007BE3E9,0x007BE458,0x007BE482,0x007BE4AD,0x007BE4D7"
  begin
    if (X >= Clip.Left) and (X < Clip.Right) and (Y >= Clip.Top) and (Y < Clip.Bottom) and (Alpha > 0) then
      BlendPixel16(X, Y, Color, Alpha);
  end;

begin
  StartX := X1; StartY := Y1; FinishX := X2; FinishY := Y2;
  DX := FinishX - StartX; DY := FinishY - StartY;
  if (DX = 0) and (DY = 0) then Exit;
  if Abs(DX) > Abs(DY) then Steep := False
  else
  begin
    Steep := True;
    Temp := StartX; StartX := StartY; StartY := Temp;
    Temp := FinishX; FinishX := FinishY; FinishY := Temp;
    Temp := DX; DX := DY; DY := Temp;
  end;
  if StartX > FinishX then
  begin
    Temp := StartX; StartX := FinishX; FinishX := Temp;
    Temp := StartY; StartY := FinishY; FinishY := Temp;
    DX := FinishX - StartX; DY := FinishY - StartY;
  end;
  Slope := DY / DX;
  EndX := Floor(StartX + 0.5);
  EndY := StartY + (EndX - StartX) * Slope;
  Gap := 1 - LineFraction16(StartX + 0.5);
  FirstX := Floor(StartX + 0.5); FirstY := Floor(EndY);
  Coverage1 := (1 - LineFraction16(EndY)) * Gap;
  Coverage2 := LineFraction16(EndY) * Gap;
  if Steep then
  begin
    PlotLinePixel16(FirstY, FirstX, Ceil(Alpha * Coverage1));
    PlotLinePixel16(FirstY + 1, FirstX, Ceil(Alpha * Coverage2));
  end
  else
  begin
    PlotLinePixel16(FirstX, FirstY, Ceil(Alpha * Coverage1));
    PlotLinePixel16(FirstX, FirstY + 1, Ceil(Alpha * Coverage2));
  end;
  X := FirstX + 1;
  InterY := EndY + Slope;
  EndX := Floor(FinishX + 0.5);
  EndY := FinishY + (EndX - FinishX) * Slope;
  Gap := 1 - LineFraction16(FinishX - 0.5);
  LastX := Floor(FinishX + 0.5); LastY := Floor(EndY);
  while LastX - 1 >= X do
  begin
    Coverage1 := 1 - LineFraction16(InterY); Coverage2 := LineFraction16(InterY);
    if Steep then
    begin
      PlotLinePixel16(Floor(InterY), X, Ceil(Alpha * Coverage1));
      PlotLinePixel16(Floor(InterY) + 1, X, Ceil(Alpha * Coverage2));
    end
    else
    begin
      PlotLinePixel16(X, Floor(InterY), Ceil(Alpha * Coverage1));
      PlotLinePixel16(X, Floor(InterY) + 1, Ceil(Alpha * Coverage2));
    end;
    InterY := InterY + Slope;
    Inc(X);
  end;
  Coverage1 := (1 - LineFraction16(EndY)) * Gap;
  Coverage2 := LineFraction16(EndY) * Gap;
  if Steep then
  begin
    PlotLinePixel16(LastY, LastX, Ceil(Alpha * Coverage1));
    PlotLinePixel16(LastY + 1, LastX, Ceil(Alpha * Coverage2));
  end
  else
  begin
    PlotLinePixel16(LastX, LastY, Ceil(Alpha * Coverage1));
    PlotLinePixel16(LastX, LastY + 1, Ceil(Alpha * Coverage2));
  end;
end;
{ @end $7BDF34 }

end.
