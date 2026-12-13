unit fShip2;

interface

uses aConst, aGalaxyStruct, EC_CacheFont, aGalaxy, Classes, EC_BlockPar, GI_GAI, GI_GraphBuf, GI_GraphButton, GI_Image, GI_Label, GI_MessageLoop, GI_Panel, GI_Window, GI_Zone, GR_Sound, Types, aItem, aNormalShip, aPlayer, aShip, fPanelMain;

type
  {$Z4}
  TPlayerHoldKind = (hold_empty=0, hold_goods=1, hold_equipment=2, hold_artefact=3); // @size 0x4
  TCargoSort = (cargo_sort_type=0, cargo_sort_size=1, cargo_sort_value=2); // @size 0x4

  TPlayerHoldUnit = class(TObject) // @size 0x1C
  public
    Kind: TPlayerHoldKind; // @offset 0x04
    GoodsIndex: Byte; // @offset 0x08
    ItemId: Cardinal; // @offset 0x0C
    DisplayOrder: Integer; // @offset 0x10
    Item: TItem; // @offset 0x14
    Retained: Boolean; // @offset 0x18
    // Item is borrowed. Retained marks entries still present during a hold refresh.
  end;

  TfShip2 = class(TMessageLoopGIWithMainPanel) // @size 0x588
  public
    ReopenRequested: Boolean; // @offset $D4 Requests a background refresh and another ship-screen pass; OnOpen selects the script re-entry events.
    PlayServiceAnimations: Boolean; // @offset $D5 Restarts active hull/equipment repair animations on the next OnOpen.
    ItemInfoWindow: TWindowGI; // @offset 0xD8
    ItemImage: TImageGI; // @offset 0xDC
    ItemNameLabel: TLabelGI; // @offset 0xE0
    ItemDescriptionLabel: TLabelGI; // @offset 0xE4
    ItemSizeLabel: TLabelGI; // @offset 0xE8
    ItemPriceLabel: TLabelGI; // @offset 0xEC
    ItemRaceImage: TImageGI; // @offset 0xF0
    RightOpenImage: TImageGI; // @offset 0xF4
    SkillsPanel: TPanelGI; // @offset 0xF8
    FreeSkillPointsLabel: TLabelGI; // @offset 0xFC
    ExperienceLabel: TLabelGI; // @offset 0x100
    SkillImages: array[0..5] of TImageGI; // @offset 0x104
    SkillImagesP: array[0..5] of TImageGI; // @offset $11C
    SkillImagesN: array[0..5] of TImageGI; // @offset $134
    SkillPanels: array[0..5] of TPanelGI; // @offset 0x14C
    SkillImageRestTop: array[0..5] of Integer; // @offset 0x164
    SkillButtons: array[0..5] of TGraphButtonGI; // @offset 0x17C
    SkillValueLabels: array[0..5] of TLabelGI; // @offset 0x194
    SkillProgressImages: array[0..5] of TImageGI; // @offset $1AC
    SkillGainImages: array[0..5] of TImageGI; // @offset $1C4
    HoldSlotZones: array[0..5] of TZoneGI; // @offset 0x1DC
    EquipmentSlotZones: array[0..7] of array[0..4] of TZoneGI; // @offset $1F4 Five slots per equipment category.
    EquipmentSlotAnimations: array[0..7] of array[0..4] of TgaiGI; // @offset $294 Five slots per equipment category.
    ArtefactSlotZones: array of TZoneGI; // @offset $334 Dynamically sized to the ship's artefact slot count.
    BackgroundBuffer: TGraphBufGI; // @offset 0x338
    ExitButton: TGraphButtonGI; // @offset $33C
    RewardsBuffer: TGraphBufGI; // @offset 0x340
    RewardsWindow: TWindowGI; // @offset $344
    HoldFirstIndex: Integer; // @offset $348
    SelectedHoldKind: TPlayerHoldKind; // @offset $34C Reset by the main menu's New handler.
    SelectedGoodsIndex: Byte; // @offset $350 Selected goods type.
    SelectedGoodsQuantity: Integer; // @offset $354 Selected goods quantity.
    SelectedGoodsCost: Integer; // @offset $358 Total purchase cost of the selected goods.
    SelectedHoldItem: TItem; // @offset $35C Selected equipment or artefact; nil for goods.
    SelectedHoldOrigin: Integer; // @offset $360 Zero is ship inventory; nonzero returns to local storage.
    SelectedHoldSlot: Integer; // @offset $364 Original hold/storage index; negative values encode equipment slots as -slot-1.
    SelectedHoldUsesDisplayOrder: Boolean; // @offset $368 Interpret SelectedHoldSlot as a persistent display order.
    RightPanelSlideTimer: TCallbackTimerIdGI; // @offset $36C
    RightPanelSlideStep: Integer; // @offset $370
    PanelSlideWidth: Integer; // @offset $374
    RightPanelRestLeft: Integer; // @offset $378
    DestrPanelSlideWidth: Integer; // @offset $37C
    DestrPanelRestLeft: Integer; // @offset $380
    NativeTimer384: TCallbackTimerIdGI; // @offset $384
    ItemInfoHideTimer: TCallbackTimerIdGI; // @offset $388
    PropertyInfoHideTimer: TCallbackTimerIdGI; // @offset $38C
    ShipImageCenter: TPoint; // @offset $390
    ItemImageCenter: TPoint; // @offset $398 Used by the shared item/arena hover panels.
    ItemSizeLabelPosition: TPoint; // @offset $3A0 Offset from the information window's bottom.
    ItemPriceLabelPosition: TPoint; // @offset $3A8 Offset from the information window's bottom.
    ItemRaceImagePosition: TPoint; // @offset $3B0 Offset from the information window's bottom-right corner.
    DisplayedItemKey: Integer; // @offset $3B8 Zero for no item, Good+1 for hold goods, or an item pointer for equipment/storage.
    ShipStateChanged: Boolean; // @offset $3BC Accumulates changes across modal reopenings so callers refresh ship information and cargo controls.
    PreserveSpaceMusic: Boolean; // @offset $3BD Suppresses space-music changes in SelectMusic.
    SelectedReward: Integer; // @offset $3C0
    MoneyWarningVisible: Boolean; // @offset $3C4
    MoneyWarningTicks: Integer; // @offset $3C8
    MoneyWarningTimer: TCallbackTimerIdGI; // @offset $3CC
    HoveredEquipmentAnimation: TgaiGI; // @offset $3D0
    GateSlideTimer: TCallbackTimerIdGI; // @offset $3D4
    GateSlideOffset: Integer; // @offset $3D8
    GateLeftRestLeft: Integer; // @offset $3DC
    GateRightRestLeft: Integer; // @offset $3E0
    UseSlideTimer: TCallbackTimerIdGI; // @offset $3E4
    UseSlideOffset: Integer; // @offset $3E8
    UseLeftRestLeft: Integer; // @offset $3EC
    UseRightRestLeft: Integer; // @offset $3F0
    UsePanelSlideTimer: TCallbackTimerIdGI; // @offset $3F4
    UsePanelSlideOffset: Integer; // @offset $3F8
    Gap3FC: array[0..7] of Byte; { @offset 1020 }
    SpecialSlot1Timer: TCallbackTimerIdGI; // @offset $404
    SpecialSlot2Timer: TCallbackTimerIdGI; // @offset $408
    SpecialSlot3Timer: TCallbackTimerIdGI; // @offset $40C
    StorageImages: array[0..20] of TImageGI; // @offset $410
    StorageUpButton: TGraphButtonGI; // @offset $464
    StorageSlideTimer: TCallbackTimerIdGI; // @offset $468
    StorageSlideOffset: Integer; // @offset $46C
    StoragePanelSlideHeight: Integer; // @offset $470
    StoragePanelRestTop: Integer; // @offset $474
    StorageFirstSlot: Integer; // @offset $478
    PropertyHintRightEdge: Integer; // @offset $47C Captured RankWnd left edge; the scanner positions its property window immediately to its left.
    ScriptVideoStartedAt: Cardinal; // @offset $480
    ScriptVideoTimer: TCallbackTimerIdGI; // @offset $484
    HoldScrollTimer: TCallbackTimerIdGI; // @offset $488
    ShipLoopSound: TSoundBufferControl; // @offset $48C
    HighlightRepairableEquipment: Boolean; // @offset $490
    SavedCaptainFrame: Integer; // @offset $494
    RemoteHoldVisible: Boolean; // @offset $498
    ShipToInspect: TShip; // @offset $49C Native OnOpen selects this ship when non-nil.
    SavedShipExperience: Integer; // @offset $4A0
    RemoteHoldMode: Boolean; // @offset $4A4 ToggleRemoteHoldClicked switches between equipment/local cargo and the remote-hold panels.
    RemoteHoldImages: array[0..54] of TImageGI; // @offset $4A8
    RemoteHoldFirstOrder: Integer; // @offset $584
    procedure ProcessWindowMessage(Message: Cardinal; WParam: Cardinal; LParam: Integer); override; // @addr 0x006B060C
    procedure OnOpen; override; // @addr 0x00695318
    procedure OnClose; override; // @addr 0x0069741C
    procedure ProcessCallbackTimers; override; // @addr 0x006B05E0
    procedure SelectMusic; override; // @addr 0x006B065C
    procedure ProcessMouseWheel(KeyState: Cardinal; Point: TPoint; Delta: Integer); override; // @addr 0x006A2D40
    procedure InitializeLayout; override; // @addr 0x00693988
    procedure UpdateActionCursor(CanTake: Boolean); override; // @addr 0x0069DFB0
    function GetActionParentLoop: TMessageLoopGI; override; // @addr 0x006B2618
    procedure ExecuteUiCode(Block: TBlockParEC; Key: Cardinal); override; // @addr 0x006B261C
    constructor Create; // @addr 0x006938C8
    destructor Destroy; override; // @addr 0x00693958
    function CanUseLocalStorage: Boolean; // @addr $697800 Native Self/result stack ordering establishes this as a method.
    function GetLocalStorageOwner: TObject; // @addr $69784C Borrows the current planet or docked ship.
    procedure RefreshRewards(Ship: TNormalShip); // @addr $697880
    procedure RewardsMouseMove(Sender: TObjectGI; KeyState: Cardinal; Point: TPoint); // @addr $697D50
    procedure RewardsMouseLeave(Sender: TObjectGI); // @addr $697EA8
    procedure ShowRewardTooltip(Ship: TNormalShip; Award: Integer); // @addr $697EB0
    procedure HideRewardTooltip; // @addr $6982A0
    procedure SlideRightPanelTimer(Timer: TCallbackTimerIdGI; UserData: Cardinal); // @addr $6982B8
    procedure CloseClicked(Sender: TObjectGI); // @addr $6983C0 Checks integrity outside inspection mode, restores the return screen, closes and raises BreakUiMessage.
    procedure RewardsMouseDown(Sender: TObjectGI; KeyState: Cardinal; Point: TPoint); // @addr $698414
    procedure ShipNameMouseDown(Sender: TObjectGI; KeyState: Cardinal; Point: TPoint); // @addr $698518
    procedure ShowShipPropertyInfo(Sender: TObjectGI); // @addr $698664
    procedure HideShipPropertyInfo(Sender: TObjectGI); // @addr $6999AC
    procedure UpdateInfoHint(First: Integer; Second: Integer); // @addr $6999D8 Native empty three-register method; argument purposes unresolved.
    function SlotToTip(SlotName: WideString): TItemType; // @addr 0x006999DC @note "Matches the second underscore-delimited component against eight equipment slot names; raises on no match."
    function IsCompatibleSlot(ItemType: TItemType; SlotType: TItemType): Boolean; // @addr $699A9C
    procedure RefreshEquipmentSlotControls; // @addr $699AB8
    procedure RefreshShipView; // @addr $699FEC
    procedure RefreshActionPanels(Kind: TPlayerHoldKind; Good: Byte; Quantity: Integer; Cost: Integer; Item: TItem; Origin: Integer); // @addr $69D104
    procedure TrainSkillClicked(Sender: TObjectGI); // @addr $69E16C
    procedure EquipmentSlotMouseDown(Sender: TObjectGI; KeyState: Cardinal; Point: TPoint); // @addr $69E2CC
    procedure ArtefactSlotMouseDown(Sender: TObjectGI; KeyState: Cardinal; Point: TPoint); // @addr $69EF9C
    procedure UseOnArtefactSlot(Sender: TObjectGI; KeyState: Cardinal; Point: TPoint); // @addr $69F240
    procedure RemoteHoldItemMouseDown(Sender: TObjectGI; KeyState: Cardinal; Point: TPoint); // @addr $69F568
    procedure TakeHoldEntry(Entry: TPlayerHoldUnit; Slot: Integer; UsesDisplayOrder: Boolean); // @addr $6A1374
    procedure HullMouseDown(Sender: TObjectGI; KeyState: Cardinal; Point: TPoint); // @addr $6A14F0
    function ConfigureChameleon: Boolean; // @addr $6A1C54
    procedure HoldLeftPressed(Sender: TObjectGI); // @addr $6A1E20
    procedure HoldLeftReleased(Sender: TObjectGI); // @addr $6A1E6C
    procedure HoldRightPressed(Sender: TObjectGI); // @addr $6A1E8C
    procedure HoldRightReleased(Sender: TObjectGI); // @addr $6A1ED8
    procedure ScrollHoldTimer(Timer: TCallbackTimerIdGI; UserData: Cardinal); // @addr $6A1EF8
    procedure ReturnSelectedHoldEntry; // @addr $6A1F84
    procedure RefreshEquipmentConfigurationButtons; // @addr $6A23E8
    procedure SelectEquipmentConfiguration(Index: Integer); // @addr $6A24F0
    procedure EquipmentConfigurationClicked(Sender: TObjectGI); // @addr $6A2690
    procedure MainKeyDown(Sender: TObjectGI; Key: Cardinal); // @addr $6A26AC
    procedure MainKeyUp(Sender: TObjectGI; Key: Cardinal); // @addr $6A2CDC
    procedure MainLeftButtonUp(Sender: TObjectGI; KeyState: Cardinal; Point: TPoint); // @addr $6A2FA8
    procedure MainRightButtonDown(Sender: TObjectGI; KeyState: Cardinal; Point: TPoint); // @addr $6A3850
    function TryDeployTranclucator(Ship: TShip): Boolean; // @addr $6A4718
    procedure DropSelectedOutside(Sender: TObjectGI; KeyState: Cardinal; Point: TPoint); // @addr $6A4828
    procedure DropSelectedInArcade; // @addr $6A57E8 Transfers the selected cargo to arcade space, or destroys it in arcade view mode.
    procedure SpecialSlot1Clicked(Sender: TObjectGI); // @addr $6A5DB8
    procedure SpecialSlot2Clicked(Sender: TObjectGI); // @addr $6A67E0
    procedure AdvanceScriptVideo(Timer: TCallbackTimerIdGI; UserData: Cardinal); // @addr $6A750C
    function StopScriptVideo: Boolean; // @addr $6A75BC Returns whether a video timer was active.
    procedure UseMouseUp(Sender: TObjectGI; KeyState: Cardinal; Point: TPoint); // @addr $6A766C
    procedure SpecialSlot3Clicked(Sender: TObjectGI); // @addr $6A7B34
    procedure RepairAllClicked(Sender: TObjectGI); // @addr $6A86D4
    procedure RepairAllMouseEnter(Sender: TObjectGI); // @addr $6A9094
    procedure RepairAllMouseLeave(Sender: TObjectGI); // @addr $6A90F0
    procedure LoadRockets(Equipped: Boolean); // @addr $6A9100
    procedure ToggleAfterburner(Sender: TObjectGI); // @addr $6A9A38
    procedure ShowItemInfo; // @addr $6A9BDC
    procedure ShowItemInfoTimer(Timer: TCallbackTimerIdGI; UserData: Cardinal); // @addr $6AA480
    procedure HideItemInfo(Timer: TCallbackTimerIdGI; UserData: Cardinal); // @addr $6AA490
    procedure LayoutItemInfo(Window: TWindowGI; Title: TLabelGI; Text: TLabelGI; KeepMinimumHeight: Boolean; WordWrap: Boolean; MinimumWidth: Integer); // @addr $6AA534
    procedure LayoutObjectInfo(Window: TWindowGI; Title: TLabelGI; Left1: TLabelGI; Right1: TLabelGI; Left2: TLabelGI; Right2: TLabelGI; Left3: TLabelGI; Right3: TLabelGI; Left4: TLabelGI; Right4: TLabelGI; Left5: TLabelGI; Right5: TLabelGI; Left6: TLabelGI; Right6: TLabelGI; Left7: TLabelGI; Right7: TLabelGI; Left8: TLabelGI; Right8: TLabelGI; Emblem: TObjectGI; KeepMinimumHeight: Boolean; MinimumWidth: Integer); // @addr $6AA934 Two-column planet/ship statistics, shared with live and recorded star-map panels.
    procedure ShowEquipmentInfo(Item: TItem; FromStorage: Boolean); // @addr $6AAC40
    procedure ShowHoldGoodsInfo(Good: Byte); // @addr $6ABECC
    procedure ShowStoredGoodsInfo(Goods: TGoods); // @addr $6AC6C8
    procedure RefreshMoneyWarning; // @addr $6ACCD8
    procedure StartMoneyWarning; // @addr $6ACE10
    procedure AdvanceMoneyWarning(Timer: TCallbackTimerIdGI; UserData: Cardinal); // @addr $6ACE68
    procedure ShowNoDropMessage(Code: Integer); // @addr $6ACEA8
    procedure GateMouseEnter(Sender: TObjectGI); // @addr $6ACFB8
    procedure GateMouseLeave(Sender: TObjectGI); // @addr $6AD000
    procedure OpenGate; // @addr $6AD008
    procedure CloseGate; // @addr $6AD07C
    procedure SlideGateTimer(Timer: TCallbackTimerIdGI; UserData: Cardinal); // @addr $6AD0BC
    procedure GateMouseUp(Sender: TObjectGI; KeyState: Cardinal; Point: TPoint); // @addr $6AD1D0
    procedure UseMouseEnter(Sender: TObjectGI); // @addr $6AD1F8
    procedure UseMouseLeave(Sender: TObjectGI); // @addr $6AD210
    procedure OpenUsePanel; // @addr $6AD218
    procedure CloseUsePanel; // @addr $6AD288
    procedure SlideUseTimer(Timer: TCallbackTimerIdGI; UserData: Cardinal); // @addr $6AD2C8
    procedure OpenUseSidePanel; // @addr $6AD3D8
    procedure CloseUseSidePanel; // @addr $6AD424
    procedure SlideUsePanelTimer(Timer: TCallbackTimerIdGI; UserData: Cardinal); // @addr $6AD464
    procedure OpenSpecialSlot1; // @addr $6AD530
    procedure CloseSpecialSlot1; // @addr $6AD5E8
    procedure AnimateSpecialSlot1(Timer: TCallbackTimerIdGI; UserData: Cardinal); // @addr $6AD66C
    procedure OpenSpecialSlot2; // @addr $6AD748
    procedure CloseSpecialSlot2; // @addr $6AD800
    procedure AnimateSpecialSlot2(Timer: TCallbackTimerIdGI; UserData: Cardinal); // @addr $6AD884
    procedure OpenSpecialSlot3; // @addr $6AD960
    procedure CloseSpecialSlot3; // @addr $6ADA18
    procedure AnimateSpecialSlot3(Timer: TCallbackTimerIdGI; UserData: Cardinal); // @addr $6ADA9C
    procedure StorageDownClicked(Sender: TObjectGI); // @addr $6ADB78
    procedure StorageUpClicked(Sender: TObjectGI); // @addr $6ADBF8
    procedure SlideStorageTimer(Timer: TCallbackTimerIdGI; UserData: Cardinal); // @addr $6ADC78
    procedure RefreshStorageView; // @addr $6ADD6C
    procedure ScrollStorageUp(Sender: TObjectGI); // @addr $6ADFE4
    procedure ScrollStorageDown(Sender: TObjectGI); // @addr $6AE000
    procedure StorageItemMouseUp(Sender: TObjectGI; KeyState: Cardinal; Point: TPoint); // @addr $6AE05C
    function CreateShipInfoImage(Sender: TLabelGI; Item: PFontObjectEC): TObjectGI; // @addr $6AEB80
    procedure BuildAdditionalInfoPanel; // @addr 0x006AF064
    procedure HideSender(Sender: TObjectGI); // @addr $6B05D4
    function IsHoldNormalShip: Boolean; // @addr $6B09B8
    function CanUsePlayerExperience: Boolean; // @addr $6B09CC Ruins with modernization sponsorship or a player-owned tranclucator.
    procedure ToggleRemoteHoldClicked(Sender: TObjectGI); // @addr $6B0A38
    procedure RemoteHoldUpPressed(Sender: TObjectGI); // @addr $6B0BB8
    procedure RemoteHoldUpReleased(Sender: TObjectGI); // @addr $6B0C14
    procedure RemoteHoldDownPressed(Sender: TObjectGI); // @addr $6B0C34
    procedure RemoteHoldDownReleased(Sender: TObjectGI); // @addr $6B0C98
    procedure ScrollRemoteHoldTimer(Timer: TCallbackTimerIdGI; UserData: Cardinal); // @addr $6B0CB8
    function GetRemoteHoldScrollLimit: Integer; // @addr $6B0D3C
    procedure SortRemoteHoldClicked(Sender: TObjectGI); // @addr $6B0D9C
    procedure StorageToShipClicked(Sender: TObjectGI); // @addr $6B0E80
    procedure SellStorageClicked(Sender: TObjectGI); // @addr $6B0F30
    procedure ShipToStorageClicked(Sender: TObjectGI); // @addr $6B1164
    procedure SortStorageByTypeClicked(Sender: TObjectGI); // @addr $6B1210
    procedure SortStorageBySizeClicked(Sender: TObjectGI); // @addr $6B1228
    procedure SortStorageByPriceClicked(Sender: TObjectGI); // @addr $6B1240
    procedure LoadHoldRocketsClicked(Sender: TObjectGI); // @addr $6B1258
    procedure SellHoldClicked(Sender: TObjectGI); // @addr $6B1274
    procedure LoadEquippedRocketsClicked(Sender: TObjectGI); // @addr $6B1558
    procedure SortStorage(Sort: TCargoSort); // @addr $6B17E8
    procedure RefreshLoadEquippedRocketsButton; // @addr $6B1984
    procedure SellAllItems(Origin: Integer); // @addr $6B1D9C Zero sells hold contents; one sells local storage.
    procedure EnterBridgeClicked(Sender: TObjectGI); // @addr $6B25D4
  end;

var
  StorageImageCount: Integer = 21; // @addr $80FB00
  PlayerHoldEntries: TList = nil; // @addr 0x0080FB04
  PlayerHoldShip: TShip = nil; // @addr 0x0080FB08
function RankToImage(Rank: TShipRank): WideString; // @addr $692A50

function RankToImageSmall(Rank: TShipRank): WideString; // @addr $692B70

function PirateRankToImage(Rank: TShipRank): WideString; // @addr $692C9C

function PirateRankToImageSmall(Rank: TShipRank): WideString; // @addr $692DD8

procedure InitializePlayerHoldView; // @addr 0x00692F38
procedure FinalizePlayerHoldView; // @addr 0x00692F50
procedure RefreshPlayerHoldView(IncludeFilteredItems: Boolean); // @addr 0x00692F70 @note "Uses PlayerHoldShip, or the player when nil; preserves display order."
procedure RemoveEmptyPlayerHoldSlot(Index: Integer); // @addr 0x00693354
procedure ClearPlayerHoldEntries; // @addr 0x00693390
procedure RemoveEmptyPlayerHoldSlots; // @addr 0x006933D0
function IsPlayerHoldSlotEmpty(Index: Integer): Boolean; // @addr 0x00693414 @note "Returns true for out-of-range indices as well as empty slots."
function ComparePlayerHoldEntries(Left: TPlayerHoldUnit; Right: TPlayerHoldUnit; Sort: TCargoSort): Integer; // @addr 0x00693440 @note "Ascending order; goods prices are total purchase costs, not unit prices."
procedure SortPlayerHoldEntries(Sort: TCargoSort); // @addr 0x0069369C
procedure RestorePlayerHoldDisplayOrder; // @addr 0x00693798
function FindPlayerHoldIndexByOrder(DisplayOrder: Integer): Integer; // @addr 0x00693840 @note "Returns -1 when absent."
function FindFreePlayerHoldOrder: Integer; // @addr 0x0069387C
function RunShipEquipment(ParentLoop: TMessageLoopGI): Boolean; // @addr $6B0DB4
function CompareStoredItems(Left: PStorageEntry; Right: PStorageEntry; Sort: TCargoSort): Integer; // @addr $6B15B8

{$IFDEF DECOMP_METADATA}
type
  TArtefactSlotZones = array of TZoneGI;
{$ENDIF}

implementation

// @unit-initialization $807970
// @unit-finalization $6B2698

uses GI_GI, aCalc, fCount2, aAsteroid, aMissile, aRanger, SE_Ruins, SE_Weapon, aEFilmEnd, ab_Item, ab_Ship, GI_Tail, ab_Global, SE_Space, fChameleon, aKling, aGalaxyEvent, fHangar, GI_MessageBox, fTextBox, GR_GraphBuf, GR_gi, fRewards, aPlanet, aScript, aMyFunction, ThreadCalc, SysUtils, Messages, fStarMap, aTranclucator, aRuins, fEquipmentShop, GI_PanelScrollBar, GI_ScrollBar, EC_Struct, EC_Str, Globals, GlobalsV, GR_Main, GR_Music, Math, GI_Main, GI_XviD, Windows, MMSystem;

var
  SelfSkillPointColor: Cardinal; // @addr $81B8A0
  OtherSkillPointColor: Cardinal; // @addr $81B8A4

{ @routine $692A50 RankToImage }
function RankToImage(Rank: TShipRank): WideString;
begin
  if Rank in [0..7] then
    Result := 'GI,Bm.FormRating2.2Rank' + IntToStr(Integer(Rank) + 1)
  else
    RaiseWideMessage('No image for rank in function RankToImage(tr:TRank):WideString;');
end;
{ @end $692A50 }

{ @routine $692B70 RankToImageSmall }
function RankToImageSmall(Rank: TShipRank): WideString;
begin
  if Rank in [0..7] then
    Result := 'GI,Bm.FormShip2.2Rank' + IntToStr(Integer(Rank) + 1)
  else
    RaiseWideMessage('No image for rank in function RankToImageSmall(tr:TRank):WideString;');
end;
{ @end $692B70 }

{ @routine $692C9C PirateRankToImage }
function PirateRankToImage(Rank: TShipRank): WideString;
begin
  if Rank in [0..7] then
    Result := 'GI,Bm.FormShip2.PRank' + IntToStr(Integer(Rank) + 1)
  else
    RaiseWideMessage('No image for rank in function PirateRankToImage(tr: TPirateRank): WideString;');
end;
{ @end $692C9C }

{ @routine $692DD8 PirateRankToImageSmall }
function PirateRankToImageSmall(Rank: TShipRank): WideString;
begin
  if Rank in [0..7] then
    Result := 'GI,Bm.FormShip2.PRank' + IntToStr(Integer(Rank) + 1) + 's'
  else
    RaiseWideMessage('No image for rank in function PirateRankToImageSmall(tr: TPirateRank): WideString;');
end;
{ @end $692DD8 }

{ @routine $692F38 InitializePlayerHoldView }
procedure InitializePlayerHoldView;
begin
  FinalizePlayerHoldView;
  PlayerHoldEntries := TList.Create;
end;
{ @end $692F38 }

{ @routine $692F50 FinalizePlayerHoldView }
procedure FinalizePlayerHoldView;
begin
  if PlayerHoldEntries <> nil then
  begin
    ClearPlayerHoldEntries;
    PlayerHoldEntries.Free;
    PlayerHoldEntries := nil;
  end;
end;
{ @end $692F50 }

{ @routine $692F70 RefreshPlayerHoldView }
procedure RefreshPlayerHoldView(IncludeFilteredItems: Boolean);
var Ship: TShip; Goods: Byte; Entry, Other: TPlayerHoldUnit; I, J, Order: Integer; Item: TEquipment;
begin
  if PlayerHoldEntries = nil then InitializePlayerHoldView;
  if PlayerHoldShip <> nil then Ship := PlayerHoldShip else Ship := GetPlayer;
  for I := 0 to PlayerHoldEntries.Count - 1 do
  begin
    Entry := PlayerHoldEntries[I];
    Entry.Retained := Entry.Kind = hold_empty;
  end;
  for Goods := Low(TGoodsIndex) to High(TGoodsIndex) do
  begin
    if not IncludeFilteredItems then
      if not GetPlayer.CanAccessHoldGoods(Goods) then Continue;
    if Ship.CargoGoods[Goods].Count > 0 then
    begin
      I := 0;
      while I < PlayerHoldEntries.Count do
      begin
        Entry := PlayerHoldEntries[I];
        if not Entry.Retained and (Entry.Kind = hold_goods) and (Entry.GoodsIndex = Goods) then
        begin
          Entry.Retained := True;
          Break;
        end;
        Inc(I);
      end;
      if I >= PlayerHoldEntries.Count then
      begin
        Entry := TPlayerHoldUnit.Create;
        PlayerHoldEntries.Insert(0, Entry);
        Entry.Kind := hold_goods;
        Entry.GoodsIndex := Goods;
        Entry.Retained := True;
      end;
    end;
  end;
  for J := 0 to Ship.Inventory.Count - 1 do
  begin
    Item := Ship.Inventory[J];
    if (Item.EquippedFlag = 0) and (Ship.GetHull <> Item) then
      if IncludeFilteredItems or GetPlayer.CanAccessStoredItem(Item) then
      begin
        I := 0;
        while I < PlayerHoldEntries.Count do
        begin
          Entry := PlayerHoldEntries[I];
          if not Entry.Retained and (Entry.Kind = hold_equipment) and (Item.Id = Entry.ItemId) then
          begin
            Entry.Retained := True;
            Entry.Item := Item;
            Break;
          end;
          Inc(I);
        end;
        if I >= PlayerHoldEntries.Count then
        begin
          Entry := TPlayerHoldUnit.Create;
          PlayerHoldEntries.Add(Entry);
          Entry.Kind := hold_equipment;
          Entry.ItemId := Item.Id;
          Entry.Item := Item;
          Entry.Retained := True;
        end;
      end;
  end;
  for J := 0 to Ship.Artefacts.Count - 1 do
  begin
    Item := Ship.Artefacts[J];
    if Item.EquippedFlag = 0 then
      if IncludeFilteredItems or GetPlayer.CanAccessStoredItem(Item) then
      begin
        I := 0;
        while I < PlayerHoldEntries.Count do
        begin
          Entry := PlayerHoldEntries[I];
          if not Entry.Retained and (Entry.Kind = hold_artefact) and (Item.Id = Entry.ItemId) then
          begin
            Entry.Retained := True;
            Entry.Item := Item;
            Break;
          end;
          Inc(I);
        end;
        if I >= PlayerHoldEntries.Count then
        begin
          Entry := TPlayerHoldUnit.Create;
          PlayerHoldEntries.Add(Entry);
          Entry.Kind := hold_artefact;
          Entry.ItemId := Item.Id;
          Entry.Item := Item;
          Entry.Retained := True;
        end;
      end;
  end;
  I := PlayerHoldEntries.Count - 1;
  while I >= 0 do
  begin
    Entry := PlayerHoldEntries[I];
    if Entry.Kind <> hold_empty then Break;
    Entry.Retained := False;
    Dec(I);
  end;
  I := 0;
  while I < PlayerHoldEntries.Count do
  begin
    Entry := PlayerHoldEntries[I];
    if not Entry.Retained then
    begin
      PlayerHoldEntries.Delete(I);
      Entry.Free;
    end else Inc(I);
  end;
  Order := 0;
  for I := 1 to PlayerHoldEntries.Count - 1 do
  begin
    Entry := PlayerHoldEntries[I];
    if Entry.Kind <> hold_empty then
    begin
      J := 0;
      while J < I do
      begin
        Other := PlayerHoldEntries[J];
        if (Other.Kind <> hold_empty) and (Other.DisplayOrder = Entry.DisplayOrder) then Break;
        Inc(J);
      end;
      if J < I then
      begin
        while True do
        begin
          J := 0;
          while J < PlayerHoldEntries.Count do
          begin
            Other := PlayerHoldEntries[J];
            if Other.Kind <> hold_empty then
              if Other.DisplayOrder = Order then Break;
            Inc(J);
          end;
          if J >= PlayerHoldEntries.Count then Break;
          Inc(Order);
        end;
        Entry.DisplayOrder := Order;
        Inc(Order);
      end;
    end;
  end;
end;
{ @end $692F70 }

{ @routine $693354 RemoveEmptyPlayerHoldSlot }
procedure RemoveEmptyPlayerHoldSlot(Index: Integer);
var Entry: TPlayerHoldUnit;
begin
  if (Index < 0) or (Index >= PlayerHoldEntries.Count) then Exit;
  Entry := PlayerHoldEntries[Index];
  if Entry.Kind = hold_empty then
  begin
    PlayerHoldEntries.Delete(Index);
    Entry.Free;
  end;
end;
{ @end $693354 }

{ @routine $693390 ClearPlayerHoldEntries }
procedure ClearPlayerHoldEntries;
var I: Integer; Entry: TPlayerHoldUnit;
begin
  if PlayerHoldEntries = nil then Exit;
  for I := PlayerHoldEntries.Count - 1 downto 0 do
  begin
    Entry := PlayerHoldEntries[I];
    PlayerHoldEntries.Delete(I);
    Entry.Free;
  end;
end;
{ @end $693390 }

{ @routine $6933D0 RemoveEmptyPlayerHoldSlots }
procedure RemoveEmptyPlayerHoldSlots;
var I: Integer; Entry: TPlayerHoldUnit;
begin
  if PlayerHoldEntries = nil then Exit;
  for I := PlayerHoldEntries.Count - 1 downto 0 do
  begin
    Entry := PlayerHoldEntries[I];
    if Entry.Kind = hold_empty then
    begin
      PlayerHoldEntries.Delete(I);
      Entry.Free;
    end;
  end;
end;
{ @end $6933D0 }

{ @routine $693414 IsPlayerHoldSlotEmpty }
function IsPlayerHoldSlotEmpty(Index: Integer): Boolean;
var Entry: TPlayerHoldUnit;
begin
  Result := True;
  if (Index < 0) or (Index >= PlayerHoldEntries.Count) then Exit;
  Entry := PlayerHoldEntries[Index];
  Result := Entry.Kind = hold_empty;
end;
{ @end $693414 }

{ @routine $693440 ComparePlayerHoldEntries }
function ComparePlayerHoldEntries(Left, Right: TPlayerHoldUnit; Sort: TCargoSort): Integer;
var LeftValue, RightValue: Integer; LeftType, RightType: TItemType; LeftName, RightName: WideString; NameComparison: Integer;
begin
  Result := 0;
  if Sort = cargo_sort_type then
  begin
    if Integer(Left.Kind) < Integer(Right.Kind) then begin Result := -1; Exit end;
    if Integer(Left.Kind) > Integer(Right.Kind) then begin Result := 1; Exit end;
    if Integer(Left.Kind) = Ord(hold_goods) then LeftType := TItemType(Left.GoodsIndex) else LeftType := Left.Item.ItemType;
    if Integer(Right.Kind) = Ord(hold_goods) then RightType := TItemType(Right.GoodsIndex) else RightType := Right.Item.ItemType;
    if Integer(LeftType) < Ord(RightType) then begin Result := -1; Exit end;
    if Integer(LeftType) > Integer(RightType) then begin Result := 1; Exit end;
    if (Left.Kind in [hold_equipment, hold_artefact]) and (Right.Kind in [hold_equipment, hold_artefact]) and (Left.Item <> nil) and (Right.Item <> nil) then
    begin
      if (Left.Item.ItemType = item_micro_module) and (Right.Item.ItemType = item_micro_module) then
      begin
        LeftValue := GetMicroModulePriorityColorTier((Left.Item as TMicroModule).MicroModuleIndex - 1);
        RightValue := GetMicroModulePriorityColorTier((Right.Item as TMicroModule).MicroModuleIndex - 1);
        if LeftValue < RightValue then begin Result := -1; Exit end;
        if LeftValue > RightValue then begin Result := 1; Exit end;
      end;
      LeftName := Left.Item.GetDisplayName;
      RightName := Right.Item.GetDisplayName;
      NameComparison := CompareWideChars(PWideChar(LeftName), PWideChar(RightName));
      if NameComparison <> 0 then begin Result := NameComparison; Exit end;
    end;
  end;
  if Integer(Sort) <= Integer(cargo_sort_size) then
  begin
    if Left.Kind = hold_goods then LeftValue := PlayerHoldShip.CargoGoods[Left.GoodsIndex].Count else LeftValue := Left.Item.Weight;
    if Right.Kind = hold_goods then RightValue := PlayerHoldShip.CargoGoods[Right.GoodsIndex].Count else RightValue := Right.Item.Weight;
    if LeftValue < RightValue then begin Result := -1; Exit end;
    if LeftValue > RightValue then begin Result := 1; Exit end;
  end;
  if Left.Kind = hold_goods then LeftValue := PlayerHoldShip.CargoGoods[Left.GoodsIndex].TotalCost else LeftValue := Left.Item.Cost;
  if Right.Kind = hold_goods then RightValue := PlayerHoldShip.CargoGoods[Right.GoodsIndex].TotalCost else RightValue := Right.Item.Cost;
  if LeftValue < RightValue then begin Result := -1; Exit end;
  if LeftValue > RightValue then begin Result := 1; Exit end;
end;
{ @end $693440 }

{ @routine $69369C SortPlayerHoldEntries }
procedure SortPlayerHoldEntries(Sort: TCargoSort);
var I, J: Integer; Entry: TPlayerHoldUnit;
begin
  Galaxy.CheckIntegrityChecksum1(413);
  RemoveEmptyPlayerHoldSlots;
  for I := 0 to PlayerHoldEntries.Count - 2 do
    for J := I + 1 to PlayerHoldEntries.Count - 1 do
      if ComparePlayerHoldEntries(PlayerHoldEntries[I], PlayerHoldEntries[J], Sort) > 0 then
      begin
        Entry := PlayerHoldEntries[I];
        PlayerHoldEntries[I] := PlayerHoldEntries[J];
        PlayerHoldEntries[J] := Entry;
      end;
  J := 0;
  for I := 0 to PlayerHoldEntries.Count - 1 do
  begin
    Entry := PlayerHoldEntries[I];
    if Entry.Kind <> hold_empty then
    begin
      Entry.DisplayOrder := J;
      Inc(J);
    end;
  end;
  Galaxy.PrimeIntegrityChecksum1(414);
end;
{ @end $69369C }

{ @routine $693798 RestorePlayerHoldDisplayOrder }
procedure RestorePlayerHoldDisplayOrder;
var I, J: Integer; Entry: TPlayerHoldUnit;
begin
  for I := PlayerHoldEntries.Count - 1 downto 0 do RemoveEmptyPlayerHoldSlot(I);
  for I := 0 to PlayerHoldEntries.Count - 2 do
    for J := I + 1 to PlayerHoldEntries.Count - 1 do
      if TPlayerHoldUnit(PlayerHoldEntries[I]).DisplayOrder > TPlayerHoldUnit(PlayerHoldEntries[J]).DisplayOrder then
      begin
        Entry := PlayerHoldEntries[I];
        PlayerHoldEntries[I] := PlayerHoldEntries[J];
        PlayerHoldEntries[J] := Entry;
      end;
end;
{ @end $693798 }

{ @routine $693840 FindPlayerHoldIndexByOrder }
function FindPlayerHoldIndexByOrder(DisplayOrder: Integer): Integer;
var I: Integer; Entry: TPlayerHoldUnit;
begin
  for I := 0 to PlayerHoldEntries.Count - 1 do
  begin
    Entry := PlayerHoldEntries[I];
    if (Entry.Kind <> hold_empty) and (Entry.DisplayOrder = DisplayOrder) then
    begin
      Result := I;
      Exit;
    end;
  end;
  Result := -1;
end;
{ @end $693840 }

{ @routine $69387C FindFreePlayerHoldOrder }
function FindFreePlayerHoldOrder: Integer;
var Order, I: Integer; Entry: TPlayerHoldUnit;
begin
  Order := 0;
  while True do
  begin
    I := 0;
    while I < PlayerHoldEntries.Count do
    begin
      Entry := PlayerHoldEntries[I];
      if Entry.Kind <> hold_empty then
        if Entry.DisplayOrder = Order then Break;
      Inc(I);
    end;
    if I >= PlayerHoldEntries.Count then
    begin
      Result := Order;
      Exit;
    end;
    Inc(Order);
  end;
end;
{ @end $69387C }

{ @routine $6938C8 TfShip2_Create }
constructor TfShip2.Create;
begin
  inherited Create;
  ShipLoopSound := TSoundBufferControl.Create;
  ShipLoopSound.Configure('Sound.ShipLoop', 0, True);
  ShipToInspect := nil;
  RemoteHoldMode := False;
end;
{ @end $6938C8 }

{ @routine $693958 TfShip2_Destroy }
destructor TfShip2.Destroy;
begin
  ShipLoopSound.Free;
  inherited Destroy;
end;
{ @end $693958 }

{ @routine $693988 TfShip2_InitializeLayout }
procedure TfShip2.InitializeLayout;
var
  Unused7C: Integer; // Native unused local at EBP-$7C, allocated after the live locals.
  I: Integer;
  Unused0C: Integer; // Native unused local at EBP-$0C; original type and name are unknown.
  Column, Row: Integer;
  Unused18: Integer;
  Panel: TPanelGI;
  Button: TGraphButtonGI;
begin
  with GetByName('InfoImage') do Self.ItemImageCenter := AddPoints(LocalPosition, HalfPoint(ClientSize));
  with GetByName('InfoSize') do Self.ItemSizeLabelPosition := Classes.Point(LocalPosition.X, LocalPosition.Y - Parent.ClientSize.Y);
  with GetByName('InfoPrice') do Self.ItemPriceLabelPosition := Classes.Point(LocalPosition.X, LocalPosition.Y - Parent.ClientSize.Y);
  with GetByName('EmRace') do Self.ItemRaceImagePosition := Classes.Point(LocalPosition.X - Parent.ClientSize.X, LocalPosition.Y - Parent.ClientSize.Y);
  inherited InitializeLayout;
  MainPanel.InitializeLayout(Self);
  AppendLogTextThreadSafe('fShip2... ');
  ViewportRect := Classes.Rect(0, 0, GameScreenWidth, GameScreenHeight);
  with GetByName('MainPanel') do
  begin
    SetSize(Classes.Point(GameScreenWidth, GameScreenHeight));
    with FindByNameRecursive('BGBuf') do
    begin
      SetSize(Classes.Point(GameScreenWidth, GameScreenHeight));
      with NextSibling do SetSize(Classes.Point(GameScreenWidth, GameScreenHeight));
    end;
    with FindByNameRecursive('ADD_WarningMoney') do SetPosition(Classes.Point(LocalPosition.X + ExtraScreenWidth, LocalPosition.Y + ExtraScreenHeight));
    with FindByNameRecursive('ADD_Money') do
    begin
      SetPosition(Classes.Point(LocalPosition.X + ExtraScreenWidth, LocalPosition.Y + ExtraScreenHeight));
      if GiResourceVariant = 1 then SetDepth(-151.0) else SetDepth(-106.0);
    end;
    with FindByNameRecursive('UsePanel').Parent do SetPosition(Classes.Point(LocalPosition.X + ExtraScreenWidth div 2, LocalPosition.Y + ExtraScreenHeight div 2));
    with FindByNameRecursive('SC_Panel') do SetPosition(Classes.Point(LocalPosition.X, (Integer(GameScreenHeight) - ClientSize.Y) div 2 - 50));
    with FindByNameRecursive('RankWnd') do SetPosition(Classes.Point(LocalPosition.X + ExtraScreenWidth div 2, LocalPosition.Y));
    with FindByNameRecursive('RewardWnd') do SetPosition(Classes.Point(LocalPosition.X + ExtraScreenWidth div 2, LocalPosition.Y));
    FindByNameRecursive('Film').SetSize(Classes.Point(GameScreenWidth, GameScreenHeight));
    with FindByNameRecursive('CustomBridgeInto') as TGraphButtonGI do SetPosition(Classes.Point(LocalPosition.X + ExtraScreenWidth div 2, LocalPosition.Y + ExtraScreenHeight div 2));
  end;
  AppendLogLineThreadSafe('ok');
  BackgroundBuffer := GetByName('BGBuf') as TGraphBufGI;
  ItemInfoWindow := GetByName('PII') as TWindowGI;
  ItemImage := GetByName('InfoImage') as TImageGI;
  ItemNameLabel := GetByName('InfoName') as TLabelGI;
  ItemDescriptionLabel := GetByName('InfoText') as TLabelGI;
  ItemSizeLabel := GetByName('InfoSize') as TLabelGI;
  ItemPriceLabel := GetByName('InfoPrice') as TLabelGI;
  ItemRaceImage := GetByName('EmRace') as TImageGI;
  RightOpenImage := GetByName('RightOpen') as TImageGI;
  SkillsPanel := GetByName('Skills') as TPanelGI;
  FreeSkillPointsLabel := GetByName('SkillFreePoints') as TLabelGI;
  ExperienceLabel := GetByName('PDS_Exp') as TLabelGI;
  for I := 0 to 5 do HoldSlotZones[I] := GetByName('S_' + IntToStr(I) + 'z') as TZoneGI;
  for I := 0 to 5 do
  begin
    SkillImages[I] := GetByName('Skill' + IntToStr(I)) as TImageGI;
    SkillImagesP[I] := GetByName('Skill' + IntToStr(I) + 'p') as TImageGI;
    SkillImagesN[I] := GetByName('Skill' + IntToStr(I) + 'n') as TImageGI;
    SkillPanels[I] := GetByName('Skill' + IntToStr(I) + 'c') as TPanelGI;
    SkillImageRestTop[I] := SkillImages[I].LocalPosition.Y;
    SkillButtons[I] := GetByName('Skill' + IntToStr(I) + 'Add') as TGraphButtonGI;
    SkillValueLabels[I] := GetByName('PDS_Skill' + IntToStr(I) + 'v') as TLabelGI;
    SkillProgressImages[I] := GetByName('PDS_Skill' + IntToStr(I) + 'i') as TImageGI;
    SkillGainImages[I] := GetByName('PDS_Skill' + IntToStr(I) + 'g') as TImageGI;
  end;
  for I := 0 to StorageImageCount - 1 do StorageImages[I] := GetByName('Storage_' + IntToStr(I) + 'i') as TImageGI;
  RewardsBuffer := GetByName('RewardsImg') as TGraphBufGI;
  RewardsWindow := GetByName('RewardWnd') as TWindowGI;
  ExitButton := GetByName('Exit') as TGraphButtonGI;
  ExitButton.UpCallback := CloseClicked;
  (GetByName('ExitRH') as TGraphButtonGI).UpCallback := CloseClicked;
  (GetByName('DestrInto') as TGraphButtonGI).UpCallback := EnterBridgeClicked;
  (GetByName('CustomBridgeInto') as TGraphButtonGI).UpCallback := EnterBridgeClicked;
  (GetByName('S_Left') as TGraphButtonGI).UpCallback := HoldLeftReleased;
  (GetByName('S_Left') as TGraphButtonGI).DownCallback := HoldLeftPressed;
  (GetByName('S_Right') as TGraphButtonGI).UpCallback := HoldRightReleased;
  (GetByName('S_Right') as TGraphButtonGI).DownCallback := HoldRightPressed;
  GetByName('MainPanel').KeyDownCallback := MainKeyDown;
  GetByName('MainPanel').KeyUpCallback := MainKeyUp;
  GetByName('MainPanel').LeftButtonUpCallback := MainLeftButtonUp;
  GetByName('MainPanel').RightButtonDownCallback := MainRightButtonDown;
  with GetByName('Ship3D') do Self.ShipImageCenter := AddPoints(LocalPosition, HalfPoint(ClientSize));
  with GetByName('GateZone') as TZoneGI do
  begin
    MouseEnterCallback := GateMouseEnter;
    MouseLeaveCallback := GateMouseLeave;
    ZoneMouseUpCallback := GateMouseUp;
  end;
  with GetByName('UseZone') as TZoneGI do
  begin
    MouseEnterCallback := UseMouseEnter;
    MouseLeaveCallback := UseMouseLeave;
    ZoneMouseUpCallback := UseMouseUp;
  end;
  PanelSlideWidth := GiScalePixels(100);
  RightPanelRestLeft := GetByName('PanelRight').LocalPosition.X;
  DestrPanelSlideWidth := 404;
  DestrPanelRestLeft := GetByName('PanelDestr').LocalPosition.X;
  GateLeftRestLeft := GetByName('GateLeft').LocalPosition.X;
  GateRightRestLeft := GetByName('GateRight').LocalPosition.X;
  UseLeftRestLeft := GetByName('UseLeft').LocalPosition.X;
  UseRightRestLeft := GetByName('UseRight').LocalPosition.X;
  StoragePanelSlideHeight := -366;
  StoragePanelRestTop := GetByName('SC_Storage_Panel').LocalPosition.Y;
  StorageUpButton := GetByName('SC_Up') as TGraphButtonGI;
  StorageUpButton.UpCallback := StorageUpClicked;
  (GetByName('SC_Down') as TGraphButtonGI).UpCallback := StorageDownClicked;
  PropertyHintRightEdge := GetByName('RankWnd').LocalPosition.X;
  (GetByName('FromRH') as TGraphButtonGI).UpCallback := ToggleRemoteHoldClicked;
  (GetByName('ToRH') as TGraphButtonGI).UpCallback := ToggleRemoteHoldClicked;
  Panel := GetByName('PanelItemRH') as TPanelGI;
  Panel.FreeOwnedChildren;
  for Row := 0 to 10 do
    for Column := 0 to 4 do
    begin
      RemoteHoldImages[5 * Row + Column] := TImageGI.Create(Panel);
      with RemoteHoldImages[5 * Row + Column] do
      begin
        SetPosition(Classes.Point(Column * GiScalePixelsEx(42,33), Row * GiScalePixelsEx(42,33)));
        SetSize(Classes.Point(GiScalePixelsEx(40,31), GiScalePixelsEx(40,31)));
        Name := 'RHItem' + IntToStr(Column + 5 * Row);
        LeftButtonDownCallback := RemoteHoldItemMouseDown;
      end;
    end;
  with GetByName('SortTypeRH') as TGraphButtonGI do begin UserValue := 0; UpCallback := SortRemoteHoldClicked end;
  with GetByName('SortSizeRH') as TGraphButtonGI do begin UserValue := 1; UpCallback := SortRemoteHoldClicked end;
  with GetByName('SortMoneyRH') as TGraphButtonGI do begin UserValue := 2; UpCallback := SortRemoteHoldClicked end;
  (GetByName('UpRH') as TGraphButtonGI).DownCallback := RemoteHoldUpPressed;
  (GetByName('UpRH') as TGraphButtonGI).UpCallback := RemoteHoldUpReleased;
  (GetByName('DownRH') as TGraphButtonGI).DownCallback := RemoteHoldDownPressed;
  (GetByName('DownRH') as TGraphButtonGI).UpCallback := RemoteHoldDownReleased;
  (GetByName('StorageToShip') as TGraphButtonGI).UpCallback := StorageToShipClicked;
  (GetByName('SellAllFromStorage') as TGraphButtonGI).UpCallback := SellStorageClicked;
  (GetByName('ShipToStorage') as TGraphButtonGI).UpCallback := ShipToStorageClicked;
  (GetByName('SortStorageByType') as TGraphButtonGI).UpCallback := SortStorageByTypeClicked;
  (GetByName('SortStorageBySize') as TGraphButtonGI).UpCallback := SortStorageBySizeClicked;
  (GetByName('SortStorageByMoney') as TGraphButtonGI).UpCallback := SortStorageByPriceClicked;
  (GetByName('LoadRocketsInHold') as TGraphButtonGI).UpCallback := LoadHoldRocketsClicked;
  (GetByName('SellAllFromHold') as TGraphButtonGI).UpCallback := SellHoldClicked;
  (GetByName('LoadRocketsInSlots') as TGraphButtonGI).UpCallback := LoadEquippedRocketsClicked;
  SavedCaptainFrame := 0;
  RemoteHoldVisible := False;
  for I := 0 to 9 do
  begin
    Button := FindControlByPath('Compl' + IntToStr(I)) as TGraphButtonGI;
    if Button <> nil then
    begin
      Button.DownCallback := EquipmentConfigurationClicked;
      Button.UpCallback := EquipmentConfigurationClicked;
    end;
  end;
  SelfSkillPointColor := GetStyleColorGI('Ship.ExpPointsToSpendOnSelf',45,105,124);
  OtherSkillPointColor := GetStyleColorGI('Ship.ExpPointsToSpendOnOther',180,60,60);
end;
{ @end $693988 }

{ @routine $695318 TfShip2_OnOpen }
procedure TfShip2.OnOpen;
var
  Reserved08, SlotCount: Integer;
  PortraitPath, ReservedText: WideString;
  I, J: Integer;
  Item: TItem;
  SavedFlag, ScriptChangedFlag: Boolean;
  Control: TObjectGI;
begin
  inherited OnOpen;
  SetLength(ArtefactSlotZones,DefaultHullSlotCounts[slot_artefact]);
  for I := 0 to DefaultHullSlotCounts[slot_artefact] - 1 do
    ArtefactSlotZones[I] := GetByName('Art' + IntToStr(I) + 'z') as TZoneGI;
  if ShipToInspect <> nil then PlayerHoldShip := ShipToInspect else PlayerHoldShip := GetPlayer;
  (GetByName('PM_Ship') as TGraphButtonGI).SetHitTestDisabled(True);
  (GetByName('PM_Gal') as TGraphButtonGI).SetHitTestDisabled(True);
  (GetByName('PM_Quest') as TGraphButtonGI).SetHitTestDisabled(True);
  (GetByName('PM_EndTurn') as TGraphButtonGI).SetHitTestDisabled(True);
  (GetByName('PM_Logo') as TGraphButtonGI).SetHitTestDisabled(True);
  HighlightRepairableEquipment := False;
  CustomCursorEnabled := True;
  UpdateActionCursor(ReopenRequested);
  Self.ShowCursor := True;
  SavedFlag := ReopenRequested;
  ReopenRequested := False;
  if SavedFlag then
  begin
    PlayerHoldShip.ScriptItemsAct(event_reenter_form,nil,nil,0);
    if GetPlayer <> PlayerHoldShip then GetPlayer.ScriptItemsAct(event_reenter_other_ship,nil,nil,0);
  end
  else
  begin
    PlayerHoldShip.ScriptItemsAct(event_enter_form,nil,nil,0);
    if GetPlayer <> PlayerHoldShip then GetPlayer.ScriptItemsAct(event_enter_other_ship,nil,nil,0);
  end;
  ScriptChangedFlag := ReopenRequested;
  ReopenRequested := SavedFlag;
  MainPanel.OnOpen;
  if CurrentScreenId = screen_arcade_battle then MainPanel.Hide else MainPanel.Show;
  for I := 0 to PlayerHoldShip.Inventory.Count - 1 do
  begin
    Item := PlayerHoldShip.Inventory[I];
    if (Item is TWeapon) and ((Item as TWeapon).Target <> nil) then
    begin
      if (Item as TWeapon).EquippedFlag = 0 then (Item as TWeapon).Target := nil
      else if (not ((Item as TWeapon).Target is TShip) or (Galaxy.IdToShip(((Item as TWeapon).Target as TShip).Id,False) = nil)) and
        (not ((Item as TWeapon).Target is TItem) or (Galaxy.IdToItem(((Item as TWeapon).Target as TItem).Id,False) = nil)) and
        (not ((Item as TWeapon).Target is TAsteroid) or (Galaxy.IdToAsteroid(((Item as TWeapon).Target as TAsteroid).Id) = nil)) and
        (not ((Item as TWeapon).Target is TMissile) or (Galaxy.IdToMissile(((Item as TWeapon).Target as TMissile).Id) = nil)) then
        (Item as TWeapon).Target := nil;
    end;
  end;
  if not ReopenRequested then RemoveEmptyPlayerHoldSlots;
  if not ReopenRequested then StorageFirstSlot := 0;
  GetPlayer.RepairDuplicateStorageSlots(GetLocalStorageOwner);
  RefreshEquipmentSlotControls;
  Galaxy.PrimeIntegrityChecksum1(420);
  if AuxRenderBuffer.GetPixels = nil then CaptureScreenBackground(True,0);
  BackgroundBuffer.BindExternalGraphBuf(AuxRenderBuffer);
  PreserveSpaceMusic := ArcadeBattleScreen = ParentLoop;
  ShipStateChanged := False;
  if not ReopenRequested then
  begin
    SelectedHoldKind := hold_empty;
    SelectedHoldItem := nil;
    HoldFirstIndex := 0;
    RemoteHoldFirstOrder := 0;
  end;
  for I := 0 to 5 do
    with GetByName('Skill' + IntToStr(I) + 'z') as TZoneGI do
    begin
      EnterCallback := ShowShipPropertyInfo;
      LeaveCallback := HideShipPropertyInfo;
    end;
  DisplayedItemKey := 0;
  GetByName('PII').SetActive(False);
  GetByName('InfoHull').SetActive(False);
  with GetByName('ShipName') as TLabelGI do
  begin
    if PlayerHoldShip is TRuins then Text := TRuins(PlayerHoldShip).GetColoredFullName('')
    else Text := PlayerHoldShip.GetFullName(#13#10);
    if (PlayerHoldShip is TTranclucator) and ((PlayerHoldShip as TTranclucator).OwnerShip = GetPlayer) then
      LeftButtonDownCallback := ShipNameMouseDown
    else LeftButtonDownCallback := nil;
  end;
  with GetByName('CharName') as TLabelGI do
  begin
    if PlayerHoldShip is TRanger then
    begin
      Text := (PlayerHoldShip as TRanger).GetCharacterName;
      SetActive(True);
    end
    else
    begin
      Text := '';
      SetActive(False);
    end;
  end;
  GetByName('RankWnd').SetActive(False);
  with GetByName('RankI') as TImageGI do
  begin
    SetActive(True);
    if (PlayerHoldShip is TKling) or (PlayerHoldShip is TRuins) or (PlayerHoldShip is TTranclucator) then
    begin
      MouseEnterCallback := nil;
      MouseLeaveCallback := nil;
    end
    else
    begin
      MouseEnterCallback := ShowShipPropertyInfo;
      MouseLeaveCallback := HideShipPropertyInfo;
    end;
    if PlayerHoldShip is TKling then ImageSourcePath := RankToImage(Byte(DominatorShipDefinitions[(PlayerHoldShip as TKling).KlingType].RankImageIndex))
    else if PlayerHoldShip is TRuins then ImageSourcePath := RankToImage(6)
    else if PlayerHoldShip is TTranclucator then ImageSourcePath := RankToImage(3)
    else if (PlayerHoldShip is TNormalShip) and (PlayerHoldShip.OwnerId <> owner_pirate) then ImageSourcePath := RankToImage((PlayerHoldShip as TNormalShip).Rank)
    else SetActive(False);
  end;
  with GetByName('RankAdd') as TImageGI do
  begin
    if (GetPlayer = PlayerHoldShip) and (GetPlayer.OwnerId = owner_pirate) then SetActive(False)
    else if PlayerHoldShip is TRanger then
    begin
      MouseEnterCallback := ShowShipPropertyInfo;
      MouseLeaveCallback := HideShipPropertyInfo;
      SetActive((PlayerHoldShip as TRanger).CanPromoteRank);
    end
    else SetActive(False);
  end;
  with GetByName('RankI2') as TImageGI do
  begin
    if (PlayerHoldShip is TNormalShip) and (PlayerHoldShip.OwnerId = owner_pirate) then
    begin
      SetActive(True);
      MouseEnterCallback := ShowShipPropertyInfo;
      MouseLeaveCallback := HideShipPropertyInfo;
      ImageSourcePath := PirateRankToImage((PlayerHoldShip as TNormalShip).PirateRank);
    end
    else SetActive(False);
  end;
  with GetByName('PRankForm') do SetActive(False);
  with GetByName('RankAdd2') as TImageGI do
  begin
    if (PlayerHoldShip is TNormalShip) and (PlayerHoldShip.OwnerId = owner_pirate) then
    begin
      SetPosition(Classes.Point(193,58));
      MouseEnterCallback := ShowShipPropertyInfo;
      MouseLeaveCallback := HideShipPropertyInfo;
      SetActive((PlayerHoldShip as TRanger).CanPromotePirateRank);
    end
    else SetActive(False);
  end;
  if (PlayerHoldShip is TRuins) or (PlayerHoldShip.Graphic is TRuinsSE) then
  begin
    GetByName('Ship3D').SetActive(False);
    with GetByName('Ship3DBuf') as TGraphBufGI do
    begin
      PortraitPath := PlayerHoldShip.GetShipPortraitImagePath;
      SourceHasPerPixelAlpha := True;
      LoadGiByPathIntoGraphBuf(ExtractDelimitedPartW(PortraitPath,1,','),GraphBuf);
      if (ClientSize.X < Integer(GraphBuf.Width)) or (ClientSize.Y < Integer(GraphBuf.Height)) then
      begin
        if GraphBuf.Width >= GraphBuf.Height then
          GraphBuf.RescaleRgba(ClientSize.X,Round(ClientSize.X / GraphBuf.Width * GraphBuf.Height),5)
        else GraphBuf.RescaleRgba(Round(ClientSize.Y / GraphBuf.Height * GraphBuf.Width),ClientSize.Y,5);
      end;
      SetImageKindX(image_x_center);
      SetImageKindY(image_y_center);
      SetActive(True);
    end;
  end
  else
  begin
    GetByName('Ship3DBuf').SetActive(False);
    with GetByName('Ship3D') as TImageGI do
    begin
      ImageSourcePath := PlayerHoldShip.GetShipPortraitImagePath;
      KindX := image_x_center;
      KindY := image_y_center;
      SetPosition(SubtractPoints(ShipImageCenter,GetVisualCenter));
      SetActive(True);
    end;
  end;
  with GetByName('S_Hull_0z') as TZoneGI do ZoneMouseUpCallback := HullMouseDown;
  GetByName('S_Left').SetActive(False);
  GetByName('S_Right').SetActive(False);
  GetByName('S_Left').SetActive(True);
  GetByName('S_Right').SetActive(True);
  with GetByName('CaptainI') as TImageGI do
  begin
    ImageSourcePath := 'GI,' + PlayerHoldShip.GetCaptainPortraitResourceBase + 'i';
    KindX := image_x_center;
    KindY := image_y_center;
    SetActive(True);
  end;
  with GetByName('CaptainA') as TgaiGI do
  begin
    FirstFrameOnly := not AnimCaptain;
    SetImagePath(PlayerHoldShip.GetCaptainPortraitResourceBase + 'a');
    SequenceIndex := 0;
    UpdateAutoGeometry;
    SetImageKindX(image_x_center);
    SetImageKindY(image_y_center);
    if (SavedCaptainFrame >= 0) and (SequenceFrameCount > SavedCaptainFrame) then SetSequenceFrame(SavedCaptainFrame)
    else SetSequenceFrame(0);
    SetActive(True);
    RestartPlayback;
  end;
  RefreshRewards(TNormalShip(PlayerHoldShip));
  SavedShipExperience := -1;
  with GetByName('TextPoints') as TLabelGI do
  begin
    if CanUsePlayerExperience then
    begin
      Text := LocalizedColorText('FormShip.PlayerPoints');
      SetTextColor(OtherSkillPointColor);
      SavedShipExperience := PlayerHoldShip.FreeExperience;
      PlayerHoldShip.FreeExperience := GetPlayer.FreeExperience;
    end
    else
    begin
      Text := LocalizedColorText('FormShip.Points');
      SetTextColor(SelfSkillPointColor);
    end;
  end;
  with GetByName('LNewExp1') as TLabelGI do
    if CanUsePlayerExperience then Text := LocalizedColorText('FormShip.LNewExp1b')
    else Text := LocalizedColorText('FormShip.LNewExp1');
  with GetByName('LNewExp2') as TLabelGI do
    if CanUsePlayerExperience then Text := LocalizedColorText('FormShip.LNewExp2b')
    else Text := LocalizedColorText('FormShip.LNewExp2');
  Galaxy.PrimeIntegrityChecksum1(422);
  RefreshShipView;
  InvalidateViewport;
  DrawQueuedUpdateRects;
  if RightPanelSlideTimer <> 0 then
  begin
    CancelCallbackTimer(RightPanelSlideTimer);
    RightPanelSlideTimer := 0;
  end;
  if not ReopenRequested or RemoteHoldMode then
  begin
    with GetByName('PanelRight') do
    begin
      SetPosition(Classes.Point(PanelSlideWidth,LocalPosition.Y));
      SetActive(not RemoteHoldMode);
    end;
    with GetByName('PanelLH') do SetActive(not RemoteHoldMode);
  end
  else
  begin
    with GetByName('PanelRight') do
    begin
      SetPosition(Classes.Point(RightPanelRestLeft,LocalPosition.Y));
      SetActive(True);
    end;
    with GetByName('PanelLH') do SetActive(True);
  end;
  if not ReopenRequested or not RemoteHoldMode then
  begin
    with GetByName('PanelRH') do
    begin
      SetPosition(Classes.Point(PanelSlideWidth,LocalPosition.Y));
      SetActive(RemoteHoldMode);
    end;
    with GetByName('PanelDS') do SetActive(RemoteHoldMode);
  end
  else
  begin
    with GetByName('PanelRH') do
    begin
      SetPosition(Classes.Point(RightPanelRestLeft,LocalPosition.Y));
      SetActive(True);
    end;
    with GetByName('PanelDS') do SetActive(True);
  end;
  with GetByName('PanelDestr') do
  begin
    if not ReopenRequested then SetPosition(Classes.Point(DestrPanelSlideWidth,LocalPosition.Y))
    else SetPosition(Classes.Point(DestrPanelRestLeft,LocalPosition.Y));
    SetActive(not RemoteHoldMode and (GetPlayer = PlayerHoldShip) and (GetPlayer.GetHull.CapitalShip = 1));
  end;
  with GetByName('DestrInto') do
    SetActive((GetPlayer = PlayerHoldShip) and not GetPlayer.InHyperspace and (GetPlayer.RuinsMode = 0) and (QueuedArcadeBattles.Count <= 0));
  with GetByName('CustomBridgeInto') as TGraphButtonGI do
    SetActive((GetPlayer = PlayerHoldShip) and (GetPlayer.GetHull.CapitalShip > 1) and not GetPlayer.InHyperspace and (GetPlayer.RuinsMode = 0) and (QueuedArcadeBattles.Count <= 0));
  if not ReopenRequested then
  begin
    RightPanelSlideStep := 20;
    RightPanelSlideTimer := ScheduleCallbackTimer(20,20,SlideRightPanelTimer);
  end;
  if NativeTimer384 <> 0 then
  begin
    CancelCallbackTimer(NativeTimer384);
    NativeTimer384 := 0;
  end;
  RefreshTimerTick;
  NativeTimer384 := ScheduleCallbackTimer(1,1,ShowItemInfoTimer);
  MoneyWarningVisible := False;
  RefreshMoneyWarning;
  if PlayerHoldShip.GetHull.HullPoints / PlayerHoldShip.GetHull.Weight > 0.2 then
  begin
    GetByName('CenterNormalImage').SetActive(True);
    with GetByName('CenterNormalAnim') as TgaiGI do
    begin
      SetActive(True);
      RestartPlayback;
    end;
    GetByName('CenterDamageImage').SetActive(False);
    GetByName('CenterDamageAnim').SetActive(False);
  end
  else
  begin
    GetByName('CenterNormalImage').SetActive(False);
    GetByName('CenterNormalAnim').SetActive(False);
    GetByName('CenterDamageImage').SetActive(True);
    with GetByName('CenterDamageAnim') as TgaiGI do
    begin
      SetActive(True);
      RestartPlayback;
    end;
  end;
  if ReopenRequested then
  begin
    if StorageUpButton.Active then StorageDownClicked(nil) else StorageUpClicked(nil);
  end
  else
  begin
    GateSlideOffset := 0;
    with GetByName('GateLeft') do SetPosition(Classes.Point(GateLeftRestLeft,LocalPosition.Y));
    with GetByName('GateRight') do SetPosition(Classes.Point(GateRightRestLeft,LocalPosition.Y));
    if GateSlideTimer <> 0 then
    begin
      CancelCallbackTimer(GateSlideTimer);
      GateSlideTimer := 0;
    end;
    UseSlideOffset := 0;
    with GetByName('UseLeft') do SetPosition(Classes.Point(UseLeftRestLeft,LocalPosition.Y));
    with GetByName('UseRight') do SetPosition(Classes.Point(UseRightRestLeft,LocalPosition.Y));
    if UseSlideTimer <> 0 then
    begin
      CancelCallbackTimer(UseSlideTimer);
      UseSlideTimer := 0;
    end;
    UsePanelSlideOffset := 0;
    with GetByName('UsePanel') do SetPosition(Classes.Point(ClientSize.X,LocalPosition.Y));
    if UsePanelSlideTimer <> 0 then
    begin
      CancelCallbackTimer(UsePanelSlideTimer);
      UsePanelSlideTimer := 0;
    end;
    (GetByName('SC_Slot1_Anim') as TgaiGI).SetSequenceFrame(0);
    (GetByName('SC_Slot2_Anim') as TgaiGI).SetSequenceFrame(0);
    (GetByName('SC_Slot3_Anim') as TgaiGI).SetSequenceFrame(0);
    if SpecialSlot1Timer <> 0 then
    begin
      CancelCallbackTimer(SpecialSlot1Timer);
      SpecialSlot1Timer := 0;
    end;
    if SpecialSlot2Timer <> 0 then
    begin
      CancelCallbackTimer(SpecialSlot2Timer);
      SpecialSlot2Timer := 0;
    end;
    if SpecialSlot3Timer <> 0 then
    begin
      CancelCallbackTimer(SpecialSlot3Timer);
      SpecialSlot3Timer := 0;
    end;
    StorageSlideOffset := 0;
    with GetByName('SC_Storage_Panel') do SetPosition(Classes.Point(LocalPosition.X,StoragePanelSlideHeight));
    StorageUpButton.SetActive(False);
    (GetByName('SC_Down') as TGraphButtonGI).SetActive(True);
    if StorageSlideTimer <> 0 then
    begin
      CancelCallbackTimer(StorageSlideTimer);
      StorageSlideTimer := 0;
    end;
    if not GetPlayer.HasAccessibleStorageAt(nil) then StorageDownClicked(nil);
    with GetByName('SC_Panel') as TPanelGI do SetPosition(Classes.Point(0,LocalPosition.Y));
  end;
  with GetByName('HullRepair') as TgaiGI do
    if Active then
    begin
      if not PlayServiceAnimations then SetActive(False)
      else
      begin
        SetSequenceFrame(0);
        CycleCompleteCallback := HideSender;
        SetActive(True);
        RestartPlayback;
      end;
    end;
  for I := 0 to 7 do
  begin
    SlotCount := 1;
    if EquipmentSlotLayouts[I].ItemType = weapon_category then SlotCount := 5;
    for J := 0 to SlotCount - 1 do
      with GetByName('S_' + EquipmentSlotLayouts[I].Name + '_' + IntToStr(J) + 'Repair') as TgaiGI do
        if Active then
        begin
          if not PlayServiceAnimations then SetActive(False)
          else
          begin
            SetSequenceFrame(0);
            CycleCompleteCallback := HideSender;
            SetActive(True);
            RestartPlayback;
          end;
        end;
  end;
  for J := 0 to DefaultHullSlotCounts[slot_artefact] - 1 do
  begin
    Control := FindControlByPath('Art' + IntToStr(J) + 'Repair');
    if Control <> nil then Control.SetActive(False);
  end;
  RefreshLoadEquippedRocketsButton;
  GetByName('SC_Panel').SetActive(CanUseLocalStorage);
  CustomCursorEnabled := True;
  UpdateActionCursor(ReopenRequested);
  Self.ShowCursor := True;
  ShipLoopSound.SetVolume(1.0);
  PlayServiceAnimations := False;
  ReopenRequested := ScriptChangedFlag;
  MainPanel.RebuildMessageButtons(False);
  Galaxy.PrimeIntegrityChecksum1(501);
  if not ReopenRequested then Galaxy.PrimeIntegrityChecksum2(502);
end;
{ @end $695318 }

{ @routine $69741C TfShip2_OnClose }
procedure TfShip2.OnClose;
var I: Integer; Binding: TScriptShip;
begin
  Galaxy.CheckIntegrityChecksum1(503);
  if not ReopenRequested then Galaxy.CheckIntegrityChecksum2(504);
  inherited OnClose;
  if ShipToInspect <> nil then PlayerHoldShip := ShipToInspect else PlayerHoldShip := GetPlayer;
  if not ReopenRequested then
  begin
    PlayerHoldShip.ScriptItemsAct(event_leave_form,nil,nil,0);
    if GetPlayer <> PlayerHoldShip then GetPlayer.ScriptItemsAct(event_leave_other_ship,nil,nil,0);
  end;
  BackgroundBuffer.GraphBuf.Clear;
  if HoldScrollTimer <> 0 then
  begin
    CancelCallbackTimer(HoldScrollTimer);
    HoldScrollTimer := 0;
  end;
  StopScriptVideo;
  if SpecialSlot1Timer <> 0 then
  begin
    CancelCallbackTimer(SpecialSlot1Timer);
    SpecialSlot1Timer := 0;
  end;
  if SpecialSlot2Timer <> 0 then
  begin
    CancelCallbackTimer(SpecialSlot2Timer);
    SpecialSlot2Timer := 0;
  end;
  if SpecialSlot3Timer <> 0 then
  begin
    CancelCallbackTimer(SpecialSlot3Timer);
    SpecialSlot3Timer := 0;
  end;
  if GateSlideTimer <> 0 then
  begin
    CancelCallbackTimer(GateSlideTimer);
    GateSlideTimer := 0;
  end;
  if UseSlideTimer <> 0 then
  begin
    CancelCallbackTimer(UseSlideTimer);
    UseSlideTimer := 0;
  end;
  if UsePanelSlideTimer <> 0 then
  begin
    CancelCallbackTimer(UsePanelSlideTimer);
    UsePanelSlideTimer := 0;
  end;
  if StorageSlideTimer <> 0 then
  begin
    CancelCallbackTimer(StorageSlideTimer);
    StorageSlideTimer := 0;
  end;
  if MoneyWarningTimer <> 0 then
  begin
    CancelCallbackTimer(MoneyWarningTimer);
    MoneyWarningTimer := 0;
  end;
  if NativeTimer384 <> 0 then
  begin
    CancelCallbackTimer(NativeTimer384);
    NativeTimer384 := 0;
  end;
  if ItemInfoHideTimer <> 0 then
  begin
    CancelCallbackTimer(ItemInfoHideTimer);
    ItemInfoHideTimer := 0;
  end;
  if PropertyInfoHideTimer <> 0 then
  begin
    CancelCallbackTimer(PropertyInfoHideTimer);
    PropertyInfoHideTimer := 0;
  end;
  if not ReopenRequested then ReturnSelectedHoldEntry;
  if RightPanelSlideTimer <> 0 then
  begin
    CancelCallbackTimer(RightPanelSlideTimer);
    RightPanelSlideTimer := 0;
  end;
  ScriptUseItem := nil;
  Galaxy.CheckIntegrityChecksum1(423);
  if (SavedShipExperience >= 0) and CanUsePlayerExperience then
  begin
    GetPlayer.FreeExperience := PlayerHoldShip.FreeExperience;
    PlayerHoldShip.FreeExperience := SavedShipExperience;
    SavedShipExperience := -1;
  end;
  PlayerHoldShip.RefreshDerivedStats(True);
  if PlayerHoldShip.Order = order_jump then
    if PlayerHoldShip.JumpRange < System.Round(PointDistance(PlayerHoldShip.CurrentStar.Position,TStar(PlayerHoldShip.OrderTarget).Position)) then PlayerHoldShip.OrderNone(False);
  if GetPlayer.ScriptShipBindings <> nil then
  begin
    I := GetPlayer.ScriptShipBindings.Count - 1;
    while I >= 0 do
    begin
      if I >= GetPlayer.ScriptShipBindings.Count then I := GetPlayer.ScriptShipBindings.Count - 1
      else
      begin
        Binding := GetPlayer.ScriptShipBindings[I];
        if Binding.Script <> nil then Binding.Script.RunShipState(Binding);
        Dec(I);
      end;
    end;
  end;
  GetPlayer.RefreshStorageBubbles;
  if not ReopenRequested then
  begin
    ShipLoopSound.SetVolume(0.0);
    PlayerHoldShip := nil;
    ShipToInspect := nil;
  end;
  CustomCursorEnabled := not ReopenRequested;
  SavedCaptainFrame := (GetByName('CaptainA') as TgaiGI).SequenceFrame;
  ShipStateChanged := True;
  RemoteHoldVisible := False;
  MainPanel.OnClose;
end;
{ @end $69741C }

{ @routine $697800 TfShip2_CanUseLocalStorage }
function TfShip2.CanUseLocalStorage: Boolean;
begin
  Result := ((GetPlayer.IsOnPlanet and (GetPlayer.CurrentPlanet.OwnerId <> owner_uninhabited)) or
    (GetPlayer.IsDockedToShip and (GetPlayer.RuinsMode = 0))) and (QueuedArcadeBattles.Count <= 0);
end;
{ @end $697800 }

{ @routine $69784C TfShip2_GetLocalStorageOwner }
function TfShip2.GetLocalStorageOwner: TObject;
begin
  if GetPlayer.IsOnPlanet then Result := GetPlayer.CurrentPlanet
  else if GetPlayer.IsDockedToShip then Result := GetPlayer.DockedTo
  else Result := nil;
end;
{ @end $69784C }

{ @routine $697880 TfShip2_RefreshRewards }
procedure TfShip2.RefreshRewards(Ship: TNormalShip);
var Index, I: Integer; Icon, Shadow: TGraphBufGR; Award: Byte; Path: WideString;
  IconSize: Integer; Spacing: Single; VisibleCount, Count: Integer;
begin
  HideRewardTooltip;
  if (Ship.AwardIds = nil) or (Ship.AwardIds.Count < 1) then
  begin
    RewardsBuffer.SetActive(False);
    Exit;
  end;
  Count := Min(Ship.AwardVisibleCount,Ship.AwardIds.Count);
  IconSize := GiScalePixels(20);
  VisibleCount := (RewardsBuffer.ClientSize.X - 2) div IconSize;
  if Count <= VisibleCount then Spacing := IconSize
  else
  begin
    VisibleCount := Min(30,Count);
    Spacing := (RewardsBuffer.ClientSize.X - 2 - IconSize) / (VisibleCount - 1);
  end;
  with RewardsBuffer do
  begin
    SetActive(True);
    SetImageKindX(image_x_left);
    SetImageKindY(image_y_bottom);
    GraphBuf.AllocateRgbaTight(Max(ClientSize.X,Round(VisibleCount * Spacing + IconSize - Spacing)) + 2,IconSize + 2);
    MouseMoveCallback := RewardsMouseMove;
    MouseLeaveCallback := RewardsMouseLeave;
    LeftButtonDownCallback := RewardsMouseDown;
    GraphBuf.ClearPixels;
    SourceHasPerPixelAlpha := True;
  end;
  Icon := TGraphBufGR.Create(False);
  Shadow := TGraphBufGR.Create(False);
  Index := Max(0,Count - VisibleCount);
  I := 0;
  while Index < Count do
  begin
    Award := Byte(Ship.AwardIds[Index]);
    if Award < 10 then Path := 'Bm.FormRewards.' + GiResourceSuffix + '_0' + IntToStr(Award)
    else Path := 'Bm.FormRewards.' + GiResourceSuffix + '_' + IntToStr(Award);
    LoadGiByPathIntoGraphBuf(Path,Icon);
    if Icon.Width >= Icon.Height then
      Icon.RescaleRgba(IconSize,Round(IconSize / Icon.Width * Icon.Height),5)
    else
      Icon.RescaleRgba(Round(IconSize / Icon.Height * Icon.Width),IconSize,5);
    Shadow.AllocateRgbaTight(Icon.Width,Icon.Height);
    Shadow.CopyRect32(Classes.Point(0,0),Icon,Classes.Rect(0,0,Icon.Width,Icon.Height));
    Shadow.MakeShadow;
    if Integer(Icon.Height) <= IconSize then
    begin
      if Integer(RewardsBuffer.GraphBuf.Width) < Round(I * Spacing) + Integer(Icon.Width) then
      begin
        { Skip icons beyond the allocated buffer. }
      end
      else
      begin
        RewardsBuffer.GraphBuf.BlendRect32(Classes.Point(Round(I * Spacing) + 2,2),Shadow,Classes.Rect(0,0,Icon.Width,Icon.Height));
        RewardsBuffer.GraphBuf.BlendRect32(Classes.Point(Round(I * Spacing),0),Icon,Classes.Rect(0,0,Icon.Width,Icon.Height));
      end;
    end;
    Inc(Index);
    Inc(I);
  end;
  Icon.Free;
  Shadow.Free;
end;
{ @end $697880 }

{ @routine $697D50 TfShip2_RewardsMouseMove }
procedure TfShip2.RewardsMouseMove(Sender: TObjectGI; KeyState: Cardinal; Point: TPoint);
var IconSize: Integer; Spacing: Single; VisibleCount: Integer; Ship: TNormalShip;
  Index, I, X: Integer; Award: Byte; Count: Integer;
begin
  if not (PlayerHoldShip is TNormalShip) then Exit;
  Ship := PlayerHoldShip as TNormalShip;
  Count := Ship.AwardVisibleCount;
  IconSize := GiScalePixels(20);
  VisibleCount := (RewardsBuffer.ClientSize.X - 2) div IconSize;
  if Count <= VisibleCount then Spacing := IconSize
  else
  begin
    VisibleCount := Min(30,Count);
    Spacing := (RewardsBuffer.ClientSize.X - 2 - IconSize) / (VisibleCount - 1);
  end;
  X := Sender.ToLocalPoint(Point).X;
  Index := Max(0,Count - VisibleCount);
  I := 0;
  while Index < Count do
  begin
    if (X >= Round(I * Spacing)) and (X < Round((I + 1) * Spacing)) then Break;
    Inc(I);
    Inc(Index);
  end;
  if Index >= Count then Index := Count - 1;
  Award := Byte(Ship.AwardIds[Index]);
  ShowRewardTooltip(Ship,Award);
end;
{ @end $697D50 }

{ @routine $697EA8 TfShip2_RewardsMouseLeave }
procedure TfShip2.RewardsMouseLeave(Sender: TObjectGI);
begin
  HideRewardTooltip;
end;
{ @end $697EA8 }

{ @routine $697EB0 TfShip2_ShowRewardTooltip }
procedure TfShip2.ShowRewardTooltip(Ship: TNormalShip; Award: Integer);
var Path: WideString;
begin
  if SelectedReward = Award then Exit;
  SelectedReward := Award;
  RewardsWindow.SetActive(True);
  if Award < 10 then Path := 'Bm.FormRewards.' + GiResourceSuffix + '_0' + IntToStr(Award)
  else Path := 'Bm.FormRewards.' + GiResourceSuffix + '_' + IntToStr(Award);
  with GetByName('RewardImage') as TGraphBufGI do
  begin
    SourceHasPerPixelAlpha := True;
    LoadGiByPathIntoGraphBuf(Path,GraphBuf);
    if GraphBuf.Width >= GraphBuf.Height then
      GraphBuf.RescaleRgba(ClientSize.X,Round(ClientSize.X / GraphBuf.Width * GraphBuf.Height),5)
    else
      GraphBuf.RescaleRgba(Round(ClientSize.Y / GraphBuf.Height * GraphBuf.Width),ClientSize.Y,5);
    SetImageKindX(image_x_center);
    SetImageKindY(image_y_center);
  end;
  with GetByName('RewardName') as TLabelGI do Text := Ship.GetAwardInfo(Award).Name;
  with GetByName('RewardText') as TLabelGI do Text := Ship.GetAwardInfo(Award).Text;
  LayoutItemInfo(RewardsWindow,GetByName('RewardName') as TLabelGI,GetByName('RewardText') as TLabelGI,True,True,0);
  with GetByName('RewardName') as TLabelGI do
    ObjectSize := Classes.Point(Self.RewardsWindow.ClientSize.X - LocalPosition.X - Self.RewardsWindow.WorkSubRect.Right,ClientSize.Y);
  RewardsWindow.SetPosition(Classes.Point(ExtraScreenWidth div 2 + 680 - RewardsWindow.ClientSize.X,ExtraScreenHeight div 2 + 160));
  with RewardsWindow do
  begin
    Invalidate;
    UpdateAbsolutePosition;
    UpdateSubtreeHitBounds;
    Invalidate;
  end;
  UpdateInfoHint(0,0);
end;
{ @end $697EB0 }

{ @routine $6982A0 TfShip2_HideRewardTooltip }
procedure TfShip2.HideRewardTooltip;
begin
  SelectedReward := -1;
  RewardsWindow.SetActive(False);
end;
{ @end $6982A0 }

{ @routine $6982B8 TfShip2_SlideRightPanelTimer }
procedure TfShip2.SlideRightPanelTimer(Timer: TCallbackTimerIdGI; UserData: Cardinal);
var X: Integer; Panel, DestrPanel: TObjectGI;
begin
  if not RemoteHoldMode then Panel := GetByName('PanelRight') else Panel := GetByName('PanelRH');
  DestrPanel := GetByName('PanelDestr');
  X := Panel.LocalPosition.X + RightPanelSlideStep;
  if X >= RightPanelRestLeft then
  begin
    X := RightPanelRestLeft;
    if RightPanelSlideTimer <> 0 then
    begin
      CancelCallbackTimer(RightPanelSlideTimer);
      RightPanelSlideTimer := 0;
    end;
    RootUiObject.UpdateAbsolutePosition;
    RootUiObject.UpdateSubtreeHitBounds;
  end;
  DestrPanel.SetPosition(Classes.Point(DestrPanelRestLeft - RightPanelRestLeft + X,DestrPanel.LocalPosition.Y));
  Panel.SetPosition(Classes.Point(X,Panel.LocalPosition.Y));
end;
{ @end $6982B8 }

{ @routine $6983C0 TfShip2_CloseClicked }
procedure TfShip2.CloseClicked(Sender: TObjectGI);
begin
  if not ReopenRequested then
  begin
    Galaxy.CheckIntegrityChecksum1(427);
    ReturnSelectedHoldEntry;
  end;
  AuxRenderBuffer.Clear;
  RequestedScreenId := ShipReturnScreenId;
  RequestClose(1);
  BreakUiMessage;
end;
{ @end $6983C0 }

{ @routine $698414 TfShip2_RewardsMouseDown }
procedure TfShip2.RewardsMouseDown(Sender: TObjectGI; KeyState: Cardinal; Point: TPoint);
begin
  if not AwardDialogsEnabled or PlayerHoldShip.InHyperspace or (QueuedArcadeBattles.Count > 0) or not RewardsBuffer.Active then Exit;
  if SelectedHoldKind <> hold_empty then
  begin
    Galaxy.CheckIntegrityChecksum1(427);
    ReturnSelectedHoldEntry;
  end;
  RewardsWindow.SetActive(False);
  AwardSubject := PlayerHoldShip;
  Galaxy.CheckIntegrityChecksum1(333);
  if not RunRewards(Self,False) then
  begin
    Galaxy.CheckIntegrityChecksum1(334);
    RequestClose(2);
  end
  else
  begin
    Galaxy.CheckIntegrityChecksum1(334);
    ShipStateChanged := True;
    ReopenRequested := True;
    PlayTransitionSounds := False;
    CloseClicked(nil);
  end;
end;
{ @end $698414 }

{ @routine $698518 TfShip2_ShipNameMouseDown }
procedure TfShip2.ShipNameMouseDown(Sender: TObjectGI; KeyState: Cardinal; Point: TPoint);
var Name: WideString;
begin
  if not PlayerHoldShip.InHyperspace and (QueuedArcadeBattles.Count <= 0) then
  begin
    Name := PlayerHoldShip.GetName;
    if ShowTextInputDialog(Self,LocalizedColorText('FormShip.EnterShipName'),Name,30,0,0) = 1 then
    begin
      Galaxy.CheckIntegrityChecksum1(430);
      PlayerHoldShip.Name := Name;
      (GetByName('ShipName') as TLabelGI).Text := Name;
      Galaxy.PrimeIntegrityChecksum1(431);
    end;
  end;
end;
{ @end $698518 }

{ @routine $698664 TfShip2_ShowShipPropertyInfo }
procedure TfShip2.ShowShipPropertyInfo(Sender: TObjectGI);
var Ship: TNormalShip; Path, Title, Description, CustomDescription, CustomName: WideString;
  Skill: TPilotSkill; Window: TWindowGI; Afterburner: Boolean; Position: TPoint; Info: PCustomShipInfo;
begin
  if PlayerHoldShip is TNormalShip then Ship := PlayerHoldShip as TNormalShip else Ship := nil;
  Afterburner := False;
  if RightPanelSlideTimer <> 0 then Exit;
  Path := '';
  Description := '';
  Position := Classes.Point(10,10);
  if Sender.UserValue = -1 then
  begin
    if Sender.UserData <> 0 then
    begin
      Info := PCustomShipInfo(Sender.UserData);
      RunCustomShipInfoActionCode(Info, event_show_item_info,PlayerHoldShip,nil,nil,0);
      CustomDescription := Info.Description;
      if CustomDescription = '' then CustomDescription := LocalizedColorText('ShipInfo.AddInfo.CustomInfos.' + Info.TypeName + '.Description');
      ReplaceTextToken(CustomDescription,'<Data1>',IntToStr(Info.Data[1]),TextHighlightColorTag);
      ReplaceTextToken(CustomDescription,'<Data2>',IntToStr(Info.Data[2]),TextHighlightColorTag);
      ReplaceTextToken(CustomDescription,'<Data3>',IntToStr(Info.Data[3]),TextHighlightColorTag);
      ReplaceTextToken(CustomDescription,'<TextData1>',Info.TextData1,TextHighlightColorTag);
      ReplaceTextToken(CustomDescription,'<TextData2>',Info.TextData2,TextHighlightColorTag);
      ReplaceTextToken(CustomDescription,'<TextData3>',Info.TextData3,TextHighlightColorTag);
      CustomName := LocalizedColorText('ShipInfo.AddInfo.CustomInfos.' + Info.TypeName + '.Name');
      ReplaceTextToken(CustomName,'<Data1>',IntToStr(Info.Data[1]),TextHighlightColorTag);
      ReplaceTextToken(CustomName,'<Data2>',IntToStr(Info.Data[2]),TextHighlightColorTag);
      ReplaceTextToken(CustomName,'<Data3>',IntToStr(Info.Data[3]),TextHighlightColorTag);
      ReplaceTextToken(CustomName,'<TextData1>',Info.TextData1,TextHighlightColorTag);
      ReplaceTextToken(CustomName,'<TextData2>',Info.TextData2,TextHighlightColorTag);
      ReplaceTextToken(CustomName,'<TextData3>',Info.TextData3,TextHighlightColorTag);
      Sender.HelpText := CustomName + '~' + CustomDescription;
    end;
    with GetByName('RankImage') as TGraphBufGI do
    begin
      SourceHasPerPixelAlpha := True;
      LoadGiByPathIntoGraphBuf('Bm.FormShip2.' + GiResourceSuffix + 'AI_' + IntToStr(Cardinal(Sender.UserIndex)) + 'L',GraphBuf);
      SetImageKindX(image_x_center);
      SetImageKindY(image_y_center);
    end;
    Title := ExtractDelimitedPartW(Sender.HelpText,0,'~');
    Description := ExtractDelimitedRangeW(Sender.HelpText,1,CountDelimitedPartsW(Sender.HelpText,'~') - 1,'~');
  end
  else if GetByName('ForsageBut') = Sender then
  begin
    Afterburner := True;
    with GetByName('RankImage') as TGraphBufGI do
    begin
      SourceHasPerPixelAlpha := True;
      LoadGiByPathIntoGraphBuf('Bm.FormShip2.' + GiResourceSuffix + 'ForsageIcon',GraphBuf);
      SetImageKindX(image_x_center);
      SetImageKindY(image_y_center);
    end;
    Title := LocalizedColorText('ShipInfo.Forsage.Name');
    Description := LocalizedColorText('ShipInfo.Forsage.Text');
    if DynamicTipsPos then Position := Classes.Point(Sender.HitTestBounds.Left - 10,Sender.HitTestBounds.Top + Sender.ClientSize.Y + 10);
  end
  else if Sender is TImageGI then
  begin
    if Ship = nil then Exit;
    if (Sender.ControlName = 'RankI') or (Sender.ControlName = 'RankAdd') then
    begin
      Path := ExtractDelimitedPartW(RankToImageSmall(Ship.Rank),1,',');
      with GetByName('RankImage') as TGraphBufGI do
      begin
        SourceHasPerPixelAlpha := True;
        LoadGiByPathIntoGraphBuf(Path,GraphBuf);
        SetImageKindX(image_x_center);
        SetImageKindY(image_y_center);
      end;
      Title := WrapTextInColor(Ship.GetRankLongName,InfoNameColorTag);
      Description := Ship.GetRankDescription;
      if Ship.Rank <> 7 then
      begin
        if Ship.GetRankPointsToNextRank > 0 then
          Description := Description + ' ' + FormatText2(LocalizedText('Rank.NextRankText'),TextHighlightColorTag,'<NextRank>',Ship.GetNextRankName,'<WarPoints>',IntToStr(Ship.GetRankPointsToNextRank))
        else
          Description := Description + ' ' + FormatText1(LocalizedText('Rank.NextRankGetText'),TextHighlightColorTag,'<NextRank>',Ship.GetNextRankName);
      end;
    end
    else if (Sender.ControlName = 'RankI2') or (Sender.ControlName = 'RankAdd2') then
    begin
      Path := ExtractDelimitedPartW(PirateRankToImageSmall(Ship.PirateRank),1,',');
      with GetByName('RankImage') as TGraphBufGI do
      begin
        SourceHasPerPixelAlpha := True;
        LoadGiByPathIntoGraphBuf(Path,GraphBuf);
        SetImageKindX(image_x_center);
        SetImageKindY(image_y_center);
      end;
      Title := WrapTextInColor(Ship.GetPirateRankLongName,InfoNameColorTag);
      Description := Ship.GetPirateRankDescription;
      if Ship.PirateRank <> 7 then
      begin
        if Ship.GetPirateRankPointsToNextRank > 0 then
          Description := Description + ' ' + FormatText2(LocalizedText('RankPirate.NextRankText'),TextHighlightColorTag,'<NextRank>',Ship.GetNextPirateRankName,'<WarPoints>',IntToStr(Ship.GetPirateRankPointsToNextRank))
        else
          Description := Description + ' ' + FormatText1(LocalizedText('RankPirate.NextRankGetText'),TextHighlightColorTag,'<NextRank>',Ship.GetNextPirateRankName);
      end;
    end;
  end
  else if Sender is TZoneGI then
  begin
    with GetByName('RankImage') as TGraphBufGI do
    begin
      SourceHasPerPixelAlpha := True;
      LoadGiByPathIntoGraphBuf('Bm.FormShip2.' + GiResourceSuffix + 'Skill' + IntToStr(ExtractDigitsToIntW(Sender.ControlName) + 1),GraphBuf);
      SetImageKindX(image_x_center);
      SetImageKindY(image_y_center);
    end;
    Skill := TPilotSkill(ExtractDigitsToIntW(Sender.ControlName));
    Title := WrapTextInColor(LocalizedText('Skills.' + SkillConfigNames[Skill] + '.Name'),InfoNameColorTag);
    Description := FormatText1(LocalizedText('Skills.' + SkillConfigNames[Skill] + '.Text'),TextHighlightColorTag,'<SkillValue>',IntToStr(PilotSkillEffects[PlayerHoldShip.GetEffectiveSkillLevel(Skill), Skill]));
    ReplaceTextToken(Description,'<SkillLevel>',IntToStr(PlayerHoldShip.GetEffectiveSkillLevel(Skill)),TextHighlightColorTag);
    if Skill = skill_technical then ReplaceTextToken(Description,'<N>',IntToStr(PlayerHoldShip.GetSatelliteLimit),TextHighlightColorTag);
    if Skill = skill_trading then ReplaceTextToken(Description,'<SkillValue2>',IntToStr(TradingSkillSalePercent[PlayerHoldShip.GetEffectiveSkillLevel(Skill)]),TextHighlightColorTag);
    if Skill = skill_leadership then ReplaceTextToken(Description,'<SkillValue2>',IntToStr(LeadershipExperiencePercent[PlayerHoldShip.GetEffectiveSkillLevel(Skill)]),TextHighlightColorTag);
    if PlayerHoldShip.GetBaseSkillLevel(Skill) < 6 then
      Description := Description + #13#10 + #13#10 + FormatText1(LocalizedText('Skills.PointForNextLevel'),TextHighlightColorTag,'<PointForNextLevel>',IntToStr(SkillTrainingCosts[PlayerHoldShip.BaseSkills[Skill] + 1, Skill]));
  end;
  (GetByName('RankName') as TLabelGI).Text := Title;
  (GetByName('RankText') as TLabelGI).Text := Description;
  Window := GetByName('RankWnd') as TWindowGI;
  Window.SetPosition(Classes.Point(Window.LocalPosition.X,Max(10,Sender.HitTestBounds.Top - Sender.ClientSize.Y div 3 - 60)));
  Window.SetActive(True);
  Window.Invalidate;
  LayoutItemInfo(Window,GetByName('RankName') as TLabelGI,GetByName('RankText') as TLabelGI,True,True,0);
  with GetByName('RankName') as TLabelGI do SetSize(Classes.Point(Window.ClientSize.X - LocalPosition.X - Window.WorkSubRect.Right,ClientSize.Y));
  if not Afterburner then Window.SetPosition(Classes.Point(PropertyHintRightEdge - Window.ClientSize.X,Window.LocalPosition.Y))
  else Window.SetPosition(Position);
  if PropertyInfoHideTimer <> 0 then
  begin
    CancelCallbackTimer(PropertyInfoHideTimer);
    PropertyInfoHideTimer := 0;
  end;
  HideItemInfo(0,0);
end;
{ @end $698664 }

{ @routine $6999AC TfShip2_HideShipPropertyInfo }
procedure TfShip2.HideShipPropertyInfo(Sender: TObjectGI);
begin
  GetByName('RankWnd').SetActive(False);
end;
{ @end $6999AC }

{ @routine $6999D8 TfShip2_UpdateInfoHint }
procedure TfShip2.UpdateInfoHint(First, Second: Integer);
begin
end;
{ @end $6999D8 }

{ @routine $6999DC TfShip2_SlotToTip }
function TfShip2.SlotToTip(SlotName: WideString): TItemType;
var Name: WideString; I: Integer;
begin
  Name := ExtractDelimitedPartW(SlotName, 1, '_');
  for I := 0 to 7 do
    if Name = EquipmentSlotLayouts[I].Name then
    begin
      Result := EquipmentSlotLayouts[I].ItemType;
      Exit;
    end;
  raise Exception.Create('SlotToTip');
end;
{ @end $6999DC }

{ @routine $699A9C TfShip2_IsCompatibleSlot }
function TfShip2.IsCompatibleSlot(ItemType, SlotType: TItemType): Boolean;
begin
  Result := (ItemType = SlotType) or ((ItemType in WeaponItemTypes) and (SlotType in WeaponItemTypes));
end;
{ @end $699A9C }

{ @routine $699AB8 TfShip2_RefreshEquipmentSlotControls }
procedure TfShip2.RefreshEquipmentSlotControls;
var Count, MaximumSlots, I, Slot: Integer;
begin
  for I := 0 to 7 do
  begin
    MaximumSlots := 1;
    if EquipmentSlotLayouts[I].ItemType = weapon_category then MaximumSlots := 5;
    Count := PlayerHoldShip.GetSlotCountForItemType(EquipmentSlotLayouts[I].ItemType);
    for Slot := 0 to Count - 1 do
    begin
      EquipmentSlotZones[I,Slot] := GetByName('S_' + EquipmentSlotLayouts[I].Name + '_' + IntToStr(Slot) + 'z') as TZoneGI;
      EquipmentSlotAnimations[I,Slot] := GetByName('S_' + EquipmentSlotLayouts[I].Name + '_' + IntToStr(Slot) + 'anim') as TgaiGI;
      EquipmentSlotAnimations[I,Slot].UserState := 0;
      GetByName('S_' + EquipmentSlotLayouts[I].Name + '_' + IntToStr(Slot) + 'off').SetActive(False);
      GetByName('S_' + EquipmentSlotLayouts[I].Name + '_' + IntToStr(Slot) + 'Set').SetActive(False);
    end;
    if EquipmentSlotLayouts[I].ItemType = weapon_category then
    begin
      for Slot := Count to 4 do
      begin
        GetByName('S_' + EquipmentSlotLayouts[I].Name + '_' + IntToStr(Slot) + 'off').SetActive(True);
        GetByName('S_' + EquipmentSlotLayouts[I].Name + '_' + IntToStr(Slot) + 'Set').SetActive(False);
      end;
    end
    else
      for Slot := Count to 0 do
      begin
        GetByName('S_' + EquipmentSlotLayouts[I].Name + '_' + IntToStr(Slot) + 'off').SetActive(True);
        GetByName('S_' + EquipmentSlotLayouts[I].Name + '_' + IntToStr(Slot) + 'Set').SetActive(False);
      end;
    for Slot := Count to MaximumSlots - 1 do
    begin
      GetByName('S_' + EquipmentSlotLayouts[I].Name + '_' + IntToStr(Slot) + 'i').SetActive(False);
      GetByName('S_' + EquipmentSlotLayouts[I].Name + '_' + IntToStr(Slot) + 'anim').SetActive(False);
    end;
  end;
end;
{ @end $699AB8 }

{ @routine $699FEC TfShip2_RefreshShipView }
procedure TfShip2.RefreshShipView;
var
  I, Slot, SlotCount, DuplicateSlot, Column, Row: Integer;
  Item: TEquipment;
  Entry: TPlayerHoldUnit;
  ReservedPoint: TPoint;
  Highlight, Boost: Boolean;
  SelectedType, InstalledType: TItemType;
  Artefact: TArtefact;
  Text: WideString;
  SlotImage: TImageGI;
begin
  Galaxy.CheckIntegrityChecksum1(432);
  RefreshEquipmentConfigurationButtons;
  PlayerHoldShip.RefreshAssignedItemSlots;
  PlayerHoldShip.RefreshDerivedStats(True);
  RefreshPlayerHoldView(False);
  RefreshEquipmentSlotControls;
  with GetByName('LifeLeft') as TImageGI do
  begin
    if PlayerHoldShip.CountActiveArtefacts(artefact_health_protection) > 0 then
    begin
      SetActive(True);
      if PlayerHoldShip.HasActiveDisease then ImageSourcePath := 'GI,Bm.FormShip2.' + GiResourceSuffix + 'LifeRed'
      else if PlayerHoldShip.CountPresentDiseases > 0 then ImageSourcePath := 'GI,Bm.FormShip2.' + GiResourceSuffix + 'LifeYellow'
      else ImageSourcePath := 'GI,Bm.FormShip2.' + GiResourceSuffix + 'LifeGreen';
    end
    else SetActive(False);
  end;
  with GetByName('LifeRight') as TImageGI do
  begin
    if PlayerHoldShip.CountActiveArtefacts(artefact_health_protection) > 0 then
    begin
      SetActive(True);
      if PlayerHoldShip.HasActiveDisease then ImageSourcePath := 'GI,Bm.FormShip2.' + GiResourceSuffix + 'LifeRed'
      else if PlayerHoldShip.CountPresentDiseases > 0 then ImageSourcePath := 'GI,Bm.FormShip2.' + GiResourceSuffix + 'LifeYellow'
      else ImageSourcePath := 'GI,Bm.FormShip2.' + GiResourceSuffix + 'LifeGreen';
    end
    else SetActive(False);
  end;
  Text := IntToStr(PlayerHoldShip.GetDefensePercent) + '%';
  Text := Text + ' + ' + WrapTextInColor(IntToStr(PlayerHoldShip.GetArmor),'');
  (GetByName('IDef') as TLabelGI).Text := Text;
  (GetByName('IMass') as TLabelGI).Text := IntToStr(PlayerHoldShip.CalculateMass);
  if PlayerHoldShip.CalculateSpeed <= 0 then Text := RedColorTag else Text := '';
  (GetByName('ISpeed') as TLabelGI).Text := WrapTextInColor(IntToStr(PlayerHoldShip.CalculateSpeed),Text);
  if PlayerHoldShip.GetCargoFreeSpace < 0 then Text := RedColorTag else Text := '';
  (GetByName('IEmpty') as TLabelGI).Text := WrapTextInColor(IntToStr(PlayerHoldShip.GetCargoFreeSpace),Text);
  (GetByName('S_Left') as TGraphButtonGI).SetDisabled(HoldFirstIndex <= 0);
  (GetByName('S_Right') as TGraphButtonGI).SetDisabled(HoldFirstIndex + 6 > PlayerHoldEntries.Count);
  (GetByName('UpRH') as TGraphButtonGI).SetDisabled(RemoteHoldFirstOrder <= 0);
  (GetByName('DownRH') as TGraphButtonGI).SetDisabled(RemoteHoldFirstOrder >= GetRemoteHoldScrollLimit);
  RefreshActionPanels(SelectedHoldKind,SelectedGoodsIndex,SelectedGoodsQuantity,SelectedGoodsCost,SelectedHoldItem,SelectedHoldOrigin);
  HoveredEquipmentAnimation := nil;
  with GetByName('HullSet') as TImageGI do
  begin
    SetActive(PlayerHoldShip.GetHull.HasMicroModule);
    if Active then ImageSourcePath := 'GI,' + GetMicroModuleBitmapResourceName(PlayerHoldShip.GetHull.MicroModuleIndex - 1) + 'Set';
  end;
  for I := 0 to 7 do
  begin
    SlotCount := PlayerHoldShip.GetSlotCountForItemType(EquipmentSlotLayouts[I].ItemType);
    for Slot := 0 to SlotCount - 1 do
    begin
      Item := PlayerHoldShip.FindEquippedItemInSlot(EquipmentSlotLayouts[I].ItemType,Slot);
      SlotImage := GetByName('S_' + EquipmentSlotLayouts[I].Name + '_' + IntToStr(Slot) + 'i') as TImageGI;
      if SlotImage.UserValue = 0 then
      begin
        SlotImage.UserValue := SlotImage.LocalPosition.X + SlotImage.ClientSize.X div 2;
        SlotImage.UserIndex := SlotImage.LocalPosition.Y + SlotImage.ClientSize.Y div 2;
      end;
      if Item = nil then
      begin
        SlotImage.SetActive(False);
        SlotImage.SetImagePath('');
        GetByName('S_' + EquipmentSlotLayouts[I].Name + '_' + IntToStr(Slot) + 'Set').SetActive(False);
      end
      else
      begin
        SlotImage.SetActive(True);
        SlotImage.SetImagePath('GI,' + GetShopItemIconName(Item) + 'i');
        SlotImage.SetImageKindX(image_x_center);
        SlotImage.SetImageKindY(image_y_center);
        with GetByName('S_' + EquipmentSlotLayouts[I].Name + '_' + IntToStr(Slot) + 'Set') as TImageGI do
        begin
          SetActive(Item.HasMicroModule);
          if Active then ImageSourcePath := 'GI,' + GetMicroModuleBitmapResourceName(Item.MicroModuleIndex - 1) + 'Set';
        end;
      end;
      if AnimItem and (Item <> nil) then
      begin
        with GetByName('S_' + EquipmentSlotLayouts[I].Name + '_' + IntToStr(Slot) + 'anim') as TgaiGI do
        begin
          UserData := Integer(SlotImage);
          SetPosition(SlotImage.LocalPosition);
          SetImagePath(GetShopItemIconName(Item) + 'a');
          SequenceIndex := 0;
          SetActive(False);
          if UserState <> 0 then
          begin
            SlotImage.SetActive(False);
            UpdateAutoGeometry;
            SetSequenceFrame(Min(Cardinal(UserState),SequenceFrameCount - 1));
            SetActive(True);
            StopAutoPlayback;
          end;
        end;
      end
      else GetByName('S_' + EquipmentSlotLayouts[I].Name + '_' + IntToStr(Slot) + 'anim').SetActive(False);
      with GetByName('S_' + EquipmentSlotLayouts[I].Name + '_' + IntToStr(Slot) + 'z') as TZoneGI do ZoneMouseDownCallback := EquipmentSlotMouseDown;
      if HighlightRepairableEquipment and (Item <> nil) and ((Item.EquippedFlag <> 0) or (Item is THull)) and Item.NeedsRepair then Highlight := True
      else if (SelectedHoldKind = hold_equipment) and (SelectedHoldItem.ItemType = item_micro_module) and (Item <> nil) and (Item.MicroModuleIndex = 0) and (SelectedHoldItem as TMicroModule).CanInstallOn(Item) then Highlight := True
      else if (SelectedHoldKind in [hold_equipment,hold_artefact]) and (SelectedHoldItem is TEquipmentWithActCode) and (Item <> nil) and (RunItemConfigActionCode(SelectedHoldItem, event_can_use_on_item,PlayerHoldShip,Item,nil,0) > 0) then Highlight := True
      else if (SelectedHoldKind in [hold_equipment,hold_artefact]) and (SelectedHoldItem.ScriptItem <> nil) and (Item <> nil) and (TScriptItem(SelectedHoldItem.ScriptItem).RunActionCode(event_can_use_on_item,PlayerHoldShip,Item,nil,0) > 0) then Highlight := True
      else if (SelectedHoldKind in [hold_equipment,hold_artefact]) and (Item <> nil) and (Item is TEquipmentWithActCode) and (RunItemConfigActionCode(Item, event_can_accept_item,PlayerHoldShip,SelectedHoldItem,nil,0) > 0) then Highlight := True
      else if (SelectedHoldKind in [hold_equipment,hold_artefact]) and (Item <> nil) and (Item.ScriptItem <> nil) and (TScriptItem(Item.ScriptItem).RunActionCode(event_can_accept_item,PlayerHoldShip,SelectedHoldItem,nil,0) > 0) then Highlight := True
      else if (SelectedHoldKind = hold_goods) and (Item <> nil) and (Item.ScriptItem <> nil) and (TScriptItem(Item.ScriptItem).RunActionCode(event_can_accept_goods,PlayerHoldShip,TObject(SelectedGoodsIndex),TObject(SelectedGoodsQuantity),0) > 0) then Highlight := True
      else if (SelectedHoldKind = hold_equipment) and (SelectedHoldItem.ItemType = item_fuel_container) and (Item <> nil) and (Item.ItemType = item_fuel_tanks) and ((SelectedHoldItem as TCistern).Fuel > 0) and ((Item as TFuelTanks).Fuel < (Item as TFuelTanks).Capacity) then Highlight := True
      else Highlight := (SelectedHoldKind = hold_equipment) and IsCompatibleSlot(SelectedHoldItem.ItemType,EquipmentSlotLayouts[I].ItemType);
      Boost := (SelectedHoldKind = hold_artefact) and (SelectedHoldItem is TArtefact) and PlayerHoldShip.IsEquipmentUsable(Item) and PlayerHoldShip.CanBoostArtefact(TArtefact(SelectedHoldItem).GetEffectiveType,Item,True);
      if Highlight then
        if Item <> nil then
          if Item.NoDropFlag > 0 then Highlight := False;
      GetByName('S_' + EquipmentSlotLayouts[I].Name + '_' + IntToStr(Slot) + 'a').SetActive(Highlight and not Boost);
      GetByName('S_' + EquipmentSlotLayouts[I].Name + '_' + IntToStr(Slot) + 'n').SetActive((Item <> nil) and not Highlight and PlayerHoldShip.IsEquipmentUsable(Item) and not Boost);
      GetByName('S_' + EquipmentSlotLayouts[I].Name + '_' + IntToStr(Slot) + 'b').SetActive((Item <> nil) and not Highlight and not PlayerHoldShip.IsEquipmentUsable(Item) and not Boost);
      GetByName('S_' + EquipmentSlotLayouts[I].Name + '_' + IntToStr(Slot) + 'Ex').SetActive(Boost);
    end;
    if EquipmentSlotLayouts[I].ItemType = weapon_category then
    begin
      for Slot := SlotCount to 4 do
        (GetByName('S_' + EquipmentSlotLayouts[I].Name + '_' + IntToStr(Slot) + 'z') as TZoneGI).ZoneMouseDownCallback := nil;
    end
    else
      for Slot := SlotCount to 0 do
        (GetByName('S_' + EquipmentSlotLayouts[I].Name + '_' + IntToStr(Slot) + 'z') as TZoneGI).ZoneMouseDownCallback := nil;
  end;
  SlotCount := PlayerHoldShip.GetSlotCountForItemType(item_custom_artefact);
  for Slot := 0 to SlotCount - 1 do
  begin
    Artefact := PlayerHoldShip.FindEquippedItemInSlot(item_custom_artefact,Slot) as TArtefact;
    Highlight := (SelectedHoldKind = hold_artefact) and (SelectedHoldItem.ItemType in [item_custom_artefact..artefact_antigravity,artefact_defense_to_energy..artefact_hyperjump,artefact_defense_to_weapon_slot..artefact_extra_missiles]);
    DuplicateSlot := -1;
    if Highlight then
      if not Galaxy.AreDuplicateArtefactsEnabled then
      begin
        SelectedType := SelectedHoldItem.ItemType;
        if SelectedType in [item_custom_artefact..item_custom_artefact_no_wear] then
          if TArtefactCustom(SelectedHoldItem).SharedUse then SelectedType := TArtefactCustom(SelectedHoldItem).CountsAsItemType;
        for I := 0 to PlayerHoldShip.Artefacts.Count - 1 do
        begin
          Item := PlayerHoldShip.Artefacts[I];
          if Item.EquippedFlag <> 0 then
          begin
            InstalledType := Item.ItemType;
            if Byte(InstalledType) in [8..9] then
              if TArtefactCustom(Item).SharedUse then InstalledType := TArtefactCustom(Item).CountsAsItemType;
            if SelectedType = InstalledType then
              if not (SelectedType in [item_custom_artefact..item_custom_artefact_no_wear]) or (Item.ConfigBlockName = TEquipment(SelectedHoldItem).ConfigBlockName) then
              begin
                DuplicateSlot := Item.AssignedSlotData;
                Break;
              end;
          end;
        end;
      end;
    if DuplicateSlot >= 0 then
      if Slot <> DuplicateSlot then Highlight := False;
    if not Highlight and (Artefact <> nil) and (Artefact.BrokenFlag = 0) and
      (PlayerHoldShip.CanBoostArtefact(Artefact.GetEffectiveType,nil,False) or
      ((SelectedHoldKind = hold_equipment) and (SelectedHoldItem is TEquipment) and PlayerHoldShip.CanBoostArtefact(Artefact.GetEffectiveType,TEquipment(SelectedHoldItem),True))) then Boost := True else Boost := False;
    if Highlight then
      if Artefact <> nil then
        if Artefact.NoDropFlag > 0 then Highlight := False;
    GetByName('Art' + IntToStr(Slot) + 'n').SetActive((Artefact <> nil) and not Highlight and (Artefact.BrokenFlag = 0) and not Boost);
    GetByName('Art' + IntToStr(Slot) + 'b').SetActive((Artefact <> nil) and not Highlight and (Artefact.BrokenFlag <> 0) and not Boost);
    GetByName('Art' + IntToStr(Slot) + 'a').SetActive(Highlight and not Boost);
    GetByName('Art' + IntToStr(Slot) + 'i').SetActive(Artefact <> nil);
    GetByName('Art' + IntToStr(Slot) + 'Ex').SetActive(Boost);
    with GetByName('Art' + IntToStr(Slot) + 'i') as TImageGI do
    begin
      if Artefact = nil then ImageSourcePath := ''
      else
      begin
        ImageSourcePath := 'GI,' + GetShopItemIconName(Artefact) + 's';
        KindX := image_x_center;
        KindY := image_y_center;
      end;
    end;
    with GetByName('Art' + IntToStr(Slot) + 'z') as TZoneGI do
    begin
      SetActive((Artefact <> nil) or Highlight);
      if Highlight or (SelectedHoldKind = hold_empty) then ZoneMouseDownCallback := ArtefactSlotMouseDown
      else if (Artefact <> nil) and (SelectedHoldKind = hold_equipment) then ZoneMouseDownCallback := UseOnArtefactSlot
      else if (Artefact <> nil) and (SelectedHoldKind = hold_artefact) and not (SelectedHoldItem.ItemType in [item_custom_artefact..artefact_antigravity,artefact_defense_to_energy..artefact_hyperjump,artefact_defense_to_weapon_slot..artefact_extra_missiles]) then ZoneMouseDownCallback := UseOnArtefactSlot
      else ZoneMouseDownCallback := nil;
    end;
    GetByName('Art' + IntToStr(Slot) + 'off').SetActive(False);
  end;
  for Slot := SlotCount to DefaultHullSlotCounts[slot_artefact] - 1 do
  begin
    GetByName('Art' + IntToStr(Slot) + 'n').SetActive(False);
    GetByName('Art' + IntToStr(Slot) + 'b').SetActive(False);
    GetByName('Art' + IntToStr(Slot) + 'a').SetActive(False);
    GetByName('Art' + IntToStr(Slot) + 'i').SetActive(False);
    GetByName('Art' + IntToStr(Slot) + 'z').SetActive(False);
    GetByName('Art' + IntToStr(Slot) + 'Ex').SetActive(False);
    GetByName('Art' + IntToStr(Slot) + 'off').SetActive(True);
  end;
  for I := 0 to 5 do
  begin
    if HoldFirstIndex + I >= PlayerHoldEntries.Count then Entry := nil else Entry := PlayerHoldEntries[HoldFirstIndex + I];
    with GetByName('S_' + IntToStr(I) + 'i') as TImageGI do
    begin
      if (Entry = nil) or (Entry.Kind = hold_empty) then ImageSourcePath := ''
      else
      begin
        if Entry.Kind = hold_goods then
        begin
          ImageSourcePath := 'GI,' + GetItemTypeBitmapPath(TItemType(Entry.GoodsIndex));
          KindX := image_x_center;
          KindY := image_y_center;
        end
        else if Entry.Kind = hold_equipment then
        begin
          ImageSourcePath := 'GI,' + GetShopItemIconName(Entry.Item) + 's';
          KindX := image_x_center;
          KindY := image_y_center;
          if Entry.Item = ScriptUseItem then ImageSourcePath := '';
        end
        else if Entry.Kind = hold_artefact then
        begin
          ImageSourcePath := 'GI,' + GetShopItemIconName(Entry.Item) + 's';
          KindX := image_x_center;
          KindY := image_y_center;
          if Entry.Item = ScriptUseItem then ImageSourcePath := '';
        end;
      end;
    end;
    with GetByName('S_' + IntToStr(I) + 'z') as TZoneGI do ZoneMouseDownCallback := RemoteHoldItemMouseDown;
    GetByName('S_' + IntToStr(I) + 'f').SetActive(SelectedHoldKind <> hold_empty);
  end;
  for Row := 0 to 10 do
    for Column := 0 to 4 do
    begin
      I := FindPlayerHoldIndexByOrder(RemoteHoldFirstOrder + Column + Row * 5);
      if I < 0 then Entry := nil else Entry := PlayerHoldEntries[I];
      with RemoteHoldImages[Row * 5 + Column] do
      begin
        if (Entry = nil) or (Entry.Kind = hold_empty) then SetImagePath('')
        else
        begin
          if Entry.Kind = hold_goods then
          begin
            SetImagePath('GI,' + GetItemTypeBitmapPath(TItemType(Entry.GoodsIndex)));
            SetImageKindX(image_x_center);
            SetImageKindY(image_y_center);
          end
          else if Entry.Kind = hold_equipment then
          begin
            SetImagePath('GI,' + GetShopItemIconName(Entry.Item) + 's');
            SetImageKindX(image_x_center);
            SetImageKindY(image_y_center);
            if Entry.Item = ScriptUseItem then SetImagePath('');
          end
          else if Entry.Kind = hold_artefact then
          begin
            SetImagePath('GI,' + GetShopItemIconName(Entry.Item) + 's');
            SetImageKindX(image_x_center);
            SetImageKindY(image_y_center);
            if Entry.Item = ScriptUseItem then SetImagePath('');
          end;
        end;
      end;
    end;
  if HighlightRepairableEquipment and PlayerHoldShip.GetHull.NeedsRepair then GetByName('HullA').SetActive(True)
  else if (SelectedHoldKind = hold_equipment) and (SelectedHoldItem.ItemType = item_micro_module) and (PlayerHoldShip.GetHull.MicroModuleIndex = 0) and (SelectedHoldItem as TMicroModule).CanInstallOn(PlayerHoldShip.GetHull) then GetByName('HullA').SetActive(True)
  else if (SelectedHoldKind in [hold_equipment,hold_artefact]) and (SelectedHoldItem is TEquipmentWithActCode) and (RunItemConfigActionCode(SelectedHoldItem, event_can_use_on_item,PlayerHoldShip,PlayerHoldShip.GetHull,nil,0) > 0) then GetByName('HullA').SetActive(True)
  else if (SelectedHoldKind in [hold_equipment,hold_artefact]) and (SelectedHoldItem.ScriptItem <> nil) and (TScriptItem(SelectedHoldItem.ScriptItem).RunActionCode(event_can_use_on_item,PlayerHoldShip,PlayerHoldShip.GetHull,nil,0) > 0) then GetByName('HullA').SetActive(True)
  else if (SelectedHoldKind in [hold_equipment,hold_artefact]) and (PlayerHoldShip.GetHull.ScriptItem <> nil) and (TScriptItem(PlayerHoldShip.GetHull.ScriptItem).RunActionCode(event_can_accept_item,PlayerHoldShip,SelectedHoldItem,nil,0) > 0) then GetByName('HullA').SetActive(True)
  else if (SelectedHoldKind = hold_goods) and (PlayerHoldShip.GetHull.ScriptItem <> nil) and (TScriptItem(PlayerHoldShip.GetHull.ScriptItem).RunActionCode(event_can_accept_goods,PlayerHoldShip,TObject(SelectedGoodsIndex),TObject(SelectedGoodsQuantity),0) > 0) then GetByName('HullA').SetActive(True)
  else GetByName('HullA').SetActive((SelectedHoldKind = hold_equipment) and (SelectedHoldItem.ItemType = item_hull) and IsHoldNormalShip and (TItem(PlayerHoldShip.Inventory[0]).NoDropFlag = 0));
  if (SelectedHoldKind = hold_artefact) and (SelectedHoldItem is TArtefact) and not GetByName('HullA').Active and PlayerHoldShip.CanBoostArtefact(TArtefact(SelectedHoldItem).GetEffectiveType,PlayerHoldShip.GetHull,True) then GetByName('HullEx').SetActive(True)
  else GetByName('HullEx').SetActive(False);
  GetByName('Forsage').SetActive(PlayerHoldShip.GetSlotCount(slot_afterburner) > 0);
  GetByName('ForsageLight').SetActive(PlayerHoldShip.AfterburnerActive and PlayerHoldShip.IsEquipmentUsable(PlayerHoldShip.GetEngine));
  with GetByName('ForsageBut') as TGraphButtonGI do
  begin
    MouseEnterCallback := ShowShipPropertyInfo;
    MouseLeaveCallback := HideShipPropertyInfo;
    UpCallback := ToggleAfterburner;
    SetDisabled(not PlayerHoldShip.IsEquipmentUsable(PlayerHoldShip.GetEngine) or not PlayerHoldShip.InNormalSpace);
  end;
  with GetByName('IDestrEnergy') as TLabelGI do Text := FormatText2(LocalizedText('FormShip.DestrEnergy'),BrightBlueColorTag,'<Value1>',IntToStr(PlayerHoldShip.GetHull.Energy),'<Value2>',IntToStr(PlayerHoldShip.GetHull.EnergyMax));
  with GetByName('IDestrShields') as TLabelGI do
  begin
    if PlayerHoldShip.GetHull.ImpulseShieldsEnabled then Text := LocalizedText('FormShip.DestrIShield')
    else Text := LocalizedText('FormShip.DestrNShield');
  end;
  with GetByName('IDestrCount') as TLabelGI do Text := FormatText2(LocalizedText('FormShip.DestrCount'),BrightBlueColorTag,'<Count>',IntToStr(PlayerHoldShip.CountActiveInterceptorTargets),'<Cost>',IntToStr(PlayerHoldShip.GetInterceptorEnergyCost));
  with GetByName('IDestrEnergyOut') as TLabelGI do Text := '-' + FormatText1(LocalizedText('FormShip.DestrPerDay'),BrightBlueColorTag,'<Value>',IntToStr(PlayerHoldShip.CountActiveInterceptorTargets * 3));
  with GetByName('IDestrEnergyIn') as TLabelGI do Text := '+' + FormatText1(LocalizedText('FormShip.DestrPerDay'),BrightBlueColorTag,'<Value>',IntToStr(PlayerHoldShip.GetHullEnergyRegeneration));
  RefreshLoadEquippedRocketsButton;
  BuildAdditionalInfoPanel;
  RefreshStorageView;
  ShowItemInfo;
  Galaxy.PrimeIntegrityChecksum1(433);
end;
{ @end $699FEC }

{ @routine $69D104 TfShip2_RefreshActionPanels }
procedure TfShip2.RefreshActionPanels(Kind: TPlayerHoldKind; Good: Byte; Quantity, Cost: Integer; Item: TItem; Origin: Integer);
var I, TotalRepair: Integer; Equipment: TEquipment;
  UnknownUnusedLocals: array[0..7] of Byte; { Existing native unused storage; original types are unknown. }
  OrdinaryShip: Boolean;
  // @nested $69CD24 Skill
  procedure Skill(Index, BaseLevel, EffectiveLevel: Integer; CanTrain: Boolean); // @addr $69CD24 @calls "0x0069D1F0,0x0069D222,0x0069D254,0x0069D289,0x0069D2BE,0x0069D2F3" Nested in RefreshActionPanels; captures Self.
  var Step, Gap, Height: Integer;
  begin
    Gap := 2;
    Step := Gap + 5;
    Height := 43;
    with SkillImages[Index] do
    begin
      SetActive(Min(BaseLevel,EffectiveLevel) > 0);
      SetSize(Classes.Point(ClientSize.X,Step * Min(BaseLevel,EffectiveLevel)));
      SetPosition(Classes.Point(LocalPosition.X,Self.SkillImageRestTop[Index] + Height - ClientSize.Y));
      SetImageKindY(image_y_bottom);
    end;
    if BaseLevel < EffectiveLevel then
    begin
      with SkillPanels[Index] do
      begin
        SetSize(Classes.Point(ClientSize.X,(EffectiveLevel - BaseLevel) * Step));
        SetPosition(Classes.Point(LocalPosition.X,Self.SkillImageRestTop[Index] + Height - Step * EffectiveLevel));
      end;
      with SkillImagesP[Index] do
      begin
        SetPosition(Classes.Point(LocalPosition.X,-Step * (6 - EffectiveLevel) - 1));
        SetActive(True);
      end;
    end else SkillImagesP[Index].SetActive(False);
    if BaseLevel > EffectiveLevel then
    begin
      with SkillPanels[Index] do
      begin
        SetSize(Classes.Point(ClientSize.X,(BaseLevel - EffectiveLevel) * Step));
        SetPosition(Classes.Point(LocalPosition.X,Self.SkillImageRestTop[Index] + Height - Step * BaseLevel));
      end;
      with SkillImagesN[Index] do
      begin
        SetPosition(Classes.Point(LocalPosition.X,-Step * (6 - BaseLevel) - 1));
        SetActive(True);
      end;
    end else SkillImagesN[Index].SetActive(False);
    with SkillValueLabels[Index] do SetText(IntToStr(EffectiveLevel));
    with SkillProgressImages[Index] do
    begin
      if EffectiveLevel > BaseLevel then SetImagePath('GI,Bm.FormShip2.' + GiResourceSuffix + 'DSGreen')
      else if EffectiveLevel < BaseLevel then SetImagePath('GI,Bm.FormShip2.' + GiResourceSuffix + 'DSRed')
      else SetImagePath('GI,Bm.FormShip2.' + GiResourceSuffix + 'DSBlue');
    end;
    with SkillGainImages[Index] do SetActive(CanTrain);
  end;
begin
  OrdinaryShip := not (PlayerHoldShip is TRuins) and not (PlayerHoldShip is TTranclucator);
  with FreeSkillPointsLabel do SetText(IntToStr(PlayerHoldShip.FreeExperience));
  with ExperienceLabel do SetText(IntToStr(PlayerHoldShip.FreeExperience));
  Skill(0,PlayerHoldShip.GetBaseSkillLevel(skill_accuracy),PlayerHoldShip.GetEffectiveSkillLevel(skill_accuracy),PlayerHoldShip.CanTrainSkill(skill_accuracy));
  Skill(1,PlayerHoldShip.GetBaseSkillLevel(skill_maneuverability),PlayerHoldShip.GetEffectiveSkillLevel(skill_maneuverability),PlayerHoldShip.CanTrainSkill(skill_maneuverability));
  Skill(2,PlayerHoldShip.GetBaseSkillLevel(skill_technical),PlayerHoldShip.GetEffectiveSkillLevel(skill_technical),PlayerHoldShip.CanTrainSkill(skill_technical));
  Skill(3,PlayerHoldShip.GetBaseSkillLevel(skill_trading),PlayerHoldShip.GetEffectiveSkillLevel(skill_trading),PlayerHoldShip.CanTrainSkill(skill_trading) and OrdinaryShip);
  Skill(4,PlayerHoldShip.GetBaseSkillLevel(skill_charisma),PlayerHoldShip.GetEffectiveSkillLevel(skill_charisma),PlayerHoldShip.CanTrainSkill(skill_charisma) and OrdinaryShip);
  Skill(5,PlayerHoldShip.GetBaseSkillLevel(skill_leadership),PlayerHoldShip.GetEffectiveSkillLevel(skill_leadership),PlayerHoldShip.CanTrainSkill(skill_leadership) and OrdinaryShip);
  with SkillButtons[0] do
  begin
    UserValue := 0;
    SetActive(PlayerHoldShip.CanTrainSkill(skill_accuracy));
    UpCallback := TrainSkillClicked;
  end;
  with SkillButtons[1] do
  begin
    UserValue := 1;
    SetActive(PlayerHoldShip.CanTrainSkill(skill_maneuverability));
    UpCallback := TrainSkillClicked;
  end;
  with SkillButtons[2] do
  begin
    UserValue := 2;
    SetActive(PlayerHoldShip.CanTrainSkill(skill_technical));
    UpCallback := TrainSkillClicked;
  end;
  with SkillButtons[3] do
  begin
    UserValue := 3;
    SetActive(PlayerHoldShip.CanTrainSkill(skill_trading) and OrdinaryShip);
    UpCallback := TrainSkillClicked;
  end;
  with SkillButtons[4] do
  begin
    UserValue := 4;
    SetActive(PlayerHoldShip.CanTrainSkill(skill_charisma) and OrdinaryShip);
    UpCallback := TrainSkillClicked;
  end;
  with SkillButtons[5] do
  begin
    UserValue := 5;
    SetActive(PlayerHoldShip.CanTrainSkill(skill_leadership) and OrdinaryShip);
    UpCallback := TrainSkillClicked;
  end;
  if ((Kind = hold_equipment) or (Kind = hold_artefact)) and (Item as TEquipment).NeedsRepair and
    ((Item.ItemType <> item_nodes) or (GetPlayer.DockedTo.TypeId <> station_ranger_center)) and not PreserveSpaceMusic and (GetPlayer.IsDockedToShip or (GetPlayer.IsOnPlanet and not (GetPlayer.CurrentPlanet.OwnerId in [owner_dominator,owner_uninhabited]))) then
  begin
    OpenSpecialSlot1;
    with GetByName('SC_Slot1_Text') as TLabelGI do
      Text := FormatText1(LocalizedText('FormShip.Repair'),'','<Money>',IntToStr((Item as TEquipment).CalculateRepairCost));
  end else CloseSpecialSlot1;
  if ((Kind = hold_goods) or (Kind = hold_equipment) or (Kind = hold_artefact)) and
    ((Kind = hold_goods) or (Item = nil) or ((Item.ScriptItem = nil) and (Item.NoDropFlag = 0)) or
    ((Item.ScriptItem <> nil) and TScriptItem(Item.ScriptItem).CanSell)) and
    ((Kind = hold_goods) or (Kind = hold_artefact) or not (Item is THull) or (Origin <> 0)) and not PreserveSpaceMusic and (GetPlayer.IsDockedToShip or (GetPlayer.IsOnPlanet and not (GetPlayer.CurrentPlanet.OwnerId in [owner_dominator,owner_uninhabited]))) then
  begin
    OpenSpecialSlot2;
    with GetByName('SC_Slot2_Text') as TLabelGI do
    begin
      if Kind = hold_goods then
        Text := FormatText1(LocalizedText('FormShip.Sell'),'','<Money>',IntToStr(Quantity * GetPlayer.ShopGoodsSellPrice(Good,nil)))
      else Text := FormatText1(LocalizedText('FormShip.Sell'),'','<Money>',IntToStr(Item.CalculateResaleValue(GetPlayer.GetEffectiveSkillLevel(skill_trading))));
    end;
  end else CloseSpecialSlot2;
  if (Kind = hold_equipment) and (Item is TWeapon) and (TWeapon(Item).GetWeaponInfo.ShotType in [shot_torpedo..shot_rocket]) and
    (TWeapon(Item).Ammo < TWeapon(Item).AmmoCapacity) and not PreserveSpaceMusic and (GetPlayer.IsDockedToShip or (GetPlayer.IsOnPlanet and not (GetPlayer.CurrentPlanet.OwnerId in [owner_dominator,owner_uninhabited]))) then
  begin
    OpenSpecialSlot3;
    with GetByName('SC_Slot3_Text') as TLabelGI do
      Text := FormatText1(LocalizedText('FormShip.Missile'),'','<Money>',IntToStr((TWeapon(Item).AmmoCapacity - TWeapon(Item).Ammo) * Galaxy.ScaleIntByTechLevel(10,100)));
  end
  else if (Kind = hold_equipment) and (Item is TCistern) and ((Item as TCistern).Fuel < (Item as TCistern).Capacity) and not PreserveSpaceMusic and (GetPlayer.IsDockedToShip or (GetPlayer.IsOnPlanet and not (GetPlayer.CurrentPlanet.OwnerId in [owner_dominator,owner_uninhabited]))) then
  begin
    OpenSpecialSlot3;
    with GetByName('SC_Slot3_Text') as TLabelGI do
    begin
      if GetPlayer.IsOnPlanet then I := CalculateRoundedFuelCost((Item as TCistern).Capacity - (Item as TCistern).Fuel,GetPlayer.CurrentPlanet.OwnerId)
      else I := CalculateRoundedFuelCost((Item as TCistern).Capacity - (Item as TCistern).Fuel, owner_uninhabited);
      Text := FormatText1(LocalizedText('FormShip.Fuel'),'','<Money>',IntToStr(I));
    end;
  end
  else if (Kind = hold_equipment) and (Item is TFuelTanks) and ((Item as TFuelTanks).Fuel < (Item as TFuelTanks).Capacity) and not PreserveSpaceMusic and (GetPlayer.IsDockedToShip or (GetPlayer.IsOnPlanet and not (GetPlayer.CurrentPlanet.OwnerId in [owner_dominator,owner_uninhabited]))) then
  begin
    OpenSpecialSlot3;
    with GetByName('SC_Slot3_Text') as TLabelGI do
    begin
      if GetPlayer.IsOnPlanet then I := CalculateRoundedFuelCost((Item as TFuelTanks).Capacity - (Item as TFuelTanks).Fuel,GetPlayer.CurrentPlanet.OwnerId)
      else I := CalculateRoundedFuelCost((Item as TFuelTanks).Capacity - (Item as TFuelTanks).Fuel, owner_uninhabited);
      Text := FormatText1(LocalizedText('FormShip.Fuel'),'','<Money>',IntToStr(I));
    end;
  end
  else CloseSpecialSlot3;
  TotalRepair := 0;
  for I := 0 to PlayerHoldShip.Inventory.Count - 1 do
  begin
    Equipment := PlayerHoldShip.Inventory[I];
    if not (Equipment is TWeapon) or (TWeapon(Equipment).GetWeaponInfo.Availability <> availability_not_sold_node_repair) or GetPlayer.CanRepairArtefactsAtLocation then
      if PlayerHoldShip.CanRepairEquipmentTech(Equipment) and (Equipment <> Item) and
        ((Equipment.EquippedFlag <> 0) or (Equipment is THull)) and Equipment.NeedsRepair then
        Inc(TotalRepair,Equipment.CalculateRepairCost);
  end;
  with GetByName('FullRepareSum') as TLabelGI do
  begin
    if TotalRepair > 0 then Text := FormatText1(LocalizedText('FormShip.RepairAll'),'','<Money>',IntToStr(TotalRepair))
    else Text := LocalizedText('FormShip.FullRepareNo');
  end;
  with GetByName('SC_RepareFull_But') as TGraphButtonGI do
  begin
    SetDisabled(TotalRepair <= 0);
    UpCallback := RepairAllClicked;
    MouseEnterCallback := RepairAllMouseEnter;
    MouseLeaveCallback := RepairAllMouseLeave;
  end;
end;
{ @end $69D104 }

{ @routine $69DFB0 TfShip2_UpdateActionCursor }
procedure TfShip2.UpdateActionCursor(CanTake: Boolean);
begin
  if SelectedHoldKind = hold_empty then
  begin
    if CanTake then
    begin
      if not IsCursorImageSelected('Take') then SetCursorByName('Take');
    end
    else if not IsCursorImageSelected('Main') then SetCursorByName('Main');
  end
  else if SelectedHoldKind = hold_equipment then SetCursorImage('GI,' + GetShopItemIconName(SelectedHoldItem) + 's',Classes.Point(16,16))
  else if SelectedHoldKind = hold_goods then SetCursorImage('GI,' + GetItemTypeBitmapPath(TItemType(SelectedGoodsIndex)),Classes.Point(16,16))
  else if SelectedHoldKind = hold_artefact then SetCursorImage('GI,' + GetShopItemIconName(SelectedHoldItem) + 's',Classes.Point(16,16));
end;
{ @end $69DFB0 }

{ @routine $69E16C TfShip2_TrainSkillClicked }
procedure TfShip2.TrainSkillClicked(Sender: TObjectGI);
begin
  Galaxy.CheckIntegrityChecksum1(434);
  PlayerHoldShip.TrainSkill(TPilotSkill(Sender.UserValue));
  if CanUsePlayerExperience then GetPlayer.FreeExperience := PlayerHoldShip.FreeExperience;
  Galaxy.PrimeIntegrityChecksum1(435);
  RefreshShipView;
  ShowShipPropertyInfo(GetByName('Skill' + IntToStr(Cardinal(Sender.UserValue)) + 'z'));
  Galaxy.CheckIntegrityChecksum1(436);
  if GetPlayer = PlayerHoldShip then GetPlayer.AchievementStats.CheckAllSkillsAchievement;
  PlayerHoldShip.ScriptItemsAct(event_player_skill_increase,nil,nil,0);
  Galaxy.PrimeIntegrityChecksum1(437);
end;
{ @end $69E16C }

{ @routine $69E2CC TfShip2_EquipmentSlotMouseDown }
procedure TfShip2.EquipmentSlotMouseDown(Sender: TObjectGI; KeyState: Cardinal; Point: TPoint);
var
  ItemType: TItemType;
  Slot, Quantity: Integer;
  Item: TEquipment;
  Text: WideString;
  ActionResult: Integer;
begin
  ItemType := SlotToTip(Sender.ControlName);
  Slot := ExtractDigitsToIntW(Sender.ControlName);
  if (SelectedHoldKind = hold_empty) and (PlayerHoldShip.FindEquippedItemInSlot(ItemType,Slot) = nil) then Exit;
  if (GetPlayer.InHyperspace or (QueuedArcadeBattles.Count > 0)) and not Galaxy.IsArcadeEquipmentChangeEnabled then
  begin
    SoundManager.PlaySound('Sound.NoMoney');
    ShowMessageBoxGI(Self,LocalizedColorText('FormShip.NoEquipChangeInHyper'),messagebox_ok);
    Exit;
  end;
  Galaxy.CheckIntegrityChecksum1(438);
  if SelectedHoldKind = hold_empty then
  begin
    Item := PlayerHoldShip.FindEquippedItemInSlot(ItemType,Slot);
    if Item <> nil then
    begin
      if (PlayerHoldShip is TRuins) and ((Item is TEngine) or (Item is TFuelTanks) or ((Item is TCargoHook) and (PlayerHoldShip.TypeId = station_dominion))) then
      begin
        SoundManager.PlaySound('Sound.NoMoney');
        ShowMessageBoxGI(Self,FormatText1(LocalizedColorText('FormShip.RuinMoveItemInvalid'),TextHighlightColorTag,'<Item>',RemoveTextTagsW(Item.GetDisplayName)),messagebox_cancel or messagebox_warning);
        Exit;
      end;
      if (PlayerHoldShip is TTranclucator) and ((Item is TEngine) or (Item is TFuelTanks)) then
      begin
        SoundManager.PlaySound('Sound.NoMoney');
        ShowMessageBoxGI(Self,FormatText1(LocalizedColorText('FormShip.TrancMoveItemInvalid'),TextHighlightColorTag,'<Item>',RemoveTextTagsW(Item.GetDisplayName)),messagebox_cancel or messagebox_warning);
        Exit;
      end;
      if Item.EquippedFlag <> 0 then PlayerHoldShip.UnequipItem(Item);
      PlayerHoldShip.Inventory.Delete(PlayerHoldShip.Inventory.IndexOf(Item));
      PlayerHoldShip.RebuildEquipmentCache;
      PlayerHoldShip.RefreshDerivedStats(True);
      SelectedHoldKind := hold_equipment;
      SelectedHoldOrigin := 0;
      SelectedHoldSlot := -(Slot + 1);
      SelectedHoldUsesDisplayOrder := False;
      SelectedHoldItem := Item;
      if Item is TWeapon then (Item as TWeapon).Target := nil;
      UpdateActionCursor(True);
      Galaxy.PrimeIntegrityChecksum1(439);
      SoundManager.PlaySound('Sound.SlotGet');
    end;
  end
  else
  begin
    if (SelectedHoldKind = hold_equipment) and (SelectedHoldItem.ItemType = item_micro_module) and
      (PlayerHoldShip.FindEquippedItemInSlot(ItemType,Slot) <> nil) and (PlayerHoldShip.FindEquippedItemInSlot(ItemType,Slot).MicroModuleIndex = 0) and
      (SelectedHoldItem as TMicroModule).CanInstallOn(PlayerHoldShip.FindEquippedItemInSlot(ItemType,Slot)) then
    begin
      Item := PlayerHoldShip.FindEquippedItemInSlot(ItemType,Slot);
      Text := FormatText2(LocalizedText('MicroModuls.AddToItem'),TextHighlightColorTag,'<ModuleName>',(SelectedHoldItem as TMicroModule).GetPlainName,'<ItemName>',RemoveTextTagsW(Item.GetDisplayName));
      if ShowMessageBoxGI(Self,Text,messagebox_ok or messagebox_cancel or messagebox_question) = messagebox_result_ok then
      begin
        PlayerHoldShip.ScriptItemsAct(event_player_use_micromodule,Item,SelectedHoldItem,0);
        ApplyMicroModule((SelectedHoldItem as TMicroModule).MicroModuleIndex - 1,Item);
        SelectedHoldItem.Free;
        SelectedHoldKind := hold_empty;
        SelectedHoldItem := nil;
        PlayerHoldShip.RefreshDerivedStats(True);
        UpdateActionCursor(True);
        Galaxy.PrimeIntegrityChecksum1(440);
      end;
    end
    else if (SelectedHoldKind = hold_equipment) and (SelectedHoldItem.ItemType = item_fuel_container) and ((SelectedHoldItem as TCistern).Fuel > 0) and
      (ItemType = item_fuel_tanks) and (PlayerHoldShip.FindEquippedItemInSlot(ItemType,Slot) <> nil) and
      ((PlayerHoldShip.FindEquippedItemInSlot(ItemType,Slot) as TFuelTanks).Fuel < (PlayerHoldShip.FindEquippedItemInSlot(ItemType,Slot) as TFuelTanks).Capacity) then
    begin
      Item := PlayerHoldShip.FindEquippedItemInSlot(ItemType,Slot);
      Text := LocalizedColorText('Items.Cistern.ToFuelTanks');
      if ShowMessageBoxGI(Self,Text,messagebox_ok or messagebox_cancel or messagebox_question) = messagebox_result_ok then
      begin
        Quantity := Min((SelectedHoldItem as TCistern).Fuel,(Item as TFuelTanks).Capacity - (Item as TFuelTanks).Fuel);
        Dec((SelectedHoldItem as TCistern).Fuel,Quantity);
        Inc((Item as TFuelTanks).Fuel,Quantity);
        PlayerHoldShip.RefreshDerivedStats(True);
        UpdateActionCursor(True);
        Galaxy.PrimeIntegrityChecksum1(441);
      end;
    end
    else if (SelectedHoldKind = hold_equipment) and IsCompatibleSlot(ItemType,SelectedHoldItem.ItemType) then
    begin
      Item := PlayerHoldShip.FindEquippedItemInSlot(ItemType,Slot);
      if (Item <> nil) and (Item.EquippedFlag <> 0) then PlayerHoldShip.UnequipItem(Item);
      PlayerHoldShip.Inventory.Add(SelectedHoldItem);
      (SelectedHoldItem as TEquipment).AssignedSlotData := ((SelectedHoldItem as TEquipment).AssignedSlotData and equipment_secondary_fire) or Slot;
      (SelectedHoldItem as TEquipment).Equip;
      if SelectedHoldItem is TWeapon then (SelectedHoldItem as TWeapon).Target := nil;
      SoundManager.PlaySound('Sound.SlotPut');
      if PlayerHoldShip is TTranclucator then
        if (SelectedHoldItem is TWeapon) and (TWeapon(SelectedHoldItem).GetWeaponInfo.ShotType in [shot_torpedo..shot_rocket]) and (PlayerHoldShip.GetRadar = nil) then
          ShowMessageBoxGI(Self,LocalizedColorText('FormShip.TrancMissileWarning'),messagebox_ok or messagebox_warning);
      SelectedHoldKind := hold_empty;
      SelectedHoldItem := nil;
      if Item <> nil then
      begin
        PlayerHoldShip.Inventory.Delete(PlayerHoldShip.Inventory.IndexOf(Item));
        SelectedHoldKind := hold_equipment;
        SelectedHoldOrigin := 0;
        SelectedHoldSlot := -(Slot + 1);
        SelectedHoldUsesDisplayOrder := False;
        SelectedHoldItem := Item;
      end;
      UpdateActionCursor(True);
      Galaxy.PrimeIntegrityChecksum1(442);
    end
    else if (SelectedHoldKind in [hold_goods]) and (PlayerHoldShip.FindEquippedItemInSlot(ItemType,Slot) <> nil) then
    begin
      Item := PlayerHoldShip.FindEquippedItemInSlot(ItemType,Slot);
      ActionResult := 0;
      if Item.ScriptItem <> nil then ActionResult := TScriptItem(Item.ScriptItem).RunActionCode(event_goods_used_on,PlayerHoldShip,TObject(SelectedGoodsIndex),TObject(SelectedGoodsQuantity),0);
      if ActionResult <> 0 then
      begin
        Quantity := Abs(ActionResult);
        if Quantity < SelectedGoodsQuantity then
        begin
          Dec(SelectedGoodsCost,Round(Quantity / SelectedGoodsQuantity * SelectedGoodsCost));
          Dec(SelectedGoodsQuantity,Quantity);
        end
        else
        begin
          SelectedHoldKind := hold_empty;
          SelectedGoodsQuantity := 0;
          SelectedGoodsCost := 0;
        end;
      end;
      PlayerHoldShip.RefreshDerivedStats(True);
      UpdateActionCursor(True);
      Galaxy.PrimeIntegrityChecksum1(440);
      if ActionResult < 0 then CloseClicked(nil);
    end
    else if (SelectedHoldKind in [hold_equipment,hold_artefact]) and (PlayerHoldShip.FindEquippedItemInSlot(ItemType,Slot) <> nil) then
    begin
      Item := PlayerHoldShip.FindEquippedItemInSlot(ItemType,Slot);
      ActionResult := 0;
      if SelectedHoldItem.ScriptItem <> nil then ActionResult := TScriptItem(SelectedHoldItem.ScriptItem).RunActionCode(event_use_on_item,PlayerHoldShip,Item,nil,ActionResult);
      if SelectedHoldItem is TEquipmentWithActCode then ActionResult := RunItemConfigActionCode(SelectedHoldItem, event_use_on_item,PlayerHoldShip,Item,nil,ActionResult);
      if Item.ScriptItem <> nil then ActionResult := TScriptItem(Item.ScriptItem).RunActionCode(event_item_used_on,PlayerHoldShip,SelectedHoldItem,nil,ActionResult);
      if Item is TEquipmentWithActCode then ActionResult := RunItemConfigActionCode(Item, event_item_used_on,PlayerHoldShip,SelectedHoldItem,nil,ActionResult);
      if ActionResult in [1,3] then
      begin
        SelectedHoldItem.Free;
        SelectedHoldKind := hold_empty;
        SelectedHoldItem := nil;
      end;
      PlayerHoldShip.RefreshDerivedStats(True);
      UpdateActionCursor(True);
      Galaxy.PrimeIntegrityChecksum1(440);
      if ActionResult = 3 then CloseClicked(nil);
    end;
  end;
  if PlayerHoldShip.InHyperspace or (QueuedArcadeBattles.Count > 0) then RefreshShipView
  else if not RemoteHoldVisible then
  begin
    ShipStateChanged := True;
    ReopenRequested := True;
    PlayTransitionSounds := False;
    CloseClicked(nil);
  end;
end;
{ @end $69E2CC }

{ @routine $69EF9C TfShip2_ArtefactSlotMouseDown }
procedure TfShip2.ArtefactSlotMouseDown(Sender: TObjectGI; KeyState: Cardinal; Point: TPoint);
var
  Slot: Integer;
  Equipment: TEquipment;
  Item: TArtefact;
begin
  Slot := ExtractDigitsToIntW(Sender.ControlName);
  Galaxy.CheckIntegrityChecksum1(443);
  if SelectedHoldKind = hold_empty then
  begin
    Equipment := PlayerHoldShip.FindEquippedItemInSlot(item_custom_artefact,Slot);
    if Equipment <> nil then
    begin
      Item := Equipment as TArtefact;
      Item.Unequip;
      PlayerHoldShip.Artefacts.Delete(PlayerHoldShip.Artefacts.IndexOf(Item));
      PlayerHoldShip.RefreshDerivedStats(True);
      SelectedHoldKind := hold_artefact;
      SelectedHoldOrigin := 0;
      SelectedHoldSlot := -(Slot + 1);
      SelectedHoldUsesDisplayOrder := False;
      SelectedHoldItem := Item;
      Galaxy.PrimeIntegrityChecksum1(444);
      UpdateActionCursor(True);
      SoundManager.PlaySound('Sound.SlotGet');
    end;
  end
  else if SelectedHoldKind = hold_artefact then
  begin
    Equipment := PlayerHoldShip.FindEquippedItemInSlot(item_custom_artefact,Slot);
    if (Equipment <> nil) and (Equipment.EquippedFlag <> 0) then Equipment.Unequip;
    PlayerHoldShip.Artefacts.Add(SelectedHoldItem);
    (SelectedHoldItem as TEquipment).AssignedSlotData := Slot;
    (SelectedHoldItem as TEquipment).EquippedFlag := 0;
    (SelectedHoldItem as TEquipment).Equip;
    SelectedHoldKind := hold_empty;
    SelectedHoldItem := nil;
    SoundManager.PlaySound('Sound.SlotPut');
    if Equipment <> nil then
    begin
      PlayerHoldShip.Artefacts.Delete(PlayerHoldShip.Artefacts.IndexOf(Equipment));
      SelectedHoldKind := hold_artefact;
      SelectedHoldOrigin := 0;
      SelectedHoldSlot := -(Slot + 1);
      SelectedHoldUsesDisplayOrder := False;
      SelectedHoldItem := Equipment;
    end;
    Galaxy.PrimeIntegrityChecksum1(444);
    UpdateActionCursor(True);
  end;
  if PlayerHoldShip.InHyperspace or (QueuedArcadeBattles.Count > 0) then
  begin
    RefreshShipView;
    Galaxy.PrimeIntegrityChecksum1(445);
  end
  else if not RemoteHoldVisible then
  begin
    ShipStateChanged := True;
    ReopenRequested := True;
    PlayTransitionSounds := False;
    CloseClicked(nil);
  end;
end;
{ @end $69EF9C }

{ @routine $69F240 TfShip2_UseOnArtefactSlot }
procedure TfShip2.UseOnArtefactSlot(Sender: TObjectGI; KeyState: Cardinal; Point: TPoint);
var
  Slot, Quantity: Integer;
  Item: TItem;
  ActionResult: Integer;
begin
  Slot := ExtractDigitsToIntW(Sender.ControlName);
  Galaxy.CheckIntegrityChecksum1(443);
  Item := PlayerHoldShip.FindEquippedItemInSlot(item_custom_artefact,Slot);
  if Item = nil then Exit;
  if SelectedHoldKind in [hold_goods] then
  begin
    if Item.ScriptItem <> nil then
      ActionResult := TScriptItem(Item.ScriptItem).RunActionCode(event_goods_used_on,PlayerHoldShip,TObject(SelectedGoodsIndex),TObject(SelectedGoodsQuantity),0)
    else ActionResult := RunItemConfigActionCode(Item, event_goods_used_on,PlayerHoldShip,TObject(SelectedGoodsIndex),TObject(SelectedGoodsQuantity),0);
    if ActionResult <> 0 then
    begin
      Quantity := Abs(ActionResult);
      if Quantity < SelectedGoodsQuantity then
      begin
        Dec(SelectedGoodsCost,Round(Quantity / SelectedGoodsQuantity * SelectedGoodsCost));
        Dec(SelectedGoodsQuantity,Quantity);
      end
      else
      begin
        SelectedHoldKind := hold_empty;
        SelectedGoodsQuantity := 0;
        SelectedGoodsCost := 0;
      end;
    end;
    PlayerHoldShip.RefreshDerivedStats(True);
    UpdateActionCursor(True);
    Galaxy.PrimeIntegrityChecksum1(440);
    if ActionResult < 0 then CloseClicked(nil);
  end
  else if SelectedHoldKind in [hold_equipment,hold_artefact] then
  begin
    ActionResult := 0;
    if SelectedHoldItem.ScriptItem <> nil then
      ActionResult := TScriptItem(SelectedHoldItem.ScriptItem).RunActionCode(event_use_on_item,PlayerHoldShip,Item,nil,ActionResult);
    if SelectedHoldItem is TEquipmentWithActCode then
      ActionResult := RunItemConfigActionCode(SelectedHoldItem, event_use_on_item,PlayerHoldShip,Item,nil,ActionResult);
    if Item.ScriptItem <> nil then
      ActionResult := TScriptItem(Item.ScriptItem).RunActionCode(event_item_used_on,PlayerHoldShip,SelectedHoldItem,nil,ActionResult);
    ActionResult := RunItemConfigActionCode(Item, event_item_used_on,PlayerHoldShip,SelectedHoldItem,nil,ActionResult);
    if ActionResult in [1,3] then
    begin
      SelectedHoldItem.Free;
      SelectedHoldKind := hold_empty;
      SelectedHoldItem := nil;
    end;
    PlayerHoldShip.RefreshDerivedStats(True);
    UpdateActionCursor(True);
    Galaxy.PrimeIntegrityChecksum1(440);
    if ActionResult = 3 then CloseClicked(nil);
  end
  else Exit;
  if PlayerHoldShip.InHyperspace or (QueuedArcadeBattles.Count > 0) then
  begin
    RefreshShipView;
    Galaxy.PrimeIntegrityChecksum1(445);
  end
  else if not RemoteHoldVisible then
  begin
    ShipStateChanged := True;
    ReopenRequested := True;
    PlayTransitionSounds := False;
    CloseClicked(nil);
  end;
end;
{ @end $69F240 }

{ @routine $69F568 TfShip2_RemoteHoldItemMouseDown }
procedure TfShip2.RemoteHoldItemMouseDown(Sender: TObjectGI; KeyState: Cardinal; Point: TPoint);
label
  TransferEquipment;
var
  Index, J, Count, Missing, DialogCount, Available: Integer;
  Text: WideString;
  Equipment: TEquipment;
  Entry, Swap: TPlayerHoldUnit;
  Stack: TCountableItem;
  ReservedCisternFrom, ReservedCisternTo: TCistern;
  FuelFrom, FuelTo: TFuelTanks;
  Expanded, NeedsRefresh: Boolean;
  ActionResult: Integer;
  // @nested $69F4CC RefreshAfterTransfer
  procedure RefreshAfterTransfer; // @addr $69F4CC @calls "0x0069F6E8,0x0069FC51,0x006A0261,0x006A0CDC,0x006A10A4,0x006A10AD" Captures Self and NeedsRefresh.
  begin
    Galaxy.PrimeIntegrityChecksum1(445);
    if PlayerHoldShip.InHyperspace or (QueuedArcadeBattles.Count > 0) or
      (RemoteHoldVisible and NeedsRefresh) then RefreshShipView
    else if not RemoteHoldVisible then
    begin
      ShipStateChanged := True;
      ReopenRequested := True;
      PlayTransitionSounds := False;
      CloseClicked(nil);
    end;
  end;
begin
  Index := ExtractDigitsToIntW(Sender.ControlName);
  Expanded := Sender is TImageGI;
  if (SelectedHoldKind = hold_equipment) and (SelectedHoldItem.ItemType = item_hull) then
  begin
    if not RemoteHoldVisible then
      ShowMessageBoxGI(Self,LocalizedText('FormShip.HullInHoldError'),messagebox_cancel or messagebox_warning);
    Exit;
  end;
  if not Expanded then
  begin
    Inc(Index,HoldFirstIndex);
    if (Index < 0) or (PlayerHoldEntries.Count <= Index) then Entry := nil else Entry := PlayerHoldEntries[Index];
  end
  else
  begin
    Inc(Index,RemoteHoldFirstOrder);
    J := FindPlayerHoldIndexByOrder(Index);
    if J < 0 then Entry := nil else Entry := PlayerHoldEntries[J];
  end;
  if (SelectedHoldKind = hold_empty) and (Entry = nil) then Exit;
  NeedsRefresh := False;
  Galaxy.CheckIntegrityChecksum1(446);
  if SelectedHoldKind = hold_empty then
  begin
    if Entry <> nil then
    begin
      TakeHoldEntry(Entry,Index,Expanded);
      NeedsRefresh := True;
      PlayerHoldShip.RefreshDerivedStats(True);
      UpdateActionCursor(True);
      SoundManager.PlaySound('Sound.SlotGet');
    end;
    RefreshAfterTransfer;
    Exit;
  end;
  if SelectedHoldKind = hold_goods then
  begin
    Count := SelectedGoodsQuantity;
    if not RemoteHoldVisible then
    begin
      Available := Max(0,PlayerHoldShip.CargoFreeSpace);
      DialogCount := Min(Count,Available);
      if (SelectedHoldOrigin = 1) and (not Expanded or (Entry = nil)) and (Count > 1) then
      begin
        if Count > 1 then
          if ShowCountDialog(Self,'GI,' + GetItemTypeBitmapPath(TItemType(SelectedGoodsIndex)),
            FormatText1(LocalizedText('FormShip.FromStorageItem'),DialogHighlightColorTag,'<Name>',LowerCaseWideString(GetStackableItemTypeName(TItemType(SelectedGoodsIndex)))),
            0,Count,Count,0,Available,0,DialogCount) <> 1 then
          begin
            Galaxy.PrimeIntegrityChecksum1(459);
            Exit;
          end;
        Count := DialogCount;
      end;
    end;
    if (Count < 1) or (SelectedGoodsQuantity < Count) then
    begin
      Galaxy.PrimeIntegrityChecksum1(460);
      Exit;
    end;
    if (Entry <> nil) and (Entry.Kind in [hold_equipment,hold_artefact]) then
    begin
      if Entry.Item.ScriptItem <> nil then
        ActionResult := TScriptItem(Entry.Item.ScriptItem).RunActionCode(event_goods_used_on,PlayerHoldShip,TObject(SelectedGoodsIndex),TObject(Count),0)
      else ActionResult := RunItemConfigActionCode(Entry.Item, event_goods_used_on,PlayerHoldShip,TObject(SelectedGoodsIndex),TObject(Count),0);
      if ActionResult <> 0 then
      begin
        Count := Min(Count,Abs(ActionResult));
        if Count < SelectedGoodsQuantity then
        begin
          Dec(SelectedGoodsCost,Round(Count / SelectedGoodsQuantity * SelectedGoodsCost));
          Dec(SelectedGoodsQuantity,Count);
        end
        else
        begin
          SelectedHoldKind := hold_empty;
          SelectedGoodsQuantity := 0;
          SelectedGoodsCost := 0;
        end;
        PlayerHoldShip.RefreshDerivedStats(True);
        UpdateActionCursor(True);
        Galaxy.PrimeIntegrityChecksum1(4440);
        if ActionResult < 0 then CloseClicked(nil);
        Exit;
      end;
    end;
    Inc(PlayerHoldShip.CargoGoods[SelectedGoodsIndex].Count,Count);
    Inc(PlayerHoldShip.CargoGoods[SelectedGoodsIndex].TotalCost,Round(Count / SelectedGoodsQuantity * SelectedGoodsCost));
    SoundManager.PlaySound('Sound.SlotPut');
    if not Expanded then
    begin
      if Entry = nil then
      begin
        Missing := Index - PlayerHoldEntries.Count + 1;
        for J := 0 to Missing - 1 do
        begin
          Entry := TPlayerHoldUnit.Create;
          PlayerHoldEntries.Add(Entry);
          Entry.Kind := hold_empty;
        end;
        Entry := PlayerHoldEntries[PlayerHoldEntries.Count - 1];
      end
      else
      begin
        if Entry.Kind <> hold_empty then
        begin
          Entry := TPlayerHoldUnit.Create;
          PlayerHoldEntries.Insert(Index,Entry);
          Entry.Kind := hold_empty;
        end;
      end;
      Entry.DisplayOrder := FindFreePlayerHoldOrder;
      Entry.Kind := hold_goods;
      Entry.GoodsIndex := SelectedGoodsIndex;
      Dec(SelectedGoodsCost,Round(Count / SelectedGoodsQuantity * SelectedGoodsCost));
      Dec(SelectedGoodsQuantity,Count);
      RemoveEmptyPlayerHoldSlot(PlayerHoldEntries.IndexOf(Entry) + 1);
      if SelectedGoodsQuantity <= 0 then SelectedHoldKind := hold_empty else ReturnSelectedHoldEntry;
    end
    else
    begin
      Swap := nil;
      if Entry = nil then
      begin
        Entry := TPlayerHoldUnit.Create;
        PlayerHoldEntries.Add(Entry);
      end
      else
      begin
        if Entry.Kind <> hold_empty then
        begin
          Swap := Entry;
          Entry := TPlayerHoldUnit.Create;
          PlayerHoldEntries.Add(Entry);
        end;
      end;
      Entry.DisplayOrder := Index;
      Entry.Kind := hold_goods;
      Entry.GoodsIndex := SelectedGoodsIndex;
      Dec(SelectedGoodsCost,Round(Count / SelectedGoodsQuantity * SelectedGoodsCost));
      Dec(SelectedGoodsQuantity,Count);
      if Swap <> nil then
      begin
        if SelectedGoodsQuantity > 0 then RaiseWideMessage('move goods');
        TakeHoldEntry(Swap,Index,Expanded);
      end
      else if SelectedGoodsQuantity <= 0 then
      begin
        SelectedHoldKind := hold_empty;
        SelectedHoldItem := nil;
      end
      else ReturnSelectedHoldEntry;
      RestorePlayerHoldDisplayOrder;
    end;
    for J := PlayerHoldEntries.Count - 1 downto 0 do
    begin
      Swap := PlayerHoldEntries[J];
      if (Swap.Kind = hold_goods) and (SelectedGoodsIndex = Swap.GoodsIndex) and (Entry <> Swap) then
      begin
        if not Expanded then
        begin
          Swap.Item := nil;
          Swap.Kind := hold_empty;
        end
        else
        begin
          PlayerHoldEntries.Delete(J);
          Swap.Free;
        end;
      end;
    end;
    PlayerHoldShip.RefreshDerivedStats(True);
    UpdateActionCursor(True);
    RefreshAfterTransfer;
    Exit;
  end;
  if (SelectedHoldKind = hold_equipment) and (SelectedHoldItem is TCountableItem) then
  begin
    Count := TCountableItem(SelectedHoldItem).StackCount;
    if not RemoteHoldVisible then
    begin
      Available := Max(0,PlayerHoldShip.CargoFreeSpace);
      DialogCount := Min(Count,Available);
      if (SelectedHoldOrigin = 1) and (not Expanded or (Entry = nil) or TCountableItem(SelectedHoldItem).CanMerge(Entry.Item)) then
      begin
        if Count > 1 then
          if ShowCountDialog(Self,'GI,' + GetShopItemIconName(SelectedHoldItem) + 's',
            FormatText1(LocalizedText('FormShip.FromStorageItem'),DialogHighlightColorTag,'<Name>',LowerCaseWideString(GetStackableItemName(SelectedHoldItem))),
            0,Count,Count,0,Available,0,DialogCount) <> 1 then Exit;
        Count := DialogCount;
      end;
    end;
    if not ((TCountableItem(SelectedHoldItem).StackCount <> Count) or
      ((Entry <> nil) and TCountableItem(SelectedHoldItem).CanMerge(Entry.Item))) then goto TransferEquipment;
    if not RemoteHoldVisible and (SelectedHoldOrigin = 0) and (Entry <> nil) and (Entry.Item <> nil) and
      (Entry.Kind in [hold_equipment,hold_artefact]) and not TCountableItem(SelectedHoldItem).CanMerge(Entry.Item) then
    begin
      ActionResult := 0;
      if SelectedHoldItem.ScriptItem <> nil then
        ActionResult := TScriptItem(SelectedHoldItem.ScriptItem).RunActionCode(event_use_on_item,PlayerHoldShip,Entry.Item,nil,ActionResult);
      if Entry.Item.ScriptItem <> nil then
        ActionResult := TScriptItem(Entry.Item.ScriptItem).RunActionCode(event_item_used_on,PlayerHoldShip,SelectedHoldItem,nil,ActionResult);
      if Entry.Item is TEquipmentWithActCode then
        ActionResult := RunItemConfigActionCode(Entry.Item, event_item_used_on,PlayerHoldShip,SelectedHoldItem,nil,ActionResult);
      if ActionResult in [1,3] then
      begin
        SelectedHoldItem.Free;
        SelectedHoldKind := hold_empty;
        SelectedHoldItem := nil;
      end;
      if ActionResult in [1..3] then
      begin
        PlayerHoldShip.RefreshDerivedStats(True);
        Galaxy.PrimeIntegrityChecksum1(461);
        UpdateActionCursor(True);
        RefreshShipView;
        if ActionResult = 3 then CloseClicked(nil);
        Exit;
      end;
      Count := TCountableItem(SelectedHoldItem).StackCount;
    end;
    if (Count < 1) or (TCountableItem(SelectedHoldItem).StackCount < Count) then Exit;
    if Count < TCountableItem(SelectedHoldItem).StackCount then
    begin
      Stack := TCountableItem(SelectedHoldItem).Split(Count);
      if (Entry <> nil) and (Entry.Item <> nil) and Stack.CanMerge(Entry.Item) then
      begin
        TCountableItem(Entry.Item).Merge(Stack);
        Stack.Free;
        ReturnSelectedHoldEntry;
        Exit;
      end;
      PlayerHoldShip.Inventory.Add(Stack);
    end
    else
    begin
      Stack := TCountableItem(SelectedHoldItem);
      SelectedHoldKind := hold_empty;
      SelectedHoldItem := nil;
      if (Entry <> nil) and (Entry.Item <> nil) and Stack.CanMerge(Entry.Item) then
      begin
        TCountableItem(Entry.Item).Merge(Stack);
        Stack.Free;
        SelectedHoldItem := nil;
        SelectedHoldKind := hold_empty;
        Exit;
      end;
      PlayerHoldShip.Inventory.Add(Stack);
    end;
    SoundManager.PlaySound('Sound.SlotPut');
    if not Expanded then
    begin
      if Entry = nil then
      begin
        Missing := Index - PlayerHoldEntries.Count + 1;
        for J := 0 to Missing - 1 do
        begin
          Entry := TPlayerHoldUnit.Create;
          PlayerHoldEntries.Add(Entry);
          Entry.Kind := hold_empty;
        end;
        Entry := PlayerHoldEntries[PlayerHoldEntries.Count - 1];
      end
      else
      begin
        if Entry.Kind <> hold_empty then
        begin
          Entry := TPlayerHoldUnit.Create;
          PlayerHoldEntries.Insert(Index,Entry);
          Entry.Kind := hold_empty;
        end;
      end;
      Entry.DisplayOrder := FindFreePlayerHoldOrder;
      Entry.Kind := hold_equipment;
      Entry.ItemId := Stack.Id;
      Entry.Item := Stack;
      RemoveEmptyPlayerHoldSlot(PlayerHoldEntries.IndexOf(Entry) + 1);
      if SelectedHoldItem <> nil then ReturnSelectedHoldEntry;
    end
    else
    begin
      Swap := nil;
      if Entry = nil then
      begin
        Entry := TPlayerHoldUnit.Create;
        PlayerHoldEntries.Add(Entry);
      end
      else
      begin
        if Entry.Kind <> hold_empty then
        begin
          Swap := Entry;
          Entry := TPlayerHoldUnit.Create;
          PlayerHoldEntries.Add(Entry);
        end;
      end;
      Entry.DisplayOrder := Index;
      Entry.Kind := hold_equipment;
      Entry.ItemId := Stack.Id;
      Entry.Item := Stack;
      if Swap <> nil then
      begin
        if TCountableItem(SelectedHoldItem).StackCount > 0 then RaiseWideMessage('move protoplasm');
        TakeHoldEntry(Swap,Index,Expanded);
      end
      else if SelectedHoldItem <> nil then ReturnSelectedHoldEntry;
      RestorePlayerHoldDisplayOrder;
    end;
    for J := 0 to PlayerHoldEntries.Count - 1 do
    begin
      Swap := PlayerHoldEntries[J];
      if (Swap.Kind = hold_equipment) and (Entry.Item as TCountableItem).Merge(Swap.Item) then
      begin
        PlayerHoldShip.Inventory.Delete(PlayerHoldShip.Inventory.IndexOf(Swap.Item));
        Swap.Item.Free;
        Swap.Item := nil;
        Swap.Kind := hold_empty;
      end;
    end;
    PlayerHoldShip.RefreshDerivedStats(True);
    UpdateActionCursor(True);
    RefreshAfterTransfer;
    Exit;
  end;
TransferEquipment:
  if SelectedHoldKind = hold_equipment then
  begin
    if not RemoteHoldVisible then
    begin
      if (SelectedHoldItem.ItemType = item_fuel_container) and (Entry <> nil) and (Entry.Kind = hold_equipment) and (Entry.Item.ItemType = item_fuel_container) and
        ((SelectedHoldItem as TCistern).Fuel > 0) and ((Entry.Item as TCistern).Fuel < (Entry.Item as TCistern).Capacity) then
      begin
        Text := LocalizedColorText('Items.Cistern.Merge');
        if ShowMessageBoxGI(Self,Text,messagebox_ok or messagebox_cancel or messagebox_question) = messagebox_result_ok then
        begin
          Count := Min((SelectedHoldItem as TCistern).Fuel,(Entry.Item as TCistern).Capacity - (Entry.Item as TCistern).Fuel);
          Dec((SelectedHoldItem as TCistern).Fuel,Count);
          Inc((Entry.Item as TCistern).Fuel,Count);
          PlayerHoldShip.RefreshDerivedStats(True);
          Galaxy.PrimeIntegrityChecksum1(454);
          UpdateActionCursor(True);
          RefreshShipView;
          Exit;
        end;
      end;
      if (SelectedHoldItem.ItemType = item_fuel_tanks) and (Entry <> nil) and (Entry.Kind = hold_equipment) and (Entry.Item.ItemType = item_fuel_tanks) then
      begin
        FuelFrom := SelectedHoldItem as TFuelTanks;
        FuelTo := Entry.Item as TFuelTanks;
        if (FuelFrom.Fuel > 0) and (FuelTo.Fuel < FuelTo.Capacity) then
        begin
          Text := LocalizedColorText('Items.Cistern.Merge');
          if ShowMessageBoxGI(Self,Text,messagebox_ok or messagebox_cancel or messagebox_question) = messagebox_result_ok then
          begin
            Count := Min(FuelFrom.Fuel,FuelTo.Capacity - FuelTo.Fuel);
            Dec(FuelFrom.Fuel,Count);
            Inc(FuelTo.Fuel,Count);
            PlayerHoldShip.RefreshDerivedStats(True);
            Galaxy.PrimeIntegrityChecksum1(455);
            UpdateActionCursor(True);
            RefreshShipView;
            Exit;
          end;
        end;
      end;
      if (SelectedHoldItem.ItemType = item_fuel_container) and (Entry <> nil) and (Entry.Kind = hold_equipment) and (Entry.Item.ItemType = item_fuel_tanks) and
        ((SelectedHoldItem as TCistern).Fuel > 0) and ((Entry.Item as TFuelTanks).Fuel < (Entry.Item as TFuelTanks).Capacity) then
      begin
        Text := LocalizedColorText('Items.Cistern.ToFuelTanks');
        if ShowMessageBoxGI(Self,Text,messagebox_ok or messagebox_cancel or messagebox_question) = messagebox_result_ok then
        begin
          Count := Min((SelectedHoldItem as TCistern).Fuel,(Entry.Item as TFuelTanks).Capacity - (Entry.Item as TFuelTanks).Fuel);
          Dec((SelectedHoldItem as TCistern).Fuel,Count);
          Inc((Entry.Item as TFuelTanks).Fuel,Count);
          PlayerHoldShip.RefreshDerivedStats(True);
          Galaxy.PrimeIntegrityChecksum1(456);
          UpdateActionCursor(True);
          RefreshShipView;
          Exit;
        end;
      end;
      if (SelectedHoldItem.ItemType = item_fuel_tanks) and (Entry <> nil) and (Entry.Kind = hold_equipment) and (Entry.Item.ItemType = item_fuel_container) and
        ((SelectedHoldItem as TFuelTanks).Fuel > 0) and ((Entry.Item as TCistern).Fuel < (Entry.Item as TCistern).Capacity) then
      begin
        Text := LocalizedColorText('Items.Cistern.FromFuelTanks');
        if ShowMessageBoxGI(Self,Text,messagebox_ok or messagebox_cancel or messagebox_question) = messagebox_result_ok then
        begin
          Count := Min((SelectedHoldItem as TFuelTanks).Fuel,(Entry.Item as TCistern).Capacity - (Entry.Item as TCistern).Fuel);
          Dec((SelectedHoldItem as TFuelTanks).Fuel,Count);
          Inc((Entry.Item as TCistern).Fuel,Count);
          PlayerHoldShip.RefreshDerivedStats(True);
          Galaxy.PrimeIntegrityChecksum1(457);
          UpdateActionCursor(True);
          RefreshShipView;
          Exit;
        end;
      end;
      if (SelectedHoldItem.ItemType = item_micro_module) and (Entry <> nil) and (Entry.Kind = hold_equipment) and
        (TEquipment(Entry.Item).MicroModuleIndex = 0) and (SelectedHoldItem as TMicroModule).CanInstallOn(TEquipment(Entry.Item)) and
        not PlayerHoldShip.InHyperspace and (QueuedArcadeBattles.Count <= 0) then
      begin
        Text := FormatText2(LocalizedText('MicroModuls.AddToItem'),TextHighlightColorTag,'<ModuleName>',(SelectedHoldItem as TMicroModule).GetPlainName,'<ItemName>',RemoveTextTagsW(Entry.Item.GetDisplayName));
        if ShowMessageBoxGI(Self,Text,messagebox_ok or messagebox_cancel or messagebox_question) = messagebox_result_ok then
        begin
          Equipment := TEquipment(Entry.Item);
          PlayerHoldShip.ScriptItemsAct(event_player_use_micromodule,Equipment,SelectedHoldItem,0);
          ApplyMicroModule((SelectedHoldItem as TMicroModule).MicroModuleIndex - 1,Equipment);
          SelectedHoldItem.Free;
          SelectedHoldKind := hold_empty;
          SelectedHoldItem := nil;
          PlayerHoldShip.RefreshDerivedStats(True);
          Galaxy.PrimeIntegrityChecksum1(458);
          UpdateActionCursor(True);
          RefreshShipView;
          Exit;
        end;
      end;
      if (Entry <> nil) and (Entry.Item <> nil) and (Entry.Kind in [hold_equipment,hold_artefact]) and
        not PlayerHoldShip.InHyperspace and (QueuedArcadeBattles.Count <= 0) then
      begin
        ActionResult := 0;
        if SelectedHoldItem.ScriptItem <> nil then
          ActionResult := TScriptItem(SelectedHoldItem.ScriptItem).RunActionCode(event_use_on_item,PlayerHoldShip,Entry.Item,nil,ActionResult);
        if SelectedHoldItem is TEquipmentWithActCode then
          ActionResult := RunItemConfigActionCode(SelectedHoldItem, event_use_on_item,PlayerHoldShip,Entry.Item,nil,ActionResult);
        if Entry.Item.ScriptItem <> nil then
          ActionResult := TScriptItem(Entry.Item.ScriptItem).RunActionCode(event_item_used_on,PlayerHoldShip,SelectedHoldItem,nil,ActionResult);
        if Entry.Item is TEquipmentWithActCode then
          ActionResult := RunItemConfigActionCode(Entry.Item, event_item_used_on,PlayerHoldShip,SelectedHoldItem,nil,ActionResult);
        if ActionResult in [1,3] then
        begin
          SelectedHoldItem.Free;
          SelectedHoldKind := hold_empty;
          SelectedHoldItem := nil;
        end;
        if ActionResult in [1..3] then
        begin
          PlayerHoldShip.RefreshDerivedStats(True);
          Galaxy.PrimeIntegrityChecksum1(449);
          UpdateActionCursor(True);
          RefreshShipView;
          if ActionResult = 3 then CloseClicked(nil);
          Exit;
        end;
      end;
    end;
    if SelectedHoldItem is TWeapon then (SelectedHoldItem as TWeapon).Target := nil;
    PlayerHoldShip.Inventory.Add(SelectedHoldItem);
    (SelectedHoldItem as TEquipment).EquippedFlag := 0;
    SoundManager.PlaySound('Sound.SlotPut');
    if not Expanded then
    begin
      if Entry = nil then
      begin
        Count := Index - PlayerHoldEntries.Count + 1;
        for J := 0 to Count - 1 do
        begin
          Entry := TPlayerHoldUnit.Create;
          PlayerHoldEntries.Add(Entry);
          Entry.Kind := hold_empty;
        end;
        Entry := PlayerHoldEntries[PlayerHoldEntries.Count - 1];
      end
      else
      begin
        if Entry.Kind <> hold_empty then
        begin
          Entry := TPlayerHoldUnit.Create;
          PlayerHoldEntries.Insert(Index,Entry);
          Entry.Kind := hold_empty;
        end;
      end;
      Entry.DisplayOrder := FindFreePlayerHoldOrder;
      Entry.Kind := hold_equipment;
      Entry.ItemId := SelectedHoldItem.Id;
      Entry.Item := SelectedHoldItem;
      RemoveEmptyPlayerHoldSlot(PlayerHoldEntries.IndexOf(Entry) + 1);
      SelectedHoldKind := hold_empty;
      SelectedHoldItem := nil;
    end
    else
    begin
      if (Entry <> nil) and (Entry.Item <> nil) and (Entry.Item.NoDropFlag > 0) then Entry := nil;
      Swap := nil;
      if Entry = nil then
      begin
        Entry := TPlayerHoldUnit.Create;
        PlayerHoldEntries.Add(Entry);
      end
      else
      begin
        if Entry.Kind <> hold_empty then
        begin
          Swap := Entry;
          Entry := TPlayerHoldUnit.Create;
          PlayerHoldEntries.Add(Entry);
        end;
      end;
      Entry.DisplayOrder := Index;
      Entry.Kind := hold_equipment;
      Entry.ItemId := SelectedHoldItem.Id;
      Entry.Item := SelectedHoldItem;
      if Swap <> nil then TakeHoldEntry(Swap,Index,Expanded)
      else
      begin
        SelectedHoldKind := hold_empty;
        SelectedHoldItem := nil;
      end;
      RestorePlayerHoldDisplayOrder;
    end;
    PlayerHoldShip.RefreshDerivedStats(True);
    UpdateActionCursor(True);
    RefreshAfterTransfer;
    Exit;
  end;
  if SelectedHoldKind = hold_artefact then
  begin
    if not RemoteHoldVisible and (Entry <> nil) and (Entry.Item <> nil) and (Entry.Kind in [hold_equipment,hold_artefact]) and
      not PlayerHoldShip.InHyperspace and (QueuedArcadeBattles.Count <= 0) then
    begin
      ActionResult := 0;
      if SelectedHoldItem.ScriptItem <> nil then
        ActionResult := TScriptItem(SelectedHoldItem.ScriptItem).RunActionCode(event_use_on_item,PlayerHoldShip,Entry.Item,nil,ActionResult);
      ActionResult := RunItemConfigActionCode(SelectedHoldItem, event_use_on_item,PlayerHoldShip,Entry.Item,nil,ActionResult);
      if Entry.Item.ScriptItem <> nil then
        ActionResult := TScriptItem(Entry.Item.ScriptItem).RunActionCode(event_item_used_on,PlayerHoldShip,SelectedHoldItem,nil,ActionResult);
      if Entry.Item is TEquipmentWithActCode then
        ActionResult := RunItemConfigActionCode(Entry.Item, event_item_used_on,PlayerHoldShip,SelectedHoldItem,nil,ActionResult);
      if ActionResult in [1,3] then
      begin
        SelectedHoldItem.Free;
        SelectedHoldKind := hold_empty;
        SelectedHoldItem := nil;
      end;
      if ActionResult in [1..3] then
      begin
        PlayerHoldShip.RefreshDerivedStats(True);
        Galaxy.PrimeIntegrityChecksum1(460);
        UpdateActionCursor(True);
        RefreshShipView;
        if ActionResult = 3 then CloseClicked(nil);
        Exit;
      end;
    end;
    PlayerHoldShip.Artefacts.Add(SelectedHoldItem);
    (SelectedHoldItem as TEquipment).EquippedFlag := 0;
    if SelectedHoldItem is TArtefactTranclucator then
      ((SelectedHoldItem as TArtefactTranclucator).Ship as TTranclucator).OwnerShip := GetPlayer;
    SoundManager.PlaySound('Sound.SlotPut');
    if not Expanded then
    begin
      if Entry = nil then
      begin
        Count := Index - PlayerHoldEntries.Count + 1;
        for J := 0 to Count - 1 do
        begin
          Entry := TPlayerHoldUnit.Create;
          PlayerHoldEntries.Add(Entry);
          Entry.Kind := hold_empty;
        end;
        Entry := PlayerHoldEntries[PlayerHoldEntries.Count - 1];
      end
      else
      begin
        if Entry.Kind <> hold_empty then
        begin
          Entry := TPlayerHoldUnit.Create;
          PlayerHoldEntries.Insert(Index,Entry);
          Entry.Kind := hold_empty;
        end;
      end;
      Entry.Kind := hold_artefact;
      Entry.ItemId := SelectedHoldItem.Id;
      Entry.Item := SelectedHoldItem;
      RemoveEmptyPlayerHoldSlot(PlayerHoldEntries.IndexOf(Entry) + 1);
      SelectedHoldKind := hold_empty;
      SelectedHoldItem := nil;
    end
    else
    begin
      if (Entry <> nil) and (Entry.Item <> nil) and (Entry.Item.NoDropFlag > 0) then Entry := nil;
      Swap := nil;
      if Entry = nil then
      begin
        Entry := TPlayerHoldUnit.Create;
        PlayerHoldEntries.Add(Entry);
      end
      else
      begin
        if Entry.Kind <> hold_empty then
        begin
          Swap := Entry;
          Entry := TPlayerHoldUnit.Create;
          PlayerHoldEntries.Add(Entry);
        end;
      end;
      Entry.DisplayOrder := Index;
      Entry.Kind := hold_artefact;
      Entry.ItemId := SelectedHoldItem.Id;
      Entry.Item := SelectedHoldItem;
      if Swap <> nil then TakeHoldEntry(Swap,Index,Expanded)
      else
      begin
        SelectedHoldKind := hold_empty;
        SelectedHoldItem := nil;
      end;
      RestorePlayerHoldDisplayOrder;
    end;
    PlayerHoldShip.RefreshDerivedStats(True);
    UpdateActionCursor(True);
    RefreshAfterTransfer;
    Exit;
  end;
  RefreshAfterTransfer;
end;
{ @end $69F568 }

{ @routine $6A1374 TfShip2_TakeHoldEntry }
procedure TfShip2.TakeHoldEntry(Entry: TPlayerHoldUnit; Slot: Integer; UsesDisplayOrder: Boolean);
begin
  if Entry.Kind = hold_equipment then
  begin
    SelectedHoldKind := hold_equipment;
    SelectedHoldOrigin := 0;
    SelectedHoldSlot := Slot;
    SelectedHoldUsesDisplayOrder := UsesDisplayOrder;
    SelectedHoldItem := Entry.Item;
    PlayerHoldShip.Inventory.Delete(PlayerHoldShip.Inventory.IndexOf(Entry.Item));
    Entry.Kind := hold_empty;
    Entry.Item := nil;
  end
  else if Entry.Kind = hold_goods then
  begin
    SelectedHoldKind := hold_goods;
    SelectedHoldOrigin := 0;
    SelectedHoldSlot := Slot;
    SelectedHoldUsesDisplayOrder := UsesDisplayOrder;
    SelectedGoodsIndex := Entry.GoodsIndex;
    SelectedGoodsQuantity := PlayerHoldShip.CargoGoods[TGoodsIndex(SelectedGoodsIndex)].Count;
    SelectedGoodsCost := PlayerHoldShip.CargoGoods[SelectedGoodsIndex].TotalCost;
    PlayerHoldShip.CargoGoods[SelectedGoodsIndex].Count := 0;
    PlayerHoldShip.CargoGoods[SelectedGoodsIndex].TotalCost := 0;
    Entry.Kind := hold_empty;
    Entry.Item := nil;
  end
  else if Entry.Kind = hold_artefact then
  begin
    SelectedHoldKind := hold_artefact;
    SelectedHoldOrigin := 0;
    SelectedHoldSlot := Slot;
    SelectedHoldUsesDisplayOrder := UsesDisplayOrder;
    SelectedHoldItem := Entry.Item;
    PlayerHoldShip.Artefacts.Delete(PlayerHoldShip.Artefacts.IndexOf(Entry.Item));
    Entry.Kind := hold_empty;
    Entry.Item := nil;
  end
  else SelectedHoldKind := hold_empty;
  Galaxy.PrimeIntegrityChecksum1(462);
end;
{ @end $6A1374 }

{ @routine $6A14F0 TfShip2_HullMouseDown }
procedure TfShip2.HullMouseDown(Sender: TObjectGI; KeyState: Cardinal; Point: TPoint);
var
  Text: WideString;
  OldHull: THull;
  ActionResult, Quantity: Integer;
begin
  if (SelectedHoldKind in [hold_equipment,hold_artefact]) and (SelectedHoldItem <> nil) and (SelectedHoldItem is THull) and (PlayerHoldShip.GetHull.NoDropFlag > 0) then Exit;
  Galaxy.CheckIntegrityChecksum1(463);
  if (SelectedHoldKind = hold_equipment) and (SelectedHoldItem.ItemType = item_micro_module) and (PlayerHoldShip.GetHull.MicroModuleIndex = 0) and
    (SelectedHoldItem as TMicroModule).CanInstallOn(PlayerHoldShip.GetHull) then
  begin
    Text := FormatText2(LocalizedText('MicroModuls.AddToItem'),TextHighlightColorTag,'<ModuleName>',(SelectedHoldItem as TMicroModule).GetPlainName,'<ItemName>',RemoveTextTagsW(PlayerHoldShip.GetHull.GetDisplayName));
    if ShowMessageBoxGI(Self,Text,messagebox_ok or messagebox_cancel or messagebox_question) = messagebox_result_ok then
    begin
      PlayerHoldShip.ScriptItemsAct(event_player_use_micromodule,PlayerHoldShip.GetHull,SelectedHoldItem,0);
      ApplyMicroModule((SelectedHoldItem as TMicroModule).MicroModuleIndex - 1,PlayerHoldShip.GetHull);
      SelectedHoldItem.Free;
      SelectedHoldKind := hold_empty;
      SelectedHoldItem := nil;
      PlayerHoldShip.RefreshDerivedStats(True);
      Galaxy.PrimeIntegrityChecksum1(464);
      UpdateActionCursor(True);
      RefreshShipView;
    end;
    Exit;
  end
  else if SelectedHoldKind in [hold_goods] then
  begin
    ActionResult := 0;
    if PlayerHoldShip.GetHull.ScriptItem <> nil then ActionResult := TScriptItem(PlayerHoldShip.GetHull.ScriptItem).RunActionCode(event_goods_used_on,PlayerHoldShip,TObject(SelectedGoodsIndex),TObject(SelectedGoodsQuantity),0);
    if ActionResult <> 0 then
    begin
      Quantity := Abs(ActionResult);
      if Quantity < SelectedGoodsQuantity then
      begin
        Dec(SelectedGoodsCost,Round(Quantity / SelectedGoodsQuantity * SelectedGoodsCost));
        Dec(SelectedGoodsQuantity,Quantity);
      end
      else
      begin
        SelectedHoldKind := hold_empty;
        SelectedGoodsQuantity := 0;
        SelectedGoodsCost := 0;
      end;
    end;
    PlayerHoldShip.RefreshDerivedStats(True);
    Galaxy.PrimeIntegrityChecksum1(440);
    UpdateActionCursor(True);
    RefreshShipView;
    if ActionResult < 0 then CloseClicked(nil);
    Exit;
  end
  else if (SelectedHoldKind in [hold_equipment,hold_artefact]) and (SelectedHoldItem <> nil) then
  begin
    ActionResult := 0;
    if SelectedHoldItem.ScriptItem <> nil then ActionResult := TScriptItem(SelectedHoldItem.ScriptItem).RunActionCode(event_use_on_item,PlayerHoldShip,PlayerHoldShip.GetHull,nil,ActionResult);
    if SelectedHoldItem is TEquipmentWithActCode then ActionResult := RunItemConfigActionCode(SelectedHoldItem, event_use_on_item,PlayerHoldShip,PlayerHoldShip.GetHull,nil,ActionResult);
    if PlayerHoldShip.GetHull.ScriptItem <> nil then ActionResult := TScriptItem(PlayerHoldShip.GetHull.ScriptItem).RunActionCode(event_item_used_on,PlayerHoldShip,SelectedHoldItem,nil,ActionResult);
    if ActionResult in [1,3] then
    begin
      SelectedHoldItem.Free;
      SelectedHoldKind := hold_empty;
      SelectedHoldItem := nil;
    end;
    if ActionResult in [1..3] then
    begin
      PlayerHoldShip.RefreshDerivedStats(True);
      Galaxy.PrimeIntegrityChecksum1(464);
      UpdateActionCursor(True);
      RefreshShipView;
      if ActionResult = 3 then CloseClicked(nil);
      Exit;
    end;
  end
  else if SelectedHoldKind = hold_empty then
  begin
    if IsHoldNormalShip and (TItem(PlayerHoldShip.Inventory[0]).NoDropFlag <= 0) then
    begin
      SelectedHoldKind := hold_equipment;
      SelectedHoldOrigin := 0;
      SelectedHoldSlot := 0;
      SelectedHoldUsesDisplayOrder := False;
      SelectedHoldItem := PlayerHoldShip.Inventory[0];
      PlayerHoldShip.RefreshDerivedStats(True);
      Galaxy.PrimeIntegrityChecksum1(465);
      UpdateActionCursor(True);
      RefreshShipView;
      SoundManager.PlaySound('Sound.SlotGet');
    end;
    Exit;
  end;
  if (SelectedHoldKind = hold_equipment) and (SelectedHoldItem.ItemType = item_hull) and (SelectedHoldOrigin = 0) then ReturnSelectedHoldEntry
  else if (SelectedHoldKind = hold_equipment) and (SelectedHoldItem.ItemType = item_hull) and (SelectedHoldOrigin = 1) and IsHoldNormalShip then
  begin
    PlayerHoldShip.ScriptItemsAct(event_player_change_hull,SelectedHoldItem,PlayerHoldShip.GetHull,0);
    OldHull := PlayerHoldShip.GetHull;
    PlayerHoldShip.Inventory.Insert(0,SelectedHoldItem);
    PlayerHoldShip.Hull := SelectedHoldItem as THull;
    PlayerHoldShip.GetHull.OwnerShip := PlayerHoldShip;
    PlayerHoldShip.GetHull.AssignedSlotData := 0;
    PlayerHoldShip.GetHull.EquippedFlag := 1;
    SelectedHoldKind := hold_empty;
    SelectedHoldItem := nil;
    if OldHull <> nil then
    begin
      OldHull.OwnerShip := nil;
      PlayerHoldShip.Inventory.Delete(PlayerHoldShip.Inventory.IndexOf(OldHull));
      GetPlayer.AddItemToPlayerStorage(OldHull,GetLocalStorageOwner,-1);
      Galaxy.PrimeIntegrityChecksum1(466);
    end;
    if PlayerHoldShip.GetHull.ScriptItem <> nil then TScriptItem(PlayerHoldShip.GetHull.ScriptItem).RunActionCode(event_player_change_hull,PlayerHoldShip,PlayerHoldShip.GetHull,OldHull,0);
    PlayerHoldShip.RefreshAssignedItemSlots;
    PlayerHoldShip.RebuildEquipmentCache;
    PlayerHoldShip.RefreshDerivedStats(True);
    if not PlayerHoldShip.ScriptChameleon then
    begin
      ReleaseSpaceObject(PlayerHoldShip.Graphic);
      PlayerHoldShip.RefreshGraphic;
    end;
    Galaxy.PrimeIntegrityChecksum1(467);
    UpdateActionCursor(True);
    RefreshShipView;
    ShipStateChanged := True;
    ReopenRequested := True;
    PlayTransitionSounds := False;
    CloseClicked(nil);
  end;
end;
{ @end $6A14F0 }

{ @routine $6A1C54 TfShip2_ConfigureChameleon }
function TfShip2.ConfigureChameleon: Boolean;
var
  Choice, ExpectedCharges, I: Integer;
  Series: TDominatorSeries;
  VisualType: TDominatorKind;
  Ship: TShip;

  // @nested $6A1C34 ChameleonDialogChoiceToSeries
  function ChameleonDialogChoiceToSeries(Choice: Integer): TDominatorSeries; // @addr $6A1C34 @calls "0x006A1D83" @ida "unsigned __int8 __usercall $name@<al>(int Choice@<eax>, void *ParentFrame@<^0>);" @stackpop 0 Nested helper; does not access its parent frame.
  begin
    Result := series_blazer;
    case Choice of
      2: Result := series_blazer;
      3: Result := series_keller;
      4: Result := series_terron;
    end;
  end;

begin
  Result := False;
  if PlayerHoldShip.InHyperspace or (QueuedArcadeBattles.Count > 0) or PlayerHoldShip.ScriptChameleon or
    not (PlayerHoldShip.HasPlayerChameleonCharges or PlayerHoldShip.ChameleonActive) then Exit;
  Galaxy.CheckIntegrityChecksum1(427);
  ReturnSelectedHoldEntry;
  VisualType := PlayerHoldShip.SelectChameleonVisualType;
  if ShowChameleonDialog(Self,PlayerHoldShip.ChameleonCharges[series_blazer],PlayerHoldShip.ChameleonCharges[series_keller],PlayerHoldShip.ChameleonCharges[series_terron],
    VisualType,PlayerHoldShip.ChameleonActive,Choice) = 1 then
  begin
    if Choice = 1 then
    begin
      PlayerHoldShip.ChameleonActive := False;
      for I := 0 to PlayerHoldShip.CurrentStar.Ships.Count - 1 do
      begin
        Ship := PlayerHoldShip.CurrentStar.Ships[I];
        if (Ship <> PlayerHoldShip) and Ship.InNormalSpace and not Ship.HasScriptControl and
          (Ship is TNormalShip) and (Ship.TypeId <> ship_pirate) then Ship.AssignWeaponTargetsInStar;
      end;
    end
    else
    begin
      Series := ChameleonDialogChoiceToSeries(Choice);
      ExpectedCharges := Max(0,PlayerHoldShip.ChameleonCharges[Series] - 1);
      PlayerHoldShip.ChameleonCharges[Series] := ExpectedCharges;
      PlayerHoldShip.ChameleonSeries := Series;
      PlayerHoldShip.ChameleonActive := True;
      SysUtils.Sleep(1);
      if (PlayerHoldShip.ChameleonCharges[Series] <> ExpectedCharges) and not GR_Main.CCInterface.GetTamperDetected then
        GR_Main.CCInterface.SetTamperDetected(True);
    end;
    ReleaseSpaceObject(PlayerHoldShip.Graphic);
    PlayerHoldShip.RefreshGraphic;
    Result := True;
  end;
  Galaxy.PrimeIntegrityChecksum1(468);
end;
{ @end $6A1C54 }

{ @routine $6A1E20 TfShip2_HoldLeftPressed }
procedure TfShip2.HoldLeftPressed(Sender: TObjectGI);
begin
  Dec(HoldFirstIndex);
  RefreshShipView;
  if HoldScrollTimer <> 0 then
  begin
    CancelCallbackTimer(HoldScrollTimer);
    HoldScrollTimer := 0;
  end;
  HoldScrollTimer := ScheduleCallbackTimer(500,50,ScrollHoldTimer);
end;
{ @end $6A1E20 }

{ @routine $6A1E6C TfShip2_HoldLeftReleased }
procedure TfShip2.HoldLeftReleased(Sender: TObjectGI);
begin
  if HoldScrollTimer <> 0 then
  begin
    CancelCallbackTimer(HoldScrollTimer);
    HoldScrollTimer := 0;
  end;
end;
{ @end $6A1E6C }

{ @routine $6A1E8C TfShip2_HoldRightPressed }
procedure TfShip2.HoldRightPressed(Sender: TObjectGI);
begin
  Inc(HoldFirstIndex);
  RefreshShipView;
  if HoldScrollTimer <> 0 then
  begin
    CancelCallbackTimer(HoldScrollTimer);
    HoldScrollTimer := 0;
  end;
  HoldScrollTimer := ScheduleCallbackTimer(500,50,ScrollHoldTimer,1);
end;
{ @end $6A1E8C }

{ @routine $6A1ED8 TfShip2_HoldRightReleased }
procedure TfShip2.HoldRightReleased(Sender: TObjectGI);
begin
  if HoldScrollTimer <> 0 then
  begin
    CancelCallbackTimer(HoldScrollTimer);
    HoldScrollTimer := 0;
  end;
end;
{ @end $6A1ED8 }

{ @routine $6A1EF8 TfShip2_ScrollHoldTimer }
procedure TfShip2.ScrollHoldTimer(Timer: TCallbackTimerIdGI; UserData: Cardinal);
begin
  if UserData = 0 then Dec(HoldFirstIndex) else Inc(HoldFirstIndex);
  if HoldFirstIndex <= 0 then
  begin
    HoldFirstIndex := 0;
    if HoldScrollTimer <> 0 then
    begin
      CancelCallbackTimer(HoldScrollTimer);
      HoldScrollTimer := 0;
    end;
  end
  else if HoldFirstIndex + 6 >= PlayerHoldEntries.Count + 1 then
  begin
    HoldFirstIndex := Max(0, PlayerHoldEntries.Count + 1 - 6);
    if HoldScrollTimer <> 0 then
    begin
      CancelCallbackTimer(HoldScrollTimer);
      HoldScrollTimer := 0;
    end;
  end;
  RefreshShipView;
end;
{ @end $6A1EF8 }

{ @routine $6A1F84 TfShip2_ReturnSelectedHoldEntry }
procedure TfShip2.ReturnSelectedHoldEntry;
var I, Count: Integer; Entry: TPlayerHoldUnit;
begin
  if SelectedHoldKind = hold_empty then Exit;
  if SelectedHoldOrigin = 0 then
  begin
    if SelectedHoldKind = hold_goods then
    begin
      PlayerHoldShip.CargoGoods[SelectedGoodsIndex].Count := SelectedGoodsQuantity;
      PlayerHoldShip.CargoGoods[SelectedGoodsIndex].TotalCost := SelectedGoodsCost;
    end
    else if SelectedHoldKind = hold_equipment then
    begin
      if not (SelectedHoldItem is THull) then
      begin
        if SelectedHoldItem is TWeapon then (SelectedHoldItem as TWeapon).Target := nil;
        PlayerHoldShip.Inventory.Add(SelectedHoldItem);
        (SelectedHoldItem as TEquipment).EquippedFlag := 0;
      end;
    end
    else if SelectedHoldKind = hold_artefact then
    begin
      PlayerHoldShip.Artefacts.Add(SelectedHoldItem);
      (SelectedHoldItem as TEquipment).EquippedFlag := 0;
    end;
    if (SelectedHoldKind = hold_goods) or (SelectedHoldKind = hold_equipment) or (SelectedHoldKind = hold_artefact) then
    begin
      if SelectedHoldUsesDisplayOrder then
      begin
        if FindPlayerHoldIndexByOrder(SelectedHoldSlot) < 0 then
        begin
          Entry := TPlayerHoldUnit.Create;
          PlayerHoldEntries.Add(Entry);
          Entry.DisplayOrder := SelectedHoldSlot;
        end
        else
        begin
          Entry := TPlayerHoldUnit.Create;
          Entry.DisplayOrder := FindFreePlayerHoldOrder;
          PlayerHoldEntries.Add(Entry);
        end;
        Entry.Kind := SelectedHoldKind;
        if SelectedHoldKind = hold_goods then Entry.GoodsIndex := SelectedGoodsIndex
        else
        begin
          Entry.ItemId := SelectedHoldItem.Id;
          Entry.Item := SelectedHoldItem;
        end;
        RestorePlayerHoldDisplayOrder;
      end
      else if SelectedHoldSlot >= 0 then
      begin
        if IsPlayerHoldSlotEmpty(SelectedHoldSlot) then
        begin
          if PlayerHoldEntries.Count > SelectedHoldSlot then Entry := PlayerHoldEntries[SelectedHoldSlot]
          else
          begin
            Count := SelectedHoldSlot - PlayerHoldEntries.Count + 1;
            for I := 0 to Count - 1 do
            begin
              Entry := TPlayerHoldUnit.Create;
              PlayerHoldEntries.Add(Entry);
              Entry.Kind := hold_empty;
            end;
            Entry := PlayerHoldEntries[PlayerHoldEntries.Count - 1];
          end;
        end
        else
        begin
          Entry := TPlayerHoldUnit.Create;
          PlayerHoldEntries.Add(Entry);
        end;
        Entry.DisplayOrder := FindFreePlayerHoldOrder;
        Entry.Kind := SelectedHoldKind;
        if SelectedHoldKind = hold_goods then Entry.GoodsIndex := SelectedGoodsIndex
        else
        begin
          Entry.ItemId := SelectedHoldItem.Id;
          Entry.Item := SelectedHoldItem;
        end;
      end
      else
      begin
        if (SelectedHoldKind = hold_equipment) or (SelectedHoldKind = hold_artefact) then
          if PlayerHoldShip.FindEquippedItemInSlot(SelectedHoldItem.ItemType,-SelectedHoldSlot - 1) = nil then
          begin
            (SelectedHoldItem as TEquipment).EquippedFlag := 0;
            (SelectedHoldItem as TEquipment).Equip;
          end;
      end;
    end;
  end
  else
  begin
    case SelectedHoldKind of
      hold_goods:
        begin
          if GetPlayer.FindStorageIndexByLocationAndSlot(GetLocalStorageOwner,SelectedHoldSlot) < 0 then
            GetPlayer.AddGoodsToPlayerStorage(SelectedGoodsIndex,SelectedGoodsQuantity,SelectedGoodsCost,GetLocalStorageOwner,SelectedHoldSlot)
          else GetPlayer.AddGoodsToPlayerStorage(SelectedGoodsIndex,SelectedGoodsQuantity,SelectedGoodsCost,GetLocalStorageOwner,-1);
        end;
    else
      if (SelectedHoldKind = hold_equipment) or (SelectedHoldKind = hold_artefact) then
      begin
        if GetPlayer.FindStorageIndexByLocationAndSlot(GetLocalStorageOwner,SelectedHoldSlot) < 0 then
          GetPlayer.AddItemToPlayerStorage(SelectedHoldItem,GetLocalStorageOwner,SelectedHoldSlot)
        else GetPlayer.AddItemToPlayerStorage(SelectedHoldItem,GetLocalStorageOwner,-1);
      end
    end;
  end;
  SelectedHoldKind := hold_empty;
  SelectedHoldItem := nil;
  if not ExitScreenLoop then
  begin
    PlayerHoldShip.RefreshDerivedStats(True);
    if not IsCursorImageSelected('Main') then SetCursorByName('Main');
    Galaxy.PrimeIntegrityChecksum1(428);
    RefreshShipView;
  end
  else Galaxy.PrimeIntegrityChecksum1(428);
end;
{ @end $6A1F84 }

{ @routine $6A23E8 TfShip2_RefreshEquipmentConfigurationButtons }
procedure TfShip2.RefreshEquipmentConfigurationButtons;
var Button: TGraphButtonGI; I: Integer;
begin
  if GetPlayer <> nil then
    for I := 0 to 9 do
    begin
      Button := FindControlByPath('Compl' + IntToStr(I)) as TGraphButtonGI;
      if Button <> nil then
      begin
        Button.SetDisabled((GetPlayer.SelectedEquipmentConfiguration = I) and (GetPlayer = PlayerHoldShip));
        Button.SetDown(GetPlayer.HasEquipmentConfiguration(I) and (GetPlayer = PlayerHoldShip));
      end;
    end;
end;
{ @end $6A23E8 }

{ @routine $6A24F0 TfShip2_SelectEquipmentConfiguration }
procedure TfShip2.SelectEquipmentConfiguration(Index: Integer);
var Button: TGraphButtonGI;
begin
  if GetPlayer = nil then Exit;
  if GetPlayer <> PlayerHoldShip then
  begin
    Button := FindControlByPath('Compl' + IntToStr(Index)) as TGraphButtonGI;
    if Button <> nil then
    begin
      Button.SetDisabled(False);
      Button.SetDown(False);
    end;
    Exit;
  end;
  if GetPlayer.InHyperspace or (QueuedArcadeBattles.Count > 0) or (GetPlayer.SelectedEquipmentConfiguration = Index) then Exit;
  Galaxy.CheckIntegrityChecksum1(470);
  GetPlayer.SaveEquipmentConfiguration(GetPlayer.SelectedEquipmentConfiguration);
  GetPlayer.SelectedEquipmentConfiguration := Index;
  if GetPlayer.HasEquipmentConfiguration(Index) and not IsVirtualKeyDown(VK_CONTROL) then
  begin
    GetPlayer.ApplyEquipmentConfiguration(Index);
    if GetInnermostScreenLoop = Self then RefreshShipView;
  end
  else RefreshEquipmentConfigurationButtons;
  GetPlayer.ScriptItemsAct(event_nonstandard_equipment_change,nil,nil,0);
  Galaxy.PrimeIntegrityChecksum1(471);
end;
{ @end $6A24F0 }

{ @routine $6A2690 TfShip2_EquipmentConfigurationClicked }
procedure TfShip2.EquipmentConfigurationClicked(Sender: TObjectGI);
begin
  SelectEquipmentConfiguration(ExtractDigitsToIntW(Sender.ControlName));
end;
{ @end $6A2690 }

{ @routine $6A26AC TfShip2_MainKeyDown }
procedure TfShip2.MainKeyDown(Sender: TObjectGI; Key: Cardinal);
var
  Index: Integer;
  CanAfterburn: Boolean;
begin
  Galaxy.CheckIntegrityChecksum1(472);
  if (Key = VK_SHIFT) and (SelectedHoldKind = hold_equipment) then
    RefreshActionPanels(SelectedHoldKind,SelectedGoodsIndex,SelectedGoodsQuantity,SelectedGoodsCost,SelectedHoldItem,SelectedHoldOrigin)
  else if Key = VK_CONTROL then
    if GetPlayer.IsOnPlanet then RefreshShipView;
  if (GetPlayer = PlayerHoldShip) and not GetPlayer.InHyperspace and (QueuedArcadeBattles.Count <= 0) and (Key >= Ord('1')) and (Key <= Ord('9')) then
  begin
    Index := Key - Ord('1');
    if IsVirtualKeyDown(VK_CONTROL) then
    begin
      GetPlayer.SaveEquipmentConfiguration(Index);
      RefreshEquipmentConfigurationButtons;
      SoundManager.PlaySound('Sound.UserMsgAdd');
      ShowMessageBoxGI(Self,FormatText1(LocalizedText('FormShip.SetHotEqu'),TextHighlightColorTag,'<Key>','"' + Chr(Key) + '"'),messagebox_ok or messagebox_info);
    end
    else SelectEquipmentConfiguration(Index);
    Galaxy.PrimeIntegrityChecksum1(473);
  end
  else
  begin
    if not PlayerHoldShip.InHyperspace and (QueuedArcadeBattles.Count <= 0) and IsVirtualKeyDown(VK_CONTROL) then
    begin
      if Key = Ord('I') then ShipToStorageClicked(nil)
      else if Key = Ord('O') then StorageToShipClicked(nil);
    end;
    if IsVirtualKeyDown(VK_CONTROL) or IsVirtualKeyDown(VK_SHIFT) or IsVirtualKeyDown(VK_MENU) then
    begin
      Galaxy.PrimeIntegrityChecksum1(474);
      Exit;
    end;
    if (GetPlayer = PlayerHoldShip) and (Key = Ord('K')) and ConfigureChameleon then
    begin
      ShipStateChanged := True;
      ReopenRequested := True;
      PlayTransitionSounds := False;
      Galaxy.PrimeIntegrityChecksum1(475);
      CloseClicked(nil);
    end;
    if Key = Ord('S') then
    begin
      Galaxy.PrimeIntegrityChecksum1(476);
      CloseClicked(nil);
    end
    else if Key = Ord('B') then
    begin
      if (GetPlayer = PlayerHoldShip) and (GetPlayer.GetHull.CapitalShip > 0) and (GetPlayer.RuinsMode = 0) then
      begin
        if SelectedHoldKind <> hold_empty then ReturnSelectedHoldEntry;
        GetPlayer.EnterRuinsMode(0);
      end;
    end
    else if Key = Ord('F') then
    begin
      CanAfterburn := (PlayerHoldShip.GetSlotCount(slot_afterburner) > 0) and PlayerHoldShip.IsEquipmentUsable(PlayerHoldShip.GetEngine) and PlayerHoldShip.InNormalSpace;
      if not PlayerHoldShip.AfterburnerActive and CanAfterburn then
      begin
        SoundManager.PlaySound('Sound.ForsageOn');
        PlayerHoldShip.AfterburnerActive := True;
        PlayerHoldShip.RefreshDerivedStats(True);
        RefreshShipView;
      end
      else if PlayerHoldShip.AfterburnerActive then
      begin
        SoundManager.PlaySound('Sound.ForsageOff');
        PlayerHoldShip.AfterburnerActive := False;
        PlayerHoldShip.RefreshDerivedStats(True);
        RefreshShipView;
      end;
    end
    else if (Key = VK_ESCAPE) or (Key = VK_RETURN) then
    begin
      if SelectedHoldKind <> hold_empty then ReturnSelectedHoldEntry
      else
      begin
        AuxRenderBuffer.Clear;
        RequestedScreenId := ShipReturnScreenId;
        RequestClose(1);
      end;
    end
    else if Key = VK_LEFT then
    begin
      if HoldFirstIndex > 0 then
      begin
        Dec(HoldFirstIndex);
        RefreshShipView;
      end;
    end
    else if Key = VK_RIGHT then
    begin
      if HoldFirstIndex + 6 <= PlayerHoldEntries.Count then
      begin
        Inc(HoldFirstIndex);
        RefreshShipView;
      end;
    end
    else if Key = VK_UP then ScrollStorageUp(nil)
    else if Key = VK_DOWN then ScrollStorageDown(nil)
    else if Key = VK_F11 then
    begin
      if not MainPanel.RemoveDismissibleMessages('GOODS') then MainPanel.RemoveDismissibleMessages('');
    end
    else if Key = Ord('R') then RewardsMouseDown(RewardsBuffer,0,RewardsBuffer.LocalPosition)
    else if Key = Ord('U') then LoadRockets(True)
    else if Key = Ord('Y') then LoadRockets(False);
    Galaxy.PrimeIntegrityChecksum1(471);
  end;
end;
{ @end $6A26AC }

{ @routine $6A2CDC TfShip2_MainKeyUp }
procedure TfShip2.MainKeyUp(Sender: TObjectGI; Key: Cardinal);
begin
  if (Key = VK_SHIFT) and (SelectedHoldKind = hold_equipment) then
    RefreshActionPanels(SelectedHoldKind,SelectedGoodsIndex,SelectedGoodsQuantity,SelectedGoodsCost,SelectedHoldItem,SelectedHoldOrigin)
  else if (Key = VK_CONTROL) and (GetPlayer.IsOnPlanet) then RefreshShipView;
end;
{ @end $6A2CDC }

{ @routine $6A2D40 TfShip2_ProcessMouseWheel }
procedure TfShip2.ProcessMouseWheel(KeyState: Cardinal; Point: TPoint; Delta: Integer);
begin
  if Delta = WHEEL_DELTA then
  begin
    if CanUseLocalStorage and GetByName('SC_Panel').ContainsPoint(Point) then ScrollStorageUp(nil)
    else if RemoteHoldMode and GetByName('PanelItemRH').ContainsPoint(Point) then
    begin
      RemoteHoldFirstOrder := Max(0,RemoteHoldFirstOrder - 5);
      RefreshShipView;
    end
    else if not RemoteHoldMode and GetByName('PanelAddInfo').ContainsPoint(Point) then
    begin
      with GetByName('PanelAddInfo') as TPanelScrollBarGI do
        VerticalScrollBar.SetPosition(VerticalScrollBar.Position - VerticalScrollBar.SmallChange * 5);
    end
    else if HoldFirstIndex > 0 then
    begin
      Dec(HoldFirstIndex);
      RefreshShipView;
    end;
  end
  else if Delta = -WHEEL_DELTA then
  begin
    if CanUseLocalStorage and GetByName('SC_Panel').ContainsPoint(Point) then ScrollStorageDown(nil)
    else if RemoteHoldMode and GetByName('PanelItemRH').ContainsPoint(Point) then
    begin
      RemoteHoldFirstOrder := Min(GetRemoteHoldScrollLimit,RemoteHoldFirstOrder + 5);
      RefreshShipView;
    end
    else if not RemoteHoldMode and GetByName('PanelAddInfo').ContainsPoint(Point) then
    begin
      with GetByName('PanelAddInfo') as TPanelScrollBarGI do
        VerticalScrollBar.SetPosition(VerticalScrollBar.Position + VerticalScrollBar.SmallChange * 5);
    end
    else if HoldFirstIndex + 6 <= PlayerHoldEntries.Count then
    begin
      Inc(HoldFirstIndex);
      RefreshShipView;
    end;
  end;
end;
{ @end $6A2D40 }

{ @routine $6A2FA8 TfShip2_MainLeftButtonUp }
procedure TfShip2.MainLeftButtonUp(Sender: TObjectGI; KeyState: Cardinal; Point: TPoint);
var
  Panels, Child: TObjectGI;
begin
  if not (ClickAutoCloseForm) then Exit;
  if GetByName('PanelDestr').ContainsPoint(Point) then Exit;
  if GetByName('LoadRocketsInSlots').ContainsPoint(Point) then Exit;
  if (GetByName('PanelLeft') as TImageGI).HitTestPixel(Point) then Exit;
  if (GetByName('RightOpen') as TImageGI).HitTestPixel(Point) then Exit;
  if (GetByName('RHOpen') as TImageGI).HitTestPixel(Point) then Exit;
  if (GetByName('S_Left') as TGraphButtonGI).ContainsPoint(Point) then Exit;
  if (GetByName('S_Right') as TGraphButtonGI).ContainsPoint(Point) then Exit;
  if (GetByName('UseImage') as TImageGI).HitTestPixel(Point) then Exit;
  if (GetByName('GateZone') as TZoneGI).ContainsPoint(Point) then Exit;
  if (GetByName('UseZone') as TZoneGI).ContainsPoint(Point) then Exit;
  if GetByName('CenterNormalImage').ContainsPoint(Point) then Exit;
  if GetByName('CenterDamageImage').ContainsPoint(Point) then Exit;
  if GetByName('SC_Panel').ContainsPoint(Point) then Exit;
  if GetByName('Forsage').ContainsPoint(Point) then Exit;
  if GetByName('PM_PanelMsg').ContainsPoint(Point) then Exit;
  if GetByName('PanelLH').ContainsPoint(Point) then Exit;
  if GetByName('PanelDS').ContainsPoint(Point) then Exit;
  Panels := FindControlByPath('TestHitPanels');
  if Panels <> nil then
  begin
    Child := Panels.FirstChild;
    while Child <> nil do
    begin
      if Child.ContainsPoint(Point) then Exit;
      Child := Child.NextSibling;
    end;
  end;
  CloseClicked(nil);
end;
{ @end $6A2FA8 }

{ @routine $6A3850 TfShip2_MainRightButtonDown }
procedure TfShip2.MainRightButtonDown(Sender: TObjectGI; KeyState: Cardinal; Point: TPoint);
const
  ShipEquipmentZoneNames: array[0..12] of WideString = (
    'S_Hull_0z', 'S_FuelTanks_0z', 'S_Engine_0z', 'S_Radar_0z',
    'S_Scaner_0z', 'S_RepairRobot_0z', 'S_CargoHook_0z', 'S_DefGenerator_0z',
    'S_Weapon_0z', 'S_Weapon_1z', 'S_Weapon_2z', 'S_Weapon_3z', 'S_Weapon_4z'
  ); // @addr $80FB0C
var
  ItemType, OtherType: TItemType;
  Zone: TZoneGI;
  I: Integer;
  Control: TObjectGI;
  Button: TGraphButtonGI;
  Changed: Boolean;

  // @nested $6A3584 EquipSelected
  procedure EquipSelected; // @addr $6A3584 @calls "0x006A3EF9,0x006A3FDF,0x006A40D2,0x006A4408,0x006A44C2" Nested helper captures selected item types, KeyState, Zone and Self.
  var
    Slot, Index: Integer;
    Equipment: TEquipment;
  begin
    if SelectedHoldItem = nil then Exit;
    if SelectedHoldItem.ItemType in [item_custom_artefact..artefact_extra_missiles] then
    begin
      Slot := 0;
      ItemType := SelectedHoldItem.ItemType;
      if (ItemType in [item_custom_artefact,item_custom_artefact_no_wear]) and TArtefactCustom(SelectedHoldItem).SharedUse then
        ItemType := TArtefactCustom(SelectedHoldItem).CountsAsItemType;
      if not (ItemType in [item_custom_artefact..artefact_antigravity,artefact_defense_to_energy..artefact_hyperjump,artefact_defense_to_weapon_slot..artefact_extra_missiles]) or
        (PlayerHoldShip.HasEquippedArtefactOfSameUseGroup(SelectedHoldItem) and not Galaxy.AreDuplicateArtefactsEnabled) then Exit;
      Index := 0;
      while Index < PlayerHoldShip.GetSlotCount(slot_artefact) do
      begin
        Equipment := PlayerHoldShip.FindEquippedItemInSlot(ItemType,Index);
        if Equipment = nil then
        begin
          Inc(Slot,Index);
          Break;
        end;
        if Galaxy.AreDuplicateArtefactsEnabled then
        begin
          Inc(Index);
          Continue;
        end;
        OtherType := Equipment.ItemType;
        if (OtherType in [item_custom_artefact,item_custom_artefact_no_wear]) and TArtefactCustom(Equipment).SharedUse then
          OtherType := TArtefactCustom(Equipment).CountsAsItemType;
        if (ItemType = OtherType) and not (ItemType in [item_custom_artefact,item_custom_artefact_no_wear]) then
        begin
          Inc(Slot,Index);
          Break;
        end;
        if (ItemType = OtherType) and (ItemType in [item_custom_artefact,item_custom_artefact_no_wear]) and
          (Equipment.ConfigBlockName = TEquipment(SelectedHoldItem).ConfigBlockName) then
        begin
          Inc(Slot,Index);
          Break;
        end;
        Inc(Index);
      end;
      if Index < PlayerHoldShip.GetSlotCount(slot_artefact) then
        ArtefactSlotMouseDown(ArtefactSlotZones[Slot],KeyState,Zone.LocalPosition);
      Exit;
    end;
    Slot := -1;
    if SelectedHoldItem.ItemType in UtilityEquipmentTypes then Slot := Ord(SelectedHoldItem.ItemType) - Ord(item_hull)
    else if SelectedHoldItem.ItemType in WeaponItemTypes then Slot := 8;
    if Slot >= 0 then
    begin
      if Slot >= 8 then
      begin
        Index := 0;
        while Index < PlayerHoldShip.GetSlotCount(slot_weapon) do
        begin
          if PlayerHoldShip.FindEquippedItemInSlot(SelectedHoldItem.ItemType,Index) = nil then
          begin
            Inc(Slot,Index);
            Break;
          end;
          Inc(Index);
        end;
        if Index = PlayerHoldShip.GetSlotCount(slot_weapon) then Exit;
      end;
      Zone := GetByName(ShipEquipmentZoneNames[Slot]) as TZoneGI;
      if Slot < 13 then EquipmentSlotMouseDown(Zone,KeyState,Zone.LocalPosition)
      else ArtefactSlotMouseDown(Zone,KeyState,Zone.LocalPosition);
    end;
  end;

begin
  if PlayerHoldShip.InHyperspace or (QueuedArcadeBattles.Count > 0) then Exit;
  Galaxy.CheckIntegrityChecksum1(427);
  if SelectedHoldKind <> hold_empty then
  begin
    ReturnSelectedHoldEntry;
    Exit;
  end;
  Changed := False;
  if (GetPlayer = PlayerHoldShip) and not Changed then
  begin
    Zone := GetByName('S_Hull_0z') as TZoneGI;
    if Zone.ContainsPoint(Point) then Changed := ConfigureChameleon;
  end;
  if (GetPlayer.IsOnPlanet and (GetPlayer.CurrentPlanet.OwnerId <> owner_uninhabited)) or
    (GetPlayer.IsDockedToShip and (GetPlayer.RuinsMode = 0)) then
  begin
    if not Changed then
    begin
      for I := 1 to 12 do
      begin
        Zone := GetByName(ShipEquipmentZoneNames[I]) as TZoneGI;
        if Zone.ContainsPoint(Point) then
        begin
          RemoteHoldVisible := True;
          EquipmentSlotMouseDown(Zone,KeyState,Point);
          if SelectedHoldKind <> hold_empty then
          begin
            if IsVirtualKeyDown(VK_MENU) then StorageItemMouseUp(Zone,KeyState,Zone.LocalPosition)
            else if IsVirtualKeyDown(VK_CONTROL) then
            begin
              if (SelectedHoldItem = nil) or ((SelectedHoldItem.ScriptItem = nil) and (SelectedHoldItem.NoDropFlag = 0)) or
                ((SelectedHoldItem.ScriptItem <> nil) and TScriptItem(SelectedHoldItem.ScriptItem).CanSell) then SpecialSlot2Clicked(Zone)
              else RemoteHoldItemMouseDown(Zone,KeyState,Zone.LocalPosition);
            end
            else RemoteHoldItemMouseDown(Zone,KeyState,Zone.LocalPosition);
            Changed := True;
          end;
          RemoteHoldVisible := False;
          Break;
        end;
      end;
      for I := 1 to DefaultHullSlotCounts[slot_artefact] do
      begin
        Zone := ArtefactSlotZones[I - 1];
        if Zone.Parent.Active and Zone.ContainsPoint(Point) then
        begin
          RemoteHoldVisible := True;
          ArtefactSlotMouseDown(Zone,KeyState,Point);
          if SelectedHoldKind <> hold_empty then
          begin
            if IsVirtualKeyDown(VK_MENU) then StorageItemMouseUp(Zone,KeyState,Zone.LocalPosition)
            else if IsVirtualKeyDown(VK_CONTROL) then
            begin
              if (SelectedHoldItem = nil) or ((SelectedHoldItem.ScriptItem = nil) and (SelectedHoldItem.NoDropFlag = 0)) or
                ((SelectedHoldItem.ScriptItem <> nil) and TScriptItem(SelectedHoldItem.ScriptItem).CanSell) then SpecialSlot2Clicked(Zone)
              else RemoteHoldItemMouseDown(Zone,KeyState,Zone.LocalPosition);
            end
            else RemoteHoldItemMouseDown(Zone,KeyState,Zone.LocalPosition);
            Changed := True;
          end;
          RemoteHoldVisible := False;
          Break;
        end;
      end;
    end;
    if IsVirtualKeyDown(VK_CONTROL) then
    begin
      if not Changed and not RemoteHoldMode then
        for I := 0 to 5 do
        begin
          Control := GetByName('S_' + IntToStr(I) + 'z');
          if Control.ContainsPoint(Point) then
          begin
            RemoteHoldVisible := True;
            RemoteHoldItemMouseDown(Control,KeyState,Point);
            if SelectedHoldKind <> hold_empty then
            begin
              if (SelectedHoldItem = nil) or ((SelectedHoldItem.ScriptItem = nil) and (SelectedHoldItem.NoDropFlag = 0)) or
                ((SelectedHoldItem.ScriptItem <> nil) and TScriptItem(SelectedHoldItem.ScriptItem).CanSell) then SpecialSlot2Clicked(Control)
              else RemoteHoldItemMouseDown(Control,KeyState,Point);
              Changed := True;
            end;
            RemoteHoldVisible := False;
            Break;
          end;
        end;
      if not Changed and RemoteHoldMode then
        for I := 0 to 54 do
        begin
          if RemoteHoldImages[I].ContainsPoint(Point) then
          begin
            RemoteHoldVisible := True;
            RemoteHoldItemMouseDown(RemoteHoldImages[I],KeyState,Point);
            if SelectedHoldKind <> hold_empty then
            begin
              if (SelectedHoldItem = nil) or ((SelectedHoldItem.ScriptItem = nil) and (SelectedHoldItem.NoDropFlag = 0)) or
                ((SelectedHoldItem.ScriptItem <> nil) and TScriptItem(SelectedHoldItem.ScriptItem).CanSell) then SpecialSlot2Clicked(RemoteHoldImages[I])
              else RemoteHoldItemMouseDown(RemoteHoldImages[I],KeyState,Point);
              Changed := True;
            end;
            RemoteHoldVisible := False;
            Break;
          end;
        end;
      if not Changed then
        for I := 0 to StorageImageCount - 1 do
        begin
          if StorageImages[I].ContainsPoint(Point) then
          begin
            RemoteHoldVisible := True;
            StorageItemMouseUp(StorageImages[I],KeyState,Point);
            if SelectedHoldKind <> hold_empty then
            begin
              if (SelectedHoldItem = nil) or ((SelectedHoldItem.ScriptItem = nil) and (SelectedHoldItem.NoDropFlag = 0)) or
                ((SelectedHoldItem.ScriptItem <> nil) and TScriptItem(SelectedHoldItem.ScriptItem).CanSell) then SpecialSlot2Clicked(StorageImages[I])
              else StorageItemMouseUp(StorageImages[I],KeyState,Point);
              Changed := True;
            end;
            RemoteHoldVisible := False;
            Break;
          end;
        end;
      if Changed then
      begin
        ShipStateChanged := True;
        ReopenRequested := True;
        PlayTransitionSounds := False;
        CloseClicked(nil);
      end;
      Exit;
    end;
    if not Changed and RemoteHoldMode then
      for I := 0 to 54 do
      begin
        if RemoteHoldImages[I].ContainsPoint(Point) then
        begin
          RemoteHoldVisible := True;
          RemoteHoldItemMouseDown(RemoteHoldImages[I],KeyState,Point);
          if SelectedHoldKind <> hold_empty then
          begin
            if IsVirtualKeyDown(VK_MENU) then StorageItemMouseUp(RemoteHoldImages[0],KeyState,RemoteHoldImages[0].LocalPosition)
            else
            begin
              EquipSelected;
              RemoteHoldItemMouseDown(RemoteHoldImages[I],KeyState,Point);
            end;
            Changed := True;
          end;
          RemoteHoldVisible := False;
          Break;
        end;
      end;
    if not Changed and not RemoteHoldMode then
      for I := 0 to 5 do
      begin
        Control := GetByName('S_' + IntToStr(I) + 'z');
        if Control.ContainsPoint(Point) then
        begin
          RemoteHoldVisible := True;
          RemoteHoldItemMouseDown(Control,KeyState,Point);
          if SelectedHoldKind <> hold_empty then
          begin
            if IsVirtualKeyDown(VK_MENU) then StorageItemMouseUp(StorageImages[0],KeyState,StorageImages[0].LocalPosition)
            else
            begin
              EquipSelected;
              RemoteHoldItemMouseDown(Control,KeyState,Point);
            end;
            Changed := True;
          end;
          RemoteHoldVisible := False;
          Break;
        end;
      end;
    if not Changed then
      for I := 0 to StorageImageCount - 1 do
      begin
        if StorageImages[I].ContainsPoint(Point) then
        begin
          RemoteHoldVisible := True;
          StorageItemMouseUp(StorageImages[I],KeyState,Point);
          if SelectedHoldKind <> hold_empty then
          begin
            Control := GetByName('S_' + IntToStr(0) + 'z');
            if IsVirtualKeyDown(VK_MENU) then RemoteHoldItemMouseDown(Control,KeyState,Control.LocalPosition)
            else
            begin
              EquipSelected;
              StorageItemMouseUp(StorageImages[I],KeyState,Point);
            end;
            GetPlayer.CloseVacantStorageSlot(GetLocalStorageOwner,I);
            Changed := True;
          end;
          RemoteHoldVisible := False;
          Break;
        end;
      end;
  end
  else
  begin
    if IsVirtualKeyDown(VK_SHIFT) then
    begin
      if not Changed and RemoteHoldMode then
        for I := 0 to 54 do
        begin
          if RemoteHoldImages[I].ContainsPoint(Point) then
          begin
            RemoteHoldVisible := True;
            RemoteHoldItemMouseDown(RemoteHoldImages[I],KeyState,Point);
            if SelectedHoldKind <> hold_empty then
            begin
              Zone := GetByName('GateZone') as TZoneGI;
              DropSelectedOutside(RemoteHoldImages[0],KeyState,RemoteHoldImages[0].LocalPosition);
              Changed := True;
            end;
            RemoteHoldVisible := False;
            Break;
          end;
        end;
      if not Changed and not RemoteHoldMode then
        for I := 0 to 5 do
        begin
          Control := GetByName('S_' + IntToStr(I) + 'z');
          if Control.ContainsPoint(Point) then
          begin
            RemoteHoldVisible := True;
            RemoteHoldItemMouseDown(Control,KeyState,Point);
            if SelectedHoldKind <> hold_empty then
            begin
              Zone := GetByName('GateZone') as TZoneGI;
              DropSelectedOutside(Zone,KeyState,Zone.LocalPosition);
              Changed := True;
            end;
            RemoteHoldVisible := False;
            Break;
          end;
        end;
    end
    else
    begin
      if not Changed then
      begin
        for I := 1 to 12 do
        begin
          Zone := GetByName(ShipEquipmentZoneNames[I]) as TZoneGI;
          if Zone.ContainsPoint(Point) then
          begin
            RemoteHoldVisible := True;
            EquipmentSlotMouseDown(Zone,KeyState,Point);
            if SelectedHoldKind <> hold_empty then
            begin
              RemoteHoldItemMouseDown(Zone,KeyState,Zone.LocalPosition);
              Changed := True;
            end;
            RemoteHoldVisible := False;
            Break;
          end;
        end;
        for I := 1 to DefaultHullSlotCounts[slot_artefact] do
        begin
          Zone := ArtefactSlotZones[I - 1];
          if Zone.ContainsPoint(Point) then
          begin
            RemoteHoldVisible := True;
            ArtefactSlotMouseDown(Zone,KeyState,Point);
            if SelectedHoldKind <> hold_empty then
            begin
              RemoteHoldItemMouseDown(Zone,KeyState,Zone.LocalPosition);
              Changed := True;
            end;
            RemoteHoldVisible := False;
            Break;
          end;
        end;
      end;
      if not Changed and RemoteHoldMode then
        for I := 0 to 54 do
        begin
          if RemoteHoldImages[I].ContainsPoint(Point) then
          begin
            RemoteHoldVisible := True;
            RemoteHoldItemMouseDown(RemoteHoldImages[I],KeyState,Point);
            if SelectedHoldKind <> hold_empty then
            begin
              EquipSelected;
              RemoteHoldItemMouseDown(RemoteHoldImages[I],KeyState,Point);
              Changed := True;
            end;
            RemoteHoldVisible := False;
            Break;
          end;
        end;
      if not Changed and not RemoteHoldMode then
        for I := 0 to 5 do
        begin
          Control := GetByName('S_' + IntToStr(I) + 'z');
          if Control.ContainsPoint(Point) then
          begin
            RemoteHoldVisible := True;
            RemoteHoldItemMouseDown(Control,KeyState,Point);
            if SelectedHoldKind <> hold_empty then
            begin
              EquipSelected;
              RemoteHoldItemMouseDown(Control,KeyState,Point);
              Changed := True;
            end;
            RemoteHoldVisible := False;
            Break;
          end;
        end;
    end;
  end;
  if not Changed and not RemoteHoldMode then
  begin
    Button := GetByName('S_Left') as TGraphButtonGI;
    if Button.ContainsPoint(Point) then
    begin
      I := 0;
      while (HoldFirstIndex > 0) and (I < 6) do
      begin
        Dec(HoldFirstIndex);
        Inc(I);
      end;
      RefreshShipView;
      if I > 0 then SoundManager.PlaySound(Button.ClickSound);
    end;
  end;
  if not Changed and not RemoteHoldMode then
  begin
    Button := GetByName('S_Right') as TGraphButtonGI;
    if Button.ContainsPoint(Point) then
    begin
      I := 0;
      while (HoldFirstIndex + 6 <= PlayerHoldEntries.Count) and (I < 6) do
      begin
        Inc(HoldFirstIndex);
        Inc(I);
      end;
      RefreshShipView;
      if I > 0 then SoundManager.PlaySound(Button.ClickSound);
    end;
  end;
  Galaxy.PrimeIntegrityChecksum1(473);
  if Changed then
  begin
    ShipStateChanged := True;
    ReopenRequested := True;
    PlayTransitionSounds := False;
    CloseClicked(nil);
  end;
end;
{ @end $6A3850 }

{ @routine $6A4718 TfShip2_TryDeployTranclucator }
function TfShip2.TryDeployTranclucator(Ship: TShip): Boolean;
var
  I: Integer;
  Full: Boolean;
begin
  Result := False;
  if not CanUseLocalStorage or not (Ship is TTranclucator) then Exit;
  Full := True;
  HangarScreen.RefreshDockedShips;
  for I := 0 to 8 do
    if HangarScreen.ShipSlots[I].AnimationState = 0 then
    begin
      Full := False;
      Break;
    end;
  if not Full then
  begin
    (Ship as TTranclucator).OwnerShip := GetPlayer;
    if GetPlayer.IsOnPlanet then
    begin
      Ship.CurrentPlanet := GetPlayer.CurrentPlanet;
      Result := True;
    end
    else if GetPlayer.IsDockedToShip then
    begin
      Ship.DockedTo := GetPlayer.DockedTo;
      Result := True;
    end;
    if Result then
    begin
      Ship.CurrentStar := PlayerHoldShip.CurrentStar;
      if PlayerHoldShip.CurrentStar.Ships.IndexOf(Ship) < 0 then
        PlayerHoldShip.CurrentStar.Ships.Add(Ship);
      Ship.OrderNone(False);
      Ship.OrderStateData := 0;
    end;
  end;
end;
{ @end $6A4718 }

{ @routine $6A4828 TfShip2_DropSelectedOutside }
procedure TfShip2.DropSelectedOutside(Sender: TObjectGI; KeyState: Cardinal; Point: TPoint);
var
  Item: TItem;
  Goods: TGoods;
  Angle: Double;
  Effect: TWeaponSE;
  Entry: PEFilmEndEntry;
  Quantity, I, Index: Integer;
  Text: WideString;
  ActionResult: Integer;
begin
  if (SelectedHoldKind = hold_equipment) and (SelectedHoldItem is THull) then Exit;
  if SelectedHoldKind = hold_empty then Exit;
  if (SelectedHoldItem <> nil) and (SelectedHoldItem.NoDropFlag > 0) then
  begin
    ShowNoDropMessage(SelectedHoldItem.NoDropFlag);
    Exit;
  end;
  Galaxy.CheckIntegrityChecksum1(476);
  if PreserveSpaceMusic then
  begin
    DropSelectedInArcade;
    Galaxy.PrimeIntegrityChecksum1(477);
    Exit;
  end;
  if (SelectedHoldKind = hold_equipment) and (SelectedHoldItem is TCountableItem) and (TCountableItem(SelectedHoldItem).StackCount > 1) then
  begin
    Quantity := TCountableItem(SelectedHoldItem).StackCount;
    if not RemoteHoldVisible then
      if ShowCountDialog(Self,'GI,' + GetShopItemIconName(SelectedHoldItem) + 's',
        FormatText1(LocalizedText('FormShip.ThrowItem'),DialogHighlightColorTag,'<Name>',LowerCaseWideString(GetStackableItemName(SelectedHoldItem))),
        0,Quantity,Quantity,0,Quantity,0,Quantity) <> 1 then Exit;
    if (Quantity < 1) or (TCountableItem(SelectedHoldItem).StackCount < Quantity) then Exit;
    Item := TCountableItem(SelectedHoldItem).Split(Quantity);
    if (not PlayerHoldShip.IsOnPlanet and not PlayerHoldShip.IsDockedToShip) or
      ((GetPlayer.RuinsMode > 0) and (GetPlayer.RuinsSavedDockedTo = nil) and (GetPlayer.RuinsSavedPlanet = nil)) then
    begin
      with PlayerHoldShip.CurrentStar do
      begin
        Items.Add(Item);
        Angle := SeededRandomIntRange(0,360,PlayerHoldShip.CurrentStar.GenerationSeed * Galaxy.CurrentTurn * Item.Id) * Pi / 180;
        Item.Position.X := Sin(Angle) * 100 + PlayerHoldShip.Position.X;
        Item.Position.Y := PlayerHoldShip.Position.Y - Cos(Angle) * 100;
        Item.GetGraphObject.SetPosition(Item.Position);
        if DamageRadius * DamageRadius > Sqr(Item.Position.X) + Sqr(Item.Position.Y) then
        begin
          Effect := TWeaponSE.Create('Weapon.NoGraph',Classes.Point(0,0),0,-1);
          Effect.SetEndpoints(nil,Item.GetGraphObject);
          Effect.SetHit(0,0,True,True);
          if TrailingFilmEffects = nil then TrailingFilmEffects := TEFilmEnd.Create;
          Entry := TrailingFilmEffects.AppendEntry;
          RetainSpaceObject(Entry.SceneObject,Effect);
          RetainSpaceObject(Entry.RelatedObject1,Item.GetGraphObject);
          ReleaseSpaceObject(Item.GraphObject);
          Items.Delete(Items.IndexOf(Item));
          Item.Free;
        end;
      end;
    end
    else Item.Free;
    if TCountableItem(SelectedHoldItem).StackCount < 1 then
    begin
      SelectedHoldItem.Free;
      SelectedHoldItem := nil;
      SelectedHoldKind := hold_empty;
      SetCursorByName('Main');
      RefreshShipView;
    end;
    SoundManager.PlaySound('Sound.Drop');
  end
  else if (SelectedHoldKind = hold_equipment) or (SelectedHoldKind = hold_artefact) then
  begin
    if SelectedHoldItem is TArtefactTranclucator then
      ((SelectedHoldItem as TArtefactTranclucator).Ship as TTranclucator).OwnerShip := nil;
    if PlayerHoldShip is TRuins then
    begin
      if PlayerHoldShip.NeedsEquipmentType(SelectedHoldItem.ItemType) then
      begin
        ShowMessageBoxGI(Self,FormatText1(LocalizedColorText('FormShip.RuinMoveItemInvalid'),TextHighlightColorTag,'<Item>',RemoveTextTagsW(SelectedHoldItem.GetDisplayName)),messagebox_cancel or messagebox_warning);
        Exit;
      end;
    end
    else if PlayerHoldShip is TTranclucator then
    begin
      if ((SelectedHoldItem.ItemType = item_fuel_tanks) or (SelectedHoldItem.ItemType = item_engine)) and PlayerHoldShip.NeedsEquipmentType(SelectedHoldItem.ItemType) then
      begin
        ShowMessageBoxGI(Self,FormatText1(LocalizedColorText('FormShip.TrancMoveItemInvalid'),TextHighlightColorTag,'<Item>',RemoveTextTagsW(SelectedHoldItem.GetDisplayName)),messagebox_cancel or messagebox_warning);
        Galaxy.PrimeIntegrityChecksum1(478);
        Exit;
      end;
    end
    else if SelectedHoldItem.ItemType = item_fuel_tanks then
    begin
      if PlayerHoldShip.GetFuelTanks = nil then
      begin
        if PlayerHoldShip is TRuins then
          Text := FormatText1(LocalizedColorText('FormShip.RuinMoveItemInvalid'),TextHighlightColorTag,'<Item>',RemoveTextTagsW(SelectedHoldItem.GetDisplayName))
        else Text := LocalizedText('FormShip.ThrowFuelTanksError');
        ShowMessageBoxGI(Self,Text,messagebox_cancel or messagebox_warning);
        Galaxy.PrimeIntegrityChecksum1(479);
        Exit;
      end;
    end
    else if SelectedHoldItem.ItemType = item_engine then
    begin
      if PlayerHoldShip.GetEngine = nil then
      begin
        if PlayerHoldShip is TRuins then
          Text := FormatText1(LocalizedColorText('FormShip.RuinMoveItemInvalid'),TextHighlightColorTag,'<Item>',RemoveTextTagsW(SelectedHoldItem.GetDisplayName))
        else Text := LocalizedText('FormShip.ThrowEngineError');
        ShowMessageBoxGI(Self,Text,messagebox_cancel or messagebox_warning);
        Galaxy.PrimeIntegrityChecksum1(480);
        Exit;
      end;
    end
    else if SelectedHoldItem.NoDropFlag > 0 then
    begin
      Galaxy.PrimeIntegrityChecksum1(481);
      Exit;
    end;
    if SelectedHoldItem is TWeapon then (SelectedHoldItem as TWeapon).Target := nil;
    SoundManager.PlaySound('Sound.Drop');
    if PlayerHoldShip.IsOnPlanet or (PlayerHoldShip.IsDockedToShip and (GetPlayer.RuinsMode = 0)) or
      ((GetPlayer.RuinsMode > 0) and ((GetPlayer.RuinsSavedDockedTo <> nil) or (GetPlayer.RuinsSavedPlanet <> nil))) then
    begin
      SelectedHoldItem.Free;
      SelectedHoldItem := nil;
    end
    else
      with PlayerHoldShip.CurrentStar do
      begin
        Items.Add(SelectedHoldItem);
        Angle := SeededRandomIntRange(0,360,PlayerHoldShip.CurrentStar.GenerationSeed * Galaxy.CurrentTurn * SelectedHoldItem.Id) * Pi / 180;
        SelectedHoldItem.Position.X := Sin(Angle) * 100 + PlayerHoldShip.Position.X;
        SelectedHoldItem.Position.Y := PlayerHoldShip.Position.Y - Cos(Angle) * 100;
        ActionResult := PlayerHoldShip.ScriptItemsAct(event_drop_stationary_item,SelectedHoldItem,nil,0);
        if SelectedHoldItem is TEquipmentWithActCode then
          ActionResult := RunItemConfigActionCode(SelectedHoldItem, event_drop_stationary_item,PlayerHoldShip,SelectedHoldItem,nil,ActionResult);
        if SelectedHoldItem.ScriptItem <> nil then
          ActionResult := TScriptItem(SelectedHoldItem.ScriptItem).RunActionCode(event_drop_stationary_item,PlayerHoldShip,SelectedHoldItem,nil,ActionResult);
        if ActionResult = 0 then
        begin
          SelectedHoldItem.GetGraphObject.SetPosition(SelectedHoldItem.Position);
          if DamageRadius * DamageRadius > Sqr(SelectedHoldItem.Position.X) + Sqr(SelectedHoldItem.Position.Y) then
          begin
            Effect := TWeaponSE.Create('Weapon.NoGraph',Classes.Point(0,0),0,-1);
            Effect.SetEndpoints(nil,SelectedHoldItem.GetGraphObject);
            Effect.SetHit(0,0,True,True);
            if TrailingFilmEffects = nil then TrailingFilmEffects := TEFilmEnd.Create;
            Entry := TrailingFilmEffects.AppendEntry;
            RetainSpaceObject(Entry.SceneObject,Effect);
            RetainSpaceObject(Entry.RelatedObject1,SelectedHoldItem.GetGraphObject);
            Items.Delete(Items.IndexOf(SelectedHoldItem));
            SelectedHoldItem.Free;
          end;
        end
        else
        begin
          Items.Delete(Items.IndexOf(SelectedHoldItem));
          if ActionResult < 0 then SelectedHoldItem.Free;
        end;
      end;
    SelectedHoldKind := hold_empty;
    SelectedHoldItem := nil;
    SetCursorByName('Main');
    RefreshShipView;
  end
  else
    case SelectedHoldKind of
      hold_goods:
        begin
          Quantity := SelectedGoodsQuantity;
          if SelectedGoodsQuantity > 1 then
          begin
            if not RemoteHoldVisible then
              if ShowCountDialog(Self,'GI,' + GetItemTypeBitmapPath(TItemType(SelectedGoodsIndex)),
                FormatText1(LocalizedText('FormShip.ThrowItem'),DialogHighlightColorTag,'<Name>',LowerCaseWideString(GetStackableItemTypeName(TItemType(SelectedGoodsIndex)))),
                0,SelectedGoodsQuantity,SelectedGoodsQuantity,0,Quantity,0,Quantity) <> 1 then Exit;
            if (Quantity < 1) or (Quantity > SelectedGoodsQuantity) then Exit;
          end;
          SoundManager.PlaySound('Sound.Drop');
          if (not PlayerHoldShip.IsOnPlanet and not PlayerHoldShip.IsDockedToShip) or
            ((GetPlayer.RuinsMode > 0) and (GetPlayer.RuinsSavedDockedTo = nil) and (GetPlayer.RuinsSavedPlanet = nil)) then
            with PlayerHoldShip.CurrentStar do
            begin
              Goods := TGoods.Create;
              Goods.Init(TItemType(SelectedGoodsIndex),Quantity);
              Goods.Cost := Round(Quantity / SelectedGoodsQuantity * SelectedGoodsCost);
              for I := 0 to 20 do
              begin
                Angle := SeededRandomIntRange(0,360,PlayerHoldShip.CurrentStar.GenerationSeed * Galaxy.CurrentTurn * (SelectedGoodsIndex + I)) * Pi / 180;
                Goods.Position.X := Sin(Angle) * 100 + PlayerHoldShip.Position.X;
                Goods.Position.Y := PlayerHoldShip.Position.Y - Cos(Angle) * 100;
                Index := 0;
                while Items.Count > Index do
                begin
                  Item := Items[Index];
                  if PointDistanceSquared(Item.Position,Goods.Position) < 100 then Break;
                  Inc(Index);
                end;
                if Items.Count <= Index then Break;
              end;
              Items.Add(Goods);
              Goods.GetGraphObject.SetPosition(Goods.Position);
            end;
          Dec(SelectedGoodsCost,Round(Quantity / SelectedGoodsQuantity * SelectedGoodsCost));
          Dec(SelectedGoodsQuantity,Quantity);
          if SelectedGoodsQuantity < 1 then
          begin
            SelectedHoldKind := hold_empty;
            SetCursorByName('Main');
            RefreshShipView;
          end;
        end;
    end;
  Galaxy.PrimeIntegrityChecksum1(482);
  RemoveEmptyPlayerHoldSlots;
  if not RemoteHoldVisible then
  begin
    ReopenRequested := True;
    PlayTransitionSounds := False;
    CloseClicked(nil);
  end;
end;
{ @end $6A4828 }

{ @routine $6A57E8 TfShip2_DropSelectedInArcade }
procedure TfShip2.DropSelectedInArcade;
var
  Item: TCountableItem;
  Goods: TGoods;
  Quantity: Integer;
begin
  if (SelectedHoldKind in [hold_equipment,hold_artefact]) and (SelectedHoldItem <> nil) and (SelectedHoldItem.NoDropFlag > 0) then
  begin
    ShowNoDropMessage(SelectedHoldItem.NoDropFlag);
    Exit;
  end;
  if (SelectedHoldKind = hold_equipment) and (SelectedHoldItem is TCountableItem) and (TCountableItem(SelectedHoldItem).StackCount > 1) then
  begin
    Quantity := TCountableItem(SelectedHoldItem).StackCount;
    if (ShowCountDialog(Self,'GI,' + GetShopItemIconName(SelectedHoldItem) + 's',
      FormatText1(LocalizedText('FormShip.ThrowItem'),DialogHighlightColorTag,'<Name>',LowerCaseWideString(GetStackableItemName(SelectedHoldItem))),
      0,Quantity,Quantity,0,Quantity,0,Quantity) <> 1) or (Quantity < 1) or (TCountableItem(SelectedHoldItem).StackCount < Quantity) then Exit;
    Item := TCountableItem(SelectedHoldItem).Split(Quantity);
    if ArcadeViewMode = 0 then ab_Item_Drop(PlayerArcadeShip,Item,100,150)
    else Item.Free;
    if TCountableItem(SelectedHoldItem).StackCount < 1 then
    begin
      SelectedHoldItem.Free;
      SelectedHoldItem := nil;
      SelectedHoldKind := hold_empty;
      SetCursorByName('Main');
      RefreshShipView;
    end;
    SoundManager.PlaySound('Sound.Drop');
  end
  else if (SelectedHoldKind = hold_equipment) or (SelectedHoldKind = hold_artefact) then
  begin
    if SelectedHoldItem is TArtefactTranclucator then
      ((SelectedHoldItem as TArtefactTranclucator).Ship as TTranclucator).OwnerShip := nil;
    if SelectedHoldItem.ItemType = item_fuel_tanks then
    begin
      if PlayerHoldShip.GetFuelTanks = nil then
      begin
        ShowMessageBoxGI(Self,LocalizedText('FormShip.ThrowFuelTanksError'),messagebox_cancel or messagebox_warning);
        Exit;
      end;
    end
    else if SelectedHoldItem.ItemType = item_engine then
      if PlayerHoldShip.GetEngine = nil then
      begin
        ShowMessageBoxGI(Self,LocalizedText('FormShip.ThrowEngineError'),messagebox_cancel or messagebox_warning);
        Exit;
      end;
    SoundManager.PlaySound('Sound.Drop');
    if ArcadeViewMode <> 0 then
    begin
      SelectedHoldItem.Free;
      SelectedHoldItem := nil;
    end
    else ab_Item_Drop(PlayerArcadeShip,SelectedHoldItem,100,150);
    SelectedHoldKind := hold_empty;
    SetCursorByName('Main');
    RefreshShipView;
  end
  else
    case SelectedHoldKind of
      hold_goods:
        begin
          Quantity := SelectedGoodsQuantity;
          if SelectedGoodsQuantity > 1 then
            if (ShowCountDialog(Self,'GI,' + GetItemTypeBitmapPath(TItemType(SelectedGoodsIndex)),
              FormatText1(LocalizedText('FormShip.ThrowItem'),DialogHighlightColorTag,'<Name>',LowerCaseWideString(GetStackableItemTypeName(TItemType(SelectedGoodsIndex)))),
              0,SelectedGoodsQuantity,SelectedGoodsQuantity,0,Quantity,0,Quantity) <> 1) or
              (Quantity < 1) or (Quantity > SelectedGoodsQuantity) then Exit;
          SoundManager.PlaySound('Sound.Drop');
          if ArcadeViewMode = 0 then
          begin
            Goods := TGoods.Create;
            Goods.Init(TItemType(SelectedGoodsIndex),Quantity);
            Goods.Cost := Round(Quantity / SelectedGoodsQuantity * SelectedGoodsCost);
            ab_Item_Drop(PlayerArcadeShip,Goods,100,150);
          end;
          Dec(SelectedGoodsCost,Round(Quantity / SelectedGoodsQuantity * SelectedGoodsCost));
          Dec(SelectedGoodsQuantity,Quantity);
          if SelectedGoodsQuantity < 1 then
          begin
            SelectedHoldKind := hold_empty;
            SetCursorByName('Main');
            RefreshShipView;
          end;
        end;
    end;
  BreakUiMessage;
end;
{ @end $6A57E8 }

{ @routine $6A5DB8 TfShip2_SpecialSlot1Clicked }
procedure TfShip2.SpecialSlot1Clicked(Sender: TObjectGI);
var
  I, Nodes: Integer;
  Text: WideString;
begin
  if GetPlayer.IsOnPlanet and (GetPlayer.CurrentPlanet.GetRelationLevelToShip(GetPlayer) <= relation_level_bad) and not GetPlayer.CurrentPlanet.IsMainPiratePlanet then
  begin
    if GetPlayer.CurrentPlanet.OwnerId = owner_pirate then
      ShowMessageBoxGI(Self,ReplaceColoredToken(LocalizedColorText('FormShip.SellOrBuyInPiratePlanetAndBadRelations'),'<Planet>',GetPlayer.CurrentPlanet.Name,TextHighlightColorTag),messagebox_cancel or messagebox_warning)
    else
      ShowMessageBoxGI(Self,ReplaceColoredToken(LocalizedColorText('FormShip.SellOrBuyInPlanetAndBadRelations'),'<Planet>',GetPlayer.CurrentPlanet.Name,TextHighlightColorTag),messagebox_cancel or messagebox_warning);
    Exit;
  end;
  Galaxy.CheckIntegrityChecksum1(493);
  if (SelectedHoldKind in [hold_equipment,hold_artefact]) and (SelectedHoldItem as TEquipment).NeedsRepair then
  begin
    if not GetPlayer.CanRepairEquipmentTech(SelectedHoldItem as TEquipment) then
    begin
      ShipStateChanged := True;
      ShowMessageBoxGI(Self,LocalizedText('FormShip.TooAdvancedForRepair'),messagebox_cancel or messagebox_info);
      RefreshShipView;
    end
    else if GetPlayer.CanRepairArtefactsAtLocation or
      (not (SelectedHoldItem is TArtefact) and
      (not (SelectedHoldItem is TWeapon) or (TWeapon(SelectedHoldItem).GetWeaponInfo.Availability <> availability_not_sold_node_repair))) then
    begin
      if (SelectedHoldItem as TEquipment).CalculateRepairCost > GetPlayer.Money then
      begin
        SoundManager.PlaySound('Sound.NoMoney');
        StartMoneyWarning;
        Exit;
      end;
      if (SelectedHoldItem is TWeapon) and (TWeapon(SelectedHoldItem).GetWeaponInfo.Availability = availability_not_sold_node_repair) then
      begin
        Nodes := Round((SelectedHoldItem as TEquipment).CalculateRepairCost * 0.0025);
        if Nodes = 0 then Nodes := 1;
        if GetPlayer.GetAvailableNodeCount(PlayerHoldShip) < Nodes then
        begin
          SoundManager.PlaySound('Sound.NoMoney');
          ShowMessageBoxGI(Self,FormatText1(LocalizedText('FormShip.RepairMsgNeedNode'),TextHighlightColorTag,'<NeedNode>',IntToStr(Nodes - GetPlayer.GetAvailableNodeCount(PlayerHoldShip))),messagebox_cancel);
          Exit;
        end;
        if ShowMessageBoxGI(Self,FormatText1(LocalizedText('FormShip.RepairMsgEnoughNode'),TextHighlightColorTag,'<NeedNode>',IntToStr(Nodes)),messagebox_ok or messagebox_cancel) <> messagebox_result_ok then Exit;
        GetPlayer.ConsumeAvailableNodes(Nodes,PlayerHoldShip);
      end;
      GetPlayer.SetMoney(GetPlayer.Money - (SelectedHoldItem as TEquipment).CalculateRepairCost);
      (SelectedHoldItem as TEquipment).Repair;
      ShipStateChanged := True;
      SoundManager.PlaySound('Sound.Repair');
      if SelectedHoldKind = hold_equipment then
      begin
        I := 0;
        while I < PlayerHoldShip.GetSlotCountForItemType(SelectedHoldItem.ItemType) do
        begin
          if PlayerHoldShip.FindEquippedItemInSlot(SelectedHoldItem.ItemType,I) = nil then Break;
          Inc(I);
        end;
        if I < PlayerHoldShip.GetSlotCountForItemType(SelectedHoldItem.ItemType) then
        begin
          if SelectedHoldItem is TWeapon then (SelectedHoldItem as TWeapon).Target := nil;
          PlayerHoldShip.Inventory.Add(SelectedHoldItem);
          (SelectedHoldItem as TEquipment).AssignedSlotData := ((SelectedHoldItem as TEquipment).AssignedSlotData and equipment_secondary_fire) or I;
          (SelectedHoldItem as TEquipment).EquippedFlag := 0;
          (SelectedHoldItem as TEquipment).Equip;
          SelectedHoldKind := hold_empty;
          SelectedHoldItem := nil;
        end;
      end
      else if SelectedHoldKind = hold_artefact then
        if not PlayerHoldShip.HasEquippedArtefactOfSameUseGroup(SelectedHoldItem) or Galaxy.AreDuplicateArtefactsEnabled then
        begin
          I := 0;
          while I < PlayerHoldShip.GetSlotCountForItemType(SelectedHoldItem.ItemType) do
          begin
            if PlayerHoldShip.FindEquippedItemInSlot(SelectedHoldItem.ItemType,I) = nil then Break;
            Inc(I);
          end;
          if I < PlayerHoldShip.GetSlotCountForItemType(SelectedHoldItem.ItemType) then
          begin
            PlayerHoldShip.Artefacts.Add(SelectedHoldItem);
            if (Integer((SelectedHoldItem as TEquipment).AssignedSlotData) >= PlayerHoldShip.GetSlotCountForItemType(SelectedHoldItem.ItemType)) or
              (PlayerHoldShip.FindEquippedItemInSlot(SelectedHoldItem.ItemType,Integer((SelectedHoldItem as TEquipment).AssignedSlotData)) <> nil) then
              (SelectedHoldItem as TEquipment).AssignedSlotData := I;
            (SelectedHoldItem as TEquipment).EquippedFlag := 0;
            (SelectedHoldItem as TEquipment).Equip;
            SelectedHoldKind := hold_empty;
            SelectedHoldItem := nil;
          end;
        end;
      Galaxy.PrimeIntegrityChecksum1(494);
      RefreshShipView;
    end
    else
    begin
      ShipStateChanged := True;
      Text := '';
      if PlayerHoldShip.DockedTo <> nil then
      begin
        if PlayerHoldShip.DockedTo.TypeNameOverrideKey <> '' then
          Text := LocalizedText('FormShip.NotLicenseForRepair' + PlayerHoldShip.DockedTo.TypeNameOverrideKey);
        if Text = '' then
          Text := LocalizedText('FormShip.NotLicenseForRepair' + ShipTypeNames[PlayerHoldShip.DockedTo.TypeId].Name);
      end
      else if PlayerHoldShip.CurrentPlanet <> nil then
        Text := LocalizedText('FormShip.NotLicenseForRepair' + OwnerInfo[PlayerHoldShip.CurrentPlanet.OwnerId].InternalName);
      if Text = '' then Text := LocalizedText('FormShip.NotLicenseForRepair');
      ShowMessageBoxGI(Self,Text,messagebox_cancel or messagebox_info);
      RefreshShipView;
    end;
  end;
  RemoveEmptyPlayerHoldSlots;
  ReopenRequested := True;
  PlayTransitionSounds := False;
  CloseClicked(nil);
end;
{ @end $6A5DB8 }

{ @routine $6A67E0 TfShip2_SpecialSlot2Clicked }
procedure TfShip2.SpecialSlot2Clicked(Sender: TObjectGI);
var
  Count, Price: Integer;
  Item: TItem;
  Event: TGalaxyEvent;
begin
  if (SelectedHoldKind in [hold_equipment,hold_artefact]) and (SelectedHoldItem <> nil) and (SelectedHoldItem.NoDropFlag > 0) then
  begin
    ShowNoDropMessage(SelectedHoldItem.NoDropFlag);
    Exit;
  end;
  if GetPlayer.IsOnPlanet and (GetPlayer.CurrentPlanet <> nil) and
    (GetPlayer.CurrentPlanet.GetRelationLevelToShip(GetPlayer) <= relation_level_bad) and not GetPlayer.CurrentPlanet.IsMainPiratePlanet then
  begin
    if GetPlayer.CurrentPlanet.OwnerId = owner_pirate then
      ShowMessageBoxGI(Self,ReplaceColoredToken(LocalizedColorText('FormShip.SellOrBuyInPiratePlanetAndBadRelations'),'<Planet>',GetPlayer.CurrentPlanet.Name,TextHighlightColorTag),messagebox_cancel or messagebox_warning)
    else
      ShowMessageBoxGI(Self,ReplaceColoredToken(LocalizedColorText('FormShip.SellOrBuyInPlanetAndBadRelations'),'<Planet>',GetPlayer.CurrentPlanet.Name,TextHighlightColorTag),messagebox_cancel or messagebox_warning);
    Exit;
  end;
  if SelectedHoldKind = hold_empty then Exit;
  Galaxy.CheckIntegrityChecksum1(495);
  if (SelectedHoldKind = hold_equipment) or (SelectedHoldKind = hold_artefact) then
  begin
    if PlayerHoldShip is TRuins then
    begin
      if PlayerHoldShip.NeedsEquipmentType(SelectedHoldItem.ItemType) then
      begin
        ShowMessageBoxGI(Self,FormatText1(LocalizedColorText('FormShip.RuinMoveItemInvalid'),TextHighlightColorTag,'<Item>',RemoveTextTagsW(SelectedHoldItem.GetDisplayName)),messagebox_cancel or messagebox_warning);
        Exit;
      end;
    end
    else if (PlayerHoldShip is TTranclucator) and
      ((SelectedHoldItem.ItemType = item_fuel_tanks) or (SelectedHoldItem.ItemType = item_engine)) and PlayerHoldShip.NeedsEquipmentType(SelectedHoldItem.ItemType) then
    begin
      ShowMessageBoxGI(Self,FormatText1(LocalizedColorText('FormShip.TrancMoveItemInvalid'),TextHighlightColorTag,'<Item>',RemoveTextTagsW(SelectedHoldItem.GetDisplayName)),messagebox_cancel or messagebox_warning);
      Exit;
    end;
    if (SelectedHoldItem is TArtefactTranclucator) and
      (ShowMessageBoxGI(Self,FormatText1(LocalizedColorText('FormShip.SellItemQuestion'),TextHighlightColorTag,'<Item>',SelectedHoldItem.GetDisplayName),messagebox_ok or messagebox_cancel or messagebox_question) = 2) then Exit;
    if (SelectedHoldItem is TCountableItem) and ((SelectedHoldItem as TCountableItem).StackCount > 1) then
    begin
      Count := (SelectedHoldItem as TCountableItem).StackCount;
      if (ShowCountDialog(Self,'GI,' + GetShopItemIconName(SelectedHoldItem) + 's',
        FormatText1(LocalizedText('FormShip.SellItem'),DialogHighlightColorTag,'<Name>',LowerCaseWideString(GetStackableItemName(SelectedHoldItem))),
        0,(SelectedHoldItem as TCountableItem).StackCount,(SelectedHoldItem as TCountableItem).StackCount,
        Round(SelectedHoldItem.CalculateResaleValue(GetPlayer.GetEffectiveSkillLevel(skill_trading)) / (SelectedHoldItem as TCountableItem).StackCount),
        Count,SelectedHoldItem.CalculateResaleValue(GetPlayer.GetEffectiveSkillLevel(skill_trading)),Count) <> 1) or
        (Count < 1) or (Count > (SelectedHoldItem as TCountableItem).StackCount) then Exit;
      Item := (SelectedHoldItem as TCountableItem).Split(Count);
      Price := Item.CalculateResaleValue(GetPlayer.GetEffectiveSkillLevel(skill_trading));
      GetPlayer.SetMoney(GetPlayer.Money + Price);
      Item.Free;
    end
    else
    begin
      Price := SelectedHoldItem.CalculateResaleValue(GetPlayer.GetEffectiveSkillLevel(skill_trading));
      GetPlayer.SetMoney(GetPlayer.Money + Price);
      if SelectedHoldItem is TCountableItem then (SelectedHoldItem as TCountableItem).StackCount := 0;
    end;
    if Price <> 0 then SoundManager.PlaySound('Sound.Sell');
    if not (SelectedHoldItem is TCountableItem) then
    begin
      Event := AddGalaxyEvent('PlayerSellsEquipment');
      Event.AddData(Ord(SelectedHoldItem.ItemType));
      Event.AddData(SelectedHoldItem.CalculateResaleValue(GetPlayer.GetEffectiveSkillLevel(skill_trading)));
      Event.AddData(SelectedHoldItem.Weight);
      Event.AddData(SelectedHoldItem.Id);
      if GetPlayer.CurrentPlanet <> nil then
      begin
        Event.AddData(0);
        Event.AddData(GetPlayer.CurrentPlanet.Id);
      end
      else if GetPlayer.DockedTo <> nil then
      begin
        Event.AddData(1);
        Event.AddData(GetPlayer.DockedTo.Id);
      end
      else
      begin
        Event.AddData(2);
        Event.AddData(0);
      end;
      Event.AddTextData(SelectedHoldItem.GetDisplayName);
      Event.AddTextData(SelectedHoldItem.GetCategoryConfigName);
    end;
    ShipStateChanged := True;
    if SelectedHoldItem is TWeapon then (SelectedHoldItem as TWeapon).Target := nil;
    if (SelectedHoldKind = hold_equipment) and (SelectedHoldItem.ItemType = item_hull) and ((SelectedHoldItem as THull).HullType = hull_special) then
    begin
      SelectedHoldItem.Free;
      SelectedHoldItem := nil;
    end
    else if (SelectedHoldItem.OwnerId in [owner_maloc..owner_gaal,owner_pirate]) and (SelectedHoldKind = hold_equipment) and
      (SelectedHoldItem.ItemType in [item_hull..item_custom_weapon]) and
      (not (SelectedHoldItem is TWeapon) or (TWeapon(SelectedHoldItem).GetWeaponInfo.Availability <> availability_not_sold_node_repair)) then
    begin
      RestoreTemporaryShopStock;
      if GetPlayer.CurrentPlanet <> nil then GetPlayer.CurrentPlanet.EquipmentShop.Add(SelectedHoldItem)
      else (GetPlayer.DockedTo as TRuins).EquipmentShop.Add(SelectedHoldItem);
      BuildTemporaryShopSlotGrid;
    end
    else if not (SelectedHoldItem is TCountableItem) or ((SelectedHoldItem as TCountableItem).StackCount = 0) then
    begin
      SelectedHoldItem.Free;
      SelectedHoldItem := nil;
    end;
    if (SelectedHoldItem = nil) or not (SelectedHoldItem is TCountableItem) or ((SelectedHoldItem as TCountableItem).StackCount = 0) then
    begin
      SelectedHoldItem := nil;
      SelectedHoldKind := hold_empty;
      SetCursorByName('Main');
    end;
    Galaxy.PrimeIntegrityChecksum1(496);
    RefreshShipView;
  end
  else
    case SelectedHoldKind of
      hold_goods:
        begin
          if GetPlayer.IsCargoGoodIllegalOnCurrentPlanet(SelectedGoodsIndex) and
            (ShowMessageBoxGI(Self,LanguageDataConfig.GetParamByPathOrMarker('FormGS.NotPermitGoods'),messagebox_ok or messagebox_cancel) <> messagebox_result_ok) then Exit;
          Count := SelectedGoodsQuantity;
          if SelectedGoodsQuantity > 1 then
            if (ShowCountDialog(Self,'GI,' + GetItemTypeBitmapPath(TItemType(SelectedGoodsIndex)),
              FormatText1(LocalizedText('FormShip.SellItem'),DialogHighlightColorTag,'<Name>',LowerCaseWideString(GoodsMarket[SelectedGoodsIndex].DisplayName)),
              0,SelectedGoodsQuantity,SelectedGoodsQuantity,GetPlayer.ShopGoodsSellPrice(SelectedGoodsIndex,nil),Count,1000000000,Count) <> 1) or
              (Count < 1) or (Count > SelectedGoodsQuantity) then Exit;
          ShipStateChanged := True;
          SoundManager.PlaySound('Sound.Sell');
          Inc(GetPlayer.CargoGoods[SelectedGoodsIndex].Count,SelectedGoodsQuantity);
          Inc(GetPlayer.CargoGoods[SelectedGoodsIndex].TotalCost,SelectedGoodsCost);
          GetPlayer.SellGoodsToLocation(SelectedGoodsIndex,Count);
          SelectedHoldKind := hold_empty;
          Galaxy.PrimeIntegrityChecksum1(497);
          SetCursorByName('Main');
          RefreshShipView;
        end;
    end;
  RemoveEmptyPlayerHoldSlots;
  ReopenRequested := True;
  PlayTransitionSounds := False;
  CloseClicked(nil);
end;
{ @end $6A67E0 }

{ @routine $6A750C TfShip2_AdvanceScriptVideo }
procedure TfShip2.AdvanceScriptVideo(Timer: TCallbackTimerIdGI; UserData: Cardinal);
var
  Progress: Double;
  Video: TxvidGI;
begin
  Progress := (timeGetTime - ScriptVideoStartedAt) / 30000;
  if Progress > 1 then Progress := 1;
  Video := GetByName('Film') as TxvidGI;
  Video.SetFramePosition(Round(749 * Progress));
  if Progress >= 1 then StopScriptVideo;
end;
{ @end $6A750C }

{ @routine $6A75BC TfShip2_StopScriptVideo }
function TfShip2.StopScriptVideo: Boolean;
var
  Video: TxvidGI;
begin
  Result := ScriptVideoTimer <> 0;
  if MusicEnabled and Result then
  begin
    MusicManager.StopImmediately;
    while MusicManager.IsPlaying do SysUtils.Sleep(1);
  end;
  if ScriptVideoTimer <> 0 then
  begin
    CancelCallbackTimer(ScriptVideoTimer);
    ScriptVideoTimer := 0;
  end;
  Video := GetByName('Film') as TxvidGI;
  Video.ImageClose;
  Video.SetActive(False);
  InvalidateViewport;
  ShipLoopSound.SetVolume(1);
end;
{ @end $6A75BC }

{ @routine $6A766C TfShip2_UseMouseUp }
procedure TfShip2.UseMouseUp(Sender: TObjectGI; KeyState: Cardinal; Point: TPoint);
var
  Text: WideString;
  Item: TItem;
  ActionResult: Integer;
begin
  if UsePanelSlideTimer <> 0 then Exit;
  if (GetPlayer = PlayerHoldShip) and (SelectedHoldKind in [hold_equipment,hold_artefact]) and
    (SelectedHoldItem.ScriptItem <> nil) and (TScriptItem(SelectedHoldItem.ScriptItem).OnUseText <> '') then
  begin
    Item := SelectedHoldItem;
    Galaxy.CheckIntegrityChecksum1(521);
    Galaxy.CheckIntegrityChecksum2(522);
    ReturnSelectedHoldEntry;
    ActionResult := RunItemUseCode(Item,PlayerHoldShip);
    if HasPendingScriptRequests or (ExitCode <> 0) then Exit;
    Galaxy.PrimeIntegrityChecksum1(523);
    Galaxy.PrimeIntegrityChecksum2(524);
    SetCursorByName('Main');
    if not GetByName('Film').Active then
    begin
      RefreshShipView;
      if ActionResult <> 1 then
      begin
        ShipStateChanged := True;
        ReopenRequested := True;
        PlayTransitionSounds := False;
      end;
      CloseClicked(nil);
    end;
    Exit;
  end;
  if (GetPlayer = PlayerHoldShip) and (SelectedHoldKind = hold_equipment) and
    (SelectedHoldItem.ItemType = item_misc) and ((SelectedHoldItem as TUselessItem).GetOnUseCodeText <> '') then
  begin
    Item := SelectedHoldItem;
    Galaxy.CheckIntegrityChecksum1(521);
    Galaxy.CheckIntegrityChecksum2(522);
    ReturnSelectedHoldEntry;
    ActionResult := RunItemUseCode(Item,PlayerHoldShip);
    if HasPendingScriptRequests or (ExitCode <> 0) then Exit;
    Galaxy.PrimeIntegrityChecksum1(523);
    Galaxy.PrimeIntegrityChecksum2(524);
    SetCursorByName('Main');
    RefreshShipView;
    if not GetByName('Film').Active then
    begin
      if ActionResult <> 1 then
      begin
        ShipStateChanged := True;
        ReopenRequested := True;
        PlayTransitionSounds := False;
      end;
      CloseClicked(nil);
    end;
    Exit;
  end;
  if (SelectedHoldKind = hold_equipment) and (SelectedHoldItem is TTreasureMap) then
  begin
    SoundManager.PlaySound('Sound.UseATranc');
    if GiResourceVariant = 1 then Text := (SelectedHoldItem as TTreasureMap).PreviewTablePage1
    else Text := (SelectedHoldItem as TTreasureMap).PreviewTablePage2;
    Galaxy.CheckIntegrityChecksum1(520);
    AddOrUpdatePlayerBubble(message_user_note,Galaxy.CurrentTurn,Text,(SelectedHoldItem as TTreasureMap).GetTargetPlanetName);
    MainPanel.RebuildMessageButtons(False);
    ReturnSelectedHoldEntry;
    ReopenRequested := True;
    PlayTransitionSounds := False;
    CloseClicked(nil);
  end;
  if (GetPlayer = PlayerHoldShip) and (SelectedHoldKind = hold_artefact) and
    (SelectedHoldItem is TArtefact) and ((SelectedHoldItem as TArtefact).GetOnUseCodeText <> '') then
  begin
    Item := SelectedHoldItem;
    Galaxy.CheckIntegrityChecksum1(521);
    Galaxy.CheckIntegrityChecksum2(522);
    ReturnSelectedHoldEntry;
    ActionResult := RunItemUseCode(Item,PlayerHoldShip);
    if HasPendingScriptRequests or (ExitCode <> 0) then Exit;
    Galaxy.PrimeIntegrityChecksum1(523);
    Galaxy.PrimeIntegrityChecksum2(524);
    if not GetByName('Film').Active then
    begin
      SetCursorByName('Main');
      RefreshShipView;
      if ActionResult <> 1 then
      begin
        ShipStateChanged := True;
        ReopenRequested := True;
        PlayTransitionSounds := False;
      end;
      CloseClicked(nil);
    end;
  end
  else if SelectedHoldKind = hold_artefact then
  begin
    RemoveEmptyPlayerHoldSlots;
    ReopenRequested := True;
    PlayTransitionSounds := False;
    CloseClicked(nil);
  end;
end;
{ @end $6A766C }

{ @routine $6A7B34 TfShip2_SpecialSlot3Clicked }
procedure TfShip2.SpecialSlot3Clicked(Sender: TObjectGI);
var
  Limit, Cost, Affordable, Amount: Integer;
  UnitPrice: Single;
  Cistern: TCistern;
  FuelTanks: TFuelTanks;
  Weapon: TWeapon;
  Text: WideString;
begin
  Galaxy.CheckIntegrityChecksum1(498);
  if (SelectedHoldKind = hold_equipment) and (SelectedHoldItem is TCistern) and
    ((SelectedHoldItem as TCistern).Fuel < (SelectedHoldItem as TCistern).Capacity) then
  begin
    Cistern := SelectedHoldItem as TCistern;
    Limit := Cistern.Capacity - Cistern.Fuel;
    if GetPlayer.IsOnPlanet then UnitPrice := CalculateFuelCost(1,GetPlayer.CurrentPlanet.OwnerId)
    else UnitPrice := CalculateFuelCost(1, owner_uninhabited);
    Affordable := Min(Limit,Trunc(GetPlayer.Money / UnitPrice));
    if Affordable <= 0 then
    begin
      SoundManager.PlaySound('Sound.NoMoney');
      StartMoneyWarning;
      Exit;
    end;
    Amount := Affordable;
    if IsVirtualKeyDown(VK_CONTROL) then
    begin
      Text := LocalizedText('FormShip.FuelAct') + #13#10 + DialogHighlightColorTag + LocalizedText('Items.Cistern.Name2') + EndColorTag;
      if ShowCountDialogWithFont(Self,'',Text,1,Limit,Affordable,UnitPrice,Limit,GetPlayer.Money,Amount,GetShopItemIconName(Cistern) + 's',SmallFontName) <> 1 then Exit;
    end;
    if GetPlayer.IsOnPlanet then Cost := CalculateRoundedFuelCost(Amount,GetPlayer.CurrentPlanet.OwnerId)
    else Cost := CalculateRoundedFuelCost(Amount, owner_uninhabited);
    if GetPlayer.Money < Cost then
    begin
      SoundManager.PlaySound('Sound.NoMoney');
      StartMoneyWarning;
      Exit;
    end;
    GetPlayer.SetMoney(GetPlayer.Money - Cost);
    Inc(Cistern.Fuel,Amount);
    Galaxy.PrimeIntegrityChecksum1(499);
    SoundManager.PlaySound('Sound.Buy');
    RefreshShipView;
    RemoveEmptyPlayerHoldSlots;
    ReopenRequested := True;
    PlayTransitionSounds := False;
    CloseClicked(nil);
  end
  else if (SelectedHoldKind = hold_equipment) and (SelectedHoldItem is TFuelTanks) and
    ((SelectedHoldItem as TFuelTanks).Fuel < (SelectedHoldItem as TFuelTanks).Capacity) then
  begin
    FuelTanks := SelectedHoldItem as TFuelTanks;
    Limit := FuelTanks.Capacity - FuelTanks.Fuel;
    if GetPlayer.IsOnPlanet then UnitPrice := CalculateFuelCost(1,GetPlayer.CurrentPlanet.OwnerId)
    else UnitPrice := CalculateFuelCost(1, owner_uninhabited);
    Affordable := Min(Limit,Trunc(GetPlayer.Money / UnitPrice));
    if Affordable <= 0 then
    begin
      SoundManager.PlaySound('Sound.NoMoney');
      StartMoneyWarning;
      Exit;
    end;
    Amount := Affordable;
    if IsVirtualKeyDown(VK_CONTROL) then
    begin
      Text := LocalizedText('FormShip.FuelAct') + #13#10 + DialogHighlightColorTag + FuelTanks.GetDisplayName + EndColorTag;
      if ShowCountDialogWithFont(Self,'',Text,1,Limit,Affordable,UnitPrice,Limit,GetPlayer.Money,Amount,GetShopItemIconName(FuelTanks) + 's',SmallFontName) <> 1 then Exit;
    end;
    if GetPlayer.IsOnPlanet then Cost := CalculateRoundedFuelCost(Amount,GetPlayer.CurrentPlanet.OwnerId)
    else Cost := CalculateRoundedFuelCost(Amount, owner_uninhabited);
    if GetPlayer.Money < Cost then
    begin
      SoundManager.PlaySound('Sound.NoMoney');
      StartMoneyWarning;
      Exit;
    end;
    GetPlayer.SetMoney(GetPlayer.Money - Cost);
    Inc(FuelTanks.Fuel,Amount);
    Galaxy.PrimeIntegrityChecksum1(500);
    SoundManager.PlaySound('Sound.Buy');
    RefreshShipView;
    RemoveEmptyPlayerHoldSlots;
    ReopenRequested := True;
    PlayTransitionSounds := False;
    CloseClicked(nil);
  end
  else
  begin
    if GetPlayer.IsOnPlanet and (GetPlayer.CurrentPlanet.GetRelationLevelToShip(GetPlayer) <= relation_level_bad) and not GetPlayer.CurrentPlanet.IsMainPiratePlanet then
    begin
      if GetPlayer.CurrentPlanet.OwnerId = owner_pirate then
        ShowMessageBoxGI(Self,ReplaceColoredToken(LocalizedColorText('FormShip.SellOrBuyInPiratePlanetAndBadRelations'),'<Planet>',GetPlayer.CurrentPlanet.Name,TextHighlightColorTag),messagebox_cancel or messagebox_warning)
      else
        ShowMessageBoxGI(Self,ReplaceColoredToken(LocalizedColorText('FormShip.SellOrBuyInPlanetAndBadRelations'),'<Planet>',GetPlayer.CurrentPlanet.Name,TextHighlightColorTag),messagebox_cancel or messagebox_warning);
      Exit;
    end;
    if (SelectedHoldKind = hold_equipment) and (SelectedHoldItem is TWeapon) and
      (TWeapon(SelectedHoldItem).GetWeaponInfo.ShotType in [shot_torpedo..shot_rocket]) and
      (TWeapon(SelectedHoldItem).Ammo < TWeapon(SelectedHoldItem).AmmoCapacity) then
    begin
      Weapon := SelectedHoldItem as TWeapon;
      Limit := Weapon.AmmoCapacity - Weapon.Ammo;
      UnitPrice := Galaxy.ScaleIntByTechLevel(10,100);
      Affordable := Min(Limit,Trunc(GetPlayer.Money / UnitPrice));
      if Affordable <= 0 then
      begin
        SoundManager.PlaySound('Sound.NoMoney');
        StartMoneyWarning;
        Exit;
      end;
      Amount := Affordable;
      if IsVirtualKeyDown(VK_CONTROL) then
      begin
        Text := LocalizedText('FormShip.MissileAct') + #13#10 + DialogHighlightColorTag + Weapon.GetDisplayName + EndColorTag;
        if ShowCountDialogWithFont(Self,'',Text,1,Limit,Affordable,UnitPrice,Limit,GetPlayer.Money,Amount,GetShopItemIconName(Weapon) + 's',SmallFontName) <> 1 then Exit;
      end;
      Cost := Round(Amount * UnitPrice);
      if GetPlayer.Money < Cost then
      begin
        SoundManager.PlaySound('Sound.NoMoney');
        StartMoneyWarning;
        Exit;
      end;
      GetPlayer.SetMoney(GetPlayer.Money - Cost);
      Inc(Weapon.Ammo,Amount);
      SoundManager.PlaySound('Sound.Buy');
      Cost := 0;
      while Cost < PlayerHoldShip.GetSlotCountForItemType(SelectedHoldItem.ItemType) do
      begin
        if PlayerHoldShip.FindEquippedItemInSlot(SelectedHoldItem.ItemType,Cost) = nil then Break;
        Inc(Cost);
      end;
      if Cost < PlayerHoldShip.GetSlotCountForItemType(SelectedHoldItem.ItemType) then
      begin
        if SelectedHoldItem is TWeapon then (SelectedHoldItem as TWeapon).Target := nil;
        PlayerHoldShip.Inventory.Add(SelectedHoldItem);
        (SelectedHoldItem as TEquipment).AssignedSlotData := ((SelectedHoldItem as TEquipment).AssignedSlotData and equipment_secondary_fire) or Cost;
        (SelectedHoldItem as TEquipment).EquippedFlag := 0;
        (SelectedHoldItem as TEquipment).Equip;
        SelectedHoldKind := hold_empty;
        SelectedHoldItem := nil;
      end;
      Galaxy.PrimeIntegrityChecksum1(501);
      RefreshShipView;
      RemoveEmptyPlayerHoldSlots;
      ReopenRequested := True;
      PlayTransitionSounds := False;
      CloseClicked(nil);
    end;
  end;
end;
{ @end $6A7B34 }

{ @routine $6A86D4 TfShip2_RepairAllClicked }
procedure TfShip2.RepairAllClicked(Sender: TObjectGI);
var
  I, Cost, NodeCost, Nodes: Integer;
  Item: TEquipment;
  Control: TObjectGI;
begin
  if not CanUseLocalStorage then Exit;
  if GetPlayer.IsOnPlanet and (GetPlayer.CurrentPlanet.GetRelationLevelToShip(GetPlayer) <= relation_level_bad) and not GetPlayer.CurrentPlanet.IsMainPiratePlanet then
  begin
    if GetPlayer.CurrentPlanet.OwnerId = owner_pirate then
      ShowMessageBoxGI(Self,ReplaceColoredToken(LocalizedColorText('FormShip.SellOrBuyInPiratePlanetAndBadRelations'),'<Planet>',GetPlayer.CurrentPlanet.Name,TextHighlightColorTag),messagebox_cancel or messagebox_warning)
    else
      ShowMessageBoxGI(Self,ReplaceColoredToken(LocalizedColorText('FormShip.SellOrBuyInPlanetAndBadRelations'),'<Planet>',GetPlayer.CurrentPlanet.Name,TextHighlightColorTag),messagebox_cancel or messagebox_warning);
    Exit;
  end;
  Cost := 0;
  NodeCost := 0;
  Nodes := 0;
  for I := 0 to PlayerHoldShip.Inventory.Count - 1 do
  begin
    Item := PlayerHoldShip.Inventory[I];
    if PlayerHoldShip.CanRepairEquipmentTech(Item) and (Item <> SelectedHoldItem) and
      ((Item.EquippedFlag <> 0) or (Item is THull)) and Item.NeedsRepair then
    begin
      if (Item is TWeapon) and (TWeapon(Item).GetWeaponInfo.Availability = availability_not_sold_node_repair) then
        Inc(NodeCost,Item.CalculateRepairCost)
      else Inc(Cost,Item.CalculateRepairCost);
    end;
  end;
  if Cost + NodeCost <= 0 then Exit;
  if not GetPlayer.CanRepairArtefactsAtLocation then NodeCost := 0;
  if GetPlayer.Money < Cost + NodeCost then
  begin
    SoundManager.PlaySound('Sound.NoMoney');
    StartMoneyWarning;
    Exit;
  end;
  Galaxy.CheckIntegrityChecksum1(502);
  if NodeCost > 0 then
  begin
    Nodes := Round(NodeCost * 0.0025);
    if Nodes = 0 then Nodes := 1;
    if GetPlayer.GetAvailableNodeCount(PlayerHoldShip) < Nodes then
    begin
      ShowMessageBoxGI(Self,FormatText1(LocalizedText('FormShip.RepairMsgAllNeedNode'),TextHighlightColorTag,'<NeedNode>',IntToStr(Nodes)),messagebox_cancel);
      Nodes := 0;
    end
    else if ShowMessageBoxGI(Self,FormatText1(LocalizedText('FormShip.RepairMsgEnoughNode'),TextHighlightColorTag,'<NeedNode>',IntToStr(Nodes)),messagebox_ok or messagebox_cancel) = messagebox_result_ok then
      GetPlayer.ConsumeAvailableNodes(Nodes,PlayerHoldShip)
    else Nodes := 0;
  end;
  if Nodes <> 0 then Inc(Cost,NodeCost);
  if Cost <= 0 then Exit;
  GetPlayer.SetMoney(GetPlayer.Money - Cost);
  for I := 0 to PlayerHoldShip.Inventory.Count - 1 do
  begin
    Item := PlayerHoldShip.Inventory[I];
    if PlayerHoldShip.CanRepairEquipmentTech(Item) and
      (not (Item is TWeapon) or (TWeapon(Item).GetWeaponInfo.Availability <> availability_not_sold_node_repair) or (Nodes <> 0)) and
      (Item <> SelectedHoldItem) and ((Item.EquippedFlag <> 0) or (Item is THull)) and Item.NeedsRepair then
    begin
      Item.Repair;
      if Item is THull then Control := GetByName('HullRepair')
      else if Item is TWeapon then Control := GetByName('S_Weapon_' + IntToStr(Integer(Item.AssignedSlotData) and EquipmentSlotIndexMask) + 'Repair')
      else Control := GetByName('S_' + ItemTypeNames[Item.ItemType] + '_' + IntToStr(Integer(Item.AssignedSlotData) and EquipmentSlotIndexMask) + 'Repair');
      if Control <> nil then
        with Control as TgaiGI do SetActive(True);
    end;
  end;
  ShipStateChanged := True;
  SoundManager.PlaySound('Sound.Repair');
  if SelectedHoldKind = hold_equipment then
  begin
    I := 0;
    while I < PlayerHoldShip.GetSlotCountForItemType(SelectedHoldItem.ItemType) do
    begin
      if PlayerHoldShip.FindEquippedItemInSlot(SelectedHoldItem.ItemType,I) = nil then Break;
      Inc(I);
    end;
    if I < PlayerHoldShip.GetSlotCountForItemType(SelectedHoldItem.ItemType) then
    begin
      if SelectedHoldItem is TWeapon then (SelectedHoldItem as TWeapon).Target := nil;
      PlayerHoldShip.Inventory.Add(SelectedHoldItem);
      (SelectedHoldItem as TEquipment).AssignedSlotData := ((SelectedHoldItem as TEquipment).AssignedSlotData and equipment_secondary_fire) or I;
      (SelectedHoldItem as TEquipment).EquippedFlag := 0;
      (SelectedHoldItem as TEquipment).Equip;
      SelectedHoldKind := hold_empty;
      SelectedHoldItem := nil;
    end;
  end
  else if SelectedHoldKind = hold_artefact then
    if not PlayerHoldShip.HasEquippedArtefactOfSameUseGroup(SelectedHoldItem) or Galaxy.AreDuplicateArtefactsEnabled then
    begin
      PlayerHoldShip.Artefacts.Add(SelectedHoldItem);
      (SelectedHoldItem as TEquipment).AssignedSlotData := 0;
      (SelectedHoldItem as TEquipment).EquippedFlag := 0;
      (SelectedHoldItem as TEquipment).Equip;
      SelectedHoldKind := hold_empty;
      SelectedHoldItem := nil;
    end;
  Galaxy.PrimeIntegrityChecksum1(503);
  RefreshShipView;
  RemoveEmptyPlayerHoldSlots;
  PlayServiceAnimations := True;
  ReopenRequested := True;
  PlayTransitionSounds := False;
  CloseClicked(nil);
end;
{ @end $6A86D4 }

{ @routine $6A9094 TfShip2_RepairAllMouseEnter }
procedure TfShip2.RepairAllMouseEnter(Sender: TObjectGI);
begin
  with GetByName('SC_RepareFull_But') as TGraphButtonGI do Self.HighlightRepairableEquipment := not Disabled;
  RefreshShipView;
end;
{ @end $6A9094 }

{ @routine $6A90F0 TfShip2_RepairAllMouseLeave }
procedure TfShip2.RepairAllMouseLeave(Sender: TObjectGI);
begin
  HighlightRepairableEquipment := False;
  RefreshShipView;
end;
{ @end $6A90F0 }

{ @routine $6A9100 TfShip2_LoadRockets }
procedure TfShip2.LoadRockets(Equipped: Boolean);
var
  I, Cost, Quantity: Integer;
  Item: TEquipment;
  Suffix: WideString;
  Event: TGalaxyEvent;
begin
  if not CanUseLocalStorage then Exit;
  if Equipped then
    with GetByName('LoadRocketsInSlots') do
      if not Active or not Parent.Active then Exit;
  if not Equipped then
    with GetByName('LoadRocketsInHold') do
      if not Active or not Parent.Active then Exit;
  if GetPlayer.IsOnPlanet and (GetPlayer.CurrentPlanet.GetRelationLevelToShip(GetPlayer) <= relation_level_bad) and not GetPlayer.CurrentPlanet.IsMainPiratePlanet then
  begin
    if GetPlayer.CurrentPlanet.OwnerId = owner_pirate then
      ShowMessageBoxGI(Self,ReplaceColoredToken(LocalizedColorText('FormShip.SellOrBuyInPiratePlanetAndBadRelations'),'<Planet>',GetPlayer.CurrentPlanet.Name,TextHighlightColorTag),messagebox_cancel or messagebox_warning)
    else
      ShowMessageBoxGI(Self,ReplaceColoredToken(LocalizedColorText('FormShip.SellOrBuyInPlanetAndBadRelations'),'<Planet>',GetPlayer.CurrentPlanet.Name,TextHighlightColorTag),messagebox_cancel or messagebox_warning);
    Exit;
  end;
  Cost := 0;
  for I := 0 to PlayerHoldShip.Inventory.Count - 1 do
  begin
    Item := PlayerHoldShip.Inventory[I];
    if (Equipped = Boolean(Item.EquippedFlag)) and (Item <> SelectedHoldItem) and (Item is TWeapon) and (Item as TWeapon).NeedsAmmo then
      Inc(Cost,(Item as TWeapon).CalculateAmmoRefillCost);
  end;
  if Equipped then Suffix := 'Slot' else Suffix := 'Hold';
  if Cost <= 0 then
  begin
    ShowMessageBoxGI(Self,LocalizedColorText('FormShip.ReloadAll.' + Suffix + '.NoItem'),messagebox_cancel or messagebox_warning);
    Exit;
  end;
  if GetPlayer.Money < Cost then
  begin
    ShowMessageBoxGI(Self,FormatText1(LocalizedColorText('FormShip.ReloadAll.' + Suffix + '.NoMoney'),TextHighlightColorTag,'<Money>',IntToStr(Cost)),messagebox_cancel or messagebox_warning);
    Exit;
  end;
  if ShowMessageBoxGI(Self,FormatText1(LocalizedColorText('FormShip.ReloadAll.' + Suffix + '.Confirm'),TextHighlightColorTag,'<Money>',IntToStr(Cost)),messagebox_ok or messagebox_cancel or messagebox_question) = 2 then Exit;
  if GetPlayer.Money < Cost then
  begin
    SoundManager.PlaySound('Sound.NoMoney');
    StartMoneyWarning;
    Exit;
  end;
  Galaxy.CheckIntegrityChecksum1(504);
  GetPlayer.SetMoney(GetPlayer.Money - Cost);
  Quantity := 0;
  for I := 0 to PlayerHoldShip.Inventory.Count - 1 do
  begin
    Item := PlayerHoldShip.Inventory[I];
    if (Equipped = Boolean(Item.EquippedFlag)) and (Item <> SelectedHoldItem) and (Item is TWeapon) and (Item as TWeapon).NeedsAmmo then
    begin
      Quantity := Quantity + (Item as TWeapon).AmmoCapacity - (Item as TWeapon).Ammo;
      (Item as TWeapon).Ammo := (Item as TWeapon).AmmoCapacity;
    end;
  end;
  Event := AddGalaxyEvent('PlayerBuysMissiles');
  Event.AddData(Cost);
  Event.AddData(Quantity);
  ShipStateChanged := True;
  SoundManager.PlaySound('Sound.Buy');
  if SelectedHoldKind = hold_equipment then
  begin
    I := 0;
    while I < PlayerHoldShip.GetSlotCountForItemType(SelectedHoldItem.ItemType) do
    begin
      if PlayerHoldShip.FindEquippedItemInSlot(SelectedHoldItem.ItemType,I) = nil then Break;
      Inc(I);
    end;
    if I < PlayerHoldShip.GetSlotCountForItemType(SelectedHoldItem.ItemType) then
    begin
      if SelectedHoldItem is TWeapon then (SelectedHoldItem as TWeapon).Target := nil;
      PlayerHoldShip.Inventory.Add(SelectedHoldItem);
      (SelectedHoldItem as TEquipment).AssignedSlotData := ((SelectedHoldItem as TEquipment).AssignedSlotData and equipment_secondary_fire) or I;
      (SelectedHoldItem as TEquipment).EquippedFlag := 0;
      (SelectedHoldItem as TEquipment).Equip;
      SelectedHoldKind := hold_empty;
      SelectedHoldItem := nil;
    end;
  end
  else if SelectedHoldKind = hold_artefact then
    if not PlayerHoldShip.HasEquippedArtefactOfSameUseGroup(SelectedHoldItem) or Galaxy.AreDuplicateArtefactsEnabled then
    begin
      PlayerHoldShip.Artefacts.Add(SelectedHoldItem);
      (SelectedHoldItem as TEquipment).AssignedSlotData := 0;
      (SelectedHoldItem as TEquipment).EquippedFlag := 0;
      (SelectedHoldItem as TEquipment).Equip;
      SelectedHoldKind := hold_empty;
      SelectedHoldItem := nil;
    end;
  Galaxy.PrimeIntegrityChecksum1(505);
  RefreshShipView;
  RemoveEmptyPlayerHoldSlots;
  PlayServiceAnimations := True;
  ReopenRequested := True;
  PlayTransitionSounds := False;
  CloseClicked(nil);
end;
{ @end $6A9100 }

{ @routine $6A9A38 TfShip2_ToggleAfterburner }
procedure TfShip2.ToggleAfterburner(Sender: TObjectGI);
begin
  Galaxy.CheckIntegrityChecksum1(506);
  PlayerHoldShip.AfterburnerActive := not PlayerHoldShip.AfterburnerActive;
  PlayerHoldShip.RefreshDerivedStats(True);
  Galaxy.PrimeIntegrityChecksum1(507);
  RefreshShipView;
  ShowShipPropertyInfo(GetByName('ForsageBut'));
  if PlayerHoldShip.AfterburnerActive then SoundManager.PlaySound('Sound.ForsageOn')
  else SoundManager.PlaySound('Sound.ForsageOff');
  if PlayerHoldShip.AfterburnerActive then
    ShowMessageBoxGI(Self,LanguageDataConfig.GetParamByPathOrMarker('FormShip.ForsageActivate'),messagebox_ok);
end;
{ @end $6A9A38 }

{ @routine $6A9BDC TfShip2_ShowItemInfo }
procedure TfShip2.ShowItemInfo;
var
  ReservedBeforeItem: Integer;
  Item: TEquipment;
  I: Integer;
  ReservedBeforeSlot: Integer;
  Slot, Count, Column, Row: Integer;
  Found, CanTake: Boolean;
  Hold: TPlayerHoldUnit;
  Animation: TgaiGI;
  Stored: PStorageEntry;
  CenterX, CenterY: Boolean;
  InfoWindow: TWindowGI;
  Position, CellSize: TPoint;
begin
  Found := False;
  CanTake := False;
  Animation := nil;
  Position := Classes.Point(0,0);
  CellSize := Classes.Point(0,0);
  CenterX := False;
  CenterY := False;
  if not Found then
  begin
    Count := PlayerHoldShip.GetSlotCountForItemType(item_custom_artefact);
    for Slot := 0 to Count - 1 do
    begin
      Item := PlayerHoldShip.FindEquippedItemInSlot(item_custom_artefact,Slot);
      if Item <> nil then
        with ArtefactSlotZones[Slot] do
          if HitTest(GetCursorPoint) then
          begin
            CenterX := True;
            Position := Classes.Point(HitTestBounds.Left + ClientSize.X div 2,HitTestBounds.Top + ClientSize.Y);
            ShowEquipmentInfo(Item,False);
            Found := True;
            CanTake := True;
            Break;
          end;
    end;
  end;
  if not Found then
    for I := 0 to 7 do
    begin
      Count := PlayerHoldShip.GetSlotCountForItemType(EquipmentSlotLayouts[I].ItemType);
      for Slot := 0 to Count - 1 do
      begin
        Item := PlayerHoldShip.FindEquippedItemInSlot(EquipmentSlotLayouts[I].ItemType,Slot);
        if Item = nil then Continue;
        with EquipmentSlotZones[I,Slot] do
          if HitTest(GetCursorPoint) then
          begin
            CenterX := True;
            Position := Classes.Point(HitTestBounds.Left + ClientSize.X div 2,HitTestBounds.Top + ClientSize.Y);
            ShowEquipmentInfo(Item,False);
            Found := True;
            CanTake := True;
            if AnimItem then Animation := EquipmentSlotAnimations[I,Slot];
            Break;
          end;
      end;
    end;
  if not Found then
    with GetByName('S_Hull_0z') as TZoneGI do
      if HitTest(GetCursorPoint) then
      begin
        CenterX := True;
        Position := Classes.Point(HitTestBounds.Left + ClientSize.X div 2,HitTestBounds.Top + ClientSize.Y);
        ShowEquipmentInfo(PlayerHoldShip.GetHull,False);
        Found := True;
        if IsHoldNormalShip then CanTake := True;
      end;
  if not Found and not RemoteHoldMode then
    for I := 0 to 5 do
    begin
      if HoldFirstIndex + I >= PlayerHoldEntries.Count then Hold := nil
      else Hold := PlayerHoldEntries[HoldFirstIndex + I];
      with HoldSlotZones[I] do
        if HitTest(GetCursorPoint) then
        begin
          CenterX := True;
          Position := Classes.Point(HitTestBounds.Left + ClientSize.X div 2,HitTestBounds.Top + ClientSize.Y);
          CellSize := ClientSize;
          if (Hold <> nil) and ((Hold.Kind = hold_equipment) or (Hold.Kind = hold_artefact)) then ShowEquipmentInfo(Hold.Item,False)
          else if (Hold <> nil) and (Hold.Kind = hold_goods) then ShowHoldGoodsInfo(Hold.GoodsIndex)
          else Continue;
          Found := True;
          CanTake := True;
          Break;
        end;
    end;
  if not Found and RemoteHoldMode then
    for Row := 0 to 10 do
    begin
      Column := 0;
      while Column < 5 do
      begin
        if RemoteHoldImages[Row * 5 + Column].ContainsPoint(GetCursorPoint) then
        begin
          CenterY := True;
          Position.X := -(670 + ExtraScreenWidth div 2);
          with RemoteHoldImages[Row * 5 + Column] do Position.Y := HitTestBounds.Top + ClientSize.Y div 2;
          I := FindPlayerHoldIndexByOrder(RemoteHoldFirstOrder + Column + Row * 5);
          if I >= 0 then
          begin
            Hold := PlayerHoldEntries[I];
            if (Hold <> nil) and ((Hold.Kind = hold_equipment) or (Hold.Kind = hold_artefact)) then ShowEquipmentInfo(Hold.Item,False)
            else if (Hold <> nil) and (Hold.Kind = hold_goods) then ShowHoldGoodsInfo(Hold.GoodsIndex)
            else Continue; { Native retries the same column for an unexpected hold entry kind. }
            Found := True;
            CanTake := True;
            Break;
          end;
        end;
        Inc(Column);
      end;
      if Column < 5 then Break;
    end;
  if not Found and StorageUpButton.Active then
    for I := 0 to StorageImageCount - 1 do
      if StorageImages[I].ContainsPoint(GetCursorPoint) then
      begin
        Slot := GetPlayer.FindStorageIndexByLocationAndSlot(GetLocalStorageOwner,StorageFirstSlot + I);
        if Slot >= 0 then
        begin
          Stored := GetPlayer.StorageEntries[Slot];
          CenterY := True;
          Position.X := 158;
          with GetByName('Storage_' + IntToStr(I) + 'i') as TImageGI do Position.Y := HitTestBounds.Top + ClientSize.Y div 2;
          if Stored.Item is TGoods then ShowStoredGoodsInfo(Stored.Item as TGoods)
          else ShowEquipmentInfo(Stored.Item,True);
          Found := True;
          CanTake := True;
        end;
      end;
  if (Position.X <> 0) or (Position.Y <> 0) then
  begin
    if ItemInfoWindow.Active then InfoWindow := ItemInfoWindow
    else InfoWindow := GetByName('InfoHull') as TWindowGI;
    if DynamicTipsPos then
    begin
      if CenterX then Dec(Position.X,InfoWindow.ClientSize.X div 2);
      if Position.X < 0 then Position.X := Abs(Position.X) - InfoWindow.ClientSize.X;
      if CenterY then
      begin
        Dec(Position.Y,InfoWindow.ClientSize.Y div 2);
        if Integer(GameScreenHeight) < Position.Y + InfoWindow.ClientSize.Y + 10 then
          Position.Y := Integer(GameScreenHeight) - InfoWindow.ClientSize.Y - 10;
      end
      else if Position.Y + InfoWindow.ClientSize.Y + 10 > Integer(GameScreenHeight) then
        Position.Y := Position.Y - CellSize.Y - InfoWindow.ClientSize.Y;
      InfoWindow.SetPosition(Position);
    end
    else InfoWindow.SetPosition(Classes.Point(10,10));
  end;
  if SelectedHoldKind = hold_empty then
  begin
    if CanTake then
    begin
      if not IsCursorImageSelected('Take') then SetCursorByName('Take');
    end
    else if not IsCursorImageSelected('Main') then SetCursorByName('Main');
  end;
  if not Found and (ItemInfoHideTimer = 0) then ShowEquipmentInfo(nil,False);
  if (Animation <> HoveredEquipmentAnimation) and (HoveredEquipmentAnimation <> nil) then
  begin
    HoveredEquipmentAnimation.StopAutoPlayback;
    HoveredEquipmentAnimation.UserState := HoveredEquipmentAnimation.SequenceFrame;
    HoveredEquipmentAnimation := nil;
  end;
  if (Animation <> HoveredEquipmentAnimation) and (Animation <> nil) then
  begin
    HoveredEquipmentAnimation := Animation;
    HoveredEquipmentAnimation.UpdateAutoGeometry;
    HoveredEquipmentAnimation.SetSequenceFrame(Min(Cardinal(HoveredEquipmentAnimation.UserState),HoveredEquipmentAnimation.SequenceFrameCount - 1));
    HoveredEquipmentAnimation.SetActive(True);
    HoveredEquipmentAnimation.RestartPlayback;
    TObjectGI(HoveredEquipmentAnimation.UserData).SetActive(False);
  end;
end;
{ @end $6A9BDC }

{ @routine $6AA480 TfShip2_ShowItemInfoTimer }
procedure TfShip2.ShowItemInfoTimer(Timer: TCallbackTimerIdGI; UserData: Cardinal);
begin
  if RightPanelSlideTimer = 0 then ShowItemInfo;
end;
{ @end $6AA480 }

{ @routine $6AA490 TfShip2_HideItemInfo }
procedure TfShip2.HideItemInfo(Timer: TCallbackTimerIdGI; UserData: Cardinal);
begin
  DisplayedItemKey := 0;
  if ItemInfoHideTimer <> 0 then
  begin
    CancelCallbackTimer(ItemInfoHideTimer);
    ItemInfoHideTimer := 0;
  end;
  GetByName('PII').SetActive(False);
  GetByName('InfoHull').SetActive(False);
  RefreshActionPanels(SelectedHoldKind,SelectedGoodsIndex,SelectedGoodsQuantity,SelectedGoodsCost,SelectedHoldItem,SelectedHoldOrigin);
end;
{ @end $6AA490 }

{ @routine $6AA534 TfShip2_LayoutItemInfo }
procedure TfShip2.LayoutItemInfo(Window: TWindowGI; Title, Text: TLabelGI; KeepMinimumHeight, WordWrap: Boolean; MinimumWidth: Integer);
var
  TextSize, WindowSize, TargetSize: TPoint;
  Attempts: Integer;
  TargetRatio, Ratio: Single;
  Borders: Windows.TRect;
begin
  TargetRatio := 1.6230366;
  Borders := Window.WorkSubRect;
  TargetSize := Window.AlignSizeToBorderTiles(Classes.Point(0, 0));
  Attempts := 100;
  while Attempts > 0 do
  begin
    Text.SetTextAlignX(text_x_center);
    Text.SetTextAlignY(text_y_center);
    Text.SetSize(Classes.Point(TargetSize.X - Borders.Left - Borders.Right, 1));
    if WordWrap then
    begin
      Text.SetWordWrapEnabled(True);
      Text.SetTextAlignX(text_x_left);
      Text.SetTextAlignY(text_y_fit_height);
    end
    else
    begin
      Text.SetWordWrapEnabled(False);
      Text.SetTextAlignX(text_x_fit_or_justify);
      Text.SetTextAlignY(text_y_fit_height);
    end;
    TextSize := Text.ClientSize;
    if KeepMinimumHeight then
      Window.SetSize(Classes.Point(TextSize.X + Borders.Left + Borders.Right, Max(TargetSize.Y, TextSize.Y + Borders.Top + Borders.Bottom)))
    else
      Window.SetSize(Classes.Point(TextSize.X + Borders.Left + Borders.Right, TextSize.Y + Borders.Top + Borders.Bottom));
    Window.UpdateAutoGeometry;
    WindowSize := Window.ClientSize;
    Ratio := WindowSize.X / WindowSize.Y;
    if Ratio - TargetRatio < -0.1 then Inc(TargetSize.X, 10)
    else if Ratio - TargetRatio > 0.1 then Inc(TargetSize.Y, 10)
    else Break;
    Dec(Attempts);
  end;
  Window.SetSize(Classes.Point(Max(MinimumWidth, Window.ClientSize.X), Window.ClientSize.Y));
  Window.UpdateAutoGeometry;
  Text.SetTextAlignX(text_x_center);
  Text.SetTextAlignY(text_y_font_center);
  Text.SetSize(Classes.Point(Window.ClientSize.X - Borders.Left - Borders.Right, Window.ClientSize.Y - Borders.Top - Borders.Bottom));
  Text.SetPosition(Borders.TopLeft);
  Title.SetSize(Classes.Point(Window.ClientSize.X - Window.WorkSubRect.Right - Title.LocalPosition.X - 15, Title.ClientSize.Y));
end;
{ @end $6AA534 }

{ @routine $6AA934 TfShip2_LayoutObjectInfo }
procedure TfShip2.LayoutObjectInfo(Window: TWindowGI; Title: TLabelGI; Left1, Right1, Left2, Right2, Left3, Right3, Left4, Right4, Left5, Right5, Left6, Right6, Left7, Right7, Left8, Right8: TLabelGI; Emblem: TObjectGI; KeepMinimumHeight: Boolean; MinimumWidth: Integer);
var
  Reserved: Integer; // Existing unknown four bytes.
  TargetRatio, Ratio: Single;
  TextSize, WindowSize, TargetSize: TPoint;
  Attempts: Integer;
  Borders: Windows.TRect;
  LeftWidth, RightWidth, TotalHeight, EmblemMargin, CenterX, CenterY, RowY: Integer;

  // @nested $6AA78C MeasurePair
  procedure MeasurePair(Left, Right: TLabelGI); // @addr $6AA78C @calls "0x006AA99B,0x006AA9A8,0x006AA9B5,0x006AA9C2,0x006AA9CF,0x006AA9DC,0x006AA9E9,0x006AA9F6" @note "Nested in LayoutObjectInfo; captures column widths, total height and row count."
  begin
    if (Left <> nil) and (Right <> nil) and Left.Active and Right.Active then
    begin
      Left.SetTextAlignX(text_x_fit_or_justify);
      Right.SetTextAlignX(text_x_fit_or_justify);
      LeftWidth := Max(LeftWidth, Left.ClientSize.X);
      RightWidth := Max(RightWidth, Right.ClientSize.X);
      Inc(TotalHeight, Max(Left.ClientSize.Y, Right.ClientSize.Y));
      Inc(Attempts);
    end;
  end;

  // @nested $6AA804 PlacePair
  procedure PlacePair(Left, Right: TLabelGI); // @addr $6AA804 @calls "0x006AAB49,0x006AAB56,0x006AAB63,0x006AAB70,0x006AAB7D,0x006AAB8A,0x006AAB97,0x006AABA4" @note "Nested in LayoutObjectInfo; captures window, border dimensions and accumulated row position."
  begin
    if (Left <> nil) and (Right <> nil) and Left.Active and Right.Active then
    begin
      CenterX := (Window.ClientSize.X - Borders.Left - Borders.Right) div 2 -
        (LeftWidth + RightWidth + EmblemMargin) div 2;
      CenterY := (Window.ClientSize.Y - Borders.Top - Borders.Bottom) div 2 - TotalHeight div 2;
      Left.SetPosition(Classes.Point(Borders.Left + CenterX + LeftWidth - Left.ClientSize.X, RowY + Borders.Top + CenterY));
      Right.SetPosition(Classes.Point(Borders.Left + CenterX + LeftWidth, RowY + Borders.Top + CenterY));
      Inc(RowY, Max(Left.ClientSize.Y, Right.ClientSize.Y));
      Inc(Attempts);
    end;
  end;

begin
  TargetRatio := 1.6230366;
  LeftWidth := 0;
  RightWidth := 0;
  TotalHeight := 0;
  RowY := 0;
  Attempts := 0;
  EmblemMargin := 0;
  if Emblem <> nil then EmblemMargin := Emblem.ClientSize.X div 2;
  Borders := Window.WorkSubRect;
  MeasurePair(Left1, Right1);
  MeasurePair(Left2, Right2);
  MeasurePair(Left3, Right3);
  MeasurePair(Left4, Right4);
  MeasurePair(Left5, Right5);
  MeasurePair(Left6, Right6);
  MeasurePair(Left7, Right7);
  MeasurePair(Left8, Right8);
  TargetSize := Window.AlignSizeToBorderTiles(Classes.Point(0, 0));
  Attempts := 100;
  while Attempts > 0 do
  begin
    TextSize := Classes.Point(LeftWidth + RightWidth + EmblemMargin, TotalHeight);
    if KeepMinimumHeight then
      Window.SetSize(Classes.Point(TextSize.X + Borders.Left + Borders.Right, Max(TargetSize.Y, TextSize.Y + Borders.Top + Borders.Bottom)))
    else
      Window.SetSize(Classes.Point(TextSize.X + Borders.Left + Borders.Right, TextSize.Y + Borders.Top + Borders.Bottom));
    Window.UpdateAutoGeometry;
    WindowSize := Window.ClientSize;
    Ratio := WindowSize.X / WindowSize.Y;
    if Ratio - TargetRatio < -0.1 then Inc(TargetSize.X, 10)
    else if Ratio - TargetRatio > 0.1 then Inc(TargetSize.Y, 10)
    else Break;
    Dec(Attempts);
  end;
  Window.SetSize(Classes.Point(Max(MinimumWidth, Window.ClientSize.X), Window.ClientSize.Y));
  Window.UpdateAutoGeometry;
  Attempts := 0;
  PlacePair(Left1, Right1);
  PlacePair(Left2, Right2);
  PlacePair(Left3, Right3);
  PlacePair(Left4, Right4);
  PlacePair(Left5, Right5);
  PlacePair(Left6, Right6);
  PlacePair(Left7, Right7);
  PlacePair(Left8, Right8);
  Title.SetSize(Classes.Point(Window.ClientSize.X - Window.WorkSubRect.Right - Title.LocalPosition.X - 15, Title.ClientSize.Y));
  if Emblem <> nil then
    Emblem.SetPosition(Classes.Point(Window.ClientSize.X + ItemRaceImagePosition.X, Window.ClientSize.Y + ItemRaceImagePosition.Y - GiScalePixels(5)));
end;
{ @end $6AA934 }

{ @routine $6AAC40 TfShip2_ShowEquipmentInfo }
procedure TfShip2.ShowEquipmentInfo(Item: TItem; FromStorage: Boolean);
const
  DurableTypes = [Low(TItemType)..High(TItemType)] - [item_food..item_narcotics, item_custom_artefact_no_wear, artefact_transmitter..artefact_tranclucator, artefact_black_hole..artefact_artefactor, item_hull, item_nodes..item_fuel_container, item_treasure_map..item_stackable_misc];
var
  Equipment: TEquipment;
  Origin: Integer;
  Text: WideString;
  SpecialHull: Boolean;
  Reserved9C, ReservedA0, ReservedA4: Integer;
  BarWidth, CapWidth, MinimumWidth: Integer;
begin
  Equipment := Item as TEquipment;
  if Equipment = nil then
  begin
    DisplayedItemKey := 0;
    if ItemInfoHideTimer <> 0 then
    begin
      CancelCallbackTimer(ItemInfoHideTimer);
      ItemInfoHideTimer := 0;
    end;
    ItemInfoHideTimer := ScheduleCallbackTimer(100,99999,HideItemInfo);
    if (GetPlayer = PlayerHoldShip) and (SelectedHoldKind in [hold_equipment,hold_artefact]) and not PreserveSpaceMusic and
      (SelectedHoldItem.ScriptItem <> nil) and (TScriptItem(SelectedHoldItem.ScriptItem).OnUseText <> '') then OpenUseSidePanel
    else if (GetPlayer = PlayerHoldShip) and (SelectedHoldKind = hold_artefact) and (SelectedHoldItem is TArtefact) and not PreserveSpaceMusic and
      ((SelectedHoldItem as TArtefact).GetOnUseCodeText <> '') then OpenUseSidePanel
    else if (GetPlayer = PlayerHoldShip) and (SelectedHoldKind = hold_equipment) and not PreserveSpaceMusic and
      (SelectedHoldItem.ItemType = item_misc) and ((SelectedHoldItem as TUselessItem).GetOnUseCodeText <> '') then OpenUseSidePanel
    else if (SelectedHoldKind = hold_equipment) and not PreserveSpaceMusic and (SelectedHoldItem.ItemType = item_treasure_map) then OpenUseSidePanel
    else CloseUseSidePanel;
  end
  else if DisplayedItemKey <> Integer(Item) then
  begin
    DisplayedItemKey := Integer(Item);
    UpdateInfoHint(0,0);
    SoundManager.PlaySound('Sound.ShipItemInfo');
    if Galaxy <> nil then
      if not Galaxy.Destroying and (GetPlayer <> nil) then
      begin
        if Item.ScriptItem <> nil then TScriptItem(Item.ScriptItem).RunActionCode(event_show_item_info,PlayerHoldShip,nil,nil,0);
        if Item is TEquipmentWithActCode then RunItemConfigActionCode(Item, event_show_item_info,PlayerHoldShip,nil,nil,0);
      end;
    if (GetPlayer = PlayerHoldShip) and (SelectedHoldKind in [hold_equipment,hold_artefact]) and not PreserveSpaceMusic and
      (SelectedHoldItem.ScriptItem <> nil) and (TScriptItem(SelectedHoldItem.ScriptItem).OnUseText <> '') then OpenUseSidePanel
    else if (GetPlayer = PlayerHoldShip) and (SelectedHoldKind = hold_artefact) and not PreserveSpaceMusic and (SelectedHoldItem is TArtefact) and
      ((SelectedHoldItem as TArtefact).GetOnUseCodeText <> '') then OpenUseSidePanel
    else if (GetPlayer = PlayerHoldShip) and (SelectedHoldKind = hold_equipment) and
      (SelectedHoldItem.ItemType = item_misc) and ((SelectedHoldItem as TUselessItem).GetOnUseCodeText <> '') then OpenUseSidePanel;
    if (GetPlayer = PlayerHoldShip) and (Item.ScriptItem <> nil) and (TScriptItem(Item.ScriptItem).OnUseText <> '') then OpenUseSidePanel
    else if (GetPlayer = PlayerHoldShip) and not PreserveSpaceMusic and (Item is TArtefact) and ((Item as TArtefact).GetOnUseCodeText <> '') then OpenUseSidePanel
    else if (GetPlayer = PlayerHoldShip) and not PreserveSpaceMusic and (Item.ItemType = item_misc) and ((Item as TUselessItem).GetOnUseCodeText <> '') then OpenUseSidePanel
    else if (Item.ItemType = item_treasure_map) and not PreserveSpaceMusic then OpenUseSidePanel;
    if ItemInfoHideTimer <> 0 then
    begin
      CancelCallbackTimer(ItemInfoHideTimer);
      ItemInfoHideTimer := 0;
    end;
    if FromStorage then Origin := 1 else Origin := 0;
    if (SelectedHoldKind = hold_empty) and (Item is TArtefact) then RefreshActionPanels(hold_artefact,Byte(Item.ItemType),0,0,Item,Origin)
    else if SelectedHoldKind = hold_empty then RefreshActionPanels(hold_equipment,Byte(Item.ItemType),0,0,Item,Origin)
    else RefreshActionPanels(SelectedHoldKind,SelectedGoodsIndex,SelectedGoodsQuantity,SelectedGoodsCost,SelectedHoldItem,SelectedHoldOrigin);
    SpecialHull := ((PlayerHoldShip is TRuins) or (PlayerHoldShip is TTranclucator) or (PlayerHoldShip is TKling)) and (PlayerHoldShip.GetHull = Equipment);
    if (Item.ItemType = item_hull) and not SpecialHull then
    begin
      EquipmentShopScreen.RefreshHullInfo(Self,Item as THull,Equipment.GetInfoText(TextHighlightColorTag,PlayerHoldShip),True);
      ItemInfoWindow.SetActive(False);
      GetByName('InfoHullImage').SetActive(False);
      if PlayerHoldShip.GetHull = Equipment then
      begin
        Text := PlayerHoldShip.GetShipPortraitImagePath;
        if Text <> '' then
          with GetByName('InfoHullImage') as TImageGI do
          begin
            SetActive(True);
            SetImagePath('GraphBuf');
            with GraphBufControl do
            begin
              SourceHasPerPixelAlpha := True;
              LoadGiByPathIntoGraphBuf(ExtractDelimitedPartW(Text,1,','),GraphBuf);
              if GraphBuf.Width >= GraphBuf.Height then
                GraphBuf.RescaleRgba(ClientSize.X,Round(ClientSize.X / GraphBuf.Width * GraphBuf.Height),5)
              else GraphBuf.RescaleRgba(Round(ClientSize.Y / GraphBuf.Height * GraphBuf.Width),ClientSize.Y,5);
            end;
            SetImageKindX(image_x_center);
            SetImageKindY(image_y_center);
            SetPosition(SubtractPoints(ShipScreen.ItemImageCenter,GetVisualCenter));
          end;
      end
      else
        with GetByName('InfoHullImage') as TImageGI do
        begin
          SetActive(True);
          ImageSourcePath := 'GI,' + GetShopItemIconName(Equipment) + 's';
          KindX := image_x_center;
          KindY := image_y_center;
          SetPosition(SubtractPoints(ShipScreen.ItemImageCenter,GetVisualCenter));
        end;
    end
    else
    begin
      ItemInfoWindow.SetActive(True);
      GetByName('InfoHull').SetActive(False);
      with ItemImage do
      begin
        SetActive(PlayerHoldShip.GetHull <> Equipment);
        if Active then
        begin
          SetImagePath('GI,' + GetShopItemIconName(Equipment) + 's');
          SetImageKindX(image_x_center);
          SetImageKindY(image_y_center);
          SetPosition(SubtractPoints(ShipScreen.ItemImageCenter,GetVisualCenter));
        end;
      end;
      with GetByName('InfoImage2') as TGraphBufGI do
      begin
        SetActive(PlayerHoldShip.GetHull = Equipment);
        if Active then
        begin
          Text := PlayerHoldShip.GetShipPortraitImagePath;
          SetActive(Text <> '');
          if Active then
          begin
            SourceHasPerPixelAlpha := True;
            LoadGiByPathIntoGraphBuf(ExtractDelimitedPartW(Text,1,','),GraphBuf);
            if GraphBuf.Width >= GraphBuf.Height then
              GraphBuf.RescaleRgba(ClientSize.X - 5,Round((ClientSize.X - 5) / GraphBuf.Width * GraphBuf.Height),5)
            else GraphBuf.RescaleRgba(Round((ClientSize.Y - 5) / GraphBuf.Height * GraphBuf.Width),ClientSize.Y - 5,5);
            SetImageKindX(image_x_center);
            SetImageKindY(image_y_center);
            SetPosition(SubtractPoints(ShipScreen.ItemImageCenter,GetVisualCenter));
          end;
        end;
      end;
      ItemNameLabel.SetText('');
      ItemNameLabel.SetText(WrapTextInColor(Equipment.GetDisplayName,InfoNameColorTag));
      ItemDescriptionLabel.SetText(Equipment.GetInfoText(TextHighlightColorTag,PlayerHoldShip));
      ItemSizeLabel.SetText(IntToStr(Equipment.Weight));
      ItemPriceLabel.SetText(IntToStr(Equipment.Cost));
      with ItemRaceImage do
      begin
        SetImagePath(GetFactionEmblemPath(Equipment.GetOwnerConfigName));
        SetImageKindX(image_x_center);
        SetImageKindY(image_y_center);
      end;
      if not (Equipment.ItemType in DurableTypes) and (Equipment.ItemType <> item_hull) then
      begin
        with GetByName('InfoDurable') as TImageGI do Parent.Parent.SetActive(False);
        MinimumWidth := 0;
      end
      else
      begin
        if Equipment is THull then BarWidth := Round(Sqrt(Equipment.Weight / HullBaseSize / Max(0.1,Equipment.GetFragilityFactor([]))) * 64)
        else BarWidth := Round(64 / Max(0.1,Equipment.GetFragilityFactor([])));
        BarWidth := Min(192,Max(32,BarWidth));
        with GetByName('InfoDurableLeft') as TImageGI do
        begin
          CapWidth := GetContentSize.X;
          MinimumWidth := 2 * CapWidth + BarWidth + LocalPosition.X + Parent.LocalPosition.X + 2 * Parent.Parent.LocalPosition.X;
        end;
        with GetByName('InfoDurable') as TImageGI do
        begin
          Parent.Parent.SetActive(True);
          Parent.Parent.SetSize(Classes.Point(2 * CapWidth + BarWidth,Parent.Parent.ClientSize.Y));
          Parent.SetSize(Classes.Point(BarWidth + 2,Parent.Parent.ClientSize.Y));
          if Equipment.ItemType = item_hull then
            SetPosition(Classes.Point(Round((Equipment as THull).HullPoints / (Equipment as THull).Weight * BarWidth) - (GetContentSize.X - 5),LocalPosition.Y))
          else SetPosition(Classes.Point(Round(BarWidth * (Equipment.ConditionPercent / 100)) - (GetContentSize.X - 5),LocalPosition.Y));
        end;
        with GetByName('InfoDurableRight') as TImageGI do
        begin
          SetPosition(Classes.Point(BarWidth + CapWidth - GetContentSize.X,LocalPosition.Y));
          Parent.SetPosition(Classes.Point(CapWidth,Parent.LocalPosition.Y));
          Parent.SetSize(Classes.Point(BarWidth + CapWidth,Parent.ClientSize.Y));
        end;
        with GetByName('InfoDurableBack') as TImageGI do
        begin
          SetPosition(Classes.Point(BarWidth + 1 - GetContentSize.X,LocalPosition.Y));
          Parent.SetSize(Classes.Point(BarWidth + CapWidth,Parent.ClientSize.Y));
        end;
      end;
      LayoutItemInfo(ItemInfoWindow,ItemNameLabel,ItemDescriptionLabel,True,True,MinimumWidth);
      ItemSizeLabel.SetPosition(Classes.Point(ItemSizeLabelPosition.X,ItemInfoWindow.ClientSize.Y + ItemSizeLabelPosition.Y));
      ItemPriceLabel.SetPosition(Classes.Point(ItemPriceLabelPosition.X,ItemInfoWindow.ClientSize.Y + ItemPriceLabelPosition.Y));
      ItemRaceImage.SetPosition(Classes.Point(ItemInfoWindow.ClientSize.X + ItemRaceImagePosition.X,ItemInfoWindow.ClientSize.Y + ItemRaceImagePosition.Y));
    end;
  end;
end;
{ @end $6AAC40 }

{ @routine $6ABECC TfShip2_ShowHoldGoodsInfo }
procedure TfShip2.ShowHoldGoodsInfo(Good: Byte);
var
  Changed: Boolean;
  Text: WideString;
begin
  UpdateInfoHint(0,0);
  Changed := False;
  if ItemInfoHideTimer <> 0 then
  begin
    CancelCallbackTimer(ItemInfoHideTimer);
    ItemInfoHideTimer := 0;
  end;
  if Good + 1 = DisplayedItemKey then Exit;
  DisplayedItemKey := Good + 1;
  if SelectedHoldKind = hold_empty then
    RefreshActionPanels(hold_goods,Good,PlayerHoldShip.CargoGoods[Good].Count,PlayerHoldShip.CargoGoods[Good].TotalCost,nil,0)
  else RefreshActionPanels(SelectedHoldKind,SelectedGoodsIndex,SelectedGoodsQuantity,SelectedGoodsCost,SelectedHoldItem,SelectedHoldOrigin);
  if not ItemInfoWindow.Active then Changed := True;
  ItemInfoWindow.SetActive(True);
  GetByName('InfoHull').SetActive(False);
  with GetByName('InfoImage') as TImageGI do
  begin
    if GetImagePath <> 'GI,' + GetItemTypeBitmapPath(TItemType(Good)) then Changed := True;
    ImageSourcePath := 'GI,' + GetItemTypeBitmapPath(TItemType(Good));
    KindX := image_x_center;
    KindY := image_y_center;
    SetPosition(SubtractPoints(ItemImageCenter,GetVisualCenter));
  end;
  Text := LocalizedText('Items.Goods.Text.' + IntToStr(Ord(TItemType(Good)) + 1));
  Text := Text + #13#10 + FormatText1(LocalizedText('FormShip.CostGoods'),TextHighlightColorTag,'<OldCost>',IntToStr(Round(PlayerHoldShip.GetAverageCargoCost(Good))));
  if (GetByName('InfoName') as TLabelGI).Text <> WrapTextInColor(GoodsMarket[Good].DisplayName,InfoNameColorTag) then Changed := True;
  if (GetByName('InfoText') as TLabelGI).Text <> Text then Changed := True;
  if (GetByName('InfoSize') as TLabelGI).Text <> IntToStr(PlayerHoldShip.CargoGoods[Good].Count) then Changed := True;
  if (GetByName('InfoPrice') as TLabelGI).Text <> IntToStr(PlayerHoldShip.CargoGoods[Good].TotalCost) then Changed := True;
  (GetByName('InfoName') as TLabelGI).Text := WrapTextInColor(GoodsMarket[Good].DisplayName,InfoNameColorTag);
  (GetByName('InfoText') as TLabelGI).Text := Text;
  (GetByName('InfoSize') as TLabelGI).Text := IntToStr(PlayerHoldShip.CargoGoods[Good].Count);
  (GetByName('InfoPrice') as TLabelGI).Text := IntToStr(PlayerHoldShip.CargoGoods[Good].TotalCost);
  with GetByName('EmRace') as TImageGI do
  begin
    if GetImagePath <> GetFactionEmblemPath(PlayerHoldShip.GetFactionNameKey) then Changed := True;
    ImageSourcePath := GetFactionEmblemPath(PlayerHoldShip.GetFactionNameKey);
    KindX := image_x_center;
    KindY := image_y_center;
  end;
  GetByName('InfoDurable').Parent.Parent.SetActive(False);
  LayoutItemInfo(ItemInfoWindow,ItemNameLabel,ItemDescriptionLabel,True,True,0);
  ItemSizeLabel.SetPosition(Classes.Point(ItemSizeLabelPosition.X,ItemInfoWindow.ClientSize.Y + ItemSizeLabelPosition.Y));
  ItemPriceLabel.SetPosition(Classes.Point(ItemPriceLabelPosition.X,ItemInfoWindow.ClientSize.Y + ItemPriceLabelPosition.Y));
  ItemRaceImage.SetPosition(Classes.Point(ItemInfoWindow.ClientSize.X + ItemRaceImagePosition.X,ItemInfoWindow.ClientSize.Y + ItemRaceImagePosition.Y));
  if Changed then SoundManager.PlaySound('Sound.ShipItemInfo');
end;
{ @end $6ABECC }

{ @routine $6AC6C8 TfShip2_ShowStoredGoodsInfo }
procedure TfShip2.ShowStoredGoodsInfo(Goods: TGoods);
var
  Text: WideString;
  AverageCost: Single;
begin
  UpdateInfoHint(0,0);
  if ItemInfoHideTimer <> 0 then
  begin
    CancelCallbackTimer(ItemInfoHideTimer);
    ItemInfoHideTimer := 0;
  end;
  if DisplayedItemKey = Integer(Goods) then Exit;
  DisplayedItemKey := Integer(Goods);
  if SelectedHoldKind = hold_empty then
    RefreshActionPanels(hold_goods,Byte(Goods.ItemType),Goods.Quantity,Goods.Cost,nil,0)
  else RefreshActionPanels(SelectedHoldKind,SelectedGoodsIndex,SelectedGoodsQuantity,SelectedGoodsCost,SelectedHoldItem,SelectedHoldOrigin);
  SoundManager.PlaySound('Sound.ShipItemInfo');
  GetByName('PII').SetActive(True);
  GetByName('InfoHull').SetActive(False);
  with GetByName('InfoImage') as TImageGI do
  begin
    ImageSourcePath := 'GI,' + GetItemTypeBitmapPath(Goods.ItemType);
    KindX := image_x_center;
    KindY := image_y_center;
    SetPosition(SubtractPoints(ItemImageCenter,GetVisualCenter));
  end;
  Text := LocalizedText('Items.Goods.Text.' + IntToStr(Ord(Goods.ItemType) + 1));
  if Goods.Quantity > 0 then AverageCost := Goods.Cost / Goods.Quantity
  else AverageCost := 0;
  Text := Text + #13#10 + FormatText1(LocalizedText('FormShip.CostGoods'),TextHighlightColorTag,'<OldCost>',IntToStr(Round(AverageCost)));
  (GetByName('InfoName') as TLabelGI).Text := WrapTextInColor(GoodsMarket[Ord(Goods.ItemType)].DisplayName,InfoNameColorTag);
  (GetByName('InfoText') as TLabelGI).Text := Text;
  (GetByName('InfoSize') as TLabelGI).Text := IntToStr(Goods.Quantity);
  (GetByName('InfoPrice') as TLabelGI).Text := IntToStr(Goods.Cost);
  with GetByName('EmRace') as TImageGI do
  begin
    ImageSourcePath := GetFactionEmblemPath(PlayerHoldShip.GetFactionNameKey);
    KindX := image_x_center;
    KindY := image_y_center;
  end;
  GetByName('InfoDurable').Parent.Parent.SetActive(False);
  LayoutItemInfo(ItemInfoWindow,ItemNameLabel,ItemDescriptionLabel,True,True,0);
  ItemSizeLabel.SetPosition(Classes.Point(ItemSizeLabelPosition.X,ItemInfoWindow.ClientSize.Y + ItemSizeLabelPosition.Y));
  ItemPriceLabel.SetPosition(Classes.Point(ItemPriceLabelPosition.X,ItemInfoWindow.ClientSize.Y + ItemPriceLabelPosition.Y));
  ItemRaceImage.SetPosition(Classes.Point(ItemInfoWindow.ClientSize.X + ItemRaceImagePosition.X,ItemInfoWindow.ClientSize.Y + ItemRaceImagePosition.Y));
end;
{ @end $6AC6C8 }

{ @routine $6ACCD8 TfShip2_RefreshMoneyWarning }
procedure TfShip2.RefreshMoneyWarning;
begin
  if MoneyWarningVisible and ((MoneyWarningTicks and 1) = 0) then
  begin
    GetByName('ADD_WarningMoney').SetActive(True);
    with GetByName('ADD_Money') as TLabelGI do
    begin
      SetTextColor(CurrentPixelFormat.PackRgbBytes(255,128,61));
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
{ @end $6ACCD8 }

{ @routine $6ACE10 TfShip2_StartMoneyWarning }
procedure TfShip2.StartMoneyWarning;
begin
  if MoneyWarningTimer <> 0 then
  begin
    CancelCallbackTimer(MoneyWarningTimer);
    MoneyWarningTimer := 0;
  end;
  MoneyWarningTimer := ScheduleCallbackTimer(100,100,AdvanceMoneyWarning);
  MoneyWarningVisible := True;
  MoneyWarningTicks := 6;
  RefreshMoneyWarning;
end;
{ @end $6ACE10 }

{ @routine $6ACE68 TfShip2_AdvanceMoneyWarning }
procedure TfShip2.AdvanceMoneyWarning(Timer: TCallbackTimerIdGI; UserData: Cardinal);
begin
  Dec(MoneyWarningTicks);
  if MoneyWarningTicks <= 0 then
  begin
    if MoneyWarningTimer <> 0 then
    begin
      CancelCallbackTimer(MoneyWarningTimer);
      MoneyWarningTimer := 0;
    end;
    MoneyWarningVisible := False;
  end;
  RefreshMoneyWarning;
end;
{ @end $6ACE68 }

{ @routine $6ACEA8 TfShip2_ShowNoDropMessage }
procedure TfShip2.ShowNoDropMessage(Code: Integer);
var
  Text: WideString;
  Options: Cardinal;
begin
  if Code = 1 then Text := LocalizedColorText('FormShip.NoDrop')
  else Text := LocalizedColorText('FormShip.NoDrop' + IntToWideString(Code));
  Options := 1;
  if CountDelimitedPartsW(Text,'|') > 1 then
  begin
    Options := ExtractDigitsToIntW(ExtractDelimitedPartW(Text,0,'|'));
    Text := ExtractDelimitedPartW(Text,1,'|');
  end;
  ShowMessageBoxGI(Self,Text,Options);
end;
{ @end $6ACEA8 }

{ @routine $6ACFB8 TfShip2_GateMouseEnter }
procedure TfShip2.GateMouseEnter(Sender: TObjectGI);
begin
  if (SelectedHoldKind = hold_equipment) and (SelectedHoldItem is THull) then CloseGate
  else if SelectedHoldKind <> hold_empty then OpenGate else CloseGate;
end;
{ @end $6ACFB8 }

{ @routine $6AD000 TfShip2_GateMouseLeave }
procedure TfShip2.GateMouseLeave(Sender: TObjectGI);
begin
  CloseGate;
end;
{ @end $6AD000 }

{ @routine $6AD008 TfShip2_OpenGate }
procedure TfShip2.OpenGate;
begin
  if GateSlideTimer <> 0 then
  begin
    CancelCallbackTimer(GateSlideTimer);
    GateSlideTimer := 0;
  end;
  GateSlideTimer := ScheduleCallbackTimer(20,20,SlideGateTimer,1);
  (GetByName('GateAnim') as TgaiGI).RestartPlayback;
end;
{ @end $6AD008 }

{ @routine $6AD07C TfShip2_CloseGate }
procedure TfShip2.CloseGate;
begin
  if GateSlideTimer <> 0 then
  begin
    CancelCallbackTimer(GateSlideTimer);
    GateSlideTimer := 0;
  end;
  GateSlideTimer := ScheduleCallbackTimer(20,20,SlideGateTimer,2);
end;
{ @end $6AD07C }

{ @routine $6AD0BC TfShip2_SlideGateTimer }
procedure TfShip2.SlideGateTimer(Timer: TCallbackTimerIdGI; UserData: Cardinal);
begin
  if UserData = 1 then
  begin
    Inc(GateSlideOffset,2);
    if GiScalePixels(20) <= GateSlideOffset then
    begin
      GateSlideOffset := GiScalePixels(20);
      if GateSlideTimer <> 0 then
      begin
        CancelCallbackTimer(GateSlideTimer);
        GateSlideTimer := 0;
      end;
    end;
  end
  else
  begin
    Dec(GateSlideOffset,2);
    if GateSlideOffset <= 0 then
    begin
      GateSlideOffset := 0;
      if GateSlideTimer <> 0 then
      begin
        CancelCallbackTimer(GateSlideTimer);
        GateSlideTimer := 0;
      end;
    end;
  end;
  with GetByName('GateLeft') do SetPosition(Classes.Point(Self.GateLeftRestLeft - Self.GateSlideOffset,LocalPosition.Y));
  with GetByName('GateRight') do SetPosition(Classes.Point(Self.GateRightRestLeft + Self.GateSlideOffset,LocalPosition.Y));
end;
{ @end $6AD0BC }

{ @routine $6AD1D0 TfShip2_GateMouseUp }
procedure TfShip2.GateMouseUp(Sender: TObjectGI; KeyState: Cardinal; Point: TPoint);
begin
  DropSelectedOutside(Sender,KeyState,Point);
end;
{ @end $6AD1D0 }

{ @routine $6AD1F8 TfShip2_UseMouseEnter }
procedure TfShip2.UseMouseEnter(Sender: TObjectGI);
begin
  if SelectedHoldKind <> hold_empty then OpenUsePanel else CloseUsePanel;
end;
{ @end $6AD1F8 }

{ @routine $6AD210 TfShip2_UseMouseLeave }
procedure TfShip2.UseMouseLeave(Sender: TObjectGI);
begin
  CloseUsePanel;
end;
{ @end $6AD210 }

{ @routine $6AD218 TfShip2_OpenUsePanel }
procedure TfShip2.OpenUsePanel;
begin
  if UseSlideTimer <> 0 then
  begin
    CancelCallbackTimer(UseSlideTimer);
    UseSlideTimer := 0;
  end;
  UseSlideTimer := ScheduleCallbackTimer(20,20,SlideUseTimer,1);
  (GetByName('UseAnim') as TgaiGI).RestartPlayback;
end;
{ @end $6AD218 }

{ @routine $6AD288 TfShip2_CloseUsePanel }
procedure TfShip2.CloseUsePanel;
begin
  if UseSlideTimer <> 0 then
  begin
    CancelCallbackTimer(UseSlideTimer);
    UseSlideTimer := 0;
  end;
  UseSlideTimer := ScheduleCallbackTimer(20,20,SlideUseTimer,2);
end;
{ @end $6AD288 }

{ @routine $6AD2C8 TfShip2_SlideUseTimer }
procedure TfShip2.SlideUseTimer(Timer: TCallbackTimerIdGI; UserData: Cardinal);
begin
  if UserData = 1 then
  begin
    Inc(UseSlideOffset,2);
    if GiScalePixels(20) <= UseSlideOffset then
    begin
      UseSlideOffset := GiScalePixels(20);
      if UseSlideTimer <> 0 then
      begin
        CancelCallbackTimer(UseSlideTimer);
        UseSlideTimer := 0;
      end;
    end;
  end
  else
  begin
    Dec(UseSlideOffset,2);
    if UseSlideOffset <= 0 then
    begin
      UseSlideOffset := 0;
      if UseSlideTimer <> 0 then
      begin
        CancelCallbackTimer(UseSlideTimer);
        UseSlideTimer := 0;
      end;
    end;
  end;
  with GetByName('UseLeft') do SetPosition(Classes.Point(Self.UseLeftRestLeft - Self.UseSlideOffset,LocalPosition.Y));
  with GetByName('UseRight') do SetPosition(Classes.Point(Self.UseRightRestLeft + Self.UseSlideOffset,LocalPosition.Y));
end;
{ @end $6AD2C8 }

{ @routine $6AD3D8 TfShip2_OpenUseSidePanel }
procedure TfShip2.OpenUseSidePanel;
begin
  if UsePanelSlideTimer <> 0 then
  begin
    CancelCallbackTimer(UsePanelSlideTimer);
    UsePanelSlideTimer := 0;
  end;
  if IsHoldNormalShip then
    UsePanelSlideTimer := ScheduleCallbackTimer(20,20,SlideUsePanelTimer,1);
end;
{ @end $6AD3D8 }

{ @routine $6AD424 TfShip2_CloseUseSidePanel }
procedure TfShip2.CloseUseSidePanel;
begin
  if UsePanelSlideTimer <> 0 then
  begin
    CancelCallbackTimer(UsePanelSlideTimer);
    UsePanelSlideTimer := 0;
  end;
  UsePanelSlideTimer := ScheduleCallbackTimer(20,20,SlideUsePanelTimer,2);
end;
{ @end $6AD424 }

{ @routine $6AD464 TfShip2_SlideUsePanelTimer }
procedure TfShip2.SlideUsePanelTimer(Timer: TCallbackTimerIdGI; UserData: Cardinal);
var Panel: TPanelGI;
begin
  Panel := GetByName('UsePanel') as TPanelGI;
  if UserData = 1 then
  begin
    Inc(UsePanelSlideOffset,6);
    if UsePanelSlideOffset >= Panel.ClientSize.X then
    begin
      UsePanelSlideOffset := Panel.ClientSize.X;
      if UsePanelSlideTimer <> 0 then
      begin
        CancelCallbackTimer(UsePanelSlideTimer);
        UsePanelSlideTimer := 0;
      end;
    end;
  end
  else
  begin
    Dec(UsePanelSlideOffset,6);
    if UsePanelSlideOffset <= 0 then
    begin
      UsePanelSlideOffset := 0;
      if UsePanelSlideTimer <> 0 then
      begin
        CancelCallbackTimer(UsePanelSlideTimer);
        UsePanelSlideTimer := 0;
      end;
    end;
  end;
  Panel.SetPosition(Classes.Point(Panel.ClientSize.X - UsePanelSlideOffset,Panel.LocalPosition.Y));
end;
{ @end $6AD464 }

{ @routine $6AD530 TfShip2_OpenSpecialSlot1 }
procedure TfShip2.OpenSpecialSlot1;
begin
  if SpecialSlot1Timer <> 0 then
  begin
    CancelCallbackTimer(SpecialSlot1Timer);
    SpecialSlot1Timer := 0;
  end;
  SpecialSlot1Timer := ScheduleCallbackTimer(20,20,AnimateSpecialSlot1,1);
  TgaiGI(GetByName('SC_Slot1_Anim')).RestartPlayback;
  (GetByName('SC_Slot1_But') as TGraphButtonGI).UpCallback := SpecialSlot1Clicked;
end;
{ @end $6AD530 }

{ @routine $6AD5E8 TfShip2_CloseSpecialSlot1 }
procedure TfShip2.CloseSpecialSlot1;
begin
  if SpecialSlot1Timer <> 0 then
  begin
    CancelCallbackTimer(SpecialSlot1Timer);
    SpecialSlot1Timer := 0;
  end;
  SpecialSlot1Timer := ScheduleCallbackTimer(20,20,AnimateSpecialSlot1,2);
  (GetByName('SC_Slot1_But') as TGraphButtonGI).UpCallback := nil;
end;
{ @end $6AD5E8 }

{ @routine $6AD66C TfShip2_AnimateSpecialSlot1 }
procedure TfShip2.AnimateSpecialSlot1(Timer: TCallbackTimerIdGI; UserData: Cardinal);
var Animation: TgaiGI;
begin
  Animation := GetByName('SC_Slot1_Anim') as TgaiGI;
  if UserData = 1 then
  begin
    Animation.SetSequenceFrame(Min(Animation.SequenceFrame + 1,Animation.SequenceFrameCount - 1));
    if Animation.SequenceFrameCount - 1 = Animation.SequenceFrame then
    begin
      Animation.StopAutoPlayback;
      if SpecialSlot1Timer <> 0 then
      begin
        CancelCallbackTimer(SpecialSlot1Timer);
        SpecialSlot1Timer := 0;
      end;
    end;
  end
  else
  begin
    Animation.SetSequenceFrame(Max(Animation.SequenceFrame - 1,0));
    if Animation.SequenceFrame = 0 then
    begin
      Animation.StopAutoPlayback;
      if SpecialSlot1Timer <> 0 then
      begin
        CancelCallbackTimer(SpecialSlot1Timer);
        SpecialSlot1Timer := 0;
      end;
    end;
  end;
end;
{ @end $6AD66C }

{ @routine $6AD748 TfShip2_OpenSpecialSlot2 }
procedure TfShip2.OpenSpecialSlot2;
begin
  if SpecialSlot2Timer <> 0 then
  begin
    CancelCallbackTimer(SpecialSlot2Timer);
    SpecialSlot2Timer := 0;
  end;
  SpecialSlot2Timer := ScheduleCallbackTimer(20,20,AnimateSpecialSlot2,1);
  TgaiGI(GetByName('SC_Slot2_Anim')).RestartPlayback;
  (GetByName('SC_Slot2_But') as TGraphButtonGI).UpCallback := SpecialSlot2Clicked;
end;
{ @end $6AD748 }

{ @routine $6AD800 TfShip2_CloseSpecialSlot2 }
procedure TfShip2.CloseSpecialSlot2;
begin
  if SpecialSlot2Timer <> 0 then
  begin
    CancelCallbackTimer(SpecialSlot2Timer);
    SpecialSlot2Timer := 0;
  end;
  SpecialSlot2Timer := ScheduleCallbackTimer(20,20,AnimateSpecialSlot2,2);
  (GetByName('SC_Slot2_But') as TGraphButtonGI).UpCallback := nil;
end;
{ @end $6AD800 }

{ @routine $6AD884 TfShip2_AnimateSpecialSlot2 }
procedure TfShip2.AnimateSpecialSlot2(Timer: TCallbackTimerIdGI; UserData: Cardinal);
var Animation: TgaiGI;
begin
  Animation := GetByName('SC_Slot2_Anim') as TgaiGI;
  if UserData = 1 then
  begin
    Animation.SetSequenceFrame(Min(Animation.SequenceFrame + 1,Animation.SequenceFrameCount - 1));
    if Animation.SequenceFrameCount - 1 = Animation.SequenceFrame then
    begin
      Animation.StopAutoPlayback;
      if SpecialSlot2Timer <> 0 then
      begin
        CancelCallbackTimer(SpecialSlot2Timer);
        SpecialSlot2Timer := 0;
      end;
    end;
  end
  else
  begin
    Animation.SetSequenceFrame(Max(Animation.SequenceFrame - 1,0));
    if Animation.SequenceFrame = 0 then
    begin
      Animation.StopAutoPlayback;
      if SpecialSlot2Timer <> 0 then
      begin
        CancelCallbackTimer(SpecialSlot2Timer);
        SpecialSlot2Timer := 0;
      end;
    end;
  end;
end;
{ @end $6AD884 }

{ @routine $6AD960 TfShip2_OpenSpecialSlot3 }
procedure TfShip2.OpenSpecialSlot3;
begin
  if SpecialSlot3Timer <> 0 then
  begin
    CancelCallbackTimer(SpecialSlot3Timer);
    SpecialSlot3Timer := 0;
  end;
  SpecialSlot3Timer := ScheduleCallbackTimer(20,20,AnimateSpecialSlot3,1);
  TgaiGI(GetByName('SC_Slot3_Anim')).RestartPlayback;
  (GetByName('SC_Slot3_But') as TGraphButtonGI).UpCallback := SpecialSlot3Clicked;
end;
{ @end $6AD960 }

{ @routine $6ADA18 TfShip2_CloseSpecialSlot3 }
procedure TfShip2.CloseSpecialSlot3;
begin
  if SpecialSlot3Timer <> 0 then
  begin
    CancelCallbackTimer(SpecialSlot3Timer);
    SpecialSlot3Timer := 0;
  end;
  SpecialSlot3Timer := ScheduleCallbackTimer(20,20,AnimateSpecialSlot3,2);
  (GetByName('SC_Slot3_But') as TGraphButtonGI).UpCallback := nil;
end;
{ @end $6ADA18 }

{ @routine $6ADA9C TfShip2_AnimateSpecialSlot3 }
procedure TfShip2.AnimateSpecialSlot3(Timer: TCallbackTimerIdGI; UserData: Cardinal);
var Animation: TgaiGI;
begin
  Animation := GetByName('SC_Slot3_Anim') as TgaiGI;
  if UserData = 1 then
  begin
    Animation.SetSequenceFrame(Min(Animation.SequenceFrame + 1,Animation.SequenceFrameCount - 1));
    if Animation.SequenceFrameCount - 1 = Animation.SequenceFrame then
    begin
      Animation.StopAutoPlayback;
      if SpecialSlot3Timer <> 0 then
      begin
        CancelCallbackTimer(SpecialSlot3Timer);
        SpecialSlot3Timer := 0;
      end;
    end;
  end
  else
  begin
    Animation.SetSequenceFrame(Max(Animation.SequenceFrame - 1,0));
    if Animation.SequenceFrame = 0 then
    begin
      Animation.StopAutoPlayback;
      if SpecialSlot3Timer <> 0 then
      begin
        CancelCallbackTimer(SpecialSlot3Timer);
        SpecialSlot3Timer := 0;
      end;
    end;
  end;
end;
{ @end $6ADA9C }

{ @routine $6ADB78 TfShip2_StorageDownClicked }
procedure TfShip2.StorageDownClicked(Sender: TObjectGI);
begin
  if StorageSlideTimer <> 0 then
  begin
    CancelCallbackTimer(StorageSlideTimer);
    StorageSlideTimer := 0;
  end;
  StorageSlideTimer := ScheduleCallbackTimer(20,20,SlideStorageTimer,1);
  StorageUpButton.SetActive(True);
  (GetByName('SC_Down') as TGraphButtonGI).SetActive(False);
end;
{ @end $6ADB78 }

{ @routine $6ADBF8 TfShip2_StorageUpClicked }
procedure TfShip2.StorageUpClicked(Sender: TObjectGI);
begin
  if StorageSlideTimer <> 0 then
  begin
    CancelCallbackTimer(StorageSlideTimer);
    StorageSlideTimer := 0;
  end;
  StorageSlideTimer := ScheduleCallbackTimer(20,20,SlideStorageTimer,2);
  StorageUpButton.SetActive(False);
  (GetByName('SC_Down') as TGraphButtonGI).SetActive(True);
end;
{ @end $6ADBF8 }

{ @routine $6ADC78 TfShip2_SlideStorageTimer }
procedure TfShip2.SlideStorageTimer(Timer: TCallbackTimerIdGI; UserData: Cardinal);
var Panel: TPanelGI;
begin
  Panel := GetByName('SC_Storage_Panel') as TPanelGI;
  if UserData = 1 then
  begin
    Inc(StorageSlideOffset, StorageImageCount);
    if StoragePanelRestTop - StoragePanelSlideHeight <= StorageSlideOffset then
    begin
      StorageSlideOffset := StoragePanelRestTop - StoragePanelSlideHeight;
      if StorageSlideTimer <> 0 then
      begin
        CancelCallbackTimer(StorageSlideTimer);
        StorageSlideTimer := 0;
      end;
    end;
  end
  else
  begin
    Dec(StorageSlideOffset, StorageImageCount);
    if StorageSlideOffset <= 0 then
    begin
      StorageSlideOffset := 0;
      if StorageSlideTimer <> 0 then
      begin
        CancelCallbackTimer(StorageSlideTimer);
        StorageSlideTimer := 0;
      end;
    end;
  end;
  Panel.SetPosition(Classes.Point(Panel.LocalPosition.X,StoragePanelSlideHeight + StorageSlideOffset));
  PostMouseMoveMessage;
end;
{ @end $6ADC78 }

{ @routine $6ADD6C TfShip2_RefreshStorageView }
procedure TfShip2.RefreshStorageView;
var I, Index: Integer; Entry: PStorageEntry;
begin
  for I := 0 to StorageImageCount - 1 do
  begin
    Index := GetPlayer.FindStorageIndexByLocationAndSlot(GetLocalStorageOwner,StorageFirstSlot + I);
    if Index < 0 then
    begin
      with StorageImages[I] do
      begin
        SetImagePath('');
        LeftButtonUpCallback := StorageItemMouseUp;
      end;
    end
    else
    begin
      Entry := GetPlayer.StorageEntries[Index];
      with StorageImages[I] do
      begin
        if Entry.Item is TGoods then SetImagePath('GI,' + Entry.Item.GetBitmapResourceName)
        else
        begin
          SetImagePath('GI,' + GetShopItemIconName(Entry.Item) + 's');
          if Entry.Item = ScriptUseItem then SetImagePath('');
        end;
        SetImageKindX(image_x_center);
        SetImageKindY(image_y_center);
        LeftButtonUpCallback := StorageItemMouseUp;
      end;
    end;
  end;
  with GetByName('Storage_Up') as TGraphButtonGI do
  begin
    SetDisabled(Self.StorageFirstSlot <= 0);
    UpCallback := ScrollStorageUp;
  end;
  with GetByName('Storage_Down') as TGraphButtonGI do
  begin
    SetDisabled(((StorageImageCount - 3 + Self.StorageFirstSlot) div 3) * 3 > Max(0,(GetPlayer.GetStorageSlotExtent(Self.GetLocalStorageOwner) div 3) * 3 - 3));
    UpCallback := ScrollStorageDown;
  end;
end;
{ @end $6ADD6C }

{ @routine $6ADFE4 TfShip2_ScrollStorageUp }
procedure TfShip2.ScrollStorageUp(Sender: TObjectGI);
begin
  StorageFirstSlot := Max(0,StorageFirstSlot - 3);
  RefreshStorageView;
end;
{ @end $6ADFE4 }

{ @routine $6AE000 TfShip2_ScrollStorageDown }
procedure TfShip2.ScrollStorageDown(Sender: TObjectGI);
var Limit: Integer;
begin
  StorageFirstSlot := ((StorageFirstSlot + 3) div 3) * 3;
  Limit := Max(0, (GetPlayer.GetStorageSlotExtent(GetLocalStorageOwner) div 3) * 3 - 3);
  if StorageFirstSlot > Limit then StorageFirstSlot := Limit;
  RefreshStorageView;
end;
{ @end $6AE000 }

{ @routine $6AE05C TfShip2_StorageItemMouseUp }
procedure TfShip2.StorageItemMouseUp(Sender: TObjectGI; KeyState: Cardinal; Point: TPoint);
var
  Entry: PStorageEntry;
  Count, Slot, Index: Integer;
  Item: TItem;
begin
  if not StorageUpButton.Active then StorageUpButton.SetActive(True);
  if (SelectedHoldKind in [hold_equipment,hold_artefact]) and (SelectedHoldItem <> nil) and
    (SelectedHoldItem.NoDropFlag > 0) and (SelectedHoldOrigin <> 1) then
  begin
    ShowNoDropMessage(SelectedHoldItem.NoDropFlag);
    Exit;
  end;
  Slot := ExtractDigitsToIntW(Sender.ControlName) + StorageFirstSlot;
  Index := GetPlayer.FindStorageIndexByLocationAndSlot(GetLocalStorageOwner,Slot);
  if (Index >= 0) and (SelectedHoldKind = hold_empty) and (GetPlayer <> PlayerHoldShip) and
    (PStorageEntry(GetPlayer.StorageEntries[Index]).Item.NoDropFlag > 0) then Exit;
  Galaxy.CheckIntegrityChecksum1(510);
  if (SelectedHoldKind <> hold_empty) and (SelectedHoldOrigin = 0) then RemoveEmptyPlayerHoldSlots;
  if (SelectedHoldKind = hold_equipment) and (SelectedHoldItem is TCountableItem) and
    (TCountableItem(SelectedHoldItem).StackCount >= 1) then
  begin
    Count := TCountableItem(SelectedHoldItem).StackCount;
    if not RemoteHoldVisible and (SelectedHoldOrigin = 0) and (Count > 1) then
      if ShowCountDialog(Self,'GI,' + GetShopItemIconName(SelectedHoldItem) + 's',
        FormatText1(LocalizedText('FormShip.StorageItem'),DialogHighlightColorTag,'<Name>',LowerCaseWideString(GetStackableItemName(SelectedHoldItem))),
        0,Count,Count,0,Count,0,Count) <> 1 then
      begin
        Galaxy.PrimeIntegrityChecksum1(515);
        Exit;
      end;
    if (Count < 1) or (TCountableItem(SelectedHoldItem).StackCount < Count) then
    begin
      Galaxy.PrimeIntegrityChecksum1(515);
      Exit;
    end;
    Item := (SelectedHoldItem as TCountableItem).Split(Count);
    GetPlayer.MergeItemIntoPlayerStorage(Item,GetLocalStorageOwner,Slot);
    if TCountableItem(SelectedHoldItem).StackCount < 1 then
    begin
      SelectedHoldItem.Free;
      SelectedHoldItem := nil;
      SelectedHoldKind := hold_empty;
      Galaxy.PrimeIntegrityChecksum1(511);
      RefreshShipView;
      UpdateActionCursor(True);
    end;
    ReturnSelectedHoldEntry;
    SoundManager.PlaySound('Sound.SlotPut');
  end
  else if (SelectedHoldKind = hold_equipment) or (SelectedHoldKind = hold_artefact) then
  begin
    if PlayerHoldShip is TRuins then
    begin
      if PlayerHoldShip.NeedsEquipmentType(SelectedHoldItem.ItemType) then
      begin
        ShowMessageBoxGI(Self,FormatText1(LocalizedColorText('FormShip.RuinMoveItemInvalid'),TextHighlightColorTag,'<Item>',RemoveTextTagsW(SelectedHoldItem.GetDisplayName)),messagebox_cancel or messagebox_warning);
        Galaxy.PrimeIntegrityChecksum1(515);
        Exit;
      end;
    end
    else if (PlayerHoldShip is TTranclucator) and
      ((SelectedHoldItem.ItemType = item_fuel_tanks) or (SelectedHoldItem.ItemType = item_engine)) and PlayerHoldShip.NeedsEquipmentType(SelectedHoldItem.ItemType) then
    begin
      ShowMessageBoxGI(Self,FormatText1(LocalizedColorText('FormShip.TrancMoveItemInvalid'),TextHighlightColorTag,'<Item>',RemoveTextTagsW(SelectedHoldItem.GetDisplayName)),messagebox_cancel or messagebox_warning);
      Galaxy.PrimeIntegrityChecksum1(515);
      Exit;
    end;
    if (SelectedHoldItem is THull) and (SelectedHoldOrigin = 0) then
    begin
      if Index >= 0 then
      begin
        Entry := GetPlayer.StorageEntries[Index];
        if not (Entry.Item is THull) then
        begin
          Galaxy.PrimeIntegrityChecksum1(510);
          Exit;
        end;
        GetPlayer.StorageEntries.Delete(Index);
        SelectedHoldKind := hold_equipment;
        SelectedHoldOrigin := 1;
        SelectedHoldSlot := Slot;
        SelectedHoldUsesDisplayOrder := False;
        SelectedHoldItem := Entry.Item;
        Entry.LocationOwner := nil;
        Entry.Item := nil;
        Dispose(Entry);
        HullMouseDown(nil,0,Classes.Point(0,0));
      end;
      Galaxy.PrimeIntegrityChecksum1(512);
      Exit;
    end;
    if SelectedHoldItem is TArtefactTranclucator then
      ((SelectedHoldItem as TArtefactTranclucator).Ship as TTranclucator).OwnerShip := nil;
    SoundManager.PlaySound('Sound.SlotPut');
    SelectedHoldKind := hold_empty;
    GetPlayer.AddItemToPlayerStorage(SelectedHoldItem,GetLocalStorageOwner,Slot);
    Galaxy.PrimeIntegrityChecksum1(513);
    RefreshShipView;
    UpdateActionCursor(True);
  end
  else
    case SelectedHoldKind of
      hold_goods:
        begin
          Count := SelectedGoodsQuantity;
          if not RemoteHoldVisible and (SelectedHoldOrigin = 0) and (Count > 1) then
            if ShowCountDialog(Self,'GI,' + GetItemTypeBitmapPath(TItemType(SelectedGoodsIndex)),
              FormatText1(LocalizedText('FormShip.StorageItem'),DialogHighlightColorTag,'<Name>',LowerCaseWideString(GetStackableItemTypeName(TItemType(SelectedGoodsIndex)))),
              0,SelectedGoodsQuantity,SelectedGoodsQuantity,0,Count,0,Count) <> 1 then
            begin
              Galaxy.PrimeIntegrityChecksum1(515);
              Exit;
            end;
          if (Count < 1) or (Count > SelectedGoodsQuantity) then
          begin
            Galaxy.PrimeIntegrityChecksum1(515);
            Exit;
          end;
          SoundManager.PlaySound('Sound.SlotPut');
          GetPlayer.AddGoodsToPlayerStorage(SelectedGoodsIndex,Count,Round(Count / SelectedGoodsQuantity * SelectedGoodsCost),GetLocalStorageOwner,Slot);
          Dec(SelectedGoodsCost,Round(Count / SelectedGoodsQuantity * SelectedGoodsCost));
          Dec(SelectedGoodsQuantity,Count);
          if SelectedGoodsQuantity < 1 then
          begin
            SelectedHoldKind := hold_empty;
            Galaxy.PrimeIntegrityChecksum1(513);
            RefreshShipView;
            UpdateActionCursor(True);
          end;
          ReturnSelectedHoldEntry;
        end;
    else
      if (Index >= 0) and (SelectedHoldKind = hold_empty) then
      begin
        Entry := GetPlayer.StorageEntries[Index];
        GetPlayer.StorageEntries.Delete(Index);
        if Entry.Item is TGoods then
        begin
          SelectedHoldKind := hold_goods;
          SelectedHoldOrigin := 1;
          SelectedHoldSlot := Slot;
          SelectedHoldUsesDisplayOrder := False;
          SelectedGoodsIndex := Byte(Entry.Item.ItemType);
          SelectedGoodsQuantity := (Entry.Item as TGoods).Quantity;
          SelectedGoodsCost := (Entry.Item as TGoods).Cost;
          Entry.Item.Free;
        end
        else if Entry.Item is TArtefact then
        begin
          SelectedHoldKind := hold_artefact;
          SelectedHoldOrigin := 1;
          SelectedHoldSlot := Slot;
          SelectedHoldUsesDisplayOrder := False;
          SelectedHoldItem := Entry.Item;
        end
        else
        begin
          SelectedHoldKind := hold_equipment;
          SelectedHoldOrigin := 1;
          SelectedHoldSlot := Slot;
          SelectedHoldUsesDisplayOrder := False;
          SelectedHoldItem := Entry.Item;
        end;
        Entry.LocationOwner := nil;
        Entry.Item := nil;
        Dispose(Entry);
        Galaxy.PrimeIntegrityChecksum1(514);
        UpdateActionCursor(True);
        PlayerHoldShip.ScriptItemsAct(event_reenter_form,nil,nil,0);
        RefreshShipView;
        SoundManager.PlaySound('Sound.SlotGet');
        Exit;
      end
      else
      begin
        Galaxy.PrimeIntegrityChecksum1(515);
        Exit;
      end
    end;
  GetPlayer.CloseVacantStorageSlot(GetLocalStorageOwner,Slot + 1);
  Galaxy.CheckIntegrityChecksum1(515);
  if not RemoteHoldVisible then
  begin
    ShipStateChanged := True;
    ReopenRequested := True;
    PlayTransitionSounds := False;
    CloseClicked(nil);
  end;
end;
{ @end $6AE05C }

{ @routine $6AEB80 TfShip2_CreateShipInfoImage }
function TfShip2.CreateShipInfoImage(Sender: TLabelGI; Item: PFontObjectEC): TObjectGI;
begin
  Result := TImageGI.Create(Sender);
  with Result as TImageGI do
  begin
    ImageSourcePath := 'GI,Bm.FormShip2.' + GiResourceSuffix + 'AI_' + IntToStr(Cardinal(Item.ObjectId));
    KindX := image_x_left;
  end;
end;
{ @end $6AEB80 }

{ @routine $6AF064 TfShip2_BuildAdditionalInfoPanel }
procedure TfShip2.BuildAdditionalInfoPanel;
var
  Panel: TPanelScrollBarGI;
  Height: Integer;
  I, Kind, Turn: Integer;
  ProgramIndex: TProgramIndex;
  Name, SeriesName, TypeName, CountText, Text, ChargesText, Description, Title: WideString;
  Series: TDominatorSeries;
  Info: PCustomShipInfo;
  Block: TBlockParEC;

  // @nested $6AEC7C AddLine
  procedure AddLine(Icon: Integer; Text, Hint: WideString; Data: Integer); // @addr $6AEC7C @calls "0x006AF1F4,0x006AF318,0x006AF3E4,0x006AF4B8,0x006AF618,0x006AF6B2,0x006AF9A4,0x006AFA2B,0x006AFD25" Nested helper captures the panel, accumulated height and Self.
  var
    LabelControl: TLabelGI;
  begin
    LabelControl := TLabelGI.Create(Panel);
    LabelControl.SetFontName(SmallFontName);
    LabelControl.SetPosition(Classes.Point(0,Height));
    LabelControl.SetSize(Classes.Point(Panel.ClientSize.X,1));
    LabelControl.SetTextAlignX(text_x_left);
    LabelControl.SetTextAlignY(text_y_fit_height);
    LabelControl.SetWordWrapEnabled(True);
    if GiResourceVariant = 1 then
      LabelControl.SetText('<Object=' + IntToStr(Icon) + ',' + IntToStr(21) + ',' + IntToStr(17) + ',0>' + ReplaceAllWideString(Text,'<br>',#13#10))
    else
      LabelControl.SetText('<Object=' + IntToStr(Icon) + ',' + IntToStr(25) + ',' + IntToStr(20) + ',0>' + ReplaceAllWideString(Text,'<br>',#13#10));
    LabelControl.SetTextColor(CurrentPixelFormat.PackRgbBytes(0,0,0));
    LabelControl.SetTextAlignY(text_y_font_center);
    LabelControl.SetPositionModeW(True);
    LabelControl.CreateEmbeddedControl := CreateShipInfoImage;
    LabelControl.MouseEnterCallback := ShowShipPropertyInfo;
    LabelControl.MouseLeaveCallback := HideShipPropertyInfo;
    LabelControl.UserValue := -1;
    LabelControl.UserIndex := Icon;
    LabelControl.UserData := Data;
    LabelControl.HelpText := Hint;
    Inc(Height,LabelControl.ClientSize.Y);
    Panel.VerticalScrollBar.SetSmallChange(LabelControl.GetLineHeight);
  end;

  // @nested $6AEFAC ChameleonSeriesColor
  function ChameleonSeriesColor(Series: TDominatorSeries): WideString; // @addr $6AEFAC @calls "0x006AF922" Nested in BuildAdditionalInfoPanel; does not access its parent frame.
  begin
    Result := '';
    case Series of
      series_blazer: Result := RedColorTag;
      series_keller: Result := AzureColorTag;
      series_terron: Result := GreenColorTag;
    end;
  end;

begin
  Panel := GetByName('PanelAddInfo') as TPanelScrollBarGI;
  Panel.FreeOwnedChildren;
  Panel.SetScrollOffset(Classes.Point(0,0));
  Panel.SetDragScrollingEnabled(True);
  Height := 0;
  for I := 1 to 24 do
    if PlayerHoldShip.IsHealthEffectActive(I) then
    begin
      if I < 13 then Kind := 1 else Kind := 2;
      Name := CaptainHealthDefinitions[I].Name + '~' + CaptainHealthDefinitions[I].Text;
      if PlayerHoldShip.CountActiveArtefacts(artefact_health_protection) > 0 then
      begin
        Turn := PlayerHoldShip.CaptainHealth[I].ExpireTurn;
        if Kind = 1 then
          Name := Name + #13#10 + FormatText1(LocalizedText('Illness.Illness.EndDate'),TextHighlightColorTag,'<Date>',Galaxy.FormatTurnDate(Turn))
        else
          Name := Name + #13#10 + FormatText1(LocalizedText('Illness.Stimulant.EndDate'),TextHighlightColorTag,'<Date>',Galaxy.FormatTurnDate(Turn));
      end;
      AddLine(Kind,CaptainHealthDefinitions[I].Name,Name,0);
    end;
  for I := 1 to 1 do
    if PlayerHoldShip.RadiationHealth[I].Progress > 0 then
    begin
      Name := RadiationHealthDefinitions[I].Name + '~' + RadiationHealthDefinitions[I].Text;
      if PlayerHoldShip.CountActiveArtefacts(artefact_health_protection) > 0 then
      begin
        Turn := Round(100 - 100 * PlayerHoldShip.RadiationHealth[1].Progress);
        Name := Name + #13#10 + FormatText1(LocalizedText('Illness.ExtraIllness.' + IntToStr(I) + '.TextEx'),TextHighlightColorTag,'<Percent>',IntToStr(Turn) + '%');
      end;
      AddLine(1,RadiationHealthDefinitions[I].Name,Name,0);
    end;
  if GetPlayer = PlayerHoldShip then
  begin
    if GetPlayer.MedicalPolicyTicks > 0 then
      AddLine(0,LocalizedText('ShipInfo.AddInfo.MedPolicy.Name'),
        LocalizedText('ShipInfo.AddInfo.MedPolicy.Name') + '~' +
        FormatText1(LocalizedText('ShipInfo.AddInfo.MedPolicy.Text'),TextHighlightColorTag,'<Date>',Galaxy.FormatTurnDate(Galaxy.CurrentTurn + GetPlayer.MedicalPolicyTicks)),0);
    if GetPlayer.DebtAmount > 0 then
    begin
      Name := LocalizedText('ShipInfo.AddInfo.DebtInfo.Name');
      AddLine(0,Name,Name + '~' +
        FormatText2(LocalizedText('ShipInfo.AddInfo.DebtInfo.Text'),TextHighlightColorTag,'<Money>',IntToStr(GetPlayer.DebtAmount),'<Date>',Galaxy.FormatTurnDate(GetPlayer.DebtDueTurn)),0);
    end;
    if GetPlayer.DepositAmount > 0 then
    begin
      Name := LocalizedText('ShipInfo.AddInfo.DepositInfo.Name');
      Text := LocalizedText('ShipInfo.AddInfo.DepositInfo.Text');
      ReplaceTextToken(Text,'<Date>',Galaxy.FormatTurnDate(GetPlayer.DepositStartTurn),TextHighlightColorTag);
      ReplaceTextToken(Text,'<Money>',IntToStr(GetPlayer.DepositAmount),TextHighlightColorTag);
      ReplaceTextToken(Text,'<Percent>',FloatToStrF(GetPlayer.DepositInterestRate,ffFixed,1,1),TextHighlightColorTag);
      ReplaceTextToken(Text,'<Sum>',IntToStr(GetPlayer.ComputeDepositAccruedValue),TextHighlightColorTag);
      AddLine(0,Name,Name + '~' + Text,0);
    end;
    if GetPlayer.PirateLicenseTicks > 0 then
    begin
      Name := LocalizedText('ShipInfo.AddInfo.PirateLicenseInfo.Name');
      Text := LocalizedText('ShipInfo.AddInfo.PirateLicenseInfo.Text');
      ReplaceTextToken(Text,'<Date>',Galaxy.FormatTurnDate(Galaxy.CurrentTurn + GetPlayer.PirateLicenseTicks),TextHighlightColorTag);
      AddLine(0,Name,Name + '~' + Text,0);
    end;
    if GetPlayer.ChameleonActive or GetPlayer.HasPlayerChameleonCharges then
    begin
      Name := LocalizedText('ShipInfo.AddInfo.Chameleon.Name');
      Text := '';
      if GetPlayer.ChameleonActive then
      begin
        SeriesName := LookupLocalizedTextByKey('ShipType.Dominator.' + DominatorSeriesNames[GetPlayer.ChameleonSeries] + '.0');
        TypeName := LookupLocalizedTextByKey('ShipType.Dominator.' + DominatorSeriesNames[GetPlayer.ChameleonSeries] + '.' + IntToStr(Ord(GetPlayer.ChameleonVisualType)));
        CountText := IntToStr(GetPlayer.ChameleonDisplayCount);
        Text := FormatText3(LocalizedText('ShipInfo.AddInfo.Chameleon.Text'),TextHighlightColorTag,'<Series>',SeriesName,'<Type>',TypeName,'<Count>',CountText);
      end;
      if GetPlayer.HasPlayerChameleonCharges then
      begin
        if Length(Text) > 0 then Text := Text + #13#10;
        Text := Text + LocalizedText('ShipInfo.AddInfo.Chameleon.Charge');
        ChargesText := '';
        for Series := Low(TDominatorSeries) to High(TDominatorSeries) do
          if GetPlayer.ChameleonCharges[Series] > 0 then
          begin
            SeriesName := LookupLocalizedTextByKey('ShipType.Dominator.' + DominatorSeriesNames[Series] + '.0');
            CountText := FormatText1(LocalizedText('ShipInfo.AddInfo.Chameleon.Count'),TextHighlightColorTag,'<Count>',IntToStr(GetPlayer.ChameleonCharges[Series]));
            if Length(ChargesText) > 0 then ChargesText := ChargesText + #13#10;
            ChargesText := ChargesText + WrapTextInColor(SeriesName,ChameleonSeriesColor(Series)) + ' - ' + CountText;
          end;
        Text := Text + #13#10 + ChargesText;
      end;
      AddLine(0,Name,Name + '~' + Text,0);
    end;
    for ProgramIndex := Low(ProgramNames) to High(ProgramNames) do
      if GetPlayer.ProgramCounts[ProgramIndex] > 0 then
        AddLine(3,GetPlayer.GetProgramName(ProgramIndex),GetPlayer.GetProgramName(ProgramIndex) + '~' + GetPlayer.GetProgramInfoText(ProgramIndex),0);
  end;
  for I := 0 to PlayerHoldShip.CustomShipInfos.Count - 1 do
  begin
    Info := PlayerHoldShip.CustomShipInfos[I];
    if Info.DeleteQueued then Continue;
    Block := LanguageDataConfig.GetBlock('ShipInfo').GetBlock('AddInfo').GetBlock('CustomInfos').GetBlock(Info.TypeName);
    Description := Info.Description;
    if Description = '' then
      Description := LocalizedColorText('ShipInfo.AddInfo.CustomInfos.' + Info.TypeName + '.Description');
    if Description = WideString('NoShow') then Continue;
    ReplaceTextToken(Description,'<Data1>',IntToStr(Info.Data[1]),TextHighlightColorTag);
    ReplaceTextToken(Description,'<Data2>',IntToStr(Info.Data[2]),TextHighlightColorTag);
    ReplaceTextToken(Description,'<Data3>',IntToStr(Info.Data[3]),TextHighlightColorTag);
    ReplaceTextToken(Description,'<TextData1>',Info.TextData1,TextHighlightColorTag);
    ReplaceTextToken(Description,'<TextData2>',Info.TextData2,TextHighlightColorTag);
    ReplaceTextToken(Description,'<TextData3>',Info.TextData3,TextHighlightColorTag);
    Title := Block.GetParam('Name');
    ReplaceTextToken(Title,'<Data1>',IntToStr(Info.Data[1]),TextHighlightColorTag);
    ReplaceTextToken(Title,'<Data2>',IntToStr(Info.Data[2]),TextHighlightColorTag);
    ReplaceTextToken(Title,'<Data3>',IntToStr(Info.Data[3]),TextHighlightColorTag);
    ReplaceTextToken(Title,'<TextData1>',Info.TextData1,TextHighlightColorTag);
    ReplaceTextToken(Title,'<TextData2>',Info.TextData2,TextHighlightColorTag);
    ReplaceTextToken(Title,'<TextData3>',Info.TextData3,TextHighlightColorTag);
    AddLine(StrToInt(Block.GetParam('Icon')),Title,Title + '~' + Description,Integer(Info));
  end;
  Panel.UpdateScrollRanges;
  Panel.VerticalScrollBar.SetActive(Panel.ClientSize.Y < Height);
  if Panel.VerticalScrollBar.Active then
  begin
    Panel.VerticalScrollBar.SetLargeChange(Panel.ClientSize.Y);
    Panel.VerticalScrollBar.SetPageSize(Panel.ClientSize.Y);
  end;
end;
{ @end $6AF064 }

{ @routine $6B05D4 TfShip2_HideSender }
procedure TfShip2.HideSender(Sender: TObjectGI);
begin
  Sender.SetActive(False);
end;
{ @end $6B05D4 }

{ @routine $6B05E0 TfShip2_ProcessCallbackTimers }
procedure TfShip2.ProcessCallbackTimers;
begin
  inherited ProcessCallbackTimers;
  if (ParentLoop <> nil) and (ParentLoop.ExitCode <> 0) and (ExitCode = 0) then RequestClose(2);
end;
{ @end $6B05E0 }

{ @routine $6B060C TfShip2_ProcessWindowMessage }
procedure TfShip2.ProcessWindowMessage(Message, WParam: Cardinal; LParam: Integer);
begin
  if (Message = WM_LBUTTONDOWN) or (Message = WM_RBUTTONDOWN) or (Message = WM_MBUTTONDOWN) or (Message = WM_KEYDOWN) then
    if StopScriptVideo then Exit;
  inherited ProcessWindowMessage(Message, WParam, LParam);
end;
{ @end $6B060C }

{ @routine $6B065C TfShip2_SelectMusic }
procedure TfShip2.SelectMusic;
begin
  if GetPlayer = nil then MusicManager.PlayCategory('Base')
  else if GetPlayer.IsOnPlanet then
  begin
    if not MusicInPlanetEnabled then MusicManager.RequestFadeOut
    else if GetPlayer.CurrentPlanet.OwnerId = owner_pirate then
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
    else if GetPlayer.DockedTo.TypeId in [station_pirate_base,station_dominion] then
      MusicManager.PlayCategory('Nation.' + OwnerInfo[RaceToOwner(GetPlayer.DockedTo.PilotRace)].InternalName + 'Pirate')
    else MusicManager.PlayCategory('Nation.' + OwnerInfo[RaceToOwner(GetPlayer.DockedTo.PilotRace)].InternalName);
  end
  else if not PreserveSpaceMusic and PlayerHoldShip.InNormalSpace then
  begin
    if MusicInSpaceEnabled then
    begin
      if (GetPlayer = PlayerHoldShip) and (GetPlayer.GetHull.CapitalShip = 1) and (RandomIntRange(0,100) < 20) then
      begin
        StarMapScreen.BattleMusicSelected := True;
        MusicManager.PlayCategory('Destroyer');
      end
      else
      begin
        StarMapScreen.BattleMusicSelected := False;
        MusicManager.PlayCategory('StarMap');
      end;
    end
    else MusicManager.RequestFadeOut;
  end;
end;
{ @end $6B065C }

{ @routine $6B09B8 TfShip2_IsHoldNormalShip }
function TfShip2.IsHoldNormalShip: Boolean;
begin
  Result := PlayerHoldShip is TNormalShip;
end;
{ @end $6B09B8 }

{ @routine $6B09CC TfShip2_CanUsePlayerExperience }
function TfShip2.CanUsePlayerExperience: Boolean;
begin
  Result := True;
  if not ((PlayerHoldShip is TRuins) and (PlayerHoldShip as TRuins).ModernizationSponsor) and
    not ((PlayerHoldShip is TTranclucator) and ((PlayerHoldShip as TTranclucator).OwnerShip = GetPlayer)) then Result := False;
end;
{ @end $6B09CC }

{ @routine $6B0A38 TfShip2_ToggleRemoteHoldClicked }
procedure TfShip2.ToggleRemoteHoldClicked(Sender: TObjectGI);
begin
  RemoteHoldMode := not RemoteHoldMode;
  with GetByName('PanelRight') do
  begin
    SetPosition(Classes.Point(Self.RightPanelRestLeft,LocalPosition.Y));
    SetActive(not Self.RemoteHoldMode);
  end;
  with GetByName('PanelRH') do
  begin
    SetPosition(Classes.Point(Self.RightPanelRestLeft,LocalPosition.Y));
    SetActive(Self.RemoteHoldMode);
  end;
  with GetByName('PanelLH') do SetActive(not Self.RemoteHoldMode);
  with GetByName('PanelDS') do SetActive(Self.RemoteHoldMode);
  with GetByName('PanelDestr') do SetActive(not Self.RemoteHoldMode and (GetPlayer = PlayerHoldShip) and (GetPlayer.GetHull.CapitalShip = 1));
  MainPanel.ShowControlHelp(nil,False);
end;
{ @end $6B0A38 }

{ @routine $6B0BB8 TfShip2_RemoteHoldUpPressed }
procedure TfShip2.RemoteHoldUpPressed(Sender: TObjectGI);
begin
  RemoteHoldFirstOrder := Max(0, RemoteHoldFirstOrder - 5);
  RefreshShipView;
  if HoldScrollTimer <> 0 then
  begin
    CancelCallbackTimer(HoldScrollTimer);
    HoldScrollTimer := 0;
  end;
  HoldScrollTimer := ScheduleCallbackTimer(500,50,ScrollRemoteHoldTimer);
end;
{ @end $6B0BB8 }

{ @routine $6B0C14 TfShip2_RemoteHoldUpReleased }
procedure TfShip2.RemoteHoldUpReleased(Sender: TObjectGI);
begin
  if HoldScrollTimer <> 0 then
  begin
    CancelCallbackTimer(HoldScrollTimer);
    HoldScrollTimer := 0;
  end;
end;
{ @end $6B0C14 }

{ @routine $6B0C34 TfShip2_RemoteHoldDownPressed }
procedure TfShip2.RemoteHoldDownPressed(Sender: TObjectGI);
begin
  RemoteHoldFirstOrder := Min(GetRemoteHoldScrollLimit, RemoteHoldFirstOrder + 5);
  RefreshShipView;
  if HoldScrollTimer <> 0 then
  begin
    CancelCallbackTimer(HoldScrollTimer);
    HoldScrollTimer := 0;
  end;
  HoldScrollTimer := ScheduleCallbackTimer(500,50,ScrollRemoteHoldTimer,1);
end;
{ @end $6B0C34 }

{ @routine $6B0C98 TfShip2_RemoteHoldDownReleased }
procedure TfShip2.RemoteHoldDownReleased(Sender: TObjectGI);
begin
  if HoldScrollTimer <> 0 then
  begin
    CancelCallbackTimer(HoldScrollTimer);
    HoldScrollTimer := 0;
  end;
end;
{ @end $6B0C98 }

{ @routine $6B0CB8 TfShip2_ScrollRemoteHoldTimer }
procedure TfShip2.ScrollRemoteHoldTimer(Timer: TCallbackTimerIdGI; UserData: Cardinal);
begin
  if UserData = 0 then Dec(RemoteHoldFirstOrder,5) else Inc(RemoteHoldFirstOrder,5);
  if RemoteHoldFirstOrder <= 0 then
  begin
    RemoteHoldFirstOrder := 0;
    if HoldScrollTimer <> 0 then
    begin
      CancelCallbackTimer(HoldScrollTimer);
      HoldScrollTimer := 0;
    end;
  end
  else if RemoteHoldFirstOrder >= GetRemoteHoldScrollLimit then
  begin
    RemoteHoldFirstOrder := GetRemoteHoldScrollLimit;
    if HoldScrollTimer <> 0 then
    begin
      CancelCallbackTimer(HoldScrollTimer);
      HoldScrollTimer := 0;
    end;
  end;
  RefreshShipView;
end;
{ @end $6B0CB8 }

{ @routine $6B0D3C TfShip2_GetRemoteHoldScrollLimit }
function TfShip2.GetRemoteHoldScrollLimit: Integer;
var Entry: TPlayerHoldUnit; I: Integer;
begin
  Result := 0;
  for I := 0 to PlayerHoldEntries.Count - 1 do
  begin
    Entry := PlayerHoldEntries[I];
    if Entry.Kind <> hold_empty then Result := Max(Result,Entry.DisplayOrder);
  end;
  Result := Max(0, (Result div 5 + 1) * 5 - 50);
end;
{ @end $6B0D3C }

{ @routine $6B0D9C TfShip2_SortRemoteHoldClicked }
procedure TfShip2.SortRemoteHoldClicked(Sender: TObjectGI);
begin
  SortPlayerHoldEntries(TCargoSort(Sender.UserValue));
  RefreshShipView;
end;
{ @end $6B0D9C }

{ @routine $6B0DB4 RunShipEquipment }
function RunShipEquipment(ParentLoop: TMessageLoopGI): Boolean;
var
  State: TCursorStateGI;
begin
  ParentLoop.RootUiObject.OnModalSuspend;
  ParentLoop.CaptureCursorState(@State);
  ParentLoop.ShowCursor := False;
  ParentLoop.DrawQueuedUpdateRects;
  ShipScreen.ParentLoop := ParentLoop;
  ParentLoop.ChildLoop := ShipScreen;
  Result := ShipScreen.Run = 1;
  ShipScreen.ParentLoop := nil;
  ParentLoop.ChildLoop := nil;
  ParentLoop.InvalidateViewport;
  ParentLoop.RestoreCursorState(@State);
  ParentLoop.UpdateCursorPosition;
  ParentLoop.RootUiObject.OnModalResume;
  PostMouseMoveMessage;
end;
{ @end $6B0DB4 }

{ @routine $6B0E80 TfShip2_StorageToShipClicked }
procedure TfShip2.StorageToShipClicked(Sender: TObjectGI);
begin
  if not PlayerHoldShip.InHyperspace and (QueuedArcadeBattles.Count <= 0) and ((GetPlayer = PlayerHoldShip) or (PlayerHoldShip is TTranclucator)) and (GetPlayer.RuinsMode <= 0) then
  begin
    Galaxy.CheckIntegrityChecksum1(515);
    if PlayerHoldShip.RetrieveStoredItems(GetLocalStorageOwner) then
    begin
      Galaxy.PrimeIntegrityChecksum1(516);
      ShipStateChanged := True;
      ReopenRequested := True;
      PlayTransitionSounds := False;
      CloseClicked(nil);
    end;
  end;
end;
{ @end $6B0E80 }

{ @routine $6B0F30 TfShip2_SellStorageClicked }
procedure TfShip2.SellStorageClicked(Sender: TObjectGI);
var
  Text: WideString;
  Value, I: Integer;
  Item: TItem;
  Location: TObject;
  Entry: PStorageEntry;
begin
  Text := LocalizedColorText('FormShip.SellAllFromStorage');
  Value := 0;
  if QueuedArcadeBattles.Count > 0 then Exit;
  if GetPlayer.CurrentPlanet <> nil then Location := GetPlayer.CurrentPlanet
  else Location := GetPlayer.DockedTo;
  if Location = nil then Exit;
  for I := 0 to GetPlayer.StorageEntries.Count - 1 do
  begin
    Entry := GetPlayer.StorageEntries[I];
    if (Entry = nil) or (Entry.LocationOwner <> Location) then Continue;
    Item := Entry.Item;
    if Item <> nil then
      if (Item.NoDropFlag <= 0) and ((Item.ScriptItem = nil) or TScriptItem(Item.ScriptItem).CanSell) then
      begin
        if Item is TGoods then Inc(Value,TGoods(Item).Quantity * GetPlayer.ShopGoodsSellPrice(Byte(Item.ItemType),Location))
        else if Item is TEquipment then Inc(Value,Item.CalculateResaleValue(GetPlayer.GetEffectiveSkillLevel(skill_trading)));
      end;
  end;
  if Value > 0 then
  begin
    ReplaceTextToken(Text,'<Cost>',IntToStr(Value),TextHighlightColorTag);
    if ShowMessageBoxGI(Self,Text,messagebox_ok or messagebox_cancel or messagebox_question) <> 2 then SellAllItems(1);
  end;
end;
{ @end $6B0F30 }

{ @routine $6B1164 TfShip2_ShipToStorageClicked }
procedure TfShip2.ShipToStorageClicked(Sender: TObjectGI);
begin
  if ((GetPlayer = PlayerHoldShip) or (PlayerHoldShip is TTranclucator)) and (GetPlayer.RuinsMode <= 0) and not GetPlayer.InHyperspace and (QueuedArcadeBattles.Count <= 0) then
  begin
    Galaxy.CheckIntegrityChecksum1(519);
    if PlayerHoldShip.StoreLooseInventoryAt(GetLocalStorageOwner) then
    begin
      Galaxy.PrimeIntegrityChecksum1(520);
      ShipStateChanged := True;
      ReopenRequested := True;
      PlayTransitionSounds := False;
      CloseClicked(nil);
    end;
  end;
end;
{ @end $6B1164 }

{ @routine $6B1210 TfShip2_SortStorageByTypeClicked }
procedure TfShip2.SortStorageByTypeClicked(Sender: TObjectGI);
begin
  SortStorage(cargo_sort_type);
  RefreshStorageView;
end;
{ @end $6B1210 }

{ @routine $6B1228 TfShip2_SortStorageBySizeClicked }
procedure TfShip2.SortStorageBySizeClicked(Sender: TObjectGI);
begin
  SortStorage(cargo_sort_size);
  RefreshStorageView;
end;
{ @end $6B1228 }

{ @routine $6B1240 TfShip2_SortStorageByPriceClicked }
procedure TfShip2.SortStorageByPriceClicked(Sender: TObjectGI);
begin
  SortStorage(cargo_sort_value);
  RefreshStorageView;
end;
{ @end $6B1240 }

{ @routine $6B1258 TfShip2_LoadHoldRocketsClicked }
procedure TfShip2.LoadHoldRocketsClicked(Sender: TObjectGI);
begin
  if GetPlayer.RuinsMode <= 0 then LoadRockets(False);
end;
{ @end $6B1258 }

{ @routine $6B1274 TfShip2_SellHoldClicked }
procedure TfShip2.SellHoldClicked(Sender: TObjectGI);
var
  Text: WideString;
  Value, I: Integer;
  Good: Byte;
  Item: TEquipment;
  Location: TObject;
begin
  if ((GetPlayer = PlayerHoldShip) or (PlayerHoldShip is TTranclucator)) and (GetPlayer.RuinsMode <= 0) then
    if GetPlayer.IsDocked and ((GetPlayer.CurrentPlanet = nil) or (GetPlayer.CurrentPlanet.OwnerId <> owner_uninhabited)) then
    begin
      Text := LocalizedColorText('FormShip.SellAllFromHold');
      Value := 0;
      if GetPlayer.CurrentPlanet <> nil then Location := GetPlayer.CurrentPlanet
      else Location := GetPlayer.DockedTo;
      for Good := Low(TGoodsIndex) to High(TGoodsIndex) do
        Inc(Value,PlayerHoldShip.CargoGoods[Good].Count * GetPlayer.ShopGoodsSellPrice(Good,Location));
      for I := 1 to PlayerHoldShip.Inventory.Count - 1 do
      begin
        Item := PlayerHoldShip.Inventory[I];
        if (Item.EquippedFlag = 0) and (Item.NoDropFlag <= 0) and (Item.ScriptItem = nil) and GetPlayer.CanAccessStoredItem(Item) and
          (Item.NoDropFlag <= 0) and ((Item.ScriptItem = nil) or TScriptItem(Item.ScriptItem).CanSell) and GetPlayer.CanAccessStoredItem(Item) then
          Inc(Value,Item.CalculateResaleValue(GetPlayer.GetEffectiveSkillLevel(skill_trading)));
      end;
      for I := 0 to PlayerHoldShip.Artefacts.Count - 1 do
      begin
        Item := PlayerHoldShip.Artefacts[I];
        if (Item.EquippedFlag = 0) and (Item.NoDropFlag <= 0) and
          ((Item.ScriptItem = nil) or TScriptItem(Item.ScriptItem).CanSell) and GetPlayer.CanAccessStoredItem(Item) then
          Inc(Value,Item.CalculateResaleValue(GetPlayer.GetEffectiveSkillLevel(skill_trading)));
      end;
      if Value > 0 then
      begin
        ReplaceTextToken(Text,'<Cost>',IntToStr(Value),TextHighlightColorTag);
        if ShowMessageBoxGI(Self,Text,messagebox_ok or messagebox_cancel or messagebox_question) <> 2 then SellAllItems(0);
      end;
    end;
end;
{ @end $6B1274 }

{ @routine $6B1558 TfShip2_LoadEquippedRocketsClicked }
procedure TfShip2.LoadEquippedRocketsClicked(Sender: TObjectGI);
begin
  if GetPlayer.RuinsMode <= 0 then LoadRockets(True);
end;
{ @end $6B1558 }

{ @routine $6B15B8 CompareStoredItems }
function CompareStoredItems(Left, Right: PStorageEntry; Sort: TCargoSort): Integer;
var LeftValue, RightValue: Integer; LeftType, RightType: Byte; LeftClass, RightClass: Integer;
  LeftName, RightName: WideString; NameComparison: Integer;

  // @nested $6B1574 Classify
  function Classify(ItemType: Byte): Integer; // @addr $6B1574 @calls "0x006B1623,0x006B162F" Nested helper; does not read the parent frame.
  begin
    Result := 0;
    if ItemType in [Ord(item_food)..Ord(item_narcotics)] then Result := 1
    else if ItemType in [Ord(item_custom_artefact)..Ord(artefact_extra_missiles)] then Result := 3
    else if ItemType in [Ord(item_hull)..Ord(item_custom_weapon)] then Result := 2
    else if ItemType in [Ord(item_nodes)..Ord(item_stackable_misc)] then Result := 4;
  end;

begin
  Result := 0;
  if Left.Item = nil then begin Result := -1; Exit end
  else if Right.Item = nil then begin Result := 1; Exit end;
  LeftType := Byte(Left.Item.ItemType);
  RightType := Byte(Right.Item.ItemType);
  LeftClass := Classify(LeftType);
  RightClass := Classify(RightType);
  if Sort = cargo_sort_type then
  begin
    if LeftClass < RightClass then begin Result := -1; Exit end
    else if LeftClass > RightClass then begin Result := 1; Exit end;
    if Integer(LeftType) < Integer(RightType) then begin Result := -1; Exit end
    else if Integer(LeftType) > Integer(RightType) then begin Result := 1; Exit end;
    if (LeftClass = 4) and (RightClass = 4) then
      if (Left.Item.ItemType = item_micro_module) and (Right.Item.ItemType = item_micro_module) then
      begin
        LeftValue := GetMicroModulePriorityColorTier((Left.Item as TMicroModule).MicroModuleIndex - 1);
        RightValue := GetMicroModulePriorityColorTier((Right.Item as TMicroModule).MicroModuleIndex - 1);
        if LeftValue < RightValue then begin Result := -1; Exit end
        else if LeftValue > RightValue then begin Result := 1; Exit end;
      end;
    LeftName := Left.Item.GetDisplayName;
    RightName := Right.Item.GetDisplayName;
    NameComparison := CompareWideChars(PWideChar(LeftName), PWideChar(RightName));
    if NameComparison <> 0 then begin Result := NameComparison; Exit end;
  end;
  if Integer(Sort) <= Integer(cargo_sort_size) then
  begin
    if LeftClass = 1 then LeftValue := TGoods(Left.Item).Quantity else LeftValue := Left.Item.Weight;
    if RightClass = 1 then RightValue := TGoods(Right.Item).Quantity else RightValue := Right.Item.Weight;
    if LeftValue < RightValue then begin Result := -1; Exit end
    else if LeftValue > RightValue then begin Result := 1; Exit end;
  end;
  LeftValue := Left.Item.Cost;
  RightValue := Right.Item.Cost;
  if LeftValue < RightValue then begin Result := -1; Exit end
  else if LeftValue > RightValue then begin Result := 1; Exit end;
end;
{ @end $6B15B8 }

{ @routine $6B17E8 TfShip2_SortStorage }
procedure TfShip2.SortStorage(Sort: TCargoSort);
var I, J, Count: Integer; Entry: PStorageEntry; LeftIndex, RightIndex: Integer;
begin
  Galaxy.CheckIntegrityChecksum1(515);
  Count := GetPlayer.StorageEntries.Count;
  I := 0;
  J := 0;
  while I < Count do
  begin
    Entry := GetPlayer.StorageEntries[I];
    if GetLocalStorageOwner = Entry.LocationOwner then
    begin
      if Entry.Item = nil then
      begin
        GetPlayer.StorageEntries.Delete(I);
        Dispose(Entry);
        Dec(Count);
        Continue;
      end;
      Entry.SlotIndex := J;
      Inc(J);
    end;
    Inc(I);
  end;
  Count := GetPlayer.GetStorageSlotExtent(GetLocalStorageOwner);
  for I := 0 to Count - 2 do
    for J := I + 1 to Count - 1 do
    begin
      LeftIndex := GetPlayer.FindStorageIndexByLocationAndSlot(GetLocalStorageOwner,I);
      RightIndex := GetPlayer.FindStorageIndexByLocationAndSlot(GetLocalStorageOwner,J);
      if (LeftIndex >= 0) and (RightIndex >= 0) then
        if CompareStoredItems(GetPlayer.StorageEntries[LeftIndex],GetPlayer.StorageEntries[RightIndex],Sort) > 0 then
        begin
          Entry := GetPlayer.StorageEntries[LeftIndex];
          Entry.SlotIndex := J;
          Entry := GetPlayer.StorageEntries[RightIndex];
          Entry.SlotIndex := I;
        end;
    end;
  Galaxy.PrimeIntegrityChecksum1(516);
end;
{ @end $6B17E8 }

{ @routine $6B1984 TfShip2_RefreshLoadEquippedRocketsButton }
procedure TfShip2.RefreshLoadEquippedRocketsButton;
var
  I: Integer;
  Button: TGraphButtonGI;
begin
  Button := GetByName('LoadRocketsInSlots') as TGraphButtonGI;
  Button.SetActive(False);
  if (PlayerHoldShip.CurrentPlanet = nil) and (PlayerHoldShip.DockedTo = nil) and not (PlayerHoldShip is TRuins) then Exit;
  if (PlayerHoldShip.CurrentPlanet <> nil) and (PlayerHoldShip.CurrentPlanet.OwnerId = owner_uninhabited) then Exit;
  if (GetPlayer = PlayerHoldShip) and (GetPlayer.RuinsMode > 0) then Exit;
  for I := 1 to 5 do
    if PlayerHoldShip.Weapons[I] <> nil then
      if PlayerHoldShip.Weapons[I].NeedsAmmo then
      begin
        Button.SetActive(True);
        Break;
      end;
end;
{ @end $6B1984 }

{ @routine $6B1D9C TfShip2_SellAllItems }
procedure TfShip2.SellAllItems(Origin: Integer);
var
  PlaySaleSound, Changed: Boolean;
  I, StorageIndex, SavedCount, SavedCost: Integer;
  Item: TItem;
  AllowIllegal, DeclineIllegal: Boolean;
  Good: Byte;
  Entry: PStorageEntry;

  // @nested $6B1A60 SellItem
  function SellItem(Item: TItem; IgnoreRequiredEquipment: Boolean): Boolean; // @addr $6B1A60 @calls "0x006B1FA0,0x006B2099,0x006B23AF" Nested helper captures sale/change flags.
  var
    Count, Cost, Price: Integer;
    Event: TGalaxyEvent;
  begin
    Result := False;
    if Item = nil then Exit;
    if not IgnoreRequiredEquipment then
    begin
      if PlayerHoldShip is TRuins then
      begin
        if PlayerHoldShip.NeedsEquipmentType(Item.ItemType) then Exit;
      end
      else if ((Item.ItemType = item_fuel_tanks) or (Item.ItemType = item_engine)) and PlayerHoldShip.NeedsEquipmentType(Item.ItemType) then Exit;
    end;
    if Item.ItemType in [item_food..item_narcotics] then
    begin
      Count := GetPlayer.CargoGoods[Ord(Item.ItemType)].Count;
      Cost := GetPlayer.CargoGoods[Ord(Item.ItemType)].TotalCost;
      GetPlayer.CargoGoods[Ord(Item.ItemType)].Count := (Item as TGoods).Quantity;
      GetPlayer.CargoGoods[Ord(Item.ItemType)].TotalCost := (Item as TGoods).Cost;
      GetPlayer.SellGoodsToLocation(Byte(Item.ItemType),(Item as TGoods).Quantity);
      PlaySaleSound := True;
      GetPlayer.CargoGoods[Ord(Item.ItemType)].Count := Count;
      GetPlayer.CargoGoods[Ord(Item.ItemType)].TotalCost := Cost;
      Item.Free;
    end
    else
    begin
      if not (Item is TCountableItem) then
      begin
        Event := AddGalaxyEvent('PlayerSellsEquipment');
        Event.AddData(Ord(Item.ItemType));
        Event.AddData(Item.CalculateResaleValue(GetPlayer.GetEffectiveSkillLevel(skill_trading)));
        Event.AddData(Item.Weight);
        Event.AddData(Item.Id);
        Event.AddTextData(Item.GetDisplayName);
        Event.AddTextData(Item.GetCategoryConfigName);
      end;
      Price := Item.CalculateResaleValue(GetPlayer.GetEffectiveSkillLevel(skill_trading));
      GetPlayer.SetMoney(GetPlayer.Money + Price);
      if Price <> 0 then PlaySaleSound := True;
      if Item is TWeapon then (Item as TWeapon).Target := nil;
      if (Item.ItemType = item_hull) and ((Item as THull).HullType = hull_special) then Item.Free
      else if (Item.OwnerId in [owner_maloc..owner_gaal,owner_pirate]) and (Item.ItemType in [item_hull..item_custom_weapon]) and
        (not (Item is TWeapon) or (TWeapon(Item).GetWeaponInfo.Availability <> availability_not_sold_node_repair)) then
      begin
        RestoreTemporaryShopStock;
        if GetPlayer.CurrentPlanet <> nil then GetPlayer.CurrentPlanet.EquipmentShop.Add(Item)
        else (GetPlayer.DockedTo as TRuins).EquipmentShop.Add(Item);
        BuildTemporaryShopSlotGrid;
      end
      else Item.Free;
    end;
    Result := True;
    Changed := True;
  end;

begin
  if GetPlayer.InNormalSpace or GetPlayer.InHyperspace or (GetPlayer.RuinsMode > 0) or
    (QueuedArcadeBattles.Count > 0) or ((GetPlayer.CurrentPlanet <> nil) and (GetPlayer.CurrentPlanet.OwnerId = owner_uninhabited)) then Exit;
  if GetPlayer.IsOnPlanet and (GetPlayer.CurrentPlanet <> nil) and
    (GetPlayer.CurrentPlanet.GetRelationLevelToShip(GetPlayer) <= relation_level_bad) and not GetPlayer.CurrentPlanet.IsMainPiratePlanet then
  begin
    if GetPlayer.CurrentPlanet.OwnerId = owner_pirate then
      ShowMessageBoxGI(Self,ReplaceColoredToken(LocalizedColorText('FormShip.SellOrBuyInPiratePlanetAndBadRelations'),'<Planet>',GetPlayer.CurrentPlanet.Name,TextHighlightColorTag),messagebox_cancel or messagebox_warning)
    else
      ShowMessageBoxGI(Self,ReplaceColoredToken(LocalizedColorText('FormShip.SellOrBuyInPlanetAndBadRelations'),'<Planet>',GetPlayer.CurrentPlanet.Name,TextHighlightColorTag),messagebox_cancel or messagebox_warning);
    Exit;
  end;
  Galaxy.CheckIntegrityChecksum1(517);
  Changed := False;
  PlaySaleSound := False;
  AllowIllegal := False;
  DeclineIllegal := False;
  if Origin = 0 then
  begin
    I := PlayerHoldShip.Inventory.Count - 1;
    while I >= 0 do
    begin
      Item := PlayerHoldShip.Inventory[I];
      if (Item.NoDropFlag = 0) and (Item.ItemType <> item_hull) and (TEquipment(Item).EquippedFlag = 0) and
        ((Item.ScriptItem = nil) or TScriptItem(Item.ScriptItem).CanSell) and GetPlayer.CanAccessStoredItem(Item) then
        if SellItem(Item,False) then PlayerHoldShip.Inventory.Delete(I);
      Dec(I);
    end;
    I := PlayerHoldShip.Artefacts.Count - 1;
    while I >= 0 do
    begin
      Item := PlayerHoldShip.Artefacts[I];
      if (Item.NoDropFlag = 0) and (TEquipment(Item).EquippedFlag = 0) and
        ((Item.ScriptItem = nil) or TScriptItem(Item.ScriptItem).CanSell) and GetPlayer.CanAccessStoredItem(Item) then
      begin
        if Item is TArtefactTranclucator then
          if ShowMessageBoxGI(Self,FormatText1(LocalizedColorText('FormShip.SellItemQuestion'),TextHighlightColorTag,'<Item>',Item.GetDisplayName),messagebox_ok or messagebox_cancel or messagebox_question) = 2 then
          begin
            Dec(I);
            Continue;
          end;
        PlayerHoldShip.Artefacts.Delete(I);
        SellItem(Item,True);
      end;
      Dec(I);
    end;
    for Good := Low(TGoodsIndex) to High(TGoodsIndex) do
      if PlayerHoldShip.CargoGoods[Good].Count > 0 then
        if GetPlayer.CanAccessHoldGoods(Good) then
        begin
          if GetPlayer.IsCargoGoodIllegalOnCurrentPlanet(Good) and not AllowIllegal and not DeclineIllegal then
          begin
            if ShowMessageBoxGI(Self,LanguageDataConfig.GetParamByPathOrMarker('FormGS.NotPermitGoods'),messagebox_ok or messagebox_cancel) <> messagebox_result_ok then DeclineIllegal := True
            else AllowIllegal := True;
          end;
          if not (GetPlayer.IsCargoGoodIllegalOnCurrentPlanet(Good) and DeclineIllegal) then
          begin
            Changed := True;
            PlaySaleSound := True;
            if GetPlayer = PlayerHoldShip then GetPlayer.SellGoodsToLocation(Good,GetPlayer.CargoGoods[Good].Count)
            else
            begin
              SavedCount := GetPlayer.CargoGoods[Good].Count;
              SavedCost := GetPlayer.CargoGoods[Good].TotalCost;
              GetPlayer.CargoGoods[Good].Count := PlayerHoldShip.CargoGoods[Good].Count;
              GetPlayer.CargoGoods[Good].TotalCost := PlayerHoldShip.CargoGoods[Good].TotalCost;
              PlayerHoldShip.CargoGoods[Good].Count := 0;
              PlayerHoldShip.CargoGoods[Good].TotalCost := 0;
              GetPlayer.SellGoodsToLocation(Good,GetPlayer.CargoGoods[Good].Count);
              GetPlayer.CargoGoods[Good].Count := SavedCount;
              GetPlayer.CargoGoods[Good].TotalCost := SavedCost;
            end;
          end;
        end;
  end
  else
  begin
    I := GetPlayer.GetStorageSlotExtent(GetLocalStorageOwner) - 1;
    while I >= 0 do
    begin
      StorageIndex := GetPlayer.FindStorageIndexByLocationAndSlot(GetLocalStorageOwner,I);
      if StorageIndex >= 0 then
      begin
        Entry := GetPlayer.StorageEntries[StorageIndex];
        Item := Entry.Item;
        if (Item.NoDropFlag > 0) or ((Item.ScriptItem <> nil) and not TScriptItem(Item.ScriptItem).CanSell) then
        begin
          Dec(I);
          Continue;
        end;
        if Item is TArtefactTranclucator then
          if ShowMessageBoxGI(Self,FormatText1(LocalizedColorText('FormShip.SellItemQuestion'),TextHighlightColorTag,'<Item>',Item.GetDisplayName),messagebox_ok or messagebox_cancel or messagebox_question) = 2 then
          begin
            Dec(I);
            Continue;
          end;
        if Item is TGoods then
          if GetPlayer.IsCargoGoodIllegalOnCurrentPlanet(Byte(Item.ItemType)) and not AllowIllegal and not DeclineIllegal then
          begin
            if ShowMessageBoxGI(Self,LanguageDataConfig.GetParamByPathOrMarker('FormGS.NotPermitGoods'),messagebox_ok or messagebox_cancel) <> messagebox_result_ok then DeclineIllegal := True
            else AllowIllegal := True;
          end;
        if (Item is TGoods) and GetPlayer.IsCargoGoodIllegalOnCurrentPlanet(Byte(Item.ItemType)) and DeclineIllegal then
        begin
          Dec(I);
          Continue;
        end;
        Entry.Item := nil;
        GetPlayer.StorageEntries.Delete(StorageIndex);
        Dispose(Entry);
        SellItem(Item,True);
      end;
      Dec(I);
    end;
  end;
  if Changed then
  begin
    ShipStateChanged := True;
    if PlaySaleSound then SoundManager.PlaySound('Sound.Sell');
    Galaxy.PrimeIntegrityChecksum1(518);
    RefreshShipView;
    ReopenRequested := True;
    PlayTransitionSounds := False;
    CloseClicked(nil);
  end;
end;
{ @end $6B1D9C }

{ @routine $6B25D4 TfShip2_EnterBridgeClicked }
procedure TfShip2.EnterBridgeClicked(Sender: TObjectGI);
begin
  Galaxy.CheckIntegrityChecksum1(416);
  if SelectedHoldKind <> hold_empty then ReturnSelectedHoldEntry;
  GetPlayer.EnterRuinsMode(0);
  Galaxy.PrimeIntegrityChecksum1(471);
end;
{ @end $6B25D4 }

{ @routine $6B2618 TfShip2_GetActionParentLoop }
function TfShip2.GetActionParentLoop: TMessageLoopGI;
begin
  Result := ParentLoop;
end;
{ @end $6B2618 }

{ @routine $6B261C TfShip2_ExecuteUiCode }
procedure TfShip2.ExecuteUiCode(Block: TBlockParEC; Key: Cardinal);
begin
  if not ExitScreenLoop and (TurnCalculationPhase in [turn_idle, turn_galaxy_finished, turn_player_star_finished, turn_player_star_prepared]) then
  begin
    Galaxy.CheckIntegrityChecksum1(10012);
    Galaxy.CheckIntegrityChecksum2(10013);
    ExecuteGameplayUiCode(Block, Key);
    Galaxy.PrimeIntegrityChecksum1(20012);
    Galaxy.PrimeIntegrityChecksum2(20013);
  end;
end;
{ @end $6B261C }

end.
