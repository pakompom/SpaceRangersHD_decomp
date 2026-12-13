unit fCount1;

interface

uses Classes, Types, GI_MessageLoop;

type
  TfCount1 = class(TMessageLoopGI) // @size $FC
  public
    ImagePath: WideString; // @offset $D0
    KindImagePath: WideString; // @offset $D4 Empty selects the alternate count layout.
    Caption: WideString; // @offset $D8
    Minimum: Integer; // @offset $DC
    Maximum: Integer; // @offset $E0 Slider and arrow range.
    Limit: Integer; // @offset $E4 Highest acceptable value; larger values remain selectable but are red and cannot be accepted.
    Value: Integer; // @offset $E8
    Items: TList; // @offset $EC Optional borrowed PWideString labels indexed by Value - Minimum.
    Dragging: Boolean; // @offset $F0
    RepeatTimer: TCallbackTimerIdGI; // @offset $F4
    RepeatCount: Cardinal; // @offset $F8
    procedure OnOpen; override; // @addr $5F4F5C
    procedure OnClose; override; // @addr $5F52E8
    procedure ProcessCallbackTimers; override; // @addr $5F5BD8
    procedure ProcessMouseWheel(KeyState: Cardinal; Point: TPoint; Delta: Integer); override; // @addr $5F5B90
    procedure InitializeLayout; override; // @addr $5F4E4C
    constructor Create; // @addr $5F4DEC
    destructor Destroy; override; // @addr $5F4E24
    procedure RefreshValue; // @addr $5F5308
    procedure AddPressed(Sender: TObjectGI); // @addr $5F5724
    procedure SubPressed(Sender: TObjectGI); // @addr $5F5790
    procedure AddReleased(Sender: TObjectGI); // @addr $5F57FC
    procedure SubReleased(Sender: TObjectGI); // @addr $5F581C
    procedure RepeatChange(Timer: TCallbackTimerIdGI; Data: Cardinal); // @addr $5F583C
    procedure MaxClicked(Sender: TObjectGI); // @addr $5F59A0
    procedure AcceptClicked(Sender: TObjectGI); // @addr $5F59C0
    procedure CancelClicked(Sender: TObjectGI); // @addr $5F59D8
    procedure BarMouseDown(Sender: TObjectGI; KeyState: Cardinal; Point: TPoint); // @addr $5F59F0
    procedure MainMouseUp(Sender: TObjectGI; KeyState: Cardinal; Point: TPoint); // @addr $5F5A1C
    procedure MainMouseMove(Sender: TObjectGI; KeyState: Cardinal; Point: TPoint); // @addr $5F5A3C
    procedure MainKeyDown(Sender: TObjectGI; Key: Cardinal); // @addr $5F5C00
  end;
function ShowNumberDialog(Parent: TMessageLoopGI; const ImagePath: WideString; const KindImagePath: WideString; const Caption: WideString; Minimum: Integer; Maximum: Integer; Limit: Integer; Items: TList; var Value: Integer): Cardinal; // @addr $5F5C98 @note "Borrows optional PWideString choices. Maximum bounds the slider; Limit bounds acceptance and the Max button."

implementation

uses GI_Main, Math, SysUtils, Windows, GR_Main, Globals, GlobalsV, GI_GraphBuf, GI_Image, GI_Label, GI_GraphButton;


{ @routine $5F4DEC TfCount1_Create }
constructor TfCount1.Create;
begin
  inherited;
end;
{ @end $5F4DEC }

{ @routine $5F4E24 TfCount1_Destroy }
destructor TfCount1.Destroy;
begin
  inherited;
end;
{ @end $5F4E24 }

{ @routine $5F4E4C TfCount1_InitializeLayout }
procedure TfCount1.InitializeLayout;
begin
  ViewportRect := Classes.Rect(0,0,GameScreenWidth,GameScreenHeight);
  with GetByName('MainPanel') do
  begin
    SetSize(Classes.Point(GameScreenWidth,GameScreenHeight));
    FindByNameRecursive('BGBuf').SetSize(Classes.Point(GameScreenWidth,GameScreenHeight));
    with FindByNameRecursive('Ok').Parent do
      SetPosition(Classes.Point(LocalPosition.X + ExtraScreenWidth div 2,LocalPosition.Y + ExtraScreenHeight div 2));
  end;
