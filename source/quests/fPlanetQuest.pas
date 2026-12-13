unit fPlanetQuest;

interface

uses EC_BlockPar, EC_CacheFont, GI_Label, GI_MessageLoop, TextQuest, TextQuestInterface, Types, aRanger, aScript;

type
  TQuestChoiceEvent = procedure(Value: Integer) of object;

  TfQuestA = class(TObject) // @size 0x14
  public
    // No recovered method uses +0x04.
    Callback: TQuestChoiceEvent; // @offset 0x08
    Value: Integer; // @offset 0x10
    constructor Create; // @addr 0x005367AC
    destructor Destroy; override; // @addr 0x005367E4
  end;

  TfPlanetQuest = class(TMessageLoopGI) // @size 0x114
  public
    QuestName: WideString; // @offset 0xD0
    Quest: TTextQuest; // @offset 0xD4 // Owned until OnClose.
    CurrentDate: WideString; // @offset 0xD8
    DaysElapsed: Integer; // @offset 0xDC
    CurrentPicture: WideString; // @offset 0xE0
    MoneyLimitComplement: Cardinal; // @offset 0xE4
    CurrentText: WideString; // @offset 0xE8
    NextChoiceTop: Integer; // @offset 0xEC
    ParameterPanelWidth: Integer; // @offset 0xF0
    ParameterPanelHeight: Integer; // @offset 0xF4
    PageAnimationTimer: TCallbackTimerIdGI; // @offset 0xF8
    PreviousStyleIndex: Integer; // @offset 0xFC
    ChoiceCount: Integer; // @offset 0x100
    Gap104: array[0..1] of Byte; { @offset 260 }
    ParameterPanelOrigin: TPoint; // @offset 0x106 // Unaligned in the native layout.
    QuestId: Integer; // @offset 0x110 // -1 for a named quest.
    procedure OnOpen; override; // @addr 0x0053999C
    procedure OnClose; override; // @addr 0x0053A640
    procedure SelectMusic; override; // @addr 0x0053BE98
    procedure ProcessMouseWheel(KeyState: Cardinal; Point: TPoint; Delta: Integer); override; // @addr 0x00537F3C @note "Only exact deltas of +120 and -120 are handled."
    procedure InitializeLayout; override; // @addr 0x005390F4
    procedure ExecuteUiCode(Block: TBlockParEC; Key: Cardinal); override; // @addr 0x0053E3E0
    function GetTextBeforeDelimiter(const Text: WideString; Delimiter: WideChar): WideString; // @addr 0x0053680C
    function GetTextAfterComma(const Text: WideString; IgnoredDelimiter: WideChar): WideString; // @addr 0x005368A8 @note "A nonempty string without a comma is read past its end."
    function GetQuestContentHash(QuestId: Integer): WideString; // @addr 0x00536940 @note "Hexadecimal complement of the quest buffer's CRC32."
    procedure LoadQuestById(QuestId: Integer); // @addr 0x00536A50
    procedure LoadQuestByName(const Name: WideString); // @addr 0x00536C90
    procedure StartLoadedQuest; // @addr 0x00536D98 @note "Applies PQI overrides only through quest version 1111111124."
    procedure ClearChoices; // @addr 0x00536EB8
    procedure AddChoice(Text: WideString; Value: Integer; Callback: TQuestChoiceEvent); // @addr 0x00536F8C
    procedure AddDisabledChoice(Text: WideString; Value: Integer; Callback: TQuestChoiceEvent); // @addr 0x0053752C @note "Value and callback are ignored."
    function CreateChoiceInlineObject(Sender: TLabelGI; Item: PFontObjectEC): TObjectGI; // @addr 0x00537B18
    procedure ChoiceMouseEnter(Sender: TObjectGI); // @addr 0x00537D70
    procedure ChoiceMouseLeave(Sender: TObjectGI); // @addr 0x00537D7C
    procedure ChoiceMouseDown(Sender: TObjectGI; KeyState: Cardinal; Point: TPoint); // @addr 0x00537D88
    procedure ChoiceMouseUp(Sender: TObjectGI; KeyState: Cardinal; Point: TPoint); // @addr 0x00537DE8
    procedure DisabledChoiceMouseEnter(Sender: TObjectGI); // @addr 0x00537E80
    procedure DisabledChoiceMouseLeave(Sender: TObjectGI); // @addr 0x00537E8C
    procedure DisabledChoiceMouseUp(Sender: TObjectGI; KeyState: Cardinal; Point: TPoint); // @addr 0x00537ED8
    procedure FinishChoiceLayout; // @addr 0x00538110
    procedure AnimateTextPage(Timer: TCallbackTimerIdGI; UserData: Cardinal); // @addr 0x00538370
    procedure ClearParameterPanel; // @addr 0x00538530
    procedure AppendParameterText(Text: WideString); // @addr 0x0053858C
    procedure LayoutParameterPanel; // @addr 0x005388D8
    procedure SetQuestText(const Text: WideString); // @addr 0x00538E1C @note "<fix> sections use the fixed-width font."
    function GetTextColorTag(StyleIndex: Integer): WideString; // @addr 0x0053A768 @note "StyleIndex is zero-based."
    function GetTextColor(StyleIndex: Integer): Cardinal; // @addr 0x0053AA7C
    function GetDisabledTextColor(StyleIndex: Integer): Cardinal; // @addr 0x0053AC80
    procedure ApplyStyle; // @addr 0x0053AE80
    procedure SelectPageMode(Sender: TObjectGI); // @addr 0x0053B5EC
    procedure SelectStyle(Sender: TObjectGI); // @addr 0x0053B748
    procedure ShowControlHelp(Sender: TObjectGI; Visible: Boolean); // @addr 0x0053B854
    procedure SetQuestPicture(Name: WideString); // @addr 0x0053B970 @note "Suppresses repeated picture names."
    procedure RequestLoadGame(Sender: TObjectGI); // @addr 0x0053BAC4
    procedure QuestKeyDown(Sender: TObjectGI; VirtualKey: Cardinal); // @addr 0x0053BBFC
    function ExpandTemplateText(Text: WideString): WideString; // @addr 0x0053BED4
    procedure IgnoreChoice(Value: Integer); // @addr 0x0053C53C @note "Empty callback."
    procedure ContinueToLocation(LocationId: Integer); // @addr 0x0053C540
    procedure ContinueAlongPath(PathId: Integer); // @addr 0x0053C560
    procedure ContinueToOutcome(Value: Integer); // @addr 0x0053C580 @note "Value is unused."
    procedure CompleteQuestSuccess(Value: Integer); // @addr 0x0053C598 @note "Queued script quests report status 2."
    procedure CompleteQuestFailure(Value: Integer); // @addr 0x0053CA24 @note "Queued script quests report status 3."
    procedure CompleteQuestDeath(Value: Integer); // @addr 0x0053CE4C
    procedure ApplyLegacyPictureOverrides; // @addr 0x0053CF8C @note "PQI keys are quest,L|P|PAR,indices; picture names lose the Bm.PQI. prefix."
    procedure ExportMoneyToPlayer; // @addr 0x0053D33C @note "Uses the first enabled money parameter; writes the player's clamped balance back."
    procedure ImportMoneyFromPlayer; // @addr 0x0053D3CC @note "Uses the first enabled money parameter."
    // ext_name maps to GQuestVarExt_name; queued-script scope takes precedence over global scope.
    procedure ExportExternalParameters; // @addr 0x0053D440
    procedure ImportExternalParameters; // @addr 0x0053D590 @note "Writes clamped parameter values back to the script variables."
    function ExpandExternalText(Text: WideString): WideString; // @addr 0x0053D6FC @note "<txt_name> uses global GQuestVarExt_name; queued-script scope is ignored."
  end;

  // Methods use the active planet-quest screen; the interface has no instance state.
  TTextQuestPlayerInterface = class(TTextQuestInterface) // @size 0x04
  public
    procedure ShowText(Text: WideString); override; // @addr 0x0053D8C8 @note "Suppresses repeated text after template expansion."
    procedure ShowPicture(Name: WideString); override; // @addr 0x0053D968
    procedure PlayMusic(Name: WideString); override; // @addr 0x0053D9B4
    procedure PlaySound(Name: WideString); override; // @addr 0x0053DA18
    procedure ShowParameters(Text: WideString); override; // @addr 0x0053DA98
    procedure AddContinueAction; override; // @addr 0x0053DB28
    procedure AddSuccessAction; override; // @addr 0x0053DC00
    procedure AddDeathAction; override; // @addr 0x0053DDE8
    procedure AddFailureAction; override; // @addr 0x0053DEBC
    procedure AddPathAction(Text: WideString; PathId: Integer); override; // @addr 0x0053E094
    procedure AddDisabledPath(Text: WideString); override; // @addr 0x0053E130
    procedure AddPathContinueAction(PathId: Integer); override; // @addr 0x0053E1C8
    procedure AddLocationContinueAction(LocationId: Integer); override; // @addr 0x0053E2A4
    procedure AdvanceDays(Days: Integer); override; // @addr 0x0053E380
  end;

var
  QuestStyleCount: Integer = 0; // @addr 0x0080E958
  ActiveGovernmentQuest: PQuest = nil; // @addr 0x0080E95C
  QuestPlayerInterface: TTextQuestPlayerInterface = nil; // @addr 0x0080E960
  ActiveQueuedTextQuest: PQueuedTextQuest = nil; // @addr 0x0080E964

implementation

uses aSaveLoad, Windows, Classes, Math, GI_GraphBuf, GI_GraphButton, GI_ScrollBar, GI_Window, EC_Cache, EC_CacheBuf, EC_Expression, EC_Str, GI_Image, GI_Main, GI_Panel, GI_PanelScrollBar, Globals, GlobalsV, GR_Main, SysUtils, ThreadCalc, aCalc, ParameterClass, aConst, aGalaxy, aPlayer, GI_MessageBox, fSaveManager, fScore, fLoadQuest, fHangar, aShip, aPlanet, aItem, Achievements, aGalaxyStruct, ValueListClass, EventClass, aMyFunction;

{ @routine $5367AC TfQuestA_Create }
constructor TfQuestA.Create;
begin
  inherited Create;
end;
{ @end $5367AC }

{ @routine $5367E4 TfQuestA_Destroy }
destructor TfQuestA.Destroy;
begin
  inherited Destroy;
end;
{ @end $5367E4 }

{ @routine $53680C TfPlanetQuest_GetTextBeforeDelimiter }
function TfPlanetQuest.GetTextBeforeDelimiter(const Text: WideString; Delimiter: WideChar): WideString;
var
  I, N: Integer;
  S: WideString;
begin
  S := '';
  N := Length(Text);
  for I := 1 to N do
  begin
    if Text[I] = Delimiter then Break;
    S := S + Text[I];
  end;
  Result := S;
end;
{ @end $53680C }

{ @routine $5368A8 TfPlanetQuest_GetTextAfterComma }
function TfPlanetQuest.GetTextAfterComma(const Text: WideString; IgnoredDelimiter: WideChar): WideString;
var
  I, N: Integer;
  S: WideString;
begin
  S := '';
  N := Length(Text);
  if N <> 0 then
  begin
    I := 1;
    while Text[I] <> ',' do Inc(I);
    Inc(I);
    while I <= N do
    begin
      S := S + Text[I];
      Inc(I);
    end;
  end;
  Result := S;
end;
{ @end $5368A8 }

{ @routine $536940 TfPlanetQuest_GetQuestContentHash }
function TfPlanetQuest.GetQuestContentHash(QuestId: Integer): WideString;
var
  Control: TCBufControlEC;
  Data: TCBufEC;
begin
  Control := nil;
  try
    Control := TCBufControlEC.Create;
    GlobalCache.ResetControl(Control);
    Control.SetCacheKey('PlanetQuest.' + IntToStr(QuestId));
    Data := AcquireOrCreateBuffer(Control);
    Result := ScriptDwordToHex(Data.Buffer.ComputeCrc32 xor $FFFFFFFF);
  finally
    if Control <> nil then
    begin
      Control.Release;
      Control.Free;
    end;
  end;
end;
{ @end $536940 }

{ @routine $536A50 TfPlanetQuest_LoadQuestById }
procedure TfPlanetQuest.LoadQuestById(QuestId: Integer);
var
  Control: TCBufControlEC;
  Data: TCBufEC;
