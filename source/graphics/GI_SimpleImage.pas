unit GI_SimpleImage;

interface

uses Classes, EC_BlockPar, EC_CacheBitmap, GI_Main, GI_MessageLoop, Types;

type
  TSimpleImageGI = class(TObjectGI) // @size 0x128
  public
    ImageCache: TCBitmapControlEC; // @offset 0x120
    ImageKindX: TImageKindXGI; // @offset 0x124
    ImageKindY: TImageKindYGI; // @offset 0x125
    HalfAlphaValue: Boolean; // @offset 0x126
    SourceRGBA: Boolean; // @offset 0x127

    constructor Create(Owner: TObjectGI); // @addr 0x00482C08
    destructor Destroy; override; // @addr 0x00482C80
    procedure Clear; override; // @addr 0x00482CB8 @note "Preserves the cache control and its key."
    procedure SetImagePath(const ImagePath: WideString); // @addr 0x00482CDC @note "The RGBA key suffix enables SourceRGBA; keys shorter than four characters preserve the previous flag."
    property Image: WideString write SetImagePath;
    function GetContentSize: TPoint; // @addr 0x00482D80
    procedure SetImageKindX(Value: TImageKindXGI); // @addr 0x00482DE4
    property KindX: TImageKindXGI read ImageKindX write SetImageKindX;
    procedure SetImageKindY(Value: TImageKindYGI); // @addr 0x00482E04
    property KindY: TImageKindYGI read ImageKindY write SetImageKindY;
    procedure SetHalfAlpha(Value: Boolean); // @addr 0x00482E24
    property HalfAlpha: Boolean read HalfAlphaValue write SetHalfAlpha;
    procedure LoadFromConfigPath(const Path: WideString); override; // @addr 0x00482E44 @note "Image is optional."
    procedure LoadFromBlock(Block: TBlockParEC); override; // @addr 0x004830E4 @note "Requires Image; does not update SourceRGBA from the key suffix."
    procedure Draw(ClipRect: TRect); override; // @addr 0x00483364 @note "CenterFill is unimplemented on both axes."
    procedure QueueImageLoad(PendingLoads: TList); override; // @addr 0x00483664
  end;

implementation

uses EC_Str, EC_Mem, GlobalsV, GR_Main, GR_DX, SysUtils;


{ @routine $482C08 TSimpleImageGI_Create }
constructor TSimpleImageGI.Create(Owner: TObjectGI);
begin
  inherited Create(Owner);
  ImageCache := TCBitmapControlEC.Create;
  GlobalCache.ResetControl(ImageCache);
  ImageKindX := image_x_center;
  ImageKindY := image_y_center;
  HalfAlphaValue := False;
end;
{ @end $482C08 }

{ @routine $482C80 TSimpleImageGI_Destroy }
destructor TSimpleImageGI.Destroy;
begin
  ImageCache.Free;
  ImageCache := nil;
  inherited Destroy;
end;
{ @end $482C80 }

{ @routine $482CB8 TSimpleImageGI_Clear }
procedure TSimpleImageGI.Clear;
begin
  ImageKindX := image_x_center;
  ImageKindY := image_y_center;
  HalfAlphaValue := False;
  SourceRGBA := False;
  inherited Clear;
end;
{ @end $482CB8 }

{ @routine $482CDC TSimpleImageGI_SetImagePath }
procedure TSimpleImageGI.SetImagePath(const ImagePath: WideString);
begin
  Invalidate;
  ImageCache.SetCacheKey(ImagePath);
  if Length(ImagePath) >= 4 then SourceRGBA := Copy(ImagePath, Length(ImagePath) - 4 + 1, 4) = 'RGBA';
end;
{ @end $482CDC }