end;
{ @end $5F4E4C }

{ @routine $5F4F5C TfCount1_OnOpen }
procedure TfCount1.OnOpen;
begin
  Dragging := False;
  with GetByName('ItemImage') as TImageGI do
  begin
    ImageSourcePath := Self.ImagePath;
    KindX := image_x_center;
    KindY := image_y_center;
    SetActive(True);
  end;
  (GetByName('Caption') as TLabelGI).Text := Caption;
  (GetByName('BGBuf') as TGraphBufGI).BindExternalGraphBuf(AuxRenderBuffer);
  with GetByName('Add') as TGraphButtonGI do
  begin
    DownCallback := AddPressed;
    UpCallback := AddReleased;
  end;
  with GetByName('Sub') as TGraphButtonGI do
  begin
    DownCallback := SubPressed;
    UpCallback := SubReleased;
  end;
  (GetByName('Max') as TGraphButtonGI).UpCallback := MaxClicked;
  (GetByName('Ok') as TGraphButtonGI).UpCallback := AcceptClicked;
  (GetByName('Close') as TGraphButtonGI).UpCallback := CancelClicked;
  GetByName('PanelBar').LeftButtonDownCallback := BarMouseDown;
  with GetByName('MainPanel') do
  begin
    MouseMoveCallback := MainMouseMove;
    LeftButtonUpCallback := MainMouseUp;
    KeyDownCallback := MainKeyDown;
  end;
  if KindImagePath <> '' then
  begin
    with GetByName('Kind0') as TImageGI do
    begin
      ImageSourcePath := KindImagePath;
      SetActive(True);
    end;
    GetByName('Count').SetActive(True);
    GetByName('Kind1').SetActive(False);
    GetByName('Count2').SetActive(False);
  end
  else
  begin
    GetByName('Kind1').SetActive(True);
    GetByName('Count2').SetActive(True);
    GetByName('Count').SetActive(False);
    GetByName('Kind0').SetActive(False);
  end;
  RefreshValue;
end;
{ @end $5F4F5C }

{ @routine $5F52E8 TfCount1_OnClose }
procedure TfCount1.OnClose;
begin
  if RepeatTimer <> 0 then
  begin
    CancelCallbackTimer(RepeatTimer);
    RepeatTimer := 0;
  end;
end;
{ @end $5F52E8 }

{ @routine $5F5308 TfCount1_RefreshValue }
procedure TfCount1.RefreshValue;
var
  Width, Position: Integer;
begin
  Width := GetByName('BarRange').ClientSize.X + 2;
  if Maximum - Minimum <= 0 then Position := Width - 1
  else Position := Round((Value - Minimum) / (Maximum - Minimum) * (Width - 1));
  with GetByName('Bar') do SetPosition(Classes.Point(-1 + Position - ClientSize.X div 2,0));
  with GetByName('BarArrow') do SetPosition(Classes.Point(Position + 3,0));
  (GetByName('Ok') as TGraphButtonGI).SetDisabled(Value > Limit);
  if Value <= Limit then
  begin
    (GetByName('Count') as TLabelGI).SetTextColor(CurrentPixelFormat.PackRgbBytes(0,0,0));
    (GetByName('Count2') as TLabelGI).SetTextColor(CurrentPixelFormat.PackRgbBytes(0,0,0));
  end
  else
  begin
    (GetByName('Count') as TLabelGI).SetTextColor(CurrentPixelFormat.PackRgbBytes(255,0,0));
    (GetByName('Count2') as TLabelGI).SetTextColor(CurrentPixelFormat.PackRgbBytes(255,0,0));
  end;
  if Items <> nil then
  begin
    (GetByName('Count') as TLabelGI).Text := PWideString(Items[Value - Minimum])^;
    (GetByName('Count2') as TLabelGI).Text := PWideString(Items[Value - Minimum])^;
  end
  else
  begin
    (GetByName('Count') as TLabelGI).Text := IntToStr(Value);
    (GetByName('Count2') as TLabelGI).Text := IntToStr(Value);
  end;
  (GetByName('Add') as TGraphButtonGI).SetDisabled(Value = Maximum);
  (GetByName('Sub') as TGraphButtonGI).SetDisabled(Value = Minimum);
  (GetByName('Max') as TGraphButtonGI).SetDisabled(Value = Min(Limit,Maximum));
