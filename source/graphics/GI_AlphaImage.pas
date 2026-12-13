unit GI_AlphaImage;

interface

uses Classes, EC_BlockPar, EC_CacheAlphaBitmap, GI_Main, GI_MessageLoop, Types;

type
  TAlphaImageGI = class(TObjectGI) // @size 0x128
  public
    ImageCache: TCAlphaBitmapControlEC; // @offset 0x120
    ImageKindX: TImageKindXGI; // @offset 0x124
    ImageKindY: TImageKindYGI; // @offset 0x125

    constructor Create(Owner: TObjectGI); // @addr 0x004855A4
    destructor Destroy; override; // @addr 0x00485614
    procedure Clear; override; // @addr 0x0048564C
    procedure SetImagePath(const ImagePath: WideString); // @addr 0x00485660
    property Image: WideString write SetImagePath;
    function GetContentSize: TPoint; // @addr 0x00485694
    procedure SetImageKindX(Value: TImageKindXGI); // @addr 0x004856EC
    property KindX: TImageKindXGI read ImageKindX write SetImageKindX;
    procedure SetImageKindY(Value: TImageKindYGI); // @addr 0x0048570C
    property KindY: TImageKindYGI read ImageKindY write SetImageKindY;
    function HitTestPixel(Point: TPoint): Boolean; // @addr 0x0048572C @note "Black pixels do not count as hits."
    procedure LoadFromConfigPath(const Path: WideString); override; // @addr 0x00485978
    procedure LoadFromBlock(Block: TBlockParEC); override; // @addr 0x00485C44
    procedure Draw(ClipRect: TRect); override; // @addr 0x00485EEC
    procedure QueueImageLoad(PendingLoads: TList); override; // @addr 0x00486180
  end;

implementation

uses EC_Str, EC_Mem, GlobalsV, GR_Main, GR_DX, SysUtils;


{ @routine $4855A4 TAlphaImageGI_Create }
constructor TAlphaImageGI.Create(Owner: TObjectGI);
begin
  inherited Create(Owner);
  ImageCache := TCAlphaBitmapControlEC.Create;
  GlobalCache.ResetControl(ImageCache);
  ImageKindX := image_x_center;
  ImageKindY := image_y_center;
end;
{ @end $4855A4 }

{ @routine $485614 TAlphaImageGI_Destroy }
destructor TAlphaImageGI.Destroy;
begin
  ImageCache.Free;
  ImageCache := nil;
  inherited Destroy;
end;
{ @end $485614 }

{ @routine $48564C TAlphaImageGI_Clear }
procedure TAlphaImageGI.Clear;
begin
  ImageKindX := image_x_center;
  ImageKindY := image_y_center;
  inherited Clear;
end;
{ @end $48564C }

{ @routine $485660 TAlphaImageGI_SetImagePath }
procedure TAlphaImageGI.SetImagePath(const ImagePath: WideString);
begin
  if ImageCache.CacheKey = ImagePath then Exit;
  Invalidate;
  ImageCache.SetCacheKey(ImagePath);
end;
{ @end $485660 }

{ @routine $485694 TAlphaImageGI_GetContentSize }
function TAlphaImageGI.GetContentSize: TPoint;
var Bitmap: TCAlphaBitmapEC;
begin
  Bitmap := AcquireOrCreateAlphaBitmap(ImageCache);
  try
    Result := Bitmap.PixelSize;
  finally
    ImageCache.Release;
  end;
end;
{ @end $485694 }

{ @routine $4856EC TAlphaImageGI_SetImageKindX }
procedure TAlphaImageGI.SetImageKindX(Value: TImageKindXGI);
begin
  if ImageKindX = Value then Exit;
  ImageKindX := Value;
  Invalidate;
end;
{ @end $4856EC }

{ @routine $48570C TAlphaImageGI_SetImageKindY }
procedure TAlphaImageGI.SetImageKindY(Value: TImageKindYGI);
begin
  if ImageKindY = Value then Exit;
  ImageKindY := Value;
  Invalidate;
end;
{ @end $48570C }

