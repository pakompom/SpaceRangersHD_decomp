unit fTalk;

interface

uses EC_Struct, EC_CacheFont, GI_Label, GI_Panel, GI_MessageLoop, Types, aScript, aItem, aGalaxyStruct;

type
  // TfStarMap.RunTalkDialogs dispatches the next modal screen from this value.
  {$Z4}
  TTalkModalTransition = (talk_transition_none = 0, talk_transition_reopen = 1, talk_transition_open_trade = 2); // @size $04

  TDialogTextChoiceEvent = procedure(Text: WideString) of object;

  TfTalkA = class(TObjectEx) // @size $24
  public
    Reserved04: Integer; // @offset $04 No managed cleanup at this offset.
    Callback: TDialogChoiceEventGI; // @offset $08
    FallbackCallback: TDialogTextChoiceEvent; // @offset $10
    Value: Cardinal; // @offset $18
    ExtraValue: Integer; // @offset $1C
    FallbackText: WideString; // @offset $20 Owned string.
    constructor Create; // @addr $5DA51C
    destructor Destroy; override; // @addr $5DA554
  end;

  TfTalk = class(TMessageLoopGI) // @size 0x134
  public
    MainPanel: TPanelGI; // @offset $D0
    DialogPanel: TPanelGI; // @offset $D4
    DialogText: WideString; // @offset $D8
    PresentedTextLength: Integer; // @offset $DC
    TextPresentationTimer: TCallbackTimerIdGI; // @offset $E0
    ChoiceHeight: Integer; // @offset $E4
    GapE8: array[0..7] of Byte; { @offset 232 }
    SkipShipScriptAdvance: Boolean; // @offset $F0
    ChoiceMousePressed: Boolean; // @offset $F1
    RequestedMapCenter: TObject; // @offset $F4
    CurrentMapCenter: TObject; // @offset $F8
    MapSelectionTimer: TCallbackTimerIdGI; // @offset $FC
    RequestedMapHover: TObject; // @offset $100
    CurrentFilmObjectId: Cardinal; // @offset $104
    CurrentMapHover: TObject; // @offset $108
    MinimapRefreshTimer: TCallbackTimerIdGI; // @offset $10C
    MinimapEnabled: Boolean; // @offset $110
    MapDragging: Boolean; // @offset $111
    MapDragPoint: TPoint; // @offset $112
    SlideTimer: TCallbackTimerIdGI; // @offset $11C
    SlideProgress: Single; // @offset $120
    DialogPanelLeft: Integer; // @offset $124
    ModalTransition: TTalkModalTransition; // @offset $128 Reopen dialogue or switch to goods trading after refreshing the star-map background.
    ReturnedFromTrade: Boolean; // @offset $12C Set after the goods-trading modal returns; reset on opening dialogue, with no retained reader.
    SavedChoiceScroll: Integer; // @offset $130
    procedure OnOpen; override; // @addr $5DA920
    procedure OnClose; override; // @addr $5DB584
    procedure ProcessCallbackTimers; override; // @addr $5DCD5C
    procedure SelectMusic; override; // @addr $5DD568
    procedure ProcessMouseWheel(KeyState: Cardinal; Point: TPoint; Delta: Integer); override; // @addr $5DC648
    procedure InitializeLayout; override; // @addr $5DA57C
    procedure RememberChoiceScroll; // @addr $5DB760
    procedure EnableCloseButton; // @addr $5DB7A4
    procedure CloseClicked(Sender: TObjectGI); // @addr $5DB7D8
    procedure ClearChoices(AllowClose: Boolean); // @addr $5DB7E0
    procedure AddChoice(CaptionText: WideString; Value: Cardinal; Callback: TDialogChoiceEventGI; ExtraValue: Integer); // @addr $5DB870 ExtraValue is stored in the choice object at $1C; its wider meaning remains unresolved.
    function CreateDialogObject(LabelControl: TLabelGI; Item: PFontObjectEC): TObjectGI; // @addr $5DBDF0
    procedure CenterEmbeddedObject(Sender: TObjectGI); // @addr $5DC14C
    procedure CenterShipClicked(Sender: TObjectGI); // @addr $5DC184
    procedure MainPanelMouseMove(Sender: TObjectGI; KeyState: Cardinal; Point: TPoint); // @addr $5DC220
    procedure MainPanelMouseDown(Sender: TObjectGI; KeyState: Cardinal; Point: TPoint); // @addr $5DC4A4
    procedure MainPanelMouseUp(Sender: TObjectGI; KeyState: Cardinal; Point: TPoint); // @addr $5DC5E4
    procedure ChoiceMouseEnter(Sender: TObjectGI); // @addr $5DC710
    procedure ChoiceMouseLeave(Sender: TObjectGI); // @addr $5DC71C
    procedure ChoiceMouseDown(Sender: TObjectGI; KeyState: Cardinal; Point: TPoint); // @addr $5DC728
    procedure ChoiceMouseUp(Sender: TObjectGI; KeyState: Cardinal; Point: TPoint); // @addr $5DC794
    procedure RestartTextPresentation; // @addr $5DC850
    procedure AdvanceTextPresentation(Timer: TCallbackTimerIdGI; UserData: Cardinal); // @addr $5DC8CC
    procedure AddDialogEffect(Position: TPointF; ImagePath: WideString; DelayMs: Integer); // @addr $5DCC00
    procedure ClearDialogEffects; // @addr $5DCD0C
    procedure DialogEffectComplete(Sender: TObjectGI); // @addr $5DCD40
    procedure ApplyMapSelection(Timer: TCallbackTimerIdGI; UserData: Cardinal); // @addr $5DCD88
    procedure AddMessageClicked(Sender: TObjectGI); // @addr $5DCFEC
    procedure MinimapScrolled; // @addr $5DD1C4
    procedure FlushMinimapRefresh(Timer: TCallbackTimerIdGI; UserData: Cardinal); // @addr $5DD24C
    procedure AdvanceSlide(Timer: TCallbackTimerIdGI; UserData: Cardinal); // @addr $5DD2BC
    procedure UpdateSlidePosition; // @addr $5DD324
    procedure MainPanelKeyDown(Sender: TObjectGI; Key: Cardinal); // @addr $5DD414
    procedure BuildStandardChoices(KeepGreeting: Boolean); // @addr $5DD74C
    procedure BuildBuiltinChoices; // @addr $5DDD84
    procedure AddScriptExitChoice(Caption: WideString); // @addr $5E0D9C
    procedure CodeMsgOut(KeepGreeting: Boolean); // @addr $5E0E84
    procedure RunScriptAnswer(Answer: Cardinal); // @addr $5E1608
    procedure RunScriptAnswerKeepingScroll(Answer: Cardinal); // @addr $5E1670
    procedure FastExit(Answer: Cardinal); // @addr $5E168C
    procedure RunScriptExitAnswer(Action: Cardinal); // @addr $5E16E0
    procedure ShowGreeting(Action: Cardinal); // @addr $5E1730
    procedure AcceptScriptedConversation(Action: Cardinal); // @addr $5E1788
    procedure ReturnToMap(Action: Integer); // @addr $5E17D4
    procedure ShowTrade(Action: Cardinal); // @addr $5E181C
    procedure OpenTrade(Action: Cardinal); // @addr $5E1E34
    procedure CancelTrade(Action: Cardinal); // @addr $5E1E7C
    procedure ShowMoneyDemand(Action: Cardinal); // @addr $5E1F10
    procedure DemandMoney(Action: Cardinal); // @addr $5E24AC
    procedure HalveMoneyDemand(Action: Cardinal); // @addr $5E2534
    procedure DoubleMoneyDemand(Action: Cardinal); // @addr $5E2554
    procedure DemandCargo(Action: Cardinal); // @addr $5E256C
    procedure ShowTruceOffer(Action: Cardinal); // @addr $5E25C0
    procedure AcceptTruceOffer(Action: Cardinal); // @addr $5E2B48
    procedure HalveTruceOffer(Action: Cardinal); // @addr $5E2C4C
    procedure DoubleTruceOffer(Action: Cardinal); // @addr $5E2C74
    procedure ShowAttackTargets(Action: Cardinal); // @addr $5E2E4C
    procedure RequestAttackTarget(Action: Cardinal); // @addr $5E3470
    procedure AcceptJointAttack(Action: Cardinal); // @addr $5E388C
    procedure RequestProtection(Action: Cardinal); // @addr $5E3AE4
    procedure RequestPreserveItems(Action: Cardinal); // @addr $5E4500
    procedure ShowPartnerOffer(Action: Cardinal); // @addr $5E4788
    procedure AcceptPartnerOffer(Action: Cardinal); // @addr $5E4EE0
    procedure HalvePartnerOffer(Action: Cardinal); // @addr $5E4F44
    procedure DoublePartnerOffer(Action: Cardinal); // @addr $5E4F64
    procedure OrderPartnerFollow(Action: Cardinal); // @addr $5E4FA8
    procedure OrderPartnerLand(Action: Cardinal); // @addr $5E5244
    procedure OrderPartnerJump(Action: Cardinal); // @addr $5E55D4
    procedure OrderPartnerDropCargo(Action: Cardinal); // @addr $5E58F8
    procedure ShowPartnerFinances(Action: Cardinal); // @addr $5E5B00
    procedure ShowPartnerGift(Action: Cardinal); // @addr $5E5D48
    procedure GivePartnerGift(Action: Cardinal); // @addr $5E6050
    procedure HalvePartnerGift(Action: Cardinal); // @addr $5E6284
    procedure DoublePartnerGift(Action: Cardinal); // @addr $5E62A4
    procedure ApplyOrderToAllPartners(Action: Cardinal); // @addr $5E62E4
    procedure ExitPartnerConversation(Action: Cardinal); // @addr $5E6418
    procedure OrderTranclucatorFollow(Action: Cardinal); // @addr $5E6420
    procedure OrderTranclucatorReturn(Action: Cardinal); // @addr $5E6564
    procedure OrderTranclucatorSeekItems(Action: Cardinal); // @addr $5E66A4
    procedure CancelTranclucatorSeekItems(Action: Cardinal); // @addr $5E67E8
    procedure ShowTranclucatorOptions(Action: Cardinal); // @addr $5E7350
    procedure OrderTranclucatorDropCargo(Action: Cardinal); // @addr $5E77B8
    procedure OrderTranclucatorLand(Action: Cardinal); // @addr $5E78F4
    procedure OrderTranclucatorStoreCargo(Action: Cardinal); // @addr $5E7B34
    procedure AddTranclucatorGroupChoice; // @addr $5E7D5C
    procedure ApplyOrderToAllTranclucators(Action: Cardinal); // @addr $5E7EAC
    procedure ShowPiratePartnerOffer(Action: Cardinal); // @addr $5E8008
    procedure AcceptPiratePartnerOffer(Action: Cardinal); // @addr $5E8668
    procedure HalvePiratePartnerOffer(Action: Cardinal); // @addr $5E86E4
    procedure DoublePiratePartnerOffer(Action: Cardinal); // @addr $5E8704
    procedure ShowPirateAttackTargets(Action: Cardinal); // @addr $5E8748
    procedure OrderPiratePartnerAttack(Action: Cardinal); // @addr $5E89D0
    procedure OrderPiratePartnerFollow(Action: Cardinal); // @addr $5E8CD4
    procedure OrderPiratePartnerLand(Action: Cardinal); // @addr $5E8F68
    procedure OrderPiratePartnerJump(Action: Cardinal); // @addr $5E93B8
    procedure ShowPiratePartnerFinances(Action: Cardinal); // @addr $5E9828
    procedure ShowPiratePartnerGift(Action: Cardinal); // @addr $5E9A68
    procedure GivePiratePartnerGift(Action: Cardinal); // @addr $5E9D6C
    procedure HalvePiratePartnerGift(Action: Cardinal); // @addr $5E9FFC
    procedure DoublePiratePartnerGift(Action: Cardinal); // @addr $5EA01C
    procedure ShowPartnerDismissal(Action: Cardinal); // @addr $5EA05C
    procedure ShipDismissAct(Action: Cardinal); // @addr 0x005EA350
    procedure RunDominatorProgram(Action: Cardinal); // @addr $5EA6B8
    procedure ShowDominatorGreeting(Action: Cardinal); // @addr $5EAA38
    procedure ShowDominatorPeace(Action: Cardinal); // @addr $5EAAF8
    procedure ShowDominatorGoods(Action: Cardinal); // @addr $5EABC0
    procedure ShowDominatorCommand(Action: Cardinal); // @addr $5EAC88
    function AddImmediateAttackChoices: Boolean; // @addr $5EAD54
    function GetShipGreeting: WideString; // @addr $5EB100
    procedure RunInjectedAnswer(Action: Cardinal); // @addr $5EB16C
    procedure RunInjectedAnswerKeepingScroll(Action: Cardinal); // @addr $5EB320
    procedure StartScriptMessage(Script: TScript); // @addr $5EB33C
    procedure BuildMilitarySupportChoices; // @addr $5EB364
    procedure ShowMilitarySupport(Action: Cardinal); // @addr $5EB7F0
    procedure CancelMilitarySupport(Action: Cardinal); // @addr $5EBB64
    procedure DeclineMilitarySupport(Action: Cardinal); // @addr $5EBC10
    procedure ShowMilitaryHullRepair(Action: Cardinal); // @addr $5EBD6C
    procedure AcceptMilitaryHullRepair(Action: Cardinal); // @addr $5EC198
    procedure ShowMilitaryEquipmentRepair(Action: Cardinal); // @addr $5EC4EC
    procedure AcceptMilitaryEquipmentRepair(Action: Cardinal); // @addr $5EC904
    procedure ShowMilitaryRemains(Action: Cardinal); // @addr $5ECC2C
    procedure SellAllMilitaryRemains(Action: Cardinal); // @addr $5ED178
    procedure SellIndividualMilitaryRemains(Action: Cardinal); // @addr $5ED358
    procedure ShowMilitaryBuff(Action: Cardinal); // @addr $5ED8D8
    procedure AcceptMilitaryBuff(Action: Cardinal); // @addr $5EDBD0
    procedure DiscussOldHull(Action: Cardinal); // @addr $5EDD78
    procedure RunScriptRestartAnswer(Action: Cardinal); // @addr $5EE7C0
    procedure AddScriptRestartChoice(Caption: WideString); // @addr $5EE7F8
  end;

var
  ScriptDialogBlockCallback: TDialogChoiceEventGI = nil; // @addr $80F624 Shared disabled-choice callback.
  TruceOfferAmount: Integer; // @addr $81B7E8
  ExtortionDemandAmount: Integer; // @addr $81B7EC
  PartnerOfferAmount: Integer; // @addr $81B7F0
  PartnerGiftAmount: Integer; // @addr $81B7F4
  TalkDialogActive: Boolean = False; // @addr $80F62C Set by native conversation setup at $5DA920; cleared by cleanup at $5DB584. Suppresses recursive SF_Dialog dispatch.
  TalkSlideCurve: array[0..15] of Single = (0, 0.033, 0.078, 0.149, 0.273, 0.44, 0.611, 0.753, 0.888, 0.963, 1.009, 1.025, 1.02, 1.012, 1.008, 1); // @addr $80F630
function RunTalk(ParentLoop: TMessageLoopGI): Boolean; // @addr $5DD618 Native modal conversation wrapper.
function GetMilitaryHullRepairCost: Integer; // @addr $5EBCB0
function GetMilitaryEquipmentRepairCost: Integer; // @addr $5EC3E0
function IsMilitaryProtectedQuestItem(Item: TItem): Boolean; // @addr $5ECAEC
procedure DonateMilitaryResearchMaterial(Series: TDominatorSeries; Amount: Integer); // @addr $5ED0B4

implementation

uses BreakMessageGIException, aGalaxyEvent, Globals, GlobalsV, aPlayer, aShip, aGalaxy, aConst, aMyFunction, fStarMap, GI_PanelScrollBar, GI_ScrollBar, GI_Image, GI_GraphButton, GI_Main, GI_GAI, EC_Str, SysUtils, Classes, Math, GR_Main, Windows, aPlanet, SE_Space, SE_Process, GI_GraphBuf, aRanger, aRuins, aKling, aNormalShip, aPirate, aTranclucator, SE_Weapon, Achievements, aWarrior;

{ @routine $5DA51C TfTalkA_Create }
constructor TfTalkA.Create;
begin
  inherited Create;
end;
{ @end $5DA51C }

{ @routine $5DA554 TfTalkA_Destroy }
destructor TfTalkA.Destroy;
begin
  inherited Destroy;
end;
{ @end $5DA554 }

{ @routine $5DA57C TfTalk_InitializeLayout }
procedure TfTalk.InitializeLayout;
var
  Panel, MapPanel, Sibling, CenterPlayer, TalkPanel: TObjectGI;
  LabelControl: TLabelGI;
  AddButton, CenterShipButton, CenterPlayerButton: TGraphButtonGI;
  MapBuffer: TGraphBufGI;
  CloseButton: TGraphButtonGI;
begin
  inherited InitializeLayout;
  ViewportRect := Classes.Rect(0, 0, GameScreenWidth, GameScreenHeight);
  Panel := GetByName('MainPanel');
  Panel.SetSize(Point(GameScreenWidth, GameScreenHeight));
  Panel.FindByNameRecursive('BGBuf').SetSize(Point(GameScreenWidth, GameScreenHeight));
  MapPanel := Panel.FindByNameRecursive('MapPanel');
  MapPanel.SetPosition(Point(MapPanel.LocalPosition.X + ExtraScreenWidth, MapPanel.LocalPosition.Y));
  Sibling := MapPanel.NextSibling;
  Sibling.SetPosition(Point(Sibling.LocalPosition.X + ExtraScreenWidth, Sibling.LocalPosition.Y));
  CenterPlayer := Panel.FindByNameRecursive('CenterPlayer');
  CenterPlayer.SetPosition(Point(CenterPlayer.LocalPosition.X + ExtraScreenWidth, CenterPlayer.LocalPosition.Y));
  TalkPanel := Panel.FindByNameRecursive('PanelTalk');
  TalkPanel.SetPosition(Point(TalkPanel.LocalPosition.X + ExtraScreenWidth, TalkPanel.LocalPosition.Y));
  ScriptDialogIndex := -1;
  MainPanel := GetByName('MainPanel') as TPanelGI;
  MainPanel.MouseMoveCallback := MainPanelMouseMove;
  MainPanel.KeyDownCallback := MainPanelKeyDown;
  MainPanel.RightButtonDownCallback := MainPanelMouseDown;
  MainPanel.RightButtonUpCallback := MainPanelMouseUp;
  DialogPanel := GetByName('PanelTalk') as TPanelGI;
  DialogPanelLeft := DialogPanel.LocalPosition.X;
  LabelControl := GetByName('TalkText') as TLabelGI;
  LabelControl.CreateEmbeddedControl := CreateDialogObject;
  AddButton := GetByName('UserMsgAdd') as TGraphButtonGI;
  AddButton.UpCallback := AddMessageClicked;
  CenterShipButton := GetByName('CenterShip') as TGraphButtonGI;
  CenterShipButton.UpCallback := CenterShipClicked;
  CenterPlayerButton := GetByName('CenterPlayer') as TGraphButtonGI;
  CenterPlayerButton.UpCallback := CenterShipClicked;
  MapBuffer := GetByName('MapPanel') as TGraphBufGI;
  MapBuffer.BindExternalGraphBuf(RenderScratchBuffer);
  CloseButton := GetByName('Close') as TGraphButtonGI;
  CloseButton.UpCallback := CloseClicked;
end;
{ @end $5DA57C }

{ @routine $5DA920 TfTalk_OnOpen }
procedure TfTalk.OnOpen;
var
  Position: TPoint;
  CenterShipButton, CenterPlayerButton: TGraphButtonGI;
  ExistingAnimation: TgaiGI;
  MapControl: TObjectGI;
  Portrait: TImageGI;
  Animation: TgaiGI;
  TextLabel: TLabelGI;
  Choices: TPanelScrollBarGI;