end;
{ @end $5F5308 }

{ @routine $5F5724 TfCount1_AddPressed }
procedure TfCount1.AddPressed(Sender: TObjectGI);
begin
  if not Dragging then
  begin
    if Value < Maximum then Inc(Value);
    RefreshValue;
    if RepeatTimer <> 0 then
    begin
      CancelCallbackTimer(RepeatTimer);
      RepeatTimer := 0;
    end;
    RepeatTimer := ScheduleCallbackTimer(300,50,RepeatChange,1);
    RepeatCount := 0;
  end;
end;
{ @end $5F5724 }

{ @routine $5F5790 TfCount1_SubPressed }
procedure TfCount1.SubPressed(Sender: TObjectGI);
begin
  if not Dragging then
  begin
    if Value > Minimum then Dec(Value);
    RefreshValue;
    if RepeatTimer <> 0 then
    begin
      CancelCallbackTimer(RepeatTimer);
      RepeatTimer := 0;
    end;
    RepeatTimer := ScheduleCallbackTimer(300,50,RepeatChange);
    RepeatCount := 0;
  end;
end;
{ @end $5F5790 }

{ @routine $5F57FC TfCount1_AddReleased }
procedure TfCount1.AddReleased(Sender: TObjectGI);
begin
  if RepeatTimer <> 0 then
  begin
    CancelCallbackTimer(RepeatTimer);
    RepeatTimer := 0;
  end;
end;
{ @end $5F57FC }

{ @routine $5F581C TfCount1_SubReleased }
procedure TfCount1.SubReleased(Sender: TObjectGI);
begin
  if RepeatTimer <> 0 then
  begin
    CancelCallbackTimer(RepeatTimer);
    RepeatTimer := 0;
  end;
end;
{ @end $5F581C }

{ @routine $5F583C TfCount1_RepeatChange }
procedure TfCount1.RepeatChange(Timer: TCallbackTimerIdGI; Data: Cardinal);
var
  Step: Cardinal;
begin
  Step := Round(Exp(RepeatCount * 0.1));
  if Cardinal(Maximum - Minimum) div 10 < Step then Step := (Maximum - Minimum) div 10
  else Inc(RepeatCount);
  Step := Max(1,Step);
  if Data > 0 then Inc(Value,Min(Maximum - Value,Step))
  else Dec(Value,Min(Value - Minimum,Step));
  RefreshValue;
end;
{ @end $5F583C }

{ @routine $5F59A0 TfCount1_MaxClicked }
procedure TfCount1.MaxClicked(Sender: TObjectGI);
begin
  Value := Min(Limit,Maximum);
  RefreshValue;
end;
{ @end $5F59A0 }

{ @routine $5F59C0 TfCount1_AcceptClicked }
procedure TfCount1.AcceptClicked(Sender: TObjectGI);
begin
  if ExitCode = 0 then RequestClose(1) else RequestClose(ExitCode);
end;
{ @end $5F59C0 }

{ @routine $5F59D8 TfCount1_CancelClicked }
procedure TfCount1.CancelClicked(Sender: TObjectGI);
begin
  if ExitCode = 0 then RequestClose(2) else RequestClose(ExitCode);
end;
{ @end $5F59D8 }

{ @routine $5F59F0 TfCount1_BarMouseDown }
procedure TfCount1.BarMouseDown(Sender: TObjectGI; KeyState: Cardinal; Point: TPoint);
begin
  Dragging := True;
  MainMouseMove(Sender,KeyState,Point);
end;
{ @end $5F59F0 }

