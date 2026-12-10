unit GI_PolyLine;

interface

uses GI_MessageLoop, GI_Circle, EC_BlockPar, Types, Windows;

type
  PPolyLineSegmentGI = ^TPolyLineSegmentGI;
  TPolyLineSegmentGI = record // @size $6C
    Next: PPolyLineSegmentGI; // @offset $00
    Prev: PPolyLineSegmentGI; // @offset $04
    First: TPoint; // @offset $08
    Last: TPoint; // @offset $10
    UserData: Integer; // @offset $18
    Animated: Boolean; // @offset $1C
    PixelCount: Integer; // @offset $20
    PixelCapacity: Integer; // @offset $24
    PixelFirst: TPoint; // @offset $28
    PixelLast: TPoint; // @offset $30
    SavedPixels: Pointer; // @offset $38
    Visible: Boolean; // @offset $3C
    PreviousFirst: TPoint; // @offset $3D
    PreviousLast: TPoint; // @offset $45
    PreviousPixels: Pointer; // @offset $50
    PreviouslyVisible: Boolean; // @offset $54
    ClippedColor: Cardinal; // @offset $58
    ClippedEndColor: Cardinal; // @offset $5C
    Color: Cardinal; // @offset $60
    EndColor: Cardinal; // @offset $64
    Kind: Integer; // @offset $68 0 animated RGB565, 1 alpha, 2 gradient.
  end;

  TPolyLineGI = class(TObjectGI) // @size $140
  public
    FirstSegment: PPolyLineSegmentGI; // @offset $120
    LastSegment: PPolyLineSegmentGI; // @offset $124
    AnimationPhase: Cardinal; // @offset $128
    AnimationTimer: TCallbackTimerIdGI; // @offset $12C
    FrameDrawing: Boolean; // @offset $130
    ShadowCircle: TCircleGI; // @offset $134 Borrowed light-mask control.
    AutoRebuildBounds: Boolean; // @offset $138
    NormalizeBounds: Boolean; // @offset $139
    SegmentHeap: Cardinal; // @offset $13C
    procedure Clear; override; // @addr $4757F8
    procedure LoadFromConfigPath(const Path: WideString); override; // @addr $475978
    procedure Invalidate; override; // @addr $475DC0
    procedure Draw(ClipRect: TRect); override; // @addr $476024
    procedure DrawUpdateRects(ClipRect: TRect); override; // @addr $475FCC
    procedure CommitFrameDraw; override; // @addr $4765D4 @note "Empty in native code."
    procedure ErasePreviousFrame; override; // @addr $475E00
    procedure PrepareFrameDraw; override; // @addr $475E68
    procedure LoadFromBlock(Block: TBlockParEC); override; // @addr $4759A4
    procedure DrawSegment(Segment: PPolyLineSegmentGI; ClipRect: TRect); virtual; // @addr $4760A8 @slot $C8
    procedure DrawFrameSegment(Segment: PPolyLineSegmentGI; ClipRect: TRect); virtual; // @addr $4761B0 @slot $CC
    constructor Create(Owner: TObjectGI); // @addr $4756C0
    destructor Destroy; override; // @addr $4757A4
    function AllocateSegment: PPolyLineSegmentGI; // @addr $475838
    procedure ClearSegments; // @addr $475894
    procedure RemoveSegment(Segment: PPolyLineSegmentGI); // @addr $4758B0
    procedure AllocatePixelBuffers(Segment: PPolyLineSegmentGI); // @addr $475934
    procedure LoadPolyLineProperties(Block: TBlockParEC); // @addr $4759C0 @note "Empty in native code."
    procedure RebuildBounds; // @addr $4759C4
    function AddParentLine(First: TPoint; Last: TPoint; Color: Cardinal; UserData: Integer): PPolyLineSegmentGI; // @addr $475B3C
    function AddLine(First: TPoint; Last: TPoint; Color: Cardinal): PPolyLineSegmentGI; // @addr $475BDC
    function AddLocalLine(First: TPoint; Last: TPoint; Color: Cardinal; UserData: Integer): PPolyLineSegmentGI; // @addr $475C0C
    procedure UpdateSegmentLength(Segment: PPolyLineSegmentGI); // @addr $475C84
    procedure RetireSegment(Segment: PPolyLineSegmentGI); // @addr $475CE0
    procedure StartAnimation; // @addr $475D30
    procedure StopAnimation; // @addr $475D74
    procedure AdvanceAnimation(Timer: TCallbackTimerIdGI; UserData: Cardinal); // @addr $475D98
  end;

