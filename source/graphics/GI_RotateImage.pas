unit GI_RotateImage;

interface

uses Classes, EC_BlockPar, EC_CacheBitmap, EC_CacheRotateBuf, GI_MessageLoop, Types;

type
  TRotateImageGI = class(TObjectGI) // @size 0x12C
  public
    ImageCache: TCBitmapControlEC; // @offset 0x120
    RotationCache: TCRotateBufControlEC; // @offset 0x124
    Angle: Byte; // @offset 0x128
    procedure Clear; override; // @addr 0x004AB578 @note "Preserves both cache keys."
    procedure UpdateHitTestBounds; override; // @addr 0x004AB5D0 @note "Leaves bounds unchanged when the rotation cache key is empty."
    function GetLocalBounds: TRect; override; // @addr 0x004AB660 @note "Leaves Result unwritten when the rotation cache key is empty."
    procedure QueueImageLoad(PendingLoads: TList); override; // @addr 0x004ABC10
    procedure LoadFromConfigPath(const Path: WideString); override; // @addr 0x004AB870
    procedure Draw(ClipRect: TRect); override; // @addr 0x004ABAB0
    procedure LoadFromBlock(Block: TBlockParEC); override; // @addr 0x004AB9A0
    constructor Create(Owner: TObjectGI); // @addr 0x004AB4A8
    destructor Destroy; override; // @addr 0x004AB52C
    procedure SetAngle(Value: Byte); // @addr 0x004AB588 @note "A full turn has 256 steps."
    procedure SetImage(Path: WideString; ImageSize: TPoint); // @addr 0x004AB6E8 @note "Uses the current Origin as the rotation pivot."
  end;

implementation

uses SysUtils, GR_Main, GI_Main, GlobalsV;

{ @routine $4AB4A8 TRotateImageGI_Create }
constructor TRotateImageGI.Create(Owner: TObjectGI);
begin
  inherited Create(Owner);
  ImageCache := TCBitmapControlEC.Create;
  GlobalCache.ResetControl(ImageCache);
  RotationCache := TCRotateBufControlEC.Create;
  GlobalCache.ResetControl(RotationCache);
end;
{ @end $4AB4A8 }

{ @routine $4AB52C TRotateImageGI_Destroy }
destructor TRotateImageGI.Destroy;
begin
  ImageCache.Free;
  ImageCache := nil;
  RotationCache.Free;
  RotationCache := nil;
  inherited Destroy;
end;
{ @end $4AB52C }

{ @routine $4AB578 TRotateImageGI_Clear }
procedure TRotateImageGI.Clear;
begin
  Angle := 0;
  inherited Clear;
end;
{ @end $4AB578 }

{ @routine $4AB588 TRotateImageGI_SetAngle }
procedure TRotateImageGI.SetAngle(Value: Byte);
begin
  if Value = Angle then Exit;
  if not Active then Angle := Value
  else
  begin
    Invalidate;
    Angle := Value;
    UpdateAbsolutePosition;
    UpdateSubtreeHitBounds;
    Invalidate;
  end;
end;
{ @end $4AB588 }

{ @routine $4AB5D0 TRotateImageGI_UpdateHitTestBounds }
procedure TRotateImageGI.UpdateHitTestBounds;
var Rotation: TCRotateBufEC;
begin
  if RotationCache.HasEmptyCacheKey then Exit;
  Rotation := AcquireOrCreateRotateBuf(RotationCache);
  try
    Ex_OKGR_RotateBuf_Size(AbsolutePosition.X, AbsolutePosition.Y, Angle, Rotation.Buffer, HitTestBounds);
    Inc(HitTestBounds.Right);
    Inc(HitTestBounds.Bottom);
  finally
    RotationCache.Release;
  end;
end;
{ @end $4AB5D0 }

{ @routine $4AB660 TRotateImageGI_GetLocalBounds }
function TRotateImageGI.GetLocalBounds: TRect;
var Rotation: TCRotateBufEC;
begin
  if RotationCache.HasEmptyCacheKey then Exit;
  Rotation := AcquireOrCreateRotateBuf(RotationCache);
  try
    Ex_OKGR_RotateBuf_Size(LocalPosition.X, LocalPosition.Y, Angle, Rotation.Buffer, Result);
    Inc(Result.Right);
    Inc(Result.Bottom);
  finally
    RotationCache.Release;
  end;
