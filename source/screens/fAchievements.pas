unit fAchievements;

interface

uses GI_MessageLoop, GI_Image, SimpleSteamApi, Types;

type
  TfAchievementsSlot = record // @size $0C
    Key: WideString; // @offset $00
    Data: PAchievementData; // @offset $04
    Background: TImageGI; // @offset $08
  end;

  TfAchievements = class(TMessageLoopGI) // @size 0xD4
  public
    Rows: array of TfAchievementsSlot; // @offset $D0
    procedure OnOpen; override; // @addr 0x0078EE94
    procedure OnClose; override; // @addr 0x0078EF00
    procedure SelectMusic; override; // @addr 0x0078FB2C
    procedure ProcessMouseWheel(KeyState: Cardinal; Point: TPoint; Delta: Integer); override; // @addr 0x0078F044
    procedure InitializeLayout; override; // @addr 0x0078ECF4
    constructor Create; // @addr 0x0078EC94
    destructor Destroy; override; // @addr 0x0078ECCC
    procedure CloseClicked(Sender: TObjectGI); // @addr 0x0078EF6C
    procedure KeyDown(Sender: TObjectGI; Key: Cardinal); // @addr $78EF9C
    function AppendRow(UnusedIndex: Integer): Integer; // @addr $78F0DC @note "Ignores the argument and appends. The native insertion-shift loop is retained even though it has no iterations."
    procedure RebuildAchievementList; // @addr 0x0078F160
    procedure BuildRow(Owner: TObjectGI); // @addr $78F3DC
    procedure RefreshRowBackground(Index: Integer); // @addr $78FA40
    procedure BuildProgressBars(Owner: TObjectGI; MinValue: Integer; MaxValue: Integer; StoredValue: Integer; CurrentValue: Integer); // @addr $78FB30
  end;

{$IFDEF DECOMP_METADATA}
type
  TAchievementRows = array of TfAchievementsSlot;
{$ENDIF}

implementation

uses GI_Main, Windows, Classes, SysUtils, Math, Achievements, EC_BlockPar, GI_GraphBuf, GI_GraphButton, GI_Label, GI_Panel, GI_PanelScrollBar, GI_ScrollBar, GI_CountBar, GR_Main, GR_GraphBuf, GlobalsV;

{ @routine $78EC94 TfAchievements_Create }
constructor TfAchievements.Create;
begin
  inherited Create;
end;
{ @end $78EC94 }

{ @routine $78ECCC TfAchievements_Destroy }
destructor TfAchievements.Destroy;
begin
  inherited Destroy;
end;
{ @end $78ECCC }

{ @routine $78ECF4 TfAchievements_InitializeLayout }
procedure TfAchievements.InitializeLayout;
begin
  inherited InitializeLayout;
  AppendLogTextThreadSafe('fAchievements... ');
  ViewportRect := Classes.Rect(0, 0, GameScreenWidth, GameScreenHeight);
  with GetByName('') do
  begin
    SetSize(Classes.Point(GameScreenWidth, GameScreenHeight));
    FindByNameRecursive('BGBuf').SetSize(Classes.Point(GameScreenWidth, GameScreenHeight));
    with FindByNameRecursive('MainPanel') do
      SetPosition(Classes.Point((Integer(GameScreenWidth) - ClientSize.X) div 2, (Integer(GameScreenHeight) - ClientSize.Y) div 2));
  end;
  AppendLogLineThreadSafe('ok');
  GetByName('MainPanel').KeyDownCallback := KeyDown;
  (GetByName('ButClose') as TGraphButtonGI).UpCallback := CloseClicked;
end;
{ @end $78ECF4 }

{ @routine $78EE94 TfAchievements_OnOpen }
procedure TfAchievements.OnOpen;
begin
  inherited OnOpen;
  if (PreviousScreenId <> screen_arcade_battle) and (AuxRenderBuffer.GetPixels = nil) then
    CaptureScreenBackground(True, 0);
  (GetByName('BGBuf') as TGraphBufGI).BindExternalGraphBuf(AuxRenderBuffer);
  RebuildAchievementList;