begin
  Self.QuestId := QuestId;
  Control := nil;
  QuestName := IntToStr(QuestId);
  try
    Control := TCBufControlEC.Create;
    GlobalCache.ResetControl(Control);
    Control.SetCacheKey('PlanetQuest.' + IntToStr(QuestId));
    Data := AcquireOrCreateBuffer(Control);
    Quest.LoadFromReader(Data.Buffer, False);
    if ((not StandaloneQuestMode) and (QuestId >= FirstLicensedQuestId)) and ((LanguageDataConfig.GetBlock('PlanetQuest').CountBlocks('PlanetQuestLic') <= 0) or
          (LanguageDataConfig.GetBlock('PlanetQuest').GetBlock('PlanetQuestLic').GetParamOrMarker(IntToStr(QuestId)) <>
            ScriptDwordToHex(Data.Buffer.ComputeCrc32 xor $FFFFFFFF))) then
          GR_Main.CCInterface.SetTamperDetected(True);
  finally
    if Control <> nil then
    begin
      Control.Release;
      Control.Free;
    end;
  end;
end;
{ @end $536A50 }

{ @routine $536C90 TfPlanetQuest_LoadQuestByName }
procedure TfPlanetQuest.LoadQuestByName(const Name: WideString);
var
  Control: TCBufControlEC;
  Data: TCBufEC;
begin
  QuestId := -1;
  Control := nil;
  QuestName := Name;
  try
    Control := TCBufControlEC.Create;
    GlobalCache.ResetControl(Control);
    Control.SetCacheKey('PlanetQuest.' + Name);
    Data := AcquireOrCreateBuffer(Control);
    Quest.LoadFromReader(Data.Buffer, False);
  finally
    if Control <> nil then
    begin
      Control.Release;
      Control.Free;
    end;
  end;
end;
{ @end $536C90 }

{ @routine $536D98 TfPlanetQuest_StartLoadedQuest }
procedure TfPlanetQuest.StartLoadedQuest;
begin
  ClearChoices;
  DaysElapsed := 0;
  if Quest.FormatVersion <= 1111111124 then ApplyLegacyPictureOverrides;
  if GetPlayer = nil then CurrentDate := TrimWideString(Galaxy.FormatTurnDate(GalaxyWarmupTurns))
  else CurrentDate := TrimWideString(Galaxy.FormatTurnDate(Galaxy.CurrentTurn));
  Quest.PlayerInterface := QuestPlayerInterface;
  ImportExternalParameters;
  if GetPlayer = nil then Quest.Start(-1, False)
  else Quest.Start(GetPlayer.Money, True);
  FinishChoiceLayout;
end;
{ @end $536D98 }

{ @routine $536EB8 TfPlanetQuest_ClearChoices }
procedure TfPlanetQuest.ClearChoices;
var
  Panel: TPanelScrollBarGI;
  Spacer: TPanelGI;
begin
  Panel := GetByName('ActionListWindow') as TPanelScrollBarGI;
  Panel.FreeOwnedChildren;
  Panel.Invalidate;
  NextChoiceTop := 10;
  ParameterPanelWidth := 0;
  ParameterPanelHeight := 0;
  ChoiceCount := 0;
  Spacer := TPanelGI.Create(GetByName('ActionListWindow'));
  Spacer.Pos := Classes.Point(0, 0);
  Spacer.ObjectSize := Classes.Point(10, 10);
  Spacer.World := True;
end;
{ @end $536EB8 }

{ @routine $536F8C TfPlanetQuest_AddChoice }
procedure TfPlanetQuest.AddChoice(Text: WideString; Value: Integer; Callback: TQuestChoiceEvent);
var
  Owner: TPanelScrollBarGI;
  Skip: Integer;
  Panel: TPanelGI;
  Highlight: TImageGI;
  Choice: TfQuestA;
  Path: WideString;
  TextLabel: TLabelGI;
begin
  Skip := 0;
  while Skip < Length(Text) do
  begin
    if (Text[Skip + 1] <> '-') and (Text[Skip + 1] <> ' ') then Break;
    Inc(Skip);
  end;
  if Skip > 0 then Text := Copy(Text, Skip + 1, Length(Text) - Skip);
  Owner := GetByName('ActionListWindow') as TPanelScrollBarGI;
  Choice := TfQuestA.Create;
  Choice.Callback := Callback;
  Choice.Value := Value;
  Panel := TPanelGI.Create(Owner);
  Panel.UserValue := Integer(Choice);
  Panel.Name := IntToStr(ChoiceCount);
  Panel.Pos := Classes.Point(0, NextChoiceTop);
  Panel.ObjectSize := Classes.Point(Owner.ClientSize.X, 20);
  Panel.World := True;
  Panel.MouseEnterCallback := ChoiceMouseEnter;
  Panel.MouseLeaveCallback := ChoiceMouseLeave;
  Panel.LeftButtonDownCallback := ChoiceMouseDown;
  Panel.LeftButtonUpCallback := ChoiceMouseUp;
  Highlight := TImageGI.Create(Panel);
  Highlight.SetDepth(3);
  Highlight.Pos := Classes.Point(0, 0);
  Highlight.ObjectSize := Classes.Point(Owner.ClientSize.X, 20);
  Path := 'Bm.FormPQuest2.' + GiResourceSuffix + 'S' + IntToWideString(QuestStyleIndex + 1) + 'Line';
  if CacheDataRoot.FileExistsByPath(Path) then Highlight.ImageSourcePath := 'GI,' + Path
  else Highlight.ImageSourcePath := 'GI,Bm.FormPQuest2.' + GiResourceSuffix + 'S1Line';
  Highlight.KindX := image_x_tile_left;
  Highlight.KindY := image_y_tile_top;
  Highlight.IsActive := False;
  TextLabel := TLabelGI.Create(Panel);
  TextLabel.Name := IntToStr(ChoiceCount);
  if FontQuest = 0 then TextLabel.SetFontName(NormalFontName)
  else if FontQuest = 1 then TextLabel.SetFontName(SmoothBigFontName)
  else if FontQuest = 2 then TextLabel.SetFontName(SmoothHugeFontName)
  else if FontQuest >= 3 then TextLabel.SetFontName(SmoothIntroFontName);
  TextLabel.ObjectSize := Classes.Point(Owner.ClientSize.X - 20, 20);
  TextLabel.Pos := Classes.Point(10, 0);
  TextLabel.SetDepth(2);
  TextLabel.SetWordWrapEnabled(True);
  TextLabel.SetTextAlignX(text_x_left);
  TextLabel.SetTextAlignY(text_y_fit_height);
  TextLabel.Text := '<Object=0,20,14,0>' + Text;
  TextLabel.World := True;
  TextLabel.IsActive := True;
  TextLabel.CreateEmbeddedControl := CreateChoiceInlineObject;
  TextLabel.SetTextAlignY(text_y_font_center);
  TextLabel.SetTextColor(GetTextColor(QuestStyleIndex));
  Panel.ObjectSize := Classes.Point(Panel.ClientSize.X, GiScalePixelsEx(2, 1) * 2 + TextLabel.ClientSize.Y);
  TextLabel.ObjectSize := Classes.Point(TextLabel.ClientSize.X, Panel.ClientSize.Y);
  Highlight.ObjectSize := Panel.ClientSize;
  Inc(NextChoiceTop, Panel.ClientSize.Y);
  Owner.VerticalScrollBar.SetSmallChange(TextLabel.GetLineHeight);
  Owner.UpdateScrollRanges;
  Inc(ChoiceCount);
end;
{ @end $536F8C }

{ @routine $53752C TfPlanetQuest_AddDisabledChoice }
procedure TfPlanetQuest.AddDisabledChoice(Text: WideString; Value: Integer; Callback: TQuestChoiceEvent);
var
  Owner: TPanelScrollBarGI;
  Skip: Integer;
  Panel: TPanelGI;
  Highlight: TImageGI;
  Path: WideString;
  TextLabel: TLabelGI;
begin
  Skip := 0;
  while Skip < Length(Text) do
  begin
    if (Text[Skip + 1] <> '-') and (Text[Skip + 1] <> ' ') then Break;
    Inc(Skip);
  end;
  if Skip > 0 then Text := Copy(Text, Skip + 1, Length(Text) - Skip);
  Text := RemoveMatchingTextTagsW(Text, 'color', 'COLOR');
  Text := RemoveMatchingTextTagsW(Text, '/color', '/COLOR');
  Owner := GetByName('ActionListWindow') as TPanelScrollBarGI;
  Panel := TPanelGI.Create(Owner);
  Panel.Name := IntToStr(ChoiceCount);
  Panel.Pos := Classes.Point(0, NextChoiceTop);
  Panel.ObjectSize := Classes.Point(Owner.ClientSize.X, 20);
  Panel.World := True;
  Panel.MouseEnterCallback := DisabledChoiceMouseEnter;
  Panel.MouseLeaveCallback := DisabledChoiceMouseLeave;
  Panel.LeftButtonDownCallback := ChoiceMouseDown;
  Panel.LeftButtonUpCallback := DisabledChoiceMouseUp;
  Highlight := TImageGI.Create(Panel);
  Highlight.SetDepth(3);
  Highlight.Pos := Classes.Point(0, 0);
  Highlight.ObjectSize := Classes.Point(Owner.ClientSize.X, 20);
  Path := 'Bm.FormPQuest2.' + GiResourceSuffix + 'S' + IntToWideString(QuestStyleIndex + 1) + 'Line';
  if CacheDataRoot.FileExistsByPath(Path) then Highlight.ImageSourcePath := 'GI,' + Path
  else Highlight.ImageSourcePath := 'GI,Bm.FormPQuest2.' + GiResourceSuffix + 'S1Line';
  Highlight.KindX := image_x_tile_left;
  Highlight.KindY := image_y_tile_top;
  Highlight.IsActive := False;
  TextLabel := TLabelGI.Create(Panel);
  TextLabel.Name := IntToStr(ChoiceCount);
  if FontQuest = 0 then TextLabel.SetFontName(NormalFontName)
  else if FontQuest = 1 then TextLabel.SetFontName(SmoothBigFontName)
  else if FontQuest = 2 then TextLabel.SetFontName(SmoothHugeFontName)
  else if FontQuest >= 3 then TextLabel.SetFontName(SmoothIntroFontName);
  TextLabel.ObjectSize := Classes.Point(Owner.ClientSize.X - 20, 20);
  TextLabel.Pos := Classes.Point(10, 0);
  TextLabel.SetDepth(2);
  TextLabel.SetWordWrapEnabled(True);
  TextLabel.SetTextAlignX(text_x_left);
  TextLabel.SetTextAlignY(text_y_fit_height);
  TextLabel.Text := '<Object=0,20,14,0>' + Text;
  TextLabel.World := False;
  TextLabel.IsActive := True;
  TextLabel.UserState := 1;
  TextLabel.CreateEmbeddedControl := CreateChoiceInlineObject;
  TextLabel.SetTextAlignY(text_y_font_center);
  TextLabel.SetTextColor(GetDisabledTextColor(QuestStyleIndex));
  Panel.ObjectSize := Classes.Point(Panel.ClientSize.X, GiScalePixelsEx(2, 1) * 2 + TextLabel.ClientSize.Y);
  TextLabel.ObjectSize := Panel.ClientSize;
  Highlight.ObjectSize := Panel.ClientSize;
  Inc(NextChoiceTop, Panel.ClientSize.Y);
  Owner.UpdateScrollRanges;
  Inc(ChoiceCount);
end;
{ @end $53752C }

{ @routine $537B18 TfPlanetQuest_CreateChoiceInlineObject }
function TfPlanetQuest.CreateChoiceInlineObject(Sender: TLabelGI; Item: PFontObjectEC): TObjectGI;
var
  Path: WideString;
  Image: TImageGI;
begin
  Result := TPanelGI.Create(Sender);
  Image := TImageGI.Create(Result);
  Path := 'Bm.FormPQuest2.' + GiResourceSuffix + 'S' + IntToWideString(QuestStyleIndex + 1) + 'Answer';
  if Sender.UserState = 1 then
  begin
    if CacheDataRoot.FileExistsByPath(Path + 'H') then Image.ImageSourcePath := 'GI,' + Path + 'H'
    else Image.ImageSourcePath := 'GI,Bm.FormPQuest2.' + GiResourceSuffix + 'S1AnswerH';
  end
  else
  begin
    if CacheDataRoot.FileExistsByPath(Path) then Image.ImageSourcePath := 'GI,' + Path
    else Image.ImageSourcePath := 'GI,Bm.FormPQuest2.' + GiResourceSuffix + 'S1Answer';
  end;
  Image.KindX := image_x_left;
  Image.ObjectSize := Image.GetContentSize;
end;
{ @end $537B18 }

{ @routine $537D70 TfPlanetQuest_ChoiceMouseEnter }
procedure TfPlanetQuest.ChoiceMouseEnter(Sender: TObjectGI);
begin
  Sender.FirstChild.IsActive := True;
