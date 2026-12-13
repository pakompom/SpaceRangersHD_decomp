unit GI_Door;


interface

uses EC_BlockPar, GI_GAI, GI_MessageLoop, Types;

type
  TDoorGI = class(TObjectGI) // @size $138
  public
    Image: TgaiGI; // @offset $120
    FrameStep: Integer; // @offset $124
    StepTimer: TCallbackTimerIdGI; // @offset $128
    StepTime: Integer; // @offset $12C
    ClickCallback: TObjectNotifyEventGI; // @offset $130
    procedure Clear; override; // @addr $4A4BBC
    procedure SetSize(Size: TPoint); override; // @addr $4A4BE0
    procedure LoadFromConfigPath(const Path: WideString); override; // @addr $4A4E3C
    procedure ProcessMouseMove(KeyState: Cardinal; Point: TPoint); override; // @addr $4A4D84
    procedure OnMouseEnter; override; // @addr $4A4D0C
    procedure OnMouseLeave; override; // @addr $4A4D48
    procedure OnActivate; override; // @addr $4A4CCC
    procedure OnDeactivate; override; // @addr $4A4CEC
    procedure ProcessLeftButtonUp(KeyState: Cardinal; Point: TPoint); override; // @addr $4A4DE8
    procedure LoadFromBlock(Block: TBlockParEC); override; // @addr $4A4E68
    constructor Create(Owner: TObjectGI); // @addr $4A4B30
    destructor Destroy; override; // @addr $4A4B7C
    procedure SetStepTime(Value: Integer); // @addr $4A4BC0
    procedure StartStepTimer; // @addr $4A4C0C
    procedure StopStepTimer; // @addr $4A4C44
    procedure StepFrame(Timer: TCallbackTimerIdGI; UserData: Cardinal); // @addr $4A4C68
    procedure LoadDoorProperties(Block: TBlockParEC); // @addr $4A4E84
  end;

implementation

uses GR_Main, SysUtils, GI_Main;

{ @routine $4A4B30 TDoorGI_Create }
constructor TDoorGI.Create(Owner: TObjectGI);
begin
  inherited Create(Owner);
  Image := TgaiGI.Create(Self);
end;
{ @end $4A4B30 }

{ @routine $4A4B7C TDoorGI_Destroy }
destructor TDoorGI.Destroy;
begin
  StopStepTimer;
  Image.Free;
  Image := nil;
  inherited Destroy;
end;
{ @end $4A4B7C }

{ @routine $4A4BBC TDoorGI_Clear }
procedure TDoorGI.Clear;
begin
end;
{ @end $4A4BBC }

{ @routine $4A4BC0 TDoorGI_SetStepTime }
procedure TDoorGI.SetStepTime(Value: Integer);
begin
  if StepTime = Value then Exit;
  StepTime := Value;
  if FrameStep <> 0 then StartStepTimer;
end;
{ @end $4A4BC0 }

{ @routine $4A4BE0 TDoorGI_SetSize }
procedure TDoorGI.SetSize(Size: TPoint);
begin
  inherited SetSize(Size);
  Image.ObjectSize := Size;
end;
{ @end $4A4BE0 }

{ @routine $4A4C0C TDoorGI_StartStepTimer }
procedure TDoorGI.StartStepTimer;
begin
  if FrameStep = 0 then Exit;
  StopStepTimer;
  StepTimer := MessageLoop.ScheduleCallbackTimer(StepTime, StepTime, StepFrame);
end;
{ @end $4A4C0C }

{ @routine $4A4C44 TDoorGI_StopStepTimer }
procedure TDoorGI.StopStepTimer;
begin
  if StepTimer = 0 then Exit;
  MessageLoop.CancelCallbackTimer(StepTimer);
  StepTimer := 0;
end;
{ @end $4A4C44 }