{ @routine $48572C TAlphaImageGI_HitTestPixel }
function TAlphaImageGI.HitTestPixel(Point: TPoint): Boolean;
var Bitmap: TCAlphaBitmapEC; Width, Height, Left, Right, X, Top, Bottom, Y: Integer; Pixel: Cardinal; Pixels: Pointer; Clip: TRect;
begin
  Result := False;
  Pixel := 0;
  Clip.Left := Point.X;
  Clip.Top := Point.Y;
  Clip.Right := Point.X + 1;
  Clip.Bottom := Point.Y + 1;
  Bitmap := AcquireOrCreateAlphaBitmap(ImageCache);
  try
  Width := Bitmap.PixelSize.X;
  Height := Bitmap.PixelSize.Y;
  if ImageKindX = image_x_tile_left then
  begin
    Left := HitTestBounds.Left;
    Right := HitTestBounds.Right;
  end
  else if ImageKindX = image_x_tile_right then
  begin
    Right := HitTestBounds.Right;
    Left := Right;
    while Left > Clip.Left do Dec(Left, Width);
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
    while Top > Clip.Top do Dec(Top, Height);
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
  Pixels := AddPointerOffset(@Pixel, -(ScreenRenderBuffer.PitchBytes * Point.Y + Point.X * SizeOf(Word)));
  Y := Top;
  while (Y < Bottom) and (Pixel = 0) do
  begin
    X := Left;
    while (X < Right) and (Pixel = 0) do
    begin
      Bitmap.Draw16(Pixels, ScreenRenderBuffer.PitchBytes, X, Y, Clip);
      Inc(X, Width);
    end;
    Inc(Y, Height);
  end;
  finally
    ImageCache.Release;
  end;
  Result := Pixel <> 0;
end;
{ @end $48572C }

{ @routine $485978 TAlphaImageGI_LoadFromConfigPath }
procedure TAlphaImageGI.LoadFromConfigPath(const Path: WideString);
var Block: TBlockParEC; Bitmap: TCAlphaBitmapEC; Text: WideString;
begin
  inherited LoadFromConfigPath(Path);
  Block := UiStyleConfig.GetBlockByPath(Path);
  if Block.CountParams('Image') > 0 then
  begin
  ImageCache.SetCacheKey(Block.GetParam('Image'));
  Bitmap := AcquireOrCreateAlphaBitmap(ImageCache);
  try
    SetSize(Bitmap.PixelSize);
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
  if Block.CountParams('AlignX') > 0 then KindX := ParseImageKindXName(Block.GetParam('AlignX'));
  if Block.CountParams('AlignY') > 0 then KindY := ParseImageKindYName(Block.GetParam('AlignY'));
end;
{ @end $485978 }

{ @routine $485C44 TAlphaImageGI_LoadFromBlock }
procedure TAlphaImageGI.LoadFromBlock(Block: TBlockParEC);
var Bitmap: TCAlphaBitmapEC; Text: WideString;
begin
  inherited LoadFromBlock(Block);
  ImageCache.SetCacheKey(Block.GetParam('Image'));
  Bitmap := AcquireOrCreateAlphaBitmap(ImageCache);
  try
    SetSize(Bitmap.PixelSize);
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
  if Block.CountParams('AlignX') > 0 then KindX := ParseImageKindXName(Block.GetParam('AlignX'));
  if Block.CountParams('AlignY') > 0 then KindY := ParseImageKindYName(Block.GetParam('AlignY'));
end;
{ @end $485C44 }

{ @routine $485EEC TAlphaImageGI_Draw }
procedure TAlphaImageGI.Draw(ClipRect: TRect);
var Bitmap: TCAlphaBitmapEC; Width, Height, Left, Right, X, Top, Bottom, Y: Integer;
begin
  Bitmap := AcquireOrCreateAlphaBitmap(ImageCache);
  try
  Width := Bitmap.PixelSize.X;
  Height := Bitmap.PixelSize.Y;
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
      DrawTexture(Bitmap.GetTexture, X, Y, 255, RgbWhite, @ClipRect, False, False);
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
      Bitmap.Draw16(ScreenRenderBuffer.GetPixels, ScreenRenderBuffer.PitchBytes, X, Y, ClipRect);
      Inc(X, Width);
    end;
    Inc(Y, Height);
  end;
  end;
  finally
    ImageCache.Release;
  end;
end;
{ @end $485EEC }

{ @routine $486180 TAlphaImageGI_QueueImageLoad }
procedure TAlphaImageGI.QueueImageLoad(PendingLoads: TList);
begin
  ImageCache.QueueLoadIfMissing(PendingLoads);
end;
{ @end $486180 }

end.
