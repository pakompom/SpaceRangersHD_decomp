unit GI_CountBar;

interface

uses EC_BlockPar, GI_GraphButton, GI_Image, GI_MessageLoop, Types;

const
  countbar_horizontal = 1;

type
  TCountBarGI = class(TObjectGI) // @size 0x15C
  public
    Minimum: Integer; // @offset 0x120
    Maximum: Integer; // @offset 0x124
    Position: Integer; // @offset 0x128
    Orientation: Integer; // @offset 0x12C
    Step: Integer; // @offset 0x130
    DecreaseButton: TGraphButtonGI; // @offset 0x134
    IncreaseButton: TGraphButtonGI; // @offset 0x138
    AfterThumbImage: TImageGI; // @offset 0x13C
    BeforeThumbImage: TImageGI; // @offset 0x140
    ThumbButton: TGraphButtonGI; // @offset 0x144
    MarkerImage: TImageGI; // @offset 0x148
    PositionChangedCallback: TObjectNotifyEventGI; // @offset $150
    RepeatTimer: TCallbackTimerIdGI; // @offset 0x158
    procedure LoadFromConfigPath(const Path: WideString); override; // @addr 0x004A0254
    procedure ProcessMouseMove(KeyState: Cardinal; Point: TPoint); override; // @addr 0x0049FF64
    procedure OnMouseEnter; override; // @addr 0x004A0094
    procedure OnMouseLeave; override; // @addr 0x004A009C
    procedure ProcessLeftButtonDown(KeyState: Cardinal; Point: TPoint); override; // @addr 0x004A00A4
    procedure ProcessLeftButtonUp(KeyState: Cardinal; Point: TPoint); override; // @addr 0x004A0218
    procedure LoadFromBlock(Block: TBlockParEC); override; // @addr 0x004A0280
    constructor Create(Owner: TObjectGI); // @addr 0x0049F894
    destructor Destroy; override; // @addr 0x0049F9DC
    procedure SetRange(MinValue: Integer; MaxValue: Integer); // @addr 0x0049FAA8
    procedure SetPositionInternal(Value: Integer); // @addr 0x0049FB14 @note "Clamps without invoking PositionChangedCallback."
    procedure SetPosition(Value: Integer); // @addr 0x0049FB64 @note "Notifies only while Active and when the requested value differs from the previous position."
    procedure UpdateLayout; // @addr 0x0049FBCC
    procedure AutoRepeat(Timer: TCallbackTimerIdGI; UserData: Cardinal); // @addr 0x0049FE50
    procedure DecreasePressed(Sender: TObjectGI); // @addr 0x0049FEBC
    procedure IncreasePressed(Sender: TObjectGI); // @addr 0x0049FF10
    procedure LoadCountBarProperties(Block: TBlockParEC); // @addr 0x004A029C
  end;

implementation

uses GR_Main, Classes, EC_Struct, GI_Main;

{ @routine $49F894 TCountBarGI_Create }
constructor TCountBarGI.Create(Owner: TObjectGI);
begin
  inherited Create(Owner);
  Orientation := countbar_horizontal;
  Minimum := 0;
  Maximum := 100;
  Position := 0;
  Step := 1;
  DecreaseButton := TGraphButtonGI.Create(Self);
  IncreaseButton := TGraphButtonGI.Create(Self);
  AfterThumbImage := TImageGI.Create(Self);
  BeforeThumbImage := TImageGI.Create(Self);
  ThumbButton := TGraphButtonGI.Create(Self);
  MarkerImage := TImageGI.Create(Self);
  DecreaseButton.DownCallback := DecreasePressed;
  IncreaseButton.DownCallback := IncreasePressed;
  AfterThumbImage.KindX := image_x_tile_left;
  AfterThumbImage.KindY := image_y_tile_top;
  BeforeThumbImage.KindX := image_x_tile_left;
  BeforeThumbImage.KindY := image_y_tile_top;
  ThumbButton.SetKind(button_toggle);
end;
{ @end $49F894 }

