unit SE_Laser;

interface

uses Classes, EC_BlockPar, EC_Str, EC_Struct, GI_MessageLoop, GI_RotateImage2, SE_Space, Types;

type
  TLaserSE = class(TObjectSE) // @size $78
  public
    FrameImages: TStringsEC; // @offset $4C
    FrameInterval: Cardinal; // @offset $50
    TargetPosition: TPointF; // @offset $54
    SegmentSize: Integer; // @offset $5C Template RadiusUnit; used as sprite dimensions and beam spacing.
    Segments: TList; // @offset $60 Owned rotated image controls while attached.
    FrameIndex: Integer; // @offset $64
    AnimationTimer: TCallbackTimerIdGI; // @offset $68
    ManualAnimation: Boolean; // @offset $6C
    EndPosition: TPointF; // @offset $70 Rebuilt endpoint after the final segment.
    procedure AttachToSpace(ASpace: TSpaceSE); override; // @addr $77199C
    procedure DetachFromSpace; override; // @addr $7719C0
    procedure SetPosition(APosition: TPointF); override; // @addr $7719E0
    procedure LoadTemplate(Block: TBlockParEC); override; // @addr $771E14
    procedure ApplyConfig(Block: TBlockParEC); override; // @addr $771F30
    procedure QueueImageLoad(PendingLoads: TList; Owner: TObjectGI); override; // @addr $772020
    destructor Destroy; override; // @addr $771964
    procedure RebuildSegments; // @addr $771A10
    procedure ClearSegments; // @addr $771C70
    procedure UpdateSegmentImages; // @addr $771CC4
    procedure StartAnimationTimer; // @addr $771D94
    procedure StopAnimationTimer; // @addr $771DC8
    procedure AdvanceAnimationTimer(Timer: TCallbackTimerIdGI; UserData: Cardinal); // @addr $771DE8
  end;

implementation

uses Math, GI_Main, aMyFunction;
{ @routine $771964 TLaserSE_Destroy }
destructor TLaserSE.Destroy;
begin
  if FrameImages <> nil then
  begin
    FrameImages.Free;
    FrameImages := nil;
  end;
  inherited Destroy;
end;
{ @end $771964 }

{ @routine $77199C TLaserSE_AttachToSpace }
procedure TLaserSE.AttachToSpace(ASpace: TSpaceSE);
begin
  if not IsAttachedToSpace then
  begin
    inherited AttachToSpace(ASpace);
    RebuildSegments;
  end;
end;
{ @end $77199C }

{ @routine $7719C0 TLaserSE_DetachFromSpace }
procedure TLaserSE.DetachFromSpace;
begin
  if IsAttachedToSpace then
  begin
    ClearSegments;
    inherited DetachFromSpace;
  end;
end;
{ @end $7719C0 }

{ @routine $7719E0 TLaserSE_SetPosition }
procedure TLaserSE.SetPosition(APosition: TPointF);
begin
  inherited SetPosition(APosition);
  if IsAttachedToSpace then RebuildSegments;
end;
{ @end $7719E0 }

{ @routine $771A10 TLaserSE_RebuildSegments }
procedure TLaserSE.RebuildSegments;
var
  Segment: TRotateImage2GI;
  Angle, AngleSin, AngleCos, Distance, BeamLength: Double;
  ImageAngle: Integer;
begin
  ClearSegments;
  Angle := ArcTan2(TargetPosition.X - Position.X, -(TargetPosition.Y - Position.Y));
  AngleSin := Sin(Angle);
  AngleCos := Cos(Angle);
  ImageAngle := Byte(Round(Angle / GamePi * 127));
  Distance := SegmentSize / 2;
  BeamLength := Sqrt(Sqr(TargetPosition.X - Position.X) + Sqr(TargetPosition.Y - Position.Y));
  Segments := TList.Create;
  Segment := nil;
  while Distance < BeamLength do
  begin
    Segment := TRotateImage2GI.Create(Space.MapPanel);
    Segment.World := True;
    Segment.SetDepthByName(DepthExpression);
    EndPosition := MakePointF(AngleSin * Distance + Position.X, Position.Y - AngleCos * Distance);
    Segment.Pos := TruncatePointF(EndPosition);
    Segment.SetAngle(ImageAngle);
    Segment.SetAlpha(192);
    Segment.SetImage(FrameImages.Strings[0], Classes.Point(SegmentSize, SegmentSize), Classes.Point(SegmentSize div 2, SegmentSize div 2));
    Segments.Add(Segment);
    Distance := Distance + SegmentSize - 4;
  end;
  { Native code retains this empty check of the final segment. }
  if Segment <> nil then begin end;
  EndPosition := MakePointF(SegmentSize / 2 * AngleSin + EndPosition.X, EndPosition.Y - SegmentSize / 2 * AngleCos);
  FrameIndex := 0;
  UpdateSegmentImages;
  StartAnimationTimer;