end;
{ @end $537D70 }

{ @routine $537D7C TfPlanetQuest_ChoiceMouseLeave }
procedure TfPlanetQuest.ChoiceMouseLeave(Sender: TObjectGI);
begin
  Sender.FirstChild.IsActive := False;
end;
{ @end $537D7C }

{ @routine $537D88 TfPlanetQuest_ChoiceMouseDown }
procedure TfPlanetQuest.ChoiceMouseDown(Sender: TObjectGI; KeyState: Cardinal; Point: TPoint);
begin
  if (Sender.FirstChild = nil) or (Sender.FirstChild.NextSibling = nil) or
    (Sender.FirstChild.NextSibling.FirstChild = nil) or (Sender.FirstChild.NextSibling.FirstChild.FirstChild = nil) then Exit;
  Sender.FirstChild.NextSibling.FirstChild.FirstChild.Pos := Classes.Point(2, 0);
end;
{ @end $537D88 }

{ @routine $537DE8 TfPlanetQuest_ChoiceMouseUp }
procedure TfPlanetQuest.ChoiceMouseUp(Sender: TObjectGI; KeyState: Cardinal; Point: TPoint);
var
  Choice: TfQuestA;
begin
  if Galaxy <> nil then Galaxy.CheckIntegrityChecksum(163);
  Choice := TfQuestA(Sender.UserValue);
  Sender.UserValue := 0;
  ClearChoices;
  if Choice <> nil then
  begin
    if Assigned(Choice.Callback) then Choice.Callback(Choice.Value);
    Choice.Free;
  end;
  FinishChoiceLayout;
  if Galaxy <> nil then Galaxy.PrimeIntegrityChecksum(164);
  PostMouseMoveMessage;
  BreakUiMessage;
end;
{ @end $537DE8 }

{ @routine $537E80 TfPlanetQuest_DisabledChoiceMouseEnter }
procedure TfPlanetQuest.DisabledChoiceMouseEnter(Sender: TObjectGI);
begin
  Sender.FirstChild.IsActive := True;
end;
{ @end $537E80 }

{ @routine $537E8C TfPlanetQuest_DisabledChoiceMouseLeave }
procedure TfPlanetQuest.DisabledChoiceMouseLeave(Sender: TObjectGI);
begin
  if Sender = nil then Exit;
  if Sender.FirstChild = nil then Exit;
  if Sender.FirstChild.NextSibling = nil then Exit;
  if Sender.FirstChild.NextSibling.FirstChild = nil then Exit;
  if Sender.FirstChild.NextSibling.FirstChild.FirstChild = nil then Exit;
  Sender.FirstChild.NextSibling.FirstChild.FirstChild.Pos := Classes.Point(0, 0);
  Sender.FirstChild.IsActive := False;
end;
{ @end $537E8C }

{ @routine $537ED8 TfPlanetQuest_DisabledChoiceMouseUp }
procedure TfPlanetQuest.DisabledChoiceMouseUp(Sender: TObjectGI; KeyState: Cardinal; Point: TPoint);
begin
  if (Sender.FirstChild <> nil) then
    if (Sender.FirstChild <> nil) and (Sender.FirstChild.NextSibling <> nil) and
      (Sender.FirstChild.NextSibling.FirstChild <> nil) and (Sender.FirstChild.NextSibling.FirstChild.FirstChild <> nil) then
      Sender.FirstChild.NextSibling.FirstChild.FirstChild.Pos := Classes.Point(0, 0);
end;
{ @end $537ED8 }

{ @routine $537F3C TfPlanetQuest_ProcessMouseWheel }
procedure TfPlanetQuest.ProcessMouseWheel(KeyState: Cardinal; Point: TPoint; Delta: Integer);
var
  Panel1, Panel2, Panel3, Panel4: TPanelScrollBarGI;
begin
  if Delta = WHEEL_DELTA then
  begin
    if GetByName('ActionListWindow').ContainsPoint(Point) then
    begin
      Panel1 := GetByName('ActionListWindow') as TPanelScrollBarGI;
      Panel1.SetScrollOffset(Classes.Point(0, Panel1.ScrollOffset.Y - Panel1.VerticalScrollBar.SmallChange));
      Panel1.PanelScrollChanged(nil);
    end
    else
    begin
      Panel2 := GetByName('MessageWindow') as TPanelScrollBarGI;
      Panel2.SetScrollOffset(Classes.Point(0, Panel2.ScrollOffset.Y - Panel2.VerticalScrollBar.SmallChange));
      Panel2.PanelScrollChanged(nil);
    end;
  end
  else if Delta = -WHEEL_DELTA then
  begin
    if GetByName('ActionListWindow').ContainsPoint(Point) then
    begin
      Panel3 := GetByName('ActionListWindow') as TPanelScrollBarGI;
      Panel3.SetScrollOffset(Classes.Point(0, Panel3.ScrollOffset.Y + Panel3.VerticalScrollBar.SmallChange));
      Panel3.PanelScrollChanged(nil);
    end
    else
    begin
      Panel4 := GetByName('MessageWindow') as TPanelScrollBarGI;
      Panel4.SetScrollOffset(Classes.Point(0, Panel4.ScrollOffset.Y + Panel4.VerticalScrollBar.SmallChange));
      Panel4.PanelScrollChanged(nil);
    end;
  end;
end;
{ @end $537F3C }

{ @routine $538110 TfPlanetQuest_FinishChoiceLayout }
procedure TfPlanetQuest.FinishChoiceLayout;
var
  Panel: TPanelScrollBarGI;
  Control: TObjectGI;
  LineCount, Page, ExtraOffset: Integer;
  Spacer: TPanelGI;
begin
  Inc(NextChoiceTop, 10);
  Panel := GetByName('ActionListWindow') as TPanelScrollBarGI;
  Spacer := TPanelGI.Create(Panel);
  Spacer.Pos := Classes.Point(0, NextChoiceTop - 10);
  Spacer.ObjectSize := Classes.Point(10, 10);
  Spacer.World := True;
  Panel.IsActive := True;
  Panel.SetVerticalScrollbarEnabled(NextChoiceTop > Panel.ClientSize.Y);
  Panel.VerticalScrollBar.SetLargeChange(Panel.ClientSize.Y);
  Panel.VerticalScrollBar.SetPageSize(Panel.ClientSize.Y);
  Panel.SetScrollOffset(Classes.Point(0, 0));
  Panel.SetDragScrollingEnabled(Panel.IsVerticalScrollbarEnabled);
  Panel.UpdateScrollRanges;
  if not QuestPageAnimationEnabled then Exit;
  GetByName('ActionListWindow').IsActive := False;
  Panel := GetByName('MessageWindow') as TPanelScrollBarGI;
  Panel.SetUnlimitedWorldEnabled(True);
  Panel.SetDragScrollingEnabled(False);
  Control := Panel.FirstChild;
  LineCount := 0;
  Page := 1;
  ExtraOffset := 0;
  while Control <> nil do
  begin
    Control.UserIndex := Control.LocalPosition.Y;
    if Control is TLabelGI then
      if Control.LocalPosition.Y < Panel.ClientSize.Y then
      begin
        Control.UserValue := Page;
        if Page > 1 then Control.Pos := Classes.Point(Control.LocalPosition.X, -Control.LocalPosition.Y - Control.ClientSize.Y - ExtraOffset);
        Inc(LineCount, (Control as TLabelGI).GetRenderedLineCount);
        if LineCount > 5 then
        begin
          LineCount := 0;
          Inc(Page);
        end;
      end;
    Control := Control.NextSibling;
  end;
  if PageAnimationTimer <> 0 then
  begin
    CancelCallbackTimer(PageAnimationTimer);
    PageAnimationTimer := 0;
  end;
  PageAnimationTimer := ScheduleCallbackTimer(20, 20, AnimateTextPage);
end;
{ @end $538110 }

{ @routine $538370 TfPlanetQuest_AnimateTextPage }
procedure TfPlanetQuest.AnimateTextPage(Timer: TCallbackTimerIdGI; UserData: Cardinal);
var
  Panel: TPanelScrollBarGI;
  Control: TObjectGI;
  Moving: Boolean;
  Step: Integer;
begin
  Moving := False;
  Panel := GetByName('MessageWindow') as TPanelScrollBarGI;
  Control := Panel.FirstChild;
  while Control <> nil do
  begin
    if Control is TLabelGI then
      if Control.LocalPosition.Y < Integer(Control.UserIndex) then
      begin
        Moving := True;
        Step := Round(Min(1.0, (Integer(Control.UserIndex) - Control.LocalPosition.Y) / 100) * 30);
        if Step < 1 then Step := 1;
        Control.Pos := Classes.Point(Control.LocalPosition.X, Min(Integer(Control.UserIndex), Control.LocalPosition.Y + Step));
      end;
    Control := Control.NextSibling;
  end;
  if not Moving then
  begin
    Panel.SetUnlimitedWorldEnabled(False);
    Panel.SetDragScrollingEnabled(True);
    if PageAnimationTimer <> 0 then
    begin
      CancelCallbackTimer(PageAnimationTimer);
      PageAnimationTimer := 0;
    end;
    GetByName('ActionListWindow').IsActive := True;
    PostMouseMoveMessage;
  end;
end;
{ @end $538370 }

{ @routine $538530 TfPlanetQuest_ClearParameterPanel }
procedure TfPlanetQuest.ClearParameterPanel;
var
  Panel: TPanelGI;
begin
  Panel := GetByName('ParamsShowWindow') as TPanelGI;
  Panel.FreeOwnedChildren;
  ParameterPanelWidth := 0;
  ParameterPanelHeight := 0;
end;
{ @end $538530 }

{ @routine $53858C TfPlanetQuest_AppendParameterText }
procedure TfPlanetQuest.AppendParameterText(Text: WideString);
var
  Panel: TPanelGI;
  FixedWidth: Boolean;
  Lines: TStringsEC;
  TextLabel: TLabelGI;
begin
  Panel := GetByName('ParamsShowWindow') as TPanelGI;
  FixedWidth := FindTextOffsetW(LowerCaseWideString(Text), '<fix>') >= 0;
  Text := RemoveMatchingTextTagsW(Text, 'fix', 'FIX');
  Text := RemoveMatchingTextTagsW(Text, '/fix', '/FIX');
  Text := ReplaceAllWideString(Text, GetTextColorTag(QuestStyleIndex), TextHighlightColorTag);
  Lines := TStringsEC.Create;
  Lines.Text := Text;
  Lines.First;
  while not Lines.IsAtEnd do
  begin
    TextLabel := TLabelGI.Create(Panel);
    if FixedWidth then TextLabel.SetFontName('Font.' + GiResourceSuffix + 'Fix')
    else TextLabel.SetFontName(NormalFontName);
    TextLabel.ObjectSize := Classes.Point(1, 1);
    TextLabel.SetTextAlignX(text_x_fit_or_justify);
    TextLabel.SetTextAlignY(text_y_fit_height);
    TextLabel.SetWordWrapEnabled(False);
    TextLabel.Text := Lines.CurrentText;
    TextLabel.SetTextColor(GetTextColor(0));
    TextLabel.Pos := Classes.Point(0, ParameterPanelHeight);
    TextLabel.SetTextAlignY(text_y_font_center);
    if TextLabel.ClientSize.Y < 10 then TextLabel.ObjectSize := Classes.Point(TextLabel.ClientSize.X, TextLabel.ClientSize.Y + 10);
    Inc(ParameterPanelHeight, TextLabel.ClientSize.Y);
    TextLabel.UserData := Ord(FixedWidth);
    if FixedWidth then Inc(ParameterPanelHeight, 2);
    ParameterPanelWidth := Max(ParameterPanelWidth, TextLabel.ClientSize.X);
    Lines.Next;
  end;
  Lines.Free;
end;
{ @end $53858C }

{ @routine $5388D8 TfPlanetQuest_LayoutParameterPanel }
procedure TfPlanetQuest.LayoutParameterPanel;
var
  Window: TWindowGI;
  Panel: TPanelGI;
  Control: TObjectGI;
  Y: Integer;
