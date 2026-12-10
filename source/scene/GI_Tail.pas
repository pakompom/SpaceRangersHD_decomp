unit GI_Tail;

interface

uses EC_BlockPar, EC_CacheGAI, EC_Struct, GI_MessageLoop, SE_Process, Types;

type
  PTailSegmentGI = ^TTailSegmentGI;
  TTailSegmentGI = record // @size 0x20
    Active: Boolean; // @offset 0x00
    FrameIndex: Integer; // @offset 0x04
    Position: TPointF; // @offset 0x08
    Velocity: TPointF; // @offset 0x10
    PixelPosition: TPoint; // @offset 0x18
  end;

  TTailGI = class(TObjectGI) // @size 0x160
  public
    ImageCache: TCGaiControlEC; // @offset 0x120
    FrameCount: Integer; // @offset 0x124
    SegmentCapacity: Integer; // @offset 0x128
    Segments: array of TTailSegmentGI; // @offset 0x12C
    ImageSize: TPoint; // @offset 0x130
    LastSegmentIndex: Integer; // @offset 0x138
    EmitterPosition: TPointF; // @offset 0x13C
    SegmentVelocity: TPointF; // @offset 0x144
    FrameTimer: TCallbackTimerIdGI; // @offset 0x14C
    MoveTimer: TCallbackTimerIdGI; // @offset 0x150
    EmitTimer: TCallbackTimerIdGI; // @offset 0x154
    EmitIntervalMs: Integer; // @offset 0x158
    Emitting: Boolean; // @offset 0x15C
    procedure SetActive(Enabled: Boolean); override; // @addr 0x004D973C @note "Deactivation cancels timers. Drawing restarts them when Emitting is true."
    procedure LoadFromConfigPath(const Path: WideString); override; // @addr 0x004D9924
    procedure Invalidate; override; // @addr 0x004D98A0
    procedure Draw(ClipRect: TRect); override; // @addr 0x004D9974
    procedure DrawUpdateRects(ClipRect: TRect); override; // @addr 0x004D9BB4 @note "Ignores ClipRect; uses the message loop's update rectangles."
    procedure LoadFromBlock(Block: TBlockParEC); override; // @addr 0x004D9950
    procedure UpdateAutoGeometry; override; // @addr 0x004D9970 @note "Empty; does not call inherited UpdateAutoGeometry."
    // Segments is a Delphi dynamic array, with inactive slots included in SegmentCapacity.
    // SegmentVelocity is displacement per 20 ms movement callback.

    constructor Create(Owner: TObjectGI); // @addr 0x004D922C
    destructor Destroy; override; // @addr 0x004D92A8
    procedure ClearSegments; // @addr 0x004D933C @note "Preserves timers and emission state."
    procedure SetImagePath(const ImagePath: WideString); // @addr 0x004D9364 @note "Requires at least one GAI sequence. Existing segments are kept."
    function GetImagePath: WideString; // @addr 0x004D94C4
    function AllocateSegment: PTailSegmentGI; // @addr 0x004D94E0 @note "Reuses the last inactive slot or grows by 16. Growth can invalidate earlier pointers; only Active is initialized."
    procedure AdvanceSegmentFrames(Timer: TCallbackTimerIdGI; UserData: Cardinal); // @addr 0x004D956C
    procedure MoveSegments(Timer: TCallbackTimerIdGI; UserData: Cardinal); // @addr 0x004D95BC
    procedure EmitSegment(Timer: TCallbackTimerIdGI; UserData: Cardinal); // @addr 0x004D9618 @note "Suppresses emission within squared distance 0.001 of the last live segment."
    procedure OffsetSegments(Delta: TPointF); // @addr 0x004D96D4
    procedure SetEmitting(Enabled: Boolean); // @addr 0x004D97A8 @note "Disabling emission leaves existing segments animating."
    procedure LoadTailProperties(Block: TBlockParEC); // @addr 0x004D996C @note "Empty in the native binary."
  end;

implementation

uses GlobalsV, Math, aMyFunction, GR_Main, EC_Cache, GR_gi, GR_DX, GR_Rect, Direct3D9;

{ @routine $4D922C TTailGI_Create }
constructor TTailGI.Create(Owner: TObjectGI);
begin
  inherited Create(Owner);
  ImageCache := TCGaiControlEC.Create;
  GlobalCache.ResetControl(ImageCache);
  EmitIntervalMs := 20;
  Emitting := True;
  LastSegmentIndex := -1;
end;
{ @end $4D922C }