end;
{ @end $78EE94 }

{ @routine $78EF00 TfAchievements_OnClose }
procedure TfAchievements.OnClose;
var
  I: Integer;
begin
  for I := 0 to High(Rows) do FreeAchievementData(Rows[I].Data);
  SetLength(Rows, 0);
  if RequestedScreenId <> screen_arcade_battle then AuxRenderBuffer.Clear;
  inherited OnClose;
end;
{ @end $78EF00 }

{ @routine $78EF6C TfAchievements_CloseClicked }
procedure TfAchievements.CloseClicked(Sender: TObjectGI);
begin
  AuxRenderBuffer.Clear;
  RequestedScreenId := AchievementsReturnScreenId;
  RequestClose(1);
end;
{ @end $78EF6C }

{ @routine $78EF9C TfAchievements_KeyDown }
procedure TfAchievements.KeyDown(Sender: TObjectGI; Key: Cardinal);
begin
  if Key = VK_ESCAPE then CloseClicked(Sender)
  else if Key = VK_PRIOR then
  begin
    with GetByName('PanelSlot') as TPanelScrollBarGI do
      if VerticalScrollBar.Active then
        VerticalScrollBar.SetPosition(VerticalScrollBar.Position - VerticalScrollBar.LargeChange);
  end
  else if Key = VK_NEXT then
    with GetByName('PanelSlot') as TPanelScrollBarGI do
      if VerticalScrollBar.Active then
        VerticalScrollBar.SetPosition(VerticalScrollBar.Position + VerticalScrollBar.LargeChange);

end;
{ @end $78EF9C }

{ @routine $78F044 TfAchievements_ProcessMouseWheel }
procedure TfAchievements.ProcessMouseWheel(KeyState: Cardinal; Point: TPoint; Delta: Integer);
begin
  with GetByName('PanelSlot') as TPanelScrollBarGI do
  begin
    if Delta = WHEEL_DELTA then
    begin
      if VerticalScrollBar.Active then
        VerticalScrollBar.SetPosition(VerticalScrollBar.Position - VerticalScrollBar.SmallChange);
      PostMouseMoveMessage;
    end
    else if Delta = -WHEEL_DELTA then
    begin
      if VerticalScrollBar.Active then
        VerticalScrollBar.SetPosition(VerticalScrollBar.Position + VerticalScrollBar.SmallChange);
      PostMouseMoveMessage;
    end;
  end;
end;
{ @end $78F044 }

{ @routine $78F0DC TfAchievements_AppendRow }
function TfAchievements.AppendRow(UnusedIndex: Integer): Integer;
var
  Index, I: Integer;
begin
  Index := High(Rows) + 1;
  SetLength(Rows, High(Rows) + 2);
  for I := High(Rows) downto Index + 1 do Rows[I] := Rows[I - 1];
  Result := Index;
end;
{ @end $78F0DC }

{ @routine $78F160 TfAchievements_RebuildAchievementList }
procedure TfAchievements.RebuildAchievementList;
var
  I, Y: Integer;
  Panel: TPanelScrollBarGI;
  Row: TPanelGI;
  Count, Index: Integer;
  Data: PAchievementData;