{ @routine $482D80 TSimpleImageGI_GetContentSize }
function TSimpleImageGI.GetContentSize: TPoint;
var Bitmap: TCBitmapEC;
begin
  Bitmap := AcquireOrCreateBitmap(ImageCache);
  try
    Result := Classes.Point(Bitmap.Bitmap.Width, Bitmap.Bitmap.Height);
  finally
    ImageCache.Release;
  end;
end;
{ @end $482D80 }

{ @routine $482DE4 TSimpleImageGI_SetImageKindX }
procedure TSimpleImageGI.SetImageKindX(Value: TImageKindXGI);
begin
  if ImageKindX = Value then Exit;
  ImageKindX := Value;
  Invalidate;
end;
{ @end $482DE4 }

{ @routine $482E04 TSimpleImageGI_SetImageKindY }
procedure TSimpleImageGI.SetImageKindY(Value: TImageKindYGI);
begin
  if ImageKindY = Value then Exit;
  ImageKindY := Value;
  Invalidate;
end;
{ @end $482E04 }

{ @routine $482E24 TSimpleImageGI_SetHalfAlpha }
procedure TSimpleImageGI.SetHalfAlpha(Value: Boolean);
begin
  if HalfAlphaValue = Value then Exit;
  HalfAlphaValue := Value;
  Invalidate;
end;
{ @end $482E24 }

{ @routine $482E44 TSimpleImageGI_LoadFromConfigPath }
procedure TSimpleImageGI.LoadFromConfigPath(const Path: WideString);
var Block: TBlockParEC; Bitmap: TCBitmapEC; Text: WideString;
begin
  inherited LoadFromConfigPath(Path);
  Block := UiStyleConfig.GetBlockByPath(Path);
  if Block.CountParams('Image') > 0 then
  begin
  ImageCache.SetCacheKey(Block.GetParam('Image'));
  Bitmap := AcquireOrCreateBitmap(ImageCache);
  try
    SetSize(Classes.Point(Bitmap.Bitmap.Width, Bitmap.Bitmap.Height));
  finally
    ImageCache.Release;
  end;
  end;
  if Block.CountParams('Size') > 0 then
  begin
    Text := Block.GetParam('Size');
    SetSize(Classes.Point(StrToInt(ExtractDelimitedPartW(Text, 0, ',')), StrToInt(ExtractDelimitedPartW(Text, 1, ','))));
  end;
  if Block.CountParams('KindX') > 0 then KindX := ParseImageKindXName(Block.GetParam('KindX'));
  if Block.CountParams('KindY') > 0 then KindY := ParseImageKindYName(Block.GetParam('KindY'));
  if Block.CountParams('HalfAlpha') > 0 then HalfAlpha := ParseEnabledNameGI(Block.GetParam('HalfAlpha'));
end;
{ @end $482E44 }

{ @routine $4830E4 TSimpleImageGI_LoadFromBlock }
procedure TSimpleImageGI.LoadFromBlock(Block: TBlockParEC);
var Bitmap: TCBitmapEC; Text: WideString;
begin
  inherited LoadFromBlock(Block);
  ImageCache.SetCacheKey(Block.GetParam('Image'));
  Bitmap := AcquireOrCreateBitmap(ImageCache);
  try
    SetSize(Classes.Point(Bitmap.Bitmap.Width, Bitmap.Bitmap.Height));
  finally
    ImageCache.Release;
  end;
  if Block.CountParams('Size') > 0 then
  begin
    Text := Block.GetParam('Size');
    SetSize(Classes.Point(StrToInt(ExtractDelimitedPartW(Text, 0, ',')), StrToInt(ExtractDelimitedPartW(Text, 1, ','))));
  end;
  if Block.CountParams('KindX') > 0 then KindX := ParseImageKindXName(Block.GetParam('KindX'));
  if Block.CountParams('KindY') > 0 then KindY := ParseImageKindYName(Block.GetParam('KindY'));
  if Block.CountParams('HalfAlpha') > 0 then HalfAlpha := ParseEnabledNameGI(Block.GetParam('HalfAlpha'));