{ @routine $4D92A8 TTailGI_Destroy }
destructor TTailGI.Destroy;
begin
  if FrameTimer <> 0 then
  begin
    MessageLoop.CancelCallbackTimer(FrameTimer);
    FrameTimer := 0;
  end;
  if MoveTimer <> 0 then
  begin
    MessageLoop.CancelCallbackTimer(MoveTimer);
    MoveTimer := 0;
  end;
  if EmitTimer <> 0 then
  begin
    MessageLoop.CancelCallbackTimer(EmitTimer);
    EmitTimer := 0;
  end;
  ClearSegments;
  ImageCache.Free;
  ImageCache := nil;
  inherited Destroy;
end;
{ @end $4D92A8 }

{ @routine $4D933C TTailGI_ClearSegments }
procedure TTailGI.ClearSegments;
begin
  LastSegmentIndex := -1;
  SegmentCapacity := 0;
  Segments := nil;
end;
{ @end $4D933C }

{ @routine $4D9364 TTailGI_SetImagePath }
procedure TTailGI.SetImagePath(const ImagePath: WideString);
var Data: TCGaiEC;
begin
  if ImageCache.CacheKey <> ImagePath then
  begin
    Invalidate;
    ImageCache.SetCacheKey(ImagePath);
    Data := nil;
    try
      Data := AcquireCachedGai(ImageCache);
      if Data.GetSequenceCount < 1 then
        RaiseWideMessage('TTailGI.SetImage.AnimCount Path=' + ImagePath);
      FrameCount := Data.GetSequenceFrameCount(0);
      ImageSize := Data.GetCanvasSize;
    finally
      if Data <> nil then ImageCache.Release;
    end;
  end;
end;
{ @end $4D9364 }

{ @routine $4D94C4 TTailGI_GetImagePath }
function TTailGI.GetImagePath: WideString;
begin
  Result := ImageCache.CacheKey;
end;
{ @end $4D94C4 }

{ @routine $4D94E0 TTailGI_AllocateSegment }
function TTailGI.AllocateSegment: PTailSegmentGI;
var I: Integer;
begin
  Result := nil;
  for I := 0 to SegmentCapacity - 1 do
    if not Segments[I].Active then
    begin
      Result := @Segments[I];
      LastSegmentIndex := I;
    end;
  if Result = nil then
  begin
    SetLength(Segments, SegmentCapacity + 16);
    Result := @Segments[SegmentCapacity];
    LastSegmentIndex := SegmentCapacity;
    Inc(SegmentCapacity, 16);
  end;
  Result.Active := True;
end;
{ @end $4D94E0 }

{ @routine $4D956C TTailGI_AdvanceSegmentFrames }
procedure TTailGI.AdvanceSegmentFrames(Timer: TCallbackTimerIdGI; UserData: Cardinal);
var Segment: PTailSegmentGI; I: Integer;
begin
  for I := 0 to SegmentCapacity - 1 do
  begin
    Segment := @Segments[I];
    if not Segment.Active then Continue;
    Inc(Segment.FrameIndex);
    if Segment.FrameIndex >= FrameCount then
    begin
      Segment.Active := False;
      if I = LastSegmentIndex then LastSegmentIndex := -1;
    end;
  end;
end;
{ @end $4D956C }

{ @routine $4D95BC TTailGI_MoveSegments }
procedure TTailGI.MoveSegments(Timer: TCallbackTimerIdGI; UserData: Cardinal);
var Segment: PTailSegmentGI; I: Integer;
begin
  for I := 0 to SegmentCapacity - 1 do
  begin
    Segment := @Segments[I];
    if Segment.Active then
    begin
      Segment.Position.X := Segment.Position.X + Segment.Velocity.X;
      Segment.Position.Y := Segment.Position.Y + Segment.Velocity.Y;
      Segment.PixelPosition.X := Round(Segment.Position.X);
      Segment.PixelPosition.Y := Round(Segment.Position.Y);
    end;
  end;
end;
{ @end $4D95BC }

{ @routine $4D9618 TTailGI_EmitSegment }
procedure TTailGI.EmitSegment(Timer: TCallbackTimerIdGI; UserData: Cardinal);
var Segment: PTailSegmentGI; Position: TPointF;
begin
  Position.X := SegmentVelocity.X * 1.0 + EmitterPosition.X;
  Position.Y := SegmentVelocity.Y * 1.0 + EmitterPosition.Y;
  if LastSegmentIndex >= 0 then
    if PointDistanceSquared(Position, Segments[LastSegmentIndex].Position) < 0.001 then Exit;
  Segment := AllocateSegment;
  Segment.FrameIndex := 0;
  Segment.Position := Position;
  Segment.Velocity := SegmentVelocity;
  Segment.PixelPosition.X := Round(Segment.Position.X);
  Segment.PixelPosition.Y := Round(Segment.Position.Y);