begin
  Panel := GetByName('PanelSlot') as TPanelScrollBarGI;
  Panel.FreeOwnedChildren;
  SetLength(Rows, 0);
  Count := GetAvailableAchievementCount;
  for I := 1 to Count do
  begin
    Index := AppendRow(0);
    Data := GetAchievementData(WideString(AchievementDefinitionTable[I].Key));
    Rows[Index].Key := WideString(AchievementDefinitionTable[I].Key);
    Rows[Index].Data := Data;
    if Data.HasProgress then Data.Achieved := Data.Achieved or (Data.Value >= Data.MaxValue);
  end;
  Y := 0;
  for I := 0 to High(Rows) do
  begin
    if not ((AchievementDefinitionTable[I + 1].Key <> 'HULL') or Rows[I].Data.Achieved) then Continue;
    // The native row-spacing branch survives even though its spacing is zero.
    if I <> 0 then Inc(Y, 0);
    Row := TPanelGI.Create(Panel);
    Row.UserValue := I;
    Row.SetPosition(Classes.Point(0, Y));
    BuildRow(Row);
    Inc(Y, Row.ClientSize.Y);
    Row.SetPositionModeW(True);
    Panel.VerticalScrollBar.SetSmallChange(Row.ClientSize.Y);
    RefreshRowBackground(I);
  end;
  Panel.UpdateScrollRanges;
  Panel.VerticalScrollBar.SetActive(Y > Panel.ClientSize.Y);
  Panel.VerticalScrollBar.SetLargeChange(Panel.ClientSize.Y);
  Panel.VerticalScrollBar.SetPageSize(Panel.ClientSize.Y);
  I := Panel.VerticalScrollBar.Position;
  Panel.VerticalScrollBar.SetPosition(I - 1);
  Panel.VerticalScrollBar.SetPosition(I);
  Panel.Invalidate;
end;
{ @end $78F160 }

{ @routine $78F3DC TfAchievements_BuildRow }
procedure TfAchievements.BuildRow(Owner: TObjectGI);
var
  Index: Integer;
begin
  Index := Owner.UserValue;
  Rows[Index].Background := TImageGI.Create(Owner);
  with Rows[Index].Background do
  begin
    SetPosition(Classes.Point(0, 0));
    SetDepth(10);
    SetImagePath('GI,Bm.FormAchievements.Slot.Inactive');
    SetSize(GetContentSize);
    Owner.SetSize(ClientSize);
    SetActive(True);
  end;
  with TLabelGI.Create(Owner) do
  begin
    SetPosition(Classes.Point(122, 13));
    SetSize(Classes.Point(Owner.ClientSize.X - 38, Owner.ClientSize.Y));
    SetDepth(7);
    SetFontName(NormalBoldFontName);
    SetTextAlignX(text_x_left);
    SetTextAlignY(text_y_top);
    Text := Rows[Index].Data.Name^;
  end;
  with TLabelGI.Create(Owner) do
  begin
    SetPosition(Classes.Point(120, 40));
    SetSize(Classes.Point(440, 53));
    SetDepth(7);
    SetFontName(SmallFontName);
    SetTextAlignX(text_x_center);
    SetTextAlignY(text_y_font_center);
    Text := Rows[Index].Data.Description^;
    SetWordWrapEnabled(True);
    SetTextColor(CurrentPixelFormat.PackRgbBytes(0, 0, 0));
  end;
  if Rows[Index].Data.HasProgress and not Rows[Index].Data.Achieved then
  begin
    BuildProgressBars(Owner, 0, Rows[Index].Data.MaxValue, Rows[Index].Data.Value,
      GetCurrentAchievementProgress(Rows[Index].Key, Rows[Index].Data.Value));
    with TLabelGI.Create(Owner) do
    begin
      SetPosition(Classes.Point(600, 45));
      SetSize(Classes.Point(205, 20));
      SetDepth(7);
      SetFontName(SmallFontName);
      SetTextAlignX(text_x_center);
      SetTextAlignY(text_y_font_center);
      Text := WideString(IntToStr(Rows[Index].Data.Value)) +
        LanguageDataConfig.GetParamByPathOrMarker('Achievements.Of') +
        WideString(IntToStr(Rows[Index].Data.MaxValue));
      SetTextColor(CurrentPixelFormat.PackRgbBytes(0, 0, 0));
    end;
  end;
  if Rows[Index].Data.Achieved then
    with TLabelGI.Create(Owner) do
    begin
      SetPosition(Classes.Point(300, 102));
      SetSize(Classes.Point(505, 20));
      SetDepth(7);
      SetFontName(SmallFontName);
      SetTextAlignX(text_x_right);
      SetTextAlignY(text_y_font_center);
      Text := LanguageDataConfig.GetParamByPathOrMarker('Achievements.Achieved') +
        FormatUnixDateTime(Rows[Index].Data.Date);
      SetTextColor(CurrentPixelFormat.PackRgbBytes(0, 0, 0));
    end;
  with TImageGI.Create(Owner) do
  begin
    SetPosition(Classes.Point(30, 34));
    SetDepth(7);
    ImageSourcePath := 'GI,Bm.FormAchievements.Img.' + Rows[Index].Key;
    if not Rows[Index].Data.Achieved then ImageSourcePath := GetImagePath + 'D';
    SetSize(GetContentSize);
    SetActive(True);
  end;