implementation

uses EC_Mem, EC_Struct, GR_Main, GR_GraphBuf, GR_DX, GR_Rect, GlobalsV, Classes, SysUtils, aMyFunction;

{ @routine $4756C0 TPolyLineGI_Create }
constructor TPolyLineGI.Create(Owner: TObjectGI);
begin
  inherited Create(Owner);
  SegmentHeap := HeapCreate(1, $8000, 0);
  if SegmentHeap = 0 then raise Exception.Create('TPolyLineGI.HeapCreate');
  ClientSize := Classes.Point(1, 1);
  AnimationTimer := 0;
  AnimationPhase := 0;
  FrameDrawing := False;
  ShadowCircle := nil;
  AutoRebuildBounds := True;
  NormalizeBounds := True;
  StartAnimation;
end;
{ @end $4756C0 }

{ @routine $4757A4 TPolyLineGI_Destroy }
destructor TPolyLineGI.Destroy;
begin
  ShadowCircle := nil;
  StopAnimation;
  Clear;
  if SegmentHeap <> 0 then
  begin
    HeapDestroy(SegmentHeap);
    SegmentHeap := 0;
  end;
  inherited Destroy;
end;
{ @end $4757A4 }

{ @routine $4757F8 TPolyLineGI_Clear }
procedure TPolyLineGI.Clear;
begin
  ShadowCircle := nil;
  ClientSize := Classes.Point(1, 1);
  ClearSegments;
  inherited Clear;
end;
{ @end $4757F8 }

{ @routine $475838 TPolyLineGI_AllocateSegment }
function TPolyLineGI.AllocateSegment: PPolyLineSegmentGI;
var Segment: PPolyLineSegmentGI;
begin
  Segment := AllocFromHeapEC(SegmentHeap, SizeOf(TPolyLineSegmentGI));
  Segment.Next := nil;
  Segment.Prev := LastSegment;
  Segment.SavedPixels := nil;
  Segment.PreviousPixels := nil;
  Segment.Visible := False;
  Segment.PreviouslyVisible := False;
  if LastSegment <> nil then LastSegment.Next := Segment;
  if FirstSegment = nil then FirstSegment := Segment;
  LastSegment := Segment;
  Segment.Kind := 0;
  Result := Segment;
end;
{ @end $475838 }

{ @routine $475894 TPolyLineGI_ClearSegments }
procedure TPolyLineGI.ClearSegments;
begin
  while FirstSegment <> nil do RemoveSegment(FirstSegment);
end;
{ @end $475894 }

{ @routine $4758B0 TPolyLineGI_RemoveSegment }
procedure TPolyLineGI.RemoveSegment(Segment: PPolyLineSegmentGI);
begin
  if Segment.Next <> nil then Segment.Next.Prev := Segment.Prev;
  if Segment.Prev <> nil then Segment.Prev.Next := Segment.Next;
  if LastSegment = Segment then LastSegment := Segment.Prev;
  if FirstSegment = Segment then FirstSegment := Segment.Next;
  if SegmentHeap = 0 then Exit;
  if Segment.SavedPixels <> nil then
  begin
    FreeFromHeapEC(SegmentHeap, Segment.SavedPixels);
    Segment.SavedPixels := nil;
  end;
  if Segment.PreviousPixels <> nil then
  begin
    FreeFromHeapEC(SegmentHeap, Segment.PreviousPixels);
    Segment.PreviousPixels := nil;
  end;
  FreeFromHeapEC(SegmentHeap, Segment);
