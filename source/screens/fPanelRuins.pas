unit fPanelRuins;

interface

uses EC_Struct, GI_MessageLoop;

type
  TfPanelRuins = class(TObjectEx) // @size 0x8
  public
    Screen: TMessageLoopGI; // @offset 0x4

    constructor Create; // @addr 0x0066DEE0
    destructor Destroy; override; // @addr 0x0066DF18
    procedure InitializeLayout(Screen: TMessageLoopGI); // @addr 0x0066DF40
    procedure OnOpen; // @addr $66E10C
    procedure OnClose; // @addr $66E150 Native no-op lifecycle hook.
    procedure Show; // @addr 0x0066E154
    procedure Hide; // @addr 0x0066E18C
    procedure ServicesClicked(Sender: TObjectGI); // @addr 0x0066E1C4
    procedure EquipmentShopClicked(Sender: TObjectGI); // @addr 0x0066E224
    procedure GoodsShopClicked(Sender: TObjectGI); // @addr 0x0066E354
    procedure InformationClicked(Sender: TObjectGI); // @addr 0x0066E484
    procedure HangarClicked(Sender: TObjectGI); // @addr 0x0066E5B4
    procedure TakeOffForStationTravel; // @addr $66E630
    procedure ProcessKeyDown(Key: Integer); // @addr $66E818
  end;

implementation

uses aRanger, fEquipmentShop, fGalaxy2, Classes, Windows, GR_Main, GR_Music, Globals, GlobalsV, GI_GraphButton, GI_MessageBox, aConst, aGalaxy, aGalaxyStruct, aMyFunction, aPlayer, aSaveLoad, aScript, fRuinsTalk, fPanelLoad, fSaveManager, fStarMap, ThreadCalc, aCalc;


{ @routine $66DEE0 TfPanelRuins_Create }
constructor TfPanelRuins.Create;
begin
  inherited Create;
end;
{ @end $66DEE0 }

{ @routine $66DF18 TfPanelRuins_Destroy }
destructor TfPanelRuins.Destroy;
begin
  inherited Destroy;
end;
{ @end $66DF18 }

{ @routine $66DF40 TfPanelRuins_InitializeLayout }
procedure TfPanelRuins.InitializeLayout(Screen: TMessageLoopGI);
begin
  Self.Screen := Screen;
  AppendLogTextThreadSafe('fPanelRuins... ');
  with Self.Screen.GetByName('PanelRuins') do
    SetPosition(Classes.Point(LocalPosition.X + ExtraScreenWidth, LocalPosition.Y + ExtraScreenHeight));
  AppendLogLineThreadSafe('ok');
  (Self.Screen.GetByName('PR_Gov') as TGraphButtonGI).UpCallback := ServicesClicked;
  (Self.Screen.GetByName('PR_Shop') as TGraphButtonGI).UpCallback := EquipmentShopClicked;
  (Self.Screen.GetByName('PR_Goods') as TGraphButtonGI).UpCallback := GoodsShopClicked;
  (Self.Screen.GetByName('PR_Info') as TGraphButtonGI).UpCallback := InformationClicked;
  (Self.Screen.GetByName('PR_Hangar') as TGraphButtonGI).UpCallback := HangarClicked;
end;
{ @end $66DF40 }

{ @routine $66E10C TfPanelRuins_OnOpen }
procedure TfPanelRuins.OnOpen;
begin
  with Screen.GetByName('PanelRuins') do SetActive(GetPlayer.RuinsMode = 0);
end;
{ @end $66E10C }

{ @routine $66E150 TfPanelRuins_OnClose }
procedure TfPanelRuins.OnClose;
begin
end;
{ @end $66E150 }

{ @routine $66E154 TfPanelRuins_Show }
procedure TfPanelRuins.Show;
begin
  Screen.GetByName('PanelRuins').SetActive(True);
end;
{ @end $66E154 }

