unit fPanelPlanet;

interface

uses EC_Struct, GI_MessageLoop;

type
  TfPanelPlanet = class(TObjectEx) // @size 0x8
  public
    Screen: TMessageLoopGI; // @offset 0x4

    constructor Create; // @addr 0x0057B448
    destructor Destroy; override; // @addr 0x0057B480
    procedure InitializeLayout(Screen: TMessageLoopGI); // @addr 0x0057B4A8
    procedure OnOpen; // @addr $57B678 Native no-op lifecycle hook.
    procedure OnClose; // @addr $57B67C Native no-op lifecycle hook.
    procedure Show; // @addr 0x0057B680
    procedure Hide; // @addr 0x0057B6B8
    procedure HangarClicked(Sender: TObjectGI); // @addr 0x0057B6F0
    procedure EquipmentShopClicked(Sender: TObjectGI); // @addr 0x0057B778
    procedure GoodsShopClicked(Sender: TObjectGI); // @addr 0x0057BA20
    procedure GovernmentClicked(Sender: TObjectGI); // @addr 0x0057BCC8
    procedure InformationClicked(Sender: TObjectGI); // @addr 0x0057BD50
    procedure PlanetClicked(Sender: TObjectGI); // @addr 0x0057BFF8
    procedure ProcessKeyDown(Key: Integer); // @addr $57C080
  end;

implementation

uses GlobalsV, Classes, Windows, GR_Main, Globals, GI_GraphButton, GI_MessageBox, aConst, aGalaxyStruct, aMyFunction, aPlanet, aPlayer, aScript, fGov, fPanelLoad;

{ @routine $57B448 TfPanelPlanet_Create }
constructor TfPanelPlanet.Create;
begin
  inherited Create;
end;
{ @end $57B448 }

{ @routine $57B480 TfPanelPlanet_Destroy }
destructor TfPanelPlanet.Destroy;
begin
  inherited Destroy;
end;
{ @end $57B480 }

{ @routine $57B4A8 TfPanelPlanet_InitializeLayout }
procedure TfPanelPlanet.InitializeLayout(Screen: TMessageLoopGI);
var
  Panel: TObjectGI;
begin
  Self.Screen := Screen;
  AppendLogTextThreadSafe('fPanelPlanet... ');
  Panel := Self.Screen.GetByName('PanelPlanet');
  Panel.SetPosition(Classes.Point(Panel.LocalPosition.X + ExtraScreenWidth,
    Panel.LocalPosition.Y + ExtraScreenHeight));
  AppendLogLineThreadSafe('ok');
  (Self.Screen.GetByName('PP_Hangar') as TGraphButtonGI).UpCallback := HangarClicked;
  (Self.Screen.GetByName('PP_Shop') as TGraphButtonGI).UpCallback := EquipmentShopClicked;
  (Self.Screen.GetByName('PP_Goods') as TGraphButtonGI).UpCallback := GoodsShopClicked;
  (Self.Screen.GetByName('PP_Gov') as TGraphButtonGI).UpCallback := GovernmentClicked;
  (Self.Screen.GetByName('PP_Info') as TGraphButtonGI).UpCallback := InformationClicked;
end;
{ @end $57B4A8 }

{ @routine $57B678 TfPanelPlanet_OnOpen }
procedure TfPanelPlanet.OnOpen;
begin
end;
{ @end $57B678 }

{ @routine $57B67C TfPanelPlanet_OnClose }
procedure TfPanelPlanet.OnClose;
begin
end;
{ @end $57B67C }

{ @routine $57B680 TfPanelPlanet_Show }
procedure TfPanelPlanet.Show;
begin
  Screen.GetByName('PanelPlanet').SetActive(True);
end;
{ @end $57B680 }

{ @routine $57B6B8 TfPanelPlanet_Hide }
procedure TfPanelPlanet.Hide;
begin
  Screen.GetByName('PanelPlanet').SetActive(False);
end;
{ @end $57B6B8 }


