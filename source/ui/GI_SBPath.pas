unit GI_SBPath;


interface

uses EC_BlockPar, GI_Image, GI_MessageLoop, Types;

type
  TSBPathGI = class(TObjectGI) // @size $148
  public
    PointCount: Integer; // @offset $120
    Points: array of TPoint; // @offset $124
    Minimum: Integer; // @offset $128
    Maximum: Integer; // @offset $12C
    Position: Integer; // @offset $130
    Dragging: Boolean; // @offset $134
    ThumbImage: TImageGI; // @offset $138
    HitRadius: Integer; // @offset $13C
    ChangeCallback: TObjectNotifyEventGI; // @offset $140
    procedure Clear; override; // @addr $4ABE24
    procedure LoadFromConfigPath(const Path: WideString); override; // @addr $4AC23C
    procedure ProcessMouseMove(KeyState: Cardinal; Point: TPoint); override; // @addr $4AC1A4
    procedure OnMouseEnter; override; // @addr $4AC0D4
    procedure OnMouseLeave; override; // @addr $4AC0DC
    procedure OnActivate; override; // @addr $4AC0AC
    procedure OnDeactivate; override; // @addr $4AC0C0
    procedure ProcessLeftButtonDown(KeyState: Cardinal; Point: TPoint); override; // @addr $4AC0E4
    procedure ProcessLeftButtonUp(KeyState: Cardinal; Point: TPoint); override; // @addr $4AC17C
    procedure LoadFromBlock(Block: TBlockParEC); override; // @addr $4AC268
    constructor Create(Owner: TObjectGI); // @addr $4ABD88
    destructor Destroy; override; // @addr $4ABDFC
    procedure SetImagePath(Path: WideString); // @addr $4ABE54
    procedure SetPositionValue(Value: Integer); // @addr $4ABEF0
    procedure UpdateThumbPosition; // @addr $4ABF40
    function PositionFromPointIndex(Index: Integer): Integer; // @addr $4ABFC8
    function FindClosestPoint(Point: TPoint; var DistanceSquared: Integer): Integer; // @addr $4AC028
    procedure LoadPathProperties(Block: TBlockParEC); // @addr $4AC284
  end;

{$IFDEF DECOMP_METADATA}
type
  TSBPathPointsGI = array of TPoint;
{$ENDIF}

implementation

uses GR_Main, Classes, SysUtils, GI_Main;

{ @routine $4ABD88 TSBPathGI_Create }
constructor TSBPathGI.Create(Owner: TObjectGI);
begin
  inherited Create(Owner);
  ThumbImage := TImageGI.Create(Self);
  Minimum := 0;
  Maximum := 100;
  Position := 0;
  HitRadius := 40;
  UpdateThumbPosition;
end;
{ @end $4ABD88 }

{ @routine $4ABDFC TSBPathGI_Destroy }
destructor TSBPathGI.Destroy;
begin
  inherited Destroy;
end;
{ @end $4ABDFC }

{ @routine $4ABE24 TSBPathGI_Clear }
procedure TSBPathGI.Clear;
begin
  PointCount := 0;
  Points := nil;
  ThumbImage.Clear;
  inherited Clear;
end;
{ @end $4ABE24 }

{ @routine $4ABE54 TSBPathGI_SetImagePath }
procedure TSBPathGI.SetImagePath(Path: WideString);
begin
  ThumbImage.ImageSourcePath := Path;
  ThumbImage.ObjectSize := ThumbImage.GetContentSize;
  ThumbImage.Sme := Classes.Point(ThumbImage.ClientSize.X div 2, ThumbImage.ClientSize.Y div 2);
end;
{ @end $4ABE54 }

{ @routine $4ABEF0 TSBPathGI_SetPositionValue }
procedure TSBPathGI.SetPositionValue(Value: Integer);
begin
  if Position = Value then Exit;
  if Value < Minimum then Value := Minimum;
  if Value > Maximum then Value := Maximum;
  if Position = Value then Exit;
  Position := Value;
  UpdateThumbPosition;
  if Assigned(ChangeCallback) then ChangeCallback(Self);
end;
{ @end $4ABEF0 }

{ @routine $4ABF40 TSBPathGI_UpdateThumbPosition }
procedure TSBPathGI.UpdateThumbPosition;
begin
  if PointCount < 1 then Exit;
  if Maximum - Minimum < 1 then ThumbImage.Pos := Points[0]
  else ThumbImage.Pos := Points[Round((Position - Minimum) / (Maximum - Minimum) * (PointCount - 1))];
end;
{ @end $4ABF40 }

{ @routine $4ABFC8 TSBPathGI_PositionFromPointIndex }
function TSBPathGI.PositionFromPointIndex(Index: Integer): Integer;
begin
  if PointCount < 2 then Result := Minimum
  else Result := Round(Index / (PointCount - 1) * (Maximum - Minimum) + Minimum);
end;
{ @end $4ABFC8 }

