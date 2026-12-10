unit GI_Zone;

interface

uses EC_BlockPar, GI_MessageLoop, Types;

type
  TZoneKindGI = (zone_rectangle = 0, zone_circle = 1); // @size 1
  TZoneGI = class(TObjectGI) // @size 0x148
  public
    Kind: TZoneKindGI; // @offset 0x120
    CursorInside: Boolean; // @offset 0x121
    EnterCallback: TObjectNotifyEventGI; // @offset $128
    LeaveCallback: TObjectNotifyEventGI; // @offset $130
    ZoneMouseDownCallback: TObjectMouseEventGI; // @offset $138 Context/EAX, Sender/EDX, KeyState/ECX and Point on stack.
    ZoneMouseUpCallback: TObjectMouseEventGI; // @offset $140
    procedure LoadFromConfigPath(const Path: WideString); override; // @addr 0x004A2D6C
    procedure ProcessMouseMove(KeyState: Cardinal; Point: TPoint); override; // @addr $4A2BB4
    procedure OnMouseEnter; override; // @addr $4A2B04
    procedure OnMouseLeave; override; // @addr $4A2B80
    procedure OnActivate; override; // @addr 0x004A2A54 @note "May invoke cursor enter/leave callbacks."
    procedure OnDeactivate; override; // @addr 0x004A2AD0
    procedure ProcessLeftButtonDown(KeyState: Cardinal; Point: TPoint); override; // @addr $4A2C34
    procedure ProcessLeftButtonUp(KeyState: Cardinal; Point: TPoint); override; // @addr $4A2CD0 Native calls inherited ProcessLeftButtonDown before the zone's up callback.
    procedure Invalidate; override; // @addr $4A297C Native no-op: hit zones do not draw.
    procedure LoadFromBlock(Block: TBlockParEC); override; // @addr 0x004A2D98
    procedure UpdateAutoGeometry; override; // @addr $4A2E74
    constructor Create(Owner: TObjectGI); // @addr 0x004A290C
    destructor Destroy; override; // @addr 0x004A2944
    procedure SetKind(Value: TZoneKindGI); // @addr 0x004A296C
    function HitTest(Point: TPoint): Boolean; // @addr 0x004A2980 @note "Circle mode ignores Active and HitTestDisabled."
    procedure LoadZoneProperties(Block: TBlockParEC); // @addr 0x004A2DB4
  end;

implementation

uses aMyFunction, EC_Struct, Math, GR_Main;

{ @routine $4A290C TZoneGI_Create }
constructor TZoneGI.Create(Owner: TObjectGI);
begin
  inherited Create(Owner);
end;
{ @end $4A290C }

{ @routine $4A2944 TZoneGI_Destroy }
destructor TZoneGI.Destroy;
begin
  inherited Destroy;
end;
{ @end $4A2944 }

{ @routine $4A296C TZoneGI_SetKind }
procedure TZoneGI.SetKind(Value: TZoneKindGI);
begin
  if Kind <> Value then Kind := Value;
end;
{ @end $4A296C }

{ @routine $4A297C TZoneGI_Invalidate }
procedure TZoneGI.Invalidate;
begin
end;
{ @end $4A297C }

{ @routine $4A2980 TZoneGI_HitTest }
function TZoneGI.HitTest(Point: TPoint): Boolean;
var
  Diameter: Integer;
begin
  Result := False;
  if Kind = zone_rectangle then Result := ContainsPoint(Point)
  else if Kind = zone_circle then
  begin
    if HitTestBounds.Right - HitTestBounds.Left < HitTestBounds.Bottom - HitTestBounds.Top then
      Diameter := HitTestBounds.Right - HitTestBounds.Left
    else Diameter := HitTestBounds.Bottom - HitTestBounds.Top;
    Result := Sqr(Diameter / 2) >= PointDistanceSquared(MakePointF((HitTestBounds.Left + HitTestBounds.Right) div 2,
      (HitTestBounds.Top + HitTestBounds.Bottom) div 2), PointToPointF(Point));
  end;
end;
{ @end $4A2980 }

{ @routine $4A2A54 TZoneGI_OnActivate }
procedure TZoneGI.OnActivate;
begin
  inherited OnActivate;
  if HitTest(MessageLoop.GetCursorPoint) then
  begin
    if not CursorInside then
    begin
      CursorInside := True;
      if Assigned(EnterCallback) then EnterCallback(Self);
    end;
  end
  else if CursorInside = True then
  begin
    CursorInside := False;
    if Assigned(LeaveCallback) then LeaveCallback(Self);
  end;
end;
{ @end $4A2A54 }

