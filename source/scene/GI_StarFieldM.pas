unit GI_StarFieldM;

interface

uses EC_Struct, GI_MessageLoop, GI_Panel, Types;

type
  PMovingStarPixel = ^TMovingStarPixel;
  PMovingStarColorTable = ^TMovingStarColorTable;
  TMovingStarPalette = array[0..31] of Word;
  TMovingStarColorTable = array[0..15] of TMovingStarPalette;
  TMovingStarPixel = record // @size $4C
    ByteOffset: Integer; // @offset $00
    PreviousByteOffset: Integer; // @offset $04
    Gap8: array[0..7] of Byte; { @offset 8 }
    SavedPixel: Word; // @offset $10
    Position: TPointF; // @offset $14
    Velocity: TPointF; // @offset $1C
    Acceleration: TPointF; // @offset $24
    Direction: TPointF; // @offset $2C
    PixelPosition: TPoint; // @offset $34
    PaletteIndex: Integer; // @offset $3C
    Color: Word; // @offset $40
    ColorPosition: Single; // @offset $44
    ColorStep: Single; // @offset $48
  end;

  TStarFieldMGI = class(TPanelGI) // @size $178
  public
    Stars: PMovingStarPixel; // @offset $140
    StarCount: Integer; // @offset $144
    Capacity: Integer; // @offset $148
    FocusPoint: TPointF; // @offset $14C
    ViewPosition: TPointF; // @offset $154
    TargetHeading: Single; // @offset $15C
    CurrentHeading: Single; // @offset $160
    TargetFocusDistance: Single; // @offset $164
    CurrentFocusDistance: Single; // @offset $168
    MotionTicks: Integer; // @offset $16C
    AnimationTimer: TCallbackTimerIdGI; // @offset $170
    ColorTable: PMovingStarColorTable; // @offset $174 Owns sixteen rows of 32 RGB words; initialization currently selects row zero.
    procedure OnActivate; override; // @addr $47C7BC
    procedure OnDeactivate; override; // @addr $47C800
    procedure Invalidate; override; // @addr $47D03C
    procedure Draw(ClipRect: TRect); override; // @addr $47D1B0
    procedure DrawUpdateRects(ClipRect: TRect); override; // @addr $47D178
    procedure CommitFrameDraw; override; // @addr $47D248
    procedure ErasePreviousFrame; override; // @addr $47D040
    procedure PrepareFrameDraw; override; // @addr $47D0FC
    constructor Create(Owner: TObjectGI); // @addr $47C608
    destructor Destroy; override; // @addr $47C75C
    procedure ClearStars; // @addr $47C824
    procedure GrowStars; // @addr $47C850
    function AllocateStar: PMovingStarPixel; // @addr $47C89C
    procedure InitializeStar(Star: PMovingStarPixel); // @addr $47C8D8
    procedure SeedStars; // @addr $47CA7C
    procedure AdvanceStars; // @addr $47CAC8
    procedure RedirectStars; // @addr $47CBC4
    procedure AnimateStars(Timer: TCallbackTimerIdGI; UserData: Cardinal); // @addr $47CCC0
    procedure SetViewPosition(Position: TPointF); // @addr $47CF24
  end;

implementation

uses Classes, EC_Mem, aMyFunction, Math, GR_Main, GlobalsV, GR_DX;

{ @routine $47C608 TStarFieldMGI_Create }
constructor TStarFieldMGI.Create(Owner: TObjectGI);
var I, J: Integer;
begin
  inherited Create(Owner);
  FocusPoint := MakePointF(GameScreenWidth / 2, GameScreenHeight / 2);
  ColorTable := AllocEC(SizeOf(ColorTable^));
  for I := Low(ColorTable^) to High(ColorTable^) do
    for J := Low(TMovingStarPalette) to High(TMovingStarPalette) do
      WriteWordEC(AddPointerOffset(ColorTable, I * Length(ColorTable^[I]) * SizeOf(Word) + J * SizeOf(Word)),
        CurrentPixelFormat.PackNormalizedRgb(Random * 0.5 + 0.5, Random * 0.5 + 0.5, Random * 0.5 + 0.5));
  SeedStars;
end;
{ @end $47C608 }

{ @routine $47C75C TStarFieldMGI_Destroy }
destructor TStarFieldMGI.Destroy;
begin
  if AnimationTimer <> 0 then
  begin
    MessageLoop.CancelCallbackTimer(AnimationTimer);
    AnimationTimer := 0;
  end;
  if ColorTable <> nil then
  begin
    FreeEC(ColorTable);
    ColorTable := nil;
  end;
  ClearStars;
  inherited Destroy;