end;
{ @end $771A10 }

{ @routine $771C70 TLaserSE_ClearSegments }
procedure TLaserSE.ClearSegments;
var
  Index: Integer;
  Segment: TObjectGI;
begin
  StopAnimationTimer;
  if Segments <> nil then
  begin
    for Index := 0 to Segments.Count - 1 do
    begin
      Segment := Segments[Index];
      Segment.IsActive := False;
      Space.MapPanel.FreeOwnedChild(Segment);
    end;
    Segments.Free;
    { The native routine leaves the freed list pointer unchanged. }
  end;
end;
{ @end $771C70 }

{ @routine $771CC4 TLaserSE_UpdateSegmentImages }
procedure TLaserSE.UpdateSegmentImages;
var
  Index: Integer;
  Segment: TRotateImage2GI;
begin
  if (Segments <> nil) and (FrameIndex >= 0) and (FrameImages <> nil) and (FrameIndex < FrameImages.Count) then
    for Index := 0 to Segments.Count - 1 do
    begin
      Segment := Segments[Index];
      Segment.SetImage(FrameImages.Strings[FrameIndex], Classes.Point(SegmentSize, SegmentSize), Classes.Point(SegmentSize div 2, SegmentSize div 2));
    end;
end;
{ @end $771CC4 }

{ @routine $771D94 TLaserSE_StartAnimationTimer }
procedure TLaserSE.StartAnimationTimer;
begin
  StopAnimationTimer;
  if not ManualAnimation then
    AnimationTimer := Space.Screen.ScheduleCallbackTimer(FrameInterval, FrameInterval, AdvanceAnimationTimer);
end;
{ @end $771D94 }

{ @routine $771DC8 TLaserSE_StopAnimationTimer }
procedure TLaserSE.StopAnimationTimer;
begin
  if AnimationTimer <> 0 then
  begin
    Space.Screen.CancelCallbackTimer(AnimationTimer);
    AnimationTimer := 0;
  end;
end;
{ @end $771DC8 }

{ @routine $771DE8 TLaserSE_AdvanceAnimationTimer }
procedure TLaserSE.AdvanceAnimationTimer(Timer: TCallbackTimerIdGI; UserData: Cardinal);
begin
  Inc(FrameIndex);
  if FrameIndex < FrameImages.Count then UpdateSegmentImages
  else
  begin
    FrameIndex := 0;
    UpdateSegmentImages;
  end;
end;
{ @end $771DE8 }

{ @routine $771E14 TLaserSE_LoadTemplate }
procedure TLaserSE.LoadTemplate(Block: TBlockParEC);
var
  Index: Integer;
begin
  inherited LoadTemplate(Block);
  if FrameImages <> nil then
  begin
    FrameImages.Free;
    FrameImages := nil;
  end;
  FrameImages := TStringsEC.Create;
  FrameInterval := ExtractDigitsToIntW(Block.GetParam('Time'));
  Index := 0;
  while Block.CountParams(IntToWideString(Index)) > 0 do
  begin
    FrameImages.Add(TrimWideString(Block.GetParam(IntToWideString(Index))));
    Inc(Index);
  end;
  SegmentSize := ExtractDigitsToIntW(Block.GetParam('RadiusUnit'));
end;
{ @end $771E14 }

{ @routine $771F30 TLaserSE_ApplyConfig }
procedure TLaserSE.ApplyConfig(Block: TBlockParEC);
begin
  inherited ApplyConfig(Block);
  if Block.CountParams('PosDes') > 0 then TargetPosition := PointToPointF(GetPointGI(Block.GetParam('PosDes')));
  if Block.CountParams('ManualAnim') > 0 then ManualAnimation := ParseEnabledNameGI(Block.GetParam('ManualAnim'));
end;
{ @end $771F30 }

{ @routine $772020 TLaserSE_QueueImageLoad }
procedure TLaserSE.QueueImageLoad(PendingLoads: TList; Owner: TObjectGI);
var
  Index, Count: Integer;
  Segment: TRotateImage2GI;
begin
  Segment := TRotateImage2GI.Create(Owner);
  Count := FrameImages.Count;
  for Index := 0 to Count - 1 do
  begin
    Segment.SetImage(FrameImages.Strings[Index], Classes.Point(SegmentSize, SegmentSize), Classes.Point(SegmentSize div 2, SegmentSize div 2));
    Segment.QueueImageLoad(PendingLoads);
  end;
  Segment.Free;
end;
{ @end $772020 }

end.