end;
{ @end $4758B0 }

{ @routine $475934 TPolyLineGI_AllocatePixelBuffers }
procedure TPolyLineGI.AllocatePixelBuffers(Segment: PPolyLineSegmentGI);
begin
  if Segment.SavedPixels = nil then Segment.SavedPixels := AllocFromHeapEC(SegmentHeap, Segment.PixelCount * 2 + 10);
  if Segment.PreviousPixels = nil then Segment.PreviousPixels := AllocFromHeapEC(SegmentHeap, Segment.PixelCount * 2 + 10);
end;
{ @end $475934 }

{ @routine $475978 TPolyLineGI_LoadFromConfigPath }
procedure TPolyLineGI.LoadFromConfigPath(const Path: WideString);
var Block: TBlockParEC;
begin
  inherited LoadFromConfigPath(Path);
  Block := UiStyleConfig.GetBlockByPath(Path);
  LoadPolyLineProperties(Block);
end;
{ @end $475978 }

{ @routine $4759A4 TPolyLineGI_LoadFromBlock }
procedure TPolyLineGI.LoadFromBlock(Block: TBlockParEC);
begin
  inherited LoadFromBlock(Block);
  LoadPolyLineProperties(Block);
end;
{ @end $4759A4 }

{ @routine $4759C0 TPolyLineGI_LoadPolyLineProperties }
procedure TPolyLineGI.LoadPolyLineProperties(Block: TBlockParEC);
begin

end;
{ @end $4759C0 }

{ @routine $4759C4 TPolyLineGI_RebuildBounds }
procedure TPolyLineGI.RebuildBounds;
var Segment: PPolyLineSegmentGI; Minimum, Size: TPoint;
begin
  if not NormalizeBounds then Exit;
  Segment := FirstSegment;
  if Segment = nil then SetSize(Classes.Point(1, 1))
  else
  begin
    Minimum := Segment.First;
    while Segment <> nil do
    begin
      if Minimum.X > Segment.First.X then Minimum.X := Segment.First.X;
      if Minimum.Y > Segment.First.Y then Minimum.Y := Segment.First.Y;
      if Minimum.X > Segment.Last.X then Minimum.X := Segment.Last.X;
      if Minimum.Y > Segment.Last.Y then Minimum.Y := Segment.Last.Y;
      Segment := Segment.Next;
    end;
    SetPosition(Classes.Point(LocalPosition.X + Minimum.X, LocalPosition.Y + Minimum.Y));
    Size := Classes.Point(1, 1);
    Segment := FirstSegment;
    while Segment <> nil do
    begin
      Segment.First := Classes.Point(Segment.First.X - Minimum.X, Segment.First.Y - Minimum.Y);
      Segment.Last := Classes.Point(Segment.Last.X - Minimum.X, Segment.Last.Y - Minimum.Y);
      if Size.X <= Segment.First.X then Size.X := Segment.First.X + 1;
      if Size.Y <= Segment.First.Y then Size.Y := Segment.First.Y + 1;
      if Size.X <= Segment.Last.X then Size.X := Segment.Last.X + 1;
      if Size.Y <= Segment.Last.Y then Size.Y := Segment.Last.Y + 1;
      Segment := Segment.Next;
    end;
    SetSize(Size);
  end;
end;
{ @end $4759C4 }