{ @routine $66E18C TfPanelRuins_Hide }
procedure TfPanelRuins.Hide;
begin
  Screen.GetByName('PanelRuins').SetActive(False);
end;
{ @end $66E18C }

{ @routine $66E1C4 TfPanelRuins_ServicesClicked }
procedure TfPanelRuins.ServicesClicked(Sender: TObjectGI);
begin
  if Screen.ExitCode <> 0 then Exit;
  if (ActiveLoadPanel <> nil) and ActiveLoadPanel.IsAnimatingShutters then Exit;
  if (GetPlayer.PendingDockDialogue > 1) and (RuinsTalkScreen = Screen) then Exit;
  if HasPendingScriptRequests then Exit;
    RequestedScreenId := screen_ruins_talk;
    Screen.RequestClose(1);
end;
{ @end $66E1C4 }

{ @routine $66E224 TfPanelRuins_EquipmentShopClicked }
procedure TfPanelRuins.EquipmentShopClicked(Sender: TObjectGI);
begin
  if Screen.ExitCode <> 0 then Exit;
  if (ActiveLoadPanel <> nil) and ActiveLoadPanel.IsAnimatingShutters then Exit;
  if (GetPlayer.PendingDockDialogue > 1) and (RuinsTalkScreen = Screen) then Exit;
  if (GetPlayer.RuinsMode > 0) and (RuinsTalkScreen = Screen) then Exit;
  if HasPendingScriptRequests then Exit;
  if (GetPlayer.DockedTo.TypeId = station_business_center) and (GetPlayer.DebtDefaultCount > 1) then
    ShowMessageBoxGI(Screen, LocalizedColorText('FormRuins.BK.DebtNoAccess'), messagebox_cancel or messagebox_warning)
  else
  begin
    RequestedScreenId := screen_equipment_shop;
    Screen.RequestClose(1);
  end;
end;
{ @end $66E224 }

{ @routine $66E354 TfPanelRuins_GoodsShopClicked }
procedure TfPanelRuins.GoodsShopClicked(Sender: TObjectGI);
begin
  if Screen.ExitCode <> 0 then Exit;
  if (ActiveLoadPanel <> nil) and ActiveLoadPanel.IsAnimatingShutters then Exit;
  if (GetPlayer.PendingDockDialogue > 1) and (RuinsTalkScreen = Screen) then Exit;
  if (GetPlayer.RuinsMode > 0) and (RuinsTalkScreen = Screen) then Exit;
  if HasPendingScriptRequests then Exit;
  if (GetPlayer.DockedTo.TypeId = station_business_center) and (GetPlayer.DebtDefaultCount > 1) then
    ShowMessageBoxGI(Screen, LocalizedColorText('FormRuins.BK.DebtNoAccess'), messagebox_cancel or messagebox_warning)
  else
  begin
    RequestedScreenId := screen_goods_shop;
    Screen.RequestClose(1);
  end;
end;
{ @end $66E354 }

{ @routine $66E484 TfPanelRuins_InformationClicked }
procedure TfPanelRuins.InformationClicked(Sender: TObjectGI);
begin
  if Screen.ExitCode <> 0 then Exit;
  if (ActiveLoadPanel <> nil) and ActiveLoadPanel.IsAnimatingShutters then Exit;
  if (GetPlayer.PendingDockDialogue > 1) and (RuinsTalkScreen = Screen) then Exit;
  if (GetPlayer.RuinsMode > 0) and (RuinsTalkScreen = Screen) then Exit;
  if HasPendingScriptRequests then Exit;
  if (GetPlayer.DockedTo.TypeId = station_business_center) and (GetPlayer.DebtDefaultCount > 1) then
    ShowMessageBoxGI(Screen, LocalizedColorText('FormRuins.BK.DebtNoAccess'), messagebox_cancel or messagebox_warning)
  else
  begin
    RequestedScreenId := screen_info;
    Screen.RequestClose(1);
  end;
end;
{ @end $66E484 }