{ @routine $57B6F0 TfPanelPlanet_HangarClicked }
procedure TfPanelPlanet.HangarClicked(Sender: TObjectGI);
begin
  if Screen.ExitCode <> 0 then Exit;
  if (ActiveLoadPanel <> nil) and ActiveLoadPanel.IsAnimatingShutters then Exit;
  if (GetPlayer.CurrentPlanet.GetRelationLevelToShip(GetPlayer) = relation_level_hostile) and
     (GovernmentScreen = Screen) then Exit;
  if (GetPlayer.PendingDockDialogue > 1) and (GovernmentScreen = Screen) then Exit;
  if HasPendingScriptRequests then Exit;
  RequestedScreenId := screen_hangar;
  Screen.RequestClose(1);
end;
{ @end $57B6F0 }

{ @routine $57B778 TfPanelPlanet_EquipmentShopClicked }
procedure TfPanelPlanet.EquipmentShopClicked(Sender: TObjectGI);
begin
  if Screen.ExitCode <> 0 then Exit;
  if (ActiveLoadPanel <> nil) and ActiveLoadPanel.IsAnimatingShutters then Exit;
  if (GetPlayer.CurrentPlanet.GetRelationLevelToShip(GetPlayer) = relation_level_hostile) and
     (GovernmentScreen = Screen) then Exit;
  if (GetPlayer.PendingDockDialogue > 1) and (GovernmentScreen = Screen) then Exit;
  if HasPendingScriptRequests then Exit;
  if (GetPlayer.CurrentPlanet.GetRelationLevelToShip(GetPlayer) <= relation_level_bad) and
     not GetPlayer.CurrentPlanet.IsMainPiratePlanet then
  begin
    if GetPlayer.CurrentPlanet.OwnerId = owner_pirate then
      ShowMessageBoxGI(Screen, ReplaceColoredToken(
        LocalizedColorText('FormShip.SellOrBuyInPiratePlanetAndBadRelations'),
        '<Planet>', GetPlayer.CurrentPlanet.Name, TextHighlightColorTag), messagebox_cancel or messagebox_warning)
    else
      ShowMessageBoxGI(Screen, ReplaceColoredToken(
        LocalizedColorText('FormShip.SellOrBuyInPlanetAndBadRelations'),
        '<Planet>', GetPlayer.CurrentPlanet.Name, TextHighlightColorTag), messagebox_cancel or messagebox_warning);
  end
  else
  begin
    RequestedScreenId := screen_equipment_shop;
    Screen.RequestClose(1);
  end;
end;
{ @end $57B778 }

{ @routine $57BA20 TfPanelPlanet_GoodsShopClicked }
procedure TfPanelPlanet.GoodsShopClicked(Sender: TObjectGI);
begin
  if Screen.ExitCode <> 0 then Exit;
  if (ActiveLoadPanel <> nil) and ActiveLoadPanel.IsAnimatingShutters then Exit;
  if (GetPlayer.CurrentPlanet.GetRelationLevelToShip(GetPlayer) = relation_level_hostile) and
     (GovernmentScreen = Screen) then Exit;
  if (GetPlayer.PendingDockDialogue > 1) and (GovernmentScreen = Screen) then Exit;
  if HasPendingScriptRequests then Exit;
  if (GetPlayer.CurrentPlanet.GetRelationLevelToShip(GetPlayer) <= relation_level_bad) and
     not GetPlayer.CurrentPlanet.IsMainPiratePlanet then
  begin
    if GetPlayer.CurrentPlanet.OwnerId = owner_pirate then
      ShowMessageBoxGI(Screen, ReplaceColoredToken(
        LocalizedColorText('FormShip.SellOrBuyInPiratePlanetAndBadRelations'),
        '<Planet>', GetPlayer.CurrentPlanet.Name, TextHighlightColorTag), messagebox_cancel or messagebox_warning)
    else
      ShowMessageBoxGI(Screen, ReplaceColoredToken(
        LocalizedColorText('FormShip.SellOrBuyInPlanetAndBadRelations'),
        '<Planet>', GetPlayer.CurrentPlanet.Name, TextHighlightColorTag), messagebox_cancel or messagebox_warning);
  end
  else
  begin
    RequestedScreenId := screen_goods_shop;
    Screen.RequestClose(1);
  end;
end;
{ @end $57BA20 }