{ @routine $475B3C TPolyLineGI_AddParentLine }
function TPolyLineGI.AddParentLine(First, Last: TPoint; Color: Cardinal; UserData: Integer): PPolyLineSegmentGI;
var Segment: PPolyLineSegmentGI;
begin
  Segment := AllocateSegment;
  Segment.First := Classes.Point(First.X - LocalPosition.X, First.Y - LocalPosition.Y);
  Segment.Last := Classes.Point(Last.X - LocalPosition.X, Last.Y - LocalPosition.Y);
  Segment.Color := Color;
  Segment.PixelCount := IntegerPointDistancePlusOne(First, Last);
  Segment.PixelCapacity := Segment.PixelCount;
  Segment.UserData := UserData;
  Segment.Animated := True;
  if AutoRebuildBounds then RebuildBounds;
  Result := Segment;
end;
{ @end $475B3C }

{ @routine $475BDC TPolyLineGI_AddLine }
function TPolyLineGI.AddLine(First, Last: TPoint; Color: Cardinal): PPolyLineSegmentGI;
begin
  Result := AddLocalLine(First, Last, Color, 0);
end;
{ @end $475BDC }

{ @routine $475C0C TPolyLineGI_AddLocalLine }
function TPolyLineGI.AddLocalLine(First, Last: TPoint; Color: Cardinal; UserData: Integer): PPolyLineSegmentGI;
var Segment: PPolyLineSegmentGI;
begin
  Segment := AllocateSegment;
  Segment.First := First;
  Segment.Last := Last;
  Segment.Color := Color;
  Segment.PixelCount := IntegerPointDistancePlusOne(First, Last);
  Segment.PixelCapacity := Segment.PixelCount;
  Segment.UserData := UserData;
  Segment.Animated := True;
  if AutoRebuildBounds then RebuildBounds;
  Result := Segment;
end;
{ @end $475C0C }

{ @routine $475C84 TPolyLineGI_UpdateSegmentLength }
procedure TPolyLineGI.UpdateSegmentLength(Segment: PPolyLineSegmentGI);
var Count: Integer;
begin
  Count := IntegerPointDistancePlusOne(Segment.First, Segment.Last);
  if Count > Segment.PixelCapacity then
  begin
    Segment.PixelCount := Count;
    Segment.PixelCapacity := Segment.PixelCount;
    Segment.SavedPixels := ReAllocFromHeapREC(SegmentHeap, Segment.SavedPixels, Segment.PixelCount * 2 + 10);
    Segment.PreviousPixels := ReAllocFromHeapREC(SegmentHeap, Segment.PreviousPixels, Segment.PixelCount * 2 + 10);
  end
  else Segment.PixelCount := Count;
end;
{ @end $475C84 }

{ @routine $475CE0 TPolyLineGI_RetireSegment }
procedure TPolyLineGI.RetireSegment(Segment: PPolyLineSegmentGI);
var Buffer: Pointer;
begin
  if Segment.PreviouslyVisible and (Segment.PreviousPixels <> nil) then
  begin
    Buffer := AllocEC(Segment.PixelCount * 2 + 10);
    CopyMemory(Buffer, Segment.PreviousPixels, Segment.PixelCount * 2 + 10);
    MessageLoop.AddSavedLine(Segment.PreviousFirst, Segment.PreviousLast, Buffer);
  end;
  RemoveSegment(Segment);
end;
{ @end $475CE0 }

{ @routine $475D30 TPolyLineGI_StartAnimation }
procedure TPolyLineGI.StartAnimation;
begin
  if AnimationTimer <> 0 then
  begin
    MessageLoop.CancelCallbackTimer(AnimationTimer);
    AnimationTimer := 0;
  end;
  AnimationTimer := MessageLoop.ScheduleCallbackTimer(100, 100, AdvanceAnimation);
end;
{ @end $475D30 }

{ @routine $475D74 TPolyLineGI_StopAnimation }
procedure TPolyLineGI.StopAnimation;
begin
  if AnimationTimer = 0 then Exit;
  MessageLoop.CancelCallbackTimer(AnimationTimer);
  AnimationTimer := 0;
end;
{ @end $475D74 }