{ @routine $66E5B4 TfPanelRuins_HangarClicked }
procedure TfPanelRuins.HangarClicked(Sender: TObjectGI);
begin
  if Screen.ExitCode <> 0 then Exit;
  if (ActiveLoadPanel <> nil) and ActiveLoadPanel.IsAnimatingShutters then Exit;
  if (GetPlayer.PendingDockDialogue > 1) and (RuinsTalkScreen = Screen) then Exit;
  if (GetPlayer.RuinsMode > 0) and (RuinsTalkScreen = Screen) then Exit;
  if HasPendingScriptRequests then Exit;
    RequestedScreenId := screen_hangar;
    Screen.RequestClose(1);
end;
{ @end $66E5B4 }

{ @routine $66E630 TfPanelRuins_TakeOffForStationTravel }
procedure TfPanelRuins.TakeOffForStationTravel;
var Index: Integer;
begin
  Galaxy.CheckIntegrityChecksum(189);
  CaptureSavePreview;
  CaptureGalaxyPreview(Screen);
  SaveManagerReturnScreenId := FormToId(Screen);
  SaveGameToFile(SaveManagerScreen.GetAutoSavePath, 'as');
  if MusicManager.CategoryOverride = '' then MusicManager.RequestFadeOut;
  PlayerAutomaticControl := False;
  PruneExpiredPersistentPlayerMessages;
  GetPlayer.OrderTakeoff;
  for Index := 0 to Galaxy.Scripts.Count - 1 do TScript(Galaxy.Scripts[Index]).RunTurnCode;
  StarMapWeaponPanelOpen := False;
  FilmCameraFollow := True;
  PlayerStar.RefreshSpaceObjectPositions;
  RestoreTemporaryShopStock;
  RunGlobalScriptsForContext(GetPlayer.CurrentStar, 1);
  if (GetPlayer <> nil) and GetPlayer.IsHealthEffectActive(disease_holy_fanaticism) then Galaxy.EnableDominatorSurfaces
  else Galaxy.DisableDominatorSurfaces;
  CalculatePlayerStarTurnAndWait;
  if ExitScreenLoop then Exit;
  QueueGalaxyTurnCalculation;
  StarMapWeaponPanelOpen := False;
  StarMapScreen.ResumeMode := map_resume_playback;
  ScreenLoadMode := 2;
  PostLoadScreenId := screen_star_map;
  RequestedScreenId := screen_asset_loading;
  if ActiveLoadPanel <> nil then
  begin
    ActiveLoadPanel.SelectBackgroundStyle(0);
    ActiveLoadPanel.RefreshBackgroundImages;
    ActiveLoadPanel.StartClosingShutters;
  end
  else Screen.RequestClose(1);
end;
{ @end $66E630 }

{ @routine $66E818 TfPanelRuins_ProcessKeyDown }
procedure TfPanelRuins.ProcessKeyDown(Key: Integer);
begin
  if Screen.ExitCode <> 0 then Exit;
  if IsVirtualKeyDown(VK_CONTROL) or IsVirtualKeyDown(VK_SHIFT) or IsVirtualKeyDown(VK_MENU) then Exit;
  if not GetPlayer.IsDockedToShip then Exit;
  if (ActiveLoadPanel <> nil) and ActiveLoadPanel.IsAnimatingShutters then Exit;
  if (Key = Ord('G')) and Screen.GetByName('PR_Gov').Active then ServicesClicked(nil)
  else if (Key = Ord('E')) and Screen.GetByName('PR_Shop').Active then EquipmentShopClicked(nil)
  else if (Key = Ord('T')) and Screen.GetByName('PR_Goods').Active then GoodsShopClicked(nil)
  else if (Key = Ord('I')) and Screen.GetByName('PR_Info').Active then InformationClicked(nil)
  else if (Key = Ord('H')) and Screen.GetByName('PR_Hangar').Active then HangarClicked(nil);
end;
{ @end $66E818 }
end.