{ @routine $4AC028 TSBPathGI_FindClosestPoint }
function TSBPathGI.FindClosestPoint(Point: TPoint; var DistanceSquared: Integer): Integer;
var BestDistance, BestIndex, Distance, I: Integer;
begin
  BestDistance := 99999999;
  BestIndex := -1;
  for I := 0 to PointCount - 1 do
  begin
    Distance := Sqr(Point.X - Points[I].X) + Sqr(Point.Y - Points[I].Y);
    if Distance < BestDistance then
    begin
      BestDistance := Distance;
      BestIndex := I;
    end;
  end;
  DistanceSquared := BestDistance;
  Result := BestIndex;
end;
{ @end $4AC028 }

{ @routine $4AC0AC TSBPathGI_OnActivate }
procedure TSBPathGI.OnActivate;
begin
  inherited OnActivate;
  Dragging := False;
end;
{ @end $4AC0AC }

{ @routine $4AC0C0 TSBPathGI_OnDeactivate }
procedure TSBPathGI.OnDeactivate;
begin
  inherited OnDeactivate;
  Dragging := False;
end;
{ @end $4AC0C0 }

{ @routine $4AC0D4 TSBPathGI_OnMouseEnter }
procedure TSBPathGI.OnMouseEnter;
begin
  inherited OnMouseEnter;
end;
{ @end $4AC0D4 }

{ @routine $4AC0DC TSBPathGI_OnMouseLeave }
procedure TSBPathGI.OnMouseLeave;
begin
  inherited OnMouseLeave;
end;
{ @end $4AC0DC }

{ @routine $4AC0E4 TSBPathGI_ProcessLeftButtonDown }
procedure TSBPathGI.ProcessLeftButtonDown(KeyState: Cardinal; Point: TPoint);
var Index, Distance: Integer;
begin
  inherited ProcessLeftButtonDown(KeyState, Point);
  if PointCount < 1 then Exit;
  Index := FindClosestPoint(ToLocalPoint(Point), Distance);
  if Sqr(HitRadius) > Distance then
  begin
    Position := PositionFromPointIndex(Index);
    UpdateThumbPosition;
    Dragging := True;
    if Assigned(ChangeCallback) then ChangeCallback(Self);
  end else Dragging := False;
end;
{ @end $4AC0E4 }

{ @routine $4AC17C TSBPathGI_ProcessLeftButtonUp }
procedure TSBPathGI.ProcessLeftButtonUp(KeyState: Cardinal; Point: TPoint);
begin
  inherited ProcessLeftButtonUp(KeyState, Point);
  Dragging := False;
end;
{ @end $4AC17C }

{ @routine $4AC1A4 TSBPathGI_ProcessMouseMove }
procedure TSBPathGI.ProcessMouseMove(KeyState: Cardinal; Point: TPoint);
var Index, Distance: Integer;
begin
  inherited ProcessMouseMove(KeyState, LocalPosition);
  if not Dragging then Exit;
  Index := FindClosestPoint(ToLocalPoint(Point), Distance);
  if Sqr(HitRadius) > Distance then
  begin
    Position := PositionFromPointIndex(Index);
    UpdateThumbPosition;
    Dragging := True;
    if Assigned(ChangeCallback) then ChangeCallback(Self);
  end else Dragging := False;
end;
{ @end $4AC1A4 }

{ @routine $4AC23C TSBPathGI_LoadFromConfigPath }
procedure TSBPathGI.LoadFromConfigPath(const Path: WideString);
begin
  inherited LoadFromConfigPath(Path);
  LoadPathProperties(UiStyleConfig.GetBlockByPath(Path));
end;
{ @end $4AC23C }

{ @routine $4AC268 TSBPathGI_LoadFromBlock }
procedure TSBPathGI.LoadFromBlock(Block: TBlockParEC);
begin
  inherited LoadFromBlock(Block);
  LoadPathProperties(Block);
end;
{ @end $4AC268 }

{ @routine $4AC284 TSBPathGI_LoadPathProperties }
procedure TSBPathGI.LoadPathProperties(Block: TBlockParEC);
var Path: TBlockParEC; I: Integer;
begin
  if Block.CountBlocks('Path') > 0 then
  begin
    Points := nil;
    Path := Block.GetBlock('Path');
    PointCount := Path.GetParamCount;
    SetLength(Points, PointCount);
    for I := 0 to PointCount - 1 do Points[I] := GetPointGI(Path.GetParamValue(I));
  end;
  if Block.CountParams('Image') > 0 then SetImagePath(Block.GetParam('Image'));
  if Block.CountParams('Min') > 0 then Minimum := StrToInt(Block.GetParam('Min'));
  if Block.CountParams('Max') > 0 then Maximum := StrToInt(Block.GetParam('Max'));
  if Minimum > Maximum then Minimum := Maximum;
  if Block.CountParams('Position') > 0 then SetPositionValue(StrToInt(Block.GetParam('Position')));
  if Block.CountParams('RadiusHit') > 0 then HitRadius := StrToInt(Block.GetParam('RadiusHit'));
  UpdateThumbPosition;
end;
{ @end $4AC284 }

end.
