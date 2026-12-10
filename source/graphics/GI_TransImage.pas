unit GI_TransImage;

interface

uses Classes, EC_BlockPar, EC_CacheTBitmap, GI_Main, GI_MessageLoop, Types;

type
  TTransImageGI = class(TObjectGI) // @size 0x128
  public
    ImageCache: TCTBitmapControlEC; // @offset 0x120
    ImageKindX: TImageKindXGI; // @offset 0x124
    ImageKindY: TImageKindYGI; // @offset 0x125
    HalfAlphaValue: Boolean; // @offset 0x126

    constructor Create(Owner: TObjectGI); // @addr 0x00483794
    destructor Destroy; override; // @addr 0x00483804
    procedure Clear; override; // @addr 0x0048383C @note "Preserves HalfAlphaValue and the cache key."
    procedure SetImagePath(const ImagePath: WideString); // @addr 0x00483850
    property Image: WideString write SetImagePath;
    function GetContentSize: TPoint; // @addr 0x00483884
    procedure SetImageKindX(Value: TImageKindXGI); // @addr 0x004838DC
    property KindX: TImageKindXGI read ImageKindX write SetImageKindX;
    procedure SetImageKindY(Value: TImageKindYGI); // @addr 0x004838FC
    property KindY: TImageKindYGI read ImageKindY write SetImageKindY;
    procedure SetHalfAlpha(Value: Boolean); // @addr 0x0048391C
    property HalfAlpha: Boolean read HalfAlphaValue write SetHalfAlpha;
    procedure LoadFromConfigPath(const Path: WideString); override; // @addr 0x0048393C
    procedure LoadFromBlock(Block: TBlockParEC); override; // @addr 0x00483BC4
    procedure Draw(ClipRect: TRect); override; // @addr 0x00483E2C
    procedure QueueImageLoad(PendingLoads: TList); override; // @addr 0x00484058
  end;

implementation

uses EC_Str, EC_Mem, GlobalsV, GR_Main, GR_DX, SysUtils;


{ @routine $483794 TTransImageGI_Create }
constructor TTransImageGI.Create(Owner: TObjectGI);
begin
  inherited Create(Owner);
  ImageCache := TCTBitmapControlEC.Create;
  GlobalCache.ResetControl(ImageCache);
  ImageKindX := image_x_center;
  ImageKindY := image_y_center;
end;
{ @end $483794 }

{ @routine $483804 TTransImageGI_Destroy }
destructor TTransImageGI.Destroy;
begin
  ImageCache.Free;
  ImageCache := nil;
  inherited Destroy;
end;
{ @end $483804 }

{ @routine $48383C TTransImageGI_Clear }
procedure TTransImageGI.Clear;
begin
  ImageKindX := image_x_center;
  ImageKindY := image_y_center;
  inherited Clear;
end;
{ @end $48383C }

{ @routine $483850 TTransImageGI_SetImagePath }
procedure TTransImageGI.SetImagePath(const ImagePath: WideString);
begin
  if ImageCache.CacheKey = ImagePath then Exit;
  Invalidate;
  ImageCache.SetCacheKey(ImagePath);
end;
{ @end $483850 }

{ @routine $483884 TTransImageGI_GetContentSize }
function TTransImageGI.GetContentSize: TPoint;
var Bitmap: TCTBitmapEC;
begin
  Bitmap := AcquireCachedTransBitmap(ImageCache);
  try
    Result := Bitmap.PixelSize;
  finally
    ImageCache.Release;
  end;
end;
{ @end $483884 }

{ @routine $4838DC TTransImageGI_SetImageKindX }
procedure TTransImageGI.SetImageKindX(Value: TImageKindXGI);
begin
  if ImageKindX = Value then Exit;
  ImageKindX := Value;
  Invalidate;
end;
{ @end $4838DC }

{ @routine $4838FC TTransImageGI_SetImageKindY }
procedure TTransImageGI.SetImageKindY(Value: TImageKindYGI);
begin
  if ImageKindY = Value then Exit;
  ImageKindY := Value;
  Invalidate;
end;
{ @end $4838FC }

{ @routine $48391C TTransImageGI_SetHalfAlpha }
procedure TTransImageGI.SetHalfAlpha(Value: Boolean);
begin
  if HalfAlphaValue = Value then Exit;
  HalfAlphaValue := Value;
  Invalidate;
end;
{ @end $48391C }

{ @routine $48393C TTransImageGI_LoadFromConfigPath }
procedure TTransImageGI.LoadFromConfigPath(const Path: WideString);
var Block: TBlockParEC; Bitmap: TCTBitmapEC; Text: WideString;
begin
  inherited LoadFromConfigPath(Path);
  Block := UiStyleConfig.GetBlockByPath(Path);
  if Block.CountParams('Image') > 0 then
  begin
    ImageCache.SetCacheKey(Block.GetParam('Image'));
    Bitmap := AcquireCachedTransBitmap(ImageCache);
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
  if Block.CountParams('HalfAlpha') > 0 then HalfAlpha := ParseEnabledNameGI(Block.GetParam('HalfAlpha'));
end;
{ @end $48393C }

{ @routine $483BC4 TTransImageGI_LoadFromBlock }
procedure TTransImageGI.LoadFromBlock(Block: TBlockParEC);
var Bitmap: TCTBitmapEC; Text: WideString;
begin
  inherited LoadFromBlock(Block);
  ImageCache.SetCacheKey(Block.GetParam('Image'));
  Bitmap := AcquireCachedTransBitmap(ImageCache);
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
  if Block.CountParams('HalfAlpha') > 0 then HalfAlpha := ParseEnabledNameGI(Block.GetParam('HalfAlpha'));
end;
{ @end $483BC4 }

{ @routine $483E2C TTransImageGI_Draw }
procedure TTransImageGI.Draw(ClipRect: TRect);
var Bitmap: TCTBitmapEC; Width, Height, Left, Right, X, Top, Bottom, Y: Integer;
begin
  Bitmap := AcquireCachedTransBitmap(ImageCache);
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
  AppendLogLineThreadSafe('Test');
  Y := Top;
  while (Y < Bottom) do
  begin
    X := Left;
    while (X < Right) do
    begin
      DrawTransparentBuffer16(ScreenRenderBuffer.GetPixels, ScreenRenderBuffer.PitchBytes, X, Y, Bitmap.TransBuffer, ClipRect, HalfAlphaValue);
      Inc(X, Width);
    end;
    Inc(Y, Height);
  end;
  finally
    ImageCache.Release;
  end;
end;
{ @end $483E2C }

{ @routine $484058 TTransImageGI_QueueImageLoad }
procedure TTransImageGI.QueueImageLoad(PendingLoads: TList);
begin
  ImageCache.QueueLoadIfMissing(PendingLoads);
end;
{ @end $484058 }

end.