{ @routine $475D98 TPolyLineGI_AdvanceAnimation }
procedure TPolyLineGI.AdvanceAnimation(Timer: TCallbackTimerIdGI; UserData: Cardinal);
begin
  Inc(AnimationPhase, 30);
  if AnimationPhase >= 360 then Dec(AnimationPhase, 360);
  Invalidate;
end;
{ @end $475D98 }

{ @routine $475DC0 TPolyLineGI_Invalidate }
procedure TPolyLineGI.Invalidate;
begin
  if not FrameDrawing then
  begin
    inherited Invalidate;
    Exit;
  end;
  if ShadowCircle <> nil then Exit;
  MessageLoop.UpdateRects.Clear;
  MessageLoop.UpdateRectsEnabled := True;
  MessageLoop.InvalidateViewport;
  MessageLoop.UpdateRectsEnabled := False;
end;
{ @end $475DC0 }

{ @routine $475E00 TPolyLineGI_ErasePreviousFrame }
procedure TPolyLineGI.ErasePreviousFrame;
var Segment: PPolyLineSegmentGI;
begin
  FrameDrawing := True;
  if SkipSavedPixelRestore then Exit;
  Segment := FirstSegment;
  while Segment <> nil do
  begin
    AllocatePixelBuffers(Segment);
    if Segment.PreviouslyVisible then
      Ex_OKGR_Line_CopyFromBuf_WORD(Segment.PreviousPixels, ScreenRenderBuffer.GetPixels,
        ScreenRenderBuffer.PitchBytes, Segment.PreviousFirst.X, Segment.PreviousFirst.Y,
        Segment.PreviousLast.X, Segment.PreviousLast.Y);
    Segment := Segment.Next;
  end;
end;
{ @end $475E00 }

{ @routine $475E68 TPolyLineGI_PrepareFrameDraw }
procedure TPolyLineGI.PrepareFrameDraw;
var Segment: PPolyLineSegmentGI; Clip: TRect;
begin
  FrameDrawing := True;
  if ShadowCircle <> nil then Clip := ShadowCircle.HitTestBounds
  else Clip := Classes.Rect(0, 0, GameScreenWidth, GameScreenHeight);
  Segment := FirstSegment;
  while Segment <> nil do
  begin
    AllocatePixelBuffers(Segment);
    Segment.PixelFirst := Classes.Point(Segment.First.X + AbsolutePosition.X, Segment.First.Y + AbsolutePosition.Y);
    Segment.PixelLast := Classes.Point(Segment.Last.X + AbsolutePosition.X, Segment.Last.Y + AbsolutePosition.Y);
    if Segment.Kind <> 2 then
    begin
      if Ex_OKGR_Line_Clip(Segment.PixelFirst.X, Segment.PixelFirst.Y,
        Segment.PixelLast.X, Segment.PixelLast.Y, Clip) = 0 then Segment.Visible := False
      else Segment.Visible := True;
    end
    else
    begin
      Segment.ClippedColor := Segment.Color;
      Segment.ClippedEndColor := Segment.EndColor;
      if Ex_OKGR_LineColor_Clip(Segment.PixelFirst.X, Segment.PixelFirst.Y, Segment.ClippedColor,
        Segment.PixelLast.X, Segment.PixelLast.Y, Segment.ClippedEndColor, Clip) = 0 then
        Segment.Visible := False
      else Segment.Visible := True;
    end;
    Segment := Segment.Next;
  end;
  Exit;
  // Retained native dormant background capture after the unconditional exit.
  Segment := FirstSegment;
  while Segment <> nil do
  begin
    if Segment.Visible then
      Ex_OKGR_Line_CopyToBuf_WORD(Segment.SavedPixels, ScreenRenderBuffer.GetPixels,
        ScreenRenderBuffer.PitchBytes, Segment.PixelFirst.X, Segment.PixelFirst.Y,
        Segment.PixelLast.X, Segment.PixelLast.Y);
    Segment := Segment.Next;
  end;
end;
{ @end $475E68 }