begin
  TalkDialogActive := True;
  if AuxRenderBuffer.GetPixels = nil then CaptureScreenBackground(False, 0);
  (GetByName('BGBuf') as TGraphBufGI).BindExternalGraphBuf(AuxRenderBuffer);
  if SlideTimer <> 0 then
  begin
    CancelCallbackTimer(SlideTimer);
    SlideTimer := 0;
  end;
  SavedChoiceScroll := -1;
  MinimapEnabled := False;
  ChoiceMousePressed := False;
  if (ModalTransition <> talk_transition_none) and MapDragging then
  begin
    if not IsCursorImageSelected('Scroll') then SetCursorByName('Scroll');
  end
  else if not IsCursorImageSelected('Main') then SetCursorByName('Main');
  CenterShipButton := GetByName('CenterShip') as TGraphButtonGI;
  CenterShipButton.SetActive(GetPlayer.InNormalSpace);
  CenterPlayerButton := GetByName('CenterPlayer') as TGraphButtonGI;
  CenterPlayerButton.SetActive(GetPlayer.InNormalSpace);
  ClearDialogEffects;
  if GetPlayer.InNormalSpace then
  begin
    if ModalTransition = talk_transition_none then
    begin
      if TalkShip <> nil then Position := TruncatePointF(TalkShip.Position)
      else Position := TruncatePointF(TalkPlanet.GetPosition);
      Position := StarMapScreen.MapControls.ToAbsolutePoint(Position);
      AddDialogEffect(PointToPointF(Position), 'Bm.SI.' + GiResourceSuffix + 'Ring', 0);
      AddDialogEffect(PointToPointF(Position), 'Bm.SI.' + GiResourceSuffix + 'Ring', 200);
      AddDialogEffect(PointToPointF(Position), 'Bm.SI.' + GiResourceSuffix + 'Ring', 400);
    end
    else if RequestedMapCenter <> nil then
    begin
      if RequestedMapCenter is TShip then Position := TruncatePointF((RequestedMapCenter as TShip).Position)
      else if RequestedMapCenter is TItem then Position := TruncatePointF((RequestedMapCenter as TItem).Position)
      else Position := TruncatePointF((RequestedMapCenter as TPlanet).GetPosition);
      Position := StarMapScreen.MapControls.ToAbsolutePoint(Position);
      AddDialogEffect(PointToPointF(Position), 'Bm.SI.' + GiResourceSuffix + 'Ring', 0);
      AddDialogEffect(PointToPointF(Position), 'Bm.SI.' + GiResourceSuffix + 'Ring', 200);
      AddDialogEffect(PointToPointF(Position), 'Bm.SI.' + GiResourceSuffix + 'Ring', 400);
    end;
  end;
  RequestedMapCenter := nil;
  if ModalTransition <> talk_transition_none then
  begin
    ExistingAnimation := GetByName('CaptainA') as TgaiGI;
    ExistingAnimation.RestartPlayback;
    ModalTransition := talk_transition_none;
    MinimapEnabled := True;
    if ReturnedFromTrade then
    begin
      DialogText := TalkShip.LookupTalkText('Talk.Trade.AfterTrade');
      BuildStandardChoices(True);
      RestartTextPresentation;
    end;
    ReturnedFromTrade := False;
  end
  else
  begin
    MapDragging := False;
    if GetPlayer.InNormalSpace then
    begin
      SpaceProcess.BindMinimap(GetByName('MapPanel'));
      GetByName('MapPanel').SetActive(True);
      SpaceProcess.Space.ScrollChangedCallback := MinimapScrolled;
    end
    else
    begin
      MapControl := GetByName('MapPanel');
      MapControl.LeftButtonDownCallback := nil;
      MapControl.RightButtonDownCallback := nil;
      MapControl.MouseEnterCallback := nil;
      MapControl.MouseMoveCallback := nil;
      MapControl.SetActive(False);
    end;
    CurrentMapCenter := nil;
    if not MusicInSpaceEnabled then MusicManager.RequestFadeOut;
    (GetByName('TalkText') as TLabelGI).Text := '';
    if TalkShip <> nil then
      (GetByName('TalkShip') as TLabelGI).Text := FormatText1(LocalizedText('Talk.ShipSay'), '', '<Name>', TalkShip.GetFullName(#13#10))
    else if TalkPlanet <> nil then
      (GetByName('TalkShip') as TLabelGI).Text := FormatText1(LocalizedText('Talk.PlanetSay'), '', '<Name>', TalkPlanet.GetFullName(#13#10))
    else (GetByName('TalkShip') as TLabelGI).Text := '';
    if (TalkShip <> nil) and (TalkShip.TypeId = ship_ranger) then
      (GetByName('TalkShipChar') as TLabelGI).Text := (TalkShip as TRanger).GetCharacterName
    else if (TalkShip <> nil) and (TalkShip is TRuins) then
      (GetByName('TalkShipChar') as TLabelGI).Text := LocalizedText('ShipType.TypeName.Ruins')
    else if TalkShip <> nil then
      (GetByName('TalkShipChar') as TLabelGI).Text := TalkShip.GetLocalizedTypeName
    else if TalkPlanet <> nil then
      (GetByName('TalkShipChar') as TLabelGI).Text := PlanetEconomyInfo[TalkPlanet.Economy].DisplayName
    else (GetByName('TalkShipChar') as TLabelGI).Text := '';
    Portrait := GetByName('CaptainI') as TImageGI;
    if TalkShip <> nil then Portrait.SetImagePath('GI,' + TalkShip.GetCaptainPortraitResourceBase + 'i')
    else if TalkPlanet <> nil then Portrait.SetImagePath('GI,' + TalkPlanet.GetGovernmentPortraitGraph + 'i')
    else RaiseWideMessage('talk portrait');
    Portrait.SetImageKindX(image_x_center);
    Portrait.SetImageKindY(image_y_center);
    Portrait.SetActive(True);
    Animation := GetByName('CaptainA') as TgaiGI;
    Animation.FirstFrameOnly := not AnimCaptain;
    if TalkShip <> nil then Animation.SetImagePath(TalkShip.GetCaptainPortraitResourceBase + 'a')
    else if TalkPlanet <> nil then Animation.SetImagePath(TalkPlanet.GetGovernmentPortraitGraph + 'a')
    else RaiseWideMessage('talk portrait');
    Animation.SequenceIndex := 0;
    Animation.UpdateAutoGeometry;
    Animation.SetImageKindX(image_x_center);
    Animation.SetImageKindY(image_y_center);
    Animation.SetActive(True);
    Animation.RestartPlayback;
    TextLabel := GetByName('TalkText') as TLabelGI;
    if FontDialog = 0 then TextLabel.SetFontName(NormalFontName)
    else if FontDialog = 1 then TextLabel.SetFontName(SmoothBigFontName)
    else if FontDialog = 2 then TextLabel.SetFontName(SmoothHugeFontName)
    else if FontDialog >= 3 then TextLabel.SetFontName(SmoothIntroFontName);
    CodeMsgOut(False);
    RestartTextPresentation;
    Choices := GetByName('TalkPA') as TPanelScrollBarGI;
    Choices.SetVerticalScrollbarEnabled(False);
    SlideProgress := 0;
    SlideTimer := ScheduleCallbackTimer(30, 30, AdvanceSlide);
    UpdateSlidePosition;
    MinimapEnabled := True;
    ModalTransition := talk_transition_none;
    ReturnedFromTrade := False;
  end;
end;
{ @end $5DA920 }

{ @routine $5DB584 TfTalk_OnClose }
procedure TfTalk.OnClose;
var
  I, Count: Integer;
  Ship: TShip;
  Star: TStar;
begin
  if AuxRenderBuffer <> nil then AuxRenderBuffer.Clear;
  MinimapEnabled := False;
  ClearDialogEffects;
  if MapSelectionTimer <> 0 then
  begin
    CancelCallbackTimer(MapSelectionTimer);
    MapSelectionTimer := 0;
  end;
  if TextPresentationTimer <> 0 then
  begin
    CancelCallbackTimer(TextPresentationTimer);
    TextPresentationTimer := 0;
  end;
  if MinimapRefreshTimer <> 0 then
  begin
    CancelCallbackTimer(MinimapRefreshTimer);
    MinimapRefreshTimer := 0;
  end;
  if SlideTimer <> 0 then
  begin
    CancelCallbackTimer(SlideTimer);
    SlideTimer := 0;
  end;
  if ModalTransition <> talk_transition_none then Exit;
  RequestedMapCenter := nil;
  ClearChoices(False);
  Count := GetPlayer.ProgramCounts[program_intercom];
  if (TalkShip <> nil) and (TalkShip.TypeId = ship_dominator) and (Count > 0) and GetPlayer.CanResolveObjectWithScanner(TalkShip) then
  begin
    Dec(Count);
    GetPlayer.ProgramCounts[program_intercom] := Count;
    SysUtils.Sleep(1);
    if (GetPlayer.ProgramCounts[program_intercom] <> Count) and not GR_Main.CCInterface.GetTamperDetected then
      GR_Main.CCInterface.SetTamperDetected(True);
  end;
  if (GetPlayer <> nil) and (TalkShip <> nil) and not TalkScripted then GetPlayer.ScriptItemsAct(event_player_talked_with_ship, TalkShip, nil, 0);
  TalkShip := nil;
  TalkPlanet := nil;
  if not TalkScripted and not SkipShipScriptAdvance then
  begin
    I := 0;
    Star := GetPlayer.CurrentStar;
    while I < Star.Ships.Count do
    begin
      Ship := Star.Ships[I];
      if Ship = KellerShip then
      begin
        Inc(I);
        Continue;
      end;
      if Ship = BlazerShip then
      begin
        Inc(I);
        Continue;
      end;
      if Ship.ScriptShip <> nil then Ship.ScriptNextDay;
      Inc(I);
    end;
  end;
  TalkDialogActive := False;
end;
{ @end $5DB584 }

{ @routine $5DB760 TfTalk_RememberChoiceScroll }
procedure TfTalk.RememberChoiceScroll;
begin
  SavedChoiceScroll := (GetByName('TalkPA') as TPanelScrollBarGI).VerticalScrollBar.Position;
end;
{ @end $5DB760 }

{ @routine $5DB7A4 TfTalk_EnableCloseButton }
procedure TfTalk.EnableCloseButton;
var
  Button: TGraphButtonGI;
begin
  Button := GetByName('Close') as TGraphButtonGI;
  Button.SetDisabled(False);
end;
{ @end $5DB7A4 }

{ @routine $5DB7D8 TfTalk_CloseClicked }
procedure TfTalk.CloseClicked(Sender: TObjectGI);
begin
  FastExit(0);
end;
{ @end $5DB7D8 }

{ @routine $5DB7E0 TfTalk_ClearChoices }
procedure TfTalk.ClearChoices(AllowClose: Boolean);
var
  Child, Panel: TObjectGI;
begin
  (GetByName('Close') as TGraphButtonGI).SetDisabled(not AllowClose);
  ChoiceHeight := 0;
  Panel := GetByName('TalkPA');
  Child := Panel.FirstChild;
  while Child <> nil do
  begin
    TObject(Child.UserValue).Free;
    Child := Child.NextSibling;
  end;
  Panel.FreeOwnedChildren;
  Panel.Invalidate;
end;
{ @end $5DB7E0 }

{ @routine $5DB870 TfTalk_AddChoice }
procedure TfTalk.AddChoice(CaptionText: WideString; Value: Cardinal; Callback: TDialogChoiceEventGI; ExtraValue: Integer);
var Panel: TPanelScrollBarGI; Choice: TfTalkA; I: Integer; ExitCallback: TDialogChoiceEventGI; Row: TPanelGI;
  Highlight: TImageGI; BlockMode: Byte;
begin
  BlockMode := 0;
  if ScriptDialogBlocks <> nil then
    for I := 0 to ScriptDialogBlocks.Count - 1 do
      if FindTextOffsetW(CaptionText, PScriptDialogBlock(ScriptDialogBlocks[I]).Text) >= 0 then
        BlockMode := Max(BlockMode, PScriptDialogBlock(ScriptDialogBlocks[I]).Mode);
  if BlockMode >= 2 then Exit;
  ExitCallback := FastExit;
  if @Callback = @ExitCallback then EnableCloseButton;
  Panel := GetByName('TalkPA') as TPanelScrollBarGI;
  I := 0;
  while I < Length(CaptionText) do
  begin
    if (CaptionText[I + 1] <> '-') and (CaptionText[I + 1] <> ' ') then Break;
    Inc(I);
  end;
  if I > 0 then CaptionText := Copy(CaptionText, I + 1, Length(CaptionText) - I);
  Choice := TfTalkA.Create;
  Choice.Callback := Callback;
  Choice.Value := Value;
  Choice.ExtraValue := ExtraValue;
  if BlockMode > 0 then Choice.Callback := nil;
  Row := TPanelGI.Create(Panel);
  Row.UserValue := Integer(Choice);
  Row.SetPosition(Point(0, ChoiceHeight));
  Row.ObjectSize := Point(Panel.ClientSize.X, 20);
  Row.SetPositionModeW(True);
  Row.MouseEnterCallback := ChoiceMouseEnter;
  Row.MouseLeaveCallback := ChoiceMouseLeave;
  Row.LeftButtonDownCallback := ChoiceMouseDown;
  Row.LeftButtonUpCallback := ChoiceMouseUp;
  Highlight := TImageGI.Create(Row);
  Highlight.SetDepth(3);
  Highlight.SetPosition(Point(0, 0));
  Highlight.ObjectSize := Point(Panel.ClientSize.X, 20);
  Highlight.SetImagePath('GI,Bm.FormGov2.' + GiResourceSuffix + 'Line');
  Highlight.SetImageKindX(image_x_tile_left);
  Highlight.SetImageKindY(image_y_tile_top);
  Highlight.SetActive(False);
  with TLabelGI.Create(Row) do
  begin
    if FontDialog = 0 then SetFontName(NormalFontName)
    else if FontDialog = 1 then SetFontName(SmoothBigFontName)
    else if FontDialog = 2 then SetFontName(SmoothHugeFontName)
    else if FontDialog >= 3 then SetFontName(SmoothIntroFontName);
    ObjectSize := Point(Panel.ClientSize.X - GiScalePixels(20), 20);
    SetPosition(Point(GiScalePixels(10), 0));
    SetWordWrapEnabled(True);
    SetTextAlignX(text_x_left);
    SetTextAlignY(text_y_fit_height);
    if not Assigned(Callback) then CaptionText := RemoveTextTagsW(CaptionText);
    Text := '<Object=0,20,14,0>' + ReplaceAllWideString(CaptionText, TextHighlightColorTag, DialogHighlightColorTag);
    SetTextColor(CurrentPixelFormat.PackRgbBytes(0, 0, 0));
    if not Assigned(Choice.Callback) then SetTextColor(CurrentPixelFormat.PackRgbBytes(127, 127, 127));
    CreateEmbeddedControl := CreateDialogObject;
    SetTextAlignY(text_y_font_center);
    Row.ObjectSize := Point(Row.ClientSize.X, ClientSize.Y + 2 * GiScalePixelsEx(2, 1));
    ObjectSize := Point(ClientSize.X, Row.ClientSize.Y);
    Highlight.ObjectSize := Row.ClientSize;
    Inc(ChoiceHeight, ClientSize.Y);
  end;
end;
{ @end $5DB870 }

{ @routine $5DBDF0 TfTalk_CreateDialogObject }
function TfTalk.CreateDialogObject(LabelControl: TLabelGI; Item: PFontObjectEC): TObjectGI;
var
  Image: TImageGI;
  Button: TGraphButtonGI;
begin
  if Item.ObjectId = 0 then
  begin
    Result := TImageGI.Create(LabelControl);
    Image := Result as TImageGI;
    Image.SetImagePath('GI,Bm.FormGov2.' + GiResourceSuffix + 'Answer');
    Image.SetImageKindX(image_x_left);
  end
  else
  begin
    Result := TGraphButtonGI.Create(LabelControl);
    Button := Result as TGraphButtonGI;
    Button.UserValue := Item.ObjectId;
    Button.SetImageNormalPath('GI,Bm.FormTalk2.' + GiResourceSuffix + 'Center2N');
    Button.SetImageNormalActivePath('GI,Bm.FormTalk2.' + GiResourceSuffix + 'Center2A');
    Button.SetImageDownPath('GI,Bm.FormTalk2.' + GiResourceSuffix + 'Center2D');
    Button.EnterSound := 'Sound.ButtonEnter';
    Button.LeaveSound := 'Sound.ButtonLeave';
    Button.ClickSound := 'Sound.ButtonClick';
    Button.NormalOffset := Point(3, 0);
    Button.NormalActiveOffset := Point(3, 0);
    Button.DownOffset := Point(3, 0);
    Button.MouseBlocking := True;
    Button.SetSize(Button.GetMaxStateImageSize);
    Button.HitKind := button_hit_bounds;
    Button.UpdateStateImagePlacement;
    Button.UpdateStateVisuals;
    Button.UpCallback := CenterEmbeddedObject;
  end;
end;
{ @end $5DBDF0 }

{ @routine $5DC14C TfTalk_CenterEmbeddedObject }
procedure TfTalk.CenterEmbeddedObject(Sender: TObjectGI);
begin
  if (TextPresentationTimer <> 0) or (SlideTimer <> 0) then Exit;
  RequestedMapCenter := TObject(Sender.UserValue);
  RequestedMapHover := nil;
  CurrentMapCenter := nil;
  ApplyMapSelection(0, 0);
end;
{ @end $5DC14C }

{ @routine $5DC184 TfTalk_CenterShipClicked }
procedure TfTalk.CenterShipClicked(Sender: TObjectGI);
begin
  if (TextPresentationTimer <> 0) or (SlideTimer <> 0) then Exit;
  if GetByName('CenterPlayer') = Sender then RequestedMapCenter := GetPlayer
  else if TalkPlanet <> nil then RequestedMapCenter := TalkShip
  else RequestedMapCenter := TalkShip; // Both native branches use TalkShip, including planet conversations.
  RequestedMapHover := nil;
  CurrentMapCenter := nil;
  ApplyMapSelection(0, 0);
end;
{ @end $5DC184 }

{ @routine $5DC220 TfTalk_MainPanelMouseMove }
procedure TfTalk.MainPanelMouseMove(Sender: TObjectGI; KeyState: Cardinal; Point: TPoint);
var
  Child: TObjectGI;
begin
  if GetPlayer.InHyperspace or (TextPresentationTimer <> 0) or (SlideTimer <> 0) then Exit;
  if MapDragging then
  begin
    RequestedMapCenter := nil;
    CurrentMapCenter := nil;
    RequestedMapHover := nil;
    CurrentMapHover := nil;
    StarMapScreen.ShowObjectInfo(nil);
    StarMapScreen.ShowFilmObjectInfo(nil, 0);
    StarMapScreen.SetMapCenter(Classes.Point(StarMapScreen.GetMapCenter.X + MapDragPoint.X - Point.X,
      StarMapScreen.GetMapCenter.Y + MapDragPoint.Y - Point.Y));
    MapDragPoint := Point;
  end
  else if (GetByName('ImageBG') as TImageGI).HitTestPixel(Point) or
    (GetByName('ImageBGB') as TImageGI).HitTestPixel(Point) or
    (GetByName('CaptainI') as TImageGI).ContainsPoint(Point) then
  begin
    RequestedMapHover := nil;
    if MapSelectionTimer = 0 then MapSelectionTimer := ScheduleCallbackTimer(100, 100, ApplyMapSelection);
  end
  else
  begin
    Child := MainPanel.FirstChild;
    while Child <> nil do
    begin
      if Child.UserValue = 102 then Exit;
      Child := Child.NextSibling;
    end;
    StarMapScreen.CursorControl.SetPosition(GetCursorPoint);
    RequestedMapCenter := nil;
    if TalkScripted then RequestedMapHover := StarMapScreen.FindFilmObjectAtCursor(CurrentFilmObjectId)
    else RequestedMapHover := StarMapScreen.FindObjectAtCursor;
    if MapSelectionTimer = 0 then MapSelectionTimer := ScheduleCallbackTimer(100, 100, ApplyMapSelection);
  end;
end;
{ @end $5DC220 }

{ @routine $5DC4A4 TfTalk_MainPanelMouseDown }
procedure TfTalk.MainPanelMouseDown(Sender: TObjectGI; KeyState: Cardinal; Point: TPoint);
begin
  if not GetPlayer.InHyperspace and (TextPresentationTimer = 0) and (SlideTimer = 0) then
    if not (GetByName('ImageBG') as TImageGI).HitTestPixel(Point) and
      not (GetByName('ImageBGB') as TImageGI).HitTestPixel(Point) and
      not (GetByName('CaptainI') as TImageGI).ContainsPoint(Point) then
    begin
      MapDragging := True;
      MapDragPoint := Point;
      if not IsCursorImageSelected('Scroll') then SetCursorByName('Scroll');
    end;
end;
{ @end $5DC4A4 }

{ @routine $5DC5E4 TfTalk_MainPanelMouseUp }
procedure TfTalk.MainPanelMouseUp(Sender: TObjectGI; KeyState: Cardinal; Point: TPoint);
begin
  if not GetPlayer.InHyperspace then
  begin
    MapDragging := False;
    if not IsCursorImageSelected('Main') then SetCursorByName('Main');
    PostMouseMoveMessage;
  end;
end;
{ @end $5DC5E4 }

{ @routine $5DC648 TfTalk_ProcessMouseWheel }
procedure TfTalk.ProcessMouseWheel(KeyState: Cardinal; Point: TPoint; Delta: Integer);
var
  Panel: TPanelScrollBarGI;
begin
  Panel := GetByName('TextScroll') as TPanelScrollBarGI;
  if not Panel.ContainsPoint(Point) then Panel := GetByName('TalkPA') as TPanelScrollBarGI;
  if Delta = WHEEL_DELTA then Panel.VerticalScrollBar.SetPosition(Panel.VerticalScrollBar.Position - Panel.VerticalScrollBar.SmallChange)
  else if Delta = -WHEEL_DELTA then Panel.VerticalScrollBar.SetPosition(Panel.VerticalScrollBar.Position + Panel.VerticalScrollBar.SmallChange);
end;
{ @end $5DC648 }

{ @routine $5DC710 TfTalk_ChoiceMouseEnter }
procedure TfTalk.ChoiceMouseEnter(Sender: TObjectGI);
begin
  Sender.FirstChild.SetActive(True);
end;
{ @end $5DC710 }

{ @routine $5DC71C TfTalk_ChoiceMouseLeave }
procedure TfTalk.ChoiceMouseLeave(Sender: TObjectGI);
begin
  Sender.FirstChild.SetActive(False);
end;
{ @end $5DC71C }

{ @routine $5DC728 TfTalk_ChoiceMouseDown }
procedure TfTalk.ChoiceMouseDown(Sender: TObjectGI; KeyState: Cardinal; Point: TPoint);
begin
  if (Sender.FirstChild <> nil) and (Sender.FirstChild.NextSibling <> nil) and
    (Sender.FirstChild.NextSibling.FirstChild <> nil) and (Sender.FirstChild.NextSibling.FirstChild.FirstChild <> nil) then
    Sender.FirstChild.NextSibling.FirstChild.FirstChild.SetPosition(Classes.Point(2, 0));
  ChoiceMousePressed := True;
end;
{ @end $5DC728 }

{ @routine $5DC794 TfTalk_ChoiceMouseUp }
procedure TfTalk.ChoiceMouseUp(Sender: TObjectGI; KeyState: Cardinal; Point: TPoint);
var
  Choice: TfTalkA;
begin
  if (Sender.FirstChild <> nil) and (Sender.FirstChild.NextSibling <> nil) and
    (Sender.FirstChild.NextSibling.FirstChild <> nil) and (Sender.FirstChild.NextSibling.FirstChild.FirstChild <> nil) then
    Sender.FirstChild.NextSibling.FirstChild.FirstChild.SetPosition(Classes.Point(0, 0));
  if Sender.IsOccludedAtPoint(Point) or not ChoiceMousePressed then Exit;
  ChoiceMousePressed := False;
  Choice := TfTalkA(Sender.UserValue);
  if Assigned(Choice.Callback) then Choice.Callback(Choice.Value)
  else if Assigned(Choice.FallbackCallback) then Choice.FallbackCallback(Choice.FallbackText)
  else Exit;
  RestartTextPresentation;
  BreakUiMessage;
end;
{ @end $5DC794 }

{ @routine $5DC850 TfTalk_RestartTextPresentation }
procedure TfTalk.RestartTextPresentation;
begin
  (GetByName('TalkPA') as TPanelScrollBarGI).SetActive(False);
  PresentedTextLength := 0;
  if TextPresentationTimer <> 0 then
  begin
    CancelCallbackTimer(TextPresentationTimer);
    TextPresentationTimer := 0;
  end;
  TextPresentationTimer := ScheduleCallbackTimer(10, 10, AdvanceTextPresentation);
end;
{ @end $5DC850 }

{ @routine $5DC8CC TfTalk_AdvanceTextPresentation }
procedure TfTalk.AdvanceTextPresentation(Timer: TCallbackTimerIdGI; UserData: Cardinal);
var Choices, TextPanel: TPanelScrollBarGI;
begin
  if PresentedTextLength >= Length(DialogText) then
  begin
    Choices := GetByName('TalkPA') as TPanelScrollBarGI;
    Choices.SetActive(True);
    Choices.VerticalScrollBar.SetSmallChange((GetByName('TalkText') as TLabelGI).GetLineHeight);
    Choices.VerticalScrollBar.SetLargeChange(Choices.ClientSize.Y);
    Choices.VerticalScrollBar.SetPageSize(Choices.ClientSize.Y);
    Choices.SetScrollOffset(Point(0, 0));
    Choices.SetVerticalScrollbarEnabled(ChoiceHeight > Choices.ClientSize.Y);
    Choices.VerticalScrollBar.SetDepth(4);
    Choices.SetDragScrollingEnabled(Choices.IsVerticalScrollbarEnabled);
    Choices.UpdateScrollRanges;
    if TextPresentationTimer <> 0 then
    begin
      CancelCallbackTimer(TextPresentationTimer);
      TextPresentationTimer := 0;
    end;
    if SavedChoiceScroll >= 0 then Choices.VerticalScrollBar.SetPosition(SavedChoiceScroll);
    SavedChoiceScroll := -1;
    PostMouseMoveMessage;
  end
  else
  begin
    PresentedTextLength := Length(DialogText);
    DialogText := ReplaceAllWideString(DialogText, TextHighlightColorTag, DialogHighlightColorTag);
    (GetByName('TalkText') as TLabelGI).Text := DialogText;
    TextPanel := GetByName('TextScroll') as TPanelScrollBarGI;
    TextPanel.SetScrollOffset(Point(0, 0));
    TextPanel.UpdateScrollRanges;
    TextPanel.VerticalScrollBar.SetActive((TextPanel.FindByNameRecursive('TalkText') as TLabelGI).ClientSize.Y > TextPanel.ClientSize.Y);
    TextPanel.VerticalScrollBar.SetSmallChange((TextPanel.FindByNameRecursive('TalkText') as TLabelGI).GetLineHeight);
    TextPanel.VerticalScrollBar.SetLargeChange(TextPanel.ClientSize.Y);
    TextPanel.VerticalScrollBar.SetPageSize(TextPanel.ClientSize.Y);
    (GetByName('UserMsgAdd') as TGraphButtonGI).SetDisabled(False);
  end;
end;
{ @end $5DC8CC }

{ @routine $5DCC00 TfTalk_AddDialogEffect }
procedure TfTalk.AddDialogEffect(Position: TPointF; ImagePath: WideString; DelayMs: Integer);
var
  Animation: TgaiGI;
begin
  Animation := TgaiGI.Create(MainPanel);
  Animation.SetDepth(7);
  Animation.SetPosition(TruncatePointF(Position));
  Animation.SetPositionModeW(True);
  Animation.SetImagePath(ImagePath);
  Animation.SetSize(Animation.GetContentSize);
  Animation.SetOrigin(HalfPoint(Animation.ClientSize));
  Animation.UserValue := 102;
  Animation.SequenceIndex := 0;
  Animation.UpdateAutoGeometry;
  if DelayMs >= 0 then Animation.SetFrameDelay(0, DelayMs);
  Animation.CycleCompleteCallback := DialogEffectComplete;
  Animation.RestartPlayback;
end;
{ @end $5DCC00 }

{ @routine $5DCD0C TfTalk_ClearDialogEffects }
procedure TfTalk.ClearDialogEffects;
var
  Child, Next: TObjectGI;
begin
  Child := MainPanel.FirstChild;
  while Child <> nil do
  begin
    Next := Child;
    Child := Child.NextSibling;
    if Next.UserValue = 102 then
    begin
      Next.SetActive(False);
      Next.Free;
    end;
  end;
end;
{ @end $5DCD0C }

{ @routine $5DCD40 TfTalk_DialogEffectComplete }
procedure TfTalk.DialogEffectComplete(Sender: TObjectGI);
begin
  Sender.SetActive(False);
  Sender.Free;
  PostMouseMoveMessage;
end;
{ @end $5DCD40 }

{ @routine $5DCD5C TfTalk_ProcessCallbackTimers }
procedure TfTalk.ProcessCallbackTimers;
begin
  inherited ProcessCallbackTimers;
  if (ParentLoop <> nil) and (ParentLoop.ExitCode <> 0) and (ExitCode = 0) then RequestClose(2);
end;
{ @end $5DCD5C }

{ @routine $5DCD88 TfTalk_ApplyMapSelection }
procedure TfTalk.ApplyMapSelection(Timer: TCallbackTimerIdGI; UserData: Cardinal);
var
  Previous: TObject;
begin
  if RequestedMapCenter <> nil then
  begin
    Previous := CurrentMapCenter;
    CurrentMapCenter := RequestedMapCenter;
    if CurrentMapCenter = nil then CurrentMapCenter := TalkShip;
    if CurrentMapCenter = nil then CurrentMapCenter := TalkPlanet;
    if (CurrentMapCenter <> nil) and (CurrentMapCenter is TShip) then
      StarMapScreen.CenterMapForTalk((CurrentMapCenter as TShip).Position)
    else if (CurrentMapCenter <> nil) and (CurrentMapCenter is TPlanet) then
      StarMapScreen.CenterMapForTalk((CurrentMapCenter as TPlanet).GetPosition)
    else if (CurrentMapCenter <> nil) and (CurrentMapCenter is TItem) then
      StarMapScreen.CenterMapForTalk((CurrentMapCenter as TItem).Position);
    StarMapScreen.ShowObjectInfo(nil);
    StarMapScreen.ShowFilmObjectInfo(nil, 0);
    if MapSelectionTimer <> 0 then
    begin
      CancelCallbackTimer(MapSelectionTimer);
      MapSelectionTimer := 0;
    end;
    if Previous <> CurrentMapCenter then
    begin
      ModalTransition := talk_transition_reopen;
      RequestedScreenId := TalkReturnScreenId;
      if TalkScripted then StarMapScreen.ResumeMode := map_resume_wait_for_turn;
      RequestClose(1);
    end;
  end
  else
  begin
    Previous := CurrentMapHover;
    CurrentMapHover := RequestedMapHover;
    if CurrentMapHover is TObjectSE then
    begin
      StarMapScreen.ShowObjectInfo(nil);
      StarMapScreen.ShowFilmObjectInfo(CurrentMapHover as TObjectSE, CurrentFilmObjectId);
    end
    else
    begin
      StarMapScreen.ShowFilmObjectInfo(nil, 0);
      StarMapScreen.ShowObjectInfo(CurrentMapHover);
    end;
    if MapSelectionTimer <> 0 then
    begin
      CancelCallbackTimer(MapSelectionTimer);
      MapSelectionTimer := 0;
    end;
    if Previous <> CurrentMapHover then
    begin
      ModalTransition := talk_transition_reopen;
      RequestedScreenId := TalkReturnScreenId;
      if TalkScripted then StarMapScreen.ResumeMode := map_resume_wait_for_turn;
      RequestClose(1);
    end;
  end;
end;
{ @end $5DCD88 }

{ @routine $5DCFEC TfTalk_AddMessageClicked }
procedure TfTalk.AddMessageClicked(Sender: TObjectGI);
var
  Text: WideString;
begin
  Text := (GetByName('TalkText') as TLabelGI).Text;
  Text := ReplaceAllWideString(Text, DialogHighlightColorTag, TextHighlightColorTag);
  Text := RemoveMatchingTextTagsW(Text, 'object', 'OBJECT');
  (GetByName('UserMsgAdd') as TGraphButtonGI).SetDisabled(True);
  SoundManager.PlaySound('Sound.UserMsgAdd');
  AddOrUpdatePlayerBubble(message_user_note, Galaxy.CurrentTurn, Text, '');
  if not GetPlayer.InHyperspace then ReturnToMap(0);
end;
{ @end $5DCFEC }

{ @routine $5DD1C4 TfTalk_MinimapScrolled }
procedure TfTalk.MinimapScrolled;
begin
  if MinimapEnabled and (ModalTransition = talk_transition_none) and GetPlayer.InNormalSpace then
  begin
    SpaceProcess.Space.DrawMinimap;
    GetByName('MapPanel').Invalidate;
    if MinimapRefreshTimer = 0 then MinimapRefreshTimer := ScheduleCallbackTimer(1, 1, FlushMinimapRefresh);
  end;
end;
{ @end $5DD1C4 }

{ @routine $5DD24C TfTalk_FlushMinimapRefresh }
procedure TfTalk.FlushMinimapRefresh(Timer: TCallbackTimerIdGI; UserData: Cardinal);
begin
  if (TextPresentationTimer = 0) and (SlideTimer = 0) then
  begin
    if MinimapRefreshTimer <> 0 then
    begin
      CancelCallbackTimer(MinimapRefreshTimer);
      MinimapRefreshTimer := 0;
    end;
    ModalTransition := talk_transition_reopen;
    RequestedScreenId := TalkReturnScreenId;
    if TalkScripted then StarMapScreen.ResumeMode := map_resume_wait_for_turn;
    RequestClose(1);
  end;
end;
{ @end $5DD24C }

{ @routine $5DD2BC TfTalk_AdvanceSlide }
procedure TfTalk.AdvanceSlide(Timer: TCallbackTimerIdGI; UserData: Cardinal);
begin
  SlideProgress := SlideProgress + 0.05;
  if SlideProgress >= 1 then
  begin
    SlideProgress := 1;
    if SlideTimer <> 0 then
    begin
      CancelCallbackTimer(SlideTimer);
      SlideTimer := 0;
    end;
  end;
  UpdateSlidePosition;
end;
{ @end $5DD2BC }

{ @routine $5DD324 TfTalk_UpdateSlidePosition }
procedure TfTalk.UpdateSlidePosition;
var
  T: Single;
  I, J: Integer;
begin
  if SlideProgress < 0 then SlideProgress := 0
  else if SlideProgress > 1 then SlideProgress := 1;
  I := Trunc(15 * SlideProgress);
  J := I + 1;
  if J > 15 then J := 15;
  T := 1 / 15;
  T := (SlideProgress - I * T) / T;
  T := (TalkSlideCurve[J] - TalkSlideCurve[I]) * T + TalkSlideCurve[I];
  DialogPanel.SetPosition(Point(DialogPanelLeft + DialogPanel.ClientSize.X - Round(DialogPanel.ClientSize.X * T),
    DialogPanel.LocalPosition.Y));
end;
{ @end $5DD324 }

{ @routine $5DD414 TfTalk_MainPanelKeyDown }
procedure TfTalk.MainPanelKeyDown(Sender: TObjectGI; Key: Cardinal);
var
  Panel: TPanelScrollBarGI;
begin
  if not IsVirtualKeyDown(VK_CONTROL) and not IsVirtualKeyDown(VK_MENU) then
  begin
    Panel := GetByName('TalkPA') as TPanelScrollBarGI;
    if Key = Ord('C') then CenterShipClicked(GetByName('CenterPlayer'))
    else if (Key = VK_ESCAPE) and not (GetByName('Close') as TGraphButtonGI).Disabled then CloseClicked(nil)
    else if Key = VK_UP then Panel.VerticalScrollBar.SetPosition(Panel.VerticalScrollBar.Position - Panel.VerticalScrollBar.SmallChange)
    else if Key = VK_DOWN then Panel.VerticalScrollBar.SetPosition(Panel.VerticalScrollBar.Position + Panel.VerticalScrollBar.SmallChange)
    else if Key = VK_PRIOR then Panel.VerticalScrollBar.SetPosition(Panel.VerticalScrollBar.Position - Panel.VerticalScrollBar.LargeChange)
    else if Key = VK_NEXT then Panel.VerticalScrollBar.SetPosition(Panel.VerticalScrollBar.Position + Panel.VerticalScrollBar.LargeChange);
  end;
end;
{ @end $5DD414 }

{ @routine $5DD568 TfTalk_SelectMusic }
procedure TfTalk.SelectMusic;
begin
  if not MusicInSpaceEnabled then
  begin
    MusicManager.RequestFadeOut;
    Exit;
  end;
  if (GetPlayer <> nil) and (GetPlayer.GetHull.CapitalShip = 1) and (RandomIntRange(0, 100) < 20) then
  begin
    StarMapScreen.BattleMusicSelected := True;
    MusicManager.PlayCategory('Destroyer');
  end
  else
  begin
    StarMapScreen.BattleMusicSelected := False;
    MusicManager.PlayCategory('StarMap');
  end;
end;
{ @end $5DD568 }

{ @routine $5DD618 RunTalk }
function RunTalk(ParentLoop: TMessageLoopGI): Boolean;
var
  OtherShip: TShip;
  State: TCursorStateGI;
begin
  ParentLoop.RootUiObject.OnModalSuspend;
  ParentLoop.CaptureCursorState(@State);
  ParentLoop.ShowCursor := False;
  ParentLoop.DrawQueuedUpdateRects;
  TalkScreen.ParentLoop := ParentLoop;
  ParentLoop.ChildLoop := TalkScreen;
  OtherShip := TalkShip;
  if GetPlayer <> nil then GetPlayer.ScriptItemsAct(event_enter_form, OtherShip, nil, 0);
  if OtherShip <> nil then OtherShip.ScriptItemsAct(event_enter_form, nil, nil, 0);
  if TalkScreen.Run = 1 then
  begin
    Result := True;
    if GetPlayer <> nil then GetPlayer.ScriptItemsAct(event_leave_form, OtherShip, nil, 0);
    if OtherShip <> nil then OtherShip.ScriptItemsAct(event_leave_form, nil, nil, 0);
  end
  else Result := False;
  TalkScreen.ParentLoop := nil;
  ParentLoop.ChildLoop := nil;
  ParentLoop.InvalidateViewport;
  ParentLoop.RestoreCursorState(@State);
  ParentLoop.UpdateCursorPosition;
  ParentLoop.RootUiObject.OnModalResume;
end;
{ @end $5DD618 }

{ @routine $5DD74C TfTalk_BuildStandardChoices }
procedure TfTalk.BuildStandardChoices(KeepGreeting: Boolean);
var
  Binding: TScriptShip;
  Script: TScript;
  Text, Mode: WideString;
  I, J, Selected, Priority, PartCount: Integer;
  Swapped: Pointer;
  ReplacedGreeting: Boolean;
begin
  ClearScriptDialogRules;
  ClearChoices(False);
  if (CurrentScript <> nil) and (ScriptDialogIndex >= 0) then
  begin
    SkipShipScriptAdvance := True;
    CurrentScript.PublishCurrentShip(TalkShip);
    CurrentScript.CallDialogMessage(ScriptDialogIndex);
    Exit;
  end;
  if SkipShipScriptAdvance and (TalkShip.ScriptShip <> nil) then
  begin
    Binding := TScriptShip(TalkShip.ScriptShip);
    Binding.Script.PublishShipContext(Binding);
    Binding.Script.CallDialog(Binding.Script.CurrentDialog);
    if ScriptDialogIndex >= 0 then
    begin
      Binding.Script.CallDialogMessage(ScriptDialogIndex);
      Exit;
    end;
  end;
  for I := 0 to Galaxy.Scripts.Count - 1 do
  begin
    Script := Galaxy.Scripts[I];
    Script.RunDialogCode;
  end;
  if ScriptDialogOverrides.Count > 0 then
  begin
    Selected := 0;
    Priority := PScriptDialogOverride(ScriptDialogOverrides[0]).Priority;
    for I := 0 to ScriptDialogOverrides.Count - 1 do
      if PScriptDialogOverride(ScriptDialogOverrides[I]).Priority > Priority then
      begin
        Selected := I;
        Priority := PScriptDialogOverride(ScriptDialogOverrides[I]).Priority;
      end;
    Script := PScriptDialogOverride(ScriptDialogOverrides[Selected]).Script;
    Script.InitCode.LocalVar.GetVar('GAnswerData').SetDword(PScriptDialogOverride(ScriptDialogOverrides[Selected]).AnswerData);
    Text := PScriptDialogOverride(ScriptDialogOverrides[Selected]).DialogName;
    if Text <> '' then
    begin
      Script.PublishCurrentShip(TalkShip);
      Script.CallDialogByVariable(Text);
      if ScriptDialogIndex < 0 then
        AppendLogLineThreadSafe(AnsiString(Script.ScriptFileName + ' has overriden dialog with ' + Text + ' but it failed to start'));
    end;
    if ScriptDialogIndex < 0 then BuildBuiltinChoices
    else
    begin
      SkipShipScriptAdvance := True;
      StartScriptMessage(Script);
    end;
  end
  else
  begin
    Selected := -1;
    Priority := 0;
    for I := 0 to ScriptDialogInjections.Count - 1 do
      if PScriptDialogInjection(ScriptDialogInjections[I]).ReplaceGreeting then
        if (Selected < 0) or (PScriptDialogInjection(ScriptDialogInjections[I]).Priority > Priority) then
        begin
          Priority := PScriptDialogInjection(ScriptDialogInjections[I]).Priority;
          Selected := I;
        end;
    if Selected >= 0 then
    begin
      ReplacedGreeting := True;
      DialogText := PScriptDialogInjection(ScriptDialogInjections[Selected]).Text;
    end
    else ReplacedGreeting := False;
    for I := 1 to ScriptDialogInjections.Count - 1 do
      for J := ScriptDialogInjections.Count - 1 downto I do
        if PScriptDialogInjection(ScriptDialogInjections[J]).Priority > PScriptDialogInjection(ScriptDialogInjections[J - 1]).Priority then
        begin
          Swapped := ScriptDialogInjections[J];
          ScriptDialogInjections[J] := ScriptDialogInjections[J - 1];
          ScriptDialogInjections[J - 1] := Swapped;
        end;
    for I := 0 to ScriptDialogInjections.Count - 1 do
    begin
      if not PScriptDialogInjection(ScriptDialogInjections[I]).ReplaceGreeting then
      begin
        Text := PScriptDialogInjection(ScriptDialogInjections[I]).Text;
        if Text <> '' then
          if not KeepGreeting or ReplacedGreeting then DialogText := DialogText + #13#10 + Text;
      end;
      Text := PScriptDialogInjection(ScriptDialogInjections[I]).Answer;
      if Text <> '' then
      begin
        Mode := '';
        PartCount := CountDelimitedPartsW(Text, '~');
        if PartCount > 1 then
        begin
          Mode := ExtractDelimitedPartW(Text, 0, '~');
          Text := ExtractDelimitedRangeW(Text, 1, PartCount - 1, '~');
        end;
        if Mode = 'block' then AddChoice(Text, 0, ScriptDialogBlockCallback, 0)
        else if Mode = 'snap' then AddChoice(Text, Integer(ScriptDialogInjections[I]), RunInjectedAnswerKeepingScroll, 0)
        else AddChoice(PScriptDialogInjection(ScriptDialogInjections[I]).Answer, Integer(ScriptDialogInjections[I]), RunInjectedAnswer, 0);
      end;
    end;
    BuildBuiltinChoices;
  end;
end;
{ @end $5DD74C }

{ @routine $5DDD84 TfTalk_BuildBuiltinChoices }
procedure TfTalk.BuildBuiltinChoices;
var HasAttackChoice, RecognizesPlayer: Boolean; TargetName: WideString;
  Callback: TDialogChoiceEventGI; ProgramIndex: TProgramIndex; I: Integer;
begin
  RecognizesPlayer := not TalkShip.IsPlayerChameleonEffectiveAgainstSelf;
  if TalkScripted then
  begin
    case TalkType of
      talk_event_demand_money:
        begin
          if GetPlayer.Money >= TalkAmount then
            AddChoice('- ' + GetPlayer.LookupTalkText('Talk.Money.PlayerOk'), 0, AcceptScriptedConversation, 0)
          else AddChoice('- ' + GetPlayer.LookupTalkText('Talk.Money.PlayerNotMoney'), 0, FastExit, 0);
          if GetPlayer.CanEscapePursuer(TalkShip) then
            AddChoice('- ' + GetPlayer.LookupTalkText('Talk.Money.PlayerLongDistance'), 0, FastExit, 0)
          else AddChoice('- ' + GetPlayer.LookupTalkText('Talk.Money.PlayerNo'), 0, FastExit, 0);
        end;
      talk_event_demand_goods:
        begin
          if GetPlayer.HasCargoGoods then
            AddChoice('- ' + GetPlayer.LookupTalkText('Talk.Goods.PlayerOk'), 0, AcceptScriptedConversation, 0)
          else AddChoice('- ' + GetPlayer.LookupTalkText('Talk.Goods.PlayerNotGoods'), 0, FastExit, 0);
          if GetPlayer.CanEscapePursuer(TalkShip) then
            AddChoice('- ' + GetPlayer.LookupTalkText('Talk.Goods.PlayerLongDistance'), 0, FastExit, 0)
          else AddChoice('- ' + GetPlayer.LookupTalkText('Talk.Goods.PlayerNo'), 0, FastExit, 0);
        end;
      talk_event_offer_truce:
        begin
          AddChoice('- ' + GetPlayer.LookupTalkText('Talk.Truce.PlayerOk'), 0, AcceptScriptedConversation, 0);
          AddChoice('- ' + GetPlayer.LookupTalkText('Talk.Truce.PlayerNo'), 0, FastExit, 0);
        end;
      talk_event_attack:
        begin
          AddChoice('- ' + GetPlayer.LookupTalkText('Talk.Attack.PlayerOk'), 0, AcceptScriptedConversation, 0);
          if (TalkShip.EnemyShip <> nil) and ((TalkShip.EnemyShip.RelationToShip(GetPlayer) >= RelationExcellentMin) or
            ((TalkShip.EnemyShip.RelationToShip(GetPlayer) >= RelationGoodMin) and (GetPlayer.GetDominantCareer <> career_pirate))) then
          begin
            if not (TalkShip.EnemyShip is TTranclucator) then
              AddChoice('- ' + GetPlayer.LookupTalkText('Talk.Attack.PlayerWeFriends'), 0, FastExit, 0)
            else if TTranclucator(TalkShip.EnemyShip).OwnerShip = GetPlayer then
              AddChoice('- ' + GetPlayer.LookupTalkText('Talk.Attack.PlayerItsMyTranc'), 0, FastExit, 0)
            else if TTranclucator(TalkShip.EnemyShip).OwnerShip = TalkShip then
              AddChoice('- ' + GetPlayer.LookupTalkText('Talk.Attack.PlayerItsYourTranc'), 0, FastExit, 0)
            else AddChoice('- ' + GetPlayer.LookupTalkText('Talk.Attack.PlayerWeFriendsTranc'), 0, FastExit, 0);
          end
          else if (TalkShip.EnemyShip <> nil) and GetPlayer.AcceptsRansomDemandFrom(TalkShip.EnemyShip) then
            AddChoice('- ' + GetPlayer.LookupTalkText('Talk.Attack.PlayerFear'), 0, FastExit, 0)
          else AddChoice('- ' + GetPlayer.LookupTalkText('Talk.Attack.PlayerHaveBusiness'), 0, FastExit, 0);
        end;
      talk_event_partnership_broken:
        begin
          if TalkShip.TypeId = ship_pirate then
            AddChoice('- ' + GetPlayer.LookupTalkText('Talk.Pirate.AnswerLiderBreak'), 0, FastExit, 0)
          else AddChoice('- ' + GetPlayer.LookupTalkText('Talk.Partner.AnswerLiderBreak'), 0, FastExit, 0);
          AddChoice('- ' + GetPlayer.LookupTalkText('Talk.Exit'), 0, FastExit, 0);
        end;
      talk_event_partnership_expired:
        begin
          if TalkShip.TypeId = ship_pirate then
          begin
            if GetPlayer.GetEffectiveSkillLevel(skill_leadership) > GetPlayer.CountWingmen then
              AddChoice('- ' + GetPlayer.LookupTalkText('Talk.Pirate.AnswerLiderTheEnd'), 0, FastExit, 0)
            else AddChoice('- ' + GetPlayer.LookupTalkText('Talk.Pirate.AnswerLiderTheEndLowLeadership'), 0, FastExit, 0);
          end
          else
          begin
            if GetPlayer.GetEffectiveSkillLevel(skill_leadership) > GetPlayer.CountWingmen then
              AddChoice('- ' + GetPlayer.LookupTalkText('Talk.Partner.AnswerLiderTheEnd'), 0, FastExit, 0)
            else AddChoice('- ' + GetPlayer.LookupTalkText('Talk.Partner.AnswerLiderTheEndLowLeadership'), 0, FastExit, 0);
          end;
          AddChoice('- ' + GetPlayer.LookupTalkText('Talk.Exit'), 0, FastExit, 0);
        end;
      talk_event_partner_rebellion:
        begin
          if TalkShip.TypeId = ship_pirate then
            AddChoice('- ' + GetPlayer.LookupTalkText('Talk.Pirate.AnswerLiderRiot'), 0, FastExit, 0)
          else AddChoice('- ' + GetPlayer.LookupTalkText('Talk.Partner.AnswerLiderRiot'), 0, FastExit, 0);
          AddChoice('- ' + GetPlayer.LookupTalkText('Talk.Exit'), 0, FastExit, 0);
        end
    else
      AddChoice('- ' + GetPlayer.LookupTalkText('Talk.Exit'), 0, FastExit, 0);
    end;
  end
  else
  begin
    TruceOfferAmount := Min(GetPlayer.Money, GetPlayer.GetWealthScaledAmount(3));
    ExtortionDemandAmount := (TalkShip.GetWealthScaledAmount(3) + GetPlayer.GetWealthScaledAmount(3)) div 2;
    PartnerOfferAmount := Min(GetPlayer.Money, TalkShip.Wealth div 8);
    PartnerGiftAmount := Min(GetPlayer.Money, TalkShip.Wealth div 32);
    if (GetPlayer <> TalkShip.PartnerShip) or not (TalkShip.TypeId in [ship_pirate]) then
      if (TalkShip.TypeId in [ship_ranger..ship_warrior]) and RecognizesPlayer then
      begin
        if (TalkShip.GetRelationLevelToShip(GetPlayer) = relation_level_hostile) and (GetPlayer <> TalkShip.PartnerShip) then
        begin
          AddChoice('- ' + GetPlayer.LookupTalkText('Talk.Truce.PlayerSend'), 0, ShowTruceOffer, 0);
          if GetPlayer.IsHealthEffectActive(disease_mysterious_luatanza) then Callback := ScriptDialogBlockCallback
          else Callback := ShowMoneyDemand;
          AddChoice('- ' + GetPlayer.LookupTalkText('Talk.Money.PlayerSend'), 0, Callback, 0);
          if GetPlayer.IsHealthEffectActive(disease_mysterious_luatanza) then Callback := ScriptDialogBlockCallback
          else Callback := DemandCargo;
          AddChoice('- ' + GetPlayer.LookupTalkText('Talk.Goods.PlayerSend'), 0, Callback, 0);
        end
        else
        begin
          HasAttackChoice := AddImmediateAttackChoices;
          if (not HasAttackChoice) and (GetPlayer <> TalkShip.PartnerShip) then
          begin
            if GetPlayer.IsHealthEffectActive(disease_mysterious_luatanza) then Callback := ScriptDialogBlockCallback
            else Callback := ShowMoneyDemand;
            AddChoice('- ' + GetPlayer.LookupTalkText('Talk.Money.PlayerSend'), 0, Callback, 0);
            if GetPlayer.IsHealthEffectActive(disease_mysterious_luatanza) then Callback := ScriptDialogBlockCallback
            else Callback := DemandCargo;
            AddChoice('- ' + GetPlayer.LookupTalkText('Talk.Goods.PlayerSend'), 0, Callback, 0);
          end;
          AddChoice('- ' + GetPlayer.LookupTalkText('Talk.Attack.PlayerOffersAttack'), 0, ShowAttackTargets, 0);
        end;
        if (GetPlayer <> TalkShip.PartnerShip) and (TalkShip.OrderTarget is TShip) and not (TalkShip.OrderTarget is TRuins) and (GetPlayer <> TalkShip.OrderTarget) then
          if ((TalkShip.OrderTarget as TShip).GetRelationLevelToShip(GetPlayer) > relation_level_hostile) and ((TalkShip.OrderTarget as TShip).OrderTarget <> TalkShip) and (TalkShip.GetRelationLevelToShip(TalkShip.OrderTarget as TShip) = relation_level_hostile) then
            AddChoice(FormatText1('- ' + GetPlayer.LookupTalkText('Talk.Protect.PlayerSend'), '', '<Target>', (TalkShip.OrderTarget as TShip).GetFullName(' ') + GetLocalObjectLink(TalkShip.OrderTarget as TShip, False)), 0, RequestProtection, 0);
        if GetPlayer.PickupTargets <> nil then
          for I := 1 to TalkShip.WeaponCount do
            if TalkShip.Weapons[I].Target <> nil then
              if GetPlayer.PickupTargets.IndexOf(TalkShip.Weapons[I].Target) >= 0 then
              begin
                AddChoice('- ' + GetPlayer.LookupTalkText('Talk.PreserveItems.PlayerSend'), 0, RequestPreserveItems, 0);
                Break;
              end;
      end;
    case TalkShip.TypeId of
      ship_ranger:
        begin
          if GetPlayer <> TalkShip.PartnerShip then
          begin
            if RecognizesPlayer then
              if GetPlayer.Money > 0 then
                if GetPlayer.CountWingmen < 6 then
                  AddChoice(FormatText1('- ' + GetPlayer.LookupTalkText('Talk.Partner.PlayerSend'), '', '<Ranger>', TalkShip.GetName), 0, ShowPartnerOffer, 0);
          end
          else
          begin
            if GetPlayer <> TalkShip.OrderTarget then
              AddChoice('- ' + GetPlayer.LookupTalkText('Talk.Partner.FlyToMe'), 0, OrderPartnerFollow, 0);
            case GetPlayer.Order of
              order_land:
                if GetPlayer.OrderTarget <> TalkShip.OrderTarget then
                begin
                  if GetPlayer.OrderTarget is TPlanet then TargetName := (GetPlayer.OrderTarget as TPlanet).Name
                  else if GetPlayer.OrderTarget is TRuins then TargetName := (GetPlayer.OrderTarget as TRuins).GetColoredFullName('')
                  else TargetName := '';
                  if Length(TargetName) > 0 then
                    AddChoice(FormatText1('- ' + GetPlayer.LookupTalkText('Talk.Partner.LandingToObject'), TextHighlightColorTag, '<ObjectName>', TargetName), 0, OrderPartnerLand, 0);
                end;
              order_jump:
                if GetPlayer.OrderTarget <> TalkShip.OrderTarget then
                  AddChoice(FormatText1('- ' + GetPlayer.LookupTalkText('Talk.Partner.FlyToStar'), TextHighlightColorTag, '<Star>', (GetPlayer.OrderTarget as TStar).Name), 0, OrderPartnerJump, 0);
            end;
            if TalkShip.HasLooseNonScriptItemsOrGoods or not GetPlayer.CanResolveObjectWithScanner(TalkShip) then
              AddChoice('- ' + GetPlayer.LookupTalkText('Talk.Partner.PlayerSendDropCargo'), 0, OrderPartnerDropCargo, 0);
            AddChoice('- ' + GetPlayer.LookupTalkText('Talk.Partner.FinancesCheck'), 0, ShowPartnerFinances, 0);
            AddChoice('- ' + GetPlayer.LookupTalkText('Talk.Partner.PlayerDismissSend'), 0, ShowPartnerDismissal, 0);
          end;
          if RecognizesPlayer then
            if GetPlayer <> TalkShip.PartnerShip then
              AddChoice('- ' + GetPlayer.LookupTalkText('Talk.Trade.PlayerSend'), 0, ShowTrade, 0);
          if RecognizesPlayer then
            if TalkShip.UsesVeteranHumanRangerAppearance then
              if TalkShip.GetRelationLevelToShip(GetPlayer) >= relation_level_good then
              begin
                if GetPlayer = TalkShip.PartnerShip then
                  AddChoice('- ' + GetPlayer.LookupTalkText('Talk.ExTalk.OldHullPlayerSendP'), 0, DiscussOldHull, 0)
                else AddChoice('- ' + GetPlayer.LookupTalkText('Talk.ExTalk.OldHullPlayerSend'), 0, DiscussOldHull, 0);
              end;
        end;
      ship_transport:
        if RecognizesPlayer then
          AddChoice('- ' + GetPlayer.LookupTalkText('Talk.Trade.PlayerSend'), 0, ShowTrade, 0);
      ship_pirate:
        begin
          if GetPlayer <> TalkShip.PartnerShip then
          begin
            if (TalkShip.OwnerId <> owner_pirate) or (TPirate(TalkShip).PirateType = 0) then
              AddChoice('- ' + GetPlayer.LookupTalkText('Talk.Pirate.PlayerSend'), 0, ShowPiratePartnerOffer, 0);
            AddChoice('- ' + GetPlayer.LookupTalkText('Talk.Trade.PlayerSend'), 0, ShowTrade, 0);
          end
          else
          begin
            if GetPlayer <> TalkShip.OrderTarget then
              AddChoice('- ' + GetPlayer.LookupTalkText('Talk.Pirate.FlyToMe'), 0, OrderPiratePartnerFollow, 0);
            AddChoice('- ' + GetPlayer.LookupTalkText('Talk.Pirate.Attack'), 0, ShowPirateAttackTargets, 0);
            case GetPlayer.Order of
              order_land:
                if GetPlayer.OrderTarget <> TalkShip.OrderTarget then
                begin
                  if GetPlayer.OrderTarget is TPlanet then TargetName := (GetPlayer.OrderTarget as TPlanet).Name
                  else if GetPlayer.OrderTarget is TRuins then TargetName := (GetPlayer.OrderTarget as TRuins).GetColoredFullName('')
                  else TargetName := '';
                  if Length(TargetName) > 0 then
                    AddChoice(FormatText1('- ' + GetPlayer.LookupTalkText('Talk.Pirate.LandingToObject'), TextHighlightColorTag, '<ObjectName>', TargetName), 0, OrderPiratePartnerLand, 0);
                end;
              order_jump:
                if GetPlayer.OrderTarget <> TalkShip.OrderTarget then
                  AddChoice(FormatText1('- ' + GetPlayer.LookupTalkText('Talk.Pirate.FlyToStar'), TextHighlightColorTag, '<Star>', (GetPlayer.OrderTarget as TStar).Name), 0, OrderPiratePartnerJump, 0);
            end;
            AddChoice('- ' + GetPlayer.LookupTalkText('Talk.Pirate.FinancesCheck'), 0, ShowPiratePartnerFinances, 0);
            AddChoice('- ' + GetPlayer.LookupTalkText('Talk.Pirate.PlayerDismissSend'), 0, ShowPartnerDismissal, 0);
          end;
        end;
      ship_warrior:
        if RecognizesPlayer then
          if TWarrior(TalkShip).WarriorType = warrior_flagship then
            AddChoice('- ' + GetPlayer.LookupTalkText('Talk.MilitarySupport.PlayerAsk'), 0, ShowMilitarySupport, 0);
      ship_dominator:
        if (TalkShip <> BlazerShip) and (TalkShip <> KellerShip) and (TalkShip <> TerronShip) and
          ((TalkShip as TKling).ActiveProgramAppliedTurn <= 0) and GetPlayer.HasProgram(program_intercom) and
          GetPlayer.CanResolveObjectWithScanner(TalkShip) then
        begin
          for ProgramIndex := Low(ProgramNames) to High(ProgramNames) do
            if GetPlayer.ProgramCounts[ProgramIndex] > 0 then
              if (ProgramIndex in [program_shipwreck..program_disconnection]) and
                ((TalkShip as TKling).ActiveProgramAppliedTurn = 0) then
                AddChoice('- ' + FormatText1(GetPlayer.LookupTalkText('Talk.Dominator.ProgrammPlayer'),
                  TextHighlightColorTag, '<Name>', GetPlayer.GetProgramName(ProgramIndex)), Ord(ProgramIndex), RunDominatorProgram, 0);
          if RecognizesPlayer or GetPlayer.ChameleonDetected[(TalkShip as TKling).DominatorSeries] or
            ((TalkShip as TKling).DominatorSeries <> GetPlayer.ChameleonSeries) then
          begin
            AddChoice('- ' + GetPlayer.LookupTalkText('Talk.Dominator.HiPlayer'), 0, ShowDominatorGreeting, 0);
            if (TalkShip.CurrentStar.Id <> Galaxy.KellerResearchTargetStarId) or (KellerShip = nil) then
              AddChoice('- ' + GetPlayer.LookupTalkText('Talk.Dominator.PeacePlayer'), 0, ShowDominatorPeace, 0);
            AddChoice('- ' + GetPlayer.LookupTalkText('Talk.Dominator.GoodsPlayer'), 0, ShowDominatorGoods, 0);
            AddChoice('- ' + GetPlayer.LookupTalkText('Talk.Dominator.CommandPlayer'), 0, ShowDominatorCommand, 0);
          end;
        end;
      ship_tranclucator:
        if (TalkShip as TTranclucator).OwnerShip = GetPlayer then
        begin
          AddImmediateAttackChoices;
          AddChoice('- ' + GetPlayer.LookupTalkText('Talk.Attack.PlayerOffersAttack'), 0, ShowAttackTargets, 0);
          if (TalkShip as TTranclucator).GetCargoHook <> nil then
          begin
            if (TalkShip as TTranclucator).SeekItems then
              AddChoice('- ' + GetPlayer.LookupTalkText('Talk.Tranclucator.SeekItems.PlayerCancel'), 0, CancelTranclucatorSeekItems, 0)
            else AddChoice('- ' + GetPlayer.LookupTalkText('Talk.Tranclucator.SeekItems.PlayerSend'), 0, OrderTranclucatorSeekItems, 0);
          end;
          AddChoice('- ' + GetPlayer.LookupTalkText('Talk.Tranclucator.Options.PlayerSend'), 0, ShowTranclucatorOptions, 0);
          if TalkShip.HasLooseNonScriptItemsOrGoods then
            AddChoice('- ' + GetPlayer.LookupTalkText('Talk.Tranclucator.DropCargo.PlayerSend'), 0, OrderTranclucatorDropCargo, 0);
          if GetPlayer.Order in [order_land] then
            if GetPlayer.OrderTarget <> TalkShip.OrderTarget then
            begin
              TargetName := '';
              if GetPlayer.OrderTarget is TPlanet then
              begin
                if (GetPlayer.OrderTarget as TPlanet).OwnerId in [owner_maloc..owner_gaal, owner_pirate] then
                  TargetName := (GetPlayer.OrderTarget as TPlanet).Name;
              end
              else if GetPlayer.OrderTarget is TRuins then
                TargetName := (GetPlayer.OrderTarget as TRuins).GetColoredFullName('');
              if Length(TargetName) > 0 then
              begin
                AddChoice(FormatText1('- ' + GetPlayer.LookupTalkText('Talk.Tranclucator.LandingToObject'), TextHighlightColorTag, '<ObjectName>', TargetName), 0, OrderTranclucatorLand, 0);
                AddChoice(FormatText1('- ' + GetPlayer.LookupTalkText('Talk.Tranclucator.LandingToStorage'), TextHighlightColorTag, '<ObjectName>', TargetName), 0, OrderTranclucatorStoreCargo, 0);
              end;
            end;
          if GetPlayer <> TalkShip.OrderTarget then
            AddChoice('- ' + GetPlayer.LookupTalkText('Talk.Tranclucator.FlyToMe.PlayerSend'), 0, OrderTranclucatorFollow, 0);
          AddChoice('- ' + GetPlayer.LookupTalkText('Talk.Tranclucator.Return.PlayerSend'), 0, OrderTranclucatorReturn, 0);
        end;
    end;
    AddChoice('- ' + GetPlayer.LookupTalkText('Talk.Exit'), 0, FastExit, 0);
  end;
end;
{ @end $5DDD84 }

{ @routine $5E0D9C TfTalk_AddScriptExitChoice }
procedure TfTalk.AddScriptExitChoice(Caption: WideString);
begin
  if Caption <> '' then AddChoice('- ' + Caption, CurrentScript.CurrentAnswer, RunScriptExitAnswer, 0)
  else AddChoice('- ' + GetPlayer.LookupTalkText('Talk.Exit'), CurrentScript.CurrentAnswer, RunScriptExitAnswer, 0);
end;
{ @end $5E0D9C }

{ @routine $5E0E84 TfTalk_CodeMsgOut }
procedure TfTalk.CodeMsgOut(KeepGreeting: Boolean);
var
  Binding: TScriptShip;
begin
  ClearScriptDialogRules;
  SkipShipScriptAdvance := False;
  if TalkPlanet <> nil then
  begin
    ClearChoices(False);
    CurrentScript.CallDialogMessage(ScriptDialogIndex);
  end
  else if (CurrentScript <> nil) and (ScriptDialogIndex >= 0) then
  begin
    ClearChoices(False);
    SkipShipScriptAdvance := True;
    CurrentScript.PublishCurrentShip(TalkShip);
    CurrentScript.CallDialogMessage(ScriptDialogIndex);
  end
  else if TalkShip.ScriptShip <> nil then
  begin
    if (TalkShip = BlazerShip) or (TalkShip = KellerShip) or (TalkShip = TerronShip) then
      if (TalkShip as TKling).IsPlayerCamouflageEffective(GetPlayer) then
      begin
        if (TalkShip = BlazerShip) and (Galaxy.BlazerLandingPlanetId <> 0) then
          DialogText := TalkShip.LookupTalkText('Talk.Dominator.Chameleon.BossBlazerLand')
        else if (TalkShip = TerronShip) and (Galaxy.TerronToStarTurn <> 0) then
          DialogText := TalkShip.LookupTalkText('Talk.Dominator.Chameleon.BossTerronToStar')
        else if (TalkShip = TerronShip) and (Galaxy.TerronGrowLockTurn <> 0) then
          DialogText := TalkShip.LookupTalkText('Talk.Dominator.Chameleon.BossTerronGrowLock')
        else DialogText := TalkShip.LookupTalkText('Talk.Dominator.Chameleon.Boss' + DominatorSeriesNames[(TalkShip as TKling).DominatorSeries]);
        BuildBuiltinChoices;
        Exit;
      end;
    ClearChoices(False);
    TScriptShip(TalkShip.ScriptShip).Script.PublishShipContext(TalkShip.ScriptShip as TScriptShip);
    if ScriptDialogIndex < 0 then
    begin
      Binding := TScriptShip(TalkShip.ScriptShip);
      if Binding.State.DialogCode <> nil then
      begin
        try
          Binding.State.DialogCode.Run(ScriptProcess);
        except
          on E: EBreakMessageGI do;
          on E: Exception do
          begin
            AppendLogLineThreadSafe(E.ClassName + ' ' + E.Message);
            LogScriptCallHistory;
            raise Exception.Create(AnsiString('Error in CodeMsgOut code of script ' + CurrentScript.ScriptFileName +
              ' (state #' + Binding.Ship.GetFullName(' ') + ' ' + Binding.State.Name + ')'));
          end;
        end;
        BuildStandardChoices(False);
      end
      else if (Binding.State.DialogTextOrVariable <> '') and (Binding.Script.InitCode.LocalVar.GetVarNE(Binding.State.DialogTextOrVariable) <> nil) then
      begin
        CurrentScript.CallDialogByVariable(Binding.State.DialogTextOrVariable);
        if ScriptDialogIndex < 0 then
        begin
          if not KeepGreeting then
          begin
            if TalkScripted then DialogText := TalkText
            else DialogText := GetShipGreeting;
          end;
          BuildBuiltinChoices;
        end
        else
        begin
          SkipShipScriptAdvance := True;
          CurrentScript.CallDialogMessage(ScriptDialogIndex);
        end;
      end
      else
      begin
        if not KeepGreeting then
        begin
          if TalkScripted then DialogText := TalkText
          else DialogText := GetShipGreeting;
        end;
        BuildStandardChoices(False);
      end;
    end
    else
    begin
      SkipShipScriptAdvance := True;
      CurrentScript.CallDialogMessage(ScriptDialogIndex);
    end;
  end
  else
  begin
    if not KeepGreeting then
    begin
      if TalkScripted then DialogText := TalkText
      else DialogText := GetShipGreeting;
    end;
    BuildStandardChoices(False);
  end;
end;
{ @end $5E0E84 }

{ @routine $5E1608 TfTalk_RunScriptAnswer }
procedure TfTalk.RunScriptAnswer(Answer: Cardinal);
begin
  ClearChoices(False);
  ScriptDialogIndex := -1;
  CurrentScript.ExecuteDialogAnswer(Answer);
  if ScriptDialogIndex < 0 then RaiseWideMessage('I_Script');
  CurrentScript.CallDialogMessage(ScriptDialogIndex);
end;
{ @end $5E1608 }

{ @routine $5E1670 TfTalk_RunScriptAnswerKeepingScroll }
procedure TfTalk.RunScriptAnswerKeepingScroll(Answer: Cardinal);
begin
  RememberChoiceScroll;
  RunScriptAnswer(Answer);
end;
{ @end $5E1670 }

{ @routine $5E168C TfTalk_FastExit }
procedure TfTalk.FastExit(Answer: Cardinal);
begin
  if (TextPresentationTimer = 0) and (SlideTimer = 0) then
  begin
    RequestedScreenId := TalkReturnScreenId;
    if TalkScripted then StarMapScreen.ResumeMode := map_resume_wait_for_turn;
    ScriptDialogIndex := -1;
    RequestClose(1);
  end;
end;
{ @end $5E168C }

{ @routine $5E16E0 TfTalk_RunScriptExitAnswer }
procedure TfTalk.RunScriptExitAnswer(Action: Cardinal);
begin
  CurrentScript.ExecuteDialogAnswer(Action);
  RequestedScreenId := TalkReturnScreenId;
  if TalkScripted then StarMapScreen.ResumeMode := map_resume_wait_for_turn;
  ScriptDialogIndex := -1;
  RequestClose(1);
end;
{ @end $5E16E0 }

{ @routine $5E1730 TfTalk_ShowGreeting }
procedure TfTalk.ShowGreeting(Action: Cardinal);
begin
  DialogText := GetShipGreeting;
  BuildStandardChoices(False);
end;
{ @end $5E1730 }

{ @routine $5E1788 TfTalk_AcceptScriptedConversation }
procedure TfTalk.AcceptScriptedConversation(Action: Cardinal);
begin
  TalkResponse := 1;
  RequestedScreenId := TalkReturnScreenId;
  if TalkScripted then StarMapScreen.ResumeMode := map_resume_wait_for_turn;
  ScriptDialogIndex := -1;
  RequestClose(1);
end;
{ @end $5E1788 }

{ @routine $5E17D4 TfTalk_ReturnToMap }
procedure TfTalk.ReturnToMap(Action: Integer);
begin
  ModalTransition := talk_transition_reopen;
  RequestedScreenId := TalkReturnScreenId;
  if TalkScripted then StarMapScreen.ResumeMode := map_resume_wait_for_turn;
  RequestClose(1);
  BreakUiMessage;
end;
{ @end $5E17D4 }

{ @routine $5E181C TfTalk_ShowTrade }
procedure TfTalk.ShowTrade(Action: Cardinal);
var
  Capacity, Money: Integer;
begin
  ClearChoices(False);
  Capacity := TalkShip.GetCargoFreeSpace - TalkShip.GetDesiredCargoFreeSpace;
  Money := TalkShip.Money;
  if TalkShip.GetRelationLevelToShip(GetPlayer) < relation_level_normal then
    DialogText := TalkShip.LookupTalkText('Talk.Trade.AnswerBadRelations')
  else if (TalkShip.EnemyShip <> nil) and ((TalkShip.EnemyShip.OrderTarget = TalkShip) or (TalkShip.OrderTarget = TalkShip.EnemyShip)) and
    (GetPlayer <> TalkShip.PartnerShip) then
    DialogText := FormatText1(TalkShip.LookupTalkText('Talk.Trade.AnswerWar'), TextHighlightColorTag, '<ShipBad>',
      TalkShip.EnemyShip.GetName + GetLocalObjectLink(TalkShip.EnemyShip, False))
  else if (TalkShip.GetCurrentPickupItem <> nil) and (GetPlayer <> TalkShip.PartnerShip) then
    DialogText := FormatText1(TalkShip.LookupTalkText('Talk.Trade.AnswerAlreadyTakeItem'), TextHighlightColorTag, '<Item>',
      TalkShip.GetCurrentPickupItem.GetDisplayName + GetLocalObjectLink(TalkShip.GetCurrentPickupItem, False))
  else if not TalkShip.HasCargoGoods and ((Capacity < 1) or (Money < GoodsMarket[Ord(item_food)].AveragePrice)) then
    DialogText := TalkShip.LookupTalkText('Talk.Trade.AnswerNoNeedGoods')
  else if PointDistanceSquared(GetPlayer.Position, TalkShip.Position) > 250000 then
    DialogText := TalkShip.LookupTalkText('Talk.Trade.AnswerBigDist')
  else
  begin
    if Capacity > 0 then DialogText := FormatText1(TalkShip.LookupTalkText('Talk.Trade.TradeOkMayBuyOk'),
        TextHighlightColorTag, '<Cnt>', IntToStr(Capacity))
    else DialogText := TalkShip.LookupTalkText('Talk.Trade.TradeOkMayBuyNo');
    AddChoice('- ' + GetPlayer.LookupTalkText('Talk.Trade.TradeGo'), 0, OpenTrade, 0);
  end;
  AddChoice('- ' + GetPlayer.LookupTalkText('Talk.Trade.TradeBreak'), 0, CancelTrade, 0);
  AddChoice('- ' + GetPlayer.LookupTalkText('Talk.Exit'), 0, FastExit, 0);
end;
{ @end $5E181C }

{ @routine $5E1E34 TfTalk_OpenTrade }
procedure TfTalk.OpenTrade(Action: Cardinal);
begin
  ModalTransition := talk_transition_open_trade;
  RequestedScreenId := TalkReturnScreenId;
  if TalkScripted then StarMapScreen.ResumeMode := map_resume_wait_for_turn;
  RequestClose(1);
  BreakUiMessage;
end;
{ @end $5E1E34 }

{ @routine $5E1E7C TfTalk_CancelTrade }
procedure TfTalk.CancelTrade(Action: Cardinal);
begin
  DialogText := TalkShip.LookupTalkText('Talk.Trade.AfterBreak');
  BuildStandardChoices(True);
end;
{ @end $5E1E7C }

{ @routine $5E1F10 TfTalk_ShowMoneyDemand }
procedure TfTalk.ShowMoneyDemand(Action: Cardinal);
var
  I: Integer;
  Partner: TShip;
  PartnerCanDemand: Boolean;
begin
  if (GetPlayer.TruceShip = TalkShip) or ((TalkShip is TNormalShip) and
    ((TalkShip as TNormalShip).LastPlayerExtortionTurn + 30 > Galaxy.CurrentTurn)) then
  begin
    DialogText := TalkShip.LookupTalkText('Talk.Money.WeAlreadyHavePact');
    TalkShip.ReactToExtortionDemand(GetPlayer);
    BuildStandardChoices(True);
  end
  else
  begin
    PartnerCanDemand := False;
    for I := 0 to GetPlayer.PiratePartners.Count - 1 do
    begin
      Partner := GetPlayer.PiratePartners[I];
      if TalkShip.AcceptsRansomDemandFrom(Partner) then
      begin
        PartnerCanDemand := True;
        Break;
      end;
    end;
    if not TalkShip.AcceptsRansomDemandFrom(GetPlayer) and not PartnerCanDemand then
    begin
      DialogText := TalkShip.LookupTalkText('Talk.Money.' + TalkShip.GetTypeNameKey + 'No');
      TalkShip.ReactToExtortionDemand(GetPlayer);
      BuildStandardChoices(True);
      Exit;
    end;
    if (TalkShip.TypeId <> ship_warrior) and TalkShip.CanEscapePursuer(GetPlayer) then
    begin
      DialogText := TalkShip.LookupTalkText('Talk.Money.' + TalkShip.GetTypeNameKey + 'LongDistance');
      TalkShip.ReactToExtortionDemand(GetPlayer);
      BuildStandardChoices(True);
      Exit;
    end;
    DialogText := TalkShip.LookupTalkText('Talk.Money.ComputerAsk');
    ClearChoices(False);
    AddChoice('- ' + ReplaceColoredToken(GetPlayer.LookupTalkText('Talk.Money.PlayerSendSum'), '<Money>',
      IntToStr(ExtortionDemandAmount), TextHighlightColorTag), 0, DemandMoney, 0);
    if ExtortionDemandAmount div 2 > 10 then AddChoice('- ' + GetPlayer.LookupTalkText('Talk.Money.PlayerLess'), 0, HalveMoneyDemand, 0);
    if 3 * (TalkShip.GetWealthScaledAmount(3) + GetPlayer.GetWealthScaledAmount(3)) >= 2 * ExtortionDemandAmount then
      AddChoice('- ' + GetPlayer.LookupTalkText('Talk.Money.PlayerMore'), 0, DoubleMoneyDemand, 0);
    AddChoice('- ' + GetPlayer.LookupTalkText('Talk.Cancel'), 0, ShowGreeting, 0);
  end;
end;
{ @end $5E1F10 }

{ @routine $5E24AC TfTalk_DemandMoney }
procedure TfTalk.DemandMoney(Action: Cardinal);
begin
  if TalkShip.BuildMoneyExtortionResponse(GetPlayer, DialogText, ExtortionDemandAmount) then
  begin
    SoundManager.PlaySound('Sound.Sell');
    TryAddAchievementProgress('ROBBER', 1);
  end;
  BuildStandardChoices(True);
end;
{ @end $5E24AC }

{ @routine $5E2534 TfTalk_HalveMoneyDemand }
procedure TfTalk.HalveMoneyDemand(Action: Cardinal);
begin
  ExtortionDemandAmount := ExtortionDemandAmount div 2;
  ShowMoneyDemand(0);
end;
{ @end $5E2534 }

{ @routine $5E2554 TfTalk_DoubleMoneyDemand }
procedure TfTalk.DoubleMoneyDemand(Action: Cardinal);
begin
  ExtortionDemandAmount := ExtortionDemandAmount * 2;
  ShowMoneyDemand(0);
end;
{ @end $5E2554 }

{ @routine $5E256C TfTalk_DemandCargo }
procedure TfTalk.DemandCargo(Action: Cardinal);
begin
  if TalkShip.BuildCargoExtortionResponse(GetPlayer, DialogText) then TryAddAchievementProgress('ROBBER', 1);
  BuildStandardChoices(True);
end;
{ @end $5E256C }

{ @routine $5E25C0 TfTalk_ShowTruceOffer }
procedure TfTalk.ShowTruceOffer(Action: Cardinal);
var
  Response: WideString;
begin
  if GetPlayer.TruceShip = TalkShip then
  begin
    DialogText := TalkShip.LookupTalkText('Talk.Truce.WeAlreadyHavePact');
    ClearChoices(False);
    AddChoice('- ' + GetPlayer.LookupTalkText('Talk.Exit'), 0, FastExit, 0);
    Exit;
  end;
  if TalkShip.RefusesFactionNegotiation(GetPlayer) then
  begin
    ClearChoices(False);
    BuildStandardChoices(True);
    DialogText := TalkShip.LookupTalkText('Talk.Refuse.' + TalkShip.GetTypeNameKey);
    Exit;
  end;
  if TalkShip.BuildTrucePaymentResponse(GetPlayer, Response, 0) then
  begin
    DialogText := TalkShip.LookupTalkText('Talk.Truce.ComputerOkWithoutMoney');
    ClearChoices(False);
    AddChoice('- ' + GetPlayer.LookupTalkText('Talk.Exit'), 0, FastExit, 0);
    Exit;
  end;
  DialogText := TalkShip.LookupTalkText('Talk.Truce.ComputerAsk');
  ClearChoices(False);
  if GetPlayer.Money > 0 then
  begin
    AddChoice('- ' + ReplaceColoredToken(GetPlayer.LookupTalkText('Talk.Truce.PlayerSendSum'), '<Money>',
      IntToStr(TruceOfferAmount), TextHighlightColorTag), 0, AcceptTruceOffer, 0);
    if TruceOfferAmount div 2 > 100 then AddChoice('- ' + GetPlayer.LookupTalkText('Talk.Truce.PlayerLess'), 0, HalveTruceOffer, 0);
    if GetPlayer.Money > TruceOfferAmount then AddChoice('- ' + GetPlayer.LookupTalkText('Talk.Truce.PlayerMore'), 0, DoubleTruceOffer, 0);
  end
  else AddChoice('- ' + GetPlayer.LookupTalkText('Talk.Truce.PlayerNotHaveMoney'), 0, ShowGreeting, 0);
  AddChoice('- ' + GetPlayer.LookupTalkText('Talk.Cancel'), 0, ShowGreeting, 0);
end;
{ @end $5E25C0 }

{ @routine $5E2B48 TfTalk_AcceptTruceOffer }
procedure TfTalk.AcceptTruceOffer(Action: Cardinal);
begin
  if TalkShip.BuildTrucePaymentResponse(GetPlayer, DialogText, TruceOfferAmount) then
  begin
    SoundManager.PlaySound('Sound.Sell');
    ClearChoices(False);
    AddChoice('- ' + GetPlayer.LookupTalkText('Talk.Exit'), 0, FastExit, 0);
  end
  else BuildStandardChoices(True);
end;
{ @end $5E2B48 }

{ @routine $5E2C4C TfTalk_HalveTruceOffer }
procedure TfTalk.HalveTruceOffer(Action: Cardinal);
begin
  TruceOfferAmount := Max(100, TruceOfferAmount div 2);
  ShowTruceOffer(0);
end;
{ @end $5E2C4C }

{ @routine $5E2C74 TfTalk_DoubleTruceOffer }
procedure TfTalk.DoubleTruceOffer(Action: Cardinal);
begin
  TruceOfferAmount := Min(GetPlayer.Money, TruceOfferAmount * 2);
  ShowTruceOffer(0);
end;
{ @end $5E2C74 }

{ @routine $5E2E4C TfTalk_ShowAttackTargets }
procedure TfTalk.ShowAttackTargets(Action: Cardinal);
var RadarRangeSquared: Integer; Ship: TShip; AllowTargets: Boolean; SavedText: WideString;
  // @nested $5E2CA0 AddAvailableAttackTargets
  procedure AddAvailableAttackTargets; // @addr $5E2CA0 @calls "0x005E319B"
  var I: Integer;
  begin
    RadarRangeSquared := GetPlayer.GetRadarRange * GetPlayer.GetRadarRange;
    for I := 0 to GetPlayer.CurrentStar.Ships.Count - 1 do
    begin
      Ship := GetPlayer.CurrentStar.Ships[I];
      if (TalkShip.OrderTarget <> Ship) and (GetPlayer <> Ship) and (Ship <> TalkShip) and
        (GetPlayer <> Ship.PartnerShip) and Ship.InNormalSpace and
        (RadarRangeSquared > PointDistanceSquared(GetPlayer.Position, Ship.Position)) and
        not (Ship.TypeId in [station_ranger_center..station_custom]) and GetPlayer.CanSelectShipTarget(Ship) and
        not (Ship.TargetingRestriction in [1, 2]) then
        AddChoice('- ' + Ship.GetFullName(' ') + GetLocalObjectLink(Ship, False), Integer(Ship), RequestAttackTarget, Integer(Ship));
    end;
  end;
begin
  AllowTargets := True;
  ClearChoices(False);
  if TalkShip.RecomputeFearState and (GetPlayer <> TalkShip.PartnerShip) then
  begin
    DialogText := TalkShip.LookupTalkText('Talk.Attack.ComputerInFear');
    AllowTargets := False;
  end
  else if TalkShip is TTranclucator then
    DialogText := TalkShip.LookupTalkText('Talk.Tranclucator.Attack.Ask')
  else if not TalkShip.TrustsAttackRequester(GetPlayer) then
  begin
    DialogText := TalkShip.LookupTalkText('Talk.Attack.' + TalkShip.GetTypeNameKey + 'Suspect');
    AllowTargets := False;
  end
  else if TalkShip.HasLockedOrFollowOrder and (GetPlayer <> TalkShip.PartnerShip) and (TalkShip.TypeId <> ship_warrior) then
  begin
    DialogText := TalkShip.LookupTalkText('Talk.Attack.' + TalkShip.GetTypeNameKey + 'HaveBusiness');
    AllowTargets := False;
  end
  else if TalkShip.OrderTarget is TShip then
  begin
    Ship := TalkShip.OrderTarget as TShip;
    if (TalkShip.GetRelationLevelToShip(Ship) = relation_level_hostile) and GetPlayer.CanSelectShipTarget(Ship) and
      not (Ship.TargetingRestriction in [1, 2]) then
    begin
      DialogText := FormatText1(TalkShip.LookupTalkText('Talk.Attack.ComputerReadyAttack'),
        TextHighlightColorTag, '<Target>', Ship.GetFullName(' ') + GetLocalObjectLink(Ship, False));
      AddChoice('- ' + GetPlayer.LookupTalkText('Talk.Attack.PlayerOk'), Integer(Ship), AcceptJointAttack, 0);
      AllowTargets := True;
    end
    else
    begin
      DialogText := TalkShip.LookupTalkText('Talk.Attack.' + TalkShip.GetTypeNameKey + 'HaveBusiness');
      AllowTargets := False;
    end;
  end
  else DialogText := TalkShip.LookupTalkText('Talk.Attack.ComputerAsk');
  // The native routine clears the ready-attack choice above before listing targets.
  ClearChoices(False);
  if AllowTargets then
  begin
    AddAvailableAttackTargets;
    AddChoice('- ' + GetPlayer.LookupTalkText('Talk.Cancel'), 0, ShowGreeting, 0);
    AddChoice('- ' + GetPlayer.LookupTalkText('Talk.Exit'), 0, FastExit, 0);
  end
  else
  begin
    SavedText := DialogText;
    BuildStandardChoices(True);
    DialogText := SavedText;
  end;
end;
{ @end $5E2E4C }

{ @routine $5E3470 TfTalk_RequestAttackTarget }
procedure TfTalk.RequestAttackTarget(Action: Cardinal);
var Target: TShip; Event: TGalaxyEvent; Accepted: Boolean;
begin
  Target := TShip(Action);
  if TalkShip.RecomputeFearState and (TalkShip.OrderTarget <> Target) and (GetPlayer <> TalkShip.PartnerShip) then
  begin
    DialogText := TalkShip.LookupTalkText('Talk.Attack.ComputerInFear');
    ClearChoices(False);
    AddChoice('- ' + GetPlayer.LookupTalkText('Talk.Exit'), 0, FastExit, 0);
    Exit;
  end;

  Accepted := TalkShip.BuildAttackRequestResponse(GetPlayer, DialogText, Target);
  if Accepted then
  begin
    Event := AddGalaxyEvent('PlayerTalkedShipIntoAttacking');
    Event.AddData(TalkShip.Id);
    Event.AddData(Target.Id);
  end;
  if Accepted and (GetPlayer = TalkShip.PartnerShip) then
  begin
    if GetPlayer.CountPartnersInNormalSpace > 1 then
    begin
      DialogText := DialogText + #13#10 + TalkShip.LookupTalkText('Talk.Partner.IsOrderForAll');
      ClearChoices(False);
      AddChoice('- ' + GetPlayer.LookupTalkText('Talk.Partner.OrderForAll'), 0, ApplyOrderToAllPartners, 0);
      AddChoice('- ' + GetPlayer.LookupTalkText('Talk.Partner.OrderForYou'), 0, ExitPartnerConversation, 0);
    end
    else
    begin
      ClearChoices(False);
      AddChoice('- ' + GetPlayer.LookupTalkText('Talk.Exit'), 0, FastExit, 0);
    end;
  end
  else
  begin
    ClearChoices(False);
    if Accepted and (TalkShip is TTranclucator) then AddTranclucatorGroupChoice;
    AddChoice('- ' + GetPlayer.LookupTalkText('Talk.Exit'), 0, FastExit, 0);
  end;
end;
{ @end $5E3470 }

{ @routine $5E388C TfTalk_AcceptJointAttack }
procedure TfTalk.AcceptJointAttack(Action: Cardinal);
var Target: TShip;
begin
  Target := TShip(Action);
  TalkShip.SetJointAttackTarget(GetPlayer, Target);
  if GetPlayer = TalkShip.PartnerShip then
  begin
    if GetPlayer.CountPartnersInNormalSpace > 1 then
    begin
      DialogText := DialogText + #13#10 + TalkShip.LookupTalkText('Talk.Partner.IsOrderForAll');
      ClearChoices(False);
      AddChoice('- ' + GetPlayer.LookupTalkText('Talk.Partner.OrderForAll'), 0, ApplyOrderToAllPartners, 0);
      AddChoice('- ' + GetPlayer.LookupTalkText('Talk.Partner.OrderForYou'), 0, ExitPartnerConversation, 0);
    end
    else
    begin
      ClearChoices(False);
      AddChoice('- ' + GetPlayer.LookupTalkText('Talk.Exit'), 0, FastExit, 0);
    end;
  end;
  FastExit(0);
end;
{ @end $5E388C }

{ @routine $5E3AE4 TfTalk_RequestProtection }
procedure TfTalk.RequestProtection(Action: Cardinal);
var Target: TShip; I, Reward: Integer; Weapon: TWeapon;
  CanEscape, FearsAttacker, RecognizesPlayer: Boolean;
begin
  if (not TalkShip.RecomputeFearState) and (TalkShip.GetRelationLevelToShip(GetPlayer) = relation_level_hostile) then
  begin
    DialogText := TalkShip.LookupTalkText('Talk.Protect.ComputerNotFearAndWar');
    BuildStandardChoices(True);
    ClearChoices(False);
    AddChoice('- ' + GetPlayer.LookupTalkText('Talk.Exit'), 0, FastExit, 0);
    Exit;
  end;

  Target := TShip(TalkShip.OrderTarget);
  if TalkShip.RefusesFactionNegotiation(Target) then
  begin
    if TalkShip.GetRelationLevelToShip(GetPlayer) = relation_level_hostile then
      DialogText := TalkShip.LookupTalkText('Talk.Protect.ComputerNotFearAndWar')
    else DialogText := FormatText1(TalkShip.LookupTalkText('Talk.Protect.' + TalkShip.GetTypeNameKey + 'No'), TextHighlightColorTag, '<Target>', Target.GetFullName(' ') + GetLocalObjectLink(Target, False));
    BuildStandardChoices(True);
    ClearChoices(False);
    AddChoice('- ' + GetPlayer.LookupTalkText('Talk.Exit'), 0, FastExit, 0);
    Exit;
  end;

  if TalkShip.AcceptsAppealFrom(GetPlayer) then
  begin
    CanEscape := Target.CanEscapePursuer(TalkShip);
    FearsAttacker := Target.AcceptsRansomDemandFrom(TalkShip);
    Reward := Round(RemapClamped(Target.ChanceToWin(TalkShip), 0.1, 1,
      Galaxy.ComputeScaledSmallMoney(Target.OwnerId) * 0.5,
      Galaxy.ComputeScaledMiniMoney(Target.OwnerId) * 0.5));
    if TalkShip.EnemyShip = Target then TalkShip.EnemyShip := nil;
    if TalkShip.TypeId = ship_ranger then Target.ChangeRelationToRanger(TalkShip, 15);
    if TalkShip = Target.EnemyShip then Target.EnemyShip := nil;
    if Target.TypeId = ship_ranger then TalkShip.ChangeRelationToRanger(Target, 15);
    TalkShip.TruceShip := Target;
    TalkShip.NextDay;
    if TalkShip.OrderTarget = Target then TalkShip.OrderNone(False);
    if (TalkShip.Order = order_follow_ship) and ((TalkShip.OrderTarget as TShip).TypeId in [ship_ranger..ship_pirate]) then
    begin
      TalkShip.NavigateToQueuedPlanet(False);
      if TalkShip.Order = order_follow_ship then TalkShip.OrderNone(False);
    end;
    for I := 1 to Target.WeaponCount do
    begin
      Weapon := Target.Weapons[I];
      if TalkShip = Weapon.Target then Weapon.Target := nil;
    end;
    for I := 1 to TalkShip.WeaponCount do
    begin
      Weapon := TalkShip.Weapons[I];
      if Weapon.Target = Target then Weapon.Target := nil;
    end;
    TalkShip.TruceWithShip(Target);
    Target.ChangeRelationToRanger(GetPlayer, 50);
    if TalkShip.TypeId = ship_pirate then GetPlayer.AddWarriorCareerActivity(4);
    if Target.TypeId = ship_pirate then GetPlayer.AddPirateCareerActivity(8);
    DialogText := FormatText1(TalkShip.LookupTalkText('Talk.Protect.' + TalkShip.GetTypeNameKey + 'Ok'), TextHighlightColorTag, '<Target>', Target.GetFullName(' ') + GetLocalObjectLink(Target, False));
    RecognizesPlayer := not Target.IsPlayerChameleonEffectiveAgainstSelf;
    if RecognizesPlayer and (Target.TypeId in [ship_ranger..ship_pirate]) then
    begin
      if not FearsAttacker then Target.ShowMessageToPlayer(Target.LookupTalkText('Talk.Protect.TargetNotFearShip'))
      else if CanEscape and (Target.GetHullIntegrityPercent > 30) then
        Target.ShowMessageToPlayer(Target.LookupTalkText('Talk.Protect.TargetMayRunAway'))
      else if Target.HasCargoGoods then
      begin
        Target.JettisonCargoGoodsTowardTargetValue(Reward);
        Target.ShowMessageToPlayer(Target.LookupTalkText('Talk.Protect.TargetGiveGoods'));
      end
      else if Target.Money >= Reward then
      begin
        Target.SetMoney(Target.Money - Reward);
        GetPlayer.SetMoney(GetPlayer.Money + Reward);
        Target.ShowMessageToPlayer(FormatText1(Target.LookupTalkText('Talk.Protect.TargetGiveMoney'),
          TextHighlightColorTag, '<Money>', IntToStr(Reward)));
      end
      else Target.ShowMessageToPlayer(Target.LookupTalkText('Talk.Protect.TargetThanks'));
    end;
    if TalkShip is TPirate then TryAddAchievementProgress('NEGOCIANT', 1);
  end
  else DialogText := FormatText1(TalkShip.LookupTalkText('Talk.Protect.' + TalkShip.GetTypeNameKey + 'No'), TextHighlightColorTag, '<Target>', Target.GetFullName(' ') + GetLocalObjectLink(Target, False));
  ClearChoices(False);
  AddChoice('- ' + GetPlayer.LookupTalkText('Talk.Exit'), 0, FastExit, 0);
end;
{ @end $5E3AE4 }

{ @routine $5E4500 TfTalk_RequestPreserveItems }
procedure TfTalk.RequestPreserveItems(Action: Cardinal);
var I: Integer;
begin
  if (TalkShip.GetRelationLevelToShip(GetPlayer) = relation_level_hostile) and not TalkShip.RecomputeFearState then
    DialogText := TalkShip.LookupTalkText('Talk.PreserveItems.ComputerNotFearAndWar')
  else if (TalkShip.GetRelationLevelToShip(GetPlayer) >= relation_level_good) or TalkShip.AcceptsAppealFrom(GetPlayer) then
  begin
    DialogText := TalkShip.LookupTalkText('Talk.PreserveItems.' + TalkShip.GetTypeNameKey + 'Ok');
    if GetPlayer.PickupTargets <> nil then
      for I := 1 to TalkShip.WeaponCount do
        if (TalkShip.Weapons[I].Target <> nil) and
          (GetPlayer.PickupTargets.IndexOf(TalkShip.Weapons[I].Target) >= 0) then TalkShip.Weapons[I].Target := nil;
  end
  else DialogText := TalkShip.LookupTalkText('Talk.PreserveItems.' + TalkShip.GetTypeNameKey + 'No');
  BuildStandardChoices(True);
end;
{ @end $5E4500 }

{ @routine $5E4788 TfTalk_ShowPartnerOffer }
procedure TfTalk.ShowPartnerOffer(Action: Cardinal);
var
  Response: WideString;
begin
  if TalkShip.RelationToShip(GetPlayer) < 45 then
  begin
    DialogText := TalkShip.LookupTalkText('Talk.Partner.Suspect');
    BuildStandardChoices(True);
    Exit;
  end;
  if TalkShip.PartnerShip <> nil then
  begin
    DialogText := FormatText1(TalkShip.LookupTalkText('Talk.Partner.AlreadyHavePartner'), TextHighlightColorTag, '<Partner>', (TalkShip.PartnerShip as TRanger).Name);
    BuildStandardChoices(True);
    Exit;
  end;
  if (TalkShip as TRanger).CountWingmen > 0 then
  begin
    DialogText := FormatText1(TalkShip.LookupTalkText('Talk.Partner.ILeader'), TextHighlightColorTag, '<Ranger>', GetPlayer.Name);
    BuildStandardChoices(True);
    Exit;
  end;
  if GetPlayer.GetEffectiveSkillLevel(skill_leadership) <= GetPlayer.CountWingmen then
  begin
    DialogText := FormatText1(TalkShip.LookupTalkText('Talk.Partner.NeedLeadership'), TextHighlightColorTag, '<Ranger>', GetPlayer.Name);
    BuildStandardChoices(True);
    Exit;
  end;
  if (TalkShip as TRanger).Rank > GetPlayer.Rank then
  begin
    DialogText := FormatText1(TalkShip.LookupTalkText('Talk.Partner.YouNeedInMoreRank'), TextHighlightColorTag, '<Ranger>', GetPlayer.Name);
    BuildStandardChoices(True);
    Exit;
  end;
  if TalkShip.BuildPartnershipOfferResponse(GetPlayer, Response, PartnerOfferAmount) then
    DialogText := FormatText2(TalkShip.LookupTalkText('Talk.Partner.ComputerSayOk'), TextHighlightColorTag,
      '<Money>', IntToStr(PartnerOfferAmount), '<Month>', IntToStr(TalkShip.CalculatePartnershipMonths(PartnerOfferAmount, GetPlayer)))
  else DialogText := FormatText1(TalkShip.LookupTalkText('Talk.Partner.ComputerSayNo'), TextHighlightColorTag, '<Money>', IntToStr(PartnerOfferAmount));
  ClearChoices(False);
  if TalkShip.BuildPartnershipOfferResponse(GetPlayer, Response, PartnerOfferAmount) then
    AddChoice('- ' + GetPlayer.LookupTalkText('Talk.Partner.PlayerOk'), 0, AcceptPartnerOffer, 0);
  if PartnerOfferAmount div 2 > 0 then AddChoice('- ' + GetPlayer.LookupTalkText('Talk.Partner.PlayerLess'), 0, HalvePartnerOffer, 0);
  if GetPlayer.Money > PartnerOfferAmount then AddChoice('- ' + GetPlayer.LookupTalkText('Talk.Partner.PlayerMore'), 0, DoublePartnerOffer, 0);
  AddChoice('- ' + GetPlayer.LookupTalkText('Talk.Cancel'), 0, ShowGreeting, 0);
end;
{ @end $5E4788 }

{ @routine $5E4EE0 TfTalk_AcceptPartnerOffer }
procedure TfTalk.AcceptPartnerOffer(Action: Cardinal);
begin
  if TalkShip.AcceptPartnershipOffer(GetPlayer, DialogText, PartnerOfferAmount) then SoundManager.PlaySound('Sound.Sell');
  BuildStandardChoices(True);
end;
{ @end $5E4EE0 }

{ @routine $5E4F44 TfTalk_HalvePartnerOffer }
procedure TfTalk.HalvePartnerOffer(Action: Cardinal);
begin
  PartnerOfferAmount := PartnerOfferAmount div 2;
  ShowPartnerOffer(0);
end;
{ @end $5E4F44 }

{ @routine $5E4F64 TfTalk_DoublePartnerOffer }
procedure TfTalk.DoublePartnerOffer(Action: Cardinal);
begin
  if GetPlayer.Money < PartnerOfferAmount * 2 then PartnerOfferAmount := GetPlayer.Money
  else PartnerOfferAmount := PartnerOfferAmount * 2;
  ShowPartnerOffer(0);
end;
{ @end $5E4F64 }

{ @routine $5E4FA8 TfTalk_OrderPartnerFollow }
procedure TfTalk.OrderPartnerFollow(Action: Cardinal);
begin
  TalkShip.OrderFollowShip(GetPlayer, follow_close, True);
  DialogText := TalkShip.LookupTalkText('Talk.Partner.ComputerAgreeFlyToMe');
  if GetPlayer.CountPartnersInNormalSpace > 1 then
  begin
    DialogText := DialogText + #13#10;
    DialogText := DialogText + TalkShip.LookupTalkText('Talk.Partner.IsOrderForAll');
    ClearChoices(False);
    AddChoice('- ' + GetPlayer.LookupTalkText('Talk.Partner.OrderForAll'), 0, ApplyOrderToAllPartners, 0);
    AddChoice('- ' + GetPlayer.LookupTalkText('Talk.Partner.OrderForYou'), 0, ExitPartnerConversation, 0);
  end
  else
  begin
    ClearChoices(False);
    AddChoice('- ' + GetPlayer.LookupTalkText('Talk.Exit'), 0, FastExit, 0);
  end;
end;
{ @end $5E4FA8 }

{ @routine $5E5244 TfTalk_OrderPartnerLand }
procedure TfTalk.OrderPartnerLand(Action: Cardinal);
var
  Name: WideString;
begin
  TalkShip.OrderLanding(GetPlayer.OrderTarget, True);
  if GetPlayer.OrderTarget is TPlanet then Name := (GetPlayer.OrderTarget as TPlanet).Name
  else if GetPlayer.OrderTarget is TRuins then Name := (GetPlayer.OrderTarget as TRuins).GetColoredFullName('');
  DialogText := FormatText1(TalkShip.LookupTalkText('Talk.Partner.ComputerAgreeLandingToObject'), TextHighlightColorTag, '<ObjectName>', Name);
  if GetPlayer.CountPartnersInNormalSpace > 1 then
  begin
    DialogText := DialogText + #13#10;
    DialogText := DialogText + TalkShip.LookupTalkText('Talk.Partner.IsOrderForAll');
    ClearChoices(False);
    AddChoice('- ' + GetPlayer.LookupTalkText('Talk.Partner.OrderForAll'), 0, ApplyOrderToAllPartners, 0);
    AddChoice('- ' + GetPlayer.LookupTalkText('Talk.Partner.OrderForYou'), 0, ExitPartnerConversation, 0);
  end
  else
  begin
    ClearChoices(False);
    AddChoice('- ' + GetPlayer.LookupTalkText('Talk.Exit'), 0, FastExit, 0);
  end;
end;
{ @end $5E5244 }

{ @routine $5E55D4 TfTalk_OrderPartnerJump }
procedure TfTalk.OrderPartnerJump(Action: Cardinal);
begin
  TalkShip.OrderJump(GetPlayer.OrderTarget as TStar, True);
  DialogText := FormatText1(TalkShip.LookupTalkText('Talk.Partner.ComputerAgreeFlyToStar'), TextHighlightColorTag, '<Star>',
    (GetPlayer.OrderTarget as TStar).Name);
  if GetPlayer.CountPartnersInNormalSpace > 1 then
  begin
    DialogText := DialogText + #13#10;
    DialogText := DialogText + TalkShip.LookupTalkText('Talk.Partner.IsOrderForAll');
    ClearChoices(False);
    AddChoice('- ' + GetPlayer.LookupTalkText('Talk.Partner.OrderForAll'), 0, ApplyOrderToAllPartners, 0);
    AddChoice('- ' + GetPlayer.LookupTalkText('Talk.Partner.OrderForYou'), 0, ExitPartnerConversation, 0);
  end
  else
  begin
    ClearChoices(False);
    AddChoice('- ' + GetPlayer.LookupTalkText('Talk.Exit'), 0, FastExit, 0);
  end;
end;
{ @end $5E55D4 }

{ @routine $5E58F8 TfTalk_OrderPartnerDropCargo }
procedure TfTalk.OrderPartnerDropCargo(Action: Cardinal);
begin
  TalkShip.ChangeRelationToRanger(GetPlayer, -Round(TalkShip.NextRandomInteger(5, 15) / PlanetRaceMarket[TalkShip.PilotRace].PirateRelationFactor));
  if TalkShip.GetRelationLevelToShip(GetPlayer) = relation_level_hostile then TalkShip.ChangeRelationToRanger(GetPlayer, 10);
  if not GetPlayer.CanResolveObjectWithScanner(TalkShip) then
  begin
    DialogText := TalkShip.LookupTalkText('Talk.Partner.ComputerDropCargoNo');
    ClearChoices(False);
    AddChoice('- ' + GetPlayer.LookupTalkText('Talk.Exit'), 0, FastExit, 0);
  end
  else
  begin
    DialogText := TalkShip.LookupTalkText('Talk.Partner.ComputerDropCargoOk');
    TalkShip.DropUnequippedItemsAndGoods;
    BuildStandardChoices(True);
  end;
end;
{ @end $5E58F8 }

{ @routine $5E5B00 TfTalk_ShowPartnerFinances }
procedure TfTalk.ShowPartnerFinances(Action: Cardinal);
begin
  DialogText := TalkShip.LookupTalkText('Talk.Partner.FinancesReport');
  ReplaceTextToken(DialogText, '<Money>', IntToStr(TalkShip.Money), TextHighlightColorTag);
  ClearChoices(False);
  if GetPlayer.Money > 0 then AddChoice('- ' + GetPlayer.LookupTalkText('Talk.Partner.FinancesOfferGift'), 0, ShowPartnerGift, 0);
  AddChoice('- ' + GetPlayer.LookupTalkText('Talk.Partner.FinancesConfirmed'), 0, ShowGreeting, 0);
end;
{ @end $5E5B00 }

{ @routine $5E5D48 TfTalk_ShowPartnerGift }
procedure TfTalk.ShowPartnerGift(Action: Cardinal);
var
  Text: WideString;
begin
  DialogText := TalkShip.LookupTalkText('Talk.Partner.FinancesWaitForGift');
  ClearChoices(False);
  Text := '- ' + GetPlayer.LookupTalkText('Talk.Partner.FinancesSendGift');
  ReplaceTextToken(Text, '<Money>', IntToStr(PartnerGiftAmount), TextHighlightColorTag);
  AddChoice(Text, 0, GivePartnerGift, 0);
  if PartnerGiftAmount div 2 > 0 then AddChoice('- ' + GetPlayer.LookupTalkText('Talk.Partner.PlayerLess'), 0, HalvePartnerGift, 0);
  if GetPlayer.Money > PartnerGiftAmount then AddChoice('- ' + GetPlayer.LookupTalkText('Talk.Partner.PlayerMore'), 0, DoublePartnerGift, 0);
  AddChoice('- ' + GetPlayer.LookupTalkText('Talk.Cancel'), 0, ShowGreeting, 0);
end;
{ @end $5E5D48 }

{ @routine $5E6050 TfTalk_GivePartnerGift }
procedure TfTalk.GivePartnerGift(Action: Cardinal);
var
  Change: Integer;
begin
  SoundManager.PlaySound('Sound.Sell');
  Change := Round((150 * PartnerGiftAmount) / Max(1, TalkShip.Wealth + GetPlayer.Wealth) * PlanetRaceMarket[TalkShip.PilotRace].FriendlyRelationScale);
  Change := Max(0, Min(100, Change));
  TalkShip.ChangeRelationToRanger(GetPlayer, Change);
  GetPlayer.SetMoney(Max(0, GetPlayer.Money - PartnerGiftAmount));
  TalkShip.SetMoney(TalkShip.Money + PartnerGiftAmount);
  DialogText := TalkShip.LookupTalkText('Talk.Partner.FinancesGotGift');
  ReplaceTextToken(DialogText, '<Money>', IntToStr(TalkShip.Money), TextHighlightColorTag);
  BuildStandardChoices(True);
end;
{ @end $5E6050 }

{ @routine $5E6284 TfTalk_HalvePartnerGift }
procedure TfTalk.HalvePartnerGift(Action: Cardinal);
begin
  PartnerGiftAmount := PartnerGiftAmount div 2;
  ShowPartnerGift(0);
end;
{ @end $5E6284 }

{ @routine $5E62A4 TfTalk_DoublePartnerGift }
procedure TfTalk.DoublePartnerGift(Action: Cardinal);
begin
  PartnerGiftAmount := PartnerGiftAmount * 2;
  if GetPlayer.Money < PartnerGiftAmount then PartnerGiftAmount := GetPlayer.Money;
  ShowPartnerGift(0);
end;
{ @end $5E62A4 }

{ @routine $5E62E4 TfTalk_ApplyOrderToAllPartners }
procedure TfTalk.ApplyOrderToAllPartners(Action: Cardinal);
var
  I: Integer;
  Ship: TShip;
begin
  for I := 0 to GetPlayer.CurrentStar.Ships.Count - 1 do
  begin
    Ship := GetPlayer.CurrentStar.Ships[I];
    if (GetPlayer = Ship.PartnerShip) and Ship.InNormalSpace and (GetPlayer <> Ship) and (TalkShip <> Ship) then
    begin
      if GetPlayer = TalkShip.OrderTarget then Ship.OrderFollowShip(GetPlayer, follow_close, True)
      else if TalkShip.Order = order_follow_ship then Ship.SetJointAttackTarget(Ship, TalkShip.OrderTarget as TShip)
      else if TalkShip.Order = order_land then Ship.OrderLanding(GetPlayer.OrderTarget, True)
      else if TalkShip.Order = order_jump then Ship.OrderJump(GetPlayer.OrderTarget as TStar, True);
    end;
  end;
  FastExit(0);
end;
{ @end $5E62E4 }

{ @routine $5E6418 TfTalk_ExitPartnerConversation }
procedure TfTalk.ExitPartnerConversation(Action: Cardinal);
begin
  FastExit(0);
end;
{ @end $5E6418 }

{ @routine $5E6420 TfTalk_OrderTranclucatorFollow }
procedure TfTalk.OrderTranclucatorFollow(Action: Cardinal);
var
  Ship: TTranclucator;
begin
  Ship := TalkShip as TTranclucator;
  Ship.OrderFollowShip(GetPlayer, follow_close, True);
  Ship.FollowOwner := False;
  Ship.SeekItems := False;
  DialogText := TalkShip.LookupTalkText('Talk.Tranclucator.FlyToMe.Ok');
  ClearChoices(False);
  AddTranclucatorGroupChoice;
  AddChoice('- ' + GetPlayer.LookupTalkText('Talk.Exit'), 0, FastExit, 0);
end;
{ @end $5E6420 }

{ @routine $5E6564 TfTalk_OrderTranclucatorReturn }
procedure TfTalk.OrderTranclucatorReturn(Action: Cardinal);
var
  Ship: TTranclucator;
begin
  Ship := TalkShip as TTranclucator;
  Ship.OrderFollowShip(Ship.OwnerShip, follow_min_weapon_range, False);
  Ship.FollowOwner := True;
  Ship.SeekItems := False;
  DialogText := TalkShip.LookupTalkText('Talk.Tranclucator.Return.Ok');
  ClearChoices(False);
  AddTranclucatorGroupChoice;
  AddChoice('- ' + GetPlayer.LookupTalkText('Talk.Exit'), 0, FastExit, 0);
end;
{ @end $5E6564 }

{ @routine $5E66A4 TfTalk_OrderTranclucatorSeekItems }
procedure TfTalk.OrderTranclucatorSeekItems(Action: Cardinal);
var
  Ship: TTranclucator;
begin
  Ship := TalkShip as TTranclucator;
  Ship.FollowOwner := False;
  Ship.SeekItems := True;
  if Ship.CargoFreeSpace > 0 then Ship.TryCollectPreferredFloatingLoot(50);
  DialogText := TalkShip.LookupTalkText('Talk.Tranclucator.SeekItems.Ok');
  ClearChoices(False);
  AddTranclucatorGroupChoice;
  AddChoice('- ' + GetPlayer.LookupTalkText('Talk.Exit'), 0, FastExit, 0);
end;
{ @end $5E66A4 }

{ @routine $5E67E8 TfTalk_CancelTranclucatorSeekItems }
procedure TfTalk.CancelTranclucatorSeekItems(Action: Cardinal);
var
  Ship: TTranclucator;
begin
  Ship := TalkShip as TTranclucator;
  Ship.FollowOwner := False;
  Ship.SeekItems := False;
  Ship.UpdateFreeFlightOrder;
  DialogText := TalkShip.LookupTalkText('Talk.Tranclucator.SeekItems.Cancel');
  ClearChoices(False);
  AddTranclucatorGroupChoice;
  AddChoice('- ' + GetPlayer.LookupTalkText('Talk.Exit'), 0, FastExit, 0);
end;
{ @end $5E67E8 }

{ @routine $5E7350 TfTalk_ShowTranclucatorOptions }
procedure TfTalk.ShowTranclucatorOptions(Action: Cardinal);
var
  Ship: TTranclucator;
  Digit: Cardinal;
  I: Integer;
  Enabled: Boolean;
  Text: WideString;

  // @nested $5E6928 AddTranclucatorCollectionOption
  procedure AddTranclucatorCollectionOption(Kind: Integer); // @addr $5E6928 @calls "0x005E758F"
  var
    Value: Integer;
    Caption: WideString;
  begin
    if Ship.GetCollectionPermission(TTranclucatorCollectionKind(Kind)) then
    begin
      Caption := WrapTextInColor(LocalizedColorText('Talk.Tranclucator.Options.CollectNo'), RedColorTag);
      Value := Kind * 10;
    end
    else
    begin
      Caption := WrapTextInColor(LocalizedColorText('Talk.Tranclucator.Options.CollectYes'), DarkGreenColorTag);
      Value := Kind * 10 + 1;
    end;
    AddChoice('- ' + FormatText1(Caption, TextHighlightColorTag, '<Item>',
      LocalizedColorText(WideString('Talk.Tranclucator.Options.Collect' + IntToStr(Kind)))), Value, ShowTranclucatorOptions, 0);
  end;

  // @nested $5E6BB4 GetTranclucatorCollectionText
  function GetTranclucatorCollectionText: WideString; // @addr $5E6BB4 @calls "0x005E7418"
  var
    Kind: Integer;
  begin
    Result := '';
    for Kind := 1 to 6 do
      if Ship.GetCollectionPermission(TTranclucatorCollectionKind(Kind)) then
      begin
        if Length(Result) > 0 then Result := Result + ', ';
        Result := Result + TalkShip.LookupTalkText(WideString('Talk.Tranclucator.Options.Collect' + IntToStr(Kind)));
      end;
  end;

  // @nested $5E6CB8 AddTranclucatorStorageOption
  procedure AddTranclucatorStorageOption(Kind: Integer); // @addr $5E6CB8 @calls "0x005E75AF"
  var
    Value: Integer;
    Caption: WideString;
  begin
    if Ship.GetStoragePermission(TTranclucatorStorageKind(Kind)) then
    begin
      Caption := WrapTextInColor(LocalizedColorText('Talk.Tranclucator.Options.LandNo'), RedColorTag);
      Value := Kind * 1000;
    end
    else
    begin
      Caption := WrapTextInColor(LocalizedColorText('Talk.Tranclucator.Options.LandYes'), DarkGreenColorTag);
      Value := Kind * 1000 + 100;
    end;
    AddChoice('- ' + FormatText1(Caption, TextHighlightColorTag, '<Land>',
      LocalizedColorText(WideString('Talk.Tranclucator.Options.Land' + IntToStr(Kind)))), Value, ShowTranclucatorOptions, 0);
  end;

  // @nested $5E6F34 GetTranclucatorStorageText
  function GetTranclucatorStorageText: WideString; // @addr $5E6F34 @calls "0x005E74AB"
  var
    Kind: Integer;
  begin
    Result := '';
    for Kind := 1 to 2 do
      if Ship.GetStoragePermission(TTranclucatorStorageKind(Kind)) then
      begin
        if Length(Result) > 0 then Result := Result + ', ';
        Result := Result + TalkShip.LookupTalkText(WideString('Talk.Tranclucator.Options.Land' + IntToStr(Kind)));
      end;
  end;

  // @nested $5E7034 AddTranclucatorArrangeOption
  procedure AddTranclucatorArrangeOption; // @addr $5E7034 @calls "0x005E75BC"
  var
    Value: Integer;
    Caption: WideString;
  begin
    if Ship.AutoArrange then
    begin
      Caption := WrapTextInColor(LocalizedColorText('Talk.Tranclucator.Options.ArrangeNo'), RedColorTag);
      Value := 10000;
    end
    else
    begin
      Caption := WrapTextInColor(LocalizedColorText('Talk.Tranclucator.Options.ArrangeYes'), DarkGreenColorTag);
      Value := 20000;
    end;
    AddChoice('- ' + Caption, Value, ShowTranclucatorOptions, 0);
  end;

  // @nested $5E71EC GetTranclucatorArrangeText
  function GetTranclucatorArrangeText: WideString; // @addr $5E71EC @calls "0x005E7543"
  begin
    Result := '';
    if Ship.AutoArrange then Result := Result + TalkShip.LookupTalkText('Talk.Tranclucator.Options.ArrangeText')
    else Result := Result + TalkShip.LookupTalkText('Talk.Tranclucator.Options.ArrangeBad');
  end;

  // @nested $5E7320 PopTranclucatorOptionDigit
  procedure PopTranclucatorOptionDigit; // @addr $5E7320 @calls "0x005E739B,0x005E73A9,0x005E73BE,0x005E73CC,0x005E73E0"
  begin
    Digit := Action mod 10;
    Action := Action div 10;
  end;
begin
  DialogText := '';
  Ship := TalkShip as TTranclucator;
  PopTranclucatorOptionDigit;
  Enabled := Digit = 1;
  PopTranclucatorOptionDigit;
  Ship.SetCollectionPermission(TTranclucatorCollectionKind(Digit), Enabled);
  PopTranclucatorOptionDigit;
  Enabled := Digit = 1;
  PopTranclucatorOptionDigit;
  Ship.SetStoragePermission(TTranclucatorStorageKind(Digit), Enabled);
  PopTranclucatorOptionDigit;
  if Digit = 2 then Ship.AutoArrange := True
  else if Digit = 1 then Ship.AutoArrange := False;
  if Ship.GetCargoHook <> nil then Text := GetTranclucatorCollectionText else Text := '';
  if Text = '' then Text := '---';
  ExpandLocalizedTextMarkup(Text);
  DialogText := DialogText + FormatText1(LocalizedColorText('Talk.Tranclucator.Options.CollectText'), TextHighlightColorTag, '<List>', Text);
  DialogText := DialogText + #13#10;
  if Ship.GetCargoHook <> nil then Text := GetTranclucatorStorageText else Text := '';
  if Length(Text) > 0 then
  begin
    ExpandLocalizedTextMarkup(Text);
    DialogText := DialogText + FormatText1(LocalizedColorText('Talk.Tranclucator.Options.LandText'), TextHighlightColorTag, '<List>', Text);
  end
  else DialogText := DialogText + LocalizedColorText('Talk.Tranclucator.Options.LandBad');
  DialogText := DialogText + #13#10;
  Text := GetTranclucatorArrangeText;
  ExpandLocalizedTextMarkup(Text);
  DialogText := DialogText + Text;
  RememberChoiceScroll;
  ClearChoices(True);
  if Ship.GetCargoHook <> nil then
    for I := 1 to 6 do AddTranclucatorCollectionOption(I);
  if Ship.GetCargoHook <> nil then
    for I := 1 to 2 do AddTranclucatorStorageOption(I);
  AddTranclucatorArrangeOption;
  AddChoice('- ' + LocalizedColorText('Talk.Tranclucator.Options.PlayerBack'), 0, ShowGreeting, 0);
end;
{ @end $5E7350 }

{ @routine $5E77B8 TfTalk_OrderTranclucatorDropCargo }
procedure TfTalk.OrderTranclucatorDropCargo(Action: Cardinal);
var
  Ship: TTranclucator;
begin
  Ship := TalkShip as TTranclucator;
  Ship.FollowOwner := False;
  Ship.SeekItems := False;
  Ship.DropUnequippedItemsAndGoods;
  Ship.UpdateFreeFlightOrder;
  DialogText := TalkShip.LookupTalkText('Talk.Tranclucator.DropCargo.Ok');
  ClearChoices(False);
  AddChoice('- ' + GetPlayer.LookupTalkText('Talk.Exit'), 0, FastExit, 0);
end;
{ @end $5E77B8 }

{ @routine $5E78F4 TfTalk_OrderTranclucatorLand }
procedure TfTalk.OrderTranclucatorLand(Action: Cardinal);
var
  Name: WideString;
  Ship: TTranclucator;
begin
  Ship := TalkShip as TTranclucator;
  Ship.FollowOwner := False;
  Ship.SeekItems := False;
  Ship.StoreOnLanding := False;
  Ship.OrderLanding(GetPlayer.OrderTarget, True);
  if GetPlayer.OrderTarget is TPlanet then Name := (GetPlayer.OrderTarget as TPlanet).Name
  else if GetPlayer.OrderTarget is TRuins then Name := (GetPlayer.OrderTarget as TRuins).GetColoredFullName('');
  DialogText := FormatText1(TalkShip.LookupTalkText('Talk.Tranclucator.AgreeLandingToObject'), TextHighlightColorTag, '<ObjectName>', Name);
  ClearChoices(False);
  AddTranclucatorGroupChoice;
  AddChoice('- ' + GetPlayer.LookupTalkText('Talk.Exit'), 0, FastExit, 0);
end;
{ @end $5E78F4 }

{ @routine $5E7B34 TfTalk_OrderTranclucatorStoreCargo }
procedure TfTalk.OrderTranclucatorStoreCargo(Action: Cardinal);
var
  Name: WideString;
  Ship: TTranclucator;
begin
  Ship := TalkShip as TTranclucator;
  Ship.FollowOwner := False;
  Ship.SeekItems := False;
  Ship.StoreOnLanding := True;
  Ship.OrderLanding(GetPlayer.OrderTarget, True);
  if GetPlayer.OrderTarget is TShip then Name := (GetPlayer.OrderTarget as TShip).Name
  else Name := (GetPlayer.OrderTarget as TPlanet).Name;
  DialogText := FormatText1(TalkShip.LookupTalkText('Talk.Tranclucator.AgreeLandingToStorage'), TextHighlightColorTag, '<ObjectName>', Name);
  ClearChoices(False);
  AddTranclucatorGroupChoice;
  AddChoice('- ' + GetPlayer.LookupTalkText('Talk.Exit'), 0, FastExit, 0);
end;
{ @end $5E7B34 }

{ @routine $5E7D5C TfTalk_AddTranclucatorGroupChoice }
procedure TfTalk.AddTranclucatorGroupChoice;
var
  Ship: TShip;
  I: Integer;
begin
  for I := 0 to TalkShip.CurrentStar.Ships.Count - 1 do
  begin
    Ship := TalkShip.CurrentStar.Ships[I];
    if not ((Ship is TTranclucator) and (Ship <> TalkShip) and ((Ship as TTranclucator).OwnerShip = GetPlayer) and Ship.InNormalSpace) then Continue;
    AddChoice('- ' + GetPlayer.LookupTalkText('Talk.Tranclucator.OrderForAll'), 0, ApplyOrderToAllTranclucators, 0);
    Break;
  end;
end;
{ @end $5E7D5C }

{ @routine $5E7EAC TfTalk_ApplyOrderToAllTranclucators }
procedure TfTalk.ApplyOrderToAllTranclucators(Action: Cardinal);
var
  Current, Target: TTranclucator;
  Ship: TShip;
  I: Integer;
begin
  Current := TalkShip as TTranclucator;
  for I := 0 to Current.CurrentStar.Ships.Count - 1 do
  begin
    Ship := Current.CurrentStar.Ships[I];
    if (Ship is TTranclucator) and (Ship <> Current) and ((Ship as TTranclucator).OwnerShip = GetPlayer) and Ship.InNormalSpace then
    begin
      Target := TTranclucator(Ship);
      Target.FollowOwner := Current.FollowOwner;
      Target.SeekItems := Current.SeekItems;
      Target.StoreOnLanding := Current.StoreOnLanding;
      Target.Order := Current.Order;
      Target.OrderStateData := Current.OrderStateData;
      Target.OrderTarget := Current.OrderTarget;
      Target.OrderDestination := Current.OrderDestination;
      Target.OrderAbsolute := Current.OrderAbsolute;
      if Current.OrderTarget = Current.EnemyShip then Target.EnemyShip := Current.EnemyShip;
      if Target.SeekItems then
      begin
        if Current.CargoFreeSpace > 0 then Target.TryCollectPreferredFloatingLoot(50)
        else Target.UpdateFreeFlightOrder;
      end;
    end;
  end;
  FastExit(0);
end;
{ @end $5E7EAC }

{ @routine $5E8008 TfTalk_ShowPiratePartnerOffer }
procedure TfTalk.ShowPiratePartnerOffer(Action: Cardinal);
var
  Response: WideString;
begin
  if TalkShip.RelationToShip(GetPlayer) < 45 then
  begin
    DialogText := TalkShip.LookupTalkText('Talk.Pirate.Suspect');
    BuildStandardChoices(True);
    Exit;
  end;
  if TalkShip.PartnerShip <> nil then
  begin
    DialogText := FormatText1(TalkShip.LookupTalkText('Talk.Pirate.AlreadyHavePartner'), TextHighlightColorTag, '<Partner>', (TalkShip.PartnerShip as TRanger).Name);
    BuildStandardChoices(True);
    Exit;
  end;
  if (GetPlayer.GetMaxPiratePartners <= GetPlayer.PiratePartners.Count) or
    (GetPlayer.GetEffectiveSkillLevel(skill_leadership) <= GetPlayer.CountWingmen) or
    ((TalkShip is TPirate) and (TalkShip.OwnerId = owner_pirate) and ((TalkShip as TPirate).PirateRank > GetPlayer.PirateRank)) then
  begin
    DialogText := FormatText1(TalkShip.LookupTalkText('Talk.Pirate.NeedPirate'), TextHighlightColorTag, '<Ranger>', GetPlayer.Name);
    BuildStandardChoices(True);
    Exit;
  end;
  if TalkShip.BuildPartnershipOfferResponse(GetPlayer, Response, PartnerOfferAmount) then
    DialogText := FormatText2(TalkShip.LookupTalkText('Talk.Partner.ComputerSayOk'), TextHighlightColorTag,
      '<Money>', IntToStr(PartnerOfferAmount), '<Month>', IntToStr(TalkShip.CalculatePartnershipMonths(PartnerOfferAmount, GetPlayer)))
  else DialogText := FormatText1(TalkShip.LookupTalkText('Talk.Pirate.ComputerSayNo'), TextHighlightColorTag, '<Money>', IntToStr(PartnerOfferAmount));
  ClearChoices(False);
  if TalkShip.BuildPartnershipOfferResponse(GetPlayer, Response, PartnerOfferAmount) then
    AddChoice('- ' + GetPlayer.LookupTalkText('Talk.Pirate.PlayerOk'), 0, AcceptPiratePartnerOffer, 0);
  if PartnerOfferAmount div 2 > 0 then AddChoice('- ' + GetPlayer.LookupTalkText('Talk.Pirate.PlayerLess'), 0, HalvePiratePartnerOffer, 0);
  if GetPlayer.Money > PartnerOfferAmount then AddChoice('- ' + GetPlayer.LookupTalkText('Talk.Pirate.PlayerMore'), 0, DoublePiratePartnerOffer, 0);
  AddChoice('- ' + GetPlayer.LookupTalkText('Talk.Cancel'), 0, ShowGreeting, 0);
end;
{ @end $5E8008 }

{ @routine $5E8668 TfTalk_AcceptPiratePartnerOffer }
procedure TfTalk.AcceptPiratePartnerOffer(Action: Cardinal);
begin
  if TalkShip.AcceptPartnershipOffer(GetPlayer, DialogText, PartnerOfferAmount) then
  begin
    SoundManager.PlaySound('Sound.Sell');
    GetPlayer.PiratePartners.Add(TalkShip);
  end;
  BuildStandardChoices(True);
end;
{ @end $5E8668 }

{ @routine $5E86E4 TfTalk_HalvePiratePartnerOffer }
procedure TfTalk.HalvePiratePartnerOffer(Action: Cardinal);
begin
  PartnerOfferAmount := PartnerOfferAmount div 2;
  ShowPiratePartnerOffer(0);
end;
{ @end $5E86E4 }

{ @routine $5E8704 TfTalk_DoublePiratePartnerOffer }
procedure TfTalk.DoublePiratePartnerOffer(Action: Cardinal);
begin
  if GetPlayer.Money < PartnerOfferAmount * 2 then PartnerOfferAmount := GetPlayer.Money
  else PartnerOfferAmount := PartnerOfferAmount * 2;
  ShowPiratePartnerOffer(0);
end;
{ @end $5E8704 }

{ @routine $5E8748 TfTalk_ShowPirateAttackTargets }
procedure TfTalk.ShowPirateAttackTargets(Action: Cardinal);
var
  I: Integer;
  Ship: TShip;
  RadarRangeSquared: Integer;
  ReservedFlag: Boolean;
  FollowMode: TFollowMode;
begin
  DialogText := TalkShip.LookupTalkText('Talk.Pirate.AttackList');
  ClearChoices(False);
  ReservedFlag := False;
  FollowMode := TFollowMode(Byte(ReservedFlag));
  RadarRangeSquared := GetPlayer.GetRadarRange * GetPlayer.GetRadarRange;
  for I := 0 to GetPlayer.CurrentStar.Ships.Count - 1 do
  begin
    Ship := GetPlayer.CurrentStar.Ships[I];
    if ((TalkShip.OrderTarget <> Ship) or (TalkShip.Order <> order_follow_ship) or (TalkShip.OrderStateData = Ord(FollowMode))) and
      (GetPlayer <> Ship) and (TalkShip <> Ship) and (GetPlayer <> Ship.PartnerShip) and Ship.InNormalSpace then
      if (RadarRangeSquared > PointDistanceSquared(GetPlayer.Position, Ship.Position)) and not (Ship.TypeId in [station_ranger_center..station_custom]) and
        ((Ship.OwnerId <> owner_dominator) or ((TalkShip.OwnerId = owner_pirate) and (Galaxy.CoalitionDefeatedTurn <> 0))) then
        AddChoice('- ' + Ship.GetFullName(' ') + GetLocalObjectLink(Ship, False), Integer(Ship), OrderPiratePartnerAttack, Integer(Ship));
  end;
  AddChoice('- ' + GetPlayer.LookupTalkText('Talk.Pirate.Back'), 0, ShowGreeting, 0);
end;
{ @end $5E8748 }

{ @routine $5E89D0 TfTalk_OrderPiratePartnerAttack }
procedure TfTalk.OrderPiratePartnerAttack(Action: Cardinal);
var
  Target: TShip;
begin
  Target := TShip(Action);
  TalkShip.SetJointAttackTarget(TalkShip, Target);
  DialogText := FormatText1(TalkShip.LookupTalkText('Talk.Pirate.AttackShipOk'), TextHighlightColorTag, '<ShipName>', Target.GetFullName(' '));
  if GetPlayer.CountPartnersInNormalSpace > 1 then
  begin
    DialogText := DialogText + #13#10 + TalkShip.LookupTalkText('Talk.Partner.IsOrderForAll');
    ClearChoices(False);
    AddChoice('- ' + GetPlayer.LookupTalkText('Talk.Pirate.OrderForAll'), 0, ApplyOrderToAllPartners, 0);
    AddChoice('- ' + GetPlayer.LookupTalkText('Talk.Pirate.OrderForYou'), 0, ExitPartnerConversation, 0);
  end
  else
  begin
    ClearChoices(False);
    AddChoice('- ' + GetPlayer.LookupTalkText('Talk.Exit'), 0, FastExit, 0);
  end;
end;
{ @end $5E89D0 }

{ @routine $5E8CD4 TfTalk_OrderPiratePartnerFollow }
procedure TfTalk.OrderPiratePartnerFollow(Action: Cardinal);
begin
  TalkShip.OrderFollowShip(GetPlayer, follow_close, True);
  DialogText := TalkShip.LookupTalkText('Talk.Pirate.ComputerAgreeFlyToMe');
  if GetPlayer.CountPartnersInNormalSpace > 1 then
  begin
    DialogText := DialogText + #13#10 + TalkShip.LookupTalkText('Talk.Partner.IsOrderForAll');
    ClearChoices(False);
    AddChoice('- ' + GetPlayer.LookupTalkText('Talk.Pirate.OrderForAll'), 0, ApplyOrderToAllPartners, 0);
    AddChoice('- ' + GetPlayer.LookupTalkText('Talk.Pirate.OrderForYou'), 0, ExitPartnerConversation, 0);
  end
  else
  begin
    ClearChoices(False);
    AddChoice('- ' + GetPlayer.LookupTalkText('Talk.Exit'), 0, FastExit, 0);
  end;
end;
{ @end $5E8CD4 }

{ @routine $5E8F68 TfTalk_OrderPiratePartnerLand }
procedure TfTalk.OrderPiratePartnerLand(Action: Cardinal);
var
  Name: WideString;
  Relation: Byte;
begin
  if GetPlayer.OrderTarget is TRuins then
  begin
    Name := (GetPlayer.OrderTarget as TRuins).GetColoredFullName('');
    Relation := (GetPlayer.OrderTarget as TRuins).RelationToShip(TalkShip);
  end
  else
  begin
    Name := (GetPlayer.OrderTarget as TPlanet).Name;
    Relation := (GetPlayer.OrderTarget as TPlanet).RelationToShip(TalkShip);
  end;
  if Relation < RelationBadMin then
    DialogText := FormatText1(TalkShip.LookupTalkText('Talk.Pirate.ComputerDisagreeLandingToObject'), TextHighlightColorTag, '<ObjectName>', Name)
  else
  begin
    TalkShip.OrderLanding(GetPlayer.OrderTarget, True);
    DialogText := FormatText1(TalkShip.LookupTalkText('Talk.Pirate.ComputerAgreeLandingToObject'), TextHighlightColorTag, '<ObjectName>', Name);
  end;
  if GetPlayer.CountPartnersInNormalSpace > 1 then
  begin
    DialogText := DialogText + #13#10 + TalkShip.LookupTalkText('Talk.Partner.IsOrderForAll');
    ClearChoices(False);
    AddChoice('- ' + GetPlayer.LookupTalkText('Talk.Pirate.OrderForAll'), 0, ApplyOrderToAllPartners, 0);
    AddChoice('- ' + GetPlayer.LookupTalkText('Talk.Pirate.OrderForYou'), 0, ExitPartnerConversation, 0);
  end
  else
  begin
    ClearChoices(False);
    AddChoice('- ' + GetPlayer.LookupTalkText('Talk.Exit'), 0, FastExit, 0);
  end;
end;
{ @end $5E8F68 }

{ @routine $5E93B8 TfTalk_OrderPiratePartnerJump }
procedure TfTalk.OrderPiratePartnerJump(Action: Cardinal);
begin
  if ((GetPlayer.OrderTarget as TStar).CountPlanetsByOwner(owner_dominator) > 0) and
    ((TalkShip.OwnerId <> owner_pirate) or (Galaxy.CoalitionDefeatedTurn = 0)) then
  begin
    DialogText := FormatText1(TalkShip.LookupTalkText('Talk.Pirate.ComputerDisagreeFlyToStar'), TextHighlightColorTag, '<Star>',
      (GetPlayer.OrderTarget as TStar).Name);
    ClearChoices(False);
    AddChoice('- ' + GetPlayer.LookupTalkText('Talk.Pirate.Back'), 0, ShowGreeting, 0);
  end
  else
  begin
    TalkShip.OrderJump(GetPlayer.OrderTarget as TStar, True);
    DialogText := FormatText1(TalkShip.LookupTalkText('Talk.Pirate.ComputerAgreeFlyToStar'), TextHighlightColorTag, '<Star>',
      (GetPlayer.OrderTarget as TStar).Name);
    if GetPlayer.CountPartnersInNormalSpace > 1 then
    begin
      DialogText := DialogText + #13#10 + TalkShip.LookupTalkText('Talk.Partner.IsOrderForAll');
      ClearChoices(False);
      AddChoice('- ' + GetPlayer.LookupTalkText('Talk.Pirate.OrderForAll'), 0, ApplyOrderToAllPartners, 0);
      AddChoice('- ' + GetPlayer.LookupTalkText('Talk.Pirate.OrderForYou'), 0, ExitPartnerConversation, 0);
    end
    else
    begin
      ClearChoices(False);
      AddChoice('- ' + GetPlayer.LookupTalkText('Talk.Exit'), 0, FastExit, 0);
    end;
  end;
end;
{ @end $5E93B8 }

{ @routine $5E9828 TfTalk_ShowPiratePartnerFinances }
procedure TfTalk.ShowPiratePartnerFinances(Action: Cardinal);
begin
  DialogText := TalkShip.LookupTalkText('Talk.Pirate.FinancesReport');
  ReplaceTextToken(DialogText, '<Money>', IntToStr(TalkShip.Money), TextHighlightColorTag);
  ClearChoices(False);
  if GetPlayer.Money > 0 then AddChoice('- ' + GetPlayer.LookupTalkText('Talk.Pirate.FinancesOfferGift'), 0, ShowPiratePartnerGift, 0);
  AddChoice('- ' + GetPlayer.LookupTalkText('Talk.Pirate.FinancesConfirmed'), 0, ShowGreeting, 0);
end;
{ @end $5E9828 }

{ @routine $5E9A68 TfTalk_ShowPiratePartnerGift }
procedure TfTalk.ShowPiratePartnerGift(Action: Cardinal);
var
  Text: WideString;
begin
  DialogText := TalkShip.LookupTalkText('Talk.Pirate.FinancesWaitForGift');
  ClearChoices(False);
  Text := '- ' + GetPlayer.LookupTalkText('Talk.Pirate.FinancesSendGift');
  ReplaceTextToken(Text, '<Money>', IntToStr(PartnerGiftAmount), TextHighlightColorTag);
  AddChoice(Text, 0, GivePiratePartnerGift, 0);
  if PartnerGiftAmount div 2 > 0 then AddChoice('- ' + GetPlayer.LookupTalkText('Talk.Pirate.PlayerLess'), 0, HalvePiratePartnerGift, 0);
  if GetPlayer.Money > PartnerGiftAmount then AddChoice('- ' + GetPlayer.LookupTalkText('Talk.Pirate.PlayerMore'), 0, DoublePiratePartnerGift, 0);
  AddChoice('- ' + GetPlayer.LookupTalkText('Talk.Cancel'), 0, ShowGreeting, 0);
end;
{ @end $5E9A68 }

{ @routine $5E9D6C TfTalk_GivePiratePartnerGift }
procedure TfTalk.GivePiratePartnerGift(Action: Cardinal);
var
  Change: Integer;
begin
  SoundManager.PlaySound('Sound.Sell');
  if TalkShip is TNormalShip then
    Change := Round((150 * PartnerGiftAmount) / Max(1, TalkShip.Wealth + GetPlayer.Wealth) * PlanetRaceMarket[TalkShip.PilotRace].FriendlyRelationScale)
  else Change := Round((150 * PartnerGiftAmount) / Max(1, TalkShip.Wealth + GetPlayer.Wealth));
  Change := Max(0, Min(100, Change));
  TalkShip.ChangeRelationToRanger(GetPlayer, Change);
  GetPlayer.SetMoney(Max(0, GetPlayer.Money - PartnerGiftAmount));
  TalkShip.SetMoney(TalkShip.Money + PartnerGiftAmount);
  DialogText := TalkShip.LookupTalkText('Talk.Pirate.FinancesGotGift');
  ReplaceTextToken(DialogText, '<Money>', IntToStr(TalkShip.Money), TextHighlightColorTag);
  BuildStandardChoices(True);
end;
{ @end $5E9D6C }

{ @routine $5E9FFC TfTalk_HalvePiratePartnerGift }
procedure TfTalk.HalvePiratePartnerGift(Action: Cardinal);
begin
  PartnerGiftAmount := PartnerGiftAmount div 2;
  ShowPiratePartnerGift(0);
end;
{ @end $5E9FFC }

{ @routine $5EA01C TfTalk_DoublePiratePartnerGift }
procedure TfTalk.DoublePiratePartnerGift(Action: Cardinal);
begin
  PartnerGiftAmount := PartnerGiftAmount * 2;
  if GetPlayer.Money < PartnerGiftAmount then PartnerGiftAmount := GetPlayer.Money;
  ShowPiratePartnerGift(0);
end;
{ @end $5EA01C }

{ @routine $5EA05C TfTalk_ShowPartnerDismissal }
procedure TfTalk.ShowPartnerDismissal(Action: Cardinal);
var
  Prefix: WideString;
begin
  if TalkShip.TypeId = ship_pirate then Prefix := 'Pirate' else Prefix := 'Partner';
  DialogText := TalkShip.LookupTalkText('Talk.' + Prefix + '.ComputerDismissQuestion');
  ClearChoices(False);
  AddChoice('- ' + GetPlayer.LookupTalkText('Talk.' + Prefix + '.PlayerDismissNo'), 1, ShipDismissAct, 0);
  AddChoice('- ' + GetPlayer.LookupTalkText('Talk.' + Prefix + '.PlayerDismissGood'), 2, ShipDismissAct, 0);
  AddChoice('- ' + GetPlayer.LookupTalkText('Talk.' + Prefix + '.PlayerDismissBad'), 3, ShipDismissAct, 0);
  AddChoice('- ' + GetPlayer.LookupTalkText('Talk.Exit'), 0, FastExit, 0);
end;
{ @end $5EA05C }

{ @routine $5EA350 TfTalk_ShipDismissAct }
procedure TfTalk.ShipDismissAct(Action: Cardinal);
var
  Prefix: WideString;
begin
  if TalkShip.TypeId = ship_pirate then Prefix := 'Pirate' else Prefix := 'Partner';
  case Action of
    1: DialogText := TalkShip.LookupTalkText('Talk.' + Prefix + '.ComputerDismissNo');
    2:
      begin
        if (TalkShip.Order = order_follow_ship) and (TalkShip.OrderTarget = TalkShip.PartnerShip) then TalkShip.OrderNone(False);
        TalkShip.PartnerShip := nil;
        DialogText := TalkShip.LookupTalkText('Talk.' + Prefix + '.ComputerDismissGood');
      end;
    3:
      begin
        TalkShip.PartnerShip := nil;
        TalkShip.ChangeRelationToRanger(GetPlayer, 10);
        TalkShip.EnemyShip := GetPlayer;
        TalkShip.EngageEnemyShip;
        DialogText := TalkShip.LookupTalkText('Talk.' + Prefix + '.ComputerDismissBad');
      end;
  else RaiseWideMessage(WideString('ShipDismissAct: invalid data = ' + IntToStr(Int64(Action))));
  end;
  ClearChoices(False);
  AddChoice('- ' + GetPlayer.LookupTalkText('Talk.Exit'), 0, FastExit, 0);
end;
{ @end $5EA350 }

{ @routine $5EA6B8 TfTalk_RunDominatorProgram }
procedure TfTalk.RunDominatorProgram(Action: Cardinal);
var ProgramIndex: TProgramIndex; Remaining: Integer;
begin
  ProgramIndex := TProgramIndex(Action);
  Remaining := GetPlayer.ProgramCounts[ProgramIndex] - 1;
  GetPlayer.ProgramCounts[ProgramIndex] := Remaining;
  SysUtils.Sleep(1);
  if (GetPlayer.ProgramCounts[ProgramIndex] <> Remaining) and not GR_Main.CCInterface.GetTamperDetected then
    GR_Main.CCInterface.SetTamperDetected(True);
  if (TalkShip as TKling).KlingType in [dominator_boss, dominator_bertor] then
  begin
    DialogText := TalkShip.LookupTalkText('Talk.Dominator.ProgrammNo');
    (TalkShip as TKling).DetectAttackingPlayer(GetPlayer);
    ClearChoices(False);
    AddChoice('- ' + GetPlayer.LookupTalkText('Talk.Exit'), 0, FastExit, 0);
    Exit;
  end;

  DialogText := TalkShip.LookupTalkText('Talk.Dominator.ProgrammOk');
  ReplaceTextToken(DialogText, '<Name>', GetPlayer.GetProgramName(ProgramIndex), TextHighlightColorTag);
  (TalkShip as TKling).ActiveProgramAppliedTurn := Galaxy.CurrentTurn;
  (TalkShip as TKling).ActiveProgramId := ProgramIndex;
  Inc(GetPlayer.AchievementStats.SuccessfulDominatorHacks);
  TrySetAchievementProgress('HACKER', GetPlayer.AchievementStats.SuccessfulDominatorHacks);
  case (TalkShip as TKling).ActiveProgramId of
    program_shipwreck: TalkShip.DropItemsForDominatorProgram(SeededRandomIntRange(1, 3, Galaxy.CurrentTurn));
    program_self_destruction: TalkShip.DestroyQueued := True;
    program_disconnection:
      begin
        TalkShip.OrderNone(False);
        TalkShip.ClearWeaponTargets(nil);
      end;
  end;
  (TalkShip as TKling).DetectAttackingPlayer(GetPlayer);
  BuildStandardChoices(True);
end;
{ @end $5EA6B8 }

{ @routine $5EAA38 TfTalk_ShowDominatorGreeting }
procedure TfTalk.ShowDominatorGreeting(Action: Cardinal);
begin
  DialogText := TalkShip.LookupTalkText('Talk.Dominator.Hi' + DominatorSeriesNames[(TalkShip as TKling).DominatorSeries]);
  BuildStandardChoices(True);
end;
{ @end $5EAA38 }

{ @routine $5EAAF8 TfTalk_ShowDominatorPeace }
procedure TfTalk.ShowDominatorPeace(Action: Cardinal);
begin
  DialogText := TalkShip.LookupTalkText('Talk.Dominator.Peace' + DominatorSeriesNames[(TalkShip as TKling).DominatorSeries]);
  BuildStandardChoices(True);
end;
{ @end $5EAAF8 }

{ @routine $5EABC0 TfTalk_ShowDominatorGoods }
procedure TfTalk.ShowDominatorGoods(Action: Cardinal);
begin
  DialogText := TalkShip.LookupTalkText('Talk.Dominator.Goods' + DominatorSeriesNames[(TalkShip as TKling).DominatorSeries]);
  BuildStandardChoices(True);
end;
{ @end $5EABC0 }

{ @routine $5EAC88 TfTalk_ShowDominatorCommand }
procedure TfTalk.ShowDominatorCommand(Action: Cardinal);
begin
  DialogText := TalkShip.LookupTalkText('Talk.Dominator.Command' + DominatorSeriesNames[(TalkShip as TKling).DominatorSeries]);
  BuildStandardChoices(True);
end;
{ @end $5EAC88 }

{ @routine $5EAD54 TfTalk_AddImmediateAttackChoices }
function TfTalk.AddImmediateAttackChoices: Boolean;
var I, J: Integer; Ship: TShip; RadarRangeSquared: Integer; Weapon: TWeapon;
begin
  Result := False;
  RadarRangeSquared := GetPlayer.GetRadarRange * GetPlayer.GetRadarRange;
  for I := 0 to GetPlayer.CurrentStar.Ships.Count - 1 do
  begin
    Ship := GetPlayer.CurrentStar.Ships[I];
    if not (Ship.TargetingRestriction in [1, 2]) then
    begin
      if (TalkShip.OrderTarget = Ship) and (TalkShip.GetRelationLevelToShip(Ship) = relation_level_hostile) and
        ((GetPlayer.OrderTarget = Ship) or (PendingPlayerFollowTarget = Ship)) and
        (GetPlayer.GetRelationLevelToShip(Ship) = relation_level_hostile) then
      begin
        Result := True;
        Continue;
      end;
      if (GetPlayer <> Ship) and (TalkShip <> Ship) and Ship.InNormalSpace and
        (RadarRangeSquared > PointDistanceSquared(GetPlayer.Position, Ship.Position)) then
      begin
        if (Ship.GetRelationLevelToShip(GetPlayer) = relation_level_hostile) and
          (((GetPlayer = Ship.OrderTarget) and (Ship.TypeId <> ship_dominator)) or (GetPlayer.OrderTarget = Ship)) then
        begin
          AddChoice('- ' + ReplaceColoredToken(GetPlayer.LookupTalkText('Talk.Attack.PlayerSend'), '<Target>', Ship.GetFullName(' '), '') + GetLocalObjectLink(Ship, False), Integer(Ship), RequestAttackTarget, 0);
          Result := True;
          Continue;
        end;
        if PendingPlayerFollowTarget = Ship then
        begin
          AddChoice('- ' + ReplaceColoredToken(GetPlayer.LookupTalkText('Talk.Attack.PlayerSend'), '<Target>', Ship.GetFullName(' '), '') + GetLocalObjectLink(Ship, False), Integer(Ship), RequestAttackTarget, 0);
          Result := True;
          Continue;
        end;
        for J := 1 to GetPlayer.WeaponCount do
        begin
          Weapon := GetPlayer.Weapons[J];
          if Weapon.Target = Ship then
          begin
            AddChoice('- ' + ReplaceColoredToken(GetPlayer.LookupTalkText('Talk.Attack.PlayerSend'), '<Target>', Ship.GetFullName(' '), '') + GetLocalObjectLink(Ship, False), Integer(Ship), RequestAttackTarget, 0);
            Result := True;
            Break;
          end;
        end;
      end;
    end;
  end;
end;
{ @end $5EAD54 }

{ @routine $5EB100 TfTalk_GetShipGreeting }
function TfTalk.GetShipGreeting: WideString;
begin
  Result := TalkShip.GetGreetingText;
  if Result = '' then RaiseWideMessage('Не найдено приветствие корабля');
end;
{ @end $5EB100 }

{ @routine $5EB16C TfTalk_RunInjectedAnswer }
procedure TfTalk.RunInjectedAnswer(Action: Cardinal);
var
  Text: WideString;
  Injection: PScriptDialogInjection;
  PartCount: Integer;
begin
  Injection := PScriptDialogInjection(Action);
  if Injection.ActionCode <> '' then
  begin
    CurrentScript := Injection.ActionScript;
    ExecuteScriptText(Injection.ActionCode, CurrentScript.InitCode.LocalVar);
  end;
  if Injection.DialogName = '' then FastExit(0)
  else
  begin
    Text := Injection.Answer;
    PartCount := CountDelimitedPartsW(Text, '~');
    if PartCount > 1 then
    begin
      Text := ExtractDelimitedPartW(WideString(LowerCase(AnsiString(Text))), 0, '~');
      if Text = 'snap' then RememberChoiceScroll;
    end;
    ClearChoices(False);
    Injection.Script.PublishCurrentShip(TalkShip);
    CurrentScript.InitCode.LocalVar.GetVar('GAnswerData').SetDword(Injection.AnswerData);
    CurrentScript.CallDialogByVariable(Injection.DialogName);
    if ScriptDialogIndex < 0 then BuildStandardChoices(False)
    else
    begin
      SkipShipScriptAdvance := True;
      CurrentScript.CallDialogMessage(ScriptDialogIndex);
    end;
  end;
end;
{ @end $5EB16C }

{ @routine $5EB320 TfTalk_RunInjectedAnswerKeepingScroll }
procedure TfTalk.RunInjectedAnswerKeepingScroll(Action: Cardinal);
begin
  RememberChoiceScroll;
  RunInjectedAnswer(Action);
end;
{ @end $5EB320 }

{ @routine $5EB33C TfTalk_StartScriptMessage }
procedure TfTalk.StartScriptMessage(Script: TScript);
begin
  ClearChoices(False);
  CurrentScript := Script;
  CurrentScript.CallDialogMessage(ScriptDialogIndex);
end;
{ @end $5EB33C }

{ @routine $5EB364 TfTalk_BuildMilitarySupportChoices }
procedure TfTalk.BuildMilitarySupportChoices;
begin
  ClearChoices(True);
  case TalkShip.PilotRace of
    owner_maloc:
      begin
        AddChoice('- ' + GetPlayer.LookupTalkText('Talk.MilitarySupport.PlayerSendRepairHull'), 0, ShowMilitaryHullRepair, 0);
        AddChoice('- ' + GetPlayer.LookupTalkText('Talk.MilitarySupport.PlayerSendGetBuff'), 0, ShowMilitaryBuff, 0);
      end;
    owner_peleng:
      begin
        AddChoice('- ' + GetPlayer.LookupTalkText('Talk.MilitarySupport.PlayerSendRepairHull'), 0, ShowMilitaryHullRepair, 0);
        AddChoice('- ' + GetPlayer.LookupTalkText('Talk.MilitarySupport.PlayerSendSellRemains'), 0, ShowMilitaryRemains, 0);
      end;
    owner_human:
      begin
        AddChoice('- ' + GetPlayer.LookupTalkText('Talk.MilitarySupport.PlayerSendSellRemains'), 0, ShowMilitaryRemains, 0);
        AddChoice('- ' + GetPlayer.LookupTalkText('Talk.MilitarySupport.PlayerSendGetBuff'), 0, ShowMilitaryBuff, 0);
      end;
    owner_feyan:
      begin
        AddChoice('- ' + GetPlayer.LookupTalkText('Talk.MilitarySupport.PlayerSendRepairEq'), 0, ShowMilitaryEquipmentRepair, 0);
        AddChoice('- ' + GetPlayer.LookupTalkText('Talk.MilitarySupport.PlayerSendSellRemains'), 0, ShowMilitaryRemains, 0);
      end;
    owner_gaal:
      begin
        AddChoice('- ' + GetPlayer.LookupTalkText('Talk.MilitarySupport.PlayerSendRepairEq'), 0, ShowMilitaryEquipmentRepair, 0);
        AddChoice('- ' + GetPlayer.LookupTalkText('Talk.MilitarySupport.PlayerSendGetBuff'), 0, ShowMilitaryBuff, 0);
      end;
  end;
  AddChoice('- ' + GetPlayer.LookupTalkText('Talk.MilitarySupport.Cancel'), 0, CancelMilitarySupport, 0);
end;
{ @end $5EB364 }

{ @routine $5EB7F0 TfTalk_ShowMilitarySupport }
procedure TfTalk.ShowMilitarySupport(Action: Cardinal);
var Refused: Boolean;
begin
  Refused := True;
  if TalkShip.GetRelationLevelToShip(GetPlayer) <= relation_level_hostile then
    DialogText := GetPlayer.LookupTalkText('Talk.MilitarySupport.RefuseEnemy')
  else if TalkShip.GetRelationLevelToShip(GetPlayer) <= relation_level_normal then
    DialogText := GetPlayer.LookupTalkText('Talk.MilitarySupport.RefuseWary')
  else if GetPlayer.CurrentStanding in [standing_pirate_passive..standing_pirate_military] then
    DialogText := GetPlayer.LookupTalkText('Talk.MilitarySupport.RefusePirate')
  else if PointDistance(GetPlayer.Position, TalkShip.Position) > 400 then
    DialogText := GetPlayer.LookupTalkText('Talk.MilitarySupport.RefuseDistance')
  else Refused := False;
  if Refused then BuildStandardChoices(True)
  else
  begin
    DialogText := TalkShip.LookupTalkText('Talk.MilitarySupport.Answer' + RaceToSys(TalkShip.PilotRace));
    ReplaceTextToken(DialogText, '<ShipName>', TalkShip.GetFullName(' '), TextHighlightColorTag);
    BuildMilitarySupportChoices;
  end;
end;
{ @end $5EB7F0 }

{ @routine $5EBB64 TfTalk_CancelMilitarySupport }
procedure TfTalk.CancelMilitarySupport(Action: Cardinal);
begin
  DialogText := TalkShip.LookupTalkText('Talk.MilitarySupport.AfterCancel');
  BuildStandardChoices(True);
end;
{ @end $5EBB64 }

{ @routine $5EBC10 TfTalk_DeclineMilitarySupport }
procedure TfTalk.DeclineMilitarySupport(Action: Cardinal);
begin
  DialogText := TalkShip.LookupTalkText('Talk.MilitarySupport.AfterNo');
  BuildMilitarySupportChoices;
end;
{ @end $5EBC10 }

{ @routine $5EBCB0 GetMilitaryHullRepairCost }
function GetMilitaryHullRepairCost: Integer;
begin
  Result := Ceil(((GetPlayer.GetHull.Weight - GetPlayer.GetHull.HullPoints) / 10) *
    (GetPlayer.GetCombatStatusStrength(combat_effect_node_repair_penalty) * 0.002 + 1) *
    RemapClamped(Galaxy.TechLevel, 2, 8, 5, 1));
end;
{ @end $5EBCB0 }

{ @routine $5EBD6C TfTalk_ShowMilitaryHullRepair }
procedure TfTalk.ShowMilitaryHullRepair(Action: Cardinal);
var Cost, Available: Integer; Caption: WideString;
begin
  Cost := GetMilitaryHullRepairCost;
  if Cost <= 0 then
  begin
    DialogText := TalkShip.LookupTalkText('Talk.MilitarySupport.AnswerNoNeedToRepairHull');
    BuildMilitarySupportChoices;
  end
  else
  begin
    Available := Min(Cost, GetPlayer.GetCarriedNodeCount);
    if Available > 0 then
    begin
      DialogText := TalkShip.LookupTalkText('Talk.MilitarySupport.AnswerRepairHull');
      ReplaceTextToken(DialogText, '<Nodes>', IntToStr(Cost), TextHighlightColorTag);
      ClearChoices(True);
      if Available = Cost then Caption := GetPlayer.LookupTalkText('Talk.MilitarySupport.RepairHullOk')
      else Caption := GetPlayer.LookupTalkText('Talk.MilitarySupport.RepairHullPartialOk');
      AddChoice('- ' + Caption, Available, AcceptMilitaryHullRepair, 0);
      AddChoice('- ' + GetPlayer.LookupTalkText('Talk.MilitarySupport.PlayerNo'), 0, DeclineMilitarySupport, 0);
    end
    else
    begin
      DialogText := TalkShip.LookupTalkText('Talk.MilitarySupport.AnswerRepairHullNoNodes');
      ReplaceTextToken(DialogText, '<Nodes>', IntToStr(Cost), TextHighlightColorTag);
      BuildMilitarySupportChoices;
    end;
  end;
end;
{ @end $5EBD6C }

{ @routine $5EC198 TfTalk_AcceptMilitaryHullRepair }
procedure TfTalk.AcceptMilitaryHullRepair(Action: Cardinal);
var Effect: TWeaponSE; RepairAmount: Integer; Fraction: Single;
begin
  GetPlayer.ConsumeAvailableNodes(Action, nil);
  Fraction := Integer(Action) / GetMilitaryHullRepairCost;
  RepairAmount := Ceil(RemapClamped(Fraction, 0, 1, 0.01, GetPlayer.GetHull.Weight - GetPlayer.GetHull.HullPoints));
  Inc(GetPlayer.GetHull.HullPoints, RepairAmount);
  GetPlayer.AddCombatStatusStrength(combat_effect_node_repair_penalty, RepairAmount, nil);
  GetPlayer.RefreshDerivedStats(True);
  Effect := TWeaponSE.Create('Weapon.NoGraph', Classes.Point(0, 0), 0, -1);
  Effect.SetEndpoints(GetPlayer.Graphic, GetPlayer.Graphic);
  Effect.SetHit(OwnerToFilmColor(RaceToOwner(GetPlayer.PilotRace)), RepairAmount * -1, False, False);
  StarMapScreen.PendingSceneObjects.Add(Effect);
  SoundManager.PlaySound('Sound.Repair');
  DialogText := TalkShip.LookupTalkText('Talk.MilitarySupport.AfterRepairHull');
  BuildMilitarySupportChoices;
end;
{ @end $5EC198 }

{ @routine $5EC3E0 GetMilitaryEquipmentRepairCost }
function GetMilitaryEquipmentRepairCost: Integer;
var I: Integer; Item: TEquipment;
begin
  Result := 0;
  for I := 0 to GetPlayer.Inventory.Count - 1 do
  begin
    Item := GetPlayer.Inventory[I];
    if ((not (Item is TWeapon)) or (TWeapon(Item).GetWeaponInfo.Availability <> availability_not_sold_node_repair)) and
      (Item.ItemType <> item_hull) and (Item.EquippedFlag <> 0) and
      TalkShip.CanRepairEquipmentTech(Item) and (Item.ConditionPercent < 90) then
      Inc(Result, Round(Item.CalculateRepairCost));
  end;
  if Result > 0 then
  begin
    Result := Round(Result * 0.0025 * RemapClamped(Galaxy.TechLevel, 2, 8, 5, 1));
    if Result = 0 then Result := 1;
  end;
end;
{ @end $5EC3E0 }

{ @routine $5EC4EC TfTalk_ShowMilitaryEquipmentRepair }
procedure TfTalk.ShowMilitaryEquipmentRepair(Action: Cardinal);
var Cost, Available: Integer; Caption: WideString;
begin
  Cost := GetMilitaryEquipmentRepairCost;
  if Cost <= 0 then
  begin
    DialogText := TalkShip.LookupTalkText('Talk.MilitarySupport.AnswerNoNeedToRepairEq');
    BuildMilitarySupportChoices;
  end
  else
  begin
    Available := Min(Cost, GetPlayer.GetCarriedNodeCount);
    if Available > 0 then
    begin
      DialogText := TalkShip.LookupTalkText('Talk.MilitarySupport.AnswerRepairEq');
      ReplaceTextToken(DialogText, '<Nodes>', IntToStr(Cost), TextHighlightColorTag);
      ClearChoices(True);
      if Available = Cost then Caption := GetPlayer.LookupTalkText('Talk.MilitarySupport.RepairEqOk')
      else Caption := GetPlayer.LookupTalkText('Talk.MilitarySupport.RepairEqPartialOk');
      AddChoice('- ' + Caption, Available, AcceptMilitaryEquipmentRepair, 0);
      AddChoice('- ' + GetPlayer.LookupTalkText('Talk.MilitarySupport.PlayerNo'), 0, DeclineMilitarySupport, 0);
    end
    else
    begin
      DialogText := TalkShip.LookupTalkText('Talk.MilitarySupport.AnswerRepairEqNoNodes');
      ReplaceTextToken(DialogText, '<Nodes>', IntToStr(Cost), TextHighlightColorTag);
      BuildMilitarySupportChoices;
    end;
  end;
end;
{ @end $5EC4EC }

{ @routine $5EC904 TfTalk_AcceptMilitaryEquipmentRepair }
procedure TfTalk.AcceptMilitaryEquipmentRepair(Action: Cardinal);
var Fraction: Single; I: Integer; Item: TEquipment;
begin
  Fraction := Integer(Action) / GetMilitaryEquipmentRepairCost;
  GetPlayer.ConsumeAvailableNodes(Action, nil);
  for I := 0 to GetPlayer.Inventory.Count - 1 do
  begin
    Item := GetPlayer.Inventory[I];
    if ((not (Item is TWeapon)) or (TWeapon(Item).GetWeaponInfo.Availability <> availability_not_sold_node_repair)) and
      (Item.ItemType <> item_hull) and (Item.EquippedFlag <> 0) and
      TalkShip.CanRepairEquipmentTech(Item) and (Item.ConditionPercent < 90) then
    begin
      Item.ConditionPercent := RemapClamped(Fraction, 0, 1, Item.ConditionPercent, 100);
      if Item.ConditionPercent > 0 then Item.BrokenFlag := 0;
    end;
  end;
  GetPlayer.RefreshDerivedStats(True);
  SoundManager.PlaySound('Sound.Repair');
  DialogText := TalkShip.LookupTalkText('Talk.MilitarySupport.AfterRepairEq');
  BuildMilitarySupportChoices;
end;
{ @end $5EC904 }

{ @routine $5ECAEC IsMilitaryProtectedQuestItem }
function IsMilitaryProtectedQuestItem(Item: TItem): Boolean;
var I: Integer; Quest: PQuest;
begin
  Result := False;
  if (Item is TUselessItem) and (Item.ScriptItem = nil) then
    for I := 0 to GetPlayer.Quests.Count - 1 do
    begin
      Quest := GetPlayer.Quests[I];
      if Quest.QuestType = quest_kind_deliver_letter then
        if LocalizedColorText(WideString('Quest.SendLetter.' + IntToStr(Quest.QuestNumber) + '.SysName')) =
          (Item as TUselessItem).ConfigBlockName then Result := True;
    end;
end;
{ @end $5ECAEC }

{ @routine $5ECC2C TfTalk_ShowMilitaryRemains }
procedure TfTalk.ShowMilitaryRemains(Action: Cardinal);
var I, Count, Cost: Integer; Item: TEquipment;
begin
  Count := 0;
  Cost := 0;
  for I := 1 to GetPlayer.Inventory.Count - 1 do
  begin
    Item := GetPlayer.Inventory[I];
    if (Item.OwnerId = owner_dominator) and (Item is TUselessItem) and not IsMilitaryProtectedQuestItem(Item) then
    begin
      Inc(Count);
      if (Galaxy.DominatorResearch[Item.DominatorSeries].Progress < 100) and
        Galaxy.IsDominatorSeriesUnresolved(Item.DominatorSeries) then
        Inc(Cost, Round(Item.Cost * 1.5))
      else Inc(Cost, Item.Cost);
    end;
  end;
  if Count <= 0 then
  begin
    DialogText := TalkShip.LookupTalkText('Talk.MilitarySupport.AnswerNoRemains');
    BuildMilitarySupportChoices;
    Exit;
  end;
  DialogText := TalkShip.LookupTalkText('Talk.MilitarySupport.AnswerSellRemains');
  ReplaceTextToken(DialogText, '<Remains>', IntToStr(Count), TextHighlightColorTag);
  ReplaceTextToken(DialogText, '<Cost>', IntToStr(Cost), TextHighlightColorTag);
  ClearChoices(True);
  AddChoice('- ' + GetPlayer.LookupTalkText('Talk.MilitarySupport.SellRemainsSellAll'), 0, SellAllMilitaryRemains, 0);
  if Count > 1 then
    AddChoice('- ' + GetPlayer.LookupTalkText('Talk.MilitarySupport.SellRemainsSellSome'), 0, SellIndividualMilitaryRemains, 0);
  AddChoice('- ' + GetPlayer.LookupTalkText('Talk.MilitarySupport.PlayerNo'), 0, DeclineMilitarySupport, 0);
end;
{ @end $5ECC2C }

{ @routine $5ED0B4 DonateMilitaryResearchMaterial }
procedure DonateMilitaryResearchMaterial(Series: TDominatorSeries; Amount: Integer);
var Other: TDominatorSeries; Count: Integer;
begin
  if (Galaxy.DominatorResearch[Series].Progress < 100) and Galaxy.IsDominatorSeriesUnresolved(Series) then
    Inc(Galaxy.DominatorResearch[Series].Material, Amount)
  else
  begin
    Count := 0;
    for Other := series_blazer to series_terron do
      if (Galaxy.DominatorResearch[Other].Progress < 100) and Galaxy.IsDominatorSeriesUnresolved(Other) then
        Inc(Count);
    if Count <> 0 then
      for Other := series_blazer to series_terron do
        if (Galaxy.DominatorResearch[Other].Progress < 100) and Galaxy.IsDominatorSeriesUnresolved(Other) then
          Inc(Galaxy.DominatorResearch[Other].Material, Amount div Count);
  end;
end;
{ @end $5ED0B4 }

{ @routine $5ED178 TfTalk_SellAllMilitaryRemains }
procedure TfTalk.SellAllMilitaryRemains(Action: Cardinal);
var I, Cost: Integer; Item: TEquipment;
begin
  Cost := 0;
  for I := GetPlayer.Inventory.Count - 1 downto 1 do
  begin
    Item := GetPlayer.Inventory[I];
    if not ((Item.OwnerId = owner_dominator) and (Item is TUselessItem) and not IsMilitaryProtectedQuestItem(Item)) then Continue;
    GetPlayer.Inventory.Delete(I);
    if (Galaxy.DominatorResearch[Item.DominatorSeries].Progress < 100) and
      Galaxy.IsDominatorSeriesUnresolved(Item.DominatorSeries) then
      Inc(Cost, Round(Item.Cost * 1.5))
    else Inc(Cost, Item.Cost);
    DonateMilitaryResearchMaterial(Item.DominatorSeries, Item.Weight);
    Item.Free;
  end;
  GetPlayer.SetMoney(GetPlayer.Money + Cost);
  SoundManager.PlaySound('Sound.Sell');
  DialogText := TalkShip.LookupTalkText('Talk.MilitarySupport.AfterSellRemains');
  BuildMilitarySupportChoices;
end;
{ @end $5ED178 }

{ @routine $5ED358 TfTalk_SellIndividualMilitaryRemains }
procedure TfTalk.SellIndividualMilitaryRemains(Action: Cardinal);
var I, Count, Cost: Integer; Item: TEquipment; Caption, BonusCaption: WideString;
begin
  if Action <> 0 then
  begin
    Item := TEquipment(Action);
    I := GetPlayer.Inventory.IndexOf(Item);
    if I >= 0 then
    begin
      GetPlayer.Inventory.Delete(I);
      if (Galaxy.DominatorResearch[Item.DominatorSeries].Progress < 100) and
        Galaxy.IsDominatorSeriesUnresolved(Item.DominatorSeries) then Cost := Round(Item.Cost * 1.5)
      else Cost := Item.Cost;
      DonateMilitaryResearchMaterial(Item.DominatorSeries, Item.Weight);
      GetPlayer.SetMoney(GetPlayer.Money + Cost);
      SoundManager.PlaySound('Sound.Sell');
      Item.Free;
    end;
  end;
  DialogText := TalkShip.LookupTalkText('Talk.MilitarySupport.AnswerSellSomeRemains');
  ClearChoices(True);
  BonusCaption := ' ' + WrapTextInColor(LookupLocalizedTextOrEmpty('Talk.MilitarySupport.ItemsCool'), TextHighlightColorTag);
  Count := 0;
  for I := 1 to GetPlayer.Inventory.Count - 1 do
  begin
    Item := GetPlayer.Inventory[I];
    if not ((Item.OwnerId = owner_dominator) and (Item is TUselessItem) and not IsMilitaryProtectedQuestItem(Item)) then Continue;
    Inc(Count);
    if (Galaxy.DominatorResearch[Item.DominatorSeries].Progress < 100) and
      Galaxy.IsDominatorSeriesUnresolved(Item.DominatorSeries) then Cost := Round(Item.Cost * 1.5)
    else Cost := Item.Cost;
    Caption := Item.GetDisplayName + ' (' + WrapTextInColor(IntToStr(Cost), TextHighlightColorTag) + ' cr)';
    if (Galaxy.DominatorResearch[Item.DominatorSeries].Progress < 100) and
      Galaxy.IsDominatorSeriesUnresolved(Item.DominatorSeries) then Caption := Caption + BonusCaption;
    AddChoice('- ' + Caption, Integer(Item), SellIndividualMilitaryRemains, 0);
    DialogText := DialogText + #13#10 + WideString(IntToStr(Count)) + ') ' + Caption;
  end;
  if Count <= 0 then
  begin
    DialogText := TalkShip.LookupTalkText('Talk.MilitarySupport.AfterSellLastRemains');
    BuildMilitarySupportChoices;
  end
  else
    AddChoice('- ' + GetPlayer.LookupTalkText('Talk.MilitarySupport.PlayerNo'), 0, DeclineMilitarySupport, 0);
end;
{ @end $5ED358 }

{ @routine $5ED8D8 TfTalk_ShowMilitaryBuff }
procedure TfTalk.ShowMilitaryBuff(Action: Cardinal);
var Cost: Integer; Caption: WideString;
begin
  Cost := 100;
  DialogText := TalkShip.LookupTalkText('Talk.MilitarySupport.AnswerBuff');
  ReplaceTextToken(DialogText, '<Nodes>', IntToStr(Cost), TextHighlightColorTag);
  ClearChoices(True);
  if GetPlayer.GetCombatStatusStrength(combat_effect_node_boost) > 0.01 then
    Caption := GetPlayer.LookupTalkText('Talk.MilitarySupport.BuffProlongateOk')
  else Caption := GetPlayer.LookupTalkText('Talk.MilitarySupport.BuffOk');
  if GetPlayer.GetCarriedNodeCount >= Cost then
    AddChoice('- ' + Caption, Cost, AcceptMilitaryBuff, 0)
  else AddChoice('- ' + Caption, 0, ScriptDialogBlockCallback, 0);
  AddChoice('- ' + GetPlayer.LookupTalkText('Talk.MilitarySupport.PlayerNo'), 0, DeclineMilitarySupport, 0);
end;
{ @end $5ED8D8 }

{ @routine $5EDBD0 TfTalk_AcceptMilitaryBuff }
procedure TfTalk.AcceptMilitaryBuff(Action: Cardinal);
begin
  GetPlayer.ConsumeAvailableNodes(Action, nil);
  SoundManager.PlaySound('Sound.Buy');
  if GetPlayer.GetCombatStatusStrength(combat_effect_node_boost) > 0.01 then
    DialogText := TalkShip.LookupTalkText('Talk.MilitarySupport.AfterBuffProlongate')
  else DialogText := TalkShip.LookupTalkText('Talk.MilitarySupport.AfterBuff');
  GetPlayer.AddCombatStatusStrength(combat_effect_node_boost, 20, nil);
  GetPlayer.RefreshDerivedStats(True);
  BuildMilitarySupportChoices;
end;
{ @end $5EDBD0 }

{ @routine $5EDD78 TfTalk_DiscussOldHull }
procedure TfTalk.DiscussOldHull(Action: Cardinal);
begin
  case Action of
    0:
      begin
        if GetPlayer = TalkShip.PartnerShip then
        begin
          DialogText := TalkShip.LookupTalkText('Talk.ExTalk.OldHullRangerAnswerP');
          ClearChoices(False);
          AddChoice('- ' + GetPlayer.LookupTalkText('Talk.ExTalk.OldHullPlayerSend_1P'), 1, DiscussOldHull, 0);
        end
        else
        begin
          DialogText := TalkShip.LookupTalkText('Talk.ExTalk.OldHullRangerAnswer');
          ClearChoices(False);
          AddChoice('- ' + GetPlayer.LookupTalkText('Talk.ExTalk.OldHullPlayerSend_1'), 1, DiscussOldHull, 0);
          AddChoice('- ' + GetPlayer.LookupTalkText('Talk.ExTalk.OldHullPlayerSend_2'), 2, DiscussOldHull, 0);
        end;
      end;
    1:
      begin
        if GetPlayer = TalkShip.PartnerShip then DialogText := TalkShip.LookupTalkText('Talk.ExTalk.OldHullRangerAnswer_1P')
        else DialogText := TalkShip.LookupTalkText('Talk.ExTalk.OldHullRangerAnswer_1');
        ClearChoices(False);
        AddChoice('- ' + GetPlayer.LookupTalkText('Talk.ExTalk.OldHullPlayerSend_1_1'), 11, DiscussOldHull, 0);
      end;
    2:
      begin
        DialogText := TalkShip.LookupTalkText('Talk.ExTalk.OldHullRangerAnswer_2');
        TalkShip.ChangeRelationToRanger(GetPlayer, -15);
        ClearChoices(False);
        AddChoice('- ' + GetPlayer.LookupTalkText('Talk.Exit'), 0, FastExit, 0);
      end;
    11:
      begin
        DialogText := TalkShip.LookupTalkText('Talk.ExTalk.OldHullRangerAnswer_1_1');
        ClearChoices(False);
        AddChoice('- ' + GetPlayer.LookupTalkText('Talk.ExTalk.OldHullPlayerSend_1_2'), 12, DiscussOldHull, 0);
      end;
    12:
      begin
        DialogText := TalkShip.LookupTalkText('Talk.ExTalk.OldHullRangerAnswer_1_2');
        ClearChoices(False);
        AddChoice('- ' + GetPlayer.LookupTalkText('Talk.ExTalk.OldHullPlayerSend_1_3'), 13, DiscussOldHull, 0);
      end;
    13:
      begin
        DialogText := TalkShip.LookupTalkText('Talk.ExTalk.OldHullRangerAnswer_1_3');
        ClearChoices(False);
        if GetPlayer = TalkShip.PartnerShip then AddChoice('- ' + GetPlayer.LookupTalkText('Talk.ExTalk.OldHullPlayerSend_1_4P'), 14, DiscussOldHull, 0)
        else AddChoice('- ' + GetPlayer.LookupTalkText('Talk.ExTalk.OldHullPlayerSend_1_4'), 14, DiscussOldHull, 0);
      end;
    14:
      begin
        if GetPlayer = TalkShip.PartnerShip then DialogText := TalkShip.LookupTalkText('Talk.ExTalk.OldHullRangerAnswer_1_4P')
        else DialogText := TalkShip.LookupTalkText('Talk.ExTalk.OldHullRangerAnswer_1_4');
        ClearChoices(False);
        AddChoice('- ' + GetPlayer.LookupTalkText('Talk.Exit'), 0, FastExit, 0);
      end;
  end;
end;
{ @end $5EDD78 }

{ @routine $5EE7C0 TfTalk_RunScriptRestartAnswer }
procedure TfTalk.RunScriptRestartAnswer(Action: Cardinal);
begin
  DialogText := '';
  CurrentScript.ExecuteDialogAnswer(Action);
  ScriptDialogIndex := -1;
  CodeMsgOut(False);
end;
{ @end $5EE7C0 }

{ @routine $5EE7F8 TfTalk_AddScriptRestartChoice }
procedure TfTalk.AddScriptRestartChoice(Caption: WideString);
begin
  AddChoice('- ' + Caption, CurrentScript.CurrentAnswer, RunScriptRestartAnswer, 0);
end;
{ @end $5EE7F8 }

end.
