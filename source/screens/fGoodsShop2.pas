unit fGoodsShop2;

interface

uses Types, aGalaxyStruct, GR_Sound, EC_BlockPar, GI_MessageLoop, fPanelLoad, fPanelMain, fPanelPlanet, fPanelRuins;

type
  TGoodsShopTradeRow = record // @size $10 Ship-to-ship market row; scalar layout is also consumed by the integrity checksum.
    Count: Integer; // @offset $00
    MaximumPrice: Single; // @offset $04
    PurchasePrice: Integer; // @offset $08
    BaseSalePrice: Integer; // @offset $0C
  end;

  TfGoodsShop2 = class(TMessageLoopGIWithMainPanel) // @size 0x194
  public
    PlanetPanel: TfPanelPlanet; // @offset 0xD4
    StationPanel: TfPanelRuins; // @offset 0xD8
    LoadPanel: TfPanelLoad; // @offset 0xDC
    DraggedGoodsIndex: Integer; // @offset $E0 -1 when no market/cargo row is being dragged.
    NameFaceHeight: Integer; // @offset $E4
    FaceCaptionHeight: Integer; // @offset $E8 Total original extent from name top to character-description bottom.
    ReopenRequested: Boolean; // @offset $EC Keeps the modal goods shop active for another pass after refreshing the parent background.

    TradeRows: array[TGoodsIndex] of TGoodsShopTradeRow; // @offset $F0
    PartnerCargoLimit: Integer; // @offset $170 Trading partner cargo limit.
    PartnerMoneyLimit: Integer; // @offset $174 Trading partner money limit.

    MoneyWarningActive: Boolean; // @offset $178
    MoneyWarningTicks: Integer; // @offset $17C
    MoneyWarningTimer: TCallbackTimerIdGI; // @offset $180
    CargoWarningActive: Boolean; // @offset $184
    CargoWarningTicks: Integer; // @offset $188
    CargoWarningTimer: TCallbackTimerIdGI; // @offset $18C
    AmbientSound: TSoundBufferControl; // @offset $190
    procedure OnOpen; override; // @addr 0x004FD754
    procedure OnClose; override; // @addr 0x004FF0A8
    procedure ProcessCallbackTimers; override; // @addr 0x00503E20
    procedure SelectMusic; override; // @addr 0x00503EB0
    procedure InitializeLayout; override; // @addr 0x004FD02C
    procedure UpdateActionCursor(CanTake: Boolean); override; // @addr 0x00501AAC
    procedure ExecuteUiCode(Block: TBlockParEC; Key: Cardinal); override; // @addr 0x00503E4C
    constructor Create; // @addr 0x004FCEFC
    destructor Destroy; override; // @addr 0x004FCFB4
    procedure RefreshGoodsDisplay; // @addr $4FF200 Rebuilds cargo/market controls and prices for the current trading context.
    procedure GoodsMouseUp(Sender: TObjectGI; KeyState: Cardinal; Point: TPoint); // @addr $5006E0
    procedure GoodsRightMouseDown(Sender: TObjectGI; KeyState: Cardinal; Point: TPoint); // @addr $501384
    procedure GoodsMouseMove(Sender: TObjectGI; KeyState: Cardinal; Point: TPoint); // @addr $5013C4
    procedure GoodsMouseEnter(Sender: TObjectGI); // @addr $501CEC
    procedure GoodsMouseLeave(Sender: TObjectGI); // @addr $501CF4
    function GetMaximumTradeCount(Index: Integer; IgnoreCargoSpace: Boolean): Integer; // @addr $501CFC
    function GetAvailableGoodsCount(Index: Integer): Integer; // @addr $501E5C
    function BuildPriceText(Location: TObject): WideString; // @addr $501E94
    procedure SavePricesClicked(Sender: TObjectGI); // @addr $502DC0
    procedure EndTurnClicked(Sender: TObjectGI); // @addr $502F08
    procedure GalaxyClicked(Sender: TObjectGI); // @addr $5031BC
    procedure QuestClicked(Sender: TObjectGI); // @addr $5031F0
    procedure MenuClicked(Sender: TObjectGI); // @addr $503224
    procedure ShipClicked(Sender: TObjectGI); // @addr $503258
    procedure FinishModalTrade; // @addr $5033AC
    procedure CaptureMerchantBackground(Sender: TObjectGI); // @addr $5033CC
    procedure MerchantAnimationComplete(Sender: TObjectGI); // @addr $5034E4
    procedure CloseClicked(Sender: TObjectGI); // @addr $5037A0
    procedure RefreshMoneyWarning; // @addr $5037B8
    procedure FlashMoneyWarning; // @addr $5038F0
    procedure MoneyWarningTick(Timer: TCallbackTimerIdGI; UserData: Cardinal); // @addr $503948
    procedure RefreshCargoWarning; // @addr $503988
    procedure FlashCargoWarning; // @addr $503AC0
    procedure CargoWarningTick(Timer: TCallbackTimerIdGI; UserData: Cardinal); // @addr $503B18
    procedure MainPanelKeyDown(Sender: TObjectGI; Key: Cardinal); // @addr $503B58
    procedure ShowControlHelp(Sender: TObjectGI; Visible: Boolean); // @addr $503CE0
    procedure ShowHelpText(Value: WideString; Visible: Boolean); // @addr $503D6C
  end;

const
  ShopGoodsOrder: TGoodsTextOrder = (0, 1, 5, 4, 3, 2, 6, 7); // @addr $80E934 Native unit-local copy of the goods presentation order.
function RunGoodsShop(ParentLoop: TMessageLoopGI): Boolean; // @addr $50411C Native modal wrapper used while talking to another ship.

implementation

uses GI_GI, ThreadCalc, aCalc, aItem, aScript, fEquipmentShop, GI_Panel, SE_Ruins, aRanger, GI_MessageBox, fCount2, EC_Str, EC_Mem, GI_GAI, fRuinsTalk, Classes, Math, Windows, GI_Main, GI_Image, GI_GraphButton, GI_GraphBuf, GI_Label, GR_GraphBuf, GR_Music, fStarMap, fShip2, Globals, GlobalsV, GR_Main, SysUtils, aGalaxy, aConst, aMyFunction, aPlanet, aPlayer, aRuins, aShip;

var
  OutOfStockColor: WideString; // @addr $81B5E0 Native style-derived out-of-stock price markup.

{ @routine $4FCEFC TfGoodsShop2_Create }
constructor TfGoodsShop2.Create;
begin
  inherited Create;
  PlanetPanel := TfPanelPlanet.Create;
  StationPanel := TfPanelRuins.Create;
  LoadPanel := TfPanelLoad.Create;
  AmbientSound := TSoundBufferControl.Create;
  AmbientSound.Configure('Sound.GoodsLoop', 0, True);
end;
{ @end $4FCEFC }

{ @routine $4FCFB4 TfGoodsShop2_Destroy }
destructor TfGoodsShop2.Destroy;
begin
  if PlanetPanel <> nil then begin PlanetPanel.Free; PlanetPanel := nil; end;
  if StationPanel <> nil then begin StationPanel.Free; StationPanel := nil; end;
  if LoadPanel <> nil then begin LoadPanel.Free; LoadPanel := nil; end;
  AmbientSound.Free;
  inherited Destroy;
end;
{ @end $4FCFB4 }

{ @routine $4FD02C TfGoodsShop2_InitializeLayout }
procedure TfGoodsShop2.InitializeLayout;
begin
  inherited InitializeLayout;
  MainPanel.InitializeLayout(Self);
  PlanetPanel.InitializeLayout(Self);
  StationPanel.InitializeLayout(Self);
  LoadPanel.InitializeLayout(Self);
  SetHelpCallback(ShowControlHelp);
  AppendLogTextThreadSafe('fGoodsShop2... ');
  ViewportRect := Classes.Rect(0, 0, GameScreenWidth, GameScreenHeight);
  with GetByName('MainPanel') do
  begin
    SetSize(Classes.Point(GameScreenWidth, GameScreenHeight));
    FindByNameRecursive('BGBuf').SetSize(Classes.Point(GameScreenWidth, GameScreenHeight));
    FindByNameRecursive('BGCity2').SetSize(Classes.Point(GameScreenWidth, GameScreenHeight));
    FindByNameRecursive('BGCity').SetSize(Classes.Point(GameScreenWidth, GameScreenHeight));
    with FindByNameRecursive('ADD_WarningSpace') do SetPosition(Classes.Point(LocalPosition.X + ExtraScreenWidth, LocalPosition.Y + ExtraScreenHeight));
    with FindByNameRecursive('ADD_WarningMoney') do SetPosition(Classes.Point(LocalPosition.X + ExtraScreenWidth, LocalPosition.Y + ExtraScreenHeight));
    with FindByNameRecursive('ADD_Space') do SetPosition(Classes.Point(LocalPosition.X + ExtraScreenWidth, LocalPosition.Y + ExtraScreenHeight));
    with FindByNameRecursive('ADD_Money') do SetPosition(Classes.Point(LocalPosition.X + ExtraScreenWidth, LocalPosition.Y + ExtraScreenHeight));
    with FindByNameRecursive('GS_Help') do SetPosition(Classes.Point(LocalPosition.X, LocalPosition.Y + ExtraScreenHeight));
    with FindByNameRecursive('GoodsPanel') do SetPosition(Classes.Point(LocalPosition.X + ExtraScreenWidth div 2, LocalPosition.Y + ExtraScreenHeight div 2));
    FindByNameRecursive('BGShrLight').SetSize(Classes.Point(GameScreenWidth, GameScreenHeight));
  end;
  AppendLogLineThreadSafe('ok');
  (GetByName('PM_EndTurn') as TGraphButtonGI).UpCallback := EndTurnClicked;
  (GetByName('PM_Ship') as TGraphButtonGI).UpCallback := ShipClicked;
  (GetByName('PM_Gal') as TGraphButtonGI).UpCallback := GalaxyClicked;
  (GetByName('PM_Quest') as TGraphButtonGI).UpCallback := QuestClicked;
  (GetByName('PM_Logo') as TGraphButtonGI).UpCallback := MenuClicked;
  GetByName('MainPanel').KeyDownCallback := MainPanelKeyDown;
  GetByName('MainPanel').MouseMoveCallback := GoodsMouseMove;
  GetByName('MainPanel').LeftButtonUpCallback := GoodsMouseUp;
  GetByName('MainPanel').RightButtonDownCallback := GoodsRightMouseDown;
  (GetByName('UserMsgAdd') as TGraphButtonGI).UpCallback := SavePricesClicked;
  NameFaceHeight := (GetByName('NameFace') as TLabelGI).ClientSize.Y;
  FaceCaptionHeight := (GetByName('CharFace') as TLabelGI).LocalPosition.Y + (GetByName('CharFace') as TLabelGI).ClientSize.Y - (GetByName('NameFace') as TLabelGI).LocalPosition.Y;
  OutOfStockColor := GetStyleColorTagGI('GoodsShop.GoodsColorOutOfStock', 127, 127, 127);