{ @routine $475FCC TPolyLineGI_DrawUpdateRects }
procedure TPolyLineGI.DrawUpdateRects(ClipRect: TRect);
var Segment: PPolyLineSegmentGI; Clip: TRect;
begin
  FrameDrawing := True;
  Clip := Classes.Rect(0, 0, GameScreenWidth, GameScreenHeight);
  Segment := FirstSegment;
  while Segment <> nil do
  begin
    if Segment.Visible then DrawFrameSegment(Segment, Clip);
    Segment := Segment.Next;
  end;
end;
{ @end $475FCC }

{ @routine $476024 TPolyLineGI_Draw }
procedure TPolyLineGI.Draw(ClipRect: TRect);
var Segment: PPolyLineSegmentGI;
begin
  FrameDrawing := False;
  Segment := FirstSegment;
  while Segment <> nil do
  begin
    Segment.PixelFirst := Classes.Point(Segment.First.X + AbsolutePosition.X, Segment.First.Y + AbsolutePosition.Y);
    Segment.PixelLast := Classes.Point(Segment.Last.X + AbsolutePosition.X, Segment.Last.Y + AbsolutePosition.Y);
    DrawSegment(Segment, ClipRect);
    Segment := Segment.Next;
  end;
end;
{ @end $476024 }

{ @routine $4760A8 TPolyLineGI_DrawSegment }
procedure TPolyLineGI.DrawSegment(Segment: PPolyLineSegmentGI; ClipRect: TRect);
begin
  if HardwareRenderingEnabled then
  begin
    if Segment.Animated then DrawAnimatedLineDX(Segment.PixelFirst.X, Segment.PixelFirst.Y, Segment.PixelLast.X, Segment.PixelLast.Y, Color565ToArgb(Segment.Color), AnimationPhase, @ClipRect)
    else DrawAnimatedLineDX(Segment.PixelFirst.X, Segment.PixelFirst.Y, Segment.PixelLast.X, Segment.PixelLast.Y, Color565ToArgb(Segment.Color), 0, @ClipRect);
  end
  else
  begin
    if Segment.Animated then ScreenRenderBuffer.DrawAnimatedLine16(Classes.Point(Segment.PixelFirst.X, Segment.PixelFirst.Y), Classes.Point(Segment.PixelLast.X, Segment.PixelLast.Y), Segment.Color, AnimationPhase, ClipRect)
    else ScreenRenderBuffer.DrawAnimatedLine16(Classes.Point(Segment.PixelFirst.X, Segment.PixelFirst.Y), Classes.Point(Segment.PixelLast.X, Segment.PixelLast.Y), Segment.Color, 0, ClipRect);
  end;
end;
{ @end $4760A8 }