{ @routine $4A4C68 TDoorGI_StepFrame }
procedure TDoorGI.StepFrame(Timer: TCallbackTimerIdGI; UserData: Cardinal);
var Frame: Integer;
begin
  Frame := Image.SequenceFrame + FrameStep;
  if Frame <= 0 then
  begin
    Image.SetSequenceFrame(0);
    StopStepTimer;
    FrameStep := 0;
  end else if Frame >= Image.SequenceFrameCount - 1 then
  begin
    Image.SetSequenceFrame(Image.SequenceFrameCount - 1);
    StopStepTimer;
    FrameStep := 0;
  end else Image.SetSequenceFrame(Frame);
end;
{ @end $4A4C68 }

{ @routine $4A4CCC TDoorGI_OnActivate }
procedure TDoorGI.OnActivate;
begin
  inherited OnActivate;
  Image.SetSequenceFrame(0);
  StopStepTimer;
end;
{ @end $4A4CCC }

{ @routine $4A4CEC TDoorGI_OnDeactivate }
procedure TDoorGI.OnDeactivate;
begin
  inherited OnDeactivate;
  Image.SetSequenceFrame(0);
  StopStepTimer;
end;
{ @end $4A4CEC }

{ @routine $4A4D0C TDoorGI_OnMouseEnter }
procedure TDoorGI.OnMouseEnter;
begin
  inherited OnMouseEnter;
  if IsOccludedAtPoint(MessageLoop.GetCursorPoint) then Exit;
  FrameStep := 1;
  StartStepTimer;
end;
{ @end $4A4D0C }

{ @routine $4A4D48 TDoorGI_OnMouseLeave }
procedure TDoorGI.OnMouseLeave;
begin
  inherited OnMouseLeave;
  if IsOccludedAtPoint(MessageLoop.GetCursorPoint) then Exit;
  FrameStep := -1;
  StartStepTimer;
end;
{ @end $4A4D48 }

{ @routine $4A4D84 TDoorGI_ProcessMouseMove }
procedure TDoorGI.ProcessMouseMove(KeyState: Cardinal; Point: TPoint);
begin
  inherited ProcessMouseMove(KeyState, Point);
  if IsOccludedAtPoint(Point) then
  begin
    FrameStep := -1;
    if StepTimer = 0 then StartStepTimer;
  end else
  begin
    FrameStep := 1;
    if StepTimer = 0 then StartStepTimer;
  end;
end;
{ @end $4A4D84 }

{ @routine $4A4DE8 TDoorGI_ProcessLeftButtonUp }
procedure TDoorGI.ProcessLeftButtonUp(KeyState: Cardinal; Point: TPoint);
begin
  inherited ProcessLeftButtonUp(KeyState, Point);
  if IsOccludedAtPoint(MessageLoop.GetCursorPoint) then Exit;
  if Assigned(ClickCallback) then ClickCallback(Self);
end;
{ @end $4A4DE8 }

{ @routine $4A4E3C TDoorGI_LoadFromConfigPath }
procedure TDoorGI.LoadFromConfigPath(const Path: WideString);
begin
  inherited LoadFromConfigPath(Path);
  LoadDoorProperties(UiStyleConfig.GetBlockByPath(Path));
end;
{ @end $4A4E3C }

{ @routine $4A4E68 TDoorGI_LoadFromBlock }
procedure TDoorGI.LoadFromBlock(Block: TBlockParEC);
begin
  inherited LoadFromBlock(Block);
  LoadDoorProperties(Block);
end;
{ @end $4A4E68 }

{ @routine $4A4E84 TDoorGI_LoadDoorProperties }
procedure TDoorGI.LoadDoorProperties(Block: TBlockParEC);
begin
  FrameStep := 0;
  if Block.CountParams('StepTime') > 0 then SetStepTime(StrToInt(Block.GetParam('StepTime')));
  if Block.CountParams('Image') > 0 then
  begin
    Image.SetImagePath(Block.GetParam('Image'));
    Image.SequenceIndex := 0;
    Image.UpdateAutoGeometry;
  end;
end;
{ @end $4A4E84 }

end.