{ @routine $5F5A1C TfCount1_MainMouseUp }
procedure TfCount1.MainMouseUp(Sender: TObjectGI; KeyState: Cardinal; Point: TPoint);
begin
  Dragging := False;
end;
{ @end $5F5A1C }

{ @routine $5F5A3C TfCount1_MainMouseMove }
procedure TfCount1.MainMouseMove(Sender: TObjectGI; KeyState: Cardinal; Point: TPoint);
var
  X, Width: Integer;
begin
  if Dragging then
  begin
    X := GetByName('BarRange').ToLocalPoint(GetCursorPoint).X;
    Width := GetByName('BarRange').ClientSize.X + 2;
    Value := Round(Min(1.0,Max(0.0,(X - 1) / (Width - 1))) * (Maximum - Minimum) + Minimum);
    if Value < Minimum then Value := Minimum
    else if Value > Maximum then Value := Maximum;
    RefreshValue;
  end;
end;
{ @end $5F5A3C }

{ @routine $5F5B90 TfCount1_ProcessMouseWheel }
procedure TfCount1.ProcessMouseWheel(KeyState: Cardinal; Point: TPoint; Delta: Integer);
begin
  if Delta = -WHEEL_DELTA then
  begin
    if Value < Maximum then Inc(Value);
    RefreshValue;
  end
  else if Delta = WHEEL_DELTA then
  begin
    if Value > Minimum then Dec(Value);
    RefreshValue;
  end;
end;
{ @end $5F5B90 }

{ @routine $5F5BD8 TfCount1_ProcessCallbackTimers }
procedure TfCount1.ProcessCallbackTimers;
begin
  inherited;
  if ParentLoop.ExitCode <> 0 then
    if ExitCode = 0 then RequestClose(255);
end;
{ @end $5F5BD8 }

{ @routine $5F5C00 TfCount1_MainKeyDown }
procedure TfCount1.MainKeyDown(Sender: TObjectGI; Key: Cardinal);
begin
  if Key = VK_LEFT then
  begin
    if Value > Minimum then Dec(Value);
    RefreshValue;
  end
  else if Key = VK_RIGHT then
  begin
    if Value < Maximum then Inc(Value);
    RefreshValue;
  end
  else if Key = VK_HOME then
  begin
    Value := Minimum;
    RefreshValue;
  end
  else if Key = VK_END then
  begin
    Value := Maximum;
    RefreshValue;
  end
  else if Key = VK_ESCAPE then CancelClicked(nil)
  else if (Key = VK_RETURN) and (Value <= Limit) then AcceptClicked(nil);
end;
{ @end $5F5C00 }

{ @routine $5F5C98 ShowNumberDialog }
function ShowNumberDialog(Parent: TMessageLoopGI; const ImagePath, KindImagePath, Caption: WideString; Minimum, Maximum, Limit: Integer; Items: TList; var Value: Integer): Cardinal;
var
  Dialog: TfCount1;
  State: TCursorStateGI;
begin
  Parent.RootUiObject.OnModalSuspend;
  Parent.CaptureCursorState(@State);
  Parent.ShowCursor := False;
  Parent.DrawQueuedUpdateRects;
  CaptureScreenBackground(False,0);
  Dialog := TfCount1.Create;
  Dialog.ParentLoop := Parent;
  Parent.ChildLoop := Dialog;
  Dialog.InitializeFromConfig(UiStyleConfig,'Number',True);
  Dialog.InitializeLayout;
  try
    Dialog.ImagePath := ImagePath;
    Dialog.KindImagePath := KindImagePath;
    Dialog.Caption := Caption;
    Dialog.Minimum := Minimum;
    Dialog.Maximum := Maximum;
    Dialog.Limit := Limit;
    Dialog.Value := Value;
    Dialog.Items := Items;
    Result := Dialog.Run;
    Value := Dialog.Value;
    Parent.InvalidateViewport;
  finally
    Parent.ChildLoop := nil;
    Dialog.Free;
  end;
  Parent.RestoreCursorState(@State);
  Parent.UpdateCursorPosition;
  Parent.RootUiObject.OnModalResume;
end;
{ @end $5F5C98 }

end.