{ @routine $4761B0 TPolyLineGI_DrawFrameSegment }
procedure TPolyLineGI.DrawFrameSegment(Segment: PPolyLineSegmentGI; ClipRect: TRect);
var X, Y: Integer;
begin
  X := 0;
  Y := 0;
  if ShadowCircle = nil then
  begin
    if Segment.Kind = 0 then
    begin
      if HardwareRenderingEnabled then
      begin
        if Segment.Animated then DrawAnimatedLineDX(Segment.PixelFirst.X, Segment.PixelFirst.Y, Segment.PixelLast.X, Segment.PixelLast.Y, Color565ToArgb(Segment.Color), AnimationPhase, @ClipRect)
        else DrawAnimatedLineDX(Segment.PixelFirst.X, Segment.PixelFirst.Y, Segment.PixelLast.X, Segment.PixelLast.Y, Color565ToArgb(Segment.Color), 0, @ClipRect);
      end
      else
      begin
        if Segment.Animated then ScreenRenderBuffer.DrawAnimatedLine16(Classes.Point(Segment.PixelFirst.X, Segment.PixelFirst.Y), Classes.Point(Segment.PixelLast.X, Segment.PixelLast.Y), Segment.Color, AnimationPhase, ClipRect)
        else ScreenRenderBuffer.DrawAnimatedLine16(Classes.Point(Segment.PixelFirst.X, Segment.PixelFirst.Y), Classes.Point(Segment.PixelLast.X, Segment.PixelLast.Y), Segment.Color, 0, ClipRect);
      end;
    end
    else if Segment.Kind = 1 then
    begin
      if HardwareRenderingEnabled then
        DrawAlphaLine(Segment.PixelFirst.X, Segment.PixelFirst.Y, Segment.PixelLast.X, Segment.PixelLast.Y,
          Segment.Color, (Segment.Color shr 24) and $FF, @ClipRect)
      else ScreenRenderBuffer.DrawLine16Clipped(Classes.Point(Segment.PixelFirst.X, Segment.PixelFirst.Y),
        Classes.Point(Segment.PixelLast.X, Segment.PixelLast.Y), Segment.Color, ClipRect);
    end
    else
    begin
      if HardwareRenderingEnabled then
        DrawGradientLine(Segment.PixelFirst.X, Segment.PixelFirst.Y, Segment.ClippedColor,
          Segment.PixelLast.X, Segment.PixelLast.Y, Segment.ClippedEndColor, @ClipRect)
      else LineRasterizer16(ScreenRenderBuffer.GetPixels, ScreenRenderBuffer.PitchBytes,
        Segment.PixelFirst.X, Segment.PixelFirst.Y, Segment.ClippedColor,
        Segment.PixelLast.X, Segment.PixelLast.Y, Segment.ClippedEndColor);
    end;
  end
  else
    if ShadowCircle.LightBuffer <> nil then
      if ShadowCircle.LightBuffer.GetPixels <> nil then
        if Segment.Visible then
    begin
      if not SkipSavedPixelRestore then
      begin
        Ex_OKGR_Line_CopyFromBuf_WORD(Segment.SavedPixels, ScreenRenderBuffer.GetPixels,
          ScreenRenderBuffer.PitchBytes, Segment.PixelFirst.X, Segment.PixelFirst.Y, Segment.PixelLast.X, Segment.PixelLast.Y);
        if Segment.Animated then ScreenRenderBuffer.DrawShadowLine16(Classes.Point(Segment.PixelFirst.X, Segment.PixelFirst.Y), Classes.Point(Segment.PixelLast.X, Segment.PixelLast.Y), Segment.Color, AnimationPhase, ClipRect, AddPointerOffset(ShadowCircle.LightBuffer.GetPixels, ShadowCircle.LightBuffer.PitchBytes * Y + X), ShadowCircle.LightBuffer.PitchBytes)
        else ScreenRenderBuffer.DrawShadowLine16(Classes.Point(Segment.PixelFirst.X, Segment.PixelFirst.Y), Classes.Point(Segment.PixelLast.X, Segment.PixelLast.Y), Segment.Color, 0, ClipRect, AddPointerOffset(ShadowCircle.LightBuffer.GetPixels, ShadowCircle.LightBuffer.PitchBytes * Y + X), ShadowCircle.LightBuffer.PitchBytes);
      end
      else
      begin
        if Segment.Animated then ScreenRenderBuffer.DrawAnimatedLine16(Classes.Point(Segment.PixelFirst.X, Segment.PixelFirst.Y), Classes.Point(Segment.PixelLast.X, Segment.PixelLast.Y), Segment.Color, AnimationPhase, ClipRect)
        else ScreenRenderBuffer.DrawAnimatedLine16(Classes.Point(Segment.PixelFirst.X, Segment.PixelFirst.Y), Classes.Point(Segment.PixelLast.X, Segment.PixelLast.Y), Segment.Color, 0, ClipRect);
      end;
    end;
end;
{ @end $4761B0 }

{ @routine $4765D4 TPolyLineGI_CommitFrameDraw }
procedure TPolyLineGI.CommitFrameDraw;
begin

end;
{ @end $4765D4 }

end.