end;
{ @end $4AB660 }

{ @routine $4AB6E8 TRotateImageGI_SetImage }
procedure TRotateImageGI.SetImage(Path: WideString; ImageSize: TPoint);
var Bitmap: TCBitmapEC;
begin
  ImageCache.SetCacheKey(Path);
  Bitmap := AcquireOrCreateBitmap(ImageCache);
  try
    RotationCache.SetCacheKey(IntToStr(ImageSize.X) + ',' + IntToStr(ImageSize.Y) + ',' + IntToStr(Bitmap.Bitmap.Width) + ',' +
      IntToStr(Bitmap.Bitmap.Height) + ',' + IntToStr(OriginPoint.X) + ',' + IntToStr(OriginPoint.Y));
    SetSize(ImageSize);
  finally
    ImageCache.Release;
  end;
end;
{ @end $4AB6E8 }

{ @routine $4AB870 TRotateImageGI_LoadFromConfigPath }
procedure TRotateImageGI.LoadFromConfigPath(const Path: WideString);
var Block: TBlockParEC;
begin
  inherited LoadFromConfigPath(Path);
  Block := UiStyleConfig.GetBlockByPath(Path);
  if (Block.CountParams('Image') > 0) and (Block.CountParams('Size') > 0) then
    SetImage(Block.GetParam('Image'), GetPointGI(Block.GetParam('Size')));
  if Block.CountParams('Angle') > 0 then Angle := StrToInt(Block.GetParam('Angle'));
end;
{ @end $4AB870 }

{ @routine $4AB9A0 TRotateImageGI_LoadFromBlock }
procedure TRotateImageGI.LoadFromBlock(Block: TBlockParEC);
begin
  inherited LoadFromBlock(Block);
  Angle := 1;
  SetAngle(0);
  SetImage(Block.GetParam('Image'), GetPointGI(Block.GetParam('Size')));
  if Block.CountParams('Angle') > 0 then Angle := StrToInt(Block.GetParam('Angle'));
end;
{ @end $4AB9A0 }

{ @routine $4ABAB0 TRotateImageGI_Draw }
procedure TRotateImageGI.Draw(ClipRect: TRect);
var Bitmap: TCBitmapEC; Rotation: TCRotateBufEC; Rect: TRect;
begin
  if HitTestBounds.Left + ClientSize.X < 0 then Exit;
  if HitTestBounds.Left - ClientSize.X div 2 > Integer(GameScreenWidth) then Exit;
  if HitTestBounds.Top + ClientSize.Y < 0 then Exit;
  if HitTestBounds.Top - ClientSize.Y div 2 > Integer(GameScreenHeight) then Exit;
  Bitmap := nil;
  Rotation := nil;
  try
    Bitmap := AcquireOrCreateBitmap(ImageCache);
    Rotation := AcquireOrCreateRotateBuf(RotationCache);
    Rect.Left := ClipRect.Left;
    Rect.Top := ClipRect.Top;
    Rect.Right := ClipRect.Right - 1;
    Rect.Bottom := ClipRect.Bottom - 1;
    Ex_OKGR_RotateBuf_DrawTransClip_WORD(ScreenRenderBuffer.GetPixels, ScreenRenderBuffer.PitchBytes, Bitmap.Bitmap.GetPixels,
      Bitmap.Bitmap.PitchBytes, AbsolutePosition.X, AbsolutePosition.Y, Angle, Rotation.Buffer, Rect);
  finally
    if Bitmap <> nil then ImageCache.Release;
    if Rotation <> nil then RotationCache.Release;
  end;
end;
{ @end $4ABAB0 }

{ @routine $4ABC10 TRotateImageGI_QueueImageLoad }
procedure TRotateImageGI.QueueImageLoad(PendingLoads: TList);
begin
  ImageCache.QueueLoadIfMissing(PendingLoads);
  RotationCache.QueueLoadIfMissing(PendingLoads);
end;
{ @end $4ABC10 }

end.