{ @routine $49F9DC TCountBarGI_Destroy }
destructor TCountBarGI.Destroy;
begin
  if DecreaseButton <> nil then
  begin
    DecreaseButton.Free;
    DecreaseButton := nil;
  end;
  if IncreaseButton <> nil then
  begin
    IncreaseButton.Free;
    IncreaseButton := nil;
  end;
  if AfterThumbImage <> nil then
  begin
    AfterThumbImage.Free;
    AfterThumbImage := nil;
  end;
  if BeforeThumbImage <> nil then
  begin
    BeforeThumbImage.Free;
    BeforeThumbImage := nil;
  end;
  if ThumbButton <> nil then
  begin
    ThumbButton.Free;
    ThumbButton := nil;
  end;
  if MarkerImage <> nil then
  begin
    MarkerImage.Free;
    MarkerImage := nil;
  end;
  if RepeatTimer <> 0 then
  begin
    MessageLoop.CancelCallbackTimer(RepeatTimer);
    RepeatTimer := 0;
  end;
  inherited Destroy;
end;
{ @end $49F9DC }

{ @routine $49FAA8 TCountBarGI_SetRange }
procedure TCountBarGI.SetRange(MinValue, MaxValue: Integer);
begin
  if (Maximum <> MaxValue) or (Minimum <> MinValue) then
  begin
    if MinValue > MaxValue then MinValue := MaxValue;
    Minimum := MinValue;
    Maximum := MaxValue;
    if Position < Minimum then SetPositionInternal(Minimum);
    if Position > Maximum then SetPositionInternal(Maximum);
    if Active = True then
    begin
      UpdateLayout;
      Invalidate;
    end;
  end;
end;
{ @end $49FAA8 }

{ @routine $49FB14 TCountBarGI_SetPositionInternal }
procedure TCountBarGI.SetPositionInternal(Value: Integer);
begin
  if Position = Value then Exit;
  Position := Value;
  if Position < Minimum then Position := Minimum;
  if Position > Maximum then Position := Maximum;
  if Active <> True then Exit;
  UpdateLayout;
  Invalidate;
end;
{ @end $49FB14 }

{ @routine $49FB64 TCountBarGI_SetPosition }
procedure TCountBarGI.SetPosition(Value: Integer);
begin
  if Position = Value then Exit;
  Position := Value;
  if Position < Minimum then Position := Minimum;
  if Position > Maximum then Position := Maximum;
  if Active <> True then Exit;
  UpdateLayout;
  Invalidate;
  if Assigned(PositionChangedCallback) then PositionChangedCallback(Self);
end;
{ @end $49FB64 }

{ @routine $49FBCC TCountBarGI_UpdateLayout }
procedure TCountBarGI.UpdateLayout;
var
  TrackWidth, ThumbLeft, ThumbRight: Integer;
  ThumbSize, IncreaseSize, DecreaseSize: TPoint;
begin
  if Orientation <> countbar_horizontal then Exit;
  ThumbSize := ThumbButton.GetMaxStateImageSize;
  DecreaseSize := DecreaseButton.GetMaxStateImageSize;
  IncreaseSize := IncreaseButton.GetMaxStateImageSize;
  TrackWidth := ClientSize.X - ThumbSize.X - IncreaseSize.X - DecreaseSize.X;
  if Maximum - Minimum = 0 then ThumbLeft := IncreaseSize.X
  else ThumbLeft := Integer(Round(TrackWidth * (Position - Minimum) / (Maximum - Minimum))) - ThumbSize.X div 2 + IncreaseSize.X + ThumbSize.X div 2;
  ThumbRight := ThumbLeft + ThumbSize.X;
  DecreaseButton.Pos := Classes.Point(0, 0);
  DecreaseButton.ObjectSize := DecreaseSize;
  IncreaseButton.Pos := Classes.Point(ClientSize.X - IncreaseSize.X, 0);
  IncreaseButton.ObjectSize := IncreaseSize;
  BeforeThumbImage.Pos := Classes.Point(DecreaseSize.X, 0);
  BeforeThumbImage.ObjectSize := Classes.Point(ThumbLeft - DecreaseSize.X, AfterThumbImage.GetContentSize.Y);
  AfterThumbImage.Pos := Classes.Point(ThumbRight, 0);
  AfterThumbImage.ObjectSize := Classes.Point(ClientSize.X - ThumbRight - IncreaseSize.X, BeforeThumbImage.GetContentSize.Y);
  ThumbButton.Pos := Classes.Point(ThumbLeft, 0);
  ThumbButton.ObjectSize := Classes.Point(ThumbRight - ThumbLeft, ThumbSize.Y);
  AfterThumbImage.KindX := image_x_tile_right;
  BeforeThumbImage.KindX := image_x_tile_left;
  MarkerImage.Pos := AddPoints(ThumbButton.LocalPosition, HalfPoint(ThumbButton.ClientSize));
  if DecreaseButton.Kind = button_push_can_disable then DecreaseButton.SetDisabled(Position <= Minimum);
  if IncreaseButton.Kind = button_push_can_disable then IncreaseButton.SetDisabled(Position >= Maximum);