end;
{ @end $78F3DC }

{ @routine $78FA40 TfAchievements_RefreshRowBackground }
procedure TfAchievements.RefreshRowBackground(Index: Integer);
begin
  if (Index >= 0) and (Index <= High(Rows)) then
    with Rows[Index].Background do
      if Rows[Index].Data.Achieved then SetImagePath('GI,Bm.FormAchievements.Slot.Active')
      else SetImagePath('GI,Bm.FormAchievements.Slot.Inactive');
end;
{ @end $78FA40 }

{ @routine $78FB2C TfAchievements_SelectMusic }
procedure TfAchievements.SelectMusic;
begin
end;
{ @end $78FB2C }

{ @routine $78FB30 TfAchievements_BuildProgressBars }
procedure TfAchievements.BuildProgressBars(Owner: TObjectGI; MinValue, MaxValue, StoredValue, CurrentValue: Integer);
var
  Bar: TCountBarGI;
begin
  Bar := TCountBarGI.Create(Owner);
  Bar.Pos := Classes.Point(630, 60);
  Bar.SetSize(Classes.Point(145, 20));
  Bar.SetPositionModeW(False);
  Bar.AfterThumbImage.SetImagePath('GI,Bm.FormOptions2.' + GiResourceSuffix + 'TrackLeft');
  Bar.BeforeThumbImage.SetImagePath('GI,Bm.FormOptions2.' + GiResourceSuffix + 'TrackRight');
  Bar.ThumbButton.SetImageNormalPath('GI,Bm.FormOptions2.' + GiResourceSuffix + 'TrackPol');
  Bar.ThumbButton.SetImageNormalActivePath('GI,Bm.FormOptions2.' + GiResourceSuffix + 'TrackPol');
  Bar.ThumbButton.SetImageDownPath('GI,Bm.FormOptions2.' + GiResourceSuffix + 'TrackPol');
  Bar.SetRange(MinValue, MaxValue);
  Bar.SetPositionInternal(Min(StoredValue, MaxValue));
  Bar.SetHitTestDisabled(True);
  Bar.UpdateLayout;
  Bar.Invalidate;
  Bar := TCountBarGI.Create(Owner);
  Bar.Pos := Classes.Point(630, 60);
  Bar.SetDepth(Bar.Depth - 1);
  Bar.SetSize(Classes.Point(145, 20));
  Bar.SetPositionModeW(False);
  Bar.AfterThumbImage.SetImagePath('GI,Bm.FormOptions2.' + GiResourceSuffix + 'TrackLeftAlt');
  Bar.BeforeThumbImage.SetImagePath('GI,Bm.FormOptions2.' + GiResourceSuffix + 'TrackRightAlt');
  Bar.ThumbButton.SetImageNormalPath('GI,Bm.FormOptions2.' + GiResourceSuffix + 'TrackPol');
  Bar.ThumbButton.SetImageNormalActivePath('GI,Bm.FormOptions2.' + GiResourceSuffix + 'TrackPol');
  Bar.ThumbButton.SetImageDownPath('GI,Bm.FormOptions2.' + GiResourceSuffix + 'TrackPol');
  Bar.SetRange(MinValue, MaxValue);
  Bar.SetPositionInternal(Min(CurrentValue, MaxValue));
  Bar.SetHitTestDisabled(True);
  Bar.UpdateLayout;
  Bar.Invalidate;
end;
{ @end $78FB30 }

end.