end;
{ @end $4D9618 }

{ @routine $4D96D4 TTailGI_OffsetSegments }
procedure TTailGI.OffsetSegments(Delta: TPointF);
var Segment: PTailSegmentGI; I: Integer;
begin
  for I := 0 to SegmentCapacity - 1 do
  begin
    Segment := @Segments[I];
    if Segment.Active then
    begin
      Segment.Position.X := Segment.Position.X + Delta.X;
      Segment.Position.Y := Segment.Position.Y + Delta.Y;
      Segment.PixelPosition.X := Round(Segment.Position.X);
      Segment.PixelPosition.Y := Round(Segment.Position.Y);
    end;
  end;
end;
{ @end $4D96D4 }

{ @routine $4D973C TTailGI_SetActive }
procedure TTailGI.SetActive(Enabled: Boolean);
begin
  if Active <> Enabled then
  begin
    inherited SetActive(Enabled);
    if not Active then
    begin
      if FrameTimer <> 0 then
      begin
        MessageLoop.CancelCallbackTimer(FrameTimer);
        FrameTimer := 0;
      end;
      if MoveTimer <> 0 then
      begin
        MessageLoop.CancelCallbackTimer(MoveTimer);
        MoveTimer := 0;
      end;
      if EmitTimer <> 0 then
      begin
        MessageLoop.CancelCallbackTimer(EmitTimer);
        EmitTimer := 0;
      end;
    end;
  end;
end;
{ @end $4D973C }

{ @routine $4D97A8 TTailGI_SetEmitting }
procedure TTailGI.SetEmitting(Enabled: Boolean);
begin
  if Emitting <> Enabled then
  begin
    Emitting := Enabled;
    if not Emitting then
    begin
      if EmitTimer <> 0 then
      begin
        MessageLoop.CancelCallbackTimer(EmitTimer);
        EmitTimer := 0;
      end;
    end
    else
    begin
      if FrameTimer <> 0 then
      begin
        MessageLoop.CancelCallbackTimer(FrameTimer);
        FrameTimer := 0;
      end;
      if MoveTimer <> 0 then
      begin
        MessageLoop.CancelCallbackTimer(MoveTimer);
        MoveTimer := 0;
      end;
      if EmitTimer <> 0 then
      begin
        MessageLoop.CancelCallbackTimer(EmitTimer);
        EmitTimer := 0;
      end;
      FrameTimer := MessageLoop.ScheduleCallbackTimer(20, 20, AdvanceSegmentFrames);
      MoveTimer := MessageLoop.ScheduleCallbackTimer(20, 20, MoveSegments);
      EmitTimer := MessageLoop.ScheduleCallbackTimer(EmitIntervalMs, EmitIntervalMs, EmitSegment);
    end;
  end;
end;
{ @end $4D97A8 }

{ @routine $4D98A0 TTailGI_Invalidate }
procedure TTailGI.Invalidate;
var Segment: PTailSegmentGI; I: Integer; Bounds: TRect;
begin
  for I := 0 to SegmentCapacity - 1 do
  begin
    Segment := @Segments[I];
    if Segment.Active then
    begin
      Bounds.Left := AbsolutePosition.X + Segment.PixelPosition.X - (ImageSize.X shr 1);
      Bounds.Top := AbsolutePosition.Y + Segment.PixelPosition.Y - (ImageSize.Y shr 1);
      Bounds.Right := Bounds.Left + ImageSize.X;
      Bounds.Bottom := Bounds.Top + ImageSize.Y;
      MessageLoop.QueueUpdateRect(Bounds);
    end;
  end;
end;
{ @end $4D98A0 }

{ @routine $4D9924 TTailGI_LoadFromConfigPath }
procedure TTailGI.LoadFromConfigPath(const Path: WideString);
begin
  inherited LoadFromConfigPath(Path);
  LoadTailProperties(UiStyleConfig.GetBlockByPath(Path));
end;
{ @end $4D9924 }

{ @routine $4D9950 TTailGI_LoadFromBlock }
procedure TTailGI.LoadFromBlock(Block: TBlockParEC);
begin
  inherited LoadFromBlock(Block);
  LoadTailProperties(Block);
end;
{ @end $4D9950 }

{ @routine $4D996C TTailGI_LoadTailProperties }
procedure TTailGI.LoadTailProperties(Block: TBlockParEC);
begin
end;
{ @end $4D996C }

{ @routine $4D9970 TTailGI_UpdateAutoGeometry }
procedure TTailGI.UpdateAutoGeometry;
begin
end;
{ @end $4D9970 }