end;
{ @end $49FBCC }

{ @routine $49FE50 TCountBarGI_AutoRepeat }
procedure TCountBarGI.AutoRepeat(Timer: TCallbackTimerIdGI; UserData: Cardinal);
begin
  if DecreaseButton.Down then SetPosition(Position - Step)
  else if IncreaseButton.Down then SetPosition(Position + Step)
  else
  if RepeatTimer <> 0 then
  begin
    MessageLoop.CancelCallbackTimer(RepeatTimer);
    RepeatTimer := 0;
  end;
end;
{ @end $49FE50 }

{ @routine $49FEBC TCountBarGI_DecreasePressed }
procedure TCountBarGI.DecreasePressed(Sender: TObjectGI);
begin
  SetPosition(Position - Step);
  if RepeatTimer <> 0 then
  begin
    MessageLoop.CancelCallbackTimer(RepeatTimer);
    RepeatTimer := 0;
  end;
  RepeatTimer := MessageLoop.ScheduleCallbackTimer(300, 50, AutoRepeat);
end;
{ @end $49FEBC }

{ @routine $49FF10 TCountBarGI_IncreasePressed }
procedure TCountBarGI.IncreasePressed(Sender: TObjectGI);
begin
  SetPosition(Position + Step);
  if RepeatTimer <> 0 then
  begin
    MessageLoop.CancelCallbackTimer(RepeatTimer);
    RepeatTimer := 0;
  end;
  RepeatTimer := MessageLoop.ScheduleCallbackTimer(300, 50, AutoRepeat);
end;
{ @end $49FF10 }

{ @routine $49FF64 TCountBarGI_ProcessMouseMove }
procedure TCountBarGI.ProcessMouseMove(KeyState: Cardinal; Point: TPoint);
var TrackStart, TrackEnd: Integer;
begin
  inherited ProcessMouseMove(KeyState, Point);
  Point := ToLocalPoint(Point);
  if not ThumbButton.Down or (Orientation <> countbar_horizontal) then Exit;
  TrackStart := DecreaseButton.GetMaxStateImageSize.X + ThumbButton.GetMaxStateImageSize.X div 2;
  TrackEnd := ClientSize.X - IncreaseButton.GetMaxStateImageSize.X -
    (ThumbButton.GetMaxStateImageSize.X - ThumbButton.GetMaxStateImageSize.X div 2);
  if Maximum - Minimum = 0 then SetPosition(Minimum)
  else SetPosition(Integer(Round((Point.X - TrackStart) / (TrackEnd - TrackStart) * (Maximum - Minimum))) + Minimum);
end;
{ @end $49FF64 }

{ @routine $4A0094 TCountBarGI_OnMouseEnter }
procedure TCountBarGI.OnMouseEnter;
begin
  inherited OnMouseEnter;
end;
{ @end $4A0094 }

{ @routine $4A009C TCountBarGI_OnMouseLeave }
procedure TCountBarGI.OnMouseLeave;
begin
  inherited OnMouseLeave;
end;
{ @end $4A009C }