end;
{ @end $4FD02C }

{ @routine $4FD754 TfGoodsShop2_OnOpen }
procedure TfGoodsShop2.OnOpen;
var
  I: Integer;
  BackgroundPath: WideString;
  UnusedNativeLocal: array[0..3] of Byte; { Unreferenced native storage; original type is unknown. }
begin
  if not ReopenRequested then LoadPanel.OnOpen;
  if not MusicInPlanetEnabled then MusicManager.RequestFadeOut;
  if GetPlayer.IsOnPlanet or GetPlayer.IsDockedToShip then
  begin
    MainPanel.Show;
    MainPanel.OnOpen;
  end
  else MainPanel.Hide;
  for I := 0 to 17 do
    if (I <> 8) and (I <> 9) then
    begin
      with GetByName('TovCnt' + IntToStr(I)) as TLabelGI do
      begin
        if FontDialog = 0 then SetFontName(NormalFontName)
        else if FontDialog = 1 then SetFontName(SmoothBigFontName)
        else if FontDialog = 2 then SetFontName(SmoothHugeFontName)
        else if FontDialog >= 3 then SetFontName(SmoothIntroFontName);
      end;
      with GetByName('TovPrice' + IntToStr(I)) as TLabelGI do
      begin
        if FontDialog = 0 then SetFontName(NormalFontName)
        else if FontDialog = 1 then SetFontName(SmoothBigFontName)
        else if FontDialog = 2 then SetFontName(SmoothHugeFontName)
        else if FontDialog >= 3 then SetFontName(SmoothIntroFontName);
      end;
    end;
  GetByName('GS_Help').SetActive(False);
  (GetByName('UserMsgAdd') as TGraphButtonGI).SetDisabled(False);
  with GetByName('ButFormClose') as TGraphButtonGI do
    if GetPlayer.IsOnPlanet then UpCallback := PlanetPanel.PlanetClicked
    else if GetPlayer.IsDockedToShip then UpCallback := StationPanel.ServicesClicked
    else UpCallback := CloseClicked;
  DraggedGoodsIndex := -1;
  (GetByName('NameFace') as TLabelGI).SetSize(Classes.Point((GetByName('NameFace') as TLabelGI).ClientSize.X, NameFaceHeight));
  GetByName('GraphBufFace').SetActive(False);
  GetByName('CloseLine').SetActive(False);
  if GetPlayer.IsOnPlanet then
  begin
    (GetByName('NameFace') as TLabelGI).Text := GetPlayer.CurrentPlanet.GetFullName(#13#10);
    if GetPlayer.CurrentPlanet.IsMainPiratePlanet then (GetByName('CharFace') as TLabelGI).Text := ''
    else (GetByName('CharFace') as TLabelGI).Text := PlanetEconomyInfo[GetPlayer.CurrentPlanet.Economy].ShortDisplayName + #13#10 + PlanetGovernmentMarket[GetPlayer.CurrentPlanet.Government].DisplayName;
    (GetByName('ImageFace') as TImageGI).ImageSourcePath := 'GI,Bm.FormGoods2.' + GiResourceSuffix + 'PlanetL';
    with GetByName('GraphBufFace') as TGraphBufGI do
    begin
      SetActive(True);
      SourceHasPerPixelAlpha := True;
      GetPlayer.CurrentPlanet.Graphic.RenderToBuffer(Self, GraphBuf, False);
      GraphBuf.RescaleBilinearRgba(ClientSize.X, ClientSize.Y);
    end;
  end
  else if GetPlayer.IsDockedToShip then
  begin
    (GetByName('NameFace') as TLabelGI).Text := GetPlayer.DockedTo.GetFullName(#13#10);
    (GetByName('CharFace') as TLabelGI).Text := '';
    GetByName('CloseLine').SetActive(True);
    (GetByName('NameFace') as TLabelGI).SetSize(Classes.Point((GetByName('NameFace') as TLabelGI).ClientSize.X, FaceCaptionHeight));
    (GetByName('ImageFace') as TImageGI).ImageSourcePath := 'GI,Bm.FormGoods2.' + GiResourceSuffix + 'AllL';
    with GetByName('GraphBufFace') as TGraphBufGI do
    begin
      SetActive(True);
      SourceHasPerPixelAlpha := True;
      if GetPlayer.DockedTo.Graphic is TRuinsSE then
        LoadGiByPathIntoGraphBuf(ExtractDelimitedPartW((GetPlayer.DockedTo.Graphic as TRuinsSE).StaticImagePath, 1, ','), GraphBuf)
      else LoadGiByPathIntoGraphBuf(ExtractDelimitedPartW(GetPlayer.DockedTo.GetShipPortraitImagePath, 1, ','), GraphBuf);
      if GraphBuf.Width >= GraphBuf.Height then
        GraphBuf.RescaleRgba(ClientSize.X, Round(ClientSize.X / GraphBuf.Width * GraphBuf.Height), 5)
      else GraphBuf.RescaleRgba(Round(ClientSize.Y / GraphBuf.Height * GraphBuf.Width), ClientSize.Y, 5);
    end;
  end
  else if GetPlayer.InNormalSpace then
  begin
    if TalkShip is TRanger then
    begin
      (GetByName('NameFace') as TLabelGI).Text := TalkShip.GetFullName(#13#10);
      (GetByName('CharFace') as TLabelGI).Text := (TalkShip as TRanger).GetCharacterName;
    end
    else
    begin
      (GetByName('NameFace') as TLabelGI).Text := TalkShip.GetFullName(#13#10);
      (GetByName('CharFace') as TLabelGI).Text := '';
      GetByName('CloseLine').SetActive(True);
      (GetByName('NameFace') as TLabelGI).SetSize(Classes.Point((GetByName('NameFace') as TLabelGI).ClientSize.X, FaceCaptionHeight));
    end;
    (GetByName('ImageFace') as TImageGI).ImageSourcePath := 'GI,Bm.FormGoods2.' + GiResourceSuffix + 'AllL';
    with GetByName('GraphBufFace') as TGraphBufGI do
    begin
      SetActive(True);
      SourceHasPerPixelAlpha := True;
      if TalkShip.Graphic is TRuinsSE then
        LoadGiByPathIntoGraphBuf(ExtractDelimitedPartW((TalkShip.Graphic as TRuinsSE).StaticImagePath, 1, ','), GraphBuf)
      else LoadGiByPathIntoGraphBuf(ExtractDelimitedPartW(TalkShip.GetShipPortraitImagePath, 1, ','), GraphBuf);
      if GraphBuf.Width >= GraphBuf.Height then
        GraphBuf.RescaleRgba(ClientSize.X, Round(ClientSize.X / GraphBuf.Width * GraphBuf.Height), 5)
      else GraphBuf.RescaleRgba(Round(ClientSize.Y / GraphBuf.Height * GraphBuf.Width), ClientSize.Y, 5);
    end;
  end;
  if ReopenRequested then
  begin
    with GetByName('FaceA') as TgaiGI do
    begin
      SetHardwareMirrorHorizontal(HardwareRenderingEnabled);
      RestartPlayback;
    end;
    with GetByName('CaptainA') as TgaiGI do RestartPlayback;
  end
  else
  begin
    if GetPlayer.IsOnPlanet then
    begin
      with GetByName('FaceI') as TImageGI do
      begin
        ImageSourcePath := 'GI,Bm.Captain.' + GiResourceSuffix + 'ShopBot1i';
        SetHardwareMirrorHorizontal(HardwareRenderingEnabled);
        KindX := image_x_center;
        KindY := image_y_center;
        SetActive(True);
      end;
      with GetByName('FaceA') as TgaiGI do
      begin
        FirstFrameOnly := not AnimCaptain;
        SetImagePath('Bm.Captain.' + GiResourceSuffix + 'ShopBot1a');
        SetHardwareMirrorHorizontal(HardwareRenderingEnabled);
        SequenceIndex := 0;
        UpdateAutoGeometry;
        SetSequenceFrame(RandomIntRange(0, SequenceFrameCount - 1));
        SetImageKindX(image_x_center);
        SetImageKindY(image_y_center);
        SetActive(True);
        RestartPlayback;
        UserValue := 1;
        CycleCompleteCallback := MerchantAnimationComplete;
      end;
    end
    else if GetPlayer.IsDockedToShip then
    begin
      with GetByName('FaceI') as TImageGI do
      begin
        ImageSourcePath := 'GI,Bm.Captain.' + GiResourceSuffix + 'ShopBot1i';
        SetHardwareMirrorHorizontal(HardwareRenderingEnabled);
        KindX := image_x_center;
        KindY := image_y_center;
        SetActive(True);
      end;
      with GetByName('FaceA') as TgaiGI do
      begin
        FirstFrameOnly := not AnimCaptain;
        SetImagePath('Bm.Captain.' + GiResourceSuffix + 'ShopBot1a');
        SetHardwareMirrorHorizontal(HardwareRenderingEnabled);
        SequenceIndex := 0;
        UpdateAutoGeometry;
        SetSequenceFrame(RandomIntRange(0, SequenceFrameCount - 1));
        SetImageKindX(image_x_center);
        SetImageKindY(image_y_center);
        SetActive(True);
        RestartPlayback;
        UserValue := 1;
        CycleCompleteCallback := MerchantAnimationComplete;
      end;
    end
    else if GetPlayer.InNormalSpace then
    begin
      with GetByName('FaceI') as TImageGI do
      begin
        ImageSourcePath := 'GI,' + TalkShip.GetCaptainPortraitResourceBase + 'i';
        SetHardwareMirrorHorizontal(HardwareRenderingEnabled);
        KindX := image_x_center;
        KindY := image_y_center;
        SetActive(True);
      end;
      with GetByName('FaceA') as TgaiGI do
      begin
        FirstFrameOnly := not AnimCaptain;
        SetImagePath(TalkShip.GetCaptainPortraitResourceBase + 'a');
        SetHardwareMirrorHorizontal(HardwareRenderingEnabled);
        SequenceIndex := 0;
        UpdateAutoGeometry;
        SetSequenceFrame(RandomIntRange(0, SequenceFrameCount - 1));
        SetImageKindX(image_x_center);
        SetImageKindY(image_y_center);
        SetActive(True);
        RestartPlayback;
        CycleCompleteCallback := nil;
      end;
    end;
    with GetByName('FaceA') as TgaiGI do FrameAdvancedCallback := CaptureMerchantBackground;
    GetByName('FaceGB').SetActive(False);
    with GetByName('CaptainI') as TImageGI do
    begin
      ImageSourcePath := 'GI,' + GetPlayer.GetCaptainPortraitResourceBase + 'i';
      KindX := image_x_center;
      KindY := image_y_center;
      SetActive(True);
    end;
    with GetByName('CaptainA') as TgaiGI do
    begin
      FirstFrameOnly := not AnimCaptain;
      SetImagePath(GetPlayer.GetCaptainPortraitResourceBase + 'a');
      SequenceIndex := 0;
      UpdateAutoGeometry;
      SetImageKindX(image_x_center);
      SetImageKindY(image_y_center);
      SetActive(True);
      RestartPlayback;
    end;
    (GetByName('NameCaptain') as TLabelGI).Text := GetPlayer.GetFullName(#13#10);
    (GetByName('CharCaptain') as TLabelGI).Text := GetPlayer.GetCharacterName;
  end;
  (GetByName('ImageCaptain') as TImageGI).ImageSourcePath := 'GI,Bm.FormGoods2.' + GiResourceSuffix + 'AllR';
  with GetByName('GraphBufCaptain') as TGraphBufGI do
  begin
    SetActive(True);
    SourceHasPerPixelAlpha := True;
    if GetPlayer.Graphic is TRuinsSE then
      LoadGiByPathIntoGraphBuf(ExtractDelimitedPartW((GetPlayer.Graphic as TRuinsSE).StaticImagePath, 1, ','), GraphBuf)
    else LoadGiByPathIntoGraphBuf(ExtractDelimitedPartW(GetPlayer.GetShipPortraitImagePath, 1, ','), GraphBuf);
    if GraphBuf.Width >= GraphBuf.Height then
      GraphBuf.RescaleRgba(ClientSize.X, Round(ClientSize.X / GraphBuf.Width * GraphBuf.Height), 5)
    else GraphBuf.RescaleRgba(Round(ClientSize.Y / GraphBuf.Height * GraphBuf.Width), ClientSize.Y, 5);
  end;
  if GetPlayer.IsOnPlanet then
  begin
    PlanetPanel.OnOpen;
    PlanetPanel.Show;
    StationPanel.Hide;
  end
  else if GetPlayer.IsDockedToShip then
  begin
    PlanetPanel.Hide;
    StationPanel.OnOpen;
    StationPanel.Show;
  end
  else
  begin
    PlanetPanel.Hide;
    StationPanel.Hide;
  end;
  with GetByName('BGCity2') as TImageGI do
  begin
    SetActive(GetPlayer.IsDockedToShip and (GetPlayer.DockedTo.TypeId = station_military_base));
    if Active then
    begin
      ImageSourcePath := 'GAI,' + GetPlayer.CurrentStar.GetBackgroundImagePath(I);
      GaiImageControl.LoadFrameSequenceFromText(SingleFrameAnimationSpec);
      KindX := image_x_center;
      KindY := image_y_center;
    end;
  end;
  with GetByName('BGCity') as TImageGI do
    if GetPlayer.IsOnPlanet then
    begin
      SetActive(True);
      (FindByNameRecursive('BGCity') as TImageGI).ImageSourcePath := GetPlayer.CurrentPlanet.GetGovernmentBackgroundGraph;
    end
    else if GetPlayer.IsDockedToShip then
    begin
      SetActive(True);
      if GetPlayer.DockedTo.TypeNameOverrideKey <> '' then
      begin
        BackgroundPath := 'Bm.FormRuins.' + GiResourceSuffix + GetPlayer.DockedTo.TypeNameOverrideKey + 'bg';
        if CacheDataRoot.FileExistsByPath(BackgroundPath) then SetImagePath('GI,' + BackgroundPath)
        else SetImagePath('GI,Bm.FormRuins.' + GiResourceSuffix + ShipTypeNames[GetPlayer.DockedTo.TypeId].Name + 'bg');
      end
      else SetImagePath('GI,Bm.FormRuins.' + GiResourceSuffix + ShipTypeNames[GetPlayer.DockedTo.TypeId].Name + 'bg');
    end
    else SetActive(False);
  with GetByName('BGBuf') as TGraphBufGI do
    if GetPlayer.InNormalSpace then
    begin
      if AuxRenderBuffer.GetPixels = nil then CaptureScreenBackground(True, 0);
      BindExternalGraphBuf(AuxRenderBuffer);
      SetActive(True);
    end
    else SetActive(False);
  GetByName('BGShrLight').SetActive(GetPlayer.InNormalSpace and not BackgroundShade);
  MainPanel.RebuildMessageButtons(False);
  RefreshGoodsDisplay;
  CaptureMerchantBackground(nil);
  MoneyWarningActive := False;
  CargoWarningActive := False;
  RefreshMoneyWarning;
  RefreshCargoWarning;
  ReopenRequested := False;
  AmbientSound.SetVolume(1);
  if GetPlayer <> nil then GetPlayer.ScriptItemsAct(event_enter_form, nil, nil, 0);
  if not GetPlayer.InNormalSpace then Galaxy.PrimeIntegrityChecksum(134);
end;
{ @end $4FD754 }

{ @routine $4FF0A8 TfGoodsShop2_OnClose }
procedure TfGoodsShop2.OnClose;
begin
  if GetPlayer <> nil then
    if not GetPlayer.InNormalSpace then Galaxy.CheckIntegrityChecksum(135);
  if GetPlayer <> nil then GetPlayer.ScriptItemsAct(event_leave_form, nil, nil, 0);
  LoadPanel.OnClose;
  if MoneyWarningTimer <> 0 then
  begin
    CancelCallbackTimer(MoneyWarningTimer);
    MoneyWarningTimer := 0;
  end;
  if CargoWarningTimer <> 0 then
  begin
    CancelCallbackTimer(CargoWarningTimer);
    CargoWarningTimer := 0;
  end;
  if GetPlayer <> nil then
    if GetPlayer.IsOnPlanet or GetPlayer.IsDockedToShip then MainPanel.OnClose;
  (GetByName('GraphBufFace') as TGraphBufGI).GraphBuf.Clear;
  if (GetPlayer <> nil) and GetPlayer.IsOnPlanet then PlanetPanel.OnClose
  else if GetPlayer <> nil then
    if GetPlayer.IsDockedToShip then StationPanel.OnClose;
  if not ReopenRequested then AmbientSound.SetVolume(0);
end;
{ @end $4FF0A8 }

{ @routine $4FF200 TfGoodsShop2_RefreshGoodsDisplay }
procedure TfGoodsShop2.RefreshGoodsDisplay;
var
  Good: Byte;
  I, J, IconCount, SellPrice, OldCost: Integer;
  Panel: TPanelGI;
  Image: TImageGI;
  ImageName, Color: WideString;
  Location: TObject;
begin
  if GetPlayer.InNormalSpace then
  begin
    for Good := Low(TGoodsIndex) to High(TGoodsIndex) do
    begin
      TradeRows[Good].Count := TalkShip.CargoGoods[Good].Count;
      TradeRows[Good].MaximumPrice := GoodsMarket[Good].MaxPrice;
      if TalkShip.CargoGoods[Good].Count <= 0 then
      begin
        TradeRows[Good].PurchasePrice := Round(Max(GoodsMarket[Good].AveragePrice * 1.1, 0));
        TradeRows[Good].BaseSalePrice := Round(Max(GoodsMarket[Good].MinPrice, 0));
      end
      else
      begin
        TradeRows[Good].PurchasePrice := Round(Max(GoodsMarket[Good].AveragePrice * 1.1, TalkShip.CargoGoods[Good].TotalCost / TalkShip.CargoGoods[Good].Count * 1.3));
        TradeRows[Good].BaseSalePrice := Round(Max(GoodsMarket[Good].MinPrice, TalkShip.CargoGoods[Good].TotalCost / TalkShip.CargoGoods[Good].Count * 0.7));
      end;
    end;
    PartnerCargoLimit := TalkShip.GetCargoFreeSpace - TalkShip.GetDesiredCargoFreeSpace;
    PartnerMoneyLimit := TalkShip.Money;
  end;
  with GetByName('DownLeft') do SetActive((DraggedGoodsIndex >= 10) and (DraggedGoodsIndex < 20));
  with GetByName('DownRight') do SetActive((DraggedGoodsIndex >= 0) and (DraggedGoodsIndex < 10));
  for I := 0 to 7 do
  begin
    Good := ShopGoodsOrder[I];
    with GetByName('Tov' + IntToStr(I)) as TGraphButtonGI do
    begin
      MouseEnterCallback := GoodsMouseEnter;
      MouseLeaveCallback := GoodsMouseLeave;
      SetDisabled((((DraggedGoodsIndex >= 10) and (DraggedGoodsIndex < 20)) or (GetPlayer.GetLocationGoodsEntry(ShopGoodsOrder[I]).Count <= 0)) and
        ((DraggedGoodsIndex < 10) or (DraggedGoodsIndex >= 20) or (DraggedGoodsIndex mod 10 <> I)));
    end;
    with GetByName('Tov' + IntToStr(I + 10)) as TGraphButtonGI do
    begin
      MouseEnterCallback := GoodsMouseEnter;
      MouseLeaveCallback := GoodsMouseLeave;
      SetDisabled((((DraggedGoodsIndex >= 0) and (DraggedGoodsIndex < 10)) or (GetPlayer.CargoGoods[ShopGoodsOrder[I]].Count <= 0)) and
        ((DraggedGoodsIndex < 0) or (DraggedGoodsIndex >= 10) or (DraggedGoodsIndex mod 10 <> I)));
    end;
    GetByName('TovPermit' + IntToStr(I + 1)).SetActive(GetPlayer.IsCargoGoodIllegalOnCurrentPlanet(ShopGoodsOrder[I]));
    GetByName('TovPermit' + IntToStr(I + 10 + 1)).SetActive(GetByName('TovPermit' + IntToStr(I + 1)).Active);
    Panel := GetByName('TovCool' + IntToStr(I + 1)) as TPanelGI;
    Panel.Invalidate;
    Panel.FreeOwnedChildren;
    if GetPlayer.GetLocationGoodsEntry(Good).Count <= 0 then IconCount := 0
    else IconCount := Round(RemapClamped(Galaxy.GetGoodsPricePercent(Good, GetPlayer.ShopGoodsPurchasePrice(Good, nil)), 0, 30, 3, 0));
    ImageName := 'Good';
    for J := 0 to IconCount - 1 do
    begin
      Image := TImageGI.Create(Panel);
      Image.SetImagePath('GI,Bm.FormGoods2.' + GiResourceSuffix + ImageName);
      Image.SetSize(Image.GetContentSize);
      Image.SetPosition(Classes.Point(Panel.ClientSize.X - (Image.ClientSize.X + 1) * (J + 1), 0));
    end;
    Panel := GetByName('TovCool' + IntToStr(I + 10 + 1)) as TPanelGI;
    Panel.Invalidate;
    Panel.FreeOwnedChildren;
    OldCost := Round(GetPlayer.GetAverageCargoCost(Good));
    SellPrice := GetPlayer.ShopGoodsSellPrice(Good, nil);
    if GetPlayer.CargoGoods[Good].Count > 0 then
    begin
      if SellPrice > OldCost then IconCount := 1 else IconCount := 0;
    end
    else IconCount := 0;
    ImageName := 'Good';
    for J := 0 to IconCount - 1 do
    begin
      Image := TImageGI.Create(Panel);
      Image.SetImagePath('GI,Bm.FormGoods2.' + GiResourceSuffix + ImageName);
      Image.SetSize(Image.GetContentSize);
      Image.SetPosition(Classes.Point(Panel.ClientSize.X - (Image.ClientSize.X + 1) * (J + 1), 0));
    end;
  end;
  for I := 0 to 7 do
  begin
    Good := ShopGoodsOrder[I];
    Panel := GetByName('TovImgCnt' + IntToStr(I)) as TPanelGI;
    Panel.FreeOwnedChildren;
    Panel.Invalidate;
    IconCount := Round(GetPlayer.GetLocationGoodsEntry(Good).Count / GoodsMarket[Good].BaseStock * 6);
    if (IconCount <= 0) and (GetPlayer.GetLocationGoodsEntry(Good).Count >= 1) then IconCount := 1
    else if IconCount > 6 then IconCount := 6;
    for J := 0 to IconCount - 1 do
    begin
      Image := TImageGI.Create(Panel);
      Image.SetImagePath('GI,Bm.FormGoods2.' + GiResourceSuffix + 'Goods' + IntToStr(I + 1));
      if I in [2, 4, 5, 6] then Image.SetPosition(Classes.Point(J * GiScalePixels(12), 0))
      else Image.SetPosition(Classes.Point(J * GiScalePixels(11), 0));
      Image.SetDepth(J);
      Image.SetSize(Image.GetContentSize);
    end;
    Color := '';
    if GetPlayer.GetLocationGoodsEntry(Good).Count < 0 then RaiseWideMessage('Player.ShopGoods(it).Cnt<0')
    else if GetPlayer.GetLocationGoodsEntry(Good).Count = 0 then Color := OutOfStockColor;
    { Native writes this sell-price label once with the market color, then again with the cargo color below. }
    (GetByName('TovPrice' + IntToStr(I + 10)) as TLabelGI).Text := WrapTextInColor(IntToStr(GetPlayer.ShopGoodsSellPrice(Good, nil)), Color);
    (GetByName('TovCnt' + IntToStr(I)) as TLabelGI).Text := WrapTextInColor(IntToStr(GetPlayer.GetLocationGoodsEntry(Good).Count), Color);
    (GetByName('TovPrice' + IntToStr(I)) as TLabelGI).Text := WrapTextInColor(IntToStr(GetPlayer.ShopGoodsPurchasePrice(Good, nil)), Color);
    Panel := GetByName('TovImgCnt' + IntToStr(I + 10)) as TPanelGI;
    Panel.FreeOwnedChildren;
    IconCount := Round(GetPlayer.CargoGoods[Good].Count / GoodsMarket[Good].BaseStock * 6);
    if (IconCount <= 0) and (GetPlayer.CargoGoods[Good].Count >= 1) then IconCount := 1
    else if IconCount > 6 then IconCount := 6;
    for J := 0 to IconCount - 1 do
    begin
      Image := TImageGI.Create(Panel);
      Image.SetImagePath('GI,Bm.FormGoods2.' + GiResourceSuffix + 'Goods' + IntToStr(I + 1));
      { Unlike the market row, native cargo-icon spacing does not use GiScalePixels. }
      if I in [4, 5, 6] then Image.SetPosition(Classes.Point(J * 12, 0))
      else Image.SetPosition(Classes.Point(J * 11, 0));
      Image.SetDepth(J);
      Image.SetSize(Image.GetContentSize);
    end;
    Color := '';
    if GetPlayer.CargoGoods[Good].Count < 0 then RaiseWideMessage('Player.FGoods[it].Cnt<0')
    else if GetPlayer.CargoGoods[Good].Count = 0 then Color := OutOfStockColor;
    (GetByName('TovCnt' + IntToStr(I + 10)) as TLabelGI).Text := WrapTextInColor(IntToStr(GetPlayer.CargoGoods[Good].Count), Color);
    (GetByName('TovPrice' + IntToStr(I + 10)) as TLabelGI).Text := WrapTextInColor(IntToStr(GetPlayer.ShopGoodsSellPrice(Good, nil)), Color);
  end;
  if GetPlayer.IsOnPlanet then Location := GetPlayer.CurrentPlanet
  else if GetPlayer.IsDockedToShip then Location := GetPlayer.DockedTo
  else if GetPlayer.InNormalSpace then Location := TalkShip
  else Location := nil;
  with GetByName('UserMsgAdd') as TGraphButtonGI do
    if GetPlayer.InNormalSpace then SetDisabled(True)
    else SetDisabled(FindPlayerBubbleByText(BuildPriceText(Location), False) <> nil);
end;
{ @end $4FF200 }

{ @routine $5006E0 TfGoodsShop2_GoodsMouseUp }
procedure TfGoodsShop2.GoodsMouseUp(Sender: TObjectGI; KeyState: Cardinal; Point: TPoint);
label
  TradeFinished;
var
  I, Index, Count, Price, Maximum, TotalLimit, Available, Limit: Integer;
  OverMarket, OverCargo: Boolean;
  Description: WideString;
begin
  OverMarket := False;
  OverCargo := False;
  if (GetByName('DownLeft') as TImageGI).HitTestPixel(Point) then OverMarket := True
  else if (GetByName('DownRight') as TImageGI).HitTestPixel(Point) then OverCargo := True
  else
  begin
    if DraggedGoodsIndex >= 0 then
    begin
      DraggedGoodsIndex := -1;
      UpdateActionCursor(False);
      RefreshGoodsDisplay;
    end;
    Exit;
  end;
  Index := -1;
  for I := 0 to 7 do
  begin
    with GetByName('Tov' + IntToStr(I)) as TGraphButtonGI do
      if ContainsPoint(GetCursorPoint) then begin Index := I; Break; end;
    with GetByName('Tov' + IntToStr(I + 10)) as TGraphButtonGI do
      if ContainsPoint(GetCursorPoint) then begin Index := I + 10; Break; end;
  end;
  if (Index < 0) and ((DraggedGoodsIndex < 0) or
    (OverMarket and (DraggedGoodsIndex >= 0) and (DraggedGoodsIndex < 10)) or
    (OverCargo and (DraggedGoodsIndex >= 10) and (DraggedGoodsIndex < 20))) then
  begin
    DraggedGoodsIndex := -1;
    UpdateActionCursor(False);
    RefreshGoodsDisplay;
  end
  else if (DraggedGoodsIndex < 0) or
    ((DraggedGoodsIndex >= 0) and (DraggedGoodsIndex < 10) and (Index >= 0) and (Index < 10)) or
    ((DraggedGoodsIndex >= 10) and (DraggedGoodsIndex < 20) and (Index >= 10) and (Index < 20)) then
  begin
    if Index = DraggedGoodsIndex then DraggedGoodsIndex := -1
    else if GetAvailableGoodsCount(Index) > 0 then DraggedGoodsIndex := Index;
    UpdateActionCursor(False);
    RefreshGoodsDisplay;
    with GetByName('Tov' + IntToStr(Index)) as TGraphButtonGI do
    begin
      SetDown(False);
      SetHovered(False);
      SetHovered(True);
    end;
  end;
  if DraggedGoodsIndex >= 0 then
  begin
    Count := GetMaximumTradeCount(DraggedGoodsIndex, False);
    if (Count <= 0) and ((DraggedGoodsIndex >= 10) or GetPlayer.InNormalSpace or
      (GetMaximumTradeCount(DraggedGoodsIndex, True) <= 0)) then
    begin
      if GetPlayer.InNormalSpace then
      begin
        if (DraggedGoodsIndex >= 10) and (DraggedGoodsIndex < 20) then
        begin
          if PartnerCargoLimit <= 0 then ShowMessageBoxGI(Self, TalkShip.LookupTalkText('Talk.Trade.NoSpace'), messagebox_cancel or messagebox_error)
          else ShowMessageBoxGI(Self, TalkShip.LookupTalkText('Talk.Trade.NoMoney'), messagebox_ok or messagebox_error);
          goto TradeFinished;
        end;
        if DraggedGoodsIndex < 10 then
          if GetPlayer.GetLocationGoodsEntry(ShopGoodsOrder[DraggedGoodsIndex]).Count > 0 then
          begin
            if GetPlayer.GetCargoFreeSpace <= 0 then FlashCargoWarning;
            if GetPlayer.ShopGoodsPurchasePrice(ShopGoodsOrder[DraggedGoodsIndex], nil) > GetPlayer.Money then FlashMoneyWarning;
            DraggedGoodsIndex := -1;
            UpdateActionCursor(False);
            RefreshGoodsDisplay;
            BreakUiMessage;
            Exit;
          end;
      end
      else if DraggedGoodsIndex < 10 then
        if GetPlayer.GetLocationGoodsEntry(ShopGoodsOrder[DraggedGoodsIndex]).Count > 0 then
        begin
          if GetPlayer.GetCargoFreeSpace <= 0 then MainPanel.FlashCargoWarning;
          if GetPlayer.ShopGoodsPurchasePrice(ShopGoodsOrder[DraggedGoodsIndex], nil) > GetPlayer.Money then MainPanel.FlashMoneyWarning;
        end;
    end
    else
    begin
      Limit := Max(0, Count);
      if DraggedGoodsIndex < 10 then
      begin
        Description := FormatText1(LocalizedText('FormGS.Buy'), DialogHighlightColorTag, '<Name>', LowerCaseWideString(GoodsMarket[ShopGoodsOrder[DraggedGoodsIndex mod 10]].TradeName));
        Price := GetPlayer.ShopGoodsPurchasePrice(ShopGoodsOrder[DraggedGoodsIndex mod 10], nil);
        Maximum := GetPlayer.GetLocationGoodsEntry(ShopGoodsOrder[DraggedGoodsIndex]).Count;
        Available := GetPlayer.GetCargoFreeSpace;
        TotalLimit := GetPlayer.Money;
        if not GetPlayer.InNormalSpace then Limit := Min(Maximum, TotalLimit div Price);
      end
      else
      begin
        Description := FormatText1(LocalizedText('FormGS.Sell'), DialogHighlightColorTag, '<Name>', LowerCaseWideString(GoodsMarket[ShopGoodsOrder[DraggedGoodsIndex mod 10]].TradeName));
        Price := GetPlayer.ShopGoodsSellPrice(ShopGoodsOrder[DraggedGoodsIndex mod 10], nil);
        Maximum := GetPlayer.CargoGoods[ShopGoodsOrder[DraggedGoodsIndex - 10]].Count;
        if not GetPlayer.InNormalSpace then
        begin
          Available := 1000000000;
          TotalLimit := 1000000000;
        end
        else
        begin
          Available := PartnerCargoLimit;
          TotalLimit := PartnerMoneyLimit;
          Limit := 1000000000;
        end;
      end;
      Count := Max(0, Count);
      if ShowCountDialog(Self, 'GI,' + GetItemTypeBitmapPath(TItemType(ShopGoodsOrder[DraggedGoodsIndex mod 10])),
        Description, 0, Maximum, Limit, Price, Max(0, Available), TotalLimit, Count) = 1 then
      begin
        if (GetMaximumTradeCount(DraggedGoodsIndex, False) < Count) and (DraggedGoodsIndex >= 10) and GetPlayer.InNormalSpace then
        begin
          if Count > PartnerCargoLimit then ShowMessageBoxGI(Self, TalkShip.LookupTalkText('Talk.Trade.NoSpace'), messagebox_cancel or messagebox_error)
          else ShowMessageBoxGI(Self, TalkShip.LookupTalkText('Talk.Trade.NoMoney'), messagebox_ok or messagebox_error);
        end
        else if (Count > 0) and (GetMaximumTradeCount(DraggedGoodsIndex, not GetPlayer.InNormalSpace) >= Count) then
        begin
          // Native legality check uses the hovered row, even when a different
          // row supplied the dragged good; preserve that original selection.
          if GetPlayer.IsCargoGoodIllegalOnCurrentPlanet(ShopGoodsOrder[Index mod 10]) then
            if ShowMessageBoxGI(Self, LanguageDataConfig.GetParamByPathOrMarker('FormGS.NotPermitGoods'), messagebox_ok or messagebox_cancel) <> messagebox_result_ok then
            begin
              DraggedGoodsIndex := -1;
              UpdateActionCursor(False);
              RefreshGoodsDisplay;
              FinishModalTrade;
              BreakUiMessage;
              Exit;
            end;
          if not GetPlayer.InNormalSpace then Galaxy.CheckIntegrityChecksum(136);
          if GetPlayer.InNormalSpace then
          begin
            if DraggedGoodsIndex < 10 then
            begin
              TalkShip.SetMoney(TalkShip.Money + Count * GetPlayer.ShopGoodsPurchasePrice(ShopGoodsOrder[DraggedGoodsIndex mod 10], nil));
              Dec(TalkShip.CargoGoods[ShopGoodsOrder[DraggedGoodsIndex]].TotalCost, Count * GetPlayer.ShopGoodsPurchasePrice(ShopGoodsOrder[DraggedGoodsIndex mod 10], nil));
              Dec(TalkShip.CargoGoods[ShopGoodsOrder[DraggedGoodsIndex]].Count, Count);
            end
            else
            begin
              TalkShip.SetMoney(TalkShip.Money - Count * GetPlayer.ShopGoodsSellPrice(ShopGoodsOrder[DraggedGoodsIndex mod 10], nil));
              Inc(TalkShip.CargoGoods[ShopGoodsOrder[DraggedGoodsIndex mod 10]].TotalCost, Count * GetPlayer.ShopGoodsSellPrice(ShopGoodsOrder[DraggedGoodsIndex mod 10], nil));
              Inc(TalkShip.CargoGoods[ShopGoodsOrder[DraggedGoodsIndex mod 10]].Count, Count);
            end;
            TalkShip.RefreshDerivedStats(True);
          end;
          if DraggedGoodsIndex < 10 then
          begin
            SoundManager.PlaySound('Sound.Buy');
            GetPlayer.BuyGoodsFromLocation(ShopGoodsOrder[DraggedGoodsIndex], Count);
          end
          else
          begin
            SoundManager.PlaySound('Sound.Sell');
            GetPlayer.SellGoodsToLocation(ShopGoodsOrder[DraggedGoodsIndex - 10], Count);
          end;
          if not GetPlayer.InNormalSpace then Galaxy.PrimeIntegrityChecksum(137);
          if GetPlayer.IsOnPlanet then
            if GetPlayer.CurrentPlanet.GetRelationLevelToShip(GetPlayer) = relation_level_hostile then
            begin
              RequestedScreenId := screen_government;
              RequestClose(1);
            end;
        end;
      end;
    end;
  TradeFinished:
    DraggedGoodsIndex := -1;
    UpdateActionCursor(False);
    RefreshGoodsDisplay;
    FinishModalTrade;
  end;
  BreakUiMessage;
end;
{ @end $5006E0 }

{ @routine $501384 TfGoodsShop2_GoodsRightMouseDown }
procedure TfGoodsShop2.GoodsRightMouseDown(Sender: TObjectGI; KeyState: Cardinal; Point: TPoint);
begin
  if DraggedGoodsIndex >= 0 then
  begin
    DraggedGoodsIndex := -1;
    UpdateActionCursor(False);
    RefreshGoodsDisplay;
  end;
end;
{ @end $501384 }

{ @routine $5013C4 TfGoodsShop2_GoodsMouseMove }
procedure TfGoodsShop2.GoodsMouseMove(Sender: TObjectGI; KeyState: Cardinal; Point: TPoint);
var
  Index, Count, Price: Integer;
  Control: TObjectGI;
  I, Profit: Integer;
  Action, Color, Text: WideString;
  Good: Byte;
begin
  if GetPlayer = nil then Exit;
  Index := -1;
  Text := '';
  if DraggedGoodsIndex >= 0 then Index := DraggedGoodsIndex
  else
    for I := 0 to 7 do
    begin
      Control := GetByName('Tov' + IntToStr(I));
      with Control as TGraphButtonGI do
        if ContainsPoint(GetCursorPoint) then begin Index := I; Break; end;
      Control := GetByName('Tov' + IntToStr(I + 10));
      with Control as TGraphButtonGI do
        if ContainsPoint(GetCursorPoint) then begin Index := I + 10; Break; end;
    end;
  if Index >= 0 then
  begin
    Good := ShopGoodsOrder[Index mod 10];
    if ((Index < 10) and (GetPlayer.GetLocationGoodsEntry(Good).Count > 0)) or
      ((Index >= 10) and (GetPlayer.CargoGoods[Good].Count > 0)) then
    begin
      if Index < 10 then
      begin
        Action := 'Buy';
        Price := GetPlayer.ShopGoodsPurchasePrice(Good, nil);
        Count := GetPlayer.GetLocationGoodsEntry(Good).Count;
        Profit := 0;
      end
      else
      begin
        Action := 'Sale';
        Price := GetPlayer.ShopGoodsSellPrice(Good, nil);
        Count := GetPlayer.CargoGoods[Good].Count;
        Profit := GetPlayer.ShopGoodsSellPrice(Good, nil) - Integer(Round(GetPlayer.GetAverageCargoCost(Good)));
      end;
      Text := LookupLocalizedTextByKey('FormGS.' + Action + 'Help');
      ReplaceTextToken(Text, '<Goods>', GoodsMarket[Good].TradeName, TextHighlightColorTag);
      ReplaceTextToken(Text, '<Count>', IntToStr(Count), TextHighlightColorTag);
      ReplaceTextToken(Text, '<Cost>', IntToStr(Price), TextHighlightColorTag);
      if Profit > 0 then Color := GreenColorTag
      else if Profit < 0 then Color := RedColorTag
      else if Profit = 0 then Color := '';
      ReplaceTextToken(Text, '<OldCost>', IntToStr(Round(GetPlayer.GetAverageCargoCost(Good))), Color);
      ReplaceTextToken(Text, '<Profit>', IntToStr(Profit), TextHighlightColorTag);
    end
    else if Index < 10 then
    begin
      if GetPlayer.IsOutsideStarSpace then
        Text := FormatText1(LookupLocalizedTextByKey('FormGS.NotGoodsForBuyHelp'), TextHighlightColorTag, '<Goods>', LowerCaseWideString(GoodsMarket[Good].DisplayName))
      else Text := FormatText1(LookupLocalizedTextByKey('FormGS.NotGoodsForBuyHelpInShip'), TextHighlightColorTag, '<Goods>', LowerCaseWideString(GoodsMarket[Good].DisplayName));
    end
    else Text := FormatText1(LookupLocalizedTextByKey('FormGS.NotGoodsForSaleHelp'), TextHighlightColorTag, '<Goods>', LowerCaseWideString(GoodsMarket[Good].DisplayName));
  end;
  if (HoveredControl = nil) or (HoveredControl.HelpText = '') then ShowHelpText(Text, Text <> '');
end;
{ @end $5013C4 }

{ @routine $501AAC TfGoodsShop2_UpdateActionCursor }
procedure TfGoodsShop2.UpdateActionCursor(CanTake: Boolean);
var
  Found: Boolean;
  Index: Integer;
begin
  if GetPlayer = nil then Exit;
  if DraggedGoodsIndex >= 0 then
    SetCursorImage('GI,' + GetItemTypeBitmapPath(TItemType(ShopGoodsOrder[DraggedGoodsIndex mod 10])), Classes.Point(16, 16))
  else
  begin
    Found := False;
    for Index := 0 to 7 do
    begin
      with GetByName('Tov' + IntToStr(Index)) as TGraphButtonGI do
        if (ContainsPoint(GetCursorPoint)) and (GetPlayer.GetLocationGoodsEntry(ShopGoodsOrder[Index]).Count > 0) then
        begin Found := True; Break; end;
      with GetByName('Tov' + IntToStr(Index + 10)) as TGraphButtonGI do
        if (ContainsPoint(GetCursorPoint)) and (GetPlayer.CargoGoods[ShopGoodsOrder[Index]].Count > 0) then
        begin Found := True; Break; end;
    end;
    if Found then
    begin
      if not IsCursorImageSelected('Take') then SetCursorByName('Take');
    end
    else if not IsCursorImageSelected('Main') then SetCursorByName('Main');
  end;
end;
{ @end $501AAC }

{ @routine $501CEC TfGoodsShop2_GoodsMouseEnter }
procedure TfGoodsShop2.GoodsMouseEnter(Sender: TObjectGI);
begin
  UpdateActionCursor(False);
end;
{ @end $501CEC }

{ @routine $501CF4 TfGoodsShop2_GoodsMouseLeave }
procedure TfGoodsShop2.GoodsMouseLeave(Sender: TObjectGI);
begin
  UpdateActionCursor(False);
end;
{ @end $501CF4 }

{ @routine $501CFC TfGoodsShop2_GetMaximumTradeCount }
function TfGoodsShop2.GetMaximumTradeCount(Index: Integer; IgnoreCargoSpace: Boolean): Integer;
var Total: Double;
begin
  if (Index >= 0) and (Index < 10) then
  begin
    Result := GetPlayer.GetLocationGoodsEntry(ShopGoodsOrder[Index]).Count;
    if (GetPlayer.GetCargoFreeSpace < Result) and not IgnoreCargoSpace then
      Result := GetPlayer.GetCargoFreeSpace;
    Total := Result;
    Total := GetPlayer.ShopGoodsPurchasePrice(ShopGoodsOrder[Index], nil) * Total;
    if (Result * GetPlayer.ShopGoodsPurchasePrice(ShopGoodsOrder[Index], nil) > GetPlayer.Money) or (Total > MaxMonetaryValue) then
      Result := GetPlayer.Money div GetPlayer.ShopGoodsPurchasePrice(ShopGoodsOrder[Index], nil);
  end
  else
  begin
    Result := GetPlayer.CargoGoods[ShopGoodsOrder[Index - 10]].Count;
    if GetPlayer.InNormalSpace then
    begin
      if PartnerCargoLimit < Result then Result := PartnerCargoLimit;
      if Result * TalkShip.ShopGoodsSellPrice(ShopGoodsOrder[Index - 10], nil) > PartnerMoneyLimit then
        Result := PartnerMoneyLimit div TalkShip.ShopGoodsSellPrice(ShopGoodsOrder[Index - 10], nil);
    end;
  end;
end;
{ @end $501CFC }

{ @routine $501E5C TfGoodsShop2_GetAvailableGoodsCount }
function TfGoodsShop2.GetAvailableGoodsCount(Index: Integer): Integer;
begin
  if (Index >= 0) and (Index < 10) then Result := GetPlayer.GetLocationGoodsEntry(ShopGoodsOrder[Index]).Count
  else Result := GetPlayer.CargoGoods[ShopGoodsOrder[Index - 10]].Count;
end;
{ @end $501E5C }

{ @routine $501E94 TfGoodsShop2_BuildPriceText }
function TfGoodsShop2.BuildPriceText(Location: TObject): WideString;
var
  RowNumber, SeparatorLength, Stock: Integer;
  Text, Title, Info, Separator: WideString;
  Good, Index: Byte;
  SavedPlanet: TPlanet;
  SavedDockedTo: TShip;
begin
  if GiResourceVariant = 1 then SeparatorLength := 76 else SeparatorLength := 95;
  for RowNumber := 1 to SeparatorLength do Separator := Separator + '-';
  if Location is TPlanet then
    Title := FormatText1(LocalizedColorText('FormGS.PlanetInfo'), TextHighlightColorTag, '<Planet>', (Location as TPlanet).Name)
  else if Location is TRuins then
    Title := WrapTextInColor((Location as TRuins).GetColoredFullName(TextHighlightColorTag), '')
  else if GetPlayer.InNormalSpace then Title := WrapTextInColor(TalkShip.GetFullName(' '), TextHighlightColorTag);
  Text := '<td=' + IntToStr(GiScalePixels(0)) + '>' + '<align=left>' + Title + '</align>';
  Text := Text + '<td=' + IntToStr(GiScalePixels(230)) + '>' + '<align=center>' +
    WrapTextInColor(Galaxy.FormatTurnDate(Galaxy.CurrentTurn), GreenColorTag) + '</align>';
  if Location is TPlanet then
    Info := FormatText1(LocalizedColorText('FormGS.StarInfo'), TextHighlightColorTag, '<Star>', (Location as TPlanet).CurrentStar.Name)
  else if Location is TShip then
    Info := FormatText1(LocalizedColorText('FormGS.StarInfo'), TextHighlightColorTag, '<Star>', (Location as TShip).CurrentStar.Name);
  Text := Text + '<td=' + IntToStr(GiScalePixels(400)) + '>' + '<align=center>' + WrapTextInColor(Info, '') + '</align>';
  Text := Text + #13#10 + Separator;
  Text := Text + #13#10 + '<td=' + IntToStr(GiScalePixels(10)) + '>' + '<align=center>' +
    WrapTextInColor(LocalizedColorText('FormGS.ColumnNumber'), TextHighlightColorTag) + '</align>';
  Text := Text + '<td=' + IntToStr(GiScalePixels(30)) + '>' + '<align=left>' +
    WrapTextInColor(LocalizedColorText('FormGS.ColumnName'), TextHighlightColorTag) + '</align>';
  Text := Text + '<td=' + IntToStr(GiScalePixels(190)) + '>' + '<align=center>' +
    WrapTextInColor(LocalizedColorText('FormGS.ColumnCount'), TextHighlightColorTag) + '</align>';
  Text := Text + '<td=' + IntToStr(GiScalePixels(300)) + '>' + '<align=center>' +
    WrapTextInColor(LocalizedColorText('FormGS.ColumnCost'), TextHighlightColorTag) + '</align>';
  Text := Text + '<td=' + IntToStr(GiScalePixels(410)) + '>' + '<align=center>' +
    WrapTextInColor(LocalizedColorText('FormGS.ColumnLegality'), TextHighlightColorTag) + '</align>';
  Text := Text + #13#10 + Separator;
  RowNumber := 1;
  for Index := 0 to 7 do
  begin
    Good := GoodsTextOrder[Index];
    Stock := 0;
    if Location is TPlanet then Stock := (Location as TPlanet).Goods[Good].Count
    else if Location is TRuins then Stock := (Location as TRuins).ShopGoods[Good].Count
    else RaiseWideMessage('no goods shop');
    Text := Text + #13#10 + '<td=' + IntToStr(GiScalePixels(10)) + '>' + '<align=center>' +
      WrapTextInColor(IntToStr(RowNumber), '') + '</align>';
    Inc(RowNumber);
    Text := Text + '<td=' + IntToStr(GiScalePixels(30)) + '>' + '' + WrapTextInColor(GoodsMarket[Good].DisplayName, '') + '';
    Text := Text + '<td=' + IntToStr(GiScalePixels(190)) + '>' + '<align=center>' + WrapTextInColor(IntToStr(Stock), '') + '</align>';
    Text := Text + '<td=' + IntToStr(GiScalePixels(285)) + '><align=right>' +
      WrapTextInColor(IntToStr(GetPlayer.ShopGoodsPurchasePrice(Good, Location)), '') + '</align>';
    Text := Text + '<td=' + IntToStr(GiScalePixels(300)) + '><align=center>' + WrapTextInColor('/', '') + '</align>';
    Text := Text + '<td=' + IntToStr(GiScalePixels(335)) + '><align=right>' +
      WrapTextInColor(IntToStr(GetPlayer.ShopGoodsSellPrice(Good, Location)), '') + '</align>';
    SavedPlanet := GetPlayer.CurrentPlanet;
    SavedDockedTo := GetPlayer.DockedTo;
    // Both native writes clear CurrentPlanet; retain the original duplicate assignment.
    GetPlayer.CurrentPlanet := nil;
    GetPlayer.CurrentPlanet := nil;
    if Location is TPlanet then GetPlayer.CurrentPlanet := TPlanet(Location)
    else if Location is TRuins then GetPlayer.DockedTo := TShip(Location);
    if not GetPlayer.IsCargoGoodIllegalOnCurrentPlanet(Good) then Info := LookupLocalizedTextByKey('FormGS.LegalityOk')
    else Info := WrapTextInColor(LookupLocalizedTextByKey('FormGS.LegalityNo'), RedColorTag);
    GetPlayer.CurrentPlanet := SavedPlanet;
    GetPlayer.DockedTo := SavedDockedTo;
    Text := Text + '<td=' + IntToStr(GiScalePixels(405)) + '><align=center>' + WrapTextInColor(Info, '') + '</align>';
  end;
  Result := Text;
end;
{ @end $501E94 }

{ @routine $502DC0 TfGoodsShop2_SavePricesClicked }
procedure TfGoodsShop2.SavePricesClicked(Sender: TObjectGI);
var
  Location: TObject;
begin
  (GetByName('UserMsgAdd') as TGraphButtonGI).SetDisabled(True);
  SoundManager.PlaySound('Sound.UserMsgAdd');
  if GetPlayer.IsOnPlanet then Location := GetPlayer.CurrentPlanet
  else if GetPlayer.IsDockedToShip then Location := GetPlayer.DockedTo
  else if GetPlayer.InNormalSpace then Location := TalkShip else Location := nil;
  AddOrUpdatePlayerBubble(message_user_note, Galaxy.CurrentTurn, BuildPriceText(Location), StarMapScreen.GetPriceSnapshotKey(Location));
  MainPanel.RebuildMessageButtons(False);
  FinishModalTrade;
end;
{ @end $502DC0 }

{ @routine $502F08 TfGoodsShop2_EndTurnClicked }
procedure TfGoodsShop2.EndTurnClicked(Sender: TObjectGI);
begin
  if GetPlayer = nil then Exit;
  if GetPlayer.QueuedTravelTarget <> nil then Exit;
  if GetPlayer.IsDockedToShip and (GetPlayer.DockedTo.TypeId = station_dominion) and
    (GetPlayer.DockedTo.Order = order_teleport) and (Cardinal(GetPlayer.DockedTo.OrderStateData) > 0) and not GetPlayer.DockedTo.InHyperspace then
  begin
    RuinsTalkScreen.DepartWithStation(1);
    Exit;
  end;
  if GetPlayer.IsDockedToShip and (GetPlayer.DockedTo.TypeId = station_dominion) and
    ((GetPlayer.DockedTo as TRuins).FlyToStar <> nil) and ((GetPlayer.DockedTo as TRuins).FlyToStar <> GetPlayer.CurrentStar) and
    ((GetPlayer.DockedTo as TRuins).FlyDate <= Galaxy.CurrentTurn) then
  begin
    RuinsTalkScreen.DepartWithStation(1);
    Exit;
  end;
  if GetPlayer.IsDockedToShip and (GetPlayer.DockedTo.TypeId = station_military_base) and
    ((GetPlayer.DockedTo as TRuins).FlyToStar <> nil) and ((GetPlayer.DockedTo as TRuins).FlyToStar <> GetPlayer.CurrentStar) and
    ((GetPlayer.DockedTo as TRuins).FlyDate <= Galaxy.CurrentTurn) then
  begin
    if GetPlayer.Speed <= 0 then
    begin
      RuinsTalkScreen.DepartWithStation(1);
      Exit;
    end;
    StationPanel.TakeOffForStationTravel;
  end
  else
  begin
    (GetByName('UserMsgAdd') as TGraphButtonGI).SetDisabled(False);
    if DraggedGoodsIndex >= 0 then
    begin
      DraggedGoodsIndex := -1;
      UpdateActionCursor(False);
      RefreshGoodsDisplay;
    end;
    if not GetPlayer.InNormalSpace then Galaxy.CheckIntegrityChecksum(138);
    RestoreTemporaryShopStock;
    MainPanel.EndTurnClicked(Sender);
    if ExitCode = 0 then
    begin
      BuildTemporaryShopSlotGrid;
      if not GetPlayer.InNormalSpace then Galaxy.PrimeIntegrityChecksum(139);
      RefreshGoodsDisplay;
      MainPanel.RebuildMessageButtons(False);
    end;
  end;
end;
{ @end $502F08 }

{ @routine $5031BC TfGoodsShop2_GalaxyClicked }
procedure TfGoodsShop2.GalaxyClicked(Sender: TObjectGI);
begin
  AmbientSound.SetVolume(0);
  MainPanel.GalaxyClicked(Sender);
  AmbientSound.SetVolume(1);
end;
{ @end $5031BC }

{ @routine $5031F0 TfGoodsShop2_QuestClicked }
procedure TfGoodsShop2.QuestClicked(Sender: TObjectGI);
begin
  AmbientSound.SetVolume(0);
  MainPanel.QuestClicked(Sender);
  AmbientSound.SetVolume(1);
end;
{ @end $5031F0 }

{ @routine $503224 TfGoodsShop2_MenuClicked }
procedure TfGoodsShop2.MenuClicked(Sender: TObjectGI);
begin
  AmbientSound.SetVolume(0);
  MainPanel.MenuClicked(Sender);
  AmbientSound.SetVolume(1);
end;
{ @end $503224 }

{ @routine $503258 TfGoodsShop2_ShipClicked }
procedure TfGoodsShop2.ShipClicked(Sender: TObjectGI);
begin
  if ExitCode <> 0 then Exit;
  if DraggedGoodsIndex >= 0 then
  begin
    DraggedGoodsIndex := -1;
    UpdateActionCursor(False);
    RefreshGoodsDisplay;
  end;
  AmbientSound.SetVolume(0);
  Self.ShowCursor := False;
  Present;
  CaptureScreenBackground(True, 0);
  Self.ShowCursor := True;
  ShipScreen.PlayTransitionSounds := True;
  if not GetPlayer.InNormalSpace then Galaxy.CheckIntegrityChecksum(142);
  while True do
  begin
    RunShipEquipment(Self);
    MainPanel.RefreshMoneyAndCargo;
    MainPanel.RebuildMessageButtons(False);
    RefreshGoodsDisplay;
    if not ShipScreen.ReopenRequested then Break;
    Self.ShowCursor := False;
    DrawQueuedUpdateRects;
    CaptureScreenBackground(True, 0);
    Self.ShowCursor := True;
  end;
  if not GetPlayer.InNormalSpace then Galaxy.PrimeIntegrityChecksum(143);
  AmbientSound.SetVolume(1);
  if GetPlayer.IsOnPlanet then
    if GetPlayer.CurrentPlanet.GetRelationLevelToShip(GetPlayer) = relation_level_hostile then
    begin
      RequestedScreenId := screen_government;
      RequestClose(1);
    end;
end;
{ @end $503258 }

{ @routine $5033AC TfGoodsShop2_FinishModalTrade }
procedure TfGoodsShop2.FinishModalTrade;
begin
  if ParentLoop <> nil then
  begin
    ReopenRequested := True;
    RequestClose(1);
    BreakUiMessage;
  end;
end;
{ @end $5033AC }

{ @routine $5033CC TfGoodsShop2_CaptureMerchantBackground }
procedure TfGoodsShop2.CaptureMerchantBackground(Sender: TObjectGI);
var Position: TPoint;
begin
  if not HardwareRenderingEnabled then
    with GetByName('FaceGB') as TGraphBufGI do
    begin
      SetActive(False);
      if not ShowSystemMouse then Self.ShowCursor := False;
      DrawQueuedUpdateRects;
      if not ShowSystemMouse then Self.ShowCursor := True;
      Position := ToAbsolutePoint(Classes.Point(0, 0));
      GraphBuf.AllocateNative(ClientSize.X, ClientSize.Y);
      Ex_OKGR_Copy_XY_XY_WORD(GraphBuf.GetPixels, GraphBuf.PitchBytes, 0, 0,
        PAnsiChar(ScreenRenderBuffer.GetPixels) + Position.X * 2 + Position.Y * ScreenRenderBuffer.PitchBytes,
        ScreenRenderBuffer.PitchBytes, 0, 0, ClientSize.X, ClientSize.Y);
      GraphBuf.FlipHorizontal16;
      SetActive(True);
    end;
end;
{ @end $5033CC }

{ @routine $5034E4 TfGoodsShop2_MerchantAnimationComplete }
procedure TfGoodsShop2.MerchantAnimationComplete(Sender: TObjectGI);
var Sequence: Integer;
begin
  if Sender.UserValue = 1 then
  begin
    Sequence := RandomIntRange(1, 5);
    if Sequence in [1, 2] then Sequence := 1
    else if Sequence in [3, 4] then Sequence := 2
    else if Sequence in [5] then Sequence := 3
    else Sequence := 1;
  end
  else Sequence := 1;
  if Sender.UserValue = Sequence then Exit;
  Sender.UserValue := Sequence;
  with GetByName('FaceI') as TImageGI do
  begin
    ImageSourcePath := 'GI,Bm.Captain.' + GiResourceSuffix + 'ShopBot' + IntToStr(Cardinal(Sender.UserValue)) + 'i';
    SetHardwareMirrorHorizontal(HardwareRenderingEnabled);
    KindX := image_x_center;
    KindY := image_y_center;
    SetActive(True);
  end;
  with GetByName('FaceA') as TgaiGI do
  begin
    FirstFrameOnly := not AnimCaptain;
    SetImagePath('Bm.Captain.' + GiResourceSuffix + 'ShopBot' + IntToStr(Cardinal(Sender.UserValue)) + 'a');
    SetHardwareMirrorHorizontal(HardwareRenderingEnabled);
    SequenceIndex := 0;
    UpdateAutoGeometry;
    SetSequenceFrame(0);
    SetImageKindX(image_x_center);
    SetImageKindY(image_y_center);
    SetActive(True);
    RestartPlayback;
    CycleCompleteCallback := MerchantAnimationComplete;
  end;
end;
{ @end $5034E4 }

{ @routine $5037A0 TfGoodsShop2_CloseClicked }
procedure TfGoodsShop2.CloseClicked(Sender: TObjectGI);
begin
  if ParentLoop <> nil then
  begin
    RequestClose(1);
    BreakUiMessage;
  end;
end;
{ @end $5037A0 }

{ @routine $5037B8 TfGoodsShop2_RefreshMoneyWarning }
procedure TfGoodsShop2.RefreshMoneyWarning;
begin
  if MoneyWarningActive and not Odd(MoneyWarningTicks) then
  begin
    GetByName('ADD_WarningMoney').SetActive(True);
    with GetByName('ADD_Money') as TLabelGI do
    begin
      SetTextColor(CurrentPixelFormat.PackRgbBytes(255, 128, 61));
      Text := IntToStr(GetPlayer.Money);
      SetActive(True);
    end;
  end
  else
  begin
    GetByName('ADD_WarningMoney').SetActive(False);
    GetByName('ADD_Money').SetActive(False);
  end;
end;
{ @end $5037B8 }

{ @routine $5038F0 TfGoodsShop2_FlashMoneyWarning }
procedure TfGoodsShop2.FlashMoneyWarning;
begin
  if MoneyWarningTimer <> 0 then
  begin
    CancelCallbackTimer(MoneyWarningTimer);
    MoneyWarningTimer := 0;
  end;
  MoneyWarningTimer := ScheduleCallbackTimer(100, 100, MoneyWarningTick);
  MoneyWarningActive := True;
  MoneyWarningTicks := 6;
  RefreshMoneyWarning;
end;
{ @end $5038F0 }

{ @routine $503948 TfGoodsShop2_MoneyWarningTick }
procedure TfGoodsShop2.MoneyWarningTick(Timer: TCallbackTimerIdGI; UserData: Cardinal);
begin
  Dec(MoneyWarningTicks);
  if MoneyWarningTicks <= 0 then
  begin
    if MoneyWarningTimer <> 0 then
    begin
      CancelCallbackTimer(MoneyWarningTimer);
      MoneyWarningTimer := 0;
    end;
    MoneyWarningActive := False;
  end;
  RefreshMoneyWarning;
end;
{ @end $503948 }

{ @routine $503988 TfGoodsShop2_RefreshCargoWarning }
procedure TfGoodsShop2.RefreshCargoWarning;
begin
  if CargoWarningActive and not Odd(CargoWarningTicks) then
  begin
    GetByName('ADD_WarningSpace').SetActive(True);
    with GetByName('ADD_Space') as TLabelGI do
    begin
      SetTextColor(CurrentPixelFormat.PackRgbBytes(255, 128, 61));
      Text := IntToStr(GetPlayer.GetCargoFreeSpace);
      SetActive(True);
    end;
  end
  else
  begin
    GetByName('ADD_WarningSpace').SetActive(False);
    GetByName('ADD_Space').SetActive(False);
  end;
end;
{ @end $503988 }

{ @routine $503AC0 TfGoodsShop2_FlashCargoWarning }
procedure TfGoodsShop2.FlashCargoWarning;
begin
  if CargoWarningTimer <> 0 then
  begin
    CancelCallbackTimer(CargoWarningTimer);
    CargoWarningTimer := 0;
  end;
  CargoWarningTimer := ScheduleCallbackTimer(100, 100, CargoWarningTick);
  CargoWarningActive := True;
  CargoWarningTicks := 6;
  RefreshCargoWarning;
end;
{ @end $503AC0 }

{ @routine $503B18 TfGoodsShop2_CargoWarningTick }
procedure TfGoodsShop2.CargoWarningTick(Timer: TCallbackTimerIdGI; UserData: Cardinal);
begin
  Dec(CargoWarningTicks);
  if CargoWarningTicks <= 0 then
  begin
    if CargoWarningTimer <> 0 then
    begin
      CancelCallbackTimer(CargoWarningTimer);
      CargoWarningTimer := 0;
    end;
    CargoWarningActive := False;
  end;
  RefreshCargoWarning;
end;
{ @end $503B18 }

{ @routine $503B58 TfGoodsShop2_MainPanelKeyDown }
procedure TfGoodsShop2.MainPanelKeyDown(Sender: TObjectGI; Key: Cardinal);
begin
  if IsVirtualKeyDown(VK_CONTROL) or IsVirtualKeyDown(VK_SHIFT) or IsVirtualKeyDown(VK_MENU) then Exit;
  if (Key = VK_ESCAPE) and (DraggedGoodsIndex >= 0) then
  begin
    DraggedGoodsIndex := -1;
    UpdateActionCursor(False);
    RefreshGoodsDisplay;
  end
  else if (Key = VK_ESCAPE) and GetPlayer.InNormalSpace then CloseClicked(nil)
  else if (Key = VK_SPACE) and not GetPlayer.InNormalSpace then
  begin
    if GetByName('PM_EndTurn').Active then EndTurnClicked(nil);
  end
  else if (Key = Ord('S')) and not GetPlayer.InNormalSpace then ShipClicked(nil)
  else if not GetPlayer.InNormalSpace then
  begin
    if (Key = Ord('M')) or (Key = Ord('R')) or (Key = VK_ESCAPE) or (Key = VK_F2) or (Key = VK_F3) then AmbientSound.SetVolume(0);
    MainPanel.ProcessKeyDown(Key);
    PlanetPanel.ProcessKeyDown(Key);
    StationPanel.ProcessKeyDown(Key);
    if (Key = Ord('M')) or (Key = Ord('R')) or (Key = VK_ESCAPE) or (Key = VK_F2) or (Key = VK_F3) then AmbientSound.SetVolume(1);
  end;
end;
{ @end $503B58 }

{ @routine $503CE0 TfGoodsShop2_ShowControlHelp }
procedure TfGoodsShop2.ShowControlHelp(Sender: TObjectGI; Visible: Boolean);
begin
  if (GetPlayer <> nil) and GetPlayer.InNormalSpace then
    with GetByName('GS_Help') as TLabelGI do
    begin
      if (Sender = nil) or (Sender.HelpText = '') then Visible := False;
      SetActive(Visible);
      if Visible then Text := Sender.HelpText;
    end
  else MainPanel.ShowControlHelp(Sender, Visible);
end;
{ @end $503CE0 }

{ @routine $503D6C TfGoodsShop2_ShowHelpText }
procedure TfGoodsShop2.ShowHelpText(Value: WideString; Visible: Boolean);
begin
  if (GetPlayer <> nil) and GetPlayer.InNormalSpace then
    with GetByName('GS_Help') as TLabelGI do
    begin
      SetActive(Visible);
      if Visible then Text := Value;
    end
  else MainPanel.ShowHelpText(Value, Visible);
end;
{ @end $503D6C }

{ @routine $503E20 TfGoodsShop2_ProcessCallbackTimers }
procedure TfGoodsShop2.ProcessCallbackTimers;
begin
  inherited ProcessCallbackTimers;
  if (ParentLoop <> nil) and (ParentLoop.ExitCode <> 0) and (ExitCode = 0) then RequestClose(2);
end;
{ @end $503E20 }

{ @routine $503E4C TfGoodsShop2_ExecuteUiCode }
procedure TfGoodsShop2.ExecuteUiCode(Block: TBlockParEC; Key: Cardinal);
begin
  if MainPanel.NavigationLocked then Exit;
  if ExitScreenLoop then Exit;
  if TurnCalculationPhase in [turn_idle, turn_galaxy_finished, turn_player_star_finished, turn_player_star_prepared] then
  begin
    Galaxy.CheckIntegrityChecksum(10006);
    ExecuteGameplayUiCode(Block, Key);
    Galaxy.PrimeIntegrityChecksum(20006);
  end;
end;
{ @end $503E4C }

{ @routine $503EB0 TfGoodsShop2_SelectMusic }
procedure TfGoodsShop2.SelectMusic;
begin
  if (ActiveLoadPanel <> nil) and (ActiveLoadPanel.GetShutterDirection = -1) then Exit;
  if not MusicInPlanetEnabled then
  begin
    MusicManager.RequestFadeOut;
    Exit;
  end;
  if GetPlayer.IsOnPlanet then
  begin
    if GetPlayer.CurrentPlanet.OwnerId = owner_pirate then
    begin
      if not GetPlayer.CurrentPlanet.IsMainPiratePlanet then
        MusicManager.PlayCategory('Nation.' + OwnerInfo[RaceToOwner(GetPlayer.CurrentPlanet.RaceId)].InternalName + 'Pirate')
      else MusicManager.PlayCategory('Nation.PiratePlanetMain');
    end
    else MusicManager.PlayCategory('Nation.' + OwnerInfo[GetPlayer.CurrentPlanet.OwnerId].InternalName);
  end
  else if GetPlayer.IsDockedToShip then
  begin
    if not MusicInPlanetEnabled then MusicManager.RequestFadeOut
    else if GetPlayer.DockedTo.TypeId in [station_pirate_base, station_dominion] then
      MusicManager.PlayCategory('Nation.' + OwnerInfo[RaceToOwner(GetPlayer.DockedTo.PilotRace)].InternalName + 'Pirate')
    else MusicManager.PlayCategory('Nation.' + OwnerInfo[RaceToOwner(GetPlayer.DockedTo.PilotRace)].InternalName);
  end;
end;
{ @end $503EB0 }

{ @routine $50411C RunGoodsShop }
function RunGoodsShop(ParentLoop: TMessageLoopGI): Boolean;
begin
  ParentLoop.RootUiObject.OnModalSuspend;
  GoodsShopScreen.ParentLoop := ParentLoop;
  ParentLoop.ChildLoop := GoodsShopScreen;
  if GoodsShopScreen.Run = 1 then Result := True else Result := False;
  GoodsShopScreen.ParentLoop := nil;
  ParentLoop.ChildLoop := nil;
  ParentLoop.RootUiObject.OnModalResume;
end;
{ @end $50411C }
end.