end;
{ @end $47C75C }

{ @routine $47C7BC TStarFieldMGI_OnActivate }
procedure TStarFieldMGI.OnActivate;
begin
  if AnimationTimer <> 0 then
  begin
    MessageLoop.CancelCallbackTimer(AnimationTimer);
    AnimationTimer := 0;
  end;
  AnimationTimer := MessageLoop.ScheduleCallbackTimer(50, 50, AnimateStars);
end;
{ @end $47C7BC }

{ @routine $47C800 TStarFieldMGI_OnDeactivate }
procedure TStarFieldMGI.OnDeactivate;
begin
  if AnimationTimer <> 0 then
  begin
    MessageLoop.CancelCallbackTimer(AnimationTimer);
    AnimationTimer := 0;
  end;
end;
{ @end $47C800 }

{ @routine $47C824 TStarFieldMGI_ClearStars }
procedure TStarFieldMGI.ClearStars;
begin
  if Stars <> nil then
  begin
    FreeEC(Stars);
    Stars := nil;
  end;
  StarCount := 0;
  Capacity := 0;
end;
{ @end $47C824 }

{ @routine $47C850 TStarFieldMGI_GrowStars }
procedure TStarFieldMGI.GrowStars;
const
  GrowthCount = 64;
var Tail: Pointer;
begin
  Inc(Capacity, GrowthCount);
  Stars := ReAllocREC(Stars, SizeOf(TMovingStarPixel) * Capacity);
  Tail := AddPointerOffset(Stars, SizeOf(TMovingStarPixel) * (Capacity - GrowthCount));
  FillChar(Tail^, SizeOf(TMovingStarPixel) * GrowthCount, 0);
end;
{ @end $47C850 }

{ @routine $47C89C TStarFieldMGI_AllocateStar }
function TStarFieldMGI.AllocateStar: PMovingStarPixel;
begin
  Inc(StarCount);
  if StarCount > Capacity then GrowStars;
  Result := AddPointerOffset(Stars, SizeOf(TMovingStarPixel) * (StarCount - 1));
end;
{ @end $47C89C }

{ @routine $47C8D8 TStarFieldMGI_InitializeStar }
procedure TStarFieldMGI.InitializeStar(Star: PMovingStarPixel);
var Angle, DX, DY, Speed, Factor: Single;
begin
  Star.Position.X := Random * (GameScreenWidth - 1);
  Star.Position.Y := Random * (GameScreenHeight - 1);
  Star.PixelPosition.X := Round(Star.Position.X);
  Star.PixelPosition.Y := Round(Star.Position.Y);
  Factor := Random;
  Angle := ArcTan2(Star.Position.X - FocusPoint.X, -(Star.Position.Y - FocusPoint.Y));
  DX := Sin(Angle);
  DY := -Cos(Angle);
  Star.Direction.X := DX;
  Star.Direction.Y := DY;
  Speed := 0.5 * Factor + 0.1;
  Star.Velocity.X := DX * Speed;
  Star.Velocity.Y := DY * Speed;
  Speed := 0.3 * Factor + 0.1;
  Star.Acceleration.X := DX * Speed;
  Star.Acceleration.Y := DY * Speed;
  Star.ColorPosition := 0;
  Star.ColorStep := 4 * Factor + 2;
  Star.PaletteIndex := 0;
  Star.Color := ReadWordEC(AddPointerOffset(ColorTable, Star.PaletteIndex * Length(ColorTable^[0]) * SizeOf(Word) + Round(Star.ColorPosition) * SizeOf(Word)));
end;
{ @end $47C8D8 }

{ @routine $47CA7C TStarFieldMGI_SeedStars }
procedure TStarFieldMGI.SeedStars;
var I, Count: Integer; Star: PMovingStarPixel;
begin
  Count := 50;
  if GameScreenHeight < 768 then Count := Round(Count * 0.6103515625);
  for I := 0 to Count - 1 do
  begin
    Star := AllocateStar;
    InitializeStar(Star);
  end;
end;
{ @end $47CA7C }