end;
{ @end $4830E4 }

{ @routine $483364 TSimpleImageGI_Draw }
procedure TSimpleImageGI.Draw(ClipRect: TRect);
var Bitmap: TCBitmapEC; Width, Height, Left, Right, X, Top, Bottom, Y: Integer;
begin
  Bitmap := AcquireOrCreateBitmap(ImageCache);
  try
  Width := Bitmap.Bitmap.Width;
  Height := Bitmap.Bitmap.Height;
  if ImageKindX = image_x_tile_left then
  begin
    Left := HitTestBounds.Left;
    Right := HitTestBounds.Right;
  end
  else if ImageKindX = image_x_tile_right then
  begin
    Right := HitTestBounds.Right;
    Left := Right;
    while Left > ClipRect.Left do Dec(Left, Width);
  end
  else if ImageKindX = image_x_left then
  begin
    Left := HitTestBounds.Left;
    Right := Left + Width;
  end
  else if ImageKindX = image_x_right then
  begin
    Right := HitTestBounds.Right;
    Left := Right - Width;
  end
  else if ImageKindX = image_x_center then
  begin
    Left := (HitTestBounds.Right - HitTestBounds.Left) div 2 + HitTestBounds.Left - Width div 2;
    Right := Left + Width;
  end
  else begin Exit; end;
  if ImageKindY = image_y_tile_top then
  begin
    Top := HitTestBounds.Top;
    Bottom := HitTestBounds.Bottom;
  end
  else if ImageKindY = image_y_tile_bottom then
  begin
    Bottom := HitTestBounds.Bottom;
    Top := Bottom;
    while Top > ClipRect.Top do Dec(Top, Height);
  end
  else if ImageKindY = image_y_top then
  begin
    Top := HitTestBounds.Top;
    Bottom := Top + Height;
  end
  else if ImageKindY = image_y_bottom then
  begin
    Bottom := HitTestBounds.Bottom;
    Top := Bottom - Height;
  end
  else if ImageKindY = image_y_center then
  begin
    Top := (HitTestBounds.Bottom - HitTestBounds.Top) div 2 + HitTestBounds.Top - Height div 2;
    Bottom := Top + Height;
  end
  else begin Exit; end;
  if HardwareRenderingEnabled then
  begin
  Y := Top;
  while (Y < Bottom) do
  begin
    X := Left;
    while (X < Right) do
    begin
      DrawTexture(Bitmap.Bitmap.GetTexture, X, Y, 255, RgbWhite, @ClipRect, False, False);
      Inc(X, Width);
    end;
    Inc(Y, Height);
  end;
  end
  else if SourceRGBA then
  begin
  Y := Top;
  while (Y < Bottom) do
  begin
    X := Left;
    while (X < Right) do
    begin
      DrawAlphaGraphBuffer16Clipped(ScreenRenderBuffer.GetPixels, ScreenRenderBuffer.PitchBytes, X, Y, Bitmap.Bitmap, ClipRect);
      Inc(X, Width);
    end;
    Inc(Y, Height);
  end;
  end
  else
  begin
  Y := Top;
  while (Y < Bottom) do
  begin
    X := Left;
    while (X < Right) do
    begin
      CopyGraphBuffer16Clipped(ScreenRenderBuffer.GetPixels, ScreenRenderBuffer.PitchBytes, X, Y, Bitmap.Bitmap, ClipRect, HalfAlphaValue, False);
      Inc(X, Width);
    end;
    Inc(Y, Height);
  end;
  end;
  finally
    ImageCache.Release;
  end;
end;
{ @end $483364 }

{ @routine $483664 TSimpleImageGI_QueueImageLoad }
procedure TSimpleImageGI.QueueImageLoad(PendingLoads: TList);
begin
  ImageCache.QueueLoadIfMissing(PendingLoads);
end;
{ @end $483664 }

end.