begin
  Window := GetByName('ParamsShowWindowParent') as TWindowGI;
  Panel := GetByName('ParamsShowWindow') as TPanelGI;
  Window.Pos := ParameterPanelOrigin;
  Window.ObjectSize := Classes.Point(ParameterPanelWidth + Window.WorkSubRect.Left + Window.WorkSubRect.Right,
    ParameterPanelHeight + Window.WorkSubRect.Top + Window.WorkSubRect.Bottom);
  Window.UpdateAutoGeometry;
  Panel.ObjectSize := Window.ClientSize;
  Y := 0;
  Control := Panel.FirstChild;
  while Control <> nil do
  begin
    Control.Pos := Classes.Point(Window.WorkSubRect.Left,
      (Window.ClientSize.Y - Window.WorkSubRect.Top - Window.WorkSubRect.Bottom - ParameterPanelHeight) div 2 + (Window.WorkSubRect.Top + Y));
    Inc(Y, Control.ClientSize.Y);
    if Control.UserData <> 0 then Inc(Y, 2);
    Control := Control.NextSibling;
  end;
  if Integer(GameScreenHeight) - GiScalePixels(30) < Window.LocalPosition.Y + Window.ClientSize.Y then
    Window.Pos := Classes.Point(Window.LocalPosition.X, Integer(GameScreenHeight) - GiScalePixels(30) - Window.ClientSize.Y);
  if Integer(GameScreenWidth) - GiScalePixels(10) < Window.LocalPosition.X + Window.ClientSize.X then
    Window.Pos := Classes.Point(Integer(GameScreenWidth) - GiScalePixels(10) - Window.ClientSize.X, Window.LocalPosition.Y);
end;
{ @end $5388D8 }