{ @routine $47CAC8 TStarFieldMGI_AdvanceStars }
procedure TStarFieldMGI.AdvanceStars;
var Star: PMovingStarPixel; I, X, Y: Integer;
begin
  Star := Stars;
  for I := 0 to StarCount - 1 do
  begin
    Star.Velocity.X := Star.Velocity.X + Star.Acceleration.X;
    Star.Velocity.Y := Star.Velocity.Y + Star.Acceleration.Y;
    Star.Position.X := Star.Position.X + Star.Velocity.X;
    Star.Position.Y := Star.Position.Y + Star.Velocity.Y;
    X := Round(Star.Position.X);
    Y := Round(Star.Position.Y);
    Star.PixelPosition.X := X;
    Star.PixelPosition.Y := Y;
    if (X < HitTestBounds.Left) or (X >= HitTestBounds.Right) or
      (Y < HitTestBounds.Top) or (Y >= HitTestBounds.Bottom) then InitializeStar(Star);
    if Star.ColorPosition < High(TMovingStarPalette) then
    begin
      Star.ColorPosition := Star.ColorPosition + Star.ColorStep;
      if Star.ColorPosition > High(TMovingStarPalette) then
      begin
        Star.ColorPosition := High(TMovingStarPalette);
        Star.ColorStep := 0;
      end;
      Star.Color := ReadWordEC(AddPointerOffset(ColorTable, Star.PaletteIndex * Length(ColorTable^[0]) * SizeOf(Word) + Round(Star.ColorPosition) * SizeOf(Word)));
    end;
    Star := AddPointerOffset(Star, SizeOf(TMovingStarPixel));
  end;
end;
{ @end $47CAC8 }

{ @routine $47CBC4 TStarFieldMGI_RedirectStars }
procedure TStarFieldMGI.RedirectStars;
var Star: PMovingStarPixel; I: Integer; Distance, Speed: Single; Direction: TPointF;
begin
  with Direction do
  begin
    Star := Stars;
    for I := 0 to StarCount - 1 do
    begin
      X := Star.Position.X - FocusPoint.X;
      Y := Star.Position.Y - FocusPoint.Y;
      Distance := Sqrt(X * X + Y * Y);
      X := X / Distance;
      Y := Y / Distance;
      Star.Direction.X := X;
      Star.Direction.Y := Y;
      Speed := Sqrt(Star.Velocity.X * Star.Velocity.X + Star.Velocity.Y * Star.Velocity.Y);
      Star.Velocity.X := Speed * X;
      Star.Velocity.Y := Speed * Y;
      Speed := Sqrt(Star.Acceleration.X * Star.Acceleration.X + Star.Acceleration.Y * Star.Acceleration.Y);
      Star.Acceleration.X := Speed * X;
      Star.Acceleration.Y := Speed * Y;
      Star := AddPointerOffset(Star, SizeOf(TMovingStarPixel));
    end;
  end;
end;
{ @end $47CBC4 }

{ @routine $47CCC0 TStarFieldMGI_AnimateStars }
procedure TStarFieldMGI.AnimateStars(Timer: TCallbackTimerIdGI; UserData: Cardinal);
var Delta: Single;
begin
  if StarCount > 0 then
  begin
    Dec(MotionTicks);
    if MotionTicks < 0 then
    begin
      TargetFocusDistance := 0;
      MotionTicks := 0;
    end;
    if (TargetHeading <> CurrentHeading) or (TargetFocusDistance <> CurrentFocusDistance) then
    begin
      Delta := HeadingDifferenceDegrees(CurrentHeading, TargetHeading);
      if Abs(Delta) <= 15 then CurrentHeading := TargetHeading
      else
      begin
        if Delta < 0 then CurrentHeading := WrapHeadingDegrees(CurrentHeading - 15)
        else if Delta > 0 then CurrentHeading := WrapHeadingDegrees(CurrentHeading + 15);
      end;
      if TargetFocusDistance < CurrentFocusDistance then
        CurrentFocusDistance := Max(TargetFocusDistance, CurrentFocusDistance - 90)
      else if TargetFocusDistance > CurrentFocusDistance then
        CurrentFocusDistance := Min(TargetFocusDistance, CurrentFocusDistance + 60);
      FocusPoint.X := Sin(HeadingDegreesToRadians(CurrentHeading)) * CurrentFocusDistance + GameScreenWidth / 2;
      FocusPoint.Y := GameScreenHeight / 2 - Cos(HeadingDegreesToRadians(CurrentHeading)) * CurrentFocusDistance;
      RedirectStars;
    end;
    AdvanceStars;
    Invalidate;
  end;
end;
{ @end $47CCC0 }