{ @routine $4A2AD0 TZoneGI_OnDeactivate }
procedure TZoneGI.OnDeactivate;
begin
  inherited OnDeactivate;
  if CursorInside then
  begin
    CursorInside := False;
    if Assigned(LeaveCallback) then LeaveCallback(Self);
  end;
end;
{ @end $4A2AD0 }

{ @routine $4A2B04 TZoneGI_OnMouseEnter }
procedure TZoneGI.OnMouseEnter;
begin
  inherited OnMouseEnter;
  if HitTest(MessageLoop.GetCursorPoint) then
  begin
    if not CursorInside then
    begin
      CursorInside := True;
      if Assigned(EnterCallback) then EnterCallback(Self);
    end;
  end
  else if CursorInside = True then
  begin
    CursorInside := False;
    if Assigned(LeaveCallback) then LeaveCallback(Self);
  end;
end;
{ @end $4A2B04 }

{ @routine $4A2B80 TZoneGI_OnMouseLeave }
procedure TZoneGI.OnMouseLeave;
begin
  inherited OnMouseLeave;
  if CursorInside then
  begin
    CursorInside := False;
    if Assigned(LeaveCallback) then LeaveCallback(Self);
  end;
end;
{ @end $4A2B80 }

{ @routine $4A2BB4 TZoneGI_ProcessMouseMove }
procedure TZoneGI.ProcessMouseMove(KeyState: Cardinal; Point: TPoint);
begin
  inherited ProcessMouseMove(KeyState, Point);
  if HitTest(Point) then
  begin
    if not CursorInside then
    begin
      CursorInside := True;
      if Assigned(EnterCallback) then EnterCallback(Self);
    end;
  end
  else if CursorInside = True then
  begin
    CursorInside := False;
    if Assigned(LeaveCallback) then LeaveCallback(Self);
  end;
end;
{ @end $4A2BB4 }

{ @routine $4A2C34 TZoneGI_ProcessLeftButtonDown }
procedure TZoneGI.ProcessLeftButtonDown(KeyState: Cardinal; Point: TPoint);
begin
  inherited ProcessLeftButtonDown(KeyState, Point);
  if HitTest(Point) then
  begin
    if not CursorInside then
    begin
      CursorInside := True;
      if Assigned(EnterCallback) then EnterCallback(Self);
    end;
    if Assigned(ZoneMouseDownCallback) then ZoneMouseDownCallback(Self, KeyState, Point);
  end
  else if CursorInside = True then
  begin
    CursorInside := False;
    if Assigned(LeaveCallback) then LeaveCallback(Self);
  end;
end;
{ @end $4A2C34 }

{ @routine $4A2CD0 TZoneGI_ProcessLeftButtonUp }
procedure TZoneGI.ProcessLeftButtonUp(KeyState: Cardinal; Point: TPoint);
begin
  inherited ProcessLeftButtonDown(KeyState, Point);
  if HitTest(Point) then
  begin
    if not CursorInside then
    begin
      CursorInside := True;
      if Assigned(EnterCallback) then EnterCallback(Self);
    end;
    if Assigned(ZoneMouseUpCallback) then ZoneMouseUpCallback(Self, KeyState, Point);
  end
  else if CursorInside = True then
  begin
    CursorInside := False;
    if Assigned(LeaveCallback) then LeaveCallback(Self);
  end;
end;
{ @end $4A2CD0 }

{ @routine $4A2D6C TZoneGI_LoadFromConfigPath }
procedure TZoneGI.LoadFromConfigPath(const Path: WideString);
begin
  inherited LoadFromConfigPath(Path);
  LoadZoneProperties(UiStyleConfig.GetBlockByPath(Path));
end;
{ @end $4A2D6C }

{ @routine $4A2D98 TZoneGI_LoadFromBlock }
procedure TZoneGI.LoadFromBlock(Block: TBlockParEC);
begin
  inherited LoadFromBlock(Block);
  LoadZoneProperties(Block);
end;
{ @end $4A2D98 }

{ @routine $4A2DB4 TZoneGI_LoadZoneProperties }
procedure TZoneGI.LoadZoneProperties(Block: TBlockParEC);
var
  Value: WideString;
begin
  if Block.CountParams('Kind') > 0 then
  begin
    Value := Block.GetParam('Kind');
    if Value = 'Rect' then SetKind(zone_rectangle)
    else if Value = 'Circle' then SetKind(zone_circle);
  end;
end;
{ @end $4A2DB4 }

{ @routine $4A2E74 TZoneGI_UpdateAutoGeometry }
procedure TZoneGI.UpdateAutoGeometry;
begin
  inherited UpdateAutoGeometry;
end;
{ @end $4A2E74 }

end.