{ @routine $4A00A4 TCountBarGI_ProcessLeftButtonDown }
procedure TCountBarGI.ProcessLeftButtonDown(KeyState: Cardinal; Point: TPoint);
var TrackStart, TrackEnd: Integer;
begin
  inherited ProcessLeftButtonDown(KeyState, Point);
  if Active then MessageLoop.SetFocusedControl(Self);
  Point := ToLocalPoint(Point);
  if Orientation <> countbar_horizontal then Exit;
  TrackStart := DecreaseButton.GetMaxStateImageSize.X + ThumbButton.GetMaxStateImageSize.X div 2;
  TrackEnd := ClientSize.X - IncreaseButton.GetMaxStateImageSize.X -
    (ThumbButton.GetMaxStateImageSize.X - ThumbButton.GetMaxStateImageSize.X div 2);
  if (Point.X >= DecreaseButton.GetMaxStateImageSize.X) and
    (Point.X <= ClientSize.X - IncreaseButton.GetMaxStateImageSize.X) then
  begin
    if Maximum - Minimum = 0 then SetPosition(Minimum)
    else SetPosition(Integer(Round((Point.X - TrackStart) / (TrackEnd - TrackStart) * (Maximum - Minimum))) + Minimum);
    ThumbButton.SetDown(True);
  end;
end;
{ @end $4A00A4 }

{ @routine $4A0218 TCountBarGI_ProcessLeftButtonUp }
procedure TCountBarGI.ProcessLeftButtonUp(KeyState: Cardinal; Point: TPoint);
begin
  inherited ProcessLeftButtonUp(KeyState, Point);
  ThumbButton.SetDown(False);
  if MessageLoop.FocusedControl = Self then MessageLoop.SetFocusedControl(nil);
end;
{ @end $4A0218 }

{ @routine $4A0254 TCountBarGI_LoadFromConfigPath }
procedure TCountBarGI.LoadFromConfigPath(const Path: WideString);
begin
  inherited LoadFromConfigPath(Path);
  LoadCountBarProperties(UiStyleConfig.GetBlockByPath(Path));
end;
{ @end $4A0254 }

{ @routine $4A0280 TCountBarGI_LoadFromBlock }
procedure TCountBarGI.LoadFromBlock(Block: TBlockParEC);
begin
  inherited LoadFromBlock(Block);
  LoadCountBarProperties(Block);
end;
{ @end $4A0280 }

{ @routine $4A029C TCountBarGI_LoadCountBarProperties }
procedure TCountBarGI.LoadCountBarProperties(Block: TBlockParEC);
begin
  if Block.CountParams('ImageDecNormal') > 0 then DecreaseButton.SetImageNormalPath(Block.GetParam('ImageDecNormal'));
  if Block.CountParams('ImageDecNormalA') > 0 then DecreaseButton.SetImageNormalActivePath(Block.GetParam('ImageDecNormalA'));
  if Block.CountParams('ImageDecDown') > 0 then DecreaseButton.SetImageDownPath(Block.GetParam('ImageDecDown'));
  if Block.CountParams('ImageIncNormal') > 0 then IncreaseButton.SetImageNormalPath(Block.GetParam('ImageIncNormal'));
  if Block.CountParams('ImageIncNormalA') > 0 then IncreaseButton.SetImageNormalActivePath(Block.GetParam('ImageIncNormalA'));
  if Block.CountParams('ImageIncDown') > 0 then IncreaseButton.SetImageDownPath(Block.GetParam('ImageIncDown'));
  if Block.CountParams('ImageTrackMin') > 0 then AfterThumbImage.ImageSourcePath := Block.GetParam('ImageTrackMin');
  if Block.CountParams('ImageTrackMax') > 0 then BeforeThumbImage.ImageSourcePath := Block.GetParam('ImageTrackMax');
  if Block.CountParams('ImageTrackPolNormal') > 0 then ThumbButton.SetImageNormalPath(Block.GetParam('ImageTrackPolNormal'));
  if Block.CountParams('ImageTrackPolNormalA') > 0 then ThumbButton.SetImageNormalActivePath(Block.GetParam('ImageTrackPolNormalA'));
  if Block.CountParams('ImageTrackPolDown') > 0 then ThumbButton.SetImageDownPath(Block.GetParam('ImageTrackPolDown'));
  if Block.CountParams('ImageTrackUp') > 0 then MarkerImage.ImageSourcePath := Block.GetParam('ImageTrackUp');
  UpdateLayout;
end;
{ @end $4A029C }

end.