{ @routine $47CF24 TStarFieldMGI_SetViewPosition }
procedure TStarFieldMGI.SetViewPosition(Position: TPointF);
var DX, DY: Single;
begin
  DX := Position.X - ViewPosition.X;
  DY := Position.Y - ViewPosition.Y;
  if DY * DY + DX * DX >= 25 then
  begin
    if (DX <> 0) or (DY <> 0) then
    begin
      TargetHeading := RadiansToHeadingDegrees(ArcTan2(DX, -DY));
      if CurrentFocusDistance = 0 then CurrentFocusDistance := TargetFocusDistance;
      if GameScreenHeight >= 768 then TargetFocusDistance := 1800
      else TargetFocusDistance := 1230;
      MotionTicks := 5;
      RedirectStars;
    end;
    ViewPosition := Position;
  end;
end;
{ @end $47CF24 }

{ @routine $47D03C TStarFieldMGI_Invalidate }
procedure TStarFieldMGI.Invalidate;
begin
end;
{ @end $47D03C }

{ @routine $47D040 TStarFieldMGI_ErasePreviousFrame }
procedure TStarFieldMGI.ErasePreviousFrame;
var Star: PMovingStarPixel; Buffer: Pointer; I: Integer;
begin
  if not HardwareRenderingEnabled then
  begin
    Buffer := ScreenRenderBuffer.GetPixels;
    if not SkipSavedPixelRestore then
    begin
      if not BGImage then
      begin
        Star := Stars;
        for I := 0 to StarCount - 1 do
        begin
          WriteWordEC(AddPointerOffset(Buffer, Star.PreviousByteOffset), 0);
          Star := AddPointerOffset(Star, SizeOf(TMovingStarPixel));
        end;
      end
      else
      begin
        Star := Stars;
        for I := 0 to StarCount - 1 do
        begin
          WriteWordEC(AddPointerOffset(Buffer, Star.PreviousByteOffset), Star.SavedPixel);
          Star := AddPointerOffset(Star, SizeOf(TMovingStarPixel));
        end;
      end;
    end;
  end;
end;
{ @end $47D040 }

{ @routine $47D0FC TStarFieldMGI_PrepareFrameDraw }
procedure TStarFieldMGI.PrepareFrameDraw;
var Star: PMovingStarPixel; I: Integer; Buffer: Pointer;
begin
  if not HardwareRenderingEnabled then
  begin
    Buffer := ScreenRenderBuffer.GetPixels;
    Star := Stars;
    I := StarCount;
    while I > 0 do
    begin
      Star.ByteOffset := Star.PixelPosition.X * 2 + Star.PixelPosition.Y * ScreenRenderBuffer.PitchBytes;
      if BGImage then Star.SavedPixel := ReadWordEC(AddPointerOffset(Buffer, Star.ByteOffset));
      Star := AddPointerOffset(Star, SizeOf(TMovingStarPixel));
      Dec(I);
    end;
  end;
end;
{ @end $47D0FC }

{ @routine $47D178 TStarFieldMGI_DrawUpdateRects }
procedure TStarFieldMGI.DrawUpdateRects(ClipRect: TRect);
begin
  Draw(Classes.Rect(0, 0, GameScreenWidth, GameScreenHeight));
end;
{ @end $47D178 }

{ @routine $47D1B0 TStarFieldMGI_Draw }
procedure TStarFieldMGI.Draw(ClipRect: TRect);
var Pixel: PMovingStarPixel; Count: Integer; Buffer: Pointer;
begin
  Pixel := Stars;
  Count := StarCount;
  if HardwareRenderingEnabled then
  begin
    while Count > 0 do
    begin
      QueueDrawPoint(Pixel.PixelPosition.X, Pixel.PixelPosition.Y, Color565ToArgb(Pixel.Color), 255);
      Pixel := AddPointerOffset(Pixel, SizeOf(TMovingStarPixel));
      Dec(Count);
    end;
    FlushDrawPoints(nil);
  end
  else
  begin
    Buffer := ScreenRenderBuffer.GetPixels;
    while Count > 0 do
    begin
      WriteWordEC(AddPointerOffset(Buffer, Pixel.ByteOffset), Pixel.Color);
      Pixel := AddPointerOffset(Pixel, SizeOf(TMovingStarPixel));
      Dec(Count);
    end;
  end;
end;
{ @end $47D1B0 }

{ @routine $47D248 TStarFieldMGI_CommitFrameDraw }
procedure TStarFieldMGI.CommitFrameDraw;
var Star: PMovingStarPixel; I: Integer;
begin
  if not HardwareRenderingEnabled then
  begin
    Star := Stars;
    I := StarCount;
    while I > 0 do
    begin
      Star.PreviousByteOffset := Star.ByteOffset;
      Star := AddPointerOffset(Star, SizeOf(TMovingStarPixel));
      Dec(I);
    end;
  end;
end;
{ @end $47D248 }

end.