{ @routine $57BCC8 TfPanelPlanet_GovernmentClicked }
procedure TfPanelPlanet.GovernmentClicked(Sender: TObjectGI);
begin
  if Screen.ExitCode <> 0 then Exit;
  if (ActiveLoadPanel <> nil) and ActiveLoadPanel.IsAnimatingShutters then Exit;
  if (GetPlayer.CurrentPlanet.GetRelationLevelToShip(GetPlayer) = relation_level_hostile) and
     (GovernmentScreen = Screen) then Exit;
  if (GetPlayer.PendingDockDialogue > 1) and (GovernmentScreen = Screen) then Exit;
  if HasPendingScriptRequests then Exit;
  RequestedScreenId := screen_government;
  Screen.RequestClose(1);
end;
{ @end $57BCC8 }

{ @routine $57BD50 TfPanelPlanet_InformationClicked }
procedure TfPanelPlanet.InformationClicked(Sender: TObjectGI);
begin
  if Screen.ExitCode <> 0 then Exit;
  if (ActiveLoadPanel <> nil) and ActiveLoadPanel.IsAnimatingShutters then Exit;
  if (GetPlayer.CurrentPlanet.GetRelationLevelToShip(GetPlayer) = relation_level_hostile) and
     (GovernmentScreen = Screen) then Exit;
  if (GetPlayer.PendingDockDialogue > 1) and (GovernmentScreen = Screen) then Exit;
  if HasPendingScriptRequests then Exit;
  if (GetPlayer.CurrentPlanet.GetRelationLevelToShip(GetPlayer) <= relation_level_bad) and
     not GetPlayer.CurrentPlanet.IsMainPiratePlanet then
  begin
    if GetPlayer.CurrentPlanet.OwnerId = owner_pirate then
      ShowMessageBoxGI(Screen, ReplaceColoredToken(
        LocalizedColorText('FormShip.SellOrBuyInPiratePlanetAndBadRelations'),
        '<Planet>', GetPlayer.CurrentPlanet.Name, TextHighlightColorTag), messagebox_cancel or messagebox_warning)
    else
      ShowMessageBoxGI(Screen, ReplaceColoredToken(
        LocalizedColorText('FormShip.SellOrBuyInPlanetAndBadRelations'),
        '<Planet>', GetPlayer.CurrentPlanet.Name, TextHighlightColorTag), messagebox_cancel or messagebox_warning);
  end
  else
  begin
    RequestedScreenId := screen_info;
    Screen.RequestClose(1);
  end;
end;
{ @end $57BD50 }

{ @routine $57BFF8 TfPanelPlanet_PlanetClicked }
procedure TfPanelPlanet.PlanetClicked(Sender: TObjectGI);
begin
  if Screen.ExitCode <> 0 then Exit;
  if (ActiveLoadPanel <> nil) and ActiveLoadPanel.IsAnimatingShutters then Exit;
  if (GetPlayer.CurrentPlanet.GetRelationLevelToShip(GetPlayer) = relation_level_hostile) and
     (GovernmentScreen = Screen) then Exit;
  if (GetPlayer.PendingDockDialogue > 1) and (GovernmentScreen = Screen) then Exit;
  if HasPendingScriptRequests then Exit;
  RequestedScreenId := screen_planet;
  Screen.RequestClose(1);
end;
{ @end $57BFF8 }

{ @routine $57C080 TfPanelPlanet_ProcessKeyDown }
procedure TfPanelPlanet.ProcessKeyDown(Key: Integer);
begin
  if Screen.ExitCode <> 0 then Exit;
  if IsVirtualKeyDown(VK_CONTROL) or IsVirtualKeyDown(VK_SHIFT) or
     IsVirtualKeyDown(VK_MENU) then Exit;
  if not GetPlayer.IsOnPlanet then Exit;
  if (ActiveLoadPanel <> nil) and ActiveLoadPanel.IsAnimatingShutters then Exit;
  if Key = Ord('H') then HangarClicked(nil)
  else if Key = Ord('E') then EquipmentShopClicked(nil)
  else if Key = Ord('T') then GoodsShopClicked(nil)
  else if Key = Ord('G') then GovernmentClicked(nil)
  else if Key = Ord('I') then InformationClicked(nil)
  else if Key = Ord('P') then PlanetClicked(nil);
end;
{ @end $57C080 }

end.