{ @routine $538E1C TfPlanetQuest_SetQuestText }
procedure TfPlanetQuest.SetQuestText(const Text: WideString);
var
  Panel: TPanelScrollBarGI;
  NextTop: Integer;
  Lines: TStringsEC;
  LowerText: WideString;
  StartIndex, TagIndex, TextLength: Integer;

  // FontMode is zero for proportional text, one for fixed-width text.
  // @nested $538AD8 AddQuestTextParagraph
  procedure AddQuestTextParagraph(const Text: WideString; FontMode: Integer); // @addr 0x00538AD8
  var
    Indent: Boolean;
    I: Integer;
    TextLabel: TLabelGI;
  begin
    if Text = '' then Exit;
    Indent := False;
    if FontMode = 0 then
    begin
      Indent := True;
      I := 0;
      while I < Length(Text) do
      begin
        if PWideChar(Pointer(Text))[I] = '-' then
        begin
          Indent := False;
          Break;
        end;
        if (PWideChar(Pointer(Text))[I] <> ' ') and (PWideChar(Pointer(Text))[I] <> #9) then Break;
        Inc(I);
      end;
    end;
    TextLabel := TLabelGI.Create(Panel);
    if FontMode = 0 then
    begin
      if FontQuest = 0 then TextLabel.SetFontName(NormalFontName)
      else if FontQuest = 1 then TextLabel.SetFontName(SmoothBigFontName)
      else if FontQuest = 2 then TextLabel.SetFontName(SmoothHugeFontName)
      else if FontQuest >= 3 then TextLabel.SetFontName(SmoothIntroFontName);
    end
    else TextLabel.SetFontName('Font.' + GiResourceSuffix + 'Fix');
    TextLabel.Pos := Point(0, NextTop);
    TextLabel.ObjectSize := Point(Panel.ClientSize.X, 1);
    TextLabel.SetWordWrapEnabled(True);
    TextLabel.SetTextAlignX(text_x_fit_or_justify);
    TextLabel.SetTextAlignY(text_y_fit_height);
    if Indent then TextLabel.Text := '     ' + Text
    else TextLabel.Text := Text;
    TextLabel.World := True;
    TextLabel.SetTextColor(GetTextColor(QuestStyleIndex));
    TextLabel.SetTextAlignY(text_y_top);
    TextLabel.ObjectSize := Point(TextLabel.ClientSize.X,
      Max(1, TextLabel.GetRenderedLineCount) * TextLabel.GetLineHeight + 4);
    NextTop := TextLabel.LocalPosition.Y + TextLabel.ClientSize.Y - 2;
  end;

  // @nested $538D50 AddQuestTextLines
  procedure AddQuestTextLines(const Text: WideString; FontMode: Integer); // @addr 0x00538D50
  var
    N, StartIndex, EndIndex: Integer;
  begin
    N := Length(Text);
    StartIndex := 0;
    while StartIndex < N do
    begin
      EndIndex := FindTextOffsetW(Text, #10, StartIndex);
      if EndIndex < 0 then
      begin
        AddQuestTextParagraph(Copy(Text, StartIndex + 1, N - StartIndex), FontMode);
        Break;
      end;
      AddQuestTextParagraph(Copy(Text, StartIndex + 1, EndIndex - StartIndex + 1), FontMode);
      StartIndex := EndIndex + 1;
    end;
  end;

begin
  CurrentText := Text;
  Panel := GetByName('MessageWindow') as TPanelScrollBarGI;
  Panel.FreeOwnedChildren;
  if Text = '' then Exit;
  NextTop := 0;
  // The native routine retains this allocation although the nested helpers do not use it.
  Lines := TStringsEC.Create;
  TextLength := Length(Text);
  LowerText := LowerCaseWideString(Text);
  StartIndex := 0;
  while StartIndex < TextLength do
  begin
    TagIndex := FindTextOffsetW(LowerText, '<fix>', StartIndex);
    if StartIndex < TagIndex then
      AddQuestTextLines(Copy(Text, StartIndex + 1, TagIndex - StartIndex), 0);
    if TagIndex >= 0 then
    begin
      Inc(TagIndex, 5);
      while (TagIndex < TextLength) and
        ((Text[TagIndex + 1] = ' ') or (Text[TagIndex + 1] = #9) or (Text[TagIndex + 1] = #13)) do Inc(TagIndex);
      if TagIndex < TextLength then
        if Text[TagIndex + 1] = #10 then Inc(TagIndex);
      StartIndex := TagIndex;
      TagIndex := FindTextOffsetW(LowerText, '</fix>', StartIndex);
      if StartIndex < TagIndex then
        AddQuestTextLines(Copy(Text, StartIndex + 1, TagIndex - StartIndex), 1);
      if TagIndex >= 0 then
      begin
        Inc(TagIndex, 6);
        while (TagIndex < TextLength) and
          ((Text[TagIndex + 1] = ' ') or (Text[TagIndex + 1] = #9) or (Text[TagIndex + 1] = #13)) do Inc(TagIndex);
        if TagIndex < TextLength then
          if Text[TagIndex + 1] = #10 then Inc(TagIndex);
        StartIndex := TagIndex;
      end
      else
      begin
        AddQuestTextLines(Copy(Text, StartIndex + 1, TextLength - StartIndex), 1);
        Break;
      end;
    end
    else
    begin
      AddQuestTextLines(Copy(Text, StartIndex + 1, TextLength - StartIndex), 0);
      Break;
    end;
  end;
  Lines.Free;
  Panel.SetScrollOffset(Point(0, 0));
  Panel.SetVerticalScrollbarEnabled(Panel.ClientSize.Y < NextTop);
  if Panel.FirstChild <> nil then
    Panel.VerticalScrollbar.SetSmallChange((Panel.FirstChild as TLabelGI).GetLineHeight);
  Panel.VerticalScrollbar.SetLargeChange(Panel.ClientSize.Y);
  Panel.VerticalScrollbar.SetPageSize(Panel.ClientSize.Y);
  Panel.UpdateScrollRanges;
  Panel.Invalidate;
end;
{ @end $538E1C }

{ @routine $5390F4 TfPlanetQuest_InitializeLayout }
procedure TfPlanetQuest.InitializeLayout;
var
  I, Shift: Integer;
  Control: TObjectGI;
begin
  inherited InitializeLayout;
  AppendLogTextThreadSafe('fPlanetQuest... ');
  ViewportRect := Rect(0, 0, GameScreenWidth, GameScreenHeight);
  with GetByName('MainPanel') do
  begin
    ObjectSize := Point(GameScreenWidth, GameScreenHeight);
    with FindByNameRecursive('ImageFrame') do
      Pos := Point(LocalPosition.X + ExtraScreenWidth, LocalPosition.Y);
    with FindByNameRecursive('PQI') do
      Pos := Point(LocalPosition.X + ExtraScreenWidth, LocalPosition.Y);
    with FindByNameRecursive('AnimTextOn') do
      Pos := Point(LocalPosition.X + ExtraScreenWidth, LocalPosition.Y + ExtraScreenHeight);
    with FindByNameRecursive('AnimTextOff') do
      Pos := Point(LocalPosition.X + ExtraScreenWidth, LocalPosition.Y + ExtraScreenHeight);
    for I := 1 to 4 do
      with FindByNameRecursive('Style' + IntToStr(I)) do
        Pos := Point(LocalPosition.X + ExtraScreenWidth, LocalPosition.Y + ExtraScreenHeight);
    with FindByNameRecursive('ButtonExit') do
      Pos := Point(LocalPosition.X + ExtraScreenWidth, LocalPosition.Y + ExtraScreenHeight);
    I := 0;
    Shift := 39;
    if ExtraScreenWidth < Shift then I := Shift - ExtraScreenWidth;
    Shift := Shift - I;
    with FindByNameRecursive('BGStyle') do
    begin
      Pos := Point(LocalPosition.X + Shift, LocalPosition.Y);
      ObjectSize := Point(ClientSize.X + (ExtraScreenWidth - Shift), ClientSize.Y + ExtraScreenHeight);
    end;
    with FindByNameRecursive('BGImage') do
      Pos := Point(GameScreenWidth - ClientSize.X, LocalPosition.Y);
    with FindByNameRecursive('PanelImage') do
      if (ExtraScreenWidth > 0) or (ExtraScreenHeight > 0) then
      begin
        Pos := Point(0, LocalPosition.Y);
        ObjectSize := Point(GameScreenWidth, GameScreenHeight);
      end
      else SetSize(Point(ClientSize.X, GameScreenHeight));
    with FindByNameRecursive('QuestPanel') do
    begin
      ObjectSize := Point(GameScreenWidth, GameScreenHeight);
      with FindByNameRecursive('MessageWindow') as TPanelScrollBarGI do
      begin
        Pos := Point(LocalPosition.X + Shift, LocalPosition.Y);
        ObjectSize := Point(ClientSize.X + (ExtraScreenWidth - Shift), ClientSize.Y + ExtraScreenHeight div 2);
        VerticalScrollbar.Pos := Point(VerticalScrollbar.LocalPosition.X + ExtraScreenWidth, VerticalScrollbar.LocalPosition.Y);
        VerticalScrollbar.ObjectSize := Point(VerticalScrollbar.ClientSize.X, VerticalScrollbar.ClientSize.Y + ExtraScreenHeight div 2);
      end;
      with FindByNameRecursive('ActionListWindow') as TPanelScrollBarGI do
      begin
        Pos := Point(LocalPosition.X + Shift, LocalPosition.Y + ExtraScreenHeight div 2);
        ObjectSize := Point(ClientSize.X + (ExtraScreenWidth - Shift), ClientSize.Y + ExtraScreenHeight div 2);
        VerticalScrollbar.Pos := Point(VerticalScrollbar.LocalPosition.X + ExtraScreenWidth, VerticalScrollbar.LocalPosition.Y);
        VerticalScrollbar.ObjectSize := Point(VerticalScrollbar.ClientSize.X, VerticalScrollbar.ClientSize.Y + ExtraScreenHeight div 2);
      end;
    end;
    with FindByNameRecursive('LabelHelp') do
      Pos := Point(LocalPosition.X + ExtraScreenWidth, LocalPosition.Y + ExtraScreenHeight);
    with FindByNameRecursive('ParamsShowWindowParent') do
      Pos := Point(LocalPosition.X + ExtraScreenWidth, LocalPosition.Y);
  end;
  AppendLogLineThreadSafe('ok');
  ParameterPanelOrigin := GetByName('ParamsShowWindowParent').LocalPosition;
  SetHelpCallback(ShowControlHelp);
  with GetByName('AnimTextOn') as TGraphButtonGI do
  begin
    UserValue := 0;
    UpCallback := SelectPageMode;
  end;
  with GetByName('AnimTextOff') as TGraphButtonGI do
  begin
    UserValue := 1;
    UpCallback := SelectPageMode;
  end;
  I := 1;
  while True do
  begin
    Control := FindControlByPath('Style' + IntToWideString(I));
    if Control = nil then Break;
    with Control as TGraphButtonGI do
    begin
      UserValue := I - 1;
      UpCallback := SelectStyle;
      DownCallback := SelectStyle;
    end;
    Inc(I);
  end;
  QuestStyleCount := I - 1;
  GetByName('MainPanel').KeyDownCallback := QuestKeyDown;
  (GetByName('ButtonExit') as TGraphButtonGI).UpCallback := RequestLoadGame;
  QuestPlayerInterface := TTextQuestPlayerInterface.Create;
end;
{ @end $5390F4 }

{ @routine $53999C TfPlanetQuest_OnOpen }
procedure TfPlanetQuest.OnOpen;
var
  I, J: Integer;
  GovernmentQuest: PQuest;
  Found: Boolean;
  Stage: Integer;
begin
  Stage := 0;
  try
    SelectMusic;
    ActiveQueuedTextQuest := nil;
    if Galaxy <> nil then EvictMainMenuShipCachesWhenAddressSpaceHigh;
    Stage := 1;
    if GetPlayer <> nil then GetPlayer.ScriptItemsAct(event_enter_form, nil, nil, 0);
    Stage := 2;
    if (QuestStyleIndex < 0) or (QuestStyleIndex >= QuestStyleCount) then QuestStyleIndex := 0;
    GetByName('PQI').IsActive := False;
    CurrentPicture := '';
    (GetByName('QuestPanel') as TPanelGI).IsActive := True;
    Stage := 3;
    ClearChoices;
    SetQuestText('');
    ClearParameterPanel;
    LayoutParameterPanel;
    Stage := 4;
    if (QueuedTextQuests.Count = 0) and (GetPlayer <> nil) and
      (GetPlayer.CurrentPlanet <> nil) and (GetPlayer.CurrentPlanet.TextQuestId >= FirstLicensedQuestId) and
      ((LanguageDataConfig.GetBlock('PlanetQuest').CountBlocks('PlanetQuestLic') <= 0) or
       (LanguageDataConfig.GetBlock('PlanetQuest').GetBlock('PlanetQuestLic').GetParamOrMarker(IntToStr(GetPlayer.CurrentPlanet.TextQuestId)) =
        PlanetQuestScreen.GetQuestContentHash(GetPlayer.CurrentPlanet.TextQuestId))) then
      MoneyLimitComplement := (Galaxy.ComputeScaledBigMoney(owner_human) + GetPlayer.Money) xor $FFFFFFFF
    else if (GetPlayer <> nil) and (QueuedTextQuests.Count = 0) then
      MoneyLimitComplement := (GetPlayer.Money + 50000) xor $FFFFFFFF
    else MoneyLimitComplement := 1000000000 xor $FFFFFFFF;
    Stage := 5;
    if (GetPlayer <> nil) and (GetPlayer.CurrentPlanet <> nil) and GetPlayer.InPrison then
    begin
      Stage := 6;
      Quest := TTextQuest.Create;
      if GetPlayer.CurrentPlanet.OwnerId <> owner_pirate then LoadQuestByName('Prison')
      else LoadQuestByName('PirateClanPrison');
      Stage := 7;
      Quest.ToStarText.Text := GetPlayer.CurrentStar.Name;
      Quest.ToPlanetText.Text := GetPlayer.CurrentPlanet.Name;
      Quest.DateText.Text := '';
      Quest.MoneyText.Text := '';
      Quest.FromPlanetText.Text := GetPlayer.CurrentPlanet.Name;
      Quest.FromStarText.Text := GetPlayer.CurrentStar.Name;
      Quest.RangerText.Text := GetPlayer.Name;
      Stage := 8;
      StartLoadedQuest;
      Stage := 9;
    end
    else if QueuedTextQuests.Count > 0 then
    begin
      Stage := 10;
      ActiveQueuedTextQuest := QueuedTextQuests[0];
      Quest := TTextQuest.Create;
      if IsIntegerTextW(ActiveQueuedTextQuest.Name) then LoadQuestById(StrToInt(ActiveQueuedTextQuest.Name))
      else LoadQuestByName(ActiveQueuedTextQuest.Name);
      Stage := 11;
      if GetPlayer.CurrentStar <> nil then
      begin
        Quest.ToStarText.Text := GetPlayer.CurrentStar.Name;
        Quest.FromStarText.Text := GetPlayer.CurrentStar.Name;
      end
      else
      begin
        Quest.ToStarText.Text := '';
        Quest.FromStarText.Text := '';
      end;
      if GetPlayer.CurrentPlanet <> nil then
      begin
        Quest.ToPlanetText.Text := GetPlayer.CurrentPlanet.Name;
        Quest.FromPlanetText.Text := GetPlayer.CurrentPlanet.Name;
      end
      else
      begin
        Quest.ToPlanetText.Text := '';
        Quest.FromPlanetText.Text := '';
      end;
      Quest.DateText.Text := '';
      Quest.MoneyText.Text := '';
      Quest.RangerText.Text := GetPlayer.Name;
      Stage := 12;
      StartLoadedQuest;
      Stage := 13;
    end
    else if (GetPlayer <> nil) and not StandaloneQuestMode then
    begin
      Stage := 14;
      Found := False;
      if GetPlayer.CurrentPlanet.TextQuestId > -1 then
        if GetPlayer.Quests.Count > 0 then
          for I := 0 to GetPlayer.Quests.Count - 1 do
          begin
            GovernmentQuest := GetPlayer.Quests[I];
            if (GovernmentQuest.QuestType = quest_kind_text_adventure) and
              (GovernmentQuest.ObjectiveTarget is TPlanet) and
              ((GovernmentQuest.ObjectiveTarget as TPlanet) = GetPlayer.CurrentPlanet) then
            begin
              Stage := 15;
              ActiveGovernmentQuest := GovernmentQuest;
              Quest := TTextQuest.Create;
              LoadQuestById(GetPlayer.CurrentPlanet.TextQuestId);
              Stage := 16;
              Quest.ToStarText.Text := GetPlayer.CurrentStar.Name;
              Quest.ToPlanetText.Text := GetPlayer.CurrentPlanet.Name;
              Quest.DateText.Text := Galaxy.FormatTurnDate(GovernmentQuest.DeadlineTurn);
              Quest.MoneyText.Text := IntToStr(GovernmentQuest.RewardMoney);
              Quest.FromPlanetText.Text := GovernmentQuest.Planet.Name;
              Quest.FromStarText.Text := GovernmentQuest.Planet.CurrentStar.Name;
              Quest.RangerText.Text := GetPlayer.Name;
              for J := 1 to Quest.GetParameterCount do
                if Quest.GetParameter(J).Enabled and (Quest.GetParameter(J).NameText.Text = 'GRewardMoney') then
                begin
                  Quest.GetParameter(J).Value := GovernmentQuest.RewardMoney;
                  Break;
                end;
              Stage := 17;
              StartLoadedQuest;
              Stage := 18;
              Found := True;
              Break;
            end;
          end;
      if not Found then
      begin
        RequestedScreenId := QuestReturnScreenId;
        RequestClose(1);
      end;
    end
    else
    begin
      Stage := 19;
      Quest := TTextQuest.Create;
      if IsIntegerTextW(PendingQuestName) then LoadQuestById(StrToInt(PendingQuestName))
      else LoadQuestByName(PendingQuestName);
      Stage := 20;
      Quest.ToStarText.Text := LocalizedText('FormLoadQuest.PToStar');
      Quest.ToPlanetText.Text := LocalizedText('FormLoadQuest.PToPlanet');
      Quest.DateText.Text := FormatGameTurnDate(1500);
      Quest.MoneyText.Text := '10000';
      Quest.FromPlanetText.Text := LocalizedText('FormLoadQuest.PFromPlanet');
      Quest.FromStarText.Text := LocalizedText('FormLoadQuest.PFromStar');
      Quest.RangerText.Text := LocalizedText('FormLoadQuest.PRanger');
      Stage := 21;
      StartLoadedQuest;
      Stage := 22;
    end;
    Stage := 23;
    ApplyStyle;
    Stage := 24;
    TGraphButtonGI(GetByName('Style' + IntToWideString(QuestStyleIndex + 1))).ExecuteOnPressCode;
    Stage := 25;
    if Galaxy <> nil then Galaxy.PrimeIntegrityChecksum(150);
  except
    on E: Exception do
    begin
      AppendLogLineThreadSafe(E.ClassName + ' ' + E.Message);
      raise Exception.Create('Error in procedure TfPlanetQuest.BeforeRun, label = ' + IntToStr(Stage));
    end;
  end;
end;
{ @end $53999C }

{ @routine $53A640 TfPlanetQuest_OnClose }
procedure TfPlanetQuest.OnClose;
var
  Money, CappedMoney: Int64;
  Player: TPlayer;
begin
  if Galaxy <> nil then Galaxy.CheckIntegrityChecksum(151);
  if GetPlayer <> nil then GetPlayer.ScriptItemsAct(event_leave_form, nil, nil, 0);
  QuestId := -1;
  if PageAnimationTimer <> 0 then
  begin
    CancelCallbackTimer(PageAnimationTimer);
    PageAnimationTimer := 0;
  end;
  ClearParameterPanel;
  ClearChoices;
  if GetPlayer <> nil then
  begin
    Player := GetPlayer;
    Money := GetPlayer.Money;
    if Int64(MoneyLimitComplement xor $FFFFFFFF) < Money then
      CappedMoney := MoneyLimitComplement xor $FFFFFFFF
    else CappedMoney := Money;
    Player.SetMoney(Integer(CappedMoney));
  end;
  if Quest <> nil then
  begin
    Quest.Free;
    Quest := nil;
  end;
  if GetPlayer <> nil then GetPlayer.ProcessQuestTimersAndOutcomes;
  if (RequestedScreenId = screen_main_menu) or (RequestedScreenId = screen_asset_loading) then
    ClearPendingScriptRequests;
end;
{ @end $53A640 }

{ @routine $53A768 TfPlanetQuest_GetTextColorTag }
function TfPlanetQuest.GetTextColorTag(StyleIndex: Integer): WideString;
var
  Block: TBlockParEC;
begin
  Block := UiStyleConfig.GetBlockByPath('Style');
  if Block.CountBlocks('QTextColor') > 0 then
  begin
    Block := Block.GetBlock('QTextColor');
    if Block.CountParams('Sel' + IntToWideString(StyleIndex + 1)) > 0 then
    begin
      Result := '<color=' + Block.GetParam('Sel' + IntToWideString(StyleIndex + 1)) + '>';
      Exit;
    end;
  end;
  if StyleIndex = 0 then Result := '<color=' + IntToStr(255) + ',' + IntToStr(240) + ',' + IntToStr(100) + '>'
  else if StyleIndex = 1 then Result := '<color=' + IntToStr(255) + ',' + IntToStr(240) + ',' + IntToStr(100) + '>'
  else if StyleIndex = 2 then Result := '<color=' + IntToStr(0) + ',' + IntToStr(4) + ',' + IntToStr(173) + '>'
  else if StyleIndex = 3 then Result := '<color=' + IntToStr(0) + ',' + IntToStr(4) + ',' + IntToStr(173) + '>'
  else Result := GetTextColorTag(0);
end;
{ @end $53A768 }

{ @routine $53AA7C TfPlanetQuest_GetTextColor }
function TfPlanetQuest.GetTextColor(StyleIndex: Integer): Cardinal;
var
  Block: TBlockParEC;
  S: WideString;
begin
  Block := UiStyleConfig.GetBlockByPath('Style');
  if Block.CountBlocks('QTextColor') > 0 then
  begin
    Block := Block.GetBlock('QTextColor');
    if Block.CountParams('Text' + IntToWideString(StyleIndex + 1)) > 0 then
    begin
      S := Block.GetParam('Text' + IntToWideString(StyleIndex + 1));
      Result := CurrentPixelFormat.PackRgb(ExtractDigitsToIntW(ExtractDelimitedPartW(S, 0, ',')),
        ExtractDigitsToIntW(ExtractDelimitedPartW(S, 1, ',')), ExtractDigitsToIntW(ExtractDelimitedPartW(S, 2, ',')));
      Exit;
    end;
  end;
  if StyleIndex = 0 then Result := CurrentPixelFormat.PackRgbBytes(212, 208, 180)
  else if StyleIndex = 1 then Result := CurrentPixelFormat.PackRgbBytes(212, 208, 180)
  else if StyleIndex = 2 then Result := CurrentPixelFormat.PackRgbBytes(0, 0, 0)
  else if StyleIndex = 3 then Result := CurrentPixelFormat.PackRgbBytes(0, 0, 0)
  else Result := GetTextColor(0);
end;
{ @end $53AA7C }

{ @routine $53AC80 TfPlanetQuest_GetDisabledTextColor }
function TfPlanetQuest.GetDisabledTextColor(StyleIndex: Integer): Cardinal;
var
  Block: TBlockParEC;
  S: WideString;
begin
  Block := UiStyleConfig.GetBlockByPath('Style');
  if Block.CountBlocks('QTextColor') > 0 then
  begin
    Block := Block.GetBlock('QTextColor');
    if Block.CountParams('Grey' + IntToWideString(StyleIndex + 1)) > 0 then
    begin
      S := Block.GetParam('Grey' + IntToWideString(StyleIndex + 1));
      Result := CurrentPixelFormat.PackRgb(ExtractDigitsToIntW(ExtractDelimitedPartW(S, 0, ',')),
        ExtractDigitsToIntW(ExtractDelimitedPartW(S, 1, ',')), ExtractDigitsToIntW(ExtractDelimitedPartW(S, 2, ',')));
      Exit;
    end;
  end;
  if StyleIndex = 0 then Result := CurrentPixelFormat.PackRgbBytes(120, 120, 120)
  else if StyleIndex = 1 then Result := CurrentPixelFormat.PackRgbBytes(120, 120, 120)
  else if StyleIndex = 2 then Result := CurrentPixelFormat.PackRgbBytes(120, 120, 120)
  else if StyleIndex = 3 then Result := CurrentPixelFormat.PackRgbBytes(120, 120, 120)
  else Result := GetDisabledTextColor(0);
end;
{ @end $53AC80 }

{ @routine $53AE80 TfPlanetQuest_ApplyStyle }
procedure TfPlanetQuest.ApplyStyle;
var
  I: Integer;
  Control: TObjectGI;
  Path: WideString;
begin
  (GetByName('AnimTextOn') as TGraphButtonGI).IsActive := QuestPageAnimationEnabled;
  (GetByName('AnimTextOff') as TGraphButtonGI).IsActive := not QuestPageAnimationEnabled;
  for I := 1 to QuestStyleCount do
    (GetByName('Style' + IntToStr(I)) as TGraphButtonGI).SetDisabled(QuestStyleIndex = I - 1);
  (GetByName('BGStyle') as TImageGI).SetImagePath('GI,Bm.FormPQuest2.' + GiResourceSuffix + 'S' + IntToWideString(QuestStyleIndex + 1));
  (GetByName('MessageWindow') as TPanelScrollBarGI).VerticalScrollbar.Style := 'Style.ScrollBar.' + GiResourceSuffix + 'PQS' + IntToWideString(QuestStyleIndex + 1);
  (GetByName('ActionListWindow') as TPanelScrollBarGI).VerticalScrollbar.Style := 'Style.ScrollBar.' + GiResourceSuffix + 'PQS' + IntToWideString(QuestStyleIndex + 1);
  Control := GetByName('MessageWindow').FirstChild;
  while Control <> nil do
  begin
    if Control is TLabelGI then
      with Control as TLabelGI do
      begin
        SetTextColor(GetTextColor(QuestStyleIndex));
        Text := ReplaceAllWideString(Text, GetTextColorTag(PreviousStyleIndex), GetTextColorTag(QuestStyleIndex));
      end;
    Control := Control.NextSibling;
  end;
  Control := GetByName('ActionListWindow').FirstChild;
  while Control <> nil do
  begin
    if Control.FirstChild <> nil then
    begin
      with Control.FirstChild as TImageGI do
      begin
        Path := 'Bm.FormPQuest2.' + GiResourceSuffix + 'S' + IntToWideString(QuestStyleIndex + 1) + 'Line';
        if CacheDataRoot.FileExistsByPath(Path) then ImageSourcePath := 'GI,' + Path
        else ImageSourcePath := 'GI,Bm.FormPQuest2.' + GiResourceSuffix + 'S1Line';
        KindX := image_x_tile_left;
        KindY := image_y_tile_top;
      end;
      with Control.FirstChild.NextSibling as TLabelGI do
      begin
        if UserState = 1 then SetTextColor(GetDisabledTextColor(QuestStyleIndex))
        else SetTextColor(GetTextColor(QuestStyleIndex));
        Text := ReplaceAllWideString(Text, GetTextColorTag(PreviousStyleIndex), GetTextColorTag(QuestStyleIndex));
      end;
      if Control.FirstChild.NextSibling.FirstChild <> nil then
        with Control.FirstChild.NextSibling.FirstChild.FirstChild as TImageGI do
        begin
          Path := 'Bm.FormPQuest2.' + GiResourceSuffix + 'S' + IntToWideString(QuestStyleIndex + 1) + 'Answer';
          if Control.FirstChild.NextSibling.UserState = 1 then
          begin
            if CacheDataRoot.FileExistsByPath(Path + 'H') then ImageSourcePath := 'GI,' + Path + 'H'
            else ImageSourcePath := 'GI,Bm.FormPQuest2.' + GiResourceSuffix + 'S1AnswerH';
          end
          else if CacheDataRoot.FileExistsByPath(Path) then ImageSourcePath := 'GI,' + Path
          else ImageSourcePath := 'GI,Bm.FormPQuest2.' + GiResourceSuffix + 'S1Answer';
        end;
    end;
    Control := Control.NextSibling;
  end;
end;
{ @end $53AE80 }

{ @routine $53B5EC TfPlanetQuest_SelectPageMode }
procedure TfPlanetQuest.SelectPageMode(Sender: TObjectGI);
var
  Filename: WideString;
begin
  if Boolean(Sender.UserValue) = QuestPageAnimationEnabled then Exit;
  QuestPageAnimationEnabled := Boolean(Sender.UserValue);
  UserSettingsConfig.SetOrAddParam('PQuestAnim', BoolToWideString(QuestPageAnimationEnabled));
  Filename := GetGameUserDirectory + 'cfg.txt';
  UserSettingsConfig.SaveTextFile(PWideChar(Filename), True, False);
  if QuestPageAnimationEnabled then ShowControlHelp(GetByName('AnimTextOn'), True)
  else ShowControlHelp(GetByName('AnimTextOff'), True);
  ApplyStyle;
end;
{ @end $53B5EC }

{ @routine $53B748 TfPlanetQuest_SelectStyle }
procedure TfPlanetQuest.SelectStyle(Sender: TObjectGI);
begin
  if QuestStyleIndex = Sender.UserValue then Exit;
  PreviousStyleIndex := QuestStyleIndex;
  QuestStyleIndex := Sender.UserValue;
  UserSettingsConfig.SetOrAddParam('PQuestStyle', IntToStr(QuestStyleIndex));
  UserSettingsConfig.SaveTextFile(PWideChar(GetGameUserDirectory + 'cfg.txt'), True, False);
  ApplyStyle;
end;
{ @end $53B748 }

{ @routine $53B854 TfPlanetQuest_ShowControlHelp }
procedure TfPlanetQuest.ShowControlHelp(Sender: TObjectGI; Visible: Boolean);
var
  TextLabel: TLabelGI;
begin
  TextLabel := GetByName('LabelHelp') as TLabelGI;
  if Sender.HelpText = '' then Visible := False;
  TextLabel.IsActive := Visible;
  if (Sender.ControlName = 'ButtonExit') and (ActiveQueuedTextQuest <> nil) then
    TextLabel.Text := LocalizedText('FormPQuest.HelpExitAlt')
  else TextLabel.Text := Sender.HelpText;
end;
{ @end $53B854 }

{ @routine $53B970 TfPlanetQuest_SetQuestPicture }
procedure TfPlanetQuest.SetQuestPicture(Name: WideString);
var
  Image: TGraphBufGI;
begin
  if CurrentPicture = Name then Exit;
  CurrentPicture := Name;
  Image := GetByName('PQI') as TGraphBufGI;
  Image.IsActive := True;
  Image.LoadBitmapPathAsRgb('Bm.PQI.' + Name + '?RGB');
  if GiResourceVariant = 1 then
    Image.GraphBuf.RescaleRgb(Round(Image.GraphBuf.Width * 800 / 1024), Round(Image.GraphBuf.Height * 800 / 1024));
  Image.GraphBuf.ConvertRgbTo565;
  Image.Invalidate;
end;
{ @end $53B970 }

{ @routine $53BAC4 TfPlanetQuest_RequestLoadGame }
procedure TfPlanetQuest.RequestLoadGame(Sender: TObjectGI);
var
  Standalone: Boolean;
begin
  if ShowMessageBoxGI(Self, LanguageDataConfig.GetParamByPathOrMarker('FormGameMenu.QExit'), messagebox_ok or messagebox_cancel) = messagebox_result_ok then
  begin
    Standalone := Galaxy = nil;
    ClearPendingScriptRequests;
    if MemorySnapshotBuffer <> nil then MemorySnapshotBuffer.Free;
    MemorySnapshotBuffer := nil;
    MemorySnapshotActive := False;
    if Galaxy <> nil then
      if not Galaxy.Destroying then Galaxy.Free;
    Galaxy := nil;
    ScreenLoadMode := 4;
    if Standalone then PostLoadScreenId := QuestReturnScreenId
    else PostLoadScreenId := screen_main_menu;
    RequestedScreenId := screen_asset_loading;
    RequestClose(1);
  end;
end;
{ @end $53BAC4 }

{ @routine $53BBFC TfPlanetQuest_QuestKeyDown }
procedure TfPlanetQuest.QuestKeyDown(Sender: TObjectGI; VirtualKey: Cardinal);
var
  Index: Integer;
  Panel: TPanelScrollBarGI;
  Choice, Control: TObjectGI;
begin
  if IsVirtualKeyDown(VK_CONTROL) or IsVirtualKeyDown(VK_SHIFT) or IsVirtualKeyDown(VK_MENU) then Exit;
  if VirtualKey = VK_ESCAPE then RequestLoadGame(nil);
  if (VirtualKey >= Ord('1')) and (VirtualKey <= Ord('9')) then
  begin
    Index := VirtualKey - Ord('1');
    Panel := GetByName('ActionListWindow') as TPanelScrollBarGI;
    Control := Panel.FirstChild;
    while (Control <> nil) and (not (Control is TPanelGI) or
      ((@Control.LeftButtonUpCallback <> @TfPlanetQuest.ChoiceMouseUp) and
       (@Control.LeftButtonUpCallback <> @TfPlanetQuest.DisabledChoiceMouseUp))) do
      Control := Control.NextSibling;
    Choice := Control;
    while (Choice <> nil) and (Index >= 0) do
    begin
      if Index = 0 then
      begin
        Choice.LeftButtonUpCallback(Choice, 0, Point(0, 0));
        Exit;
      end;
      Dec(Index);
      Control := Choice.NextSibling;
      while (Control <> nil) and (not (Control is TPanelGI) or
        ((@Control.LeftButtonUpCallback <> @TfPlanetQuest.ChoiceMouseUp) and
         (@Control.LeftButtonUpCallback <> @TfPlanetQuest.DisabledChoiceMouseUp))) do
        Control := Control.NextSibling;
      Choice := Control;
    end;
  end;
  if VirtualKey = Ord('R') then
    if ActiveQueuedTextQuest = nil then
      if SaveManagerScreen.AutoSaveExists then
        if ShowMessageBoxGI(Self, LocalizedText('Planet.NotCivil.QuestPlay.MsgLoad'), messagebox_ok or messagebox_cancel) = messagebox_result_ok then
          if GetPlayer <> nil then
          begin
            PendingLoadFileName := SaveManagerScreen.GetAutoSavePath;
            RequestedScreenId := screen_save_loading;
            RequestClose(1);
          end
          else
          begin
            StandaloneQuestMode := True;
            RequestedScreenId := screen_text_quest;
            CurrentScreenId := screen_none;
            RequestClose(1);
          end;
end;
{ @end $53BBFC }

{ @routine $53BE98 TfPlanetQuest_SelectMusic }
procedure TfPlanetQuest.SelectMusic;
begin
  if not MusicInPlanetEnabled then MusicManager.RequestFadeOut
  else MusicManager.PlayCategory('Quest');
end;
{ @end $53BE98 }

{ @routine $53BED4 TfPlanetQuest_ExpandTemplateText }
function TfPlanetQuest.ExpandTemplateText(Text: WideString): WideString;
var
  Expanded, SourceLineBreak, ReplacementLineBreak, IndentedLineBreak: WideString;
begin
  if GetPlayer = nil then CurrentDate := TrimWideString(Galaxy.FormatTurnDate(DaysElapsed + GalaxyWarmupTurns))
  else CurrentDate := TrimWideString(Galaxy.FormatTurnDate(Galaxy.CurrentTurn));
  Expanded := ExpandExternalText(Text);
  SourceLineBreak := #13#10;
  ReplacementLineBreak := #13#10;
  IndentedLineBreak := #13#10'          ';
  Expanded := ReplaceAllWideString(Expanded, '<ToStar>', WrapTextInColor(TrimWideString(Quest.ToStarText.Text), GetTextColorTag(QuestStyleIndex)));
  Expanded := ReplaceAllWideString(Expanded, '<ToPlanet>', WrapTextInColor(TrimWideString(Quest.ToPlanetText.Text), GetTextColorTag(QuestStyleIndex)));
  Expanded := ReplaceAllWideString(Expanded, '<Date>', WrapTextInColor(Quest.DateText.Text, GetTextColorTag(QuestStyleIndex)));
  Expanded := ReplaceAllWideString(Expanded, '<Money>', WrapTextInColor(Quest.MoneyText.Text, GetTextColorTag(QuestStyleIndex)));
  Expanded := ReplaceAllWideString(Expanded, '<FromPlanet>', WrapTextInColor(TrimWideString(Quest.FromPlanetText.Text), GetTextColorTag(QuestStyleIndex)));
  Expanded := ReplaceAllWideString(Expanded, '<FromStar>', WrapTextInColor(TrimWideString(Quest.FromStarText.Text), GetTextColorTag(QuestStyleIndex)));
  Expanded := ReplaceAllWideString(Expanded, '<Ranger>', WrapTextInColor(TrimWideString(Quest.RangerText.Text), GetTextColorTag(QuestStyleIndex)));
  Expanded := ReplaceAllWideString(Expanded, '<CurDate>', WrapTextInColor(CurrentDate, GetTextColorTag(QuestStyleIndex)));
  Expanded := ReplaceAllWideString(Expanded, SourceLineBreak, ReplacementLineBreak);
  Expanded := ReplaceAllWideString(Expanded, IndentedLineBreak, ReplacementLineBreak);
  if Pos('<', Expanded) > 0 then
  begin
    Expanded := ReplaceAllWideString(Expanded, '<br>', #13#10);
    Expanded := ReplaceAllWideString(Expanded, '<ll>', #13#10' '#13#10);
    // Native quirk: <Player> is expanded into Result, then overwritten below.
    if GetPlayer <> nil then
      Result := ReplaceAllWideString(Result, '<Player>', WrapTextInColor(GetPlayer.Name, GetTextColorTag(QuestStyleIndex)));
    Expanded := ReplaceAllWideString(Expanded, '<clr>', GetTextColorTag(QuestStyleIndex));
    Expanded := ReplaceAllWideString(Expanded, '<clrEnd>', EndColorTag);
  end;
  Result := Expanded;
end;
{ @end $53BED4 }

{ @routine $53C53C TfPlanetQuest_IgnoreChoice }
procedure TfPlanetQuest.IgnoreChoice(Value: Integer);
begin

end;
{ @end $53C53C }

{ @routine $53C540 TfPlanetQuest_ContinueToLocation }
procedure TfPlanetQuest.ContinueToLocation(LocationId: Integer);
begin
  ClearChoices;
  Quest.EnterLocation(LocationId);
end;
{ @end $53C540 }

{ @routine $53C560 TfPlanetQuest_ContinueAlongPath }
procedure TfPlanetQuest.ContinueAlongPath(PathId: Integer);
begin
  ClearChoices;
  Quest.FollowPath(PathId);
end;
{ @end $53C560 }

{ @routine $53C580 TfPlanetQuest_ContinueToOutcome }
procedure TfPlanetQuest.ContinueToOutcome(Value: Integer);
begin
  ClearChoices;
  Quest.ShowOutcome;
end;
{ @end $53C580 }

{ @routine $53C598 TfPlanetQuest_CompleteQuestSuccess }
procedure TfPlanetQuest.CompleteQuestSuccess(Value: Integer);
var
  News, ItemName: WideString;
  GovernmentQuest: PQuest;
  I: Integer;
  Item: TUselessItem;
begin
  ClearChoices;
  if (((ActiveQueuedTextQuest = nil) and (GetPlayer <> nil)) and (not GetPlayer.InPrison)) and (GetPlayer.Quests.Count > 0) then
          for I := 0 to GetPlayer.Quests.Count - 1 do
          begin
            GovernmentQuest := GetPlayer.Quests[I];
            if (GovernmentQuest.QuestType = quest_kind_text_adventure) and
              (GovernmentQuest.ObjectiveTarget is TPlanet) and
              (GetPlayer.CurrentPlanet = (GovernmentQuest.ObjectiveTarget as TPlanet)) then
            begin
              if Quest.CompleteOnFinish then
              begin
                GovernmentQuest.Successful := True;
                News := PickLocalizedTextVariant('GalaxyNews.Quest.Successful.PlanetaryQuest', (Galaxy.CurrentTurn div 10) * Integer(Galaxy.GenerationSeed));
                ReplaceTextToken(News, '<FromPlanet>', GovernmentQuest.Planet.Name, TextHighlightColorTag);
                ReplaceTextToken(News, '<ToPlanet>', GetPlayer.CurrentPlanet.Name, TextHighlightColorTag);
                AddOrUpdatePlayerBubble(message_galaxy_news, Galaxy.CurrentTurn, News, '');
              end;
              ItemName := LookupLocalizedTextByKey('PlanetQuest.ItemForPlanetQuest.' + IntToStr(GovernmentQuest.QuestNumber));
              if ItemName <> 'none' then
              begin
                Item := TUselessItem.Create;
                Item.Init(ItemName, series_blazer, 0, False);
                GetPlayer.Inventory.Add(Item);
              end;
              GetPlayer.CurrentPlanet.TextQuestId := -1;
              (GetByName('QuestPanel') as TPanelGI).IsActive := False;
              if GetPlayer.CurrentPlanet.IsCoalitionOwned or (GetPlayer.CurrentPlanet.OwnerId = owner_pirate) then
              begin
                GetPlayer.CurrentPlanet.ChangeRelationToRanger(GetPlayer, Quest.SuccessRelationDelta);
                if GetPlayer.CurrentPlanet.RelationToShip(GetPlayer) < 20 then
                  GetPlayer.CurrentPlanet.SetRelationLevelToRanger(GetPlayer, relation_level_bad);
              end;
              Break;
            end;
          end;
  if (QuestId >= 0) and ((ActiveQueuedTextQuest = nil) or (GetPlayer = nil) or not (GetPlayer.PirateRank in [4, 6])) then
    begin
      if GetPlayer <> nil then TryAddAchievementProgress('QUEST', 1);
      LoadQuestScreen.LoadCompletionData;
      LoadQuestScreen.RecordCompletion(QuestId, 0, 1);
      LoadQuestScreen.SaveCompletionData;
    end;
  RequestedScreenId := QuestReturnScreenId;
  RequestClose(1);
  if ActiveQueuedTextQuest <> nil then
  begin
    ActiveQueuedTextQuest := nil;
    CompleteQueuedTextQuest(quest_status_succeeded);
  end;
end;
{ @end $53C598 }

{ @routine $53CA24 TfPlanetQuest_CompleteQuestFailure }
procedure TfPlanetQuest.CompleteQuestFailure(Value: Integer);
var
  News: WideString;
  GovernmentQuest: PQuest;
  I: Integer;
begin
  if GetPlayer = nil then RequestedScreenId := QuestReturnScreenId
  else if GetPlayer.InPrison then
  begin
    GetPlayer.InPrison := False;
    if GetPlayer.CurrentPlanet <> nil then
      if (GetPlayer.CurrentPlanet.OwnerId = owner_pirate) and (MainPiratePlanet <> nil) then
        MainPiratePlanet.SetRelationLevelToRanger(GetPlayer, relation_level_hostile)
      else GetPlayer.CurrentPlanet.SetRelationLevelToRanger(GetPlayer, relation_level_hostile);
    if not HangarScreen.TryTakeOff then RequestedScreenId := screen_hangar;
  end
  else
  begin
    if ((ActiveQueuedTextQuest = nil) and (GetPlayer <> nil)) and (GetPlayer.Quests.Count > 0) then
          for I := GetPlayer.Quests.Count - 1 downto 0 do
          begin
            GovernmentQuest := GetPlayer.Quests[I];
            if (GovernmentQuest.QuestType = quest_kind_text_adventure) and
              (GovernmentQuest.ObjectiveTarget is TPlanet) and
              (GetPlayer.CurrentPlanet = (GovernmentQuest.ObjectiveTarget as TPlanet)) then
            begin
              GovernmentQuest.Successful := False;
              GetPlayer.PublishQuestStatus(GovernmentQuest, -1);
              News := PickLocalizedTextVariant('GalaxyNews.Quest.Failure.PlanetaryQuest', Integer(GetPlayer.Seed) * (Galaxy.CurrentTurn div 10));
              ReplaceTextToken(News, '<ToPlanet>', GetPlayer.CurrentPlanet.Name, TextHighlightColorTag);
              ReplaceTextToken(News, '<FromPlanet>', GovernmentQuest.Planet.Name, TextHighlightColorTag);
              ReplaceTextToken(News, '<Relation>', GovernmentQuest.Planet.GetRelationLevelTextToShip(GetPlayer), TextHighlightColorTag);
              AddOrUpdatePlayerBubble(message_galaxy_news, Galaxy.CurrentTurn, News, '');
              GetPlayer.CurrentPlanet.TextQuestId := -1;
              GetPlayer.ArchiveQuest(I);
              Break;
            end;
          end;
    if (ActiveQueuedTextQuest = nil) and SaveManagerScreen.AutoSaveExists and
      (ShowMessageBoxGI(Self, LocalizedText('Planet.NotCivil.QuestPlay.MsgLoad'), messagebox_ok or messagebox_cancel) = messagebox_result_ok) then
    begin
      PendingLoadFileName := SaveManagerScreen.GetAutoSavePath;
      RequestedScreenId := screen_save_loading;
    end
    else RequestedScreenId := QuestReturnScreenId;
  end;
  RequestClose(1);
  if ActiveQueuedTextQuest <> nil then
  begin
    ActiveQueuedTextQuest := nil;
    CompleteQueuedTextQuest(quest_status_failed);
  end;
end;
{ @end $53CA24 }

{ @routine $53CE4C TfPlanetQuest_CompleteQuestDeath }
procedure TfPlanetQuest.CompleteQuestDeath(Value: Integer);
begin
  if GetPlayer = nil then RequestedScreenId := QuestReturnScreenId
  else
  begin
    if SaveManagerScreen.AutoSaveExists and
      (ShowMessageBoxGI(Self, LocalizedText('Planet.NotCivil.QuestPlay.MsgLoad'), messagebox_ok or messagebox_cancel) = messagebox_result_ok) then
    begin
      PendingLoadFileName := SaveManagerScreen.GetAutoSavePath;
      RequestedScreenId := screen_save_loading;
    end
    else
    begin
      ScoreScreen.RecordPlayerResult(False);
      GetPlayer.Free;
      GameEndReason := 1;
      RequestedScreenId := screen_game_end;
    end;
  end;
  ClearPendingScriptRequests;
  RequestClose(1);
end;
{ @end $53CE4C }

{ @routine $53CF8C TfPlanetQuest_ApplyLegacyPictureOverrides }
procedure TfPlanetQuest.ApplyLegacyPictureOverrides;
var
  Found, Count, I, J, K: Integer;
  Kind, Indices, Name, Picture: WideString;
  Values: TValuesList;
  Config: TBlockParEC;
begin
  Values := TValuesList.Create;
  Config := GameDataConfig.GetBlock('PQI');
  Count := Config.GetParamCount;
  for I := 0 to Count - 1 do
  begin
    Name := Config.GetParamName(I);
    if GetTextBeforeDelimiter(Name, ',') = QuestName then
    begin
      Kind := GetTextAfterComma(Name, ',');
      Indices := GetTextAfterComma(Kind, ',');
      Kind := GetTextBeforeDelimiter(Kind, ',');
      Values.LoadFromSemicolonText(Indices);
      Picture := Config.GetParamValue(I);
      Picture := ReplaceAllWideString(Picture, 'Bm.PQI.', '');
      if Kind = 'L' then
        for J := 1 to Values.Count do
        begin
          Found := -1;
          for K := 1 to Quest.GetLocationCount do
            if Quest.GetLocation(K).Id = Values.Values[J] then
            begin
              Found := K;
              Break;
            end;
          if Found > 0 then
            for K := 1 to Quest.GetLocation(Found).EventCount do
              Quest.GetLocation(Found).Events[K].Picture.Text := Picture;
        end;
      if Kind = 'P' then
        for J := 1 to Values.Count do
        begin
          Found := -1;
          for K := 1 to Quest.GetPathCount do
            if Quest.GetPath(K).Id = Values.Values[J] then
            begin
              Found := K;
              Break;
            end;
          if Found > 0 then Quest.GetPath(Found).Event.Picture.Text := Picture;
        end;
      if Kind = 'PAR' then
        for J := 1 to Values.Count do
          if Quest.GetParameterCount >= Values.Values[J] then
            if Quest.GetParameter(Values.Values[J]).Enabled and
              (Quest.GetParameter(Values.Values[J]).CriticalOutcome <> quest_outcome_none) then
              Quest.GetParameter(Values.Values[J]).CriticalEvent.Picture.Text := Picture;
    end;
  end;
  Values.Destroy;
end;
{ @end $53CF8C }

{ @routine $53D33C TfPlanetQuest_ExportMoneyToPlayer }
procedure TfPlanetQuest.ExportMoneyToPlayer;
var
  I: Integer;
begin
  if GetPlayer <> nil then
    for I := 1 to Quest.GetParameterCount do
      if Quest.GetParameter(I).Enabled then
        if Quest.GetParameter(I).IsMoney then
        begin
          GetPlayer.SetMoney(Quest.GetParameter(I).Value);
          Quest.GetParameter(I).Value := GetPlayer.Money;
          Break;
        end;
end;
{ @end $53D33C }

{ @routine $53D3CC TfPlanetQuest_ImportMoneyFromPlayer }
procedure TfPlanetQuest.ImportMoneyFromPlayer;
var
  I: Integer;
begin
  if GetPlayer <> nil then
    for I := 1 to Quest.GetParameterCount do
      if Quest.GetParameter(I).Enabled then
        if Quest.GetParameter(I).IsMoney then
        begin
          Quest.GetParameter(I).Value := GetPlayer.Money;
          Break;
        end;
end;
{ @end $53D3CC }

{ @routine $53D440 TfPlanetQuest_ExportExternalParameters }
procedure TfPlanetQuest.ExportExternalParameters;
var
  I: Integer;
  Name: WideString;
  Variable: TVarEC;
begin
  for I := 1 to Quest.GetParameterCount do
  begin
    if FindTextPosW('ext_', Quest.GetParameter(I).NameText.Text) <> 1 then Continue;
    Name := Quest.GetParameter(I).NameText.Text;
    Name[1] := 'E';
    Name := 'GQuestVar' + Name;
    Variable := nil;
    if (ActiveQueuedTextQuest <> nil) and (ActiveQueuedTextQuest.Script <> nil) then
      Variable := ActiveQueuedTextQuest.Script.InitCode.LocalVar.GetVarNE(Name);
    if Variable = nil then Variable := SharedScriptVariables.GetVarNE(Name);
    if (Variable <> nil) and (Variable.RealVType = value_int32) then
      Variable.SetInt(Quest.GetParameter(I).Value);
  end;
end;
{ @end $53D440 }

{ @routine $53D590 TfPlanetQuest_ImportExternalParameters }
procedure TfPlanetQuest.ImportExternalParameters;
var
  I: Integer;
  Name: WideString;
  Variable: TVarEC;
begin
  for I := 1 to Quest.GetParameterCount do
    if FindTextPosW('ext_', Quest.GetParameter(I).NameText.Text) = 1 then
    begin
      Name := Quest.GetParameter(I).NameText.Text;
      Name[1] := 'E';
      Name := 'GQuestVar' + Name;
      Variable := nil;
      if (ActiveQueuedTextQuest <> nil) and (ActiveQueuedTextQuest.Script <> nil) then
        Variable := ActiveQueuedTextQuest.Script.InitCode.LocalVar.GetVarNE(Name);
      if Variable = nil then Variable := SharedScriptVariables.GetVarNE(Name);
      if (Variable <> nil) and (Variable.RealVType = value_int32) then
      begin
        Quest.GetParameter(I).SetValue(Variable.GetInt);
        Variable.SetInt(Quest.GetParameter(I).Value);
      end;
    end;
end;
{ @end $53D590 }

{ @routine $53D6FC TfPlanetQuest_ExpandExternalText }
function TfPlanetQuest.ExpandExternalText(Text: WideString): WideString;
var
  I: Integer;
  Name, Token, Expanded: WideString;
  Variable: TVarEC;
begin
  Expanded := Text;
  for I := 1 to Quest.GetParameterCount do
  begin
    if FindTextPosW('ext_', Quest.GetParameter(I).NameText.Text) = 1 then
    begin
      Name := Quest.GetParameter(I).NameText.Text;
      Token := Name;
      Name[1] := 'E';
      Token[1] := 't';
      Token := '<' + Token + '>';
      Name := 'GQuestVar' + Name;
      Variable := SharedScriptVariables.GetVarNE(Name);
      if Variable = nil then Continue;
      Expanded := ReplaceAllWideString(Expanded, Token, WrapTextInColor(TrimWideString(Variable.GetString), GetTextColorTag(QuestStyleIndex)));
    end;
  end;
  Result := Expanded;
end;
{ @end $53D6FC }

{ @routine $53D8C8 TTextQuestPlayerInterface_ShowText }
procedure TTextQuestPlayerInterface.ShowText(Text: WideString);
var
  ExpandedText: WideString;
begin
  ExpandedText := PlanetQuestScreen.ExpandTemplateText(Text);
  if ExpandedText <> TrimWideString(PlanetQuestScreen.CurrentText) then
    PlanetQuestScreen.SetQuestText(PlanetQuestScreen.ExpandTemplateText(Text));
end;
{ @end $53D8C8 }

{ @routine $53D968 TTextQuestPlayerInterface_ShowPicture }
procedure TTextQuestPlayerInterface.ShowPicture(Name: WideString);
begin
  PlanetQuestScreen.SetQuestPicture(Name);
end;
{ @end $53D968 }

{ @routine $53D9B4 TTextQuestPlayerInterface_PlayMusic }
procedure TTextQuestPlayerInterface.PlayMusic(Name: WideString);
begin
  MusicManager.RequestFadeOut;
  if MusicInPlanetEnabled then MusicManager.PlayCategory(Name);
end;
{ @end $53D9B4 }

{ @routine $53DA18 TTextQuestPlayerInterface_PlaySound }
procedure TTextQuestPlayerInterface.PlaySound(Name: WideString);
begin
  SoundManager.PlaySound('Sound.' + Name);
end;
{ @end $53DA18 }

{ @routine $53DA98 TTextQuestPlayerInterface_ShowParameters }
procedure TTextQuestPlayerInterface.ShowParameters(Text: WideString);
begin
  PlanetQuestScreen.ClearParameterPanel;
  PlanetQuestScreen.AppendParameterText(TrimWideString(PlanetQuestScreen.ExpandTemplateText(Text)));
  PlanetQuestScreen.LayoutParameterPanel;
  PlanetQuestScreen.ExportMoneyToPlayer;
  PlanetQuestScreen.ExportExternalParameters;
end;
{ @end $53DA98 }

{ @routine $53DB28 TTextQuestPlayerInterface_AddContinueAction }
procedure TTextQuestPlayerInterface.AddContinueAction;
begin
  PlanetQuestScreen.AddChoice('  - ' + LocalizedText('Planet.NotCivil.QuestPlay.MsgContinue'), 0, PlanetQuestScreen.ContinueToOutcome);
end;
{ @end $53DB28 }

{ @routine $53DC00 TTextQuestPlayerInterface_AddSuccessAction }
procedure TTextQuestPlayerInterface.AddSuccessAction;
begin
  if (GetPlayer <> nil) and GetPlayer.InPrison then
    PlanetQuestScreen.AddChoice('  - ' + LocalizedText('Planet.NotCivil.QuestPlay.MsgSuccessPrison'), 0, PlanetQuestScreen.CompleteQuestSuccess)
  else if (ActiveQueuedTextQuest <> nil) and (ActiveQueuedTextQuest.SuccessCaption <> '') then
    PlanetQuestScreen.AddChoice(' - ' + ActiveQueuedTextQuest.SuccessCaption, 0, PlanetQuestScreen.CompleteQuestSuccess)
  else
    PlanetQuestScreen.AddChoice(' - ' + LocalizedColorText('Planet.NotCivil.QuestPlay.MsgSuccess'), 0, PlanetQuestScreen.CompleteQuestSuccess);
end;
{ @end $53DC00 }

{ @routine $53DDE8 TTextQuestPlayerInterface_AddDeathAction }
procedure TTextQuestPlayerInterface.AddDeathAction;
begin
  PlanetQuestScreen.AddChoice('  - ' + LocalizedText('Planet.NotCivil.QuestPlay.MsgDeath'), 0, PlanetQuestScreen.CompleteQuestDeath);
end;
{ @end $53DDE8 }

{ @routine $53DEBC TTextQuestPlayerInterface_AddFailureAction }
procedure TTextQuestPlayerInterface.AddFailureAction;
begin
  if (GetPlayer <> nil) and GetPlayer.InPrison then
    PlanetQuestScreen.AddChoice('  - ' + LocalizedText('Planet.NotCivil.QuestPlay.MsgFailPrison'), 0, PlanetQuestScreen.CompleteQuestFailure)
  else if (ActiveQueuedTextQuest <> nil) and (ActiveQueuedTextQuest.FailureCaption <> '') then
    PlanetQuestScreen.AddChoice(' - ' + ActiveQueuedTextQuest.FailureCaption, 0, PlanetQuestScreen.CompleteQuestFailure)
  else
    PlanetQuestScreen.AddChoice('  - ' + LocalizedText('Planet.NotCivil.QuestPlay.MsgFail'), 0, PlanetQuestScreen.CompleteQuestFailure);
end;
{ @end $53DEBC }

{ @routine $53E094 TTextQuestPlayerInterface_AddPathAction }
procedure TTextQuestPlayerInterface.AddPathAction(Text: WideString; PathId: Integer);
begin
  PlanetQuestScreen.AddChoice('  - ' + PlanetQuestScreen.ExpandTemplateText(Text), PathId, PlanetQuestScreen.ContinueAlongPath);
end;
{ @end $53E094 }

{ @routine $53E130 TTextQuestPlayerInterface_AddDisabledPath }
procedure TTextQuestPlayerInterface.AddDisabledPath(Text: WideString);
begin
  PlanetQuestScreen.AddDisabledChoice('  - ' + PlanetQuestScreen.ExpandTemplateText(Text), 0, PlanetQuestScreen.IgnoreChoice);
end;
{ @end $53E130 }

{ @routine $53E1C8 TTextQuestPlayerInterface_AddPathContinueAction }
procedure TTextQuestPlayerInterface.AddPathContinueAction(PathId: Integer);
begin
  PlanetQuestScreen.AddChoice('  - ' + LocalizedText('Planet.NotCivil.QuestPlay.MsgContinue'), PathId, PlanetQuestScreen.ContinueAlongPath);
end;
{ @end $53E1C8 }

{ @routine $53E2A4 TTextQuestPlayerInterface_AddLocationContinueAction }
procedure TTextQuestPlayerInterface.AddLocationContinueAction(LocationId: Integer);
begin
  PlanetQuestScreen.AddChoice('  - ' + LocalizedText('Planet.NotCivil.QuestPlay.MsgContinue'), LocationId, PlanetQuestScreen.ContinueToLocation);
end;
{ @end $53E2A4 }

{ @routine $53E380 TTextQuestPlayerInterface_AdvanceDays }
procedure TTextQuestPlayerInterface.AdvanceDays(Days: Integer);
var
  I: Integer;
begin
  PlanetQuestScreen.ExportMoneyToPlayer;
  PlanetQuestScreen.ExportExternalParameters;
  for I := 1 to Days do
  begin
    Inc(PlanetQuestScreen.DaysElapsed);
    // The native standalone path stops after one increment, even when Days is greater than one.
    if StandaloneQuestMode then Exit;
    WaitForTurnCalculation;
    PruneExpiredPersistentPlayerMessages;
    CalculatePlayerStarTurnAndWait;
    if ExitScreenLoop then Exit;
    QueueGalaxyTurnCalculation;
    PlanetQuestScreen.ImportMoneyFromPlayer;
    PlanetQuestScreen.ImportExternalParameters;
  end;
end;
{ @end $53E380 }

{ @routine $53E3E0 TfPlanetQuest_ExecuteUiCode }
procedure TfPlanetQuest.ExecuteUiCode(Block: TBlockParEC; Key: Cardinal);
begin
  if ExitScreenLoop then Exit;
  if TurnCalculationPhase in [turn_idle, turn_galaxy_finished, turn_player_star_finished, turn_player_star_prepared] then
  begin
    if Galaxy <> nil then Galaxy.CheckIntegrityChecksum(10109);
    ExecuteGameplayUiCode(Block, Key);
    if Galaxy <> nil then Galaxy.PrimeIntegrityChecksum(20109);
  end;
end;
{ @end $53E3E0 }

end.