{ @routine $4D9974 TTailGI_Draw }
procedure TTailGI.Draw(ClipRect: TRect);
var
  Data: TCGaiEC;
  Segment: PTailSegmentGI;
  I: Integer;
  Gi: TgiGR;
  Origin: TPoint;
  Bounds, Intersection: TRect;
begin
  if Emitting then
    if FrameTimer = 0 then
    begin
      Emitting := False;
      SetEmitting(True);
    end;
  Data := nil;
  try
    Data := AcquireCachedGai(ImageCache);
    for I := 0 to SegmentCapacity - 1 do
    begin
      Segment := @Segments[I];
      if Segment.Active then
      begin
        Bounds.Left := AbsolutePosition.X + Segment.PixelPosition.X - (ImageSize.X shr 1);
        Bounds.Top := AbsolutePosition.Y + Segment.PixelPosition.Y - (ImageSize.Y shr 1);
        Bounds.Right := ImageSize.X + Bounds.Left;
        Bounds.Bottom := ImageSize.Y + Bounds.Top;
        if IntersectRects(Intersection, Bounds, ClipRect) then
        begin
          if HardwareRenderingEnabled then
          begin
            Origin := Data.GetFrameOrigin(Data.GetSequenceFrameIndex(0, Segment.FrameIndex));
            DrawTexture(Data.GetOrCreateFrameSurface(Data.GetSequenceFrameIndex(0, Segment.FrameIndex)), Origin.X + Bounds.Left, Origin.Y + Bounds.Top, 255, RgbWhite, @ClipRect, False, False);
          end
          else
          begin
            Gi := Data.LoadFrameGi(Data.GetSequenceFrameIndex(0, Segment.FrameIndex));
            Gi.DrawToGraphBuf(ScreenRenderBuffer, Gi.GetBoundsRect.Left + Bounds.Left - Data.GetBoundsRect.Left,
              Gi.GetBoundsRect.Top + Bounds.Top - Data.GetBoundsRect.Top, ClipRect, 0, 255);
          end;
        end;
      end;
    end;
  finally
    if Data <> nil then ImageCache.Release;
  end;
end;
{ @end $4D9974 }

{ @routine $4D9BB4 TTailGI_DrawUpdateRects }
procedure TTailGI.DrawUpdateRects(ClipRect: TRect);
var
  Data: TCGaiEC;
  Segment: PTailSegmentGI;
  I: Integer;
  Gi: TgiGR;
  RectNode: TRectGR;
  Origin: TPoint;
  Bounds, Intersection: TRect;
begin
  if Emitting then
    if FrameTimer = 0 then
    begin
      Emitting := False;
      SetEmitting(True);
    end;
  Data := nil;
  try
    Data := AcquireCachedGai(ImageCache);
    for I := 0 to SegmentCapacity - 1 do
    begin
      Segment := @Segments[I];
      if not Segment.Active then Continue;
      Bounds.Left := AbsolutePosition.X + Segment.PixelPosition.X - (ImageSize.X shr 1);
      Bounds.Top := AbsolutePosition.Y + Segment.PixelPosition.Y - (ImageSize.Y shr 1);
      Bounds.Right := ImageSize.X + Bounds.Left;
      Bounds.Bottom := ImageSize.Y + Bounds.Top;
      RectNode := MessageLoop.UpdateRects.FirstRect;
      while RectNode <> nil do
      begin
        if IntersectRects(Intersection, RectNode.Bounds, Bounds) then
        begin
          if HardwareRenderingEnabled then
          begin
            Origin := Data.GetFrameOrigin(Data.GetSequenceFrameIndex(0, Segment.FrameIndex));
            DrawTexture(Data.GetOrCreateFrameSurface(Data.GetSequenceFrameIndex(0, Segment.FrameIndex)), Origin.X + Bounds.Left, Origin.Y + Bounds.Top, 255, RgbWhite, @Intersection, False, False);
          end
          else
          begin
            Gi := Data.LoadFrameGi(Data.GetSequenceFrameIndex(0, Segment.FrameIndex));
            Gi.DrawToGraphBuf(ScreenRenderBuffer, Gi.GetBoundsRect.Left + Bounds.Left - Data.GetBoundsRect.Left,
              Gi.GetBoundsRect.Top + Bounds.Top - Data.GetBoundsRect.Top, Intersection, 0, 255);
          end;
        end;
        RectNode := RectNode.Next;
      end;
    end;
  finally
    if Data <> nil then ImageCache.Release;
  end;
end;
{ @end $4D9BB4 }

end.
