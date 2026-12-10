unit aPlanet;
// Unit bracket (inferred): .text 0x0076A264..0x0078174C; inclusive evidence, not full bounds. See docs/declarations.md#unit-coverage-and-address-brackets.

interface

uses Classes, EC_BlockPar, EC_Buf, EC_Str, EC_Struct, SE_Planet, SE_Sputnik, Types, aEFilm, aGalaxy, aGalaxyStruct, aItem, aMyFunction;

type
  PPlanetSurfaceLootEntry = ^TPlanetSurfaceLootEntry;
  TPlanetTerrainKind = (ptWater = 0, ptLand = 1, ptHill = 2); // @size 0x01

  TPlanetSurfaceLootEntry = packed record // @size 0x0C
    GridX: Byte; // @offset 0x00  Display grid column, 0..13.
    GridY: Byte; // @offset 0x01  Display grid row, 0..6.
    TerrainKind: TPlanetTerrainKind; // @offset 0x02
    Unavailable: Boolean; // @offset 0x03  Suppresses display/collection even after its terrain is explored (0x50F5EC, 0x511410); not a discovered flag.
    SurfaceTileIndex: Integer; // @offset 0x04  One-based ordinal within this terrain's exploration tiles.
    Item: TItem; // @offset 0x08  Owned until transferred to the player.
  end;

  TDominatorSpawnWeightRow = array[0..7] of Integer;
  TDominatorSpawnWeightTable = array[1..5] of TDominatorSpawnWeightRow;

  // VMT 0x76A2B0; the satellite wrapper owns a retained space-object reference.
  TSputnik = class(TObjectEx) // @size 0x10
  public
    Id: Cardinal; // @offset 0x04
    Graphic: TSputnikSE; // @offset 0x08
    FilmObject: TEFilmObj; // @offset 0x0C  Borrowed from PrimaryFilm.

    constructor Create; // @addr 0x76A334 @ida "TSputnik *__usercall $name@<eax>(void *SelfOrClass@<eax>, unsigned __int8 Allocate@<dl>);"
    destructor Destroy; override; // @addr 0x76A39C @ida "void __usercall $name(TSputnik *Self@<eax>, __int8 DestroyFlags@<dl>);"
    procedure SaveToBuffer(Buffer: TBufEC); // @addr 0x76A3E4
    procedure LoadFromBuffer(Buffer: TBufEC; Galaxy: TGalaxy); // @addr 0x76A448
  end;

  // VMT 0x76A308 confirms size. SaveToBuffer/LoadFromBuffer establish the
  // stored field widths; orbit doubles are serialized through Single precision.
  // The unaccessed +1C/+3C gaps align the following Double fields.
  TPlanet = class(TObjectEx) // @size 0x168
  public
    Id: Cardinal; // @offset 0x04
    GenerationSeed: Cardinal; // @offset 0x08
    RandomState: Cardinal; // @offset 0x0C
    SpriteTemplateIndex: Integer; // @offset 0x10  Generation-only index into the 16-byte planet sprite template table.
    Name: WideString; // @offset 0x14
    CurrentStar: TStar; // @offset 0x18
    Gap1C: array[0..3] of Byte; { @offset 28 }
    Orbit: TPolarPoint; // @offset 0x20  Angle at +20, radius at +28; not a Cartesian position.
    ReservedSaveValue: Integer; // @offset 0x30  Binary-save passthrough. No gameplay use identified in this build; original meaning unknown.
    Reserved34: Cardinal; // @offset 0x34  Cleared by Create; no subsequent use identified in this build.
    Radius: Integer; // @offset 0x38  Script.PlanetSize.
    Gap3C: array[0..3] of Byte; { @offset 60 }
    OrbitalVelocity: Double; // @offset 0x40  Degrees per unscaled movement step.
    InventionLevels: array[0..19] of Byte; // @offset 0x48  Slot 7 is the main technology level used to gate the other tracks.
    CurrentInvention: Byte; // @offset 0x5C
    Gap5D: array[0..2] of Byte; { @offset 93 }
    CurrentInventionPoints: Single; // @offset 0x60
    ResearchLevelPercent: Byte; // @offset 0x64  Selection ceiling, compared with invention level * 12.5.
    ResearchLevelStep: Byte; // @offset 0x65  Increment used when no eligible invention remains.
    Gap66: array[0..1] of Byte; { @offset 102 }
    Population: Integer; // @offset 0x68
    Economy: TPlanetEconomy; // @offset 0x6C
    Gap6D: array[0..2] of Byte; { @offset 109 }
    Money: Integer; // @offset 0x70  Population-funded treasury used by ship generation and refitting.
    OwnerId: Byte; // @offset 0x74
    IsCoalitionOwned: Boolean; // @offset 0x75  Cached OwnerId membership in the five Coalition races.
    RaceId: Byte; // @offset 0x76
    Government: TPlanetGovernment; // @offset 0x77
    Goods: array[0..7] of TGoodsTradePriceEntry; // @offset 0x78
    GoodsScarcityTicks: array[0..7] of Byte; // @offset 0xF8
    GoodsSurplusTicks: array[0..7] of Byte; // @offset 0x100
    TextQuestId: Integer; // @offset 0x108 // -1 when no text quest is assigned.
    RangerRelations: TList; // @offset 0x10C  Integer scores stored in pointer slots, indexed by Galaxy.Rangers.
    EquipmentShop: TObjectList; // @offset 0x110  Owned TItem stock.
    Warriors: TObjectList; // @offset 0x114  Garrison roster; Destroy clears it before freeing the list to avoid freeing ships owned elsewhere.
    HomeRangerCount: Integer; // @offset 0x118
    HomeTransportCount: Integer; // @offset 0x11C  TTransport instances based here, including liners and diplomats.
    WaterTiles: Integer; // @offset 0x120
    WaterExplored: Integer; // @offset 0x124
    LandTiles: Integer; // @offset 0x128
    LandExplored: Integer; // @offset 0x12C
    HillTiles: Integer; // @offset 0x130
    HillExplored: Integer; // @offset 0x134
    ProbeOrbitCount: Byte; // @offset 0x138  Available probe trajectories on the exploration screen; serialized as OrbitCnt.
    HasPlayerLanded: Boolean; // @offset 0x139  First player landing sets this; counts for EXPLORER only if OwnerId=6 then. Saved since version 99.
    Gap13A: array[0..1] of Byte; { @offset 314 }
    SurfaceLootEntries: TList; // @offset 0x13C  Owns allocated PPlanetSurfaceLootEntry records and their items; may be nil.
    GraphicRadius: Integer; // @offset 0x140  Generated from the sprite template; saved as a Word.
    Graphic: TPlanetSE; // @offset 0x144  Retained reference, released by Destroy.
    GraphName: WideString; // @offset 0x148
    Satellites: TObjectList; // @offset 0x14C  Owned TSputnik entries.
    LastFilmPosition: TPoint; // @offset 0x150
    FilmObject: TEFilmObj; // @offset 0x158  Borrowed from PrimaryFilm.
    NoLanding: Boolean; // @offset 0x15C
    ShopUpdateMode: Byte; // @offset 0x15D  TShopUpdateMode value (Script.NoShopUpdate); LoadFromBuffer temporarily stores the packed flag byte here before masking to bits 0..1.
    NoAutomaticShipSpawning: Boolean; // @offset 0x15E  Script.PlanetExtraFlags bit 0.
    NoRandomEvents: Boolean; // @offset 0x15F  Script.PlanetExtraFlags bit 1.
    IsMainPiratePlanet: Boolean; // @offset 0x160  Identifies the clan home planet independently of OwnerId.
    Gap161: array[0..2] of Byte; { @offset 353 }
    CustomFaction: WideString; // @offset 0x164  Overrides the star faction in GetFactionResourceName.

    constructor Create; // @addr 0x76A534 @ida "TPlanet *__usercall $name@<eax>(void *SelfOrClass@<eax>, unsigned __int8 Allocate@<dl>);"
    destructor Destroy; override; // @addr 0x76A62C @ida "void __usercall $name(TPlanet *Self@<eax>, __int8 DestroyFlags@<dl>);"
    procedure InitGenerated(Star: TStar; TotalPlanetCount: Integer; InhabitedCountOrSpecialMode: Integer); // @addr 0x76A7AC @note "Fourth argument: 0 selects the Solar System, 1..3 limit inhabited planets, 10/11 select special systems. Caller inserts Self into the star's planet list."
    procedure InitDominatorSpawnProxy(Star: TStar); // @addr 0x76DE7C @note "Only sets CurrentStar, OwnerId=5 and all invention levels to 8; used by the separate Dominator spawn planet."
    procedure InitGeneratedUninhabited(Star: TStar); // @addr 0x76DEB8 @note "Creates graphics, surface terrain, loot and initial market/research state; caller owns planet registration."
    procedure SaveToBuffer(Buffer: TBufEC); // @addr 0x76FC8C
    procedure LoadFromBuffer(Buffer: TBufEC; Galaxy: TGalaxy); // @addr 0x7702C4
    procedure SaveToBlock(Block: TBlockParEC); // @addr 0x770CA8
    procedure LoadFromBlock(Block: TBlockParEC); // @addr 0x772360 @note "Loads editable text fields, updates existing items/ships and processes creation requests. The first matching item name ends the search even when its type is disallowed or creation returns nil."
    procedure ResolveLoadedReferences(Galaxy: TGalaxy); // @addr 0x773C4C @note "Forwards Galaxy from TStar.ResolveLoadedReferences to shop, garrison and surface item resolvers; removes incompatible main-pirate-planet modules from saves older than 106."
    function TrySpawnDominator: Pointer; // @addr 0x773DF4 @note "Daily strength, control and delay gates; returns nil when no ship is spawned."
    procedure NextDay; // @addr 0x774348
    procedure TryDispatchPirateAttacks; // @addr 0x7764B8 @note "Uses Self's random state for galaxy-wide attacks; disabled by pirate ending 3."
    procedure TrySpawnPirateBaseRaid; // @addr 0x776A94 @note "Targets a pirate base in a Coalition system; disabled by pirate endings 3 and 5."
    procedure InitializeFilmState(StepIndex: Integer; RecordFilm: Boolean); // @addr 0x77701C @note "Always initializes LastFilmPosition; optionally creates film entries for the planet and satellites."
    procedure AdvanceOrbitStep(StepIndex: Integer; RecordFilm: Boolean); // @addr 0x7773E4
    function PredictPosition(StepsAhead: Integer): TPointF; // @addr 0x7774F4 @ida "void __usercall $name(TPlanet *Self@<eax>, int StepsAhead@<edx>, TPointF *Result@<ecx>);"
    function RequestDialog: Boolean; // @addr 0x777544 @note "Queues planet dialogue to the UI thread and waits for its event; requires normal-space player state."
    procedure UpdateOwnerFlags; // @addr 0x7775D8
    procedure UpdateMarketState; // @addr 0x777604
    procedure TriggerGovernmentRevolution; // @addr 0x777D6C
    procedure TryTriggerEconomicEvent; // @addr 0x7781C4 @note "May trigger a revolution, goods scarcity or surplus and publish planet news; honors NoRandomEvents."
    procedure HandleAsteroidImpact(Asteroid: Pointer); // @addr 0x779668 @note "Native no-op. TStar.NextDay calls this after detecting a collision; the caller handles impact effects, debris and asteroid respawn."
    procedure CollectScriptDialogChoices(Choices: TStringsEC); // @addr 0x779678 @note "Clears Choices, appends matching nonempty planet-binding titles and stores the owning TScript as each entry's data."
    function GetSurfaceAnimationMask: Integer; // @addr 0x779790 @note "Returns -1 when unavailable; otherwise combines a surface family in bits 24..31 with eligible animation bits."
    function GetGovernmentPortraitGraph: WideString; // @addr 0x779A68 @ida "void __usercall $name(TPlanet *Self@<eax>, unsigned __int16 **Result@<edx>);" @note "Seed-based StyleFace selection, excluding the player's portrait."
    function GetFullName(Separator: WideString): WideString; // @addr 0x779C68 @ida "void __usercall $name(TPlanet *Self@<eax>, unsigned __int16 *Separator@<edx>, unsigned __int16 **Result@<ecx>);" @note "Main Pirate Planet returns its name without the localized planet prefix."
    function GetPosition: TPointF; // @addr 0x779D1C @ida "void __usercall $name(TPlanet *Self@<eax>, TPointF *Result@<edx>);"
    function GetInfoText(ForMap: Boolean): WideString; // @addr 0x779D3C @ida "void __usercall $name(TPlanet *Self@<eax>, bool ForMap@<dl>, unsigned __int16 **Result@<ecx>);" @note "ForMap suppresses the artifact treasure hint and can append a Pirate Clan warning."
    function GetGovernmentName: WideString; // @addr 0x77A5A0 @ida "void __usercall $name(TPlanet *Self@<eax>, unsigned __int16 **Result@<edx>);"
    function GetNativeRaceName: WideString; // @addr 0x77A5D0 @ida "void __usercall $name(TPlanet *Self@<eax>, unsigned __int16 **Result@<edx>);" @note "Localized DisplayName for RaceToOwner(RaceId)."
    function GetFactionResourceName: WideString; // @addr 0x77A604 @ida "void __usercall $name(TPlanet *Self@<eax>, unsigned __int16 **Result@<edx>);" @note "Faction/series/internal owner identifier used for resource selection."
    function CalculateBasePopulation: Integer; // @addr 0x77A734 @note "Maps Radius 60..100 to population 100000..1000000 with clamping and rounding."
    function CountPlanetsOfSameRace: Integer; // @addr 0x77A77C @note "For OwnerId=6 counts all uninhabited planets; otherwise counts non-uninhabited planets with the same RaceId. Includes Self."
    function FindUnchartedNeighborConstellation: TConstellation; // @addr 0x77A808 @note "First adjacent invisible constellation, excluding ID 20; borrowed result or nil."
    function FindNearestPlanetByOwnerMask(OwnerMask: TOwnerMask): TPlanet; // @addr 0x77A890 @ida "TPlanet *__usercall $name@<eax>(TPlanet *Self@<eax>, TOwnerMask OwnerMask@<dl>);" @note "Searches stars in CurrentStar's distance order, then each star's planet list; no planet-distance tie break."
    procedure NormalizeSurfaceLootEntries; // @addr 0x77A940 @note "Sorts by SurfaceTileIndex and moves overlapping markers to free cells of the 14-by-7 display grid."
    function GetTotalSurfaceTileCount: Integer; // @addr 0x77AD20
    function GetUnexploredSurfaceTileCount: Integer; // @addr 0x77AD50 @note "Returns zero unless OwnerId=6."
    function AddSurfaceLootEntry(Item: TItem): Boolean; // @addr 0x77AD98 @note "Takes item ownership, allocates a 12-byte entry and always returns true on completion. Requires positive surface area; resets exploration if fully explored."
    function TryResetSurfaceLootAfterLongAbsence: Boolean; // @addr 0x77AFB4 @note "Requires OwnerId=6, at least 720 days without a player visit and no deployed player probe here. Clears unavailable loot flags and resets exploration if any flag changed."
    procedure BoostInventionLevels(Count: Integer); // @addr 0x77B0D8 @note "Increments the current track, clears its progress and selects the next track after every increment."
    procedure SelectCurrentInvention; // @addr 0x77B120 @note "Chooses among tracks permitted by ResearchLevelPercent and main technology slot 7; raises if no choice is found."
    procedure AdvanceInventionProgress; // @addr 0x77B28C @note "Uses the difficulty multiplier; completion requires progress strictly above 100. Levels cap at 8 and excess progress is discarded."
    function CalculateInventionProgressRate: Single; // @addr 0x77B4EC @note "Radius factor times economy and race multipliers; excludes the difficulty multiplier."
    function BuyRanger(MoneyPercent: Integer): Pointer; // @addr 0x77B55C
    function SpawnTransport(Kind: Byte; MoneyPercent: Integer): Pointer; // @addr 0x77B694 @note "Kind 0 randomizes the subtype, 3 selects transport, 4 liner, and all others diplomat. Result is owned by CurrentStar.Ships."
    function BuyPirate(MoneyPercent: Integer): Pointer; // @addr 0x77B794
    function SpawnTranclucator(BasicEquipment: Boolean): Pointer; // @addr 0x77B854 @note "Creates an unowned Tranclucator docked here and inserts it into CurrentStar.Ships."
    function BuyWarrior(MoneyPercent: Integer): Pointer; // @addr 0x77B8B8 @note "Creates a TPirate for Pirate Clan ownership, otherwise a TWarrior."
    function BuyFlagship(MoneyPercent: Integer): Pointer; // @addr 0x77BC28 @note "Generates a warrior with WarriorType=1 and scales its budget by Coalition control."
    function SpawnWeightedDominatorShip: Pointer; // @addr 0x77BDD4 @note "Excludes boss type; suppresses Bertors when the constellation already has one of this series or Self is the spawn proxy."
    function SpawnDominatorShip(Kind: TKlingType): Pointer; // @addr 0x77BF70
    function GenerateShipForScriptGroup(Group: Pointer): Pointer; // @addr 0x77C010 @note "Uses group owner/type/equipment constraints; returns nil for a boss request. Temporarily changes planet ownership, star series and global technology."
    function RelationToRanger(RangerIndex: Integer): Integer; // @addr 0x77C9C4
    procedure SetRelationLevelToRanger(Ranger: Pointer; Level: TRelationLevel); // @addr 0x77CD00
    procedure ChangeRelationToRanger(Ranger: Pointer; Amount: Integer); // @addr 0x77CE88
    function RelationToShip(Ship: Pointer): TPercent; // @addr 0x77CFF4
    function GetRelationLevelToShip(Ship: Pointer): TRelationLevel; // @addr 0x77D484
    function GetRelationLevelTextToShip(Ship: Pointer): WideString; // @addr 0x77D51C @ida "void __usercall $name(TPlanet *Self@<eax>, TShip *Ship@<edx>, unsigned __int16 **Result@<ecx>);"
    function GetCivilInfoText: WideString; // @addr 0x77D554 @ida "void __usercall $name(TPlanet *Self@<eax>, unsigned __int16 **Result@<edx>);"
    function HasHostileShipsInSystem: Boolean; // @addr 0x77D8B4 @note "Tests normal-space ships in CurrentStar for RelationToShip < 10."
    function SelectEquipmentOfferSpecialMicroModule(Item: TEquipment): Integer; // @addr 0x77D924 @note "Returns a zero-based module index or -1; advances planet RNG."
    function SelectHullOfferSpecialMicroModule(Hull: THull): Integer; // @addr 0x77DB88 @note "Returns a zero-based module index or -1; advances planet RNG."
    function SelectWeaponOfferSpecialMicroModule(Weapon: TWeapon): Integer; // @addr 0x77DDEC @note "Returns a zero-based module index or -1; advances planet RNG."
    procedure RefreshEquipmentShopInventory; // @addr 0x77E050 @note "Weekly replacement/generation gate; disabled by sumDisabled and sumGoodsOnly."
    function GenerateHullOffer(Ship: Pointer): THull; // @addr 0x77E25C
    function GenerateWeaponOffer(Ship: Pointer): TWeapon; // @addr 0x77E8C8 @note "New item or nil; does not add it to EquipmentShop."
    function GenerateEquipmentOffer(Ship: Pointer; ItemType: Byte): TEquipment; // @addr 0x77EC28
    function BuildEquipmentOfferBatch(Ship: Pointer; UnusedForceGeneratedOffers: Boolean): TObjectList; // @addr 0x77EF8C @note "Returns a new owning list of generated equipment, using the race quota table. Caller forwards ForceGeneratedOffers in CL; this routine saves but never reads it."
    function CalculateEquipmentShopTargetCount: Integer; // @addr 0x77F0E0 @note "Population, economy and deterministic turn jitter adjust race quotas; clamps to 10..20."
    function CountEquipmentShopItemsInBucket(ItemType: Byte): Integer; // @addr 0x77F1D8 @note "Bucket 50 includes all weapon types 50..68; other buckets require an exact type."
    function RemoveSimilarEquipmentShopItem(Item: TEquipment): Boolean; // @addr 0x77F250 @note "Frees at most one other stock item of the same type and level, protecting named script items. Does not insert Item."
    procedure ForceGoodsScarcity(StartEvent: Boolean; GoodsMask: TItemTypeMask); // @addr 0x77F344 @ida "void __usercall $name(TPlanet *Self@<eax>, bool StartEvent@<dl>, TItemTypeMask *GoodsMask@<ecx>);"
    procedure ForceGoodsSurplus(StartEvent: Boolean; GoodsMask: TItemTypeMask); // @addr 0x77F510 @ida "void __usercall $name(TPlanet *Self@<eax>, bool StartEvent@<dl>, TItemTypeMask *GoodsMask@<ecx>);"
    function CountBailablePrisoners: Integer; // @addr 0x77F71C @note "Counts local imprisoned rangers/pirates with a positive remaining prison term and no incompatible script state."
    function GetGovernmentBackgroundGraph: WideString; // @addr 0x77F7B8 @ida "void __usercall $name(TPlanet *Self@<eax>, unsigned __int16 **Result@<edx>);"
    function BuildNonCivilTreasureHintText: WideString; // @addr 0x77F89C @ida "void __usercall $name(TPlanet *Self@<eax>, unsigned __int16 **Result@<edx>);"
    function BuildGovernmentGreeting: WideString; // @addr 0x77FEEC @ida "void __usercall $name(TPlanet *Self@<eax>, unsigned __int16 **Result@<edx>);"
  end;

var

// Nested in TPlanet.TryDispatchPirateAttacks. All four helpers receive its EBP
// as a caller-popped static link, including calls between sibling helpers.
// Captures relative to ParentFrame:
//   -04 target star; -08 action; -0C target pirate count; -10 eligible source count;
//   -14 source star; -18 target opposition count; -28 target pirate strength;
//   -38 target opposition strength; -3C planet supplying RNG; -48 source pirate strength;
//   -4C current ship; -50 dispatch limit; -54 ship index; -58 dispatched count.
// All three captured strength values are ten-byte Extended, not Double.
// Action 0 skips; 1 rebalances a Pirate system; 2 reinforces a threatened Pirate
// system; 3 reinforces pirates in a foreign system; 4 starts a new attack.
// Dispatch limit is count div 4 for action 1, otherwise count - count div 4.
// Native loop tests dispatched <= limit, so it can send limit+1 eligible ships.
  EconomicEventChance: Integer = 4; // @addr $87C0F8 Compared against an inclusive 0..100 roll for each economic event.
  DominatorSpawnWeights: TDominatorSpawnWeightTable = (
    (0, 50, 50, 100, 200, 600, 0, 0),
    (0, 50, 50, 150, 250, 500, 2, 0),
    (0, 50, 100, 200, 250, 400, 10, 0),
    (0, 100, 100, 250, 250, 300, 20, 0),
    (0, 100, 150, 300, 250, 200, 30, 0)); // @addr 0x87C0FC @note "Five 32-byte rows, eight Integer weights in TKlingType order; SpawnWeightedDominatorShip selects row 1..5 from faction control."
  MainPiratePlanet: TPlanet; // @addr 0x889D04 @note "Script.PlanetPirateClan; borrowed reference, retained after PirateWin(3)."

implementation

uses Windows, GI_Tail, GR_Main, Globals, GlobalsV, Math, SE_Process, SE_Space, SysUtils, aConst, aKling, aNormalShip, aPirate, aPlayer, aRanger, aRuins, aScript, aShip, aTranclucator, aTransport, aWarrior, fEquipmentShop;

{ @routine $76A334 TSputnik_Create }
constructor TSputnik.Create;
begin
  inherited Create;
  if Galaxy <> nil then
  begin
    Id := Galaxy.NextSputnikId;
    Inc(Galaxy.NextSputnikId);
  end;
end;
{ @end $76A334 }

{ @routine $76A39C TSputnik_Destroy }
destructor TSputnik.Destroy;
begin
  if Graphic <> nil then ReleaseSpaceObject(TObjectSE(Graphic));
  inherited Destroy;
end;
{ @end $76A39C }

{ @routine $76A3E4 TSputnik_SaveToBuffer }
procedure TSputnik.SaveToBuffer(Buffer: TBufEC);
var State: TBufEC;
begin
  Buffer.AddDWord(Id);
  Buffer.AddWideStringZ(Graphic.GraphKey);
  State := Graphic.BuildStateBuffer;
  Buffer.AddBuffer(State);
  State.Free;
  Buffer.AddSingle(Graphic.OrbitAngle);
end;
{ @end $76A3E4 }

{ @routine $76A448 TSputnik_LoadFromBuffer }
procedure TSputnik.LoadFromBuffer(Buffer: TBufEC; Galaxy: TGalaxy);
var State: TBufEC;
begin
  Id := Buffer.GetUInt32;
  if Galaxy.NextSputnikId <= Id then Galaxy.NextSputnikId := Id + 1;
  RetainSpaceObject(TObjectSE(Graphic), TSputnikSE.Create(Buffer.ReadWideString, Classes.Point(0, 0)));
  State := TBufEC.Create;
  Buffer.ReadLengthPrefixedBuffer(State);
  Graphic.LoadStateBuffer(State);
  State.Free;
  Graphic.OrbitAngle := Buffer.GetSingle;
end;
{ @end $76A448 }

{ @routine $76A534 TPlanet_Create }
constructor TPlanet.Create;
begin
  inherited Create;
  if aGalaxy.Galaxy <> nil then
  begin
    Id := aGalaxy.Galaxy.NextPlanetId;
    Inc(aGalaxy.Galaxy.NextPlanetId);
    GenerationSeed := NextRandomIntRange(100000, MaxInt, aGalaxy.Galaxy.RandomState);
  end;
  RandomState := GenerationSeed;
  Warriors := TObjectList.Create;
  RangerRelations := TObjectList.Create;
  EquipmentShop := TObjectList.Create;
  Satellites := TObjectList.Create;
  Graphic := nil;
  Reserved34 := 0;
end;
{ @end $76A534 }

{ @routine $76A62C TPlanet_Destroy }
destructor TPlanet.Destroy;
var
  i: Integer;
  Entry: PPlanetSurfaceLootEntry;
begin
  Satellites.Free;
  Warriors.Clear;
  Warriors.Free;
  Warriors := nil;
  if aKling.DominatorSpawnPlanet <> Self then
  begin
    i := aGalaxy.Galaxy.Planets.IndexOf(Self);
    if i >= 0 then aGalaxy.Galaxy.Planets.Delete(i);
  end;
  // Native code deletes entries but leaves the RangerRelations list allocated.
  for i := RangerRelations.Count - 1 downto 0 do RangerRelations.Delete(i);
  if Graphic <> nil then ReleaseSpaceObject(TObjectSE(Graphic));
  EquipmentShop.Free;
  EquipmentShop := nil;
  if SurfaceLootEntries <> nil then
  begin
    for i := 0 to SurfaceLootEntries.Count - 1 do
    begin
      Entry := SurfaceLootEntries[i];
      Entry.Item.Free;
      Entry.Item := nil;
      Dispose(Entry);
    end;
    SurfaceLootEntries.Free;
    SurfaceLootEntries := nil;
  end;
  inherited Destroy;
end;
{ @end $76A62C }

{ @routine $76A7AC TPlanet_InitGenerated }
procedure TPlanet.InitGenerated(Star: TStar; TotalPlanetCount, InhabitedCountOrSpecialMode: Integer);
{ Self is added to Star.Planets by the caller. UnusedRadius and UnusedItem
  retain unreferenced native frame slots, as in InitGeneratedUninhabited. }
var
  OtherPlanet, PreviousPlanet: TPlanet;
  Invention, Good: Byte;
  Quantity, Count, I, Part, LeastOwnerPlanetCount, ExistingRing, ModuleIndex: Integer;
  SavedRandomState: Cardinal;
  EconomyRoll: Integer;
  PreviousExtent, SatelliteRadius, UnusedRadius, MinOrbitRadius, MaxOrbitRadius: Double;
  GovernmentCandidate: TPlanetGovernment;
  ItemOwner, OwnerLoop: Byte;
  BlockName: WideString;
  Satellite: TSputnik;
  SatelliteCount: Integer;
  SatelliteConfig: TBlockParEC;
  Item: TEquipment;
  ItemType: Byte;
  Series: Integer;
  GovernmentRoll, RingKind: Byte;
  TemplateAvailable, AllowRing, IsSolar: Boolean;
  HullType: Byte;
  UnusedItem: TItem;
  Loot: TEquipmentWithActCode;
  Module: TMicroModule;
  Cistern: TCistern;
  GoodsItem: TGoods;
  Weight, Level: Integer;
  WeaponInfo: PWeaponInfo;
  MinSizeFactor, MaxSizeFactor: Single;
  MinLevel, MaxLevel, WeaponTechLevel: Integer;
  GeneratedWeapon: TWeapon;
begin
  CurrentStar := Star;
  if InhabitedCountOrSpecialMode = 0 then IsSolar := True
  else IsSolar := False;
  if IsSolar then
  begin
    RaceId := Byte(oiHuman);
    Name := LanguageDataConfig.GetBlock('PlanetName').GetBlock('Solar').GetParamValue(Star.Planets.Count);
    OrbitalVelocity := (NextRandomIntRange(1, 1, RandomState) * 2 - 1) * (4.5 - Star.Planets.Count / 2);
    Orbit.AngleDegrees := NextRandomIntRange(0, 359, RandomState);
    SpriteTemplateIndex := FindPlanetSpaceTemplateIndex(1, Star.Planets.Count + 1);
    GraphicRadius := PlanetSpaceTemplates[SpriteTemplateIndex].Radius;
    RetainSpaceObject(TObjectSE(Graphic), TPlanetSE.Create);
    PlanetSpaceTemplates[SpriteTemplateIndex].SpaceObject.CopyTo(Graphic);
    GraphName := Graphic.GraphKey;
    Radius := GraphicRadius;
    Graphic.SetPosition(PolarToPoint(Orbit));
    Graphic.SetRotationTimerInterval(SeededRandomIntRange(60, 100, Star.Planets.Count * 3 + 47));
    Graphic.SetSurfaceMapStep(-1);
    Graphic.OrbitalVelocity := OrbitalVelocity;
    case Star.Planets.Count of
      0:
        begin
          Orbit.Radius := Radius + Star.SystemRadius + 175;
          OwnerId := Byte(oiUninhabited);
          Government := pgAnarchy;
          Economy := peAgricultural;
        end;
      1:
        begin
          PreviousPlanet := TPlanet(Star.Planets[Star.Planets.Count - 1]);
          Orbit.Radius := PreviousPlanet.Orbit.Radius + PreviousPlanet.Radius + Radius + 200;
          OwnerId := Byte(oiHuman);
          Government := pgDemocracy;
          Economy := peAgricultural;
          Population := CalculateBasePopulation;
        end;
      2:
        begin
          PreviousPlanet := TPlanet(Star.Planets[Star.Planets.Count - 1]);
          Orbit.Radius := PreviousPlanet.Orbit.Radius + PreviousPlanet.Radius + Radius + 200;
          OwnerId := Byte(oiHuman);
          Government := pgDemocracy;
          Economy := peIndustrial;
          Population := 1000000;
          Satellite := TSputnik.Create;
          Satellites.Add(Satellite);
          MinOrbitRadius := Round(Radius * 1.3);
          RetainSpaceObject(TObjectSE(Satellite.Graphic), TSputnikSE.Create('Sputnik.Moon', Classes.Point(0, 0)));
          Satellite.Graphic.DepthOrder := 0;
          Satellite.Graphic.OrbitCenter := GetPosition;
          Satellite.Graphic.OrbitRadius := MinOrbitRadius;
          Satellite.Graphic.OrbitAngle := 180;
          Satellite.Graphic.OrbitAngleStep := 1.1;
          Satellite.Graphic.OrbitTimerInterval := 30;
          Satellite.Graphic.OrbitInclination := 70;
          Satellite.Graphic.OrbitRotation := 250;
          Satellite.Graphic.MinDisplayRadius := Round(GeneratedSatelliteBaseRadius * 1.2);
          Satellite.Graphic.MaxDisplayRadius := Round(GeneratedSatelliteBaseRadius * 1.5);
          Satellite.Graphic.RotationTimerInterval := 25;
          Satellite.Graphic.SurfaceMapStep := 1;
        end;
      3:
        begin
          PreviousPlanet := TPlanet(Star.Planets[Star.Planets.Count - 1]);
          Orbit.Radius := PreviousPlanet.Orbit.Radius + PreviousPlanet.Radius + Radius + 200 +
            Round(200 - RemapClamped(Star.Planets.Count, 1, 6, 0, 200));
          OwnerId := Byte(oiHuman);
          Government := pgDictatorship;
          Economy := peIndustrial;
          Population := 100000;
          SatelliteCount := 2;
          for I := 0 to SatelliteCount - 1 do
          begin
            Satellite := TSputnik.Create;
            Satellites.Add(Satellite);
            MinOrbitRadius := Round(Radius * 1.3);
            MaxOrbitRadius := Radius * 2;
            RetainSpaceObject(TObjectSE(Satellite.Graphic), TSputnikSE.Create('Sputnik.Mars' + IntToStr(I), Classes.Point(0, 0)));
            Satellite.Graphic.DepthOrder := I;
            Satellite.Graphic.OrbitCenter := GetPosition;
            Satellite.Graphic.OrbitRadius := Round(RemapClamped(I, 0, 3, MinOrbitRadius, MaxOrbitRadius));
            Satellite.Graphic.OrbitAngle := NextRandomIntRange(0, 360, RandomState);
            Satellite.Graphic.OrbitAngleStep := 1 + NextRandomUnitFloat(RandomState);
            Satellite.Graphic.OrbitTimerInterval := 30;
            Satellite.Graphic.OrbitInclination := NextRandomIntRange(50, 120, RandomState);
            Satellite.Graphic.OrbitRotation := NextRandomIntRange(200, 350, RandomState);
            Satellite.Graphic.MinDisplayRadius := GeneratedSatelliteBaseRadius;
            Satellite.Graphic.MaxDisplayRadius := Round(Satellite.Graphic.MinDisplayRadius * 1.5);
            Satellite.Graphic.RotationTimerInterval := 25;
            Satellite.Graphic.SurfaceMapStep := 1;
          end;
        end;
      4:
        begin
          PreviousPlanet := TPlanet(Star.Planets[Star.Planets.Count - 1]);
          Orbit.Radius := PreviousPlanet.Orbit.Radius + PreviousPlanet.Radius + Radius + 200 +
            Round(200 - RemapClamped(Star.Planets.Count, 1, 6, 0, 200));
          OwnerId := Byte(oiUninhabited);
          Government := pgAnarchy;
          Economy := peAgricultural;
          SatelliteCount := 4;
          for I := 0 to SatelliteCount - 1 do
          begin
            Satellite := TSputnik.Create;
            Satellites.Add(Satellite);
            MinOrbitRadius := Round(Radius * 1.3);
            MaxOrbitRadius := Radius * 2;
            RetainSpaceObject(TObjectSE(Satellite.Graphic), TSputnikSE.Create('Sputnik.' +
              GameDataConfig.GetBlockByPath('SE.Sputnik').GetBlockNameByIndex(NextRandomIntRange(0,
                GameDataConfig.GetBlockByPath('SE.Sputnik').GetBlockCount - 1, RandomState)), Classes.Point(0, 0)));
            Satellite.Graphic.DepthOrder := I;
            Satellite.Graphic.OrbitCenter := GetPosition;
            Satellite.Graphic.OrbitRadius := Round(RemapClamped(I, 0, 3, MinOrbitRadius, MaxOrbitRadius));
            Satellite.Graphic.OrbitAngle := NextRandomIntRange(0, 360, RandomState);
            Satellite.Graphic.OrbitAngleStep := 1 + NextRandomUnitFloat(RandomState);
            Satellite.Graphic.OrbitTimerInterval := NextRandomIntRange(30, 35, RandomState);
            Satellite.Graphic.OrbitInclination := NextRandomIntRange(50, 120, RandomState);
            Satellite.Graphic.OrbitRotation := NextRandomIntRange(200, 350, RandomState);
            Satellite.Graphic.MinDisplayRadius := GeneratedSatelliteBaseRadius;
            Satellite.Graphic.MaxDisplayRadius := Round(RemapClamped(NextRandomUnitFloat(RandomState) / 1,
              0, 1, Satellite.Graphic.MinDisplayRadius * 1.3,
              Min(MaximumSatelliteTemplateRadius, Satellite.Graphic.MinDisplayRadius * 2)));
            Satellite.Graphic.RotationTimerInterval := 25;
            Satellite.Graphic.SurfaceMapStep := 1;
          end;
        end;
      5:
        begin
          PreviousPlanet := TPlanet(Star.Planets[Star.Planets.Count - 1]);
          Orbit.Radius := PreviousPlanet.Orbit.Radius + PreviousPlanet.Radius + Radius + 200 +
            Round(200 - RemapClamped(Star.Planets.Count, 1, 6, 0, 200));
          OwnerId := Byte(oiUninhabited);
          Government := pgRepublic;
          Economy := peMixed;
          Population := 120000;
          Graphic.SetRingKind(22);
        end;
      6:
        begin
          PreviousPlanet := TPlanet(Star.Planets[Star.Planets.Count - 1]);
          Orbit.Radius := PreviousPlanet.Orbit.Radius + PreviousPlanet.Radius + Radius + 200 +
            Round(200 - RemapClamped(Star.Planets.Count, 1, 6, 0, 200));
          OwnerId := Byte(oiUninhabited);
          Government := pgAnarchy;
          Economy := peAgricultural;
          SatelliteCount := 1;
          for I := 0 to SatelliteCount - 1 do
          begin
            Satellite := TSputnik.Create;
            Satellites.Add(Satellite);
            MinOrbitRadius := Round(Radius * 1.3);
            MaxOrbitRadius := Radius * 2;
            RetainSpaceObject(TObjectSE(Satellite.Graphic), TSputnikSE.Create('Sputnik.' +
              GameDataConfig.GetBlockByPath('SE.Sputnik').GetBlockNameByIndex(NextRandomIntRange(0,
                GameDataConfig.GetBlockByPath('SE.Sputnik').GetBlockCount - 1, RandomState)), Classes.Point(0, 0)));
            Satellite.Graphic.DepthOrder := I;
            Satellite.Graphic.OrbitCenter := GetPosition;
            Satellite.Graphic.OrbitRadius := Round(RemapClamped(I, 0, 3, MinOrbitRadius, MaxOrbitRadius));
            Satellite.Graphic.OrbitAngle := NextRandomIntRange(0, 360, RandomState);
            Satellite.Graphic.OrbitAngleStep := 1 + NextRandomUnitFloat(RandomState);
            Satellite.Graphic.OrbitTimerInterval := 30;
            Satellite.Graphic.OrbitInclination := NextRandomIntRange(50, 120, RandomState);
            Satellite.Graphic.OrbitRotation := NextRandomIntRange(1, 359, RandomState);
            Satellite.Graphic.MinDisplayRadius := GeneratedSatelliteBaseRadius;
            Satellite.Graphic.MaxDisplayRadius := Round(RemapClamped(NextRandomUnitFloat(RandomState) / 1,
              0, 1, MaximumSatelliteTemplateRadius / 2, MaximumSatelliteTemplateRadius));
            Satellite.Graphic.RotationTimerInterval := 25;
            Satellite.Graphic.SurfaceMapStep := 1;
          end;
        end;
    end;
  end
  else
  begin
    if InhabitedCountOrSpecialMode > 3 then
    begin
      if (Star.Planets.Count = 1) and (InhabitedCountOrSpecialMode = 10) then
      begin
        OwnerId := Byte(oiPirate);
        RaceId := Byte(oiHuman);
        IsMainPiratePlanet := True;
        MainPiratePlanet := Self;
      end
      else if (InhabitedCountOrSpecialMode = 11) and (Star.Planets.Count < 5) then
      begin
        OwnerId := Byte(oiPirate);
        RaceId := Star.Planets.Count;
      end
      else OwnerId := Byte(oiUninhabited);
    end
    else
    begin
      Count := 0;
      for I := 0 to Star.Planets.Count - 1 do
      begin
        PreviousPlanet := TPlanet(Star.Planets[I]);
        if PreviousPlanet.OwnerId <> Byte(oiUninhabited) then Inc(Count);
      end;
      if InhabitedCountOrSpecialMode = Count then OwnerId := Byte(oiUninhabited)
      else if (TotalPlanetCount - Star.Planets.Count <= InhabitedCountOrSpecialMode - Count) or
              (NextRandomUnitFloat(RandomState) < 0.7) or
              ((aGalaxy.Galaxy.Stars.IndexOf(Star) < 5) and (Star.Planets.Count = 0)) then
      begin
        case aGalaxy.Galaxy.FindConstellationIndexForStar(CurrentStar) of
          0, 6: begin OwnerId := Byte(oiMaloc); RaceId := Byte(oiMaloc); end;
          1, 5: begin OwnerId := Byte(oiPeleng); RaceId := Byte(oiPeleng); end;
          2, 7: begin OwnerId := Byte(oiHuman); RaceId := Byte(oiHuman); end;
          3, 8: begin OwnerId := Byte(oiFeyan); RaceId := Byte(oiFeyan); end;
          4, 9: begin OwnerId := Byte(oiGaal); RaceId := Byte(oiGaal); end;
        else
          case NextRandomIntRange(0, 4, RandomState) of
            0: begin OwnerId := Byte(oiMaloc); RaceId := Byte(oiMaloc); end;
            1: begin OwnerId := Byte(oiPeleng); RaceId := Byte(oiPeleng); end;
            2: begin OwnerId := Byte(oiHuman); RaceId := Byte(oiHuman); end;
            3: begin OwnerId := Byte(oiFeyan); RaceId := Byte(oiFeyan); end;
            4: begin OwnerId := Byte(oiGaal); RaceId := Byte(oiGaal); end;
          end;
        end;
        if ((Count > 0) or (aGalaxy.Galaxy.FindConstellationIndexForStar(CurrentStar) > 4)) and
           ((NextRandomUnitFloat(RandomState) < 0.2) or (aGalaxy.Galaxy.FindConstellationIndexForStar(CurrentStar) > 9)) and
           (aGalaxy.Galaxy.Stars.IndexOf(Star) > 4) then
        begin
          ItemOwner := 0;
          LeastOwnerPlanetCount := 10000;
          for OwnerLoop := 0 to 4 do
          begin
            if (CurrentStar.CountDistinctInhabitedPlanetOwners = 2) and
               (CurrentStar.CountPlanetsByOwner(OwnerLoop) = 0) then Continue;
            Count := 0;
            for I := 0 to aGalaxy.Galaxy.Planets.Count - 1 do
            begin
              PreviousPlanet := TPlanet(aGalaxy.Galaxy.Planets[I]);
              if PreviousPlanet.OwnerId = OwnerLoop then Inc(Count);
            end;
            if LeastOwnerPlanetCount > Count then
            begin
              LeastOwnerPlanetCount := Count;
              ItemOwner := OwnerLoop;
            end;
          end;
          OwnerId := ItemOwner;
          RaceId := OwnerToRace(ItemOwner);
        end;
      end
      else OwnerId := Byte(oiUninhabited);
    end;
    BlockName := OwnerToSys(OwnerId);
    if OwnerId <> Byte(oiPirate) then Name := ''
    else
    begin
      if InhabitedCountOrSpecialMode = 10 then Quantity := 0
      else Quantity := Star.Planets.Count + 1;
      Name := LanguageDataConfig.GetBlock('PlanetName').GetBlock(BlockName).GetParamValue(Quantity);
    end;
    if (InhabitedCountOrSpecialMode = 10) and (OwnerId = Byte(oiPirate)) then
    begin
      OrbitalVelocity := (NextRandomIntRange(0, 1, RandomState) * 2 - 1) * (4.5 - Star.Planets.Count / 2);
      Orbit.AngleDegrees := NextRandomIntRange(0, 359, RandomState);
      GraphicRadius := 80;
      RetainSpaceObject(TObjectSE(Graphic), TPlanetSE.CreateFromGraph('Ruins.RG', Classes.Point(0, 0)));
      GraphName := Graphic.GraphKey;
      Radius := GraphicRadius;
      Graphic.SetPosition(PolarToPoint(Orbit));
      Graphic.SetRotationTimerInterval(NextRandomIntRange(60, 100, RandomState));
      Graphic.SetSurfaceMapStep(NextRandomIntRange(0, 1, RandomState) * 2 - 1);
      Graphic.OrbitalVelocity := OrbitalVelocity;
      PreviousPlanet := TPlanet(Star.Planets[Star.Planets.Count - 1]);
      Orbit.Radius := PreviousPlanet.Orbit.Radius + PreviousPlanet.Radius + Radius + 200;
    end
    else
    begin
      Count := High(PlanetSpaceTemplates) + 1;
      Part := 0;
      Quantity := NextRandomIntRange(0, Count - 1, RandomState);
      while True do
      begin
        TemplateAvailable := True;
        Inc(Part);
        IncrementWrapped(Quantity, 0, Count - 1);
        if PlanetSpaceTemplates[Quantity].Style = 1 then Continue;
        if CountPlanetsOfSameRace = 0 then
        begin
          if PlanetSpaceTemplates[Quantity].Radius > 80 then Continue;
        end
        else if (CountPlanetsOfSameRace = 1) and (OwnerId <> Byte(oiUninhabited)) then
        begin
          if PlanetSpaceTemplates[Quantity].Radius < 100 then Continue;
        end
        else if Star.Planets.Count > 0 then
        begin
          PreviousPlanet := TPlanet(Star.Planets[Star.Planets.Count - 1]);
          if Abs(PlanetSpaceTemplates[Quantity].Radius - PreviousPlanet.Radius) < 11 then Continue;
        end;
        if Part < Count then
          for I := 0 to aGalaxy.Galaxy.Planets.Count - 1 do
          begin
            OtherPlanet := TPlanet(aGalaxy.Galaxy.Planets[I]);
            if (OtherPlanet.SpriteTemplateIndex = Quantity) and ((OtherPlanet.CurrentStar = Star) or
               (PointDistanceSquared(OtherPlanet.CurrentStar.Position, Star.Position) < 2500)) then
            begin
              TemplateAvailable := False;
              Break;
            end;
          end;
        if TemplateAvailable then Break;
      end;
      SpriteTemplateIndex := Quantity;
      GraphicRadius := PlanetSpaceTemplates[Quantity].Radius;
      RetainSpaceObject(TObjectSE(Graphic), TPlanetSE.Create);
      PlanetSpaceTemplates[Quantity].SpaceObject.CopyTo(Graphic);
      GraphName := Graphic.GraphKey;
      AllowRing := True;
      ExistingRing := 0;
      for I := 0 to Star.Planets.Count - 1 do
      begin
        PreviousPlanet := TPlanet(Star.Planets[I]);
        if PreviousPlanet.Graphic.RingKind > 0 then
        begin
          if ExistingRing > 0 then AllowRing := False;
          ExistingRing := PreviousPlanet.Graphic.RingKind;
        end;
      end;
      if AllowRing and not IsSolar then
      begin
        if (NextRandomUnitFloat(RandomState) < 0.8) and (GraphicRadius > 90) and
           not (ExistingRing in [1, 4, 5]) and (OwnerId <> Byte(oiUninhabited)) then
        begin
          I := 0;
          repeat
            Inc(I);
            RingKind := NextRandomIntRange(1, 9, RandomState);
          until (RingKind in [1, 4, 5]) or (I > 200);
          Graphic.SetRingKind(RingKind);
        end
        else if (NextRandomUnitFloat(RandomState) < 0.4) and (GraphicRadius > 90) then
        begin
          if not (ExistingRing in [21, 22]) then Graphic.SetRingKind(NextRandomIntRange(21, 22, RandomState));
        end
        else if (OwnerId <> Byte(oiUninhabited)) and (GraphicRadius > 70) and (NextRandomUnitFloat(RandomState) < 0.7) then
        begin
          if not (ExistingRing in [1..9]) then Graphic.SetRingKind(NextRandomIntRange(1, 9, RandomState));
        end
        else Graphic.SetRingKind(0);
      end
      else Graphic.SetRingKind(0);
      Radius := GraphicRadius;
      if Star.Planets.Count = 0 then Orbit.Radius := Radius + Star.SystemRadius + 350
      else
      begin
        PreviousPlanet := TPlanet(Star.Planets[Star.Planets.Count - 1]);
        Orbit.Radius := PreviousPlanet.Orbit.Radius + PreviousPlanet.Radius + Radius + 200 +
          Round(200 - RemapClamped(Star.Planets.Count, 1, 6, 0, 200));
      end;
      OrbitalVelocity := (NextRandomIntRange(0, 1, RandomState) * 2 - 1) * (4.5 - Star.Planets.Count / 2);
      Orbit.AngleDegrees := NextRandomIntRange(0, 359, RandomState);
      Graphic.SetPosition(PolarToPoint(Orbit));
      Graphic.SetRotationTimerInterval(NextRandomIntRange(60, 100, RandomState));
      Graphic.SetSurfaceMapStep(NextRandomIntRange(0, 1, RandomState) * 2 - 1);
      Graphic.OrbitalVelocity := OrbitalVelocity;
      SatelliteConfig := GameDataConfig.GetBlockByPath('SE.Sputnik');
      if Graphic.RingKind = 0 then MinOrbitRadius := Round(Radius * 1.3)
      else MinOrbitRadius := Round(Radius * 1.5);
      MaxOrbitRadius := Radius * 2;
      if Graphic.RingKind = 0 then SatelliteCount := NextRandomIntRange(1, 4, RandomState)
      else if Graphic.RingKind < 20 then SatelliteCount := NextRandomIntRange(0, 4, RandomState)
      else SatelliteCount := 0;
      if Star.Planets.Count > 0 then
      begin
        PreviousPlanet := TPlanet(Star.Planets[Star.Planets.Count - 1]);
        if PreviousPlanet.Satellites.Count > 0 then
        begin
          if Graphic.RingKind > 0 then SatelliteCount := 0
          else if OwnerId = Byte(oiUninhabited) then SatelliteCount := 0
          else SatelliteCount := Min(SatelliteCount, 1);
        end;
      end;
      PreviousExtent := 0;
      if SatelliteCount > 0 then
      for I := 0 to SatelliteCount - 1 do
      begin
        if SatelliteCount = 1 then SatelliteRadius := MinOrbitRadius
        else SatelliteRadius := Round(RemapClamped(I, 0, 3, MinOrbitRadius, MaxOrbitRadius));
        if (I <= 0) or (SatelliteRadius >= PreviousExtent) then
        begin
          Satellite := TSputnik.Create;
          Satellites.Add(Satellite);
          RetainSpaceObject(TObjectSE(Satellite.Graphic), TSputnikSE.Create('Sputnik.' +
            SatelliteConfig.GetBlockNameByIndex(NextRandomIntRange(0, SatelliteConfig.GetBlockCount - 1, RandomState)),
            Classes.Point(0, 0)));
          Satellite.Graphic.DepthOrder := I;
          Satellite.Graphic.OrbitCenter := GetPosition;
          if SatelliteCount = 1 then Satellite.Graphic.OrbitRadius := MinOrbitRadius
          else Satellite.Graphic.OrbitRadius := Round(RemapClamped(I, 0, 3, MinOrbitRadius, MaxOrbitRadius));
          Satellite.Graphic.OrbitAngle := NextRandomIntRange(0, 360, RandomState);
          Satellite.Graphic.OrbitAngleStep := 1 + NextRandomUnitFloat(RandomState);
          Satellite.Graphic.OrbitTimerInterval := NextRandomIntRange(28, 35, RandomState);
          Satellite.Graphic.OrbitInclination := NextRandomIntRange(50, 120, RandomState);
          Satellite.Graphic.OrbitRotation := NextRandomIntRange(200, 350, RandomState);
          Satellite.Graphic.MinDisplayRadius := Round(RemapClamped(NextRandomUnitFloat(RandomState) / SatelliteCount,
            0, 1, GeneratedSatelliteBaseRadius, GeneratedSatelliteBaseRadius * 2));
          Satellite.Graphic.MaxDisplayRadius := Round(RemapClamped(NextRandomUnitFloat(RandomState) / 1,
            0, 1, Satellite.Graphic.MinDisplayRadius * 1.3,
            Min(MaximumSatelliteTemplateRadius, Satellite.Graphic.MinDisplayRadius * 2)));
          PreviousExtent := Satellite.Graphic.OrbitRadius + Satellite.Graphic.MaxDisplayRadius div 2;
          Satellite.Graphic.RotationTimerInterval := 25;
          Satellite.Graphic.SurfaceMapStep := ((I mod 2) * 2 - 1) * 2;
        end;
      end;
    end;
    Government := TPlanetGovernment(NextRandomIntRange(0, 4, RandomState));
    GovernmentRoll := NextRandomIntRange(0, 100, RandomState);
    for GovernmentCandidate := pgDemocracy downto pgAnarchy do
      if aConst.PlanetRaceMarket[RaceId].GovernmentRollThresholds[Ord(GovernmentCandidate)] <= GovernmentRoll then
      begin
        Government := GovernmentCandidate;
        Break;
      end;
    EconomyRoll := NextRandomIntRange(1, aGalaxy.Galaxy.GetAgriculturalPlanetWeight +
      aGalaxy.Galaxy.GetMixedPlanetWeight + aGalaxy.Galaxy.GetIndustrialPlanetWeight, RandomState);
    if EconomyRoll <= aGalaxy.Galaxy.GetAgriculturalPlanetWeight then Economy := peAgricultural
    // Native code adds the agricultural weight twice for the second threshold.
    else if EconomyRoll <= aGalaxy.Galaxy.GetAgriculturalPlanetWeight + aGalaxy.Galaxy.GetAgriculturalPlanetWeight then Economy := peMixed
    else Economy := peIndustrial;
    Population := CalculateBasePopulation;
  end;
  for Invention := 0 to 19 do InventionLevels[Invention] := PlanetInventionInfo[Invention].InitialLevel;
  CurrentInvention := 0;
  CurrentInventionPoints := 0;
  ResearchLevelPercent := 30;
  BoostInventionLevels(aConst.PlanetRaceMarket[RaceId].InitialInventionBoostCount);
  ResearchLevelPercent := NextRandomIntRange(20, 40, RandomState);
  ResearchLevelStep := NextRandomIntRange(5, 10, RandomState);
  for Good := 0 to 7 do
  begin
    Goods[Good].Count := NextRandomIntRange(GoodsMarket[Good].BaseStock div 2, GoodsMarket[Good].BaseStock, RandomState);
    Goods[Good].PriceState := GoodsMarket[Good].AveragePrice;
    Goods[Good].PurchasePrice := Round(Goods[Good].PriceState);
    Goods[Good].BaseSalePrice := Round(Goods[Good].PriceState * 0.98 - 1);
    GoodsScarcityTicks[Good] := 0;
    GoodsSurplusTicks[Good] := 0;
  end;
  TextQuestId := -1;
  Money := Round(RemapClamped(Radius, 60, 100, 10000, 100000));
  HomeRangerCount := 0;
  HomeTransportCount := 0;
  if OwnerId <> Byte(oiUninhabited) then
    for ItemType := Byte(t_Hull) to Byte(t_Weapon1) do
      case ItemType of
        Ord(t_Hull):
          for I := 1 to NextRandomIntRange(1, 5, RandomState) do
          begin
            Item := THull.Create;
            EquipmentShop.Add(Item);
            HullType := NextRandomIntRange(0, 5, RandomState);
            ItemOwner := RaceToOwner(RaceId);
            Series := aGalaxy.Galaxy.SelectHullSeries(ItemOwner, HullType, 1, 100);
            (Item as THull).Init(NextRandomIntRange(Round(HullBaseSize * EquipmentSizeFactors[5]),
              Round(HullBaseSize * EquipmentSizeFactors[4]), RandomState),
              NextRandomIntRange(1, InventionLevels[0], RandomState), ItemOwner, HullType, Series, False);
          end;
        Ord(t_FuelTanks):
          for I := 1 to NextRandomIntRange(1, 2, RandomState) do
          begin
            Item := TFuelTanks.Create;
            EquipmentShop.Add(Item);
            (Item as TFuelTanks).Init(NextRandomIntRange(Round(FuelTanksBaseSize * EquipmentSizeFactors[5]),
              Round(FuelTanksBaseSize * EquipmentSizeFactors[1]), RandomState),
              NextRandomIntRange(1, InventionLevels[1], RandomState), OwnerId);
          end;
        Ord(t_Engine):
          for I := 1 to NextRandomIntRange(1, 3, RandomState) do
          begin
            Item := TEngine.Create;
            EquipmentShop.Add(Item);
            (Item as TEngine).Init(NextRandomIntRange(Round(EngineBaseSize * EquipmentSizeFactors[5]),
              Round(EngineBaseSize * EquipmentSizeFactors[1]), RandomState),
              NextRandomIntRange(1, InventionLevels[2], RandomState), OwnerId);
          end;
        Ord(t_Radar):
          for I := 1 to NextRandomIntRange(1, 2, RandomState) do
          begin
            Item := TRadar.Create;
            EquipmentShop.Add(Item);
            (Item as TRadar).Init(NextRandomIntRange(Round(RadarBaseSize * EquipmentSizeFactors[5]),
              Round(RadarBaseSize * EquipmentSizeFactors[1]), RandomState),
              NextRandomIntRange(1, InventionLevels[3], RandomState), OwnerId);
          end;
        Ord(t_Scaner):
          for I := 1 to NextRandomIntRange(1, 2, RandomState) do
          begin
            Item := TScaner.Create;
            EquipmentShop.Add(Item);
            (Item as TScaner).Init(NextRandomIntRange(Round(ScannerBaseSize * EquipmentSizeFactors[5]),
              Round(ScannerBaseSize * EquipmentSizeFactors[1]), RandomState),
              NextRandomIntRange(1, InventionLevels[4], RandomState), OwnerId);
          end;
        Ord(t_RepairRobot):
          for I := 1 to NextRandomIntRange(1, 2, RandomState) do
          begin
            Item := TRepairRobot.Create;
            EquipmentShop.Add(Item);
            (Item as TRepairRobot).Init(NextRandomIntRange(Round(RepairRobotBaseSize * EquipmentSizeFactors[5]),
              Round(RepairRobotBaseSize * EquipmentSizeFactors[1]), RandomState),
              NextRandomIntRange(1, InventionLevels[5], RandomState), OwnerId);
          end;
        Ord(t_CargoHook):
          for I := 1 to NextRandomIntRange(1, 2, RandomState) do
          begin
            Item := TCargoHook.Create;
            EquipmentShop.Add(Item);
            (Item as TCargoHook).Init(NextRandomIntRange(Round(CargoHookBaseSize * EquipmentSizeFactors[5]),
              Round(CargoHookBaseSize * EquipmentSizeFactors[1]), RandomState),
              NextRandomIntRange(1, InventionLevels[6], RandomState), OwnerId);
          end;
        Ord(t_DefGenerator):
          for I := 1 to NextRandomIntRange(1, 2, RandomState) do
          begin
            Item := TDefGenerator.Create;
            EquipmentShop.Add(Item);
            (Item as TDefGenerator).Init(NextRandomIntRange(Round(DefGeneratorBaseSize * EquipmentSizeFactors[5]),
              Round(DefGeneratorBaseSize * EquipmentSizeFactors[1]), RandomState),
              NextRandomIntRange(1, InventionLevels[7], RandomState), OwnerId);
          end;
        Ord(t_Weapon1):
          for I := 1 to NextRandomIntRange(2, InventionLevels[7] + 2, RandomState) do
          begin
            WeaponInfo := aGalaxy.Galaxy.SelectWeaponInfo(RandomIntRange(1, 100000), [Ord(waFree)], InventionLevels[7], 1);
            GeneratedWeapon := CreateGeneratedWeapon(WeaponInfo,
              NextRandomIntRange(Round(WeaponInfo.AverageSize * EquipmentSizeFactors[5]),
                Round(WeaponInfo.AverageSize * EquipmentSizeFactors[1]), RandomState),
              NextRandomIntRange(1, InventionLevels[7], RandomState), OwnerId);
            EquipmentShop.Add(GeneratedWeapon);
          end;
      end;
  WaterTiles := Round(Graphic.SpaceConfigValues[0]);
  WaterExplored := 0;
  LandTiles := Round(Graphic.SpaceConfigValues[1]);
  LandExplored := 0;
  HillTiles := Round(Graphic.SpaceConfigValues[2]);
  HillExplored := 0;
  ProbeOrbitCount := Round(RemapClamped(Radius, 60, 100, 1, 3));
  if SeededRandomUnitFloat(RandomState) < 0.5 then Inc(ProbeOrbitCount);
  if SeededRandomUnitFloat(RandomState) < 0.8 then Inc(ProbeOrbitCount);
  if (OwnerId = Byte(oiUninhabited)) and (GetUnexploredSurfaceTileCount > 50) then
  begin
    for I := 1 to NextRandomIntRange(1, Round(RemapClamped(Radius, 60, 100, 1, 3)), RandomState) do
    begin
      if SeededRandomUnitFloat(RandomState) < 0.8 then Continue;
      if (I > 1) and (SeededRandomUnitFloat(RandomState) < 0.8) then Continue;
      Loot := CreateRandomLootItem(ilpTreasure, RaceToOwner(RaceId), 767 + NextRandomIntRange(1, 3000, RandomState));
      if Loot is TArtefactTranclucator then
        TTranclucator(TArtefactTranclucator(Loot).Ship).OwnerShip := nil;
      AddSurfaceLootEntry(Loot);
    end;
    for I := 1 to NextRandomIntRange(1, Round(RemapClamped(Radius, 60, 100, 1, 3)), RandomState) do
    begin
      if SeededRandomUnitFloat(RandomState) < 0.8 then Continue;
      if (I > 1) and (SeededRandomUnitFloat(RandomState) < 0.8) then Continue;
      ModuleIndex := aGalaxy.Galaxy.SelectMicroModule(NextRandomIntRange(0, 50, RandomState), 100, RandomState, nil);
      Module := TMicroModule.Create;
      Module.Init(ModuleIndex);
      AddSurfaceLootEntry(Module);
    end;
    for I := 1 to Round(RemapClamped(Radius, 60, 100, 2, 4)) do
    begin
      if (I > 1) and (SeededRandomUnitFloat(RandomState) < 0.4) then Continue;
      Cistern := TCistern.Create;
      Count := NextRandomIntRange(5, 20, RandomState);
      if SeededRandomUnitFloat(RandomState) < 0.2 then
      begin
        Count := RoundAndTruncateToFives(Count * 2);
        if SeededRandomUnitFloat(RandomState) < 0.1 then Count := RoundAndTruncateToFives(Count * 2);
      end;
      Cistern.Init(NextRandomIntRange(0, Count, RandomState), Count, RaceToOwner(RaceId));
      AddSurfaceLootEntry(Cistern);
    end;
    MinLevel := 1;
    MaxLevel := 5;
    WeaponTechLevel := NextRandomIntRange(1, NextRandomIntRange(2, 4, RandomState), RandomState);
    MinSizeFactor := EquipmentSizeFactors[5];
    MaxSizeFactor := EquipmentSizeFactors[1];
    for I := 1 to Round(RemapClamped(Radius, 60, 100, 2, 3)) do
    begin
      if (I > 1) and (SeededRandomUnitFloat(RandomState) < 0.75) then Continue;
      Count := 0;
      Item := nil;
      while True do
      begin
        Inc(Count);
        if NextRandomIntRange(1, 130, RandomState) > 70 then
        begin
          WeaponInfo := aGalaxy.Galaxy.SelectWeaponInfo(RandomState, [Ord(waFree)],
            Min(WeaponTechLevel + 2, 8), Max(1, WeaponTechLevel - 1));
          Weight := NextRandomIntRange(Round(WeaponInfo.AverageSize * MinSizeFactor),
            Round(WeaponInfo.AverageSize * MaxSizeFactor), RandomState);
          Level := NextRandomIntRange(MinLevel, MaxLevel, RandomState);
          Item := CreateGeneratedWeapon(WeaponInfo, Weight, Level, 6);
        end
        else
        begin
          ItemType := PickRandomItemType([Ord(t_FuelTanks)..Ord(t_DefGenerator)]);
          Weight := NextRandomIntRange(Round(GetAverageItemSize(ItemType) * MinSizeFactor),
            Round(GetAverageItemSize(ItemType) * MaxSizeFactor), RandomState);
          Level := NextRandomIntRange(MinLevel, MaxLevel, RandomState);
          Item := CreateGeneratedEquipment(TItemType(ItemType), Weight, Level, 6);
        end;
        if (Item.Cost < 5000) or ((Item.Cost < 5000 * 1.5) and (Count > 2)) or
           ((Item.Cost < 10000) and (Count > 3)) or (Count > 4) then Break;
        Item.Free;
      end;
      Item.ConditionPercent := SeededRandomFloatRange(Item.Id, 10, 100);
      AddSurfaceLootEntry(Item);
    end;
    for I := 1 to Round(RemapClamped(Radius, 60, 100, 2, 5)) do
    begin
      if (I > 2) and (SeededRandomUnitFloat(RandomState) < 0.4) then Continue;
      ItemType := NextRandomIntRange(0, 7, RandomState);
      Count := NextRandomIntRange(Max(1, GoodsMarket[ItemType].BaseStock div 20),
        Round(RemapClamped(Radius, 60, 100, GoodsMarket[ItemType].BaseStock div 15,
          GoodsMarket[ItemType].BaseStock div 7)), RandomState);
      SavedRandomState := RandomState;
      if Count < 10 then Part := NextRandomIntRange(1, 2, RandomState)
      else Part := NextRandomIntRange(1, 4, RandomState);
      for Part := 1 to Part do
      begin
        GoodsItem := TGoods.Create;
        Quantity := Count div SeededRandomIntRange(1, 5, RandomState * Part * ItemType) + 1;
        RandomState := SavedRandomState;
        GoodsItem.Init(TItemType(ItemType), Quantity);
        GoodsItem.Cost := GoodsItem.Cost div SeededRandomIntRange(2, 5, RandomState * Part * ItemType * 3);
        AddSurfaceLootEntry(GoodsItem);
      end;
    end;
    NormalizeSurfaceLootEntries;
  end;
  HasPlayerLanded := False;
  UpdateOwnerFlags;
  for I := 0 to aGalaxy.Galaxy.CustomRules.ExtraInventions do
  begin
    CurrentInventionPoints := 101;
    AdvanceInventionProgress;
  end;
end;
{ @end $76A7AC }

{ @routine $76DE7C TPlanet_InitDominatorSpawnProxy }
procedure TPlanet.InitDominatorSpawnProxy(Star: TStar);
var Index: Byte;
begin
  CurrentStar := Star;
  OwnerId := Byte(oiDominator);
  for Index := 0 to 19 do InventionLevels[Index] := 8;
end;
{ @end $76DE7C }

{ @routine $76DEB8 TPlanet_InitGeneratedUninhabited }
procedure TPlanet.InitGeneratedUninhabited(Star: TStar);
{ Requires an existing planet in Star.Planets: native orbit spacing reads the
  final entry before any empty-list check. Self is registered by the caller.
  The unused locals preserve observed O- frame gaps; their original names and
  scalar types are unknown. UnusedText is different: native initialization and
  finalization explicitly identify that unused slot as a managed WideString. }
var
  UnusedPlanet, PreviousPlanet: TPlanet;
  Invention, Good: Byte;
  Quantity, Count, I, Part, UnusedCount, ExistingRing, ModuleIndex: Integer;
  SavedRandomState: Cardinal;
  UnusedOrbit, PreviousExtent, SatelliteRadius, UnusedRadius, MinOrbitRadius, MaxOrbitRadius: Double;
  UnusedOwner, ItemOwner: Byte;
  UnusedText: WideString;
  Satellite: TSputnik;
  SatelliteCount: Integer;
  SatelliteConfig: TBlockParEC;
  Item: TEquipment;
  ItemType: Byte;
  Series: Integer;
  UnusedRingFlags: array[0..2] of Byte;
  AllowRing: Boolean;
  UnusedHullFlag, HullType: Byte;
  UnusedItem: TItem;
  Loot: TEquipmentWithActCode;
  Module: TMicroModule;
  Cistern: TCistern;
  GoodsItem: TGoods;
  Ranger: TRanger;
  Weight, Level: Integer;
  WeaponInfo: PWeaponInfo;
  MinSizeFactor, MaxSizeFactor: Single;
  MinLevel, MaxLevel, WeaponTechLevel: Integer;
  GeneratedWeapon: TWeapon;
begin
  CurrentStar := Star;
  OwnerId := Byte(oiUninhabited);
  RaceId := Byte(oiMaloc);
  Name := 'New Planet';
  Count := High(PlanetSpaceTemplates) + 1;
  Quantity := RandomIntRange(0, Count - 1);
  while PlanetSpaceTemplates[Quantity].Style = 1 do
    Quantity := RandomIntRange(0, Count - 1);
  SpriteTemplateIndex := Quantity;
  GraphicRadius := PlanetSpaceTemplates[Quantity].Radius;
  RetainSpaceObject(TObjectSE(Graphic), TPlanetSE.Create);
  PlanetSpaceTemplates[Quantity].SpaceObject.CopyTo(Graphic);
  GraphName := Graphic.GraphKey;
  AllowRing := True;
  ExistingRing := 0;
  for I := 0 to Star.Planets.Count - 1 do
  begin
    PreviousPlanet := TPlanet(Star.Planets[I]);
    if PreviousPlanet.Graphic.RingKind > 0 then
    begin
      if ExistingRing > 0 then AllowRing := False;
      ExistingRing := PreviousPlanet.Graphic.RingKind;
    end;
  end;
  if AllowRing and (NextRandomUnitFloat(RandomState) < 0.4) and (GraphicRadius > 90) then
  begin
    if not (ExistingRing in [21, 22]) then Graphic.SetRingKind(NextRandomIntRange(21, 22, RandomState));
  end
  else Graphic.SetRingKind(0);
  Radius := GraphicRadius;
  PreviousPlanet := TPlanet(Star.Planets[Star.Planets.Count - 1]);
  Orbit.Radius := PreviousPlanet.Orbit.Radius + PreviousPlanet.Radius + Radius + 200 +
    Round(200 - RemapClamped(Star.Planets.Count, 1, 6, 0, 200));
  OrbitalVelocity := (NextRandomIntRange(0, 1, RandomState) * 2 - 1) * (4.5 - Star.Planets.Count / 2);
  Orbit.AngleDegrees := NextRandomIntRange(0, 359, RandomState);
  Graphic.SetPosition(PolarToPoint(Orbit));
  Graphic.SetRotationTimerInterval(NextRandomIntRange(60, 100, RandomState));
  Graphic.SetSurfaceMapStep(NextRandomIntRange(0, 1, RandomState) * 2 - 1);
  Graphic.OrbitalVelocity := OrbitalVelocity;
  SatelliteConfig := GameDataConfig.GetBlockByPath('SE.Sputnik');
  if Graphic.RingKind = 0 then MinOrbitRadius := Round(Radius * 1.3)
  else MinOrbitRadius := Round(Radius * 1.5);
  MaxOrbitRadius := Radius * 2;
  if Graphic.RingKind = 0 then SatelliteCount := NextRandomIntRange(1, 4, RandomState)
  else if Graphic.RingKind < 20 then SatelliteCount := NextRandomIntRange(0, 4, RandomState)
  else SatelliteCount := 0;
  if Star.Planets.Count > 0 then
  begin
    PreviousPlanet := TPlanet(Star.Planets[Star.Planets.Count - 1]);
    if PreviousPlanet.Satellites.Count > 0 then SatelliteCount := 0;
  end;
  PreviousExtent := 0;
  if SatelliteCount > 0 then
  for I := 0 to SatelliteCount - 1 do
  begin
    if SatelliteCount = 1 then SatelliteRadius := MinOrbitRadius
    else SatelliteRadius := Round(RemapClamped(I, 0, 3, MinOrbitRadius, MaxOrbitRadius));
    if (I <= 0) or (SatelliteRadius >= PreviousExtent) then
    begin
      Satellite := TSputnik.Create;
      Satellites.Add(Satellite);
      RetainSpaceObject(TObjectSE(Satellite.Graphic), TSputnikSE.Create('Sputnik.' +
        SatelliteConfig.GetBlockNameByIndex(NextRandomIntRange(0, SatelliteConfig.GetBlockCount - 1, RandomState)),
        Classes.Point(0, 0)));
      Satellite.Graphic.DepthOrder := I;
      Satellite.Graphic.OrbitCenter := GetPosition;
      if SatelliteCount = 1 then Satellite.Graphic.OrbitRadius := MinOrbitRadius
      else Satellite.Graphic.OrbitRadius := Round(RemapClamped(I, 0, 3, MinOrbitRadius, MaxOrbitRadius));
      Satellite.Graphic.OrbitAngle := NextRandomIntRange(0, 360, RandomState);
      Satellite.Graphic.OrbitAngleStep := 1 + NextRandomUnitFloat(RandomState);
      Satellite.Graphic.OrbitTimerInterval := NextRandomIntRange(28, 35, RandomState);
      Satellite.Graphic.OrbitInclination := NextRandomIntRange(50, 120, RandomState);
      Satellite.Graphic.OrbitRotation := NextRandomIntRange(200, 350, RandomState);
      Satellite.Graphic.MinDisplayRadius := Round(RemapClamped(NextRandomUnitFloat(RandomState) / SatelliteCount,
        0, 1, GeneratedSatelliteBaseRadius, GeneratedSatelliteBaseRadius * 2));
      Satellite.Graphic.MaxDisplayRadius := Round(RemapClamped(NextRandomUnitFloat(RandomState) / 1,
        0, 1, Satellite.Graphic.MinDisplayRadius * 1.3,
        Min(MaximumSatelliteTemplateRadius, Satellite.Graphic.MinDisplayRadius * 2)));
      PreviousExtent := Satellite.Graphic.OrbitRadius + Satellite.Graphic.MaxDisplayRadius div 2;
      Satellite.Graphic.RotationTimerInterval := 25;
      Satellite.Graphic.SurfaceMapStep := ((I mod 2) * 2 - 1) * 2;
    end;
  end;
  Government := pgAnarchy;
  Economy := peMixed;
  Population := CalculateBasePopulation;
  for Invention := 0 to 19 do InventionLevels[Invention] := PlanetInventionInfo[Invention].InitialLevel;
  CurrentInvention := 0;
  CurrentInventionPoints := 0;
  ResearchLevelPercent := 30;
  BoostInventionLevels(aConst.PlanetRaceMarket[RaceId].InitialInventionBoostCount);
  ResearchLevelPercent := NextRandomIntRange(20, 40, RandomState);
  ResearchLevelStep := NextRandomIntRange(5, 10, RandomState);
  for Good := 0 to 7 do
  begin
    Goods[Good].Count := NextRandomIntRange(GoodsMarket[Good].BaseStock div 2, GoodsMarket[Good].BaseStock, RandomState);
    Goods[Good].PriceState := GoodsMarket[Good].AveragePrice;
    Goods[Good].PurchasePrice := Round(Goods[Good].PriceState);
    Goods[Good].BaseSalePrice := Round(Goods[Good].PriceState * 0.98 - 1);
    GoodsScarcityTicks[Good] := 0;
    GoodsSurplusTicks[Good] := 0;
  end;
  TextQuestId := -1;
  Money := Round(RemapClamped(Radius, 60, 100, 10000, 100000));
  HomeRangerCount := 0;
  HomeTransportCount := 0;
  // Kept even though OwnerId was assigned 6 above: the original emits this stock-generation branch.
  if OwnerId <> Byte(oiUninhabited) then
    for ItemType := Byte(t_Hull) to Byte(t_Weapon1) do
      case ItemType of
        Ord(t_Hull):
          for I := 1 to NextRandomIntRange(1, 5, RandomState) do
          begin
            Item := THull.Create;
            EquipmentShop.Add(Item);
            HullType := NextRandomIntRange(0, 5, RandomState);
            ItemOwner := RaceToOwner(RaceId);
            Series := aGalaxy.Galaxy.SelectHullSeries(ItemOwner, HullType, 1, 100);
            (Item as THull).Init(NextRandomIntRange(Round(HullBaseSize * EquipmentSizeFactors[5]),
              Round(HullBaseSize * EquipmentSizeFactors[4]), RandomState),
              NextRandomIntRange(1, InventionLevels[0], RandomState), ItemOwner, HullType, Series, False);
          end;
        Ord(t_FuelTanks):
          for I := 1 to NextRandomIntRange(1, 2, RandomState) do
          begin
            Item := TFuelTanks.Create;
            EquipmentShop.Add(Item);
            (Item as TFuelTanks).Init(NextRandomIntRange(Round(FuelTanksBaseSize * EquipmentSizeFactors[5]),
              Round(FuelTanksBaseSize * EquipmentSizeFactors[1]), RandomState),
              NextRandomIntRange(1, InventionLevels[1], RandomState), OwnerId);
          end;
        Ord(t_Engine):
          for I := 1 to NextRandomIntRange(1, 3, RandomState) do
          begin
            Item := TEngine.Create;
            EquipmentShop.Add(Item);
            (Item as TEngine).Init(NextRandomIntRange(Round(EngineBaseSize * EquipmentSizeFactors[5]),
              Round(EngineBaseSize * EquipmentSizeFactors[1]), RandomState),
              NextRandomIntRange(1, InventionLevels[2], RandomState), OwnerId);
          end;
        Ord(t_Radar):
          for I := 1 to NextRandomIntRange(1, 2, RandomState) do
          begin
            Item := TRadar.Create;
            EquipmentShop.Add(Item);
            (Item as TRadar).Init(NextRandomIntRange(Round(RadarBaseSize * EquipmentSizeFactors[5]),
              Round(RadarBaseSize * EquipmentSizeFactors[1]), RandomState),
              NextRandomIntRange(1, InventionLevels[3], RandomState), OwnerId);
          end;
        Ord(t_Scaner):
          for I := 1 to NextRandomIntRange(1, 2, RandomState) do
          begin
            Item := TScaner.Create;
            EquipmentShop.Add(Item);
            (Item as TScaner).Init(NextRandomIntRange(Round(ScannerBaseSize * EquipmentSizeFactors[5]),
              Round(ScannerBaseSize * EquipmentSizeFactors[1]), RandomState),
              NextRandomIntRange(1, InventionLevels[4], RandomState), OwnerId);
          end;
        Ord(t_RepairRobot):
          for I := 1 to NextRandomIntRange(1, 2, RandomState) do
          begin
            Item := TRepairRobot.Create;
            EquipmentShop.Add(Item);
            (Item as TRepairRobot).Init(NextRandomIntRange(Round(RepairRobotBaseSize * EquipmentSizeFactors[5]),
              Round(RepairRobotBaseSize * EquipmentSizeFactors[1]), RandomState),
              NextRandomIntRange(1, InventionLevels[5], RandomState), OwnerId);
          end;
        Ord(t_CargoHook):
          for I := 1 to NextRandomIntRange(1, 2, RandomState) do
          begin
            Item := TCargoHook.Create;
            EquipmentShop.Add(Item);
            (Item as TCargoHook).Init(NextRandomIntRange(Round(CargoHookBaseSize * EquipmentSizeFactors[5]),
              Round(CargoHookBaseSize * EquipmentSizeFactors[1]), RandomState),
              NextRandomIntRange(1, InventionLevels[6], RandomState), OwnerId);
          end;
        Ord(t_DefGenerator):
          for I := 1 to NextRandomIntRange(1, 2, RandomState) do
          begin
            Item := TDefGenerator.Create;
            EquipmentShop.Add(Item);
            (Item as TDefGenerator).Init(NextRandomIntRange(Round(DefGeneratorBaseSize * EquipmentSizeFactors[5]),
              Round(DefGeneratorBaseSize * EquipmentSizeFactors[1]), RandomState),
              NextRandomIntRange(1, InventionLevels[7], RandomState), OwnerId);
          end;
        Ord(t_Weapon1):
          for I := 1 to NextRandomIntRange(2, InventionLevels[7] + 2, RandomState) do
          begin
            WeaponInfo := aGalaxy.Galaxy.SelectWeaponInfo(RandomIntRange(1, 100000), [Ord(waFree)], InventionLevels[7], 1);
            GeneratedWeapon := CreateGeneratedWeapon(WeaponInfo,
              NextRandomIntRange(Round(WeaponInfo.AverageSize * EquipmentSizeFactors[5]),
                Round(WeaponInfo.AverageSize * EquipmentSizeFactors[1]), RandomState),
              NextRandomIntRange(1, InventionLevels[7], RandomState), OwnerId);
            EquipmentShop.Add(GeneratedWeapon);
          end;
      end;
  WaterTiles := Round(Graphic.SpaceConfigValues[0]);
  WaterExplored := 0;
  LandTiles := Round(Graphic.SpaceConfigValues[1]);
  LandExplored := 0;
  HillTiles := Round(Graphic.SpaceConfigValues[2]);
  HillExplored := 0;
  ProbeOrbitCount := Round(RemapClamped(Radius, 60, 100, 1, 3));
  if SeededRandomUnitFloat(RandomState) < 0.5 then Inc(ProbeOrbitCount);
  if SeededRandomUnitFloat(RandomState) < 0.8 then Inc(ProbeOrbitCount);
  if (OwnerId = Byte(oiUninhabited)) and (GetUnexploredSurfaceTileCount > 50) then
  begin
    for I := 1 to NextRandomIntRange(1, Round(RemapClamped(Radius, 60, 100, 1, 3)), RandomState) do
    begin
      if SeededRandomUnitFloat(RandomState) < 0.8 then Continue;
      if (I > 1) and (SeededRandomUnitFloat(RandomState) < 0.8) then Continue;
      Loot := CreateRandomLootItem(ilpTreasure, RaceToOwner(RaceId), 767 + NextRandomIntRange(1, 3000, RandomState));
      if Loot is TArtefactTranclucator then
        TTranclucator(TArtefactTranclucator(Loot).Ship).OwnerShip := nil;
      AddSurfaceLootEntry(Loot);
    end;
    for I := 1 to NextRandomIntRange(1, Round(RemapClamped(Radius, 60, 100, 1, 3)), RandomState) do
    begin
      if SeededRandomUnitFloat(RandomState) < 0.8 then Continue;
      if (I > 1) and (SeededRandomUnitFloat(RandomState) < 0.8) then Continue;
      ModuleIndex := aGalaxy.Galaxy.SelectMicroModule(NextRandomIntRange(0, 50, RandomState), 100, RandomState, nil);
      Module := TMicroModule.Create;
      Module.Init(ModuleIndex);
      AddSurfaceLootEntry(Module);
    end;
    for I := 1 to Round(RemapClamped(Radius, 60, 100, 2, 4)) do
    begin
      if (I > 1) and (SeededRandomUnitFloat(RandomState) < 0.4) then Continue;
      Cistern := TCistern.Create;
      Count := NextRandomIntRange(5, 20, RandomState);
      if SeededRandomUnitFloat(RandomState) < 0.2 then
      begin
        Count := RoundAndTruncateToFives(Count * 2);
        if SeededRandomUnitFloat(RandomState) < 0.1 then Count := RoundAndTruncateToFives(Count * 2);
      end;
      Cistern.Init(NextRandomIntRange(0, Count, RandomState), Count, RaceToOwner(RaceId));
      AddSurfaceLootEntry(Cistern);
    end;
    MinLevel := 1;
    MaxLevel := 5;
    WeaponTechLevel := NextRandomIntRange(1, NextRandomIntRange(2, 4, RandomState), RandomState);
    MinSizeFactor := EquipmentSizeFactors[5];
    MaxSizeFactor := EquipmentSizeFactors[1];
    for I := 1 to Round(RemapClamped(Radius, 60, 100, 2, 3)) do
    begin
      if (I > 1) and (SeededRandomUnitFloat(RandomState) < 0.75) then Continue;
      Count := 0;
      Item := nil;
      while True do
      begin
        Inc(Count);
        if NextRandomIntRange(1, 130, RandomState) > 70 then
        begin
          WeaponInfo := aGalaxy.Galaxy.SelectWeaponInfo(RandomState, [Ord(waFree)],
            Min(WeaponTechLevel + 2, 8), Max(1, WeaponTechLevel - 1));
          Weight := NextRandomIntRange(Round(WeaponInfo.AverageSize * MinSizeFactor),
            Round(WeaponInfo.AverageSize * MaxSizeFactor), RandomState);
          Level := NextRandomIntRange(MinLevel, MaxLevel, RandomState);
          Item := CreateGeneratedWeapon(WeaponInfo, Weight, Level, 6);
        end
        else
        begin
          ItemType := PickRandomItemType([Ord(t_FuelTanks)..Ord(t_DefGenerator)]);
          Weight := NextRandomIntRange(Round(GetAverageItemSize(ItemType) * MinSizeFactor),
            Round(GetAverageItemSize(ItemType) * MaxSizeFactor), RandomState);
          Level := NextRandomIntRange(MinLevel, MaxLevel, RandomState);
          Item := CreateGeneratedEquipment(TItemType(ItemType), Weight, Level, 6);
        end;
        if (Item.Cost < 5000) or ((Item.Cost < 5000 * 1.5) and (Count > 2)) or
           ((Item.Cost < 10000) and (Count > 3)) or (Count > 4) then Break;
        Item.Free;
      end;
      Item.ConditionPercent := SeededRandomFloatRange(Item.Id, 10, 100);
      AddSurfaceLootEntry(Item);
    end;
    for I := 1 to Round(RemapClamped(Radius, 60, 100, 2, 5)) do
    begin
      if (I > 2) and (SeededRandomUnitFloat(RandomState) < 0.4) then Continue;
      ItemType := NextRandomIntRange(0, 7, RandomState);
      Count := NextRandomIntRange(Max(1, GoodsMarket[ItemType].BaseStock div 20),
        Round(RemapClamped(Radius, 60, 100, GoodsMarket[ItemType].BaseStock div 15,
          GoodsMarket[ItemType].BaseStock div 7)), RandomState);
      SavedRandomState := RandomState;
      if Count < 10 then Part := NextRandomIntRange(1, 2, RandomState)
      else Part := NextRandomIntRange(1, 4, RandomState);
      for Part := 1 to Part do
      begin
        GoodsItem := TGoods.Create;
        Quantity := Count div SeededRandomIntRange(1, 5, RandomState * Part * ItemType) + 1;
        RandomState := SavedRandomState;
        GoodsItem.Init(TItemType(ItemType), Quantity);
        GoodsItem.Cost := GoodsItem.Cost div SeededRandomIntRange(2, 5, RandomState * Part * ItemType * 3);
        AddSurfaceLootEntry(GoodsItem);
      end;
    end;
    NormalizeSurfaceLootEntries;
  end;
  for I := 0 to aGalaxy.Galaxy.Rangers.Count - 1 do
  begin
    Ranger := TRanger(aGalaxy.Galaxy.Rangers[I]);
    RangerRelations.Add(Pointer(OwnerRelations[RaceToOwner(RaceId),
      RaceToOwner(Ranger.PilotRace)]));
  end;
  HasPlayerLanded := False;
  UpdateOwnerFlags;
end;
{ @end $76DEB8 }

{ @routine $76FC8C TPlanet_SaveToBuffer }
procedure TPlanet.SaveToBuffer(Buffer: TBufEC);
var
  Track, Kind: Byte;
  i, Count: Integer;
  Ship: TShip;
  Satellite: TSputnik;
  Item: TItem;
  Entry: PPlanetSurfaceLootEntry;
begin
  Buffer.AddDWord(Self.Id);
  Buffer.AddIntegerValue(Self.GenerationSeed);
  Buffer.AddDWord(Self.RandomState);
  Buffer.AddWideStringZ(Self.Name);
  Buffer.AddSingle(Self.Orbit.AngleDegrees);
  Buffer.AddSingle(Self.Orbit.Radius);
  i := 4;
  Buffer.AddSingle(Self.OrbitalVelocity);
  Buffer.AddIntegerValue(Self.ReservedSaveValue);
  Buffer.AddIntegerValue(Self.Radius);
  Buffer.AddIntegerValue(Self.WaterTiles);
  Buffer.AddIntegerValue(Self.WaterExplored);
  Buffer.AddIntegerValue(Self.LandTiles);
  Buffer.AddIntegerValue(Self.LandExplored);
  Buffer.AddIntegerValue(Self.HillTiles);
  Buffer.AddIntegerValue(Self.HillExplored);
  Buffer.AddAnsiChar(AnsiChar(Self.ProbeOrbitCount));
  Buffer.AddBoolean(Self.HasPlayerLanded);
  for Track := 0 to 19 do Buffer.AddAnsiChar(AnsiChar(Self.InventionLevels[Track]));
  Buffer.AddAnsiChar(AnsiChar(Self.CurrentInvention));
  Buffer.AddSingle(Self.CurrentInventionPoints);
  Buffer.AddAnsiChar(AnsiChar(Self.ResearchLevelPercent));
  Buffer.AddAnsiChar(AnsiChar(Self.ResearchLevelStep));
  Buffer.AddDWord(Self.Population);
  Buffer.AddAnsiChar(AnsiChar(Self.Economy));
  Buffer.AddDWord(Self.Money);
  Buffer.AddAnsiChar(AnsiChar(Self.OwnerId));
  Buffer.AddAnsiChar(AnsiChar(Self.RaceId));
  Buffer.AddAnsiChar(AnsiChar(Self.Government));
  for Kind := 0 to 7 do
  begin
    Buffer.AddIntegerValue(Self.Goods[Kind].Count);
    Buffer.AddSingle(Self.Goods[Kind].PriceState);
    Buffer.AddIntegerValue(Self.Goods[Kind].PurchasePrice);
    Buffer.AddIntegerValue(Self.Goods[Kind].BaseSalePrice);
    Buffer.AddAnsiChar(AnsiChar(Self.GoodsScarcityTicks[Kind]));
    Buffer.AddAnsiChar(AnsiChar(Self.GoodsSurplusTicks[Kind]));
  end;
  Count := Self.RangerRelations.Count;
  Buffer.AddWideChar(WideChar(Count));
  for i := 0 to Count - 1 do Buffer.AddAnsiChar(AnsiChar(Self.RangerRelations[i]));
  Count := Self.EquipmentShop.Count;
  Buffer.AddWideChar(WideChar(Count));
  for i := 0 to Count - 1 do
  begin
    Item := TItem(Self.EquipmentShop[i]);
    Buffer.AddAnsiChar(AnsiChar(Item.ItemType));
    Item.SaveToBuffer(Buffer);
  end;
  Count := 0;
  for i := 0 to Self.Warriors.Count - 1 do
  begin
    Ship := TShip(Self.Warriors[i]);
    if Ship.CurrentStar.Ships.IndexOf(Ship) < 0 then Inc(Count);
  end;
  Buffer.AddWideChar(WideChar(Count));
  Count := Self.Warriors.Count;
  for i := 0 to Count - 1 do
  begin
    Ship := TShip(Self.Warriors[i]);
    if Ship.CurrentStar.Ships.IndexOf(Ship) < 0 then
    begin
      Buffer.AddAnsiChar(AnsiChar(Ship.TypeId));
      Ship.SaveToBuffer(Buffer);
    end;
  end;
  Buffer.AddWideChar(WideChar(Self.HomeRangerCount));
  Buffer.AddWideChar(WideChar(Self.HomeTransportCount));
  Buffer.AddWideChar(#0);
  Buffer.AddWideChar(#0);
  Buffer.AddWideChar(#0);
  Buffer.AddWideChar(WideChar(Self.GraphicRadius));
  Buffer.AddWideStringZ(Self.GraphName);
  Buffer.AddWideChar(WideChar(Self.Graphic.RotationTimerInterval));
  Buffer.AddIntegerValue(Self.Graphic.SurfaceMapStep);
  Buffer.AddAnsiChar(AnsiChar(Self.Graphic.RingKind));
  Buffer.AddIntegerValue(Self.TextQuestId);
  Count := Self.Satellites.Count;
  Buffer.AddWideChar(WideChar(Count));
  for i := 0 to Count - 1 do
  begin
    Satellite := TSputnik(Self.Satellites[i]);
    Satellite.SaveToBuffer(Buffer);
  end;
  if Self.SurfaceLootEntries = nil then Buffer.AddWideChar(#0)
  else
  begin
    Buffer.AddWideChar(WideChar(Self.SurfaceLootEntries.Count));
    for i := 0 to Self.SurfaceLootEntries.Count - 1 do
    begin
      Entry := Self.SurfaceLootEntries[i];
      Buffer.AddAnsiChar(AnsiChar(Entry.GridX));
      Buffer.AddAnsiChar(AnsiChar(Entry.GridY));
      Buffer.AddAnsiChar(AnsiChar(Entry.TerrainKind));
      Buffer.AddIntegerValue(Entry.SurfaceTileIndex);
      Buffer.AddBoolean(Entry.Unavailable);
      Buffer.AddAnsiChar(AnsiChar(Entry.Item.ItemType));
      Entry.Item.SaveToBuffer(Buffer);
    end;
  end;
  Buffer.AddBoolean(Self.NoLanding);
  Buffer.AddAnsiChar(AnsiChar(Byte((4 * Ord(Self.NoAutomaticShipSpawning)) + Self.ShopUpdateMode + (8 * Ord(Self.NoRandomEvents)))));
  Buffer.AddBoolean(Self.IsMainPiratePlanet);
  Buffer.AddWideStringZ(Self.CustomFaction);
end;
{ @end $76FC8C }

{ @routine $7702C4 TPlanet_LoadFromBuffer }
procedure TPlanet.LoadFromBuffer(Buffer: TBufEC; Galaxy: TGalaxy);
var
  Track: Byte;
  Item: TItem;
  Good: Byte;
  i, Count: Integer;
  Ship: TShip;
  ShipType: Byte;
  Satellite: TSputnik;
  Entry: PPlanetSurfaceLootEntry;
  Stage: Integer;
begin
  Stage := 0;
  try
    Id := Buffer.GetUInt32;
    if Galaxy.NextPlanetId <= Id then Galaxy.NextPlanetId := Id + 1;
    GenerationSeed := Buffer.GetInt32;
    RandomState := Buffer.GetUInt32;
    Name := Buffer.ReadWideString;
    Orbit.AngleDegrees := Buffer.GetSingle;
    Orbit.Radius := Buffer.GetSingle;
    OrbitalVelocity := Buffer.GetSingle;
    ReservedSaveValue := Buffer.GetInt32;
    Radius := Buffer.GetInt32;
    WaterTiles := Buffer.GetInt32;
    WaterExplored := Buffer.GetInt32;
    LandTiles := Buffer.GetInt32;
    LandExplored := Buffer.GetInt32;
    HillTiles := Buffer.GetInt32;
    HillExplored := Buffer.GetInt32;
    ProbeOrbitCount := Buffer.GetByte;
    if GlobalsV.LoadedSaveVersion >= 99 then HasPlayerLanded := Buffer.GetBoolean
    else HasPlayerLanded := False;
    Stage := 1;
    for Track := 0 to 19 do
      if GlobalsV.LoadedSaveVersion <= 90 then
      begin
        Buffer.GetByte;
        InventionLevels[Track] := Buffer.GetByte;
        if Track >= 8 then InventionLevels[Track] := Min(8, Integer(InventionLevels[Track]) * 2 - 1);
      end
      else InventionLevels[Track] := Buffer.GetByte;
    if GlobalsV.LoadedSaveVersion <= 90 then CurrentInvention := Buffer.GetByte shr 1
    else CurrentInvention := Buffer.GetByte;
    CurrentInventionPoints := Buffer.GetSingle;
    ResearchLevelPercent := Buffer.GetByte;
    ResearchLevelStep := Buffer.GetByte;
    Population := Buffer.GetUInt32;
    Economy := TPlanetEconomy(Buffer.GetByte);
    Money := Buffer.GetUInt32;
    OwnerId := Buffer.GetByte;
    RaceId := Buffer.GetByte;
    Government := TPlanetGovernment(Buffer.GetByte);
    if GlobalsV.LoadedSaveVersion < 96 then Buffer.GetByte;
    Stage := 2;
    for Good := 0 to 7 do
    begin
      Goods[Good].Count := Buffer.GetInt32;
      Goods[Good].PriceState := Buffer.GetSingle;
      Goods[Good].PurchasePrice := Buffer.GetInt32;
      Goods[Good].BaseSalePrice := Buffer.GetInt32;
      GoodsScarcityTicks[Good] := Buffer.GetByte;
      GoodsSurplusTicks[Good] := Buffer.GetByte;
    end;
    Stage := 3;
    Count := Buffer.GetWord;
    if (Count < 0) or (Count > 10000) then raise SysUtils.EAbort.Create('Err');
    for i := 0 to Count - 1 do RangerRelations.Add(Pointer(Buffer.GetByte));
    Stage := 4;
    Count := Buffer.GetWord;
    if (Count < 0) or (Count > 10000) then raise SysUtils.EAbort.Create('Err');
    for i := 0 to Count - 1 do
    begin
      Item := CreateItemByType(MigrateSavedItemType(Buffer.GetByte));
      EquipmentShop.Add(Item);
      Item.LoadFromBuffer(Buffer, Galaxy);
    end;
    Stage := 5;
    Count := Buffer.GetWord;
    if (Count < 0) or (Count > 10000) then raise SysUtils.EAbort.Create('Err');
    for i := 0 to Count - 1 do
    begin
      ShipType := Buffer.GetByte;
      Ship := CreateShipByType(ShipType);
      Warriors.Add(Ship);
      Ship.CurrentStar := CurrentStar;
      Ship.LoadFromBuffer(Buffer, Galaxy);
    end;
    Stage := 6;
    HomeRangerCount := Buffer.GetWord;
    HomeTransportCount := Buffer.GetWord;
    Buffer.GetWord;
    if GlobalsV.LoadedSaveVersion < 144 then Buffer.GetWord;
    Buffer.GetWord;
    Buffer.GetWord;
    Stage := 7;
    GraphicRadius := Buffer.GetWord;
    GraphName := Buffer.ReadWideString;
    RetainSpaceObject(TObjectSE(Graphic), CreateSpaceObjectByName('Planet', GraphName, Classes.Point(0, 0)));
    Graphic.SetPosition(PolarToPoint(Orbit));
    Graphic.SetRotationTimerInterval(Buffer.GetWord);
    Stage := 8;
    Graphic.SetSurfaceMapStep(Buffer.GetInt32);
    Graphic.OrbitalVelocity := OrbitalVelocity;
    Graphic.SetRingKind(Buffer.GetByte);
    TextQuestId := Buffer.GetInt32;
    Stage := 9;
    Count := Buffer.GetWord;
    for i := 0 to Count - 1 do
    begin
      Satellite := TSputnik.Create;
      Satellite.LoadFromBuffer(Buffer, Galaxy);
      Satellites.Add(Satellite);
    end;
    Stage := 10;
    Count := Buffer.GetWord;
    if (Count > 0) and (SurfaceLootEntries = nil) then SurfaceLootEntries := TList.Create;
    Stage := 11;
    for i := 0 to Count - 1 do
    begin
      System.GetMem(Entry, SizeOf(TPlanetSurfaceLootEntry));
      SurfaceLootEntries.Add(Entry);
      Entry.GridX := Buffer.GetByte;
      Entry.GridY := Buffer.GetByte;
      Entry.TerrainKind := TPlanetTerrainKind(Buffer.GetByte);
      Entry.SurfaceTileIndex := Buffer.GetInt32;
      Entry.Unavailable := Buffer.GetBoolean;
      Entry.Item := CreateItemByType(MigrateSavedItemType(Buffer.GetByte));
      Entry.Item.LoadFromBuffer(Buffer, Galaxy);
    end;
    Stage := 12;
    NoLanding := Buffer.GetBoolean;
    if GlobalsV.LoadedSaveVersion >= 83 then ShopUpdateMode := Buffer.GetByte
    else ShopUpdateMode := 0;
    NoAutomaticShipSpawning := ShopUpdateMode and 4 > 0;
    NoRandomEvents := ShopUpdateMode and 8 > 0;
    ShopUpdateMode := ShopUpdateMode and 3;
    IsMainPiratePlanet := Buffer.GetBoolean;
    if IsMainPiratePlanet then MainPiratePlanet := Self;
    if GlobalsV.LoadedSaveVersion >= 166 then CustomFaction := Buffer.ReadWideString;
  except
    on E: SysUtils.Exception do
    begin
      AppendLogLineThreadSafe(E.ClassName + ' ' + E.Message);
      raise SysUtils.Exception.Create('Error in procedure TPlanet.Load, label = ' + SysUtils.IntToStr(Stage));
    end;
  end;
end;
{ @end $7702C4 }

{ @routine $770CA8 TPlanet_SaveToBlock }
procedure TPlanet.SaveToBlock(Block: TBlockParEC);
var
  i: Integer;
  Text: WideString;
  Ship: TShip;
  Entry: PPlanetSurfaceLootEntry;
  Item: TItem;
  Slot: TShopSlot;
begin
  Block.AddParam(DecodeTextW('Pul4awnre2taNgarmEes'), Name); // Decoded: 'PlanetName'
  Block.AddParam(DecodeTextW('OpwRn3ewr'), aConst.OwnerInfo[OwnerId].InternalName); // Decoded: 'Owner'
  Block.AddParam(DecodeTextW('Rja6cEe'), aConst.OwnerInfo[RaceToOwner(RaceId)].InternalName); // Decoded: 'Race'
  Block.AddParam(DecodeTextW('Elc0o5neowmWyq'), aConst.PlanetEconomyInfo[Ord(Economy)].InternalName); // Decoded: 'Economy'
  Block.AddParam(DecodeTextW('GLotvUecrBmnemn7t'), aConst.PlanetGovernmentMarket[Ord(Government)].InternalName); // Decoded: 'Goverment'
  Block.AddParam(DecodeTextW('ItSaiNzze'), SysUtils.IntToStr(Radius)); // Decoded: 'ISize'
  Block.AddParam(DecodeTextW('OcrublietyRnakdlipuns'), SysUtils.FloatToStr(Orbit.Radius)); // Decoded: 'OrbitRadius'
  Block.AddParam(DecodeTextW('OsrabniktuAinegilne'), SysUtils.FloatToStr(Orbit.AngleDegrees)); // Decoded: 'OrbitAngle'
  Block.AddParam(DecodeTextW('Rpe7lyamtgi4oendThokP4lWasyfeKry'), SysUtils.IntToStr(Byte(RangerRelations[0]))); // Decoded: 'RelationToPlayer'
  Block.AddParam(DecodeTextW('IsMraliunaTrepcohaLienvuelle'), SysUtils.IntToStr(InventionLevels[7])); // Decoded: 'IMainTechLevel'
  Text := SysUtils.IntToStr(InventionLevels[0]);
  for i := 1 to 19 do Text := Text + ',' + SysUtils.IntToStr(InventionLevels[Byte(i)]);
  Block.AddParam(DecodeTextW('Toe5cfh2LSexvNejlusw'), Text); // Decoded: 'TechLevels'
  Block.AddParam(DecodeTextW('C2u4rrrTeengtyIwnsvgeEn6tjieodn'), SysUtils.IntToStr(CurrentInvention)); // Decoded: 'CurrentInvention'
  Block.AddParam(DecodeTextW('CluurtreewnstQIvnhv6eenwtfijo6ntPwoSirn5tts7'), SysUtils.FloatToStr(CurrentInventionPoints)); // Decoded: 'CurrentInventionPoints'
  with Block.AddBlockByPath(DecodeTextW('EdqeSahloEp')) do // Decoded: 'EqShop'
  begin
    if (EquipmentShop <> nil) and (EquipmentShop.Count > 0) then
    begin
      for i := 0 to EquipmentShop.Count - 1 do
      begin
        Item := EquipmentShop[i];
        Text := DecodeTextW('ImtreamrIodo') + SysUtils.IntToStr(Int64(Cardinal(Item.Id))); // Decoded: 'ItemId'
        Item.SaveToBlock(AddBlockByPath(Text));
      end;
    end
    else if GetPlayer.CurrentPlanet = Self then
      if fEquipmentShop.TemporaryShopSlots <> nil then
        for i := 0 to fEquipmentShop.TemporaryShopSlots.Count - 1 do
        begin
          Slot := fEquipmentShop.TemporaryShopSlots[i];
          Item := Slot.Item;
          if Item <> nil then
          begin
            Text := DecodeTextW('ImtreamrIodo') + SysUtils.IntToStr(Int64(Cardinal(Item.Id))); // Decoded: 'ItemId'
            Item.SaveToBlock(AddBlockByPath(Text));
          end;
        end;
    AddParam(DecodeTextW('AodEdrIstaelma'), ''); // Decoded: 'AddItem'
  end;
  Text := SysUtils.IntToStr(Goods[aConst.GoodsTextOrder[0]].Count);
  for i := 1 to 7 do Text := Text + ',' + SysUtils.IntToStr(Goods[aConst.GoodsTextOrder[Byte(i)]].Count);
  Block.AddParam(DecodeTextW('SihrolpaGloiordesa'), Text); // Decoded: 'ShopGoods'
  Text := SysUtils.IntToStr(Goods[aConst.GoodsTextOrder[0]].PurchasePrice);
  for i := 1 to 7 do Text := Text + ',' + SysUtils.IntToStr(Goods[aConst.GoodsTextOrder[Byte(i)]].PurchasePrice);
  Block.AddParam(DecodeTextW('SihrolpaGloiordesaSrakloe'), Text); // Decoded: 'ShopGoodsSale'
  Text := SysUtils.IntToStr(Goods[aConst.GoodsTextOrder[0]].BaseSalePrice);
  for i := 1 to 7 do Text := Text + ',' + SysUtils.IntToStr(Goods[aConst.GoodsTextOrder[Byte(i)]].BaseSalePrice);
  Block.AddParam(DecodeTextW('SihrolpaGloiordesaBruhy'), Text); // Decoded: 'ShopGoodsBuy'
  with Block.AddBlockByPath(DecodeTextW('GlamrirLihsaoln')) do // Decoded: 'Garrison'
  begin
    for i := 0 to Warriors.Count - 1 do
    begin
      Ship := Warriors[i];
      if Ship.CurrentStar.Ships.IndexOf(Ship) < 0 then
      begin
        Text := DecodeTextW('WfajrRrkiSo4rgImd5') + SysUtils.IntToStr(Int64(Cardinal(Ship.Id))); // Decoded: 'WarriorId'
        Ship.SaveToBlock(AddBlockByPath(Text));
      end;
    end;
  end;
  Block.AddParam(DecodeTextW('WuartTewrfSgpwaQcde'), SysUtils.IntToStr(WaterTiles)); // Decoded: 'WaterSpace'
  Block.AddParam(DecodeTextW('WbantderrwCSofmgpUlkaltwef'), SysUtils.IntToStr(WaterExplored)); // Decoded: 'WaterComplate'
  Block.AddParam(DecodeTextW('LLagnsd3SwpFascge4'), SysUtils.IntToStr(LandTiles)); // Decoded: 'LandSpace'
  Block.AddParam(DecodeTextW('LgaEnwdsCfogmHpjlya5tre'), SysUtils.IntToStr(LandExplored)); // Decoded: 'LandComplate'
  Block.AddParam(DecodeTextW('HbiFldleSrptaycue'), SysUtils.IntToStr(HillTiles)); // Decoded: 'HillSpace'
  Block.AddParam(DecodeTextW('HninlglnCfodmFpflFastee'), SysUtils.IntToStr(HillExplored)); // Decoded: 'HillComplate'
  Block.AddParam(DecodeTextW('OyrebwiftlCknstx'), SysUtils.IntToStr(ProbeOrbitCount)); // Decoded: 'OrbitCnt'
  with Block.AddBlockByPath(DecodeTextW('Sataokrgalgae')) do // Decoded: 'Storage'
  begin
    for i := 0 to GetPlayer.StorageEntries.Count - 1 do
      if PStorageEntry(GetPlayer.StorageEntries[i]).LocationOwner = Self then
      begin
        Item := PStorageEntry(GetPlayer.StorageEntries[i]).Item;
        Text := DecodeTextW('ImtreamrIodo') + SysUtils.IntToStr(Int64(Cardinal(Item.Id))); // Decoded: 'ItemId'
        Item.SaveToBlock(AddBlockByPath(Text));
      end;
    AddParam(DecodeTextW('AodEdrIstaelma'), ''); // Decoded: 'AddItem'
  end;
  with Block.AddBlockByPath(DecodeTextW('TurieKalsauOrden')) do // Decoded: 'Treasure'
  begin
    if SurfaceLootEntries <> nil then
      for i := 0 to SurfaceLootEntries.Count - 1 do
      begin
        Entry := SurfaceLootEntries[i];
        Text := DecodeTextW('HyiIdedfehnjIytrewm') + SysUtils.IntToStr(i + 1); // Decoded: 'HiddenItem'
        with AddBlockByPath(Text) do
        begin
          AddParam(DecodeTextW('LaawnedrTtyhpuei'), SysUtils.IntToStr(Ord(Entry.TerrainKind))); // Decoded: 'LandType'
          AddParam(DecodeTextW('DjetpEtwh'), SysUtils.IntToStr(Entry.SurfaceTileIndex)); // Decoded: 'Depth'
          Entry.Item.SaveToBlock(AddBlockByPath(DecodeTextW('IrtteEmtIIdy') + SysUtils.IntToStr(Int64(Cardinal(Entry.Item.Id))))); // Decoded: 'ItemId'
        end;
      end;
    AddParam(DecodeTextW('Cur5erawtre3NregwgHjikdHdgern4IFthejm6'), ''); // Decoded: 'CreateNewHiddenItem'
  end;
  Block.AddParam(DecodeTextW('CorFedaWtaesNfeTwgShhji6pw'), ''); // Decoded: 'CreateNewShip'
end;
{ @end $770CA8 }

{ @routine $772360 TPlanet_LoadFromBlock }
procedure TPlanet.LoadFromBlock(Block: TBlockParEC);
var
  i: Integer;
  Text, Part, ShipName: WideString;
  Ship: TShip;
  Entry: PPlanetSurfaceLootEntry;
  Item: TItem;
  ItemType: TItemType;
  ShipType: Byte;
  Storage: PStorageEntry;
  Slot: TShopSlot;
  OldOwner, Owner, OldRace: Byte;
  OldSeries, Series: TDominatorSeries;
begin
  Name := Block.GetParam(DecodeTextW('Pul4awnre2taNgarmEes')); // Decoded: 'PlanetName'
  Text := Block.GetParam(DecodeTextW('OpwRn3ewr')); // Decoded: 'Owner'
  for i := 0 to 7 do if Text = aConst.OwnerInfo[Byte(i)].InternalName then OwnerId := i;
  Text := Block.GetParam(DecodeTextW('Rja6cEe')); // Decoded: 'Race'
  for i := 0 to 4 do if Text = aConst.OwnerInfo[Byte(i)].InternalName then RaceId := i;
  Text := Block.GetParam(DecodeTextW('Elc0o5neowmWyq')); // Decoded: 'Economy'
  for i := 0 to 2 do if Text = aConst.PlanetEconomyInfo[Byte(i)].InternalName then Economy := TPlanetEconomy(i);
  Text := Block.GetParam(DecodeTextW('GLotvUecrBmnemn7t')); // Decoded: 'Goverment'
  for i := 0 to 4 do if Text = aConst.PlanetGovernmentMarket[Byte(i)].InternalName then Government := TPlanetGovernment(i);
  Orbit.Radius := ExtractDecimalToSingleW(Block.GetParam(DecodeTextW('OcrublietyRnakdlipuns'))); // Decoded: 'OrbitRadius'
  Orbit.AngleDegrees := ExtractDecimalToSingleW(Block.GetParam(DecodeTextW('OsrabniktuAinegilne'))); // Decoded: 'OrbitAngle'
  RangerRelations[0] := Pointer(SysUtils.StrToInt(Block.GetParam(DecodeTextW('Rpe7lyamtgi4oendThokP4lWasyfeKry')))); // Decoded: 'RelationToPlayer'
  Text := Block.GetParam(DecodeTextW('SihrolpaGloiordesa')); // Decoded: 'ShopGoods'
  for i := 0 to 7 do Goods[aConst.GoodsTextOrder[Byte(i)]].Count := SysUtils.StrToInt(ExtractDelimitedPartW(Text, i, ','));
  Text := Block.GetParam(DecodeTextW('SihrolpaGloiordesaSrakloe')); // Decoded: 'ShopGoodsSale'
  for i := 0 to 7 do Goods[aConst.GoodsTextOrder[Byte(i)]].PurchasePrice := SysUtils.StrToInt(ExtractDelimitedPartW(Text, i, ','));
  Text := Block.GetParam(DecodeTextW('SihrolpaGloiordesaBruhy')); // Decoded: 'ShopGoodsBuy'
  for i := 0 to 7 do Goods[aConst.GoodsTextOrder[Byte(i)]].BaseSalePrice := SysUtils.StrToInt(ExtractDelimitedPartW(Text, i, ','));
  with Block.GetBlockByPath(DecodeTextW('EdqeSahloEp')) do // Decoded: 'EqShop'
  begin
    if (EquipmentShop <> nil) and (EquipmentShop.Count > 0) then
    begin
      for i := 0 to EquipmentShop.Count - 1 do
      begin
        Item := EquipmentShop[i];
        Text := DecodeTextW('ImtreamrIodo') + SysUtils.IntToStr(Int64(Cardinal(Item.Id))); // Decoded: 'ItemId'
        Item.LoadFromBlock(GetBlockByPath(Text));
      end;
    end
    else if GetPlayer.CurrentPlanet = Self then
      if fEquipmentShop.TemporaryShopSlots <> nil then
        for i := 0 to fEquipmentShop.TemporaryShopSlots.Count - 1 do
        begin
          Slot := fEquipmentShop.TemporaryShopSlots[i];
          Item := Slot.Item;
          if Item <> nil then
          begin
            Text := DecodeTextW('ImtreamrIodo') + SysUtils.IntToStr(Int64(Cardinal(Item.Id))); // Decoded: 'ItemId'
            Item.LoadFromBlock(GetBlockByPath(Text));
          end;
        end;
    Text := GetParam(DecodeTextW('AodEdrIstaelma')); // Decoded: 'AddItem'
    for i := 0 to CountDelimitedPartsW(Text, ',') - 1 do
    begin
      Part := ExtractDelimitedPartW(Text, i, ',');
      for ItemType := t_Food to t_UselessCountableItem do
        if aConst.ItemTypeNames[Ord(ItemType)] = Part then
        begin
          if ItemType in [t_Hull..t_CustomWeapon] then
          begin
            Item := CreateDefaultItemByType(ItemType);
            if Item <> nil then
            begin
              if (fEquipmentShop.TemporaryShopSlots <> nil) and (fEquipmentShop.TemporaryShopPlanet = Self) then
              begin
                RestoreTemporaryShopStock;
                EquipmentShop.Add(Item);
                BuildTemporaryShopSlotGrid;
              end
              else EquipmentShop.Add(Item);
            end;
          end;
          Break;
        end;
    end;
  end;
  with Block.GetBlockByPath(DecodeTextW('Sataokrgalgae')) do // Decoded: 'Storage'
  begin
    for i := 0 to GetPlayer.StorageEntries.Count - 1 do
      if PStorageEntry(GetPlayer.StorageEntries[i]).LocationOwner = Self then
      begin
        Item := PStorageEntry(GetPlayer.StorageEntries[i]).Item;
        Text := DecodeTextW('ImtreamrIodo') + SysUtils.IntToStr(Int64(Cardinal(Item.Id))); // Decoded: 'ItemId'
        Item.LoadFromBlock(GetBlockByPath(Text));
      end;
    Text := GetParam(DecodeTextW('AodEdrIstaelma')); // Decoded: 'AddItem'
    for i := 0 to CountDelimitedPartsW(Text, ',') - 1 do
    begin
      Part := ExtractDelimitedPartW(Text, i, ',');
      for ItemType := t_Food to t_UselessCountableItem do
        if aConst.ItemTypeNames[Ord(ItemType)] = Part then
        begin
          if (ItemType in [t_Food..t_Narcotics]) or (ItemType in [t_Hull..t_CustomWeapon]) or
            (ItemType in [t_ArtefactHull..t_ArtFastRacks]) or (ItemType in [t_Protoplasm..t_Satellite]) then
          begin
            Item := CreateDefaultItemByType(ItemType);
            if Item <> nil then
            begin
              System.GetMem(Storage, SizeOf(TStorageEntry));
              Storage.LocationOwner := Self;
              Storage.SlotIndex := GetPlayer.FindNextStorageSlot(Self);
              Storage.Item := Item;
              GetPlayer.StorageEntries.Add(Storage);
              GetPlayer.RefreshStorageBubbles;
            end;
          end;
          Break;
        end;
    end;
  end;
  Text := Block.GetParam(DecodeTextW('Toe5cfh2LSexvNejlusw')); // Decoded: 'TechLevels'
  for i := 0 to 19 do InventionLevels[Byte(i)] := SysUtils.StrToInt(ExtractDelimitedPartW(Text, i, ','));
  CurrentInvention := SysUtils.StrToInt(Block.GetParam(DecodeTextW('C2u4rrrTeengtyIwnsvgeEn6tjieodn'))); // Decoded: 'CurrentInvention'
  CurrentInventionPoints := ExtractDecimalToSingleW(Block.GetParam(DecodeTextW('CluurtreewnstQIvnhv6eenwtfijo6ntPwoSirn5tts7'))); // Decoded: 'CurrentInventionPoints'
  with Block.GetBlockByPath(DecodeTextW('GlamrirLihsaoln')) do // Decoded: 'Garrison'
  begin
    for i := 0 to Warriors.Count - 1 do
    begin
      Ship := Warriors[i];
      if Ship.CurrentStar.Ships.IndexOf(Ship) < 0 then
      begin
        Text := DecodeTextW('WfajrRrkiSo4rgImd5') + SysUtils.IntToStr(Int64(Cardinal(Ship.Id))); // Decoded: 'WarriorId'
        Ship.LoadFromBlock(GetBlockByPath(Text));
      end;
    end;
  end;
  WaterTiles := SysUtils.StrToInt(Block.GetParam(DecodeTextW('WuartTewrfSgpwaQcde'))); // Decoded: 'WaterSpace'
  WaterExplored := SysUtils.StrToInt(Block.GetParam(DecodeTextW('WbantderrwCSofmgpUlkaltwef'))); // Decoded: 'WaterComplate'
  LandTiles := SysUtils.StrToInt(Block.GetParam(DecodeTextW('LLagnsd3SwpFascge4'))); // Decoded: 'LandSpace'
  LandExplored := SysUtils.StrToInt(Block.GetParam(DecodeTextW('LgaEnwdsCfogmHpjlya5tre'))); // Decoded: 'LandComplate'
  HillTiles := SysUtils.StrToInt(Block.GetParam(DecodeTextW('HbiFldleSrptaycue'))); // Decoded: 'HillSpace'
  HillExplored := SysUtils.StrToInt(Block.GetParam(DecodeTextW('HninlglnCfodmFpflFastee'))); // Decoded: 'HillComplate'
  ProbeOrbitCount := SysUtils.StrToInt(Block.GetParam(DecodeTextW('OyrebwiftlCknstx'))); // Decoded: 'OrbitCnt'
  with Block.GetBlockByPath(DecodeTextW('TurieKalsauOrden')) do // Decoded: 'Treasure'
  begin
    if SurfaceLootEntries <> nil then
      for i := 0 to SurfaceLootEntries.Count - 1 do
      begin
        Entry := SurfaceLootEntries[i];
        Text := DecodeTextW('HyiIdedfehnjIytrewm') + SysUtils.IntToStr(i + 1); // Decoded: 'HiddenItem'
        with GetBlockByPath(Text) do
        begin
          Entry.TerrainKind := TPlanetTerrainKind(SysUtils.StrToInt(GetParam(DecodeTextW('LaawnedrTtyhpuei')))); // Decoded: 'LandType'
          Entry.SurfaceTileIndex := SysUtils.StrToInt(GetParam(DecodeTextW('DjetpEtwh'))); // Decoded: 'Depth'
          Entry.Item.LoadFromBlock(GetBlockByPath(DecodeTextW('IrtteEmtIIdy') + SysUtils.IntToStr(Int64(Cardinal(Entry.Item.Id))))); // Decoded: 'ItemId'
        end;
      end;
    Text := GetParam(DecodeTextW('Cur5erawtre3NregwgHjikdHdgern4IFthejm6')); // Decoded: 'CreateNewHiddenItem'
    for i := 0 to CountDelimitedPartsW(Text, ',') - 1 do
    begin
      Part := ExtractDelimitedPartW(Text, i, ',');
      for ItemType := t_Food to t_UselessCountableItem do
        if aConst.ItemTypeNames[Ord(ItemType)] = Part then
        begin
          if ItemType in [t_Food..t_Narcotics, t_ArtefactHull..t_Satellite] then
            if ItemType <> t_Hull then
            begin
              Item := CreateDefaultItemByType(ItemType);
              if Item <> nil then
              begin
                AddSurfaceLootEntry(Item);
              end;
            end;
          Break;
        end;
    end;
  end;
  Text := Block.GetParam(DecodeTextW('CorFedaWtaesNfeTwgShhji6pw')); // Decoded: 'CreateNewShip'
  for i := 0 to CountDelimitedPartsW(Text, ',') - 1 do
  begin
    Part := ExtractDelimitedPartW(Text, i, ',');
    ShipName := ExtractDelimitedPartW(Part, 0, '.');
    OldOwner := OwnerId;
    OldRace := RaceId;
    OldSeries := CurrentStar.DominatorSeries;
    if CountDelimitedPartsW(Part, '.') > 1 then
    begin
      Part := ExtractDelimitedPartW(Part, 1, '.');
      for Series := dsBlazer to dsTerron do
        if aConst.DominatorSeriesNames[Ord(Series)] = Part then CurrentStar.DominatorSeries := Series;
      for Owner := 0 to 7 do
        if aConst.OwnerInfo[Owner].InternalName = Part then
        begin
          OwnerId := Owner;
          if Owner in TOwnerMask(aConst.PlanetOwnerMasks.Coalition) then RaceId := OwnerToRace(Owner);
        end;
    end;
    for ShipType := 0 to 13 do
      if aConst.ShipTypeNames[ShipType].Name = ShipName then
      begin
        case ShipType of
          0: SpawnWeightedDominatorShip;
          1: BuyRanger(100);
          2: SpawnTransport(0, 100);
          3: BuyPirate(100);
          4: BuyWarrior(100);
          5: SpawnTranclucator(True);
        end;
        Break;
      end;
    CurrentStar.DominatorSeries := OldSeries;
    OwnerId := OldOwner;
    RaceId := OldRace;
  end;
end;
{ @end $772360 }

{ @routine $773C4C TPlanet_ResolveLoadedReferences }
procedure TPlanet.ResolveLoadedReferences(Galaxy: TGalaxy);
var
  Ship: TShip;
  i, Count: Integer;
  Item: TItem;
  Entry: PPlanetSurfaceLootEntry;
begin
  Count := EquipmentShop.Count;
  for i := 0 to Count - 1 do
  begin
    Item := EquipmentShop[i];
    Item.ResolveLoadedReferences(Galaxy);
  end;
  if (GlobalsV.LoadedSaveVersion < 106) and IsMainPiratePlanet then
    for i := Count - 1 downto 0 do
    begin
      Item := EquipmentShop[i];
      if (Item is TEquipment) and
        ((Item as TEquipment).SpecialModuleIndex > 0) and
        ((aConst.MicroModuleTemplates[(Item as TEquipment).SpecialModuleIndex - 1].OfferStationTypes and $80) = 0) then
      begin
        EquipmentShop.Delete(i);
        Item.Free;
      end;
    end;
  Count := Warriors.Count;
  for i := 0 to Count - 1 do
  begin
    Ship := Warriors[i];
    Ship.ResolveLoadedReferences(Galaxy);
  end;
  if SurfaceLootEntries <> nil then
    for i := 0 to SurfaceLootEntries.Count - 1 do
    begin
      Entry := SurfaceLootEntries[i];
      Entry.Item.ResolveLoadedReferences(Galaxy);
    end;
  UpdateOwnerFlags;
end;
{ @end $773C4C }

{ @routine $773DF4 TPlanet_TrySpawnDominator }
function TPlanet.TrySpawnDominator: Pointer;
var
  i, SeriesStars, ShipCount, Jitter, MaximumShips, Chance, Delay, BaseDelay: Integer;
  Control, SeriesControl, ControlThreshold: Byte;
  Star: TStar;
begin
  Result := nil;
  if CurrentStar.DominatorSeries = dsTerron then
  begin
    if (aKling.TerronShip = nil) or (aGalaxy.Galaxy.TerronGrowLockTurn <> 0) or
      (aGalaxy.Galaxy.TerronToStarTurn >= 1073741824) then Exit;
  end
  else if CurrentStar.DominatorSeries = dsBlazer then
    if (aKling.BlazerShip = nil) or (aGalaxy.Galaxy.BlazerLandingPlanetId <> 0) or
      aKling.BlazerShip.DestroyQueued then Exit;
  Control := aGalaxy.Galaxy.GetFactionControlPercent(Ord(sfDominators));
  SeriesStars := 0;
  for i := 0 to aGalaxy.Galaxy.Stars.Count - 1 do
  begin
    Star := TStar(aGalaxy.Galaxy.Stars[i]);
    if (Star.ControlFaction = sfDominators) and (CurrentStar.DominatorSeries = Star.DominatorSeries) and
      (Star.Status.CustomFaction = '') then Inc(SeriesStars);
  end;
  SeriesControl := System.Round(SeriesStars / aGalaxy.Galaxy.Stars.Count * 100);
  MaximumShips := 10;
  case CurrentStar.DominatorSeries of
    dsKeller: MaximumShips := 15;
    dsBlazer: MaximumShips := 13;
    dsTerron: MaximumShips := 11;
  end;
  Jitter := SeededRandomIntRange(0, 5, GenerationSeed + aGalaxy.Galaxy.CurrentTurn div 500);
  MaximumShips := System.Round(RemapClamped(SeriesControl, 0, 33, MaximumShips, 10)) + Jitter -
    System.Round(RemapClamped(SeriesControl, 34, 100, 0, 3)) +
    System.Round(RemapClamped(aGalaxy.Galaxy.GetDominatorSeriesControlShare(CurrentStar.DominatorSeries), 0, 1, 3, 0));
  Chance := 0;
  case CurrentStar.DominatorSeries of
    dsKeller: Chance := 20;
    dsBlazer: Chance := 40;
    dsTerron: Chance := 60;
  end;
  ControlThreshold := System.Round(RemapClamped(aGalaxy.Galaxy.CurrentTurn, 300, 11250, 40, 80));
  Chance := System.Round(RemapClamped(Control, 0, ControlThreshold, Chance * 0.5, 0) +
    RemapClamped(Control, ControlThreshold, 100, Chance * 0.5, 1));
  if CurrentStar.Battle <> 0 then Inc(Chance, 10);
  BaseDelay := System.Round(aGalaxy.Galaxy.ScaleDifficultyExponentially(aGalaxy.Galaxy.GetDominatorSpawnLevel, 81, 0.333));
  Delay := System.Round(RemapClamped(Control, 0, ControlThreshold, 1, BaseDelay * 0.5) +
    RemapClamped(Control, ControlThreshold, 100, 0, BaseDelay * 0.5));
  if aGalaxy.Galaxy.CurrentTurn >= 666 then
    if aGalaxy.Galaxy.DominatorModLevel = 1 then
    begin Chance := 70; Delay := 3; MaximumShips := 15; end
    else if aGalaxy.Galaxy.DominatorModLevel = 2 then
    begin Chance := 85; Delay := 2; MaximumShips := 15; end
    else if aGalaxy.Galaxy.DominatorModLevel = 3 then
    begin Chance := 100; Delay := 1; MaximumShips := 15; end;
  ShipCount := CurrentStar.CountStandardDominatorsOfLocalSeries;
  if ShipCount = 0 then Chance := Max(Int64(1), System.Round(Chance * 0.2));
  if (CurrentStar.DaysSinceLastNpcShipSpawn > Delay) and
    (NextRandomIntRange(1, 100, RandomState) <= Chance) and (ShipCount < MaximumShips) then
    Result := SpawnWeightedDominatorShip;
end;
{ @end $773DF4 }

{ @routine $774348 TPlanet_NextDay }
procedure TPlanet.NextDay;
var
  Good: Byte;
  I, N: Integer;
  Strength: Extended;
  Ship: TShip;
  PirateSpawnFactor, GarrisonSpawnFactor, PirateLimitFactor, GarrisonLimitFactor: Double;
  Boost, Budget, SystemRatio: Double;
  PirateKills, ClanShips, IndependentShips: Integer;
  NearbyStar: TStar;
begin
  if GetPlayer = nil then Exit;
  I := 4; // Native diagnostic-era assignment, overwritten by the later loops.
  Orbit.AngleDegrees := WrapHeadingDegrees(Orbit.AngleDegrees);
  if aGalaxy.Galaxy.SpecialSimulationMode <> 0 then Exit;
  if (OwnerId <> Byte(oiUninhabited)) and (CurrentStar.Status.CustomFaction <> '') then
  begin
    if NextRandomUnitFloat(RandomState) < 0.7 then AdvanceInventionProgress;
    Exit;
  end;
  try
    case OwnerId of
      Ord(oiMaloc)..Ord(oiGaal):
      begin
        // Native growth adds 300 even when already above the radius-based population.
        if CalculateBasePopulation < Population then Inc(Population, 300)
        else Inc(Population, Trunc(Population * 0.02));
        TryTriggerEconomicEvent;
        UpdateMarketState;
        Inc(Money, Trunc(Population * 0.001));
        if not IsMainPiratePlanet and not NoAutomaticShipSpawning then
        begin
          if CurrentStar.Constellation.Id <> 20 then
          begin
            if (aGalaxy.Galaxy.CountEligibleRangers < Min(aGalaxy.Galaxy.CountFactionStars(Ord(sfCoalition)) * 1.5, 63) +
                aGalaxy.Galaxy.GetExtraRangerCount) and
               (CurrentStar.CountEligibleRangersInSpace < aGalaxy.Galaxy.GetExtraRangerCount + 1) and
               (NextRandomUnitFloat(RandomState) < 0.04) then BuyRanger(100);
            if (CurrentStar.ShipTypeCounts[stTransport] < 5) and
               (aGalaxy.Galaxy.CountFactionStars(Ord(sfPirates)) * 3 +
                aGalaxy.Galaxy.CountFactionStars(Ord(sfCoalition)) * 9 > aGalaxy.Galaxy.TransportCount) and
               (NextRandomUnitFloat(RandomState) < 0.05) and (HomeTransportCount < 2) then SpawnTransport(0, 100);
            if (CurrentStar.ShipTypeCounts[stPirate] < 2) and
               (aGalaxy.Galaxy.CountFactionStars(Ord(sfCoalition)) > aGalaxy.Galaxy.PirateCount) then
              if NextRandomUnitFloat(RandomState) < Sqr(aConst.PlanetRaceMarket[RaceId].PirateRelationFactor / 10) then
                BuyPirate(100);
          end;
          if aGalaxy.Galaxy.CountFactionStars(Ord(sfCoalition)) > 1 then N := 1 else N := 2;
          if NextRandomUnitFloat(RandomState) < 0.01 * N then
            if Warriors.Count < RemapClamped(Radius, 60, 100, 1, 3) * N then
              BuyWarrior(100)
            else if (aGalaxy.Galaxy.RangerSpawnQuotas[RaceId] > 0) and
                    (NextRandomUnitFloat(RandomState) < 0.1) then BuyFlagship(200);
        end;
        AdvanceInventionProgress;
        RefreshEquipmentShopInventory;
        if HasHostileShipsInSystem then
        begin
          for I := 0 to Warriors.Count - 1 do
          begin
            Ship := TShip(Warriors[I]);
            if Ship.CurrentPlanet = Self then
            begin
              if CurrentStar.Ships.IndexOf(Ship) = -1 then CurrentStar.Ships.Add(Ship);
              if not Ship.RepairHullAtLocation then Ship.OrderTakeoff;
            end;
          end;
        end
        else
          for I := Warriors.Count - 1 downto 0 do
          begin
            Ship := TShip(Warriors[I]);
            if (Ship.ScriptShip = nil) and (Ship.LiberationGroup = nil) and (Ship.CurrentPlanet = Self) then
            begin
              N := CurrentStar.Ships.IndexOf(Ship);
              if N >= 0 then
              begin
                CurrentStar.Ships.Delete(N);
                Ship.EnemyShip := nil;
                Ship.TruceShip := nil;
                Ship.PartnerShip := nil;
                Ship.GetHull.HullPoints := Ship.GetHull.Weight;
              end
              else
              begin
                if NextRandomUnitFloat(RandomState) < 0.2 then Ship.BuyEquipmentAtLocation(False);
                if NextRandomUnitFloat(RandomState) < 0.02 then
                begin
                  Ship.RefreshDerivedStats(True);
                  if (Ship.Wealth < aGalaxy.Galaxy.MaxRangerWealth * 0.3) or (Ship.StrengthInAverageRanger < 0.7) then
                    if NextRandomUnitFloat(RandomState) < 0.8 then
                      Ship.SetMoney(Ship.Money + Max(1000, Min(5000, aGalaxy.Galaxy.MaxRangerWealth div 15)))
                    else
                      Ship.SetMoney(Ship.Money + Max(2000, Min(10000, aGalaxy.Galaxy.MaxRangerWealth div 7)));
                  if (aGalaxy.Galaxy.GetFactionControlPercent(Ord(sfCoalition)) <= 5) and
                     (Ship.Wealth < aGalaxy.Galaxy.MaxRangerWealth * 0.6) then
                    Ship.SetMoney(Ship.Money + Max(3000, Min(15000, aGalaxy.Galaxy.MaxRangerWealth div 7)));
                  Ship.RestoreEssentialEquipment;
                  if (TWarrior(Ship).WarriorType <> wtFlagship) and
                     ((Ship.StrengthInBestRanger < 0.2) or (NextRandomUnitFloat(RandomState) < 0.1)) then
                    Ship.GenerateExtraWeapon;
                  if (Ship.StrengthInBestRanger < 0.5) and (NextRandomUnitFloat(RandomState) < 0.2) then
                    Ship.ImproveRandomEquipment(True);
                  if (Ship.StrengthInBestRanger < 0.3) and (NextRandomUnitFloat(RandomState) < 0.1) then
                  begin
                    Ship.GainExperience(NextRandomIntRange(500, 1500, RandomState), 0);
                    (Ship as TWarrior).TrainSkillsAutomatically;
                  end;
                  Ship.RefreshDerivedStats(True);
                end;
              end;
              if (aGalaxy.Galaxy.GetFactionControlPercent(Ord(sfCoalition)) <= 5) and (NextRandomUnitFloat(RandomState) < 0.05) then
                Ship.ImproveRandomEquipment(True);
              if (aGalaxy.Galaxy.GetFactionControlPercent(Ord(sfCoalition)) <= 2) and (NextRandomUnitFloat(RandomState) < 0.05) then
              begin
                Ship.BuyEquipmentAtLocation(False);
                Ship.RestoreEssentialEquipment;
                Ship.ImproveRandomEquipment(True);
              end;
              if TWarrior(Ship).IsHomePatrolTurn then
              begin
                Ship.BuyEquipmentAtLocation(False);
                Ship.BuyEquipmentAtLocation(False);
                CurrentStar.Ships.Add(Ship);
                Ship.OrderTakeoff;
                if TWarrior(Ship).WarriorType = wtFlagship then TWarrior(Ship).ReassignFlagshipHomePlanet;
              end;
            end;
          end;
      end;
      Ord(oiDominator):
      begin
        for Good := 0 to 7 do Goods[Good].Count := 0;
        Money := 0;
        if NextRandomUnitFloat(RandomState) < 0.7 then AdvanceInventionProgress;
        if NextRandomUnitFloat(RandomState) < 0.2 then RefreshEquipmentShopInventory;
        if not NoAutomaticShipSpawning then TrySpawnDominator;
        if HasHostileShipsInSystem then
          for I := 0 to CurrentStar.Ships.Count - 1 do
          begin
            Ship := TShip(CurrentStar.Ships[I]);
            if Ship.CurrentPlanet = Self then Ship.OrderTakeoff;
          end;
      end;
      Ord(oiUninhabited): TryResetSurfaceLootAfterLongAbsence;
      Ord(oiPirate):
      begin
        if IsMainPiratePlanet and (aGalaxy.Galaxy.PirateWinType <> 3) then
        begin
          if (aGalaxy.Galaxy.GetFactionControlPercent(Ord(sfPirates)) > Cardinal(aGalaxy.Galaxy.GetFactionControlPercent(Ord(sfCoalition)) * 2)) and
             (aGalaxy.Galaxy.GetFactionControlPercent(Ord(sfPirates)) > 10) and (aGalaxy.Galaxy.CoalitionDefeatedTurn = 0) then
            for I := 0 to aGalaxy.Galaxy.Rangers.Count - 1 do
            begin
              Ship := TShip(aGalaxy.Galaxy.Rangers[I]);
              if not TRanger(Ship).ExcludedFromRating and (Ship.OwnerId <> Byte(oiPirate)) and not Ship.IsInPrison then
                ChangeRelationToRanger(Ship, -1);
            end;
          if (aGalaxy.Galaxy.GetFactionControlPercent(Ord(sfPirates)) > Cardinal(aGalaxy.Galaxy.GetFactionControlPercent(Ord(sfCoalition)) * 4)) and
             (aGalaxy.Galaxy.GetFactionControlPercent(Ord(sfPirates)) > 20) and (aGalaxy.Galaxy.CoalitionDefeatedTurn = 0) then
            for I := 0 to aGalaxy.Galaxy.Rangers.Count - 1 do
            begin
              Ship := TShip(aGalaxy.Galaxy.Rangers[I]);
              if not TRanger(Ship).ExcludedFromRating and (Ship.OwnerId <> Byte(oiPirate)) and not Ship.IsInPrison then
                ChangeRelationToRanger(Ship, -1);
            end;
          TryDispatchPirateAttacks;
          if not NoRandomEvents then TrySpawnPirateBaseRaid;
          Government := pgAnarchy;
          Economy := peIndustrial;
        end;
        // Native growth adds 300 even when already above the radius-based population.
        if CalculateBasePopulation < Population then Inc(Population, 300)
        else Inc(Population, Trunc(Population * 0.02));
        UpdateMarketState;
        Inc(Money, Trunc(Population * 0.001));
        PirateSpawnFactor := 1;
        GarrisonSpawnFactor := 1;
        PirateLimitFactor := 1;
        GarrisonLimitFactor := 1;
        if aGalaxy.Galaxy.CountFactionStars(Ord(sfPirates)) > 0 then
          SystemRatio := aGalaxy.Galaxy.GetCoalitionToPirateSystemRatio
        else SystemRatio := 0;
        case aGalaxy.Galaxy.PirateWinType of
          0:
          begin
            PirateSpawnFactor := 1 + 0.125 * SystemRatio;
            GarrisonSpawnFactor := 1 + 0.125 * SystemRatio;
          end;
          1:
          begin
            PirateSpawnFactor := 1 - 0.125 * SystemRatio;
            GarrisonSpawnFactor := 1 + 0.375 * SystemRatio;
            PirateLimitFactor := 1 - 0.125 * SystemRatio;
            GarrisonLimitFactor := 1 + 0.375 * SystemRatio;
          end;
          2:
          begin
            PirateSpawnFactor := 1 + 0.375 * SystemRatio;
            GarrisonSpawnFactor := 1 - 0.125 * SystemRatio;
            PirateLimitFactor := 1 + 0.375 * SystemRatio;
            GarrisonLimitFactor := 1 - 0.125 * SystemRatio;
          end;
          3:
          begin
            PirateSpawnFactor := 1 - 0.125 * SystemRatio;
            GarrisonSpawnFactor := 1 - 0.25 * SystemRatio;
            PirateLimitFactor := 1 - 0.125 * SystemRatio;
            GarrisonLimitFactor := 1 - 0.25 * SystemRatio;
          end;
          5:
          begin
            PirateSpawnFactor := 1.25;
            GarrisonSpawnFactor := 1.125;
            PirateLimitFactor := 1.25;
            GarrisonLimitFactor := 1.125;
          end;
        end;
        case aGalaxy.Galaxy.DifficultyLevels[0] of
          0:
          begin
            PirateSpawnFactor := PirateSpawnFactor * 0.5;
            GarrisonSpawnFactor := GarrisonSpawnFactor * 0.5;
          end;
          1:
          begin
            PirateSpawnFactor := PirateSpawnFactor * 0.85;
            GarrisonSpawnFactor := GarrisonSpawnFactor * 0.85;
          end;
          2:
          begin
            PirateSpawnFactor := PirateSpawnFactor * 1;
            GarrisonSpawnFactor := GarrisonSpawnFactor * 1;
          end;
          3:
          begin
            PirateSpawnFactor := PirateSpawnFactor * 1.12;
            GarrisonSpawnFactor := GarrisonSpawnFactor * 1.12;
          end;
        else
          PirateSpawnFactor := PirateSpawnFactor * (1.12 + (aGalaxy.Galaxy.DifficultyLevels[0] - 3) * 0.12);
          GarrisonSpawnFactor := GarrisonSpawnFactor * (1.12 + (aGalaxy.Galaxy.DifficultyLevels[0] - 3) * 0.12);
        end;
        PirateLimitFactor := PirateLimitFactor * Min(2, 1 + 0.04 * SystemRatio * SystemRatio);
        GarrisonLimitFactor := GarrisonLimitFactor * Min(2, 1 + 0.04 * SystemRatio * SystemRatio);
        Budget := 200;
        if CurrentStar.Constellation.Id <> 20 then
        begin
          N := 0;
          for I := 1 to Min(10, aGalaxy.Galaxy.Stars.Count - 1) do
          begin
            NearbyStar := CurrentStar.StarDistances[I].Star;
            if (NearbyStar.ControlFaction = sfDominators) or (NearbyStar.Status.CustomFaction <> '') then Dec(N)
            else if NearbyStar.ControlFaction = sfCoalition then Inc(N, 2);
          end;
          PirateSpawnFactor := PirateSpawnFactor * RemapClamped(N, -10, 20, 0.5, 2);
          GarrisonSpawnFactor := GarrisonSpawnFactor * RemapClamped(N, -10, 20, 0.5, 2);
          PirateLimitFactor := PirateLimitFactor * RemapClamped(N, -10, 20, 0.8, 1.2);
          GarrisonLimitFactor := GarrisonLimitFactor * RemapClamped(N, -10, 20, 0.8, 1.2);
          Budget := RemapClamped(N, -10, 20, 50, 200);
        end;
        if (CurrentStar.Constellation.Id <> 20) or (GetPlayer.CurrentStar = CurrentStar) then
        begin
          PirateKills := 0;
          for I := 0 to CurrentStar.Ships.Count - 1 do
          begin
            Ship := TShip(CurrentStar.Ships[I]);
            if (Ship.OwnerId <> Byte(oiPirate)) and (Ship is TNormalShip) then
              Inc(PirateKills, TNormalShip(Ship).CurrentSystemKills.Pirate);
          end;
          PirateSpawnFactor := PirateSpawnFactor * (1 - PirateKills / 15);
          GarrisonSpawnFactor := GarrisonSpawnFactor * (1 - PirateKills / 15);
        end;
        if CurrentStar.Battle <> 0 then
        begin
          PirateSpawnFactor := PirateSpawnFactor * 0.4;
          GarrisonSpawnFactor := GarrisonSpawnFactor * 0.4;
        end;
        if (CurrentStar.Id = aGalaxy.Galaxy.KellerResearchTargetStarId) and (KellerShip <> nil) then
        begin
          if (KellerShip.CurrentStar = CurrentStar) and not KellerShip.InHyperspace then
          begin
            if not NoAutomaticShipSpawning then TrySpawnDominator;
            AdvanceInventionProgress;
            for I := 0 to CurrentStar.Ships.Count - 1 do
            begin
              Ship := TShip(CurrentStar.Ships[I]);
              if (Ship.OwnerId = Byte(oiDominator)) and (Ship.CurrentPlanet = Self) and
                 (NextRandomUnitFloat(RandomState) < 0.2) then
                Government := TPlanetGovernment(NextRandomIntRange(0, 4, RandomState));
            end;
          end;
        end
        else if not NoAutomaticShipSpawning then
        begin
          ClanShips := CurrentStar.CountPirateForces(False, Strength, False, True);
          IndependentShips := CurrentStar.CountPirateForces(False, Strength, True, False);
          PirateSpawnFactor := PirateSpawnFactor / Max(ClanShips / 9, 1);
          GarrisonSpawnFactor := GarrisonSpawnFactor / Max(IndependentShips / 21, 1);
          if (ClanShips < 3 * PirateLimitFactor) and
             (aGalaxy.Galaxy.PirateClanCount < (3 * PirateLimitFactor + 6 * GarrisonLimitFactor) *
               aGalaxy.Galaxy.CountFactionStars(Ord(sfPirates))) and
             (NextRandomUnitFloat(RandomState) < 0.02 * PirateSpawnFactor) then
          begin
            Ship := TShip(BuyPirate(Round(Budget)));
            if (CurrentStar.Constellation.Id = 20) and (aGalaxy.Galaxy.PirateWinType <> 3) then
            begin
              Boost := PirateLimitFactor;
              while Boost > 1 do
              begin
                Ship.ImproveRandomEquipment(True);
                Ship.GainExperience(Ship.TotalExperience div 7, 0);
                Ship.SetMoney((Ship.Money div 7) * 8);
                Boost := Boost * 0.85;
              end;
              (Ship as TNormalShip).TrainSkillsAutomatically;
              Ship.BuyEquipmentAtLocation(False);
              Ship.BuyEquipmentAtLocation(False);
              Ship.BuyEquipmentAtLocation(False);
            end;
          end;
          if (IndependentShips < 7 * GarrisonLimitFactor) and
             (NextRandomUnitFloat(RandomState) < 0.05 * GarrisonSpawnFactor) then
          begin
            Ship := TShip(BuyWarrior(Round(Budget)));
            if (CurrentStar.Constellation.Id = 20) and (aGalaxy.Galaxy.PirateWinType <> 3) then
            begin
              Boost := GarrisonLimitFactor;
              while Boost > 1 do
              begin
                Ship.ImproveRandomEquipment(True);
                Ship.GainExperience(Ship.TotalExperience div 7, 0);
                Ship.SetMoney((Ship.Money div 7) * 8);
                Boost := Boost * 0.85;
              end;
              (Ship as TNormalShip).TrainSkillsAutomatically;
              Ship.BuyEquipmentAtLocation(False);
              Ship.BuyEquipmentAtLocation(False);
              Ship.BuyEquipmentAtLocation(False);
            end;
          end;
          if (CurrentStar.Constellation.Id <> 20) and
             (CurrentStar.CountPirateForces(False, Strength, True, False) > 0) then
          begin
            if (aGalaxy.Galaxy.CoalitionDefeatedTurn = 0) and (CurrentStar.ShipTypeCounts[stTransport] < 5) and
               (aGalaxy.Galaxy.CountFactionStars(Ord(sfPirates)) * 3 +
                aGalaxy.Galaxy.CountFactionStars(Ord(sfCoalition)) * 9 > aGalaxy.Galaxy.TransportCount) and
               (NextRandomUnitFloat(RandomState) < 0.02) and (HomeTransportCount < 1) then SpawnTransport(0, 100);
            if (aGalaxy.Galaxy.CoalitionDefeatedTurn > 0) and (CurrentStar.ShipTypeCounts[stTransport] < 5) and
               (aGalaxy.Galaxy.CountFactionStars(Ord(sfPirates)) * 5 > aGalaxy.Galaxy.TransportCount) and
               (NextRandomUnitFloat(RandomState) < 0.05) and (HomeTransportCount < 2) then SpawnTransport(0, 100);
          end;
        end;
        if (NextRandomUnitFloat(RandomState) < 0.85) or IsMainPiratePlanet then AdvanceInventionProgress;
        if (NextRandomUnitFloat(RandomState) < 0.5) or IsMainPiratePlanet then RefreshEquipmentShopInventory;
      end;
    end;
    if NextRandomUnitFloat(RandomState) < 0.01 then GenerationSeed := RandomState;
  except
    on E: Exception do
    begin
      AppendLogLineThreadSafe(E.ClassName + ' ' + E.Message);
      raise Exception.Create('Error in procedure TPlanet.NextDay');
    end;
  end;
end;
{ @end $774348 }

{ @routine $7764B8 TPlanet_TryDispatchPirateAttacks }
procedure TPlanet.TryDispatchPirateAttacks;
var
  TargetStar: TStar;
  Action, TargetPirates, EligibleShips: Integer;
  SourceStar: TStar;
  TargetOpposition: Integer;
  TargetPirateStrength, TargetOppositionStrength, SourcePirateStrength: Extended;
  Ship: TShip;
  DispatchLimit, ShipIndex, Dispatched: Integer;
  StarIndex, Attempts, NeighborIndex: Integer;
  ControlPercent: Byte;
  Chance, NeighborLimit, BaseChance, ControlLimit, MinimumFleet: Integer;
  SourceOppositionStrength: Extended;
  HasBlocker: Boolean;
  OtherPirates: Integer;

  // @nested $775DFC CalculatePirateAttackNeighborhoodFactor
  function CalculatePirateAttackNeighborhoodFactor(Star: TStar): Single; // @addr 0x775DFC @ida "float __usercall $name@<st0>(TStar *Star@<eax>, void *ParentFrame@<^0>);" @note "Nested in TryDispatchPirateAttacks; unused static link is caller-popped. Scores up to ten nearby stars and maps the score to 0.8..1.2."
  var
    Score, I: Integer;
    Neighbor: TStar;
  begin
    Score := 0;
    for I := 1 to Min(10, aGalaxy.Galaxy.Stars.Count - 1) do
    begin
      Neighbor := Star.StarDistances[I].Star;
      if (Neighbor.ControlFaction = sfDominators) or (Neighbor.Status.CustomFaction <> '') then Dec(Score)
      else if Neighbor.ControlFaction = sfCoalition then Inc(Score, 2);
    end;
    Result := RemapClamped(Score, -10, 20, 0.8, 1.2);
  end;

  // @nested $775EC4 SelectAction
  procedure SelectAction; // @addr 0x775EC4 @ida "void __cdecl $name(void *ParentFrame);" @note "Writes the captured action. Can replace action 1 with 2; otherwise a failed condition preserves the prior action."
  begin
    if TargetStar.ControlFaction = sfPirates then
    begin
      if TargetStar.Status.CustomFaction <> '' then
      begin
        Action := 0;
        Exit;
      end;
      if TargetPirates > 0 then
        if EligibleShips * CalculatePirateAttackNeighborhoodFactor(SourceStar) >
           TargetPirates * CalculatePirateAttackNeighborhoodFactor(TargetStar) * 4 then Action := 1;
      if (TargetPirates < TargetOpposition) or (TargetPirateStrength < TargetOppositionStrength) then Action := 2;
    end
    else
    begin
      if (TargetPirates > 0) and ((TargetPirates < TargetOpposition) or
         (TargetPirateStrength < TargetOppositionStrength) or (NextRandomIntRange(1, 100, RandomState) <= 5)) then
        Action := 3;
      if (TargetPirates = 0) and ((TargetOpposition < EligibleShips) or
         (TargetOppositionStrength < SourcePirateStrength) or
         ((MainPiratePlanet <> nil) and (SourceStar = MainPiratePlanet.CurrentStar))) then Action := 4;
    end;
  end;

  // @nested $776030 IsShipEligible
  function IsShipEligible: Boolean; // @addr 0x776030 @ida "bool __cdecl $name(void *ParentFrame);" @note "Current ship must be a TPirate owned by the clan, in normal space, without an absolute order, absolute script order, script binding or partner. Ordinary nonabsolute orders are allowed."
  begin
    Result := (Ship is TPirate) and (Ship.OwnerId = Byte(oiPirate)) and not Ship.OrderAbsolute and
      (Ship.AbsoluteScriptOrder = 0) and Ship.InNormalSpace and (Ship.ScriptShip = nil) and (Ship.PartnerShip = nil);
  end;

  // @nested $7760B0 CountEligibleShips
  function CountEligibleShips: Integer; // @addr 0x7760B0 @ida "int __cdecl $name(void *ParentFrame);" @note "Counts eligible ships in the source star and overwrites the captured current-ship slot while scanning."
  var
    Count, I: Integer;
  begin
    Count := 0;
    I := 0;
    while I < SourceStar.Ships.Count do
    begin
      Ship := TShip(SourceStar.Ships[I]);
      Inc(I);
      if IsShipEligible then Inc(Count);
    end;
    Result := Count;
  end;

  // @nested $77610C DispatchShips
  procedure DispatchShips; // @addr 0x77610C @ida "void __cdecl $name(void *ParentFrame);" @note "Issues absolute jumps and increments RaidPressure. Action 4 can instead schedule an idle Dominion for CurrentTurn+10. May publish an ArtAnalyzer warning."
  var
    Quarter: Integer;
    Dominion: TRuins;
    Text: WideString;
  begin
    if (Action = 4) and (SourceStar.Dominion <> nil) and (TargetStar.ControlFaction = sfCoalition) then
    begin
      Dominion := TRuins(SourceStar.Dominion);
      if Dominion.InNormalSpace and (Dominion.Order = soNone) and (Dominion.ScriptShip = nil) and
         not Dominion.HasScriptControl and (Dominion.FlyToStar = nil) and
         (NextRandomIntRange(0, 100, RandomState) > 70) then
      begin
        Dominion.FlyToStar := TargetStar;
        Dominion.FlyDate := aGalaxy.Galaxy.CurrentTurn + 10;
        if (GetPlayer <> nil) and (GetPlayer.CountActiveArtefacts(Ord(t_ArtefactAnalyzer)) > 0) and (TargetStar.Status.CustomFaction = '') then
        begin
          Text := FormatText1(LocalizedText('Artefacts.ArtAnalyzer.AttackPirates'),
            '<color=255,240,100>', '<Star>', TargetStar.Name);
          if Text <> '' then AddOrUpdatePlayerBubble(0, aGalaxy.Galaxy.CurrentTurn, Text, '');
        end;
        Exit;
      end;
    end;
    Quarter := EligibleShips div 4;
    if Action = 1 then DispatchLimit := Quarter else DispatchLimit := EligibleShips - Quarter;
    ShipIndex := 0;
    Dispatched := 0;
    while (ShipIndex < SourceStar.Ships.Count) and (Dispatched <= DispatchLimit) and (DispatchLimit > 0) do
    begin
      Ship := TShip(SourceStar.Ships[ShipIndex]);
      Inc(ShipIndex);
      if not IsShipEligible then Continue;
      Ship.OrderJump(TargetStar, True);
      TPirate(Ship).RaidPressure := TPirate(Ship).RaidPressure + 1;
      Inc(Dispatched);
    end;
    if (Action = 4) and (Dispatched > 0) and (TargetStar.ControlFaction = sfCoalition) then
      if (GetPlayer <> nil) and (GetPlayer.CountActiveArtefacts(Ord(t_ArtefactAnalyzer)) > 0) and (TargetStar.Status.CustomFaction = '') then
      begin
        Text := FormatText1(LocalizedText('Artefacts.ArtAnalyzer.AttackPirates'),
          '<color=255,240,100>', '<Star>', TargetStar.Name);
        if Text <> '' then AddOrUpdatePlayerBubble(0, aGalaxy.Galaxy.CurrentTurn, Text, '');
      end;
  end;

begin
  if GetPlayer = nil then Exit;
  ControlPercent := aGalaxy.Galaxy.GetFactionControlPercent(Ord(sfPirates));
  BaseChance := Round(aGalaxy.Galaxy.ScaleDifficultyExponentially(aGalaxy.Galaxy.GetPirateAggressionLevel, 5, 2));
  ControlLimit := 15 + Round(aGalaxy.Galaxy.GetPirateAggressionLevel * 5 * 0.125);
  case aGalaxy.Galaxy.PirateWinType of
    1:
    begin
      BaseChance := BaseChance * 2;
      ControlLimit := ControlLimit * 2;
    end;
    2:
    begin
      BaseChance := Round(BaseChance * 0.75);
      ControlLimit := Round(ControlLimit * 1.5);
    end;
    3:
    begin
      BaseChance := 0;
      ControlLimit := 0;
    end;
    5:
    begin
      BaseChance := Round(BaseChance * 0.5);
      ControlLimit := Round(ControlLimit * 2);
    end;
  end;
  Chance := Round(RemapClamped(ControlPercent, 1, ControlLimit, BaseChance, 0));
  Chance := Round(Chance * RemapClamped(aGalaxy.Galaxy.WarDeltaWin[2], 0, 5, 1, 0.3));
  if Chance = 0 then Exit;
  MinimumFleet := 5;
  StarIndex := 0;
  while StarIndex < aGalaxy.Galaxy.Stars.Count do
  begin
    SourceStar := TStar(aGalaxy.Galaxy.Stars[StarIndex]);
    if SourceStar.Constellation.Id = 20 then NeighborLimit := 15 else NeighborLimit := 10;
    Inc(StarIndex);
    if (SourceStar.ControlFaction <> sfPirates) or (SourceStar.Status.CustomFaction <> '') or (SourceStar.Battle <> 0) then Continue;
    HasBlocker := False;
    OtherPirates := 0;
    for Attempts := 0 to SourceStar.Ships.Count - 1 do
    begin
      Ship := TShip(SourceStar.Ships[Attempts]);
      if Ship.CurrentStanding in [ssDominator, ssCoalitionMilitary, ssCoalitionActive] then
      begin
        HasBlocker := True;
        Break;
      end;
      if (Ship.CurrentStanding in [ssCoalitionPassive]) and (aGalaxy.Galaxy.CoalitionDefeatedTurn = 0) then Inc(OtherPirates);
    end;
    if HasBlocker then Continue;
    SourceStar.CountPirateForces(True, SourcePirateStrength, True, True);
    EligibleShips := CountEligibleShips;
    if (EligibleShips div 4 < OtherPirates) or (EligibleShips < MinimumFleet) then Continue;
    if NextRandomIntRange(1, 1000, RandomState) > Chance then Continue;
    SourceStar.CountForcesByOwnerGroups(SourceOppositionStrength, True, True, False, False);
    Action := 0;
    Attempts := NeighborLimit;
    NeighborIndex := NextRandomIntRange(1, NeighborLimit, RandomState);
    while (Attempts > 0) and (Action = 0) do
    begin
      TargetStar := TObject(SourceStar.StarDistances[NeighborIndex].Star) as TStar;
      NeighborIndex := IncrementWrapped(NeighborIndex, 1, NeighborLimit);
      Dec(Attempts);
      if (TargetStar.Constellation.Id = 20) or (TargetStar = SourceStar) or IsStarProtectedByScript(TargetStar) then Continue;
      if aGalaxy.Galaxy.CurrentTurn <= 300 then
      begin
        if GetPlayer.CurrentStar = TargetStar then Continue;
        if Sqr((1 - aGalaxy.Galaxy.CurrentTurn / 300) * 70 + 30) >
           PointDistanceSquared(TargetStar.Position, GetPlayer.CurrentStar.Position) then Continue;
      end;
      TargetPirates := TargetStar.CountPirateForces(False, TargetPirateStrength, True, True);
      TargetOpposition := TargetStar.CountForcesByOwnerGroups(TargetOppositionStrength, True, True, False, False);
      if (CalculatePirateAttackNeighborhoodFactor(SourceStar) > CalculatePirateAttackNeighborhoodFactor(TargetStar)) and
         (NextRandomUnitFloat(RandomState) < 0.5) then Continue;
      SelectAction;
      if ((Action = 4) or (Action = 3) or (Action = 2)) and
         (NextRandomIntRange(1, 60, RandomState) <= TargetStar.PlayerPresenceLevel) then Continue;
      if Action <> 0 then DispatchShips;
    end;
  end;
end;
{ @end $7764B8 }

{ @routine $776A94 TPlanet_TrySpawnPirateBaseRaid }
procedure TPlanet.TrySpawnPirateBaseRaid;
var
  i, j, Chance: Integer;
  Star, TargetStar: TStar;
  Ship, Base, TargetBase: TShip;
  PirateCount, CoalitionCount, CivilCount, DominatorCount: Integer;
  Score, BestScore: Single;
  SpawnPlanet: TPlanet;
  OldOwner: Byte;
  MessageText: WideString;

  // @nested $7769C0 CalculatePirateBaseRaidNeighborhoodThreshold
  function CalculatePirateBaseRaidNeighborhoodThreshold(Star: TStar): Single; // @addr 0x7769C0 @ida "float __usercall $name@<st0>(TStar *Star@<eax>, void *ParentFrame@<^0>);" @note "Nested in TrySpawnPirateBaseRaid; unused static link is caller-popped. Scores up to ten nearby stars and maps the score to 5..20."
  var
    Score, i: Integer;
  begin
    Score := 0;
    for i := 1 to Min(10, aGalaxy.Galaxy.Stars.Count - 1) do
      if Star.StarDistances[i].Star.Status.CustomFaction <> '' then Dec(Score)
      else
        case Star.StarDistances[i].Star.ControlFaction of
          sfCoalition: Inc(Score, 2);
          sfPirates: Dec(Score, 2);
          sfDominators: Dec(Score);
        end;
    Result := RemapClamped(Score, -20, 20, 5, 20);
  end;

begin
  if GetPlayer = nil then Exit;
  if aGalaxy.Galaxy.PirateWinType in [3, 5] then Exit;
  if aGalaxy.Galaxy.CurrentTurn mod (55 - 5 * System.Round(aGalaxy.Galaxy.GetPirateAggressionLevel * 0.125)) <> 0 then Exit;
  Chance := System.Round((aGalaxy.Galaxy.GetPirateAggressionLevel + 4) *
    RemapClamped(aGalaxy.Galaxy.GetCoalitionToPirateSystemRatio, 0.3, 3, 0.1, 1) *
    RemapClamped(aGalaxy.Galaxy.WarDeltaWin[2], 0, 5, 1, 0.3));
  if NextRandomIntRange(1, 100, RandomState) > Chance then Exit;
  TargetStar := nil;
  TargetBase := nil;
  BestScore := 0;
  for i := 0 to aGalaxy.Galaxy.Stars.Count - 1 do
  begin
    Star := aGalaxy.Galaxy.Stars[i];
    if (Star.ControlFaction <> sfCoalition) or (Star.Status.CustomFaction <> '') or
      (Star.Battle <> 0) or Star.NoComeKling or IsStarProtectedByScript(Star) then Continue;
    if aGalaxy.Galaxy.CurrentTurn <= 300 then
    begin
      if GetPlayer.CurrentStar = Star then Continue;
      if Sqr((1 - aGalaxy.Galaxy.CurrentTurn / 300) * 70 + 25) >
        PointDistanceSquared(Star.Position, GetPlayer.CurrentStar.Position) then Continue;
    end;
    PirateCount := 0;
    CoalitionCount := 0;
    CivilCount := 0;
    DominatorCount := 0;
    Base := nil;
    for j := 0 to Star.Ships.Count - 1 do
    begin
      Ship := Star.Ships[j];
      if Ship.CurrentStanding in [ssDominator, ssCustom] then Inc(DominatorCount)
      else if Ship.OwnerId = Byte(oiPirate) then Inc(PirateCount)
      else if Ship.TypeId in [stRanger, stTransport] then Inc(CivilCount)
      else if Ship.CurrentStanding in [ssCoalitionMilitary, ssCoalitionActive] then Inc(CoalitionCount);
      if (Ship.TypeId = Byte(rstPirateBase)) and Ship.InNormalSpace and (Ship.ScriptShip = nil) then Base := Ship;
    end;
    if (Base = nil) or (DominatorCount > 0) or (PirateCount > 0) then Continue;
    Score := NextRandomIntRange(10, 15, RandomState) *
      (CalculatePirateBaseRaidNeighborhoodThreshold(Star) / (CivilCount + 10 + CoalitionCount * 2));
    if (TargetStar = nil) or (Score > BestScore) then
    begin
      TargetStar := Star;
      BestScore := Score;
      TargetBase := Base;
    end;
  end;
  if TargetStar = nil then Exit;
  for i := 1 to NextRandomIntRange(6, 8, RandomState) do
  begin
    SpawnPlanet := TargetStar.SelectRandomInhabitedPlanet;
    OldOwner := SpawnPlanet.OwnerId;
    SpawnPlanet.OwnerId := Byte(oiPirate);
    Ship := TObject(SpawnPlanet.BuyWarrior(100)) as TShip;
    Ship.Position := TargetBase.Position;
    Ship.CurrentPlanet := nil;
    Ship.DockedTo := TargetBase;
    TPirate(Ship).RaidPressure := 1;
    TNormalShip(Ship).TrainSkillsAutomatically;
    SpawnPlanet.OwnerId := OldOwner;
  end;
  if (GetPlayer <> nil) and (GetPlayer.CountActiveArtefacts(Ord(t_ArtefactAnalyzer)) > 0) then
  begin
    MessageText := FormatText1(LocalizedText('Artefacts.ArtAnalyzer.AttackPirates'), '<color=255,240,100>', '<Star>', TargetStar.Name);
    if MessageText <> '' then AddOrUpdatePlayerBubble(0, aGalaxy.Galaxy.CurrentTurn, MessageText, '');
  end;
end;
{ @end $776A94 }

{ @routine $77701C TPlanet_InitializeFilmState }
procedure TPlanet.InitializeFilmState(StepIndex: Integer; RecordFilm: Boolean);
var
  Satellite: TSputnik;
  Index, Reserved, Count, Icon, Stage: Integer;
begin
  Stage := 0;
  Reserved := 4;
  try
    LastFilmPosition := TruncatePointF(GetPosition);
    Stage := 1;
    Stage := 2;
    if RecordFilm then
    begin
      Stage := 3;
      FilmObject := PrimaryFilm.AddObject(Id, Graphic);
      Stage := 4;
      PrimaryFilm.SetObjectPosition(StepIndex, FilmObject, GetPosition);
      if CustomFaction = '' then Icon := OwnerId
      else
      begin
        Icon := GetCustomFactionPlanetIconNumber(CustomFaction);
        if Icon < 0 then Icon := OwnerId
        else Icon := Icon + 1 + 7;
      end;
      PrimaryFilm.SetPlanetState(StepIndex, FilmObject, Graphic.RotationTimerInterval,
        Graphic.SurfaceMapStep, Round(OrbitalVelocity * 1000), Graphic.RingKind, Icon);
      Stage := 5;
      PrimaryFilm.AttachObject(StepIndex, FilmObject);
      Stage := 6;
      Count := Satellites.Count;
      for Index := 0 to Count - 1 do
      begin
        Stage := 7;
        Satellite := TSputnik(Satellites[Index]);
        Stage := 8;
        Satellite.FilmObject := PrimaryFilm.AddObject(Satellite.Id, Satellite.Graphic);
        Stage := 9;
        PrimaryFilm.SetObjectOrbitCenter(StepIndex, Satellite.FilmObject, GetPosition);
        Stage := 10;
        PrimaryFilm.SetObjectStateBuffer(StepIndex, Satellite.FilmObject, Satellite.Graphic.BuildStateBuffer);
        Stage := 11;
        PrimaryFilm.AttachObject(StepIndex, Satellite.FilmObject);
      end;
    end;
  except
    on E: Exception do
    begin
      AppendLogLineThreadSafe(E.ClassName + ' ' + E.Message);
      raise Exception.Create('Error in procedure TPlanet.StepDayStart, label = ' + IntToStr(Stage));
    end;
  end;
end;
{ @end $77701C }

{ @routine $7773E4 TPlanet_AdvanceOrbitStep }
procedure TPlanet.AdvanceOrbitStep(StepIndex: Integer; RecordFilm: Boolean);
var
  Point: TPoint;
  Satellite: TSputnik;
  Index, Count: Integer;
begin
  Orbit.AngleDegrees := CurrentStar.MovementStepScale * OrbitalVelocity + Orbit.AngleDegrees;
  if RecordFilm then
  begin
    Point := TruncatePointF(GetPosition);
    if (LastFilmPosition.X <> Point.X) or (LastFilmPosition.Y <> Point.Y) then
    begin
      PrimaryFilm.SetObjectPosition(StepIndex, FilmObject, PointToPointF(Point));
      LastFilmPosition := Point;
      Count := Satellites.Count;
      for Index := 0 to Count - 1 do
      begin
        Satellite := TSputnik(Satellites[Index]);
        PrimaryFilm.SetObjectOrbitCenter(StepIndex, Satellite.FilmObject, PointToPointF(Point));
      end;
    end;
  end;
end;
{ @end $7773E4 }

{ @routine $7774F4 TPlanet_PredictPosition }
function TPlanet.PredictPosition(StepsAhead: Integer): TPointF;
var Polar: TPolarPoint;
begin
  Polar.Radius := Orbit.Radius;
  Polar.AngleDegrees := CurrentStar.MovementStepScale * OrbitalVelocity * StepsAhead + Orbit.AngleDegrees;
  Result := PolarToPoint(Polar);
end;
{ @end $7774F4 }

{ @routine $777544 TPlanet_RequestDialog }
function TPlanet.RequestDialog: Boolean;
begin
  if ExitScreenLoop or not GetPlayer.InNormalSpace then
  begin
    Result := False;
    Exit;
  end;
  TalkShip := nil;
  TalkPlanet := Self;
  TalkScripted := True;
  ResetEvent(TalkCompletedEvent);
  SetEvent(TalkRequestEvent);
  if WaitForSingleObject(TalkCompletedEvent, INFINITE) <> WAIT_OBJECT_0 then
  begin
    Result := False;
    ResetEvent(TalkRequestEvent);
  end
  else
  begin
    SysUtils.Sleep(10);
    Result := True;
  end;
end;
{ @end $777544 }

{ @routine $7775D8 TPlanet_UpdateOwnerFlags }
procedure TPlanet.UpdateOwnerFlags;
begin
  IsCoalitionOwned := OwnerId in TOwnerMask(aConst.PlanetOwnerMasks.Coalition);
end;
{ @end $7775D8 }

{ @routine $777604 TPlanet_UpdateMarketState }
procedure TPlanet.UpdateMarketState;
{ The entire procedure is reconstructed Pascal, without assembler or byte patches.
  Local order, Single intermediates, inlined Math overloads, set construction,
  case ranges and expression grouping reproduce the native instruction stream. }
var
  ItemType: Byte;
  TargetPrice, PriceStep, EconomyFactor: Single;
  TargetStock, StockStep, StoredUnits: Integer;
begin
  if GetPlayer = nil then Exit;
  if ShopUpdateMode in [1, 2] then Exit;
  for ItemType := 0 to 7 do
  begin
    if GoodsScarcityTicks[ItemType] > 0 then
      ForceGoodsScarcity(False, [ItemType]);
    if GoodsSurplusTicks[ItemType] > 0 then
      ForceGoodsSurplus(False, [ItemType]);
    StoredUnits := GetPlayer.CountStoredItemUnits(Self, ItemType);
    if (GetPlayer.CurrentPlanet = Self) and (GetPlayer.ConsecutiveDockedDays > 1) then
      Inc(StoredUnits, GetPlayer.CargoGoods[ItemType].Count);
    EconomyFactor := aConst.GoodsMarket[ItemType].EconomyFactors[Ord(Economy)];
    if OwnerId in TOwnerMask(aConst.PlanetOwnerMasks.PirateClan) then
      EconomyFactor := EconomyFactor * aConst.GoodsMarket[ItemType].PirateEconomyFactor;
    TargetStock := System.Round(aConst.GoodsMarket[ItemType].BaseStock *
      aConst.PlanetRaceMarket[RaceId].GoodsFactors[ItemType].StockFactor *
      aConst.PlanetGovernmentMarket[Ord(Government)].GoodsFactors[ItemType].StockFactor *
      EconomyFactor * RemapClamped(Radius, 60, 100, 0.5, 1.5));
    TargetPrice := aConst.GoodsMarket[ItemType].AveragePrice *
      aConst.PlanetRaceMarket[RaceId].GoodsFactors[ItemType].PriceFactor *
      aConst.PlanetGovernmentMarket[Ord(Government)].GoodsFactors[ItemType].PriceFactor / EconomyFactor;
    if Goods[ItemType].Count + StoredUnits < TargetStock then
      TargetPrice := TargetPrice / RemapClamped(Goods[ItemType].Count + StoredUnits, TargetStock * 0.1, TargetStock, 0.8, 1)
    else
      TargetPrice := TargetPrice / RemapClamped(Goods[ItemType].Count + StoredUnits, TargetStock, TargetStock * 3, 1, 1.2);
    if aConst.GoodsMarket[ItemType].MinPrice < TargetPrice then
      TargetPrice := Min(TargetPrice, aConst.GoodsMarket[ItemType].MaxPrice + 1)
    else
      TargetPrice := Max(TargetPrice, aConst.GoodsMarket[ItemType].MinPrice - 1);
    if Goods[ItemType].PriceState - TargetPrice >= 0 then
      PriceStep := TargetPrice * NextRandomFloatRange(0.005, 0.008, RandomState)
    else
      PriceStep := -TargetPrice * NextRandomFloatRange(0.005, 0.008, RandomState);
    case NextRandomIntRange(1, 100, RandomState) of
      1..70: Goods[ItemType].PriceState := Goods[ItemType].PriceState - PriceStep;
      71..90: ;
    else Goods[ItemType].PriceState := Goods[ItemType].PriceState + PriceStep;
    end;
    if aConst.GoodsMarket[ItemType].MinPrice div 2 > Goods[ItemType].PriceState then
      Goods[ItemType].PriceState := aConst.GoodsMarket[ItemType].MinPrice div 2
    else if aConst.GoodsMarket[ItemType].MaxPrice * 2 < Goods[ItemType].PriceState then
      Goods[ItemType].PriceState := aConst.GoodsMarket[ItemType].MaxPrice * 2;
    Goods[ItemType].PurchasePrice := Max(2, System.Round(Goods[ItemType].PriceState));
    Goods[ItemType].BaseSalePrice := Max(Goods[ItemType].PurchasePrice div 2 + 1,
      System.Round(Goods[ItemType].PriceState * RemapClamped(Goods[ItemType].Count + StoredUnits, TargetStock, TargetStock * 2.2, 0.99, 0.5) - 1));
    if Goods[ItemType].Count + StoredUnits - TargetStock >= 0 then
      StockStep := System.Round(TargetStock * NextRandomFloatRange(0.0025, 0.005, RandomState) + NextRandomUnitFloat(RandomState))
    else
      StockStep := System.Round(-TargetStock * NextRandomFloatRange(0.0025, 0.005, RandomState) - NextRandomUnitFloat(RandomState));
    case NextRandomIntRange(1, 100, RandomState) of
      1..20: Dec(Goods[ItemType].Count, StockStep);
      21..95: ;
    else Inc(Goods[ItemType].Count, StockStep);
    end;
    if Goods[ItemType].Count < 0 then Goods[ItemType].Count := 0;
  end;
end;
{ @end $777604 }

{ @routine $777D6C TPlanet_TriggerGovernmentRevolution }
procedure TPlanet.TriggerGovernmentRevolution;
var
  NewGovernment, Candidate: TPlanetGovernment;
  i, Attempts, Roll: Integer;
  Ranger: TRanger;
  ItemType: Byte;
  GoodsMask: TItemTypeMask;
  NewsType: Byte;
begin
  NewGovernment := Government;
  Attempts := 0;
  NewsType := 1;
  repeat
    Roll := NextRandomIntRange(0, 100, RandomState);
    for Candidate := pgDemocracy downto pgAnarchy do
      if aConst.PlanetRaceMarket[RaceId].GovernmentRollThresholds[Ord(Candidate)] <= Roll then
      begin
        NewGovernment := Candidate;
        case NewGovernment of
          pgAnarchy: NewsType := 1;
          pgDictatorship: NewsType := 2;
          pgMonarchy: NewsType := 3;
          pgRepublic: NewsType := 4;
          pgDemocracy: NewsType := 5;
        end;
        Break;
      end;
    Inc(Attempts);
    if Attempts > 100 then
      if Government <> pgAnarchy then
      begin
        NewGovernment := pgAnarchy;
        NewsType := 1;
      end
      else
      begin
        NewGovernment := pgDemocracy;
        NewsType := 5;
      end;
    // The native news-duplication test has an empty body.
    if CurrentStar.IsConstellationVisible and
      (aGalaxy.Galaxy.CountPlanetNewsByType(NewsType) > 0) and (Attempts < 200) then ;
  until Government <> NewGovernment;
  Government := NewGovernment;
  for i := 0 to aGalaxy.Galaxy.Rangers.Count - 1 do
  begin
    Ranger := TRanger(aGalaxy.Galaxy.Rangers[i]);
    if not Ranger.ExcludedFromRating then
      ChangeRelationToRanger(Ranger, aConst.PlanetGovernmentMarket[Ord(Government)].RevolutionRelationDelta[
        Ord(Ranger.GetDominantCareer)]);
  end;
  if CurrentStar.IsConstellationVisible and (aGalaxy.Galaxy.CoalitionDefeatedTurn = 0) then
    aGalaxy.Galaxy.AddPlanetNews(1, FormatText2(
      PickLocalizedTextVariant('GalaxyNews.Planet.Revolution.' + SysUtils.IntToStr(Ord(Government)),
        (aGalaxy.Galaxy.CurrentTurn div 10) * Integer(GenerationSeed)),
      '<color=255,240,100>', '<Star>', CurrentStar.Name, '<Planet>', Name));
  // The goods event uses Candidate even when the attempt limit changes NewGovernment.
  case Candidate of
    pgAnarchy: ForceGoodsScarcity(True, [0, 1, 2, 6]);
    pgDictatorship: ForceGoodsScarcity(True, [0, 1, 6]);
    pgMonarchy:
      begin
        GoodsMask := [0];
        for ItemType := 1 to 7 do
          if aConst.GoodsMarket[ItemType].AveragePrice > Goods[ItemType].PriceState then
            Include(GoodsMask, ItemType);
        ForceGoodsSurplus(True, GoodsMask);
      end;
    pgRepublic:
      begin
        ForceGoodsScarcity(True, [4]);
        ForceGoodsSurplus(True, [2, 6]);
      end;
    pgDemocracy:
      begin
        ForceGoodsScarcity(True, [3, 4]);
        ForceGoodsSurplus(True, [2, 6]);
      end;
  end;
end;
{ @end $777D6C }

{ @routine $7781C4 TPlanet_TryTriggerEconomicEvent }
procedure TPlanet.TryTriggerEconomicEvent;
begin
  if IsMainPiratePlanet then Exit;
  if NoRandomEvents then Exit;
  if CurrentStar.IsConstellationVisible and (aGalaxy.Galaxy.PlanetNews.Count >= MaxPlanetNews) then Exit;
  if CurrentStar.ShipTypeCounts[stKling] > 0 then Exit;
  if (aGalaxy.Galaxy.CurrentTurn + Integer(GenerationSeed)) mod 30 <> 0 then Exit;
  if CurrentStar.DaysSincePlayerVisit < 30 then Exit;
  if SeededRandomFloatRange(aGalaxy.Galaxy.CurrentTurn * Integer(GenerationSeed) * 1017, 0, 1) <
    aConst.PlanetRaceMarket[RaceId].RevolutionChance then
    TriggerGovernmentRevolution
  else if (SeededRandomIntRange(0, 100,
    aGalaxy.Galaxy.CurrentTurn * Integer(GenerationSeed) * 1117) < EconomicEventChance) and
    (not CurrentStar.IsConstellationVisible or (aGalaxy.Galaxy.CountPlanetNewsByType(6) = 0)) and
    (Economy in [peMixed, peIndustrial]) then
  begin
    ForceGoodsScarcity(True, [2]);
    ForceGoodsSurplus(True, [4]);
    if CurrentStar.IsConstellationVisible and (aGalaxy.Galaxy.CoalitionDefeatedTurn = 0) then
      aGalaxy.Galaxy.AddPlanetNews(6, FormatText2(
        PickLocalizedTextVariant('GalaxyNews.Planet.MineralDeposit',
          (aGalaxy.Galaxy.CurrentTurn div 10) * Integer(GenerationSeed)),
        '<color=255,240,100>', '<Star>', CurrentStar.Name, '<Planet>', Name));
  end
  else if (SeededRandomIntRange(0, 100,
    aGalaxy.Galaxy.CurrentTurn * Integer(GenerationSeed) * 1127) < EconomicEventChance) and
    (not CurrentStar.IsConstellationVisible or (aGalaxy.Galaxy.CountPlanetNewsByType(7) = 0)) and
    (Economy in [peIndustrial]) then
  begin
    ForceGoodsScarcity(True, [4]);
    if CurrentStar.IsConstellationVisible and (aGalaxy.Galaxy.CoalitionDefeatedTurn = 0) then
      aGalaxy.Galaxy.AddPlanetNews(7, FormatText2(
        PickLocalizedTextVariant('GalaxyNews.Planet.NeedMineral',
          (aGalaxy.Galaxy.CurrentTurn div 10) * Integer(GenerationSeed)),
        '<color=255,240,100>', '<Star>', CurrentStar.Name, '<Planet>', Name));
  end
  else if (SeededRandomIntRange(0, 100,
    aGalaxy.Galaxy.CurrentTurn * Integer(GenerationSeed) * 1217) < EconomicEventChance) and
    (not CurrentStar.IsConstellationVisible or (aGalaxy.Galaxy.CountPlanetNewsByType(8) = 0)) and
    (Economy in [peMixed, peIndustrial]) and
    (RaceToOwner(RaceId) in [Ord(oiMaloc), Ord(oiHuman), Ord(oiFeyan)]) then
  begin
    ForceGoodsScarcity(True, [2]);
    ForceGoodsSurplus(True, [6]);
    if CurrentStar.IsConstellationVisible and (aGalaxy.Galaxy.CoalitionDefeatedTurn = 0) then
      aGalaxy.Galaxy.AddPlanetNews(8, FormatText2(
        PickLocalizedTextVariant('GalaxyNews.Planet.ManyArms',
          (aGalaxy.Galaxy.CurrentTurn div 10) * Integer(GenerationSeed)),
        '<color=255,240,100>', '<Star>', CurrentStar.Name, '<Planet>', Name));
  end
  else if (SeededRandomIntRange(0, 100,
    aGalaxy.Galaxy.CurrentTurn * Integer(GenerationSeed) * 1227) < EconomicEventChance) and
    (not CurrentStar.IsConstellationVisible or (aGalaxy.Galaxy.CountPlanetNewsByType(9) = 0)) and
    (Economy in [peMixed]) and
    (RaceToOwner(RaceId) in [Ord(oiMaloc)..Ord(oiHuman)]) then
  begin
    ForceGoodsScarcity(True, [6]);
    if CurrentStar.IsConstellationVisible and (aGalaxy.Galaxy.CoalitionDefeatedTurn = 0) then
      aGalaxy.Galaxy.AddPlanetNews(9, FormatText2(
        PickLocalizedTextVariant('GalaxyNews.Planet.NeedArms',
          (aGalaxy.Galaxy.CurrentTurn div 10) * Integer(GenerationSeed)),
        '<color=255,240,100>', '<Star>', CurrentStar.Name, '<Planet>', Name));
  end
  else if (SeededRandomIntRange(0, 100,
    aGalaxy.Galaxy.CurrentTurn * Integer(GenerationSeed) * 1237) < EconomicEventChance) and
    (not CurrentStar.IsConstellationVisible or (aGalaxy.Galaxy.CountPlanetNewsByType(9) = 0)) and
    (Economy in [peMixed]) and
    (RaceToOwner(RaceId) in [Ord(oiMaloc)..Ord(oiFeyan)]) and
    (Government in [pgDemocracy]) then
  begin
    ForceGoodsScarcity(True, [6]);
    if CurrentStar.IsConstellationVisible and (aGalaxy.Galaxy.CoalitionDefeatedTurn = 0) then
      aGalaxy.Galaxy.AddPlanetNews(9, FormatText2(
        PickLocalizedTextVariant('GalaxyNews.Planet.NeedArmsForRevolution',
          (aGalaxy.Galaxy.CurrentTurn div 10) * Integer(GenerationSeed)),
        '<color=255,240,100>', '<Star>', CurrentStar.Name, '<Planet>', Name));
  end
  else if (SeededRandomIntRange(0, 100,
    aGalaxy.Galaxy.CurrentTurn * Integer(GenerationSeed) * 1317) < EconomicEventChance) and
    (not CurrentStar.IsConstellationVisible or (aGalaxy.Galaxy.CountPlanetNewsByType(10) = 0)) and
    (Economy in [peMixed, peIndustrial]) and
    (RaceToOwner(RaceId) in [Ord(oiHuman)..Ord(oiGaal)]) then
  begin
    ForceGoodsSurplus(True, [2, 6]);
    if CurrentStar.IsConstellationVisible and (aGalaxy.Galaxy.CoalitionDefeatedTurn = 0) then
      aGalaxy.Galaxy.AddPlanetNews(10, FormatText2(
        PickLocalizedTextVariant('GalaxyNews.Planet.ManyTechnics',
          (aGalaxy.Galaxy.CurrentTurn div 10) * Integer(GenerationSeed)),
        '<color=255,240,100>', '<Star>', CurrentStar.Name, '<Planet>', Name));
  end
  else if (SeededRandomIntRange(0, 100,
    aGalaxy.Galaxy.CurrentTurn * Integer(GenerationSeed) * 71417) < EconomicEventChance) and
    (not CurrentStar.IsConstellationVisible or (aGalaxy.Galaxy.CountPlanetNewsByType(11) = 0)) and
    (Economy in [peAgricultural, peMixed]) then
  begin
    ForceGoodsSurplus(True, [0]);
    if CurrentStar.IsConstellationVisible and (aGalaxy.Galaxy.CoalitionDefeatedTurn = 0) then
      aGalaxy.Galaxy.AddPlanetNews(11, FormatText2(
        PickLocalizedTextVariant('GalaxyNews.Planet.ManyFood',
          (aGalaxy.Galaxy.CurrentTurn div 10) * Integer(GenerationSeed)),
        '<color=255,240,100>', '<Star>', CurrentStar.Name, '<Planet>', Name));
  end
  else if (SeededRandomIntRange(0, 100,
    aGalaxy.Galaxy.CurrentTurn * Integer(GenerationSeed) * 31427) < EconomicEventChance) and
    (not CurrentStar.IsConstellationVisible or (aGalaxy.Galaxy.CountPlanetNewsByType(11) = 0)) and
    (Economy in [peAgricultural]) then
  begin
    ForceGoodsSurplus(True, [0]);
    ForceGoodsScarcity(True, [2]);
    if CurrentStar.IsConstellationVisible and (aGalaxy.Galaxy.CoalitionDefeatedTurn = 0) then
      aGalaxy.Galaxy.AddPlanetNews(11, FormatText2(
        PickLocalizedTextVariant('GalaxyNews.Planet.ManyFoodNeedTechnics',
          (aGalaxy.Galaxy.CurrentTurn div 10) * Integer(GenerationSeed)),
        '<color=255,240,100>', '<Star>', CurrentStar.Name, '<Planet>', Name));
  end
  else if (SeededRandomIntRange(0, 100,
    aGalaxy.Galaxy.CurrentTurn * Integer(GenerationSeed) * 21437) < EconomicEventChance) and
    (not CurrentStar.IsConstellationVisible or (aGalaxy.Galaxy.CountPlanetNewsByType(12) = 0)) and
    (Economy in [peAgricultural, peMixed, peIndustrial]) and
    (RaceToOwner(RaceId) in [Ord(oiMaloc)..Ord(oiFeyan)]) then
  begin
    ForceGoodsScarcity(True, [0, 1, 7]);
    if CurrentStar.IsConstellationVisible and (aGalaxy.Galaxy.CoalitionDefeatedTurn = 0) then
      aGalaxy.Galaxy.AddPlanetNews(12, FormatText2(
        PickLocalizedTextVariant('GalaxyNews.Planet.NeedFood',
          (aGalaxy.Galaxy.CurrentTurn div 10) * Integer(GenerationSeed)),
        '<color=255,240,100>', '<Star>', CurrentStar.Name, '<Planet>', Name));
  end
  else if (SeededRandomIntRange(0, 100,
    aGalaxy.Galaxy.CurrentTurn * Integer(GenerationSeed) * 1517) < EconomicEventChance) and
    (not CurrentStar.IsConstellationVisible or (aGalaxy.Galaxy.CountPlanetNewsByType(13) = 0)) and
    (Economy in [peMixed]) and
    (RaceToOwner(RaceId) in [Ord(oiHuman)..Ord(oiGaal)]) then
  begin
    ForceGoodsSurplus(True, [1]);
    if CurrentStar.IsConstellationVisible and (aGalaxy.Galaxy.CoalitionDefeatedTurn = 0) then
      aGalaxy.Galaxy.AddPlanetNews(13, FormatText2(
        PickLocalizedTextVariant('GalaxyNews.Planet.ManyMedicine',
          (aGalaxy.Galaxy.CurrentTurn div 10) * Integer(GenerationSeed)),
        '<color=255,240,100>', '<Star>', CurrentStar.Name, '<Planet>', Name));
  end
  else if (SeededRandomIntRange(0, 100,
    aGalaxy.Galaxy.CurrentTurn * Integer(GenerationSeed) * 1617) < EconomicEventChance) and
    (not CurrentStar.IsConstellationVisible or (aGalaxy.Galaxy.CountPlanetNewsByType(14) = 0)) and
    (Economy in [peAgricultural, peMixed, peIndustrial]) and
    (RaceToOwner(RaceId) in [Ord(oiPeleng)..Ord(oiGaal)]) then
  begin
    ForceGoodsSurplus(True, [3]);
    if CurrentStar.IsConstellationVisible and (aGalaxy.Galaxy.CoalitionDefeatedTurn = 0) then
      aGalaxy.Galaxy.AddPlanetNews(14, FormatText2(
        PickLocalizedTextVariant('GalaxyNews.Planet.ManyLuxury',
          (aGalaxy.Galaxy.CurrentTurn div 10) * Integer(GenerationSeed)),
        '<color=255,240,100>', '<Star>', CurrentStar.Name, '<Planet>', Name));
  end
  else if (SeededRandomIntRange(0, 100,
    aGalaxy.Galaxy.CurrentTurn * Integer(GenerationSeed) * 1717) < EconomicEventChance) and
    (not CurrentStar.IsConstellationVisible or (aGalaxy.Galaxy.CountPlanetNewsByType(15) = 0)) and
    (Economy in [peAgricultural, peMixed]) and
    (RaceToOwner(RaceId) in [Ord(oiHuman)..Ord(oiGaal)]) then
  begin
    ForceGoodsScarcity(True, [3]);
    if CurrentStar.IsConstellationVisible and (aGalaxy.Galaxy.CoalitionDefeatedTurn = 0) then
      aGalaxy.Galaxy.AddPlanetNews(15, FormatText2(
        PickLocalizedTextVariant('GalaxyNews.Planet.NeedLuxury',
          (aGalaxy.Galaxy.CurrentTurn div 10) * Integer(GenerationSeed)),
        '<color=255,240,100>', '<Star>', CurrentStar.Name, '<Planet>', Name));
  end
  else if (SeededRandomIntRange(0, 100,
    aGalaxy.Galaxy.CurrentTurn * Integer(GenerationSeed) * 1817) < EconomicEventChance) and
    (not CurrentStar.IsConstellationVisible or (aGalaxy.Galaxy.CountPlanetNewsByType(16) = 0)) and
    (Economy in [peAgricultural, peMixed]) and
    (RaceToOwner(RaceId) in [Ord(oiPeleng)..Ord(oiHuman)]) then
  begin
    ForceGoodsSurplus(True, [5]);
    if CurrentStar.IsConstellationVisible and (aGalaxy.Galaxy.CoalitionDefeatedTurn = 0) then
      aGalaxy.Galaxy.AddPlanetNews(16, FormatText2(
        PickLocalizedTextVariant('GalaxyNews.Planet.ManyAlcohol',
          (aGalaxy.Galaxy.CurrentTurn div 10) * Integer(GenerationSeed)),
        '<color=255,240,100>', '<Star>', CurrentStar.Name, '<Planet>', Name));
  end
  else if (SeededRandomIntRange(0, 100,
    aGalaxy.Galaxy.CurrentTurn * Integer(GenerationSeed) * 1917) < EconomicEventChance) and
    (not CurrentStar.IsConstellationVisible or (aGalaxy.Galaxy.CountPlanetNewsByType(17) = 0)) and
    (Economy in [peMixed, peIndustrial]) and
    (RaceToOwner(RaceId) in [Ord(oiHuman),Ord(oiGaal)]) then
  begin
    ForceGoodsScarcity(True, [5]);
    if CurrentStar.IsConstellationVisible and (aGalaxy.Galaxy.CoalitionDefeatedTurn = 0) then
      aGalaxy.Galaxy.AddPlanetNews(17, FormatText2(
        PickLocalizedTextVariant('GalaxyNews.Planet.NeedAlcohol',
          (aGalaxy.Galaxy.CurrentTurn div 10) * Integer(GenerationSeed)),
        '<color=255,240,100>', '<Star>', CurrentStar.Name, '<Planet>', Name));
  end;
end;
{ @end $7781C4 }

{ @routine $779668 TPlanet_HandleAsteroidImpact }
procedure TPlanet.HandleAsteroidImpact(Asteroid: Pointer);
begin

end;
{ @end $779668 }

{ @routine $779678 TPlanet_CollectScriptDialogChoices }
procedure TPlanet.CollectScriptDialogChoices(Choices: TStringsEC);
var
  i, j, k: Integer;
  Script: TScript;
  Star: TScriptStar;
begin
  Choices.Clear;
  for i := 0 to aGalaxy.Galaxy.Scripts.Count - 1 do
  begin
    Script := aGalaxy.Galaxy.Scripts[i];
    for j := 0 to Script.Stars.Count - 1 do
    begin
      Star := Script.Stars[j];
      for k := 0 to High(Star.Planets) do
        if (Star.Planets[k].Planet = Self) and (Star.Planets[k].DefinitionText <> '') then
        begin
          Choices.Add(Star.Planets[k].DefinitionText);
          Choices.SetDataAt(Choices.GetCount - 1, Script);
        end;
    end;
  end;
end;
{ @end $779678 }

{ @routine $779790 TPlanet_GetSurfaceAnimationMask }
function TPlanet.GetSurfaceAnimationMask: Integer;
var
  Index, ConditionIndex, Family: Integer;
  GoodsIndex, Good, SelectedGood: Byte;
  Owners: TOwnerMask;
  Eligible: Boolean;
  Definition: PPlanetAdvertDefinition;
begin
  Result := -1;
  if not (OwnerId in TOwnerMask(aConst.PlanetOwnerMasks.Coalition)) then Exit;
  if Graphic.RingKind = 1 then Family := 0
  else if Graphic.RingKind = 4 then Family := 1
  else if Graphic.RingKind = 5 then Family := 2
  else Exit;
  SelectedGood := 42;
  ConditionIndex := 0;
  for GoodsIndex := 0 to 7 do
    if aConst.GoodsLegalOnPlanet[GoodsIndex, RaceId, Ord(Government)] then
      if Goods[GoodsIndex].Count >= aConst.GoodsMarket[GoodsIndex].BaseStock div 2 then
      begin
        Index := Goods[GoodsIndex].PurchasePrice -
          (aConst.GoodsMarket[GoodsIndex].MinPrice + aConst.GoodsMarket[GoodsIndex].AveragePrice) div 2;
        if (Index < 0) and (Index < ConditionIndex) then
        begin
          ConditionIndex := Index;
          SelectedGood := GoodsIndex;
        end;
      end;
  Definition := @PlanetAdvertDefinitions[Family];
  Result := 0;
  for Index := 0 to High(Definition^.Lists) do
  begin
    Eligible := True;
    for ConditionIndex := 0 to High(Definition^.Lists[Index].Indices) do
    begin
      repeat
        case Definition^.Adverts[Definition^.Lists[Index].Indices[ConditionIndex]].War of
          -1: if CurrentStar.Battle <> 0 then
              begin
                Eligible := False;
                Break;
              end;
           1: if CurrentStar.Battle = 0 then
              begin
                Eligible := False;
                Break;
              end;
        end;
        Good := Definition^.Adverts[Definition^.Lists[Index].Indices[ConditionIndex]].Goods;
        if (Good in [Ord(t_Food)..Ord(t_Narcotics)]) and (Good <> SelectedGood) then Eligible := False
        else
        begin
          Owners := Definition^.Adverts[Definition^.Lists[Index].Indices[ConditionIndex]].Owner;
          if (Owners <> []) and not (OwnerId in Owners) then Eligible := False
          else Result := Result or (1 shl Index);
        end;
      until True;
      // Native sets the bit as each condition succeeds; a later failure does
      // not clear an already set bit for the same list.
      if not Eligible then Break;
    end;
  end;
  if Result <= 0 then Result := -1
  else Result := Result or (Family shl 24);
end;
{ @end $779790 }

{ @routine $779A68 TPlanet_GetGovernmentPortraitGraph }
function TPlanet.GetGovernmentPortraitGraph: WideString;
var
  Index, Count, FaceCount: Integer;
  Block: TBlockParEC;
  Faces: array[0..50] of Integer;
begin
  FaceCount := 0;
  Block := GameDataConfig.GetBlockByPath('StyleFace' + aConst.OwnerInfo[OwnerId].InternalName);
  Count := Block.GetParamCount;
  for Index := 0 to Count - 1 do
    if FindTextOffsetW(Block.GetParamValue(Index), 'L') >= 0 then
    begin
      Faces[FaceCount] := ExtractDigitsToIntW(Block.GetParamName(Index));
      if (GetPlayer = nil) or (GetPlayer.PortraitFaceId <> Faces[FaceCount]) then Inc(FaceCount);
    end;
  // Native selection deliberately excludes the last candidate and assumes at least two.
  Index := Faces[Integer(GenerationSeed) mod (FaceCount - 1)];
  Result := 'Bm.Captain.' + GiResourceSuffix + aConst.OwnerInfo[OwnerId].InternalName + WideString(IntToStr(Index));
end;
{ @end $779A68 }

{ @routine $779C68 TPlanet_GetFullName }
function TPlanet.GetFullName(Separator: WideString): WideString;
begin
  if IsMainPiratePlanet then Result := Name
  else Result := LocalizedText('Planet.Name') + Separator + Name;
end;
{ @end $779C68 }

{ @routine $779D1C TPlanet_GetPosition }
function TPlanet.GetPosition: TPointF;
begin
  Result := PolarToPoint(Orbit);
end;
{ @end $779D1C }

{ @routine $779D3C TPlanet_GetInfoText }
function TPlanet.GetInfoText(ForMap: Boolean): WideString;
var Text: WideString;
begin
  if IsMainPiratePlanet then
  begin
    if OwnerId = Byte(oiPirate) then Text := LocalizedText('Planet.MainPiratePlanet.Info.TextAboutPlanet')
    else Text := LocalizedText('Planet.MainPiratePlanet.Info.TextAboutPlanetAlt');
  end
  else if (CustomFaction <> '') and (OwnerId <> Byte(oiUninhabited)) then
    Text := LocalizedText('Planet.' + CustomFaction + '.Info.TextAboutPlanet')
  else if (CurrentStar.Status.CustomFaction <> '') and (OwnerId <> Byte(oiUninhabited)) then
    Text := LocalizedText('Planet.' + CurrentStar.Status.CustomFaction + '.Info.TextAboutPlanet')
  else
    case OwnerId of
      Ord(oiMaloc)..Ord(oiGaal), Ord(oiPirate): Text := LocalizedText('Planet.Civil.Info.TextAboutPlanet');
      Ord(oiDominator): Text := LocalizedText('Planet.Kling.Info.TextAboutPlanet');
      Ord(oiUninhabited): Text := LocalizedText('Planet.NotCivil.Info.TextAboutPlanet');
    end;
  if GetPlayer <> nil then
    if (GetPlayer.CountActiveArtefacts(Ord(t_ArtefactAnalyzer)) > 0) and (OwnerId = Byte(oiUninhabited)) and not ForMap then
      Text := Text + #13#10 + BuildNonCivilTreasureHintText;
  if ForMap and (OwnerId = Byte(oiPirate)) and (Galaxy.CoalitionDefeatedTurn = 0) then
    Text := Text + #13#10 + '<color=255,0,0>' + LocalizedText('Planet.Civil.Info.TextPlanetControlledByPirates') + '</color>';
  if WaterTiles - WaterExplored > 0 then ReplaceTextToken(Text, '<Water>', WideString(IntToStr(WaterTiles - WaterExplored)), '<color=255,240,100>')
  else ReplaceTextToken(Text, '<Water>', '-', '');
  if LandTiles - LandExplored > 0 then ReplaceTextToken(Text, '<Land>', WideString(IntToStr(LandTiles - LandExplored)), '<color=255,240,100>')
  else ReplaceTextToken(Text, '<Land>', '-', '');
  if HillTiles - HillExplored > 0 then ReplaceTextToken(Text, '<Hill>', WideString(IntToStr(HillTiles - HillExplored)), '<color=255,240,100>')
  else ReplaceTextToken(Text, '<Hill>', '-', '');
  ReplaceTextToken(Text, '<Planet>', Name, '<color=255,240,100>');
  ReplaceTextToken(Text, '<Star>', CurrentStar.Name, '<color=255,240,100>');
  if IsMainPiratePlanet then ReplaceTextToken(Text, '<Race>', aConst.OwnerInfo[OwnerId].DisplayName, '<color=255,240,100>')
  else ReplaceTextToken(Text, '<Race>', GetNativeRaceName, '<color=255,240,100>');
  ReplaceTextToken(Text, '<Population>', WideString(IntToStr(Round(Population / 1000))), '<color=255,240,100>');
  ReplaceTextToken(Text, '<Economy>', aConst.PlanetEconomyInfo[Ord(Economy)].DisplayName, '<color=255,240,100>');
  ReplaceTextToken(Text, '<Goverment>', GetGovernmentName, '<color=255,240,100>');
  ReplaceTextToken(Text, '<Relation>', GetRelationLevelTextToShip(GetPlayer), '<color=255,240,100>');
  Result := Text;
end;
{ @end $779D3C }

{ @routine $77A5A0 TPlanet_GetGovernmentName }
function TPlanet.GetGovernmentName: WideString;
begin
  Result := aConst.PlanetGovernmentMarket[Ord(Government)].DisplayName;
end;
{ @end $77A5A0 }

{ @routine $77A5D0 TPlanet_GetNativeRaceName }
function TPlanet.GetNativeRaceName: WideString;
begin
  Result := aConst.OwnerInfo[RaceToOwner(RaceId)].DisplayName;
end;
{ @end $77A5D0 }

{ @routine $77A604 TPlanet_GetFactionResourceName }
function TPlanet.GetFactionResourceName: WideString;
begin
  if CustomFaction <> '' then Result := CustomFaction
  else if CurrentStar.Status.CustomFaction <> '' then Result := CurrentStar.Status.CustomFaction
  else if CurrentStar.ControlFaction = sfDominators then Result := aConst.DominatorSeriesNames[Ord(CurrentStar.DominatorSeries)]
  else if IsMainPiratePlanet then Result := aConst.OwnerInfo[OwnerId].InternalName
  else if OwnerId = Byte(oiPirate) then Result := aConst.OwnerInfo[Ord(oiPirate)].InternalName + RaceToSys(RaceId)
  else Result := aConst.OwnerInfo[OwnerId].InternalName;
end;
{ @end $77A604 }

{ @routine $77A734 TPlanet_CalculateBasePopulation }
function TPlanet.CalculateBasePopulation: Integer;
begin
  Result := Round(RemapClamped(Radius, 60, 100, 100000, 1000000));
end;
{ @end $77A734 }

{ @routine $77A77C TPlanet_CountPlanetsOfSameRace }
function TPlanet.CountPlanetsOfSameRace: Integer;
var
  i, Count: Integer;
  Planet: TPlanet;
begin
  Count := 0;
  for i := 0 to aGalaxy.Galaxy.Planets.Count - 1 do
  begin
    Planet := aGalaxy.Galaxy.Planets[i];
    if OwnerId = Byte(oiUninhabited) then
    begin
      if OwnerId = Planet.OwnerId then Inc(Count);
    end
    else if Planet.OwnerId <> Byte(oiUninhabited) then
      if RaceId = Planet.RaceId then Inc(Count);
  end;
  Result := Count;
end;
{ @end $77A77C }

{ @routine $77A808 TPlanet_FindUnchartedNeighborConstellation }
function TPlanet.FindUnchartedNeighborConstellation: TConstellation;
var
  i: Integer;
  Constellation: TConstellation;
begin
  for i := 0 to aGalaxy.Galaxy.Constellations.Count - 1 do
  begin
    Constellation := aGalaxy.Galaxy.Constellations[i];
    if Constellation.SharesOutlineSegment(CurrentStar.Constellation) then
      if not Constellation.Visible then
        if Constellation.Id <> 20 then
        begin
          Result := Constellation;
          Exit;
        end;
  end;
  Result := nil;
end;
{ @end $77A808 }

{ @routine $77A890 TPlanet_FindNearestPlanetByOwnerMask }
function TPlanet.FindNearestPlanetByOwnerMask(OwnerMask: TOwnerMask): TPlanet;
var
  i, j: Integer;
  Star: TStar;
  Planet: TPlanet;
begin
  for i := 0 to aGalaxy.Galaxy.Stars.Count - 1 do
  begin
    Star := TObject(CurrentStar.StarDistances[i].Star) as TStar;
    for j := 0 to Star.Planets.Count - 1 do
    begin
      Planet := Star.Planets[j];
      if Planet.OwnerId in OwnerMask then
      begin
        Result := Planet;
        Exit;
      end;
    end;
  end;
  Result := nil;
end;
{ @end $77A890 }

{ @routine $77A940 TPlanet_NormalizeSurfaceLootEntries }
procedure TPlanet.NormalizeSurfaceLootEntries;
var
  i, j, Direction, X, Y: Integer;
  First, Second: PPlanetSurfaceLootEntry;
  Tail, Head: Integer;
  Occupied, Visited: array[0..13, 0..6] of Boolean;
  Queue: array[0..97] of TPoint;
begin
  if SurfaceLootEntries = nil then Exit;
  for i := 0 to SurfaceLootEntries.Count - 2 do
    for j := i + 1 to SurfaceLootEntries.Count - 1 do
    begin
      First := SurfaceLootEntries[i];
      Second := SurfaceLootEntries[j];
      if Second.SurfaceTileIndex < First.SurfaceTileIndex then
      begin
        SurfaceLootEntries[i] := Second;
        SurfaceLootEntries[j] := First;
      end;
    end;
  // These native inclusive bounds overrun the 14-by-7 arrays; retained exactly.
  for Y := 0 to 7 do
    for X := 0 to 14 do Occupied[X, Y] := False;
  for i := 0 to SurfaceLootEntries.Count - 1 do
  begin
    First := SurfaceLootEntries[i];
    Occupied[First.GridX, First.GridY] := True;
  end;
  for i := 0 to SurfaceLootEntries.Count - 2 do
  begin
    First := SurfaceLootEntries[i];
    for j := i + 1 to SurfaceLootEntries.Count - 1 do
    begin
      Second := SurfaceLootEntries[j];
      if (First.GridX = Second.GridX) and (First.GridY = Second.GridY) then
      begin
        for Y := 0 to 7 do
          for X := 0 to 14 do Visited[X, Y] := False;
        Queue[0].X := Second.GridX;
        Queue[0].Y := Second.GridY;
        Visited[Queue[0].X, Queue[0].Y] := True;
        Head := 0;
        Tail := 1;
        while Head < Tail do
        begin
          for Direction := 0 to 3 do
          begin
            X := Queue[Head].X;
            Y := Queue[Head].Y;
            case Direction of
              0: begin Inc(X); if X >= 14 then Continue; end;
              1: begin Dec(X); if X < 0 then Continue; end;
              2: begin Inc(Y); if Y >= 7 then Continue; end;
              3: begin Dec(Y); if Y < 0 then Continue; end;
            end;
            if Visited[X, Y] then Continue;
            if not Occupied[X, Y] then
            begin
              Occupied[X, Y] := True;
              Second.GridX := X;
              Second.GridY := Y;
              Head := Tail;
              Break;
            end
            else
            begin
              if Tail >= 98 then RaiseWideMessage('Gone item coords');
              Visited[X, Y] := True;
              Queue[Tail].X := X;
              Queue[Tail].Y := Y;
              Inc(Tail);
            end;
          end;
          Inc(Head);
        end;
      end;
    end;
  end;
end;
{ @end $77A940 }

{ @routine $77AD20 TPlanet_GetTotalSurfaceTileCount }
function TPlanet.GetTotalSurfaceTileCount: Integer;
begin
  Result := WaterTiles + LandTiles + HillTiles;
end;
{ @end $77AD20 }

{ @routine $77AD50 TPlanet_GetUnexploredSurfaceTileCount }
function TPlanet.GetUnexploredSurfaceTileCount: Integer;
begin
  if OwnerId = Byte(oiUninhabited) then Result := GetTotalSurfaceTileCount - (WaterExplored + LandExplored + HillExplored)
  else Result := 0;
end;
{ @end $77AD50 }

{ @routine $77AD98 TPlanet_AddSurfaceLootEntry }
function TPlanet.AddSurfaceLootEntry(Item: TItem): Boolean;
var
  Terrain, Total: Integer;
  Entry: PPlanetSurfaceLootEntry;
begin
  if GetUnexploredSurfaceTileCount = 0 then
  begin
    WaterExplored := 0;
    LandExplored := 0;
    HillExplored := 0;
  end;
  Total := GetTotalSurfaceTileCount;
  Terrain := 0;
  while True do
  begin
    Terrain := System.Round(NextRandomIntRange(1, Total, RandomState));
    if (Terrain <= WaterTiles) and (WaterExplored < WaterTiles) then
    begin Terrain := 0; Break; end
    else if (Terrain <= WaterTiles + LandTiles) and (LandExplored < LandTiles) then
    begin Terrain := 1; Break; end
    else if (Terrain <= WaterTiles + LandTiles + HillTiles) and (HillExplored < HillTiles) then
    begin Terrain := 2; Break; end;
  end;
  if SurfaceLootEntries = nil then SurfaceLootEntries := TList.Create;
  System.GetMem(Entry, SizeOf(TPlanetSurfaceLootEntry));
  SurfaceLootEntries.Add(Entry);
  Entry.GridX := NextRandomIntRange(0, 13, RandomState);
  Entry.GridY := NextRandomIntRange(0, 6, RandomState);
  Entry.TerrainKind := TPlanetTerrainKind(Terrain);
  case Terrain of
    0: Entry.SurfaceTileIndex := SeededRandomIntRange(WaterExplored + 1, WaterTiles, RandomState);
    1: Entry.SurfaceTileIndex := SeededRandomIntRange(LandExplored + 1, LandTiles, RandomState);
    2: Entry.SurfaceTileIndex := SeededRandomIntRange(HillExplored + 1, HillTiles, RandomState);
  end;
  Entry.Unavailable := False;
  Entry.Item := Item;
  Result := True;
end;
{ @end $77AD98 }

{ @routine $77AFB4 TPlanet_TryResetSurfaceLootAfterLongAbsence }
function TPlanet.TryResetSurfaceLootAfterLongAbsence: Boolean;
var
  i: Integer;
  Entry: PPlanetSurfaceLootEntry;
begin
  Result := False;
  if CurrentStar.DaysSincePlayerVisit < 720 then Exit;
  if OwnerId <> Byte(oiUninhabited) then Exit;
  if GetUnexploredSurfaceTileCount > GetTotalSurfaceTileCount * 0.4 then Exit;
  if GetPlayer.HasSatelliteOnPlanet(Self) then Exit;
  if SurfaceLootEntries = nil then Exit;
  for i := 0 to SurfaceLootEntries.Count - 1 do
  begin
    Entry := SurfaceLootEntries[i];
    if Entry.Unavailable and GetPlayer.CanAccessSurfaceLootItem(Entry.Item) then
    begin
      Entry.Unavailable := False;
      Result := True;
    end;
  end;
  if Result then
  begin
    WaterExplored := 0;
    LandExplored := 0;
    HillExplored := 0;
  end;
end;
{ @end $77AFB4 }

{ @routine $77B0D8 TPlanet_BoostInventionLevels }
procedure TPlanet.BoostInventionLevels(Count: Integer);
var Index: Integer;
begin
  for Index := 1 to Count do
  begin
    Inc(InventionLevels[CurrentInvention]);
    CurrentInventionPoints := 0;
    SelectCurrentInvention;
  end;
end;
{ @end $77B0D8 }

{ @routine $77B120 TPlanet_SelectCurrentInvention }
procedure TPlanet.SelectCurrentInvention;
var
  Track: Byte;
  Chance: Double;
  Found: Boolean;
  i, Index: Integer;
begin
  Found := False;
  Chance := 0.03;
  repeat
    Index := NextRandomIntRange(0, 19, RandomState);
    for i := 0 to 19 do
    begin
      IncrementWrapped(Index, 0, 19);
      Track := Index;
      if (ResearchLevelPercent > System.Round(InventionLevels[Track] * 12.5)) and
        (aConst.PlanetInventionInfo[Track].RequiredMainTechLevel <= InventionLevels[7]) and
        (InventionLevels[Track] <= InventionLevels[7]) and
        (NextRandomUnitFloat(RandomState) <= Chance) then
      begin
        CurrentInvention := Track;
        Found := True;
        Break;
      end;
    end;
    Chance := Chance + 0.03;
    if Chance > 1.2 then
      raise Exception.Create('Error in TPlanet.SetCurInvention');
  until Found;
end;
{ @end $77B120 }

{ @routine $77B28C TPlanet_AdvanceInventionProgress }
procedure TPlanet.AdvanceInventionProgress;
var
  Track: Byte;
  Average, Progress: Double;
  Complete, RaiseCeiling: Boolean;
  Count: Integer;
begin
  Complete := True;
  for Track := 0 to 19 do
    if InventionLevels[Track] < 8 then Complete := False;
  if Complete then Exit;
  Progress := CalculateInventionProgressRate;
  Progress := Progress * aConst.GalaxyDifficultyTuning[aGalaxy.Galaxy.DifficultyLevels[4]].InventionProgressScale;
  CurrentInventionPoints := CurrentInventionPoints + Progress;
  if CurrentInventionPoints > 100 then
  begin
    InventionLevels[CurrentInvention] := Min(8, InventionLevels[CurrentInvention] + 1);
    CurrentInventionPoints := 0;
    Complete := True;
    for Track := 0 to 19 do
      if InventionLevels[Track] < 8 then Complete := False;
    if Complete then Exit;
    RaiseCeiling := True;
    repeat
      for Track := 0 to 19 do
        if (ResearchLevelPercent > System.Round(InventionLevels[Track] * 12.5)) and
          (aConst.PlanetInventionInfo[Track].RequiredMainTechLevel <= InventionLevels[7]) and
          (InventionLevels[Track] <= InventionLevels[7]) then RaiseCeiling := False;
      if not RaiseCeiling then
      begin
        Average := 0;
        Count := 0;
        for Track := 0 to 19 do
          if aConst.PlanetInventionInfo[Track].RequiredMainTechLevel <= InventionLevels[7] then
          begin
            Average := Average + InventionLevels[Track] * 12.5;
            Inc(Count);
          end;
        if Count = 0 then Count := 1;
        Average := Average / Count;
        if ResearchLevelPercent < Average then RaiseCeiling := True;
      end;
      if RaiseCeiling then
        if ResearchLevelPercent + ResearchLevelStep < 100 then
          ResearchLevelPercent := ResearchLevelPercent + ResearchLevelStep
        else ResearchLevelPercent := 100;
    until not RaiseCeiling;
    SelectCurrentInvention;
  end;
end;
{ @end $77B28C }

{ @routine $77B4EC TPlanet_CalculateInventionProgressRate }
function TPlanet.CalculateInventionProgressRate: Single;
begin
  Result := RemapClamped(Radius, 60, 100, 0.7, 1.3) *
    (aConst.PlanetEconomyInfo[Ord(Economy)].InventionProgressScale * aConst.PlanetRaceMarket[RaceId].InventionProgressScale);
end;
{ @end $77B4EC }

{ @routine $77B55C TPlanet_BuyRanger }
function TPlanet.BuyRanger(MoneyPercent: Integer): Pointer;
var
  Budget: Integer;
  Ranger: TRanger;
begin
  Ranger := TRanger.Create;
  Inc(HomeRangerCount);
  if aGalaxy.Galaxy.CurrentTurn < 300 then Budget := aGalaxy.Galaxy.MaxRangerWealth
  else Budget := Min(Int64(aGalaxy.Galaxy.AverageRangerCapital),
    System.Round(RemapClamped(NextRandomUnitFloat(RandomState), 0, 1, 0.4, 0.6) * aGalaxy.Galaxy.MaxRangerWealth));
  if Budget > 500000 then Budget := 500000;
  Budget := System.Round(Budget * 0.01 * MoneyPercent);
  Ranger.InitializeAtPlanet(Self, Budget);
  Result := Ranger;
  CurrentStar.DaysSinceLastNpcShipSpawn := 0;
end;
{ @end $77B55C }

{ @routine $77B694 TPlanet_SpawnTransport }
function TPlanet.SpawnTransport(Kind: Byte; MoneyPercent: Integer): Pointer;
var
  Budget: Integer;
  Transport: TTransport;
  SubType: TTransportType;
begin
  Transport := TTransport.Create;
  Budget := System.Round(RemapClamped(NextRandomUnitFloat(RandomState), 0, 1, 0.2, 0.4) * aGalaxy.Galaxy.MaxRangerWealth);
  if Budget > 600000 then Budget := 600000;
  Budget := System.Round(Budget * 0.01 * MoneyPercent);
  if Kind = 0 then Transport.InitGenerated(Self, Budget, ttTransport, True)
  else
  begin
    if Kind = 3 then SubType := ttTransport
    else if Kind = 4 then SubType := ttLiner
    else SubType := ttDiplomat;
    Transport.InitGenerated(Self, Budget, SubType, False);
  end;
  Result := Transport;
  CurrentStar.DaysSinceLastNpcShipSpawn := 0;
end;
{ @end $77B694 }

{ @routine $77B794 TPlanet_BuyPirate }
function TPlanet.BuyPirate(MoneyPercent: Integer): Pointer;
var
  Budget: Integer;
  Pirate: TPirate;
begin
  Pirate := TPirate.Create;
  Budget := System.Round(RemapClamped(NextRandomUnitFloat(RandomState), 0, 1, 0.3, 0.5) * aGalaxy.Galaxy.MaxRangerWealth);
  if Budget > 800000 then Budget := 800000;
  Budget := System.Round(Budget * 0.01 * MoneyPercent);
  Pirate.InitGenerated(Self, Budget, 0);
  Result := Pirate;
  CurrentStar.DaysSinceLastNpcShipSpawn := 0;
end;
{ @end $77B794 }

{ @routine $77B854 TPlanet_SpawnTranclucator }
function TPlanet.SpawnTranclucator(BasicEquipment: Boolean): Pointer;
var Ship: TTranclucator;
begin
  Ship := TTranclucator.Create;
  Ship.Init(nil, OwnerId, BasicEquipment);
  Ship.CurrentPlanet := Self;
  Ship.CurrentStar := CurrentStar;
  CurrentStar.Ships.Add(Ship);
  Result := Ship;
end;
{ @end $77B854 }

{ @routine $77B8B8 TPlanet_BuyWarrior }
function TPlanet.BuyWarrior(MoneyPercent: Integer): Pointer;
var
  Budget: Integer;
  Warrior: TWarrior;
  Pirate: TPirate;
  Kind: Integer;
begin
  if OwnerId = Byte(oiPirate) then
  begin
    Pirate := TPirate.Create;
    Budget := System.Round(RemapClamped(NextRandomUnitFloat(RandomState), 0, 1, 0.3, 0.5) * aGalaxy.Galaxy.MaxRangerWealth);
    if Budget > 800000 then Budget := 800000;
    Budget := System.Round(RemapClamped(aGalaxy.Galaxy.GetFactionControlPercent(Ord(sfDominators)) +
      aGalaxy.Galaxy.GetFactionControlPercent(Ord(sfCoalition)), 0, 100, Budget * 0.7, Budget * 1.2));
    if NextRandomUnitFloat(RandomState) > 0.2 then
      Budget := System.Round(RemapClamped(aGalaxy.Galaxy.WarDeltaWin[2], -5, 5, Budget * 2, Budget * 0.5));
    Budget := System.Round(Budget * 0.01 * MoneyPercent);
    Kind := NextRandomIntRange(0, 9, RandomState);
    if Kind <= 3 then Pirate.InitGenerated(Self, Budget, 1)
    else if Kind <= 7 then Pirate.InitGenerated(Self, Budget, 2)
    else Pirate.InitGenerated(Self, Budget, 3);
    Result := Pirate;
  end
  else
  begin
    Warrior := TWarrior.Create;
    Budget := System.Round(RemapClamped(NextRandomUnitFloat(RandomState), 0, 1, 0.3, 0.5) * aGalaxy.Galaxy.MaxRangerWealth);
    if Budget > 900000 then Budget := 900000;
    Budget := System.Round(RemapClamped(aGalaxy.Galaxy.GetFactionControlPercent(Ord(sfCoalition)), 0, 100, Budget * 1.2, Budget * 0.7));
    if NextRandomUnitFloat(RandomState) > 0.2 then
      Budget := System.Round(RemapClamped(aGalaxy.Galaxy.WarDeltaWin[0], -5, 5, Budget * 2, Budget * 0.5));
    Budget := System.Round(Budget * 0.01 * MoneyPercent);
    Warrior.InitGenerated(Self, Budget, wtRegular);
    Result := Warrior;
  end;
  CurrentStar.DaysSinceLastNpcShipSpawn := 0;
end;
{ @end $77B8B8 }

{ @routine $77BC28 TPlanet_BuyFlagship }
function TPlanet.BuyFlagship(MoneyPercent: Integer): Pointer;
var
  Budget: Integer;
  Warrior: TWarrior;
begin
    Warrior := TWarrior.Create;
    Budget := System.Round(RemapClamped(NextRandomUnitFloat(RandomState), 0, 1, 0.3, 0.5) * aGalaxy.Galaxy.MaxRangerWealth);
    if Budget > 900000 then Budget := 900000;
    Budget := System.Round(RemapClamped(aGalaxy.Galaxy.GetFactionControlPercent(Ord(sfCoalition)), 0, 100, Budget * 1.2, Budget * 0.7));
    if NextRandomUnitFloat(RandomState) > 0.2 then
      Budget := System.Round(RemapClamped(aGalaxy.Galaxy.WarDeltaWin[0], -5, 5, Budget * 2, Budget * 0.5));
    Budget := System.Round(Budget * 0.01 * MoneyPercent);
    Warrior.InitGenerated(Self, Budget, wtFlagship);
    Result := Warrior;
  CurrentStar.DaysSinceLastNpcShipSpawn := 0;
end;
{ @end $77BC28 }

{ @routine $77BDD4 TPlanet_SpawnWeightedDominatorShip }
function TPlanet.SpawnWeightedDominatorShip: Pointer;
var
  Level, Roll, Accumulated: Integer;
  Kind, LargestKind: TKlingType;
  Total, LargestWeight: Integer;
begin
  Level := System.Round(RemapClamped(aGalaxy.Galaxy.CountFactionStars(Ord(sfDominators)), 0, 100, 5, 1));
  Total := 0;
  LargestKind := ktBoss;
  LargestWeight := 0;
  for Kind := ktBoss to ktKlig do
  begin
    if Kind = ktBoss then Continue;
    if (Kind = ktBertor) and
      (CurrentStar.Constellation.HasBertorOfSeries(CurrentStar.DominatorSeries) or
       (aKling.DominatorSpawnPlanet = Self)) then Continue;
    Inc(Total, DominatorSpawnWeights[Level, Ord(Kind)]);
    if (DominatorSpawnWeights[Level, Ord(Kind)] > LargestWeight) or (LargestKind = ktBoss) then
    begin
      LargestWeight := DominatorSpawnWeights[Level, Ord(Kind)];
      LargestKind := Kind;
    end;
  end;
  Accumulated := 0;
  Roll := NextRandomIntRange(0, Total, RandomState);
  for Kind := ktBoss to ktKlig do
  begin
    if Kind = ktBoss then Continue;
    if (Kind = ktBertor) and
      (CurrentStar.Constellation.HasBertorOfSeries(CurrentStar.DominatorSeries) or
       (aKling.DominatorSpawnPlanet = Self)) then Continue;
    Inc(Accumulated, DominatorSpawnWeights[Level, Ord(Kind)]);
    if Roll <= Accumulated then
    begin
      Result := SpawnDominatorShip(Kind);
      Exit;
    end;
  end;
  Result := SpawnDominatorShip(ktShtip);
end;
{ @end $77BDD4 }

{ @routine $77BF70 TPlanet_SpawnDominatorShip }
function TPlanet.SpawnDominatorShip(Kind: TKlingType): Pointer;
var
  Ship: TKling;
  Series: TDominatorSeries;
begin
  Ship := TKling.Create;
  Series := CurrentStar.DominatorSeries;
  if CurrentStar.ControlFaction <> sfDominators then
  begin
    if (Series = dsTerron) and (aKling.TerronShip <> nil) and
      (aGalaxy.Galaxy.TerronToStarTurn >= $40000000) then Series := dsKeller;
    if (Series = dsBlazer) and (aGalaxy.Galaxy.BlazerSelfDestructTurn <> 0) then Series := dsKeller;
  end;
  Ship.InitGenerated(Kind, Self, Series);
  Result := Ship;
  CurrentStar.DaysSinceLastNpcShipSpawn := 0;
end;
{ @end $77BF70 }

{ @routine $77C010 TPlanet_GenerateShipForScriptGroup }
function TPlanet.GenerateShipForScriptGroup(Group: Pointer): Pointer;
var
  Rules: TObject;
  Ship: TShip;
  Owner, SelectedOwner, OldOwner, OldRace: Byte;
  Series, SelectedSeries, OldSeries: TDominatorSeries;
  Kind, SelectedKind: TKlingType;
  ShipKind, SelectedShipKind: Byte;
  i, j, Count: Integer;
  Found: Boolean;
  OldTechLevel: Integer;
begin
  Rules := TObject(Group) as TScriptGroup;
  if OwnerId in TScriptGroup(Rules).OwnerMask then SelectedOwner := OwnerId
  else
  begin
    SelectedOwner := 0;
    Count := 0;
    for Owner := 0 to 7 do
      if Owner in TScriptGroup(Rules).OwnerMask then Inc(Count);
    Count := NextRandomIntRange(1, Count, RandomState);
    for Owner := 0 to 7 do
      if Owner in TScriptGroup(Rules).OwnerMask then
      begin
        Dec(Count);
        SelectedOwner := Owner;
        if Count <= 0 then Break;
      end;
  end;
  SelectedShipKind := 0;
  SelectedKind := ktBoss;
  SelectedSeries := dsBlazer;
  Count := 0;
  for ShipKind := 0 to 10 do
    if ShipKind in TScriptGroup(Rules).ShipTypeMask then
    begin
      if ShipKind = 6 then
      begin
        for Kind := ktBoss to ktKlig do
          for Series := dsBlazer to dsTerron do
            if Byte(Series) in TScriptGroup(Rules).DominatorMasks[Ord(Kind)] then Inc(Count);
      end
      else Inc(Count);
    end;
  Count := NextRandomIntRange(1, Count, RandomState);
  Found := False;
  for ShipKind := 0 to 10 do
  begin
    if not (ShipKind in TScriptGroup(Rules).ShipTypeMask) then Continue;
    if ShipKind = 6 then
    begin
      for Kind := ktBoss to ktKlig do
      begin
        for Series := dsBlazer to dsTerron do
        begin
          if Byte(Series) in TScriptGroup(Rules).DominatorMasks[Ord(Kind)] then
          begin
            Dec(Count);
            SelectedKind := Kind;
            SelectedShipKind := ShipKind;
            SelectedSeries := Series;
            Found := Count <= 0;
          end;
          if Found then Break;
        end;
        if Found then Break;
      end;
    end
    else
    begin
      Dec(Count);
      SelectedShipKind := ShipKind;
      Found := Count <= 0;
    end;
    if Found then Break;
  end;
  Result := nil;
  if (SelectedShipKind = 6) and (SelectedKind = ktBoss) then Exit;
  OldOwner := OwnerId;
  OwnerId := SelectedOwner;
  OldRace := RaceId;
  if OwnerId in [Ord(oiMaloc)..Ord(oiGaal)] then RaceId := OwnerToRace(OwnerId);
  OldSeries := CurrentStar.DominatorSeries;
  CurrentStar.DominatorSeries := SelectedSeries;
  OldTechLevel := aGalaxy.Galaxy.TechLevel;
  i := 0;
  Ship := nil;
  while Ship = nil do
  begin
    case SelectedShipKind of
      0: Ship := TObject(BuyRanger(100)) as TShip;
      1: Ship := TObject(BuyWarrior(100)) as TShip;
      2: Ship := TObject(BuyPirate(100)) as TShip;
      3..5: Ship := TObject(SpawnTransport(SelectedShipKind, 100)) as TShip;
      6: Ship := TObject(SpawnDominatorShip(SelectedKind)) as TShip;
      7: Ship := TObject(SpawnTranclucator(True)) as TShip;
    end;
    Inc(i);
    if i mod 50 = 0 then aGalaxy.Galaxy.TechLevel := Min(8, aGalaxy.Galaxy.TechLevel + 1);
    if TScriptGroup(Rules).MinCargoHookLevel > 0 then
      if Ship.GetSlotCount(sskCargoHook) < 1 then
      begin
        Ship.Free;
        Ship := nil;
      end;
  end;
  aGalaxy.Galaxy.TechLevel := OldTechLevel;
  if Ship <> nil then
  begin
    i := 0;
    repeat
      Inc(Money, aGalaxy.Galaxy.ComputeScaledSmallMoney(OwnerId));
      if TScriptGroup(Rules).MinCargoHookLevel > 0 then
      begin
        if (Ship.GetCargoHook <> nil) and (Ship.GetCargoHook.TechLevel >= TScriptGroup(Rules).MinCargoHookLevel) then
          Ship.LiquidateInventoryItem(Ship.GetCargoHook);
        Ship.CreateAndEquipCargoHook(System.Round(aConst.CargoHookBaseSize), TScriptGroup(Rules).MinCargoHookLevel, OwnerId);
        Ship.RefreshDerivedStats(True);
      end;
      if TScriptGroup(Rules).MinSpeed > Ship.Speed then Ship.ImproveRandomEquipment(True);
      Ship.RefreshDerivedStats(True);
      if (TScriptGroup(Rules).MinStrength > Ship.StrengthInBestRanger) and (TScriptGroup(Rules).WeaponRequirement = 1) then
        Ship.ImproveRandomEquipment(True);
      Ship.RefreshDerivedStats(True);
      if (TScriptGroup(Rules).MinStrength > Ship.StrengthInBestRanger) and (TScriptGroup(Rules).WeaponRequirement = 1) then
        Ship.ImproveRandomEquipment(True);
      Ship.RefreshDerivedStats(True);
      if (TScriptGroup(Rules).MaxStrength < Ship.StrengthInBestRanger) and (TScriptGroup(Rules).WeaponRequirement = 1) then
        if Ship.CountEquippedWeapons > 1 then Ship.LiquidateInventoryItem(Ship.Weapons[1]);
      Ship.RefreshDerivedStats(True);
      if (TScriptGroup(Rules).MaxStrength < Ship.StrengthInBestRanger) and (TScriptGroup(Rules).WeaponRequirement = 1) then
        if Ship.GetDefGenerator <> nil then Ship.LiquidateInventoryItem(Ship.GetDefGenerator);
      if (TScriptGroup(Rules).WeaponRequirement = 2) and (Ship.WeaponCount > 0) then
        for j := Ship.WeaponCount downto 1 do Ship.LiquidateInventoryItem(Ship.Weapons[j]);
      Inc(i);
    until i = 11;
  end;
  if Ship <> nil then
    if Ship.GetCargoFreeSpace < TScriptGroup(Rules).MinFreeCargoSpace then
    begin
      Inc(Ship.GetHull.Weight, TScriptGroup(Rules).MinFreeCargoSpace - Ship.CargoFreeSpace);
      Ship.GetHull.HullPoints := Ship.GetHull.Weight;
      Ship.RefreshDerivedStats(True);
    end;
  if (Ship <> nil) and (Ship is TRanger) then
  begin
    // Native code complements the Byte before testing the range. Preserve
    // that behavior rather than interpreting it as a negated membership test.
    if (not (Ship as TRanger).CareerStatus[Ord(rcTrader)]) in [TScriptGroup(Rules).MinTraderStatus..TScriptGroup(Rules).MaxTraderStatus] then
    begin
      (Ship as TRanger).CareerStatus[Ord(rcTrader)] := (TScriptGroup(Rules).MinTraderStatus + TScriptGroup(Rules).MaxTraderStatus) div 2;
      (Ship as TRanger).CareerStatus[Ord(rcPirate)] := (100 - (Ship as TRanger).CareerStatus[Ord(rcTrader)]) div 2;
      (Ship as TRanger).CareerStatus[Ord(rcWarrior)] := 100 - (Ship as TRanger).CareerStatus[Ord(rcTrader)] - (Ship as TRanger).CareerStatus[Ord(rcPirate)];
    end;
    if (not (Ship as TRanger).CareerStatus[Ord(rcPirate)]) in [TScriptGroup(Rules).MinPirateStatus..TScriptGroup(Rules).MaxPirateStatus] then
    begin
      (Ship as TRanger).CareerStatus[Ord(rcPirate)] := (TScriptGroup(Rules).MinPirateStatus + TScriptGroup(Rules).MaxPirateStatus) div 2;
      (Ship as TRanger).CareerStatus[Ord(rcTrader)] := (100 - (Ship as TRanger).CareerStatus[Ord(rcPirate)]) div 2;
      (Ship as TRanger).CareerStatus[Ord(rcWarrior)] := 100 - (Ship as TRanger).CareerStatus[Ord(rcPirate)] - (Ship as TRanger).CareerStatus[Ord(rcTrader)];
    end;
    if (not (Ship as TRanger).CareerStatus[Ord(rcWarrior)]) in [TScriptGroup(Rules).MinWarriorStatus..TScriptGroup(Rules).MaxWarriorStatus] then
    begin
      (Ship as TRanger).CareerStatus[Ord(rcWarrior)] := (TScriptGroup(Rules).MinWarriorStatus + TScriptGroup(Rules).MaxWarriorStatus) div 2;
      (Ship as TRanger).CareerStatus[Ord(rcTrader)] := (100 - (Ship as TRanger).CareerStatus[Ord(rcWarrior)]) div 2;
      (Ship as TRanger).CareerStatus[Ord(rcPirate)] := 100 - (Ship as TRanger).CareerStatus[Ord(rcWarrior)] - (Ship as TRanger).CareerStatus[Ord(rcTrader)];
    end;
  end;
  Ship.RefreshDerivedStats(True);
  if (OwnerId <> OldOwner) or (RaceId <> OldRace) then
  begin
    RaceId := OldRace;
    OwnerId := OldOwner;
    Ship.HomePlanet := TObject(FindNearestPlanetByOwnerMask([Ship.OwnerId])) as TPlanet;
    if Ship.HomePlanet = nil then Ship.HomePlanet := Self;
    if Ship is TWarrior then
    begin
      i := Warriors.IndexOf(Ship);
      if i >= 0 then Warriors.Delete(i);
      i := Ship.HomePlanet.Warriors.IndexOf(Ship);
      if i < 0 then Ship.HomePlanet.Warriors.Add(Ship);
    end;
  end;
  CurrentStar.DominatorSeries := OldSeries;
  Result := Ship;
end;
{ @end $77C010 }

{ @routine $77C9C4 TPlanet_RelationToRanger }
function TPlanet.RelationToRanger(RangerIndex: Integer): Integer;
begin
  try
    if (OwnerId = Byte(oiPirate)) and not IsMainPiratePlanet and (MainPiratePlanet <> nil) then
      Result := MainPiratePlanet.RelationToRanger(RangerIndex)
    else if IsMainPiratePlanet and (OwnerId <> Byte(oiPirate)) then
      Result := 50
    else
      Result := TPercent(Integer(RangerRelations[RangerIndex]));
  except
    on E: SysUtils.Exception do
    begin
      AppendLogLineThreadSafe(E.ClassName + ' ' + E.Message);
      raise SysUtils.Exception.Create('Error in procedure TPlanet.RelationToRanger ' + Name +
        ' planet owner = ' + SysUtils.IntToStr(OwnerId) + ' i = ' + SysUtils.IntToStr(RangerIndex) +
        ' count = ' + SysUtils.IntToStr(RangerRelations.Count));
    end;
  end;
end;
{ @end $77C9C4 }

{ @routine $77CD00 TPlanet_SetRelationLevelToRanger }
procedure TPlanet.SetRelationLevelToRanger(Ranger: Pointer; Level: TRelationLevel);
begin
  case Level of
    rlHostile: RangerRelations[aGalaxy.Galaxy.Rangers.IndexOf(TObject(Ranger) as TRanger)] := Pointer(5);
    rlBad: RangerRelations[aGalaxy.Galaxy.Rangers.IndexOf(TObject(Ranger) as TRanger)] := Pointer(20);
    rlNormal: RangerRelations[aGalaxy.Galaxy.Rangers.IndexOf(TObject(Ranger) as TRanger)] := Pointer(45);
    rlGood: RangerRelations[aGalaxy.Galaxy.Rangers.IndexOf(TObject(Ranger) as TRanger)] := Pointer(70);
    rlExcellent: RangerRelations[aGalaxy.Galaxy.Rangers.IndexOf(TObject(Ranger) as TRanger)] := Pointer(90);
  else
    RangerRelations[aGalaxy.Galaxy.Rangers.IndexOf(TObject(Ranger) as TRanger)] := Pointer(5);
  end;
end;
{ @end $77CD00 }

{ @routine $77CE88 TPlanet_ChangeRelationToRanger }
procedure TPlanet.ChangeRelationToRanger(Ranger: Pointer; Amount: Integer);
var
  Relation: Byte;
  Index: Integer;
begin
  Index := aGalaxy.Galaxy.Rangers.IndexOf(TObject(Ranger) as TRanger);
  Relation := Byte(RangerRelations[Index]);
  if ((TObject(Ranger) as TRanger).GetEffectiveSkillLevel(psCharisma) > 0) and (Amount > 0) then
    Inc(Amount, System.Round(((TObject(Ranger) as TRanger).GetEffectiveSkillLevel(psCharisma)) * Amount * 0.2));
  if Relation + Amount in [0..100] then Inc(Relation, Amount)
  else if Relation + Amount > 100 then Relation := 100
  else Relation := 0;
  RangerRelations[Index] := Pointer(Relation);
  if (GetPlayer = Ranger) and (GetRelationLevelToShip(Ranger) <= rlHostile) then
    GetPlayer.AchievementStats.CheckHaterAchievement;
  if GetPlayer = Ranger then
  begin
    if RandomIntRange(0, 100) = 0 then SysUtils.Sleep(1);
    if (Byte(RangerRelations[Index]) <> Relation) and not GR_Main.CCInterface.GetTamperDetected then
      GR_Main.CCInterface.SetTamperDetected(True);
  end;
end;
{ @end $77CE88 }

{ @routine $77CFF4 TPlanet_RelationToShip }
function TPlanet.RelationToShip(Ship: Pointer): TPercent;
begin
  if (GetPlayer <> nil) and (GetPlayer = Ship) and
    (GetPlayer.PirateRank = 7) and (CurrentStar.Constellation.Id = 20) and
    not IsMainPiratePlanet and (OwnerId = Byte(oiPirate)) then
  begin
    Result := 100;
    Exit;
  end;
  if OwnerId = Byte(oiUninhabited) then
  begin
    Result := 100;
    Exit;
  end;
  Result := 0;
  if CurrentStar.Status.CustomFaction <> '' then
  begin
    if TShip(Ship).ScriptShip <> nil then
      if TScriptShip(TShip(Ship).ScriptShip).StateText = CurrentStar.Status.CustomFaction then Result := 100;
    Exit;
  end;
  if OwnerId in [Ord(oiMaloc)..Ord(oiGaal), Ord(oiPirate)] then
  begin
    if ((TObject(Ship) as TShip).CurrentStar = CurrentStar) and
      (not IsMainPiratePlanet or (GetPlayer <> Ship)) then
    begin
      if (OwnerId in TOwnerMask(aConst.PlanetOwnerMasks.PirateClan)) and
        ((TObject(Ship) as TShip).CurrentStanding in [ssCoalitionMilitary, ssCoalitionActive]) then Exit;
      if (OwnerId in TOwnerMask(aConst.PlanetOwnerMasks.Coalition)) and
        ((TObject(Ship) as TShip).CurrentStanding in [ssPirateActive, ssPirateMilitary]) then Exit;
    end;
    case (TObject(Ship) as TShip).TypeId of
      stRanger: Result := RelationToRanger(aGalaxy.Galaxy.Rangers.IndexOf(TObject(Ship) as TRanger));
      stTransport:
        if OwnerId in TOwnerMask(aConst.PlanetOwnerMasks.PirateClan) then
          Result := Min(50, Integer(aConst.OwnerRelations[OwnerId, (TObject(Ship) as TTransport).OwnerId]))
        else
          Result := aConst.OwnerRelations[OwnerId, (TObject(Ship) as TTransport).OwnerId];
      stPirate:
        if OwnerId in TOwnerMask(aConst.PlanetOwnerMasks.PirateClan) then
        begin
          if TShip(Ship).OwnerId = Byte(oiPirate) then Result := 100
          else Result := aConst.OwnerRelations[OwnerId, TShip(Ship).OwnerId];
        end
        else
          Result := Max(Int64(30), Min(Int64(aConst.PlanetRaceMarket[RaceId].PirateRelationCeiling),
            System.Round(aConst.OwnerRelations[OwnerId, (TObject(Ship) as TPirate).OwnerId] *
              aConst.PlanetRaceMarket[RaceId].PirateRelationFactor)));
      stWarrior:
        if OwnerId in TOwnerMask(aConst.PlanetOwnerMasks.PirateClan) then Result := 0
        else Result := 100;
      stKling: Result := 0;
      stTranclucator:
        if (TObject(Ship) as TTranclucator).OwnerShip <> nil then
          Result := RelationToShip((TObject(Ship) as TTranclucator).OwnerShip)
        else Result := 50;
      Ord(rstRangerCenter)..Ord(rstCustomStation):
        if (TObject(Ship) as TShip).CurrentStanding in TStationStandingMask(aConst.FactionStandingMasks[Ord(CurrentStar.ControlFaction)]) then Result := 100
        else Result := 0;
    else Result := 50;
    end;
  end
  else if OwnerId = Byte(oiDominator) then
    if (TObject(Ship) as TShip).TypeId in [stKling] then Result := 100
    else Result := 0;
end;
{ @end $77CFF4 }

{ @routine $77D484 TPlanet_GetRelationLevelToShip }
function TPlanet.GetRelationLevelToShip(Ship: Pointer): TRelationLevel;
begin
  case RelationToShip(Ship) of
    0..9: Result := rlHostile;
    10..29: Result := rlBad;
    30..59: Result := rlNormal;
    60..79: Result := rlGood;
    80..100: Result := rlExcellent;
  else
    Result := rlNormal;
  end;
  if IsMainPiratePlanet and (GetPlayer = Ship) and (GetPlayer.CurrentPlanet = Self) and (Result = rlHostile) then
    Result := rlBad;
end;
{ @end $77D484 }

{ @routine $77D51C TPlanet_GetRelationLevelTextToShip }
function TPlanet.GetRelationLevelTextToShip(Ship: Pointer): WideString;
begin
  Result := aConst.RelationInfo[Ord(GetRelationLevelToShip(Ship))].DisplayName;
end;
{ @end $77D51C }

{ @routine $77D554 TPlanet_GetCivilInfoText }
function TPlanet.GetCivilInfoText: WideString;
var Text: WideString;
begin
  Text := LocalizedText('Planet.Civil.Info.TextAboutPlanet');
  ReplaceTextToken(Text, '<Planet>', Name, '<color=255,240,100>');
  ReplaceTextToken(Text, '<Star>', CurrentStar.Name, '<color=255,240,100>');
  if IsMainPiratePlanet then ReplaceTextToken(Text, '<Race>', aConst.OwnerInfo[OwnerId].DisplayName, '<color=255,240,100>')
  else ReplaceTextToken(Text, '<Race>', GetNativeRaceName, '<color=255,240,100>');
  ReplaceTextToken(Text, '<Population>', WideString(IntToStr(Round(Population / 1000))), '<color=255,240,100>');
  ReplaceTextToken(Text, '<Economy>', aConst.PlanetEconomyInfo[Ord(Economy)].DisplayName, '<color=255,240,100>');
  ReplaceTextToken(Text, '<Goverment>', GetGovernmentName, '<color=255,240,100>');
  ReplaceTextToken(Text, '<Relation>', GetRelationLevelTextToShip(GetPlayer), '<color=255,240,100>');
  if (GetRelationLevelToShip(GetPlayer) <= rlBad) and not IsMainPiratePlanet then
    Text := Text + #13#10 + LocalizedText('Planet.Civil.Info.BadDopInfo');
  Result := Text;
end;
{ @end $77D554 }

{ @routine $77D8B4 TPlanet_HasHostileShipsInSystem }
function TPlanet.HasHostileShipsInSystem: Boolean;
var
  i: Integer;
  Ship: TShip;
begin
  for i := 0 to CurrentStar.Ships.Count - 1 do
  begin
    Ship := CurrentStar.Ships[i];
    if Ship.InNormalSpace then
      if RelationToShip(Ship) < 10 then
      begin
        Result := True;
        Exit;
      end;
  end;
  Result := False;
end;
{ @end $77D8B4 }

{ @routine $77D924 TPlanet_SelectEquipmentOfferSpecialMicroModule }
function TPlanet.SelectEquipmentOfferSpecialMicroModule(Item: TEquipment): Integer;
var
  Selected, Count, Ceiling, Minimum, Maximum, i, Candidate: Integer;
  Template: PMicroModuleTemplate;
begin
  Result := -1;
  if not IsMainPiratePlanet then
    if NextRandomIntRange(1, 100, RandomState) > aGalaxy.Galaxy.GetMicroModuleOfferRollThresholdPercent then Exit;
  Ceiling := System.Round(InventionLevels[7] * 100 / 8);
  Minimum := 0;
  Maximum := 0;
  Count := 0;
  Template := Pointer(aConst.MicroModuleTemplates);
  for i := 0 to aConst.MicroModuleTemplateCount - 1 do
  begin
    if Template.SpecialOnly and
      ((not IsMainPiratePlanet) or ([Ord(rstPirateBase), Ord(rstDominion)] * TShipTypeMask(Template.OfferStationTypes) <> [])) and
      (IsMainPiratePlanet or Template.OnPlanets) and
      IsBonusCompatibleWithEquipment(i, Item) and (Template.Priority <= Ceiling) then
    begin
      if Count = 0 then
      begin
        Minimum := Template.Priority;
        Maximum := Template.Priority;
      end
      else
      begin
        Minimum := Min(Minimum, Template.Priority);
        Maximum := Max(Maximum, Template.Priority);
      end;
      aConst.MicroModuleCandidateIndices[Count] := i;
      Inc(Count);
    end;
    Template := Pointer(PAnsiChar(Template) + SizeOf(TMicroModuleInfo));
  end;
  Selected := -1;
  if Count > 0 then
  begin
    Minimum := Max(0, Maximum - 40);
    for i := 0 to 10 do
    begin
      Candidate := NextRandomIntRange(0, Count - 1, RandomState);
      if aConst.MicroModuleTemplates[aConst.MicroModuleCandidateIndices[Candidate]].Priority >= Minimum then
      begin
        Selected := aConst.MicroModuleCandidateIndices[Candidate];
        Break;
      end;
    end;
  end;
  Result := Selected;
end;
{ @end $77D924 }

{ @routine $77DB88 TPlanet_SelectHullOfferSpecialMicroModule }
function TPlanet.SelectHullOfferSpecialMicroModule(Hull: THull): Integer;
var
  Selected, Count, Ceiling, Minimum, Maximum, i, Candidate: Integer;
  Template: PMicroModuleTemplate;
begin
  Result := -1;
  if not IsMainPiratePlanet then
    if NextRandomIntRange(1, 100, RandomState) > aGalaxy.Galaxy.GetMicroModuleOfferRollThresholdPercent then Exit;
  Ceiling := System.Round(InventionLevels[7] * 100 / 8);
  Minimum := 0;
  Maximum := 0;
  Count := 0;
  Template := Pointer(aConst.MicroModuleTemplates);
  for i := 0 to aConst.MicroModuleTemplateCount - 1 do
  begin
    if Template.SpecialOnly and
      ((not IsMainPiratePlanet) or ([Ord(rstPirateBase), Ord(rstDominion)] * TShipTypeMask(Template.OfferStationTypes) <> [])) and
      (IsMainPiratePlanet or Template.OnPlanets) and
      IsBonusCompatibleWithHull(i, Hull) and (Template.Priority <= Ceiling) then
    begin
      if Count = 0 then
      begin
        Minimum := Template.Priority;
        Maximum := Template.Priority;
      end
      else
      begin
        Minimum := Min(Minimum, Template.Priority);
        Maximum := Max(Maximum, Template.Priority);
      end;
      aConst.MicroModuleCandidateIndices[Count] := i;
      Inc(Count);
    end;
    Template := Pointer(PAnsiChar(Template) + SizeOf(TMicroModuleInfo));
  end;
  Selected := -1;
  if Count > 0 then
  begin
    Minimum := Max(0, Maximum - 40);
    for i := 0 to 10 do
    begin
      Candidate := NextRandomIntRange(0, Count - 1, RandomState);
      if aConst.MicroModuleTemplates[aConst.MicroModuleCandidateIndices[Candidate]].Priority >= Minimum then
      begin
        Selected := aConst.MicroModuleCandidateIndices[Candidate];
        Break;
      end;
    end;
  end;
  Result := Selected;
end;
{ @end $77DB88 }

{ @routine $77DDEC TPlanet_SelectWeaponOfferSpecialMicroModule }
function TPlanet.SelectWeaponOfferSpecialMicroModule(Weapon: TWeapon): Integer;
var
  Selected, Count, Ceiling, Minimum, Maximum, i, Candidate: Integer;
  Template: PMicroModuleTemplate;
begin
  Result := -1;
  if not IsMainPiratePlanet then
    if NextRandomIntRange(1, 100, RandomState) > aGalaxy.Galaxy.GetMicroModuleOfferRollThresholdPercent then Exit;
  Ceiling := System.Round(InventionLevels[7] * 100 / 8);
  Minimum := 0;
  Maximum := 0;
  Count := 0;
  Template := Pointer(aConst.MicroModuleTemplates);
  for i := 0 to aConst.MicroModuleTemplateCount - 1 do
  begin
    if Template.SpecialOnly and
      ((not IsMainPiratePlanet) or ([Ord(rstPirateBase), Ord(rstDominion)] * TShipTypeMask(Template.OfferStationTypes) <> [])) and
      (IsMainPiratePlanet or Template.OnPlanets) and
      IsBonusCompatibleWithWeapon(i, Weapon) and (Template.Priority <= Ceiling) then
    begin
      if Count = 0 then
      begin
        Minimum := Template.Priority;
        Maximum := Template.Priority;
      end
      else
      begin
        Minimum := Min(Minimum, Template.Priority);
        Maximum := Max(Maximum, Template.Priority);
      end;
      aConst.MicroModuleCandidateIndices[Count] := i;
      Inc(Count);
    end;
    Template := Pointer(PAnsiChar(Template) + SizeOf(TMicroModuleInfo));
  end;
  Selected := -1;
  if Count > 0 then
  begin
    Minimum := Max(0, Maximum - 40);
    for i := 0 to 10 do
    begin
      Candidate := NextRandomIntRange(0, Count - 1, RandomState);
      if aConst.MicroModuleTemplates[aConst.MicroModuleCandidateIndices[Candidate]].Priority >= Minimum then
      begin
        Selected := aConst.MicroModuleCandidateIndices[Candidate];
        Break;
      end;
    end;
  end;
  Result := Selected;
end;
{ @end $77DDEC }

{ @routine $77E050 TPlanet_RefreshEquipmentShopInventory }
procedure TPlanet.RefreshEquipmentShopInventory;
var
  Index, Attempts: Integer;
  Item: TEquipment;
  ItemType: Byte;
begin
  if TShopUpdateMode(ShopUpdateMode) in [sumDisabled, sumGoodsOnly] then Exit;
  if (aGalaxy.Galaxy.CurrentTurn + Integer(GenerationSeed)) mod 7 = 0 then
  begin
    if CalculateEquipmentShopTargetCount <= EquipmentShop.Count then
      if (SeededRandomUnitFloat(StepRandomSeed(aGalaxy.Galaxy.CurrentTurn + Integer(GenerationSeed) + 17)) < 0.5) or
        IsMainPiratePlanet then
      begin
        Index := SeededRandomIntRange(0, EquipmentShop.Count - 1, aGalaxy.Galaxy.CurrentTurn * GenerationSeed);
        Item := TEquipment(EquipmentShop[Index]);
        if (Item.ScriptItem = nil) or (TScriptItem(Item.ScriptItem).Name = '') then
        begin
          EquipmentShop.Delete(Index);
          Item.Free;
        end;
      end;
    if ((CalculateEquipmentShopTargetCount >= EquipmentShop.Count) and
      (SeededRandomUnitFloat(StepRandomSeed(aGalaxy.Galaxy.CurrentTurn + Integer(GenerationSeed))) < 0.5)) or
      (NextRandomIntRange(1, 100, RandomState) < 30) or IsMainPiratePlanet then
    begin
      Attempts := 0;
      repeat
        Inc(Attempts);
        ItemType := SeededRandomIntRange(42, 52, aGalaxy.Galaxy.CurrentTurn * GenerationSeed * 175 + Attempts);
      until (Attempts > 30) or
        (CountEquipmentShopItemsInBucket(ItemType) < aConst.PlanetEquipmentOfferQuotas[RaceId][ItemType - Ord(t_Hull)]);
      Item := GenerateEquipmentOffer(GetPlayer, ItemType);
      if Item <> nil then
      begin
        EquipmentShop.Add(Item);
        RemoveSimilarEquipmentShopItem(Item);
      end;
    end;
  end;
end;
{ @end $77E050 }

{ @routine $77E25C TPlanet_GenerateHullOffer }
function TPlanet.GenerateHullOffer(Ship: Pointer): THull;
var
  Target: TShip;
  Attempts, MinLevel, MaxLevel, MinSize, MaxSize, Size: Integer;
  HullType, Owner: Byte;
  Series, ModuleIndex: Integer;
  Flagship: Boolean;
begin
  Result := nil;
  if (Ship = nil) or not (TObject(Ship) is TShip) then Exit;
  Target := Ship;
  HullType := htRanger;
  Attempts := 0;
  while True do
  begin
    if Attempts > 100 then Break;
    Inc(Attempts);
    HullType := NextRandomIntRange(0, 5, RandomState);
    if (Government = pgAnarchy) and (HullType in [htWarrior, htDiplomat]) then Continue;
    if (Government = pgDictatorship) and (HullType in [htLiner..htDiplomat]) then Continue;
    if (Government = pgRepublic) and (OwnerId <> Byte(oiPeleng)) and
      (SeededRandomUnitFloat(RandomState) < 0.8) and (HullType in [htPirate]) then Continue;
    if (Government = pgDemocracy) and (OwnerId <> Byte(oiPeleng)) and (HullType in [htPirate]) then Continue;
    if (OwnerId = Byte(oiPirate)) and (HullType = htWarrior) then Continue;
    Break;
  end;
  Flagship := (Target is TWarrior) and ((Target as TWarrior).WarriorType = wtFlagship);
  if Flagship then HullType := htFlagship;
  if (GetPlayer <> Target) and (Target.GetHull.HullType <> htSpecial) and
    (Target.GetHull.HullType <> HullType) then Exit;
  MaxLevel := InventionLevels[aConst.EquipmentInventionIndices[Ord(t_Hull)]];
  MinLevel := Max(1, MaxLevel div 2 - 1);
  case aGalaxy.Galaxy.GetHullGrowthMod of
    1:
      begin
        Size := Target.GetHull.EstimateCapacityWithoutBonuses;
        if Flagship then Size := Size div 2;
        MinSize := Size div 2;
        if HullType in [htTransport..htLiner] then MaxSize := Size + aGalaxy.Galaxy.TechLevel * 40
        else if HullType in [htDiplomat] then MaxSize := Size + aGalaxy.Galaxy.TechLevel * 10
        else MaxSize := Size + aGalaxy.Galaxy.TechLevel * 25;
        MinSize := Max(Int64(MinSize), System.Round(aConst.HullBaseSize * aConst.EquipmentSizeFactors[5]));
        MaxSize := aGalaxy.Galaxy.ScaleIntByTechLevel(System.Round(aConst.HullBaseSize * aConst.EquipmentSizeFactors[4]), MaxSize);
      end;
    2:
      begin
        Size := Target.GetHull.Weight;
        if Flagship then Size := Size div 2;
        MinSize := System.Round(aConst.HullBaseSize * aConst.EquipmentSizeFactors[5]);
        MaxSize := Min(Int64(Size), System.Round(aConst.HullBaseSize *
          aConst.EquipmentSizeFactors[aGalaxy.Galaxy.ScaleIntByTechLevel(5, 1)]));
      end;
  else
    Size := Target.GetHull.Weight;
    if Flagship then Size := Size div 2;
    MinSize := Size div 2;
    if HullType in [htTransport..htLiner] then MaxSize := Size + 300
    else if HullType in [htDiplomat] then MaxSize := Size + 50
    else MaxSize := Size + 200;
    MinSize := Max(Int64(MinSize), System.Round(aConst.HullBaseSize * aConst.EquipmentSizeFactors[5]));
    MaxSize := Min(Int64(MaxSize), System.Round(aConst.HullBaseSize *
      aConst.EquipmentSizeFactors[aGalaxy.Galaxy.ScaleIntByTechLevel(4, 1)]));
  end;
  Owner := RaceToOwner(RaceId);
  if (NextRandomUnitFloat(RandomState) < 0.1) or IsMainPiratePlanet then
    Owner := NextRandomIntRange(0, 4, RandomState);
  if (GetPlayer <> Target) and IsMainPiratePlanet then Owner := Target.GetHull.OwnerId;
  if (Target.GetHull.OwnerId <> Owner) and (GetPlayer <> Target) then Exit;
  Result := THull.Create;
  Series := -1;
  ModuleIndex := -1;
  Result.OwnerId := Owner;
  Result.PirateBuilt := OwnerId = Byte(oiPirate);
  if Target.CanGenerateSpecialHullModule then ModuleIndex := SelectHullOfferSpecialMicroModule(Result);
  if ModuleIndex < 0 then
  begin
    if Target.CanGenerateSpecialHullModule then ModuleIndex := SelectHullOfferSpecialMicroModule(Result);
    Series := aGalaxy.Galaxy.SelectHullSeries(Owner, HullType, 1, 100);
  end;
  if Flagship then
    Result.Init(NextRandomIntRange(MinSize * 2, MaxSize * 2, RandomState), NextRandomIntRange(MinLevel, MaxLevel, RandomState), Owner, 10, Series, OwnerId = Byte(oiPirate))
  else
    Result.Init(NextRandomIntRange(MinSize, MaxSize, RandomState), NextRandomIntRange(MinLevel, MaxLevel, RandomState), Owner, HullType, Series, OwnerId = Byte(oiPirate));
  if (Target.GetHull.SpecialModuleIndex > 0) and (GetPlayer <> Target) and
    (ModuleIndex < 0) then ModuleIndex := Target.GetHull.SpecialModuleIndex - 1;
  if ModuleIndex >= 0 then ApplySpecialMicroModule(ModuleIndex, Result);
end;
{ @end $77E25C }

{ @routine $77E8C8 TPlanet_GenerateWeaponOffer }
function TPlanet.GenerateWeaponOffer(Ship: Pointer): TWeapon;
var
  Target: TShip;
  Attempts, MinLevel, MaxLevel, MinSize, MaxSize: Integer;
  Available: TWeaponAvailabilityMask;
  Info: PWeaponInfo;
  ModuleIndex: Integer;
  Owner: Byte;
begin
  Result := nil;
  if (Ship = nil) or not (TObject(Ship) is TShip) then Exit;
  Target := Ship;
  Available := [Ord(waFree)];
  if (Target.TypeId = stKling) and (OwnerId in TOwnerMask(aConst.PlanetOwnerMasks.Dominators)) then
    Available := Available + [Ord(waNotSoldAndNodeRepair)];
  if (Target.TypeId in [stRanger..stWarrior]) and (OwnerId in TOwnerMask(aConst.PlanetOwnerMasks.Coalition)) then
    Available := Available + [Ord(waCoalitionOnly)] + [Ord(aConst.OwnerWeaponAvailability[OwnerId])];
  if (Target.TypeId in [stRanger, stPirate]) and (OwnerId in TOwnerMask(aConst.PlanetOwnerMasks.PirateClan)) then
    Available := Available + [Ord(aConst.OwnerWeaponAvailability[OwnerId])];
  Attempts := 0;
  if Attempts <= 100 then
  begin
    Inc(Attempts);
    Info := aGalaxy.Galaxy.SelectWeaponInfo(RandomState, Available, InventionLevels[7], 1);
    AdvanceRandomSeed(RandomState);
    // The native comparison has no rejecting branch, but both counts are called.
    if not (Target.TypeId in [stRanger, stPirate]) and (Info.ShotType in [wstTorpedo..wstRocket]) then
      if Target.CountDirectFireWeapons > Target.CountMissileWeapons then;
    MinSize := System.Round(Info.AverageSize * aConst.EquipmentSizeFactors[5]);
    MaxSize := System.Round(Info.AverageSize * aConst.EquipmentSizeFactors[1]);
    if (Target is TWarrior) and ((Target as TWarrior).WarriorType = wtFlagship) then
    begin
      MinSize := MinSize * 2;
      MaxSize := MaxSize * 2;
    end;
    MinLevel := 1;
    MaxLevel := Min(InventionLevels[7], InventionLevels[Info.InventionIndex]);
    if CurrentStar.Constellation.Id = 20 then MaxLevel := Max(MaxLevel, Integer(aGalaxy.Galaxy.TechLevel));
    MinLevel := Max(MinLevel, MaxLevel div 2 - 1);
    Owner := RaceToOwner(RaceId);
    if OwnerId = Byte(oiPirate) then Owner := 7;
    Result := CreateGeneratedWeapon(Info, NextRandomIntRange(MinSize, MaxSize, RandomState), NextRandomIntRange(MinLevel, MaxLevel, RandomState), Owner);
    if (Target is TWarrior) and ((Target as TWarrior).WarriorType = wtFlagship) then
    begin
      Result.DetailImprovement := 3;
      Result.Improve(ikAny);
    end
    else if Target.CanGenerateMicroModuleForLoadout then
    begin
      ModuleIndex := SelectWeaponOfferSpecialMicroModule(Result);
      if ModuleIndex >= 0 then ApplySpecialMicroModule(ModuleIndex, Result);
    end;
  end;
end;
{ @end $77E8C8 }

{ @routine $77EC28 TPlanet_GenerateEquipmentOffer }
function TPlanet.GenerateEquipmentOffer(Ship: Pointer; ItemType: Byte): TEquipment;
var
  Target: TShip;
  Priority, Attempts, Module, MinLevel, MaxLevel, MinSize, MaxSize, Special: Integer;
  Owner: Byte;
begin
  Result := nil;
  if (Ship = nil) or not (TObject(Ship) is TShip) then Exit;
  Target := Ship;
  if ItemType in [Ord(t_FuelTanks)..Ord(t_DefGenerator)] then
  begin
    if not (ItemType in [Ord(t_FuelTanks)..Ord(t_Engine)]) and (Target.GetSlotCountForItemType(ItemType) = 0) and
      (GetPlayer <> Target) then Exit;
    MinLevel := 1;
    MaxLevel := InventionLevels[aConst.EquipmentInventionIndices[ItemType]];
    if CurrentStar.Constellation.Id = 20 then MaxLevel := Max(MaxLevel, Integer(aGalaxy.Galaxy.TechLevel));
    MinLevel := Max(MinLevel, MaxLevel div 2 - 1);
    MinSize := System.Round(GetAverageItemSize(ItemType) * aConst.EquipmentSizeFactors[5]);
    MaxSize := System.Round(GetAverageItemSize(ItemType) * aConst.EquipmentSizeFactors[1]);
    if (Target is TWarrior) and ((Target as TWarrior).WarriorType = wtFlagship) then
    begin
      MinSize := MinSize * 2;
      MaxSize := MaxSize * 2;
    end;
    Owner := RaceToOwner(RaceId);
    if OwnerId = Byte(oiPirate) then Owner := 7;
    Result := CreateGeneratedEquipment(TItemType(ItemType), NextRandomIntRange(MinSize, MaxSize, RandomState), NextRandomIntRange(MinLevel, MaxLevel, RandomState), Owner);
    if Target.CanGenerateMicroModuleForLoadout then
    begin
      Special := SelectEquipmentOfferSpecialMicroModule(Result);
      if Special >= 0 then ApplySpecialMicroModule(Special, Result);
    end;
  end
  else if ItemType in [Ord(t_Weapon1)..Ord(t_CustomWeapon)] then Result := GenerateWeaponOffer(Ship)
  else if ItemType = Byte(t_Hull) then Result := GenerateHullOffer(Ship);
  if Result <> nil then
  begin
    if Result.CanImprove then
      case NextRandomIntRange(0, 100, RandomState) of
        0..5: Result.Improve(ikMinor);
        6..7: Result.Improve(ikMedium);
      end;
    Attempts := 0;
    if IsMainPiratePlanet and (NextRandomIntRange(0, 100, RandomState) > 50) then
    repeat
      Priority := System.Round(RemapClamped(aGalaxy.Galaxy.TechLevel, 3, 7, 70, 0));
      Module := aGalaxy.Galaxy.SelectMicroModule(Priority + Attempts div 7, Min(100, Priority + 10 + Attempts * 3), AdvanceRandomSeed(RandomState), Self);
      if CanInstallMicroModule(Module, Result) then
      begin
        ApplyMicroModule(Module, Result);
        Break;
      end;
      Inc(Attempts);
    until Attempts > 50;
  end;
end;
{ @end $77EC28 }

{ @routine $77EF8C TPlanet_BuildEquipmentOfferBatch }
function TPlanet.BuildEquipmentOfferBatch(Ship: Pointer; UnusedForceGeneratedOffers: Boolean): TObjectList;
var
  Offers: TObjectList;
  i, j: Integer;
  ItemType: Byte;
  Item: TItem;
begin
  Offers := TObjectList.Create;
  for j := 1 to aConst.PlanetEquipmentOfferQuotas[RaceId, 0] do
  begin
    Item := GenerateEquipmentOffer(Ship, Ord(t_Hull));
    if Item <> nil then Offers.Add(Item);
  end;
  for i := 1 to CountItemTypesInMask([Ord(t_FuelTanks)..Ord(t_DefGenerator)]) do
  begin
    ItemType := GetItemTypeFromMask([Ord(t_FuelTanks)..Ord(t_DefGenerator)], i);
    for j := 1 to aConst.PlanetEquipmentOfferQuotas[RaceId, ItemType - Ord(t_Hull)] do
    begin
      Item := GenerateEquipmentOffer(Ship, ItemType);
      if Item <> nil then Offers.Add(Item);
    end;
  end;
  for i := 1 to aConst.PlanetEquipmentOfferQuotas[RaceId, 8] do
  begin
    Item := GenerateEquipmentOffer(Ship, Ord(t_Weapon1));
    if Item <> nil then Offers.Add(Item);
  end;
  Result := Offers;
end;
{ @end $77EF8C }

{ @routine $77F0E0 TPlanet_CalculateEquipmentShopTargetCount }
function TPlanet.CalculateEquipmentShopTargetCount: Integer;
var
  Count: Integer;
  ItemType: Byte;
begin
  Count := 0;
  for ItemType := Byte(t_Hull) to Byte(t_Weapon1) do
    Count := Count + aConst.PlanetEquipmentOfferQuotas[RaceId][ItemType - Ord(t_Hull)];
  Result := System.Round(RemapClamped(Population, 100000, 1000000, 0.5, 1.3) * Count) +
    SeededRandomIntRange(-2, 2, (GenerationSeed - aGalaxy.Galaxy.CurrentTurn) * 1011011);
  case Economy of
    peAgricultural: Dec(Result, 2);
    peIndustrial: Inc(Result, 2);
  end;
  Result := Max(10, Min(Result, 20));
end;
{ @end $77F0E0 }

{ @routine $77F1D8 TPlanet_CountEquipmentShopItemsInBucket }
function TPlanet.CountEquipmentShopItemsInBucket(ItemType: Byte): Integer;
// The t_Weapon1 shop bucket counts every weapon subtype.
var
  i, Count: Integer;
  Item: TItem;
begin
  Count := 0;
  for i := 0 to EquipmentShop.Count - 1 do
  begin
    Item := EquipmentShop[i];
    if (Byte(Item.ItemType) = ItemType) or ((Item.ItemType in [t_Weapon1..t_CustomWeapon]) and (ItemType = Byte(t_Weapon1))) then Inc(Count);
  end;
  Result := Count;
end;
{ @end $77F1D8 }

{ @routine $77F250 TPlanet_RemoveSimilarEquipmentShopItem }
function TPlanet.RemoveSimilarEquipmentShopItem(Item: TEquipment): Boolean;
var
  i, Index: Integer;
  Candidate: TEquipment;
begin
  Result := False;
  Index := NextRandomIntRange(0, EquipmentShop.Count - 1, RandomState);
  for i := 0 to EquipmentShop.Count - 1 do
  begin
    IncrementWrapped(Index, 0, EquipmentShop.Count - 1);
    Candidate := TEquipment(EquipmentShop[Index]);
    if (Item.ItemType = Candidate.ItemType) and (Candidate <> Item) and
      ((Candidate.ScriptItem = nil) or (TScriptItem(Candidate.ScriptItem).Name = '')) and
      (Candidate.GetLevel = Item.GetLevel) then
    begin
      EquipmentShop.Delete(Index);
      Candidate.Free;
      Result := True;
      Exit;
    end;
  end;
end;
{ @end $77F250 }

{ @routine $77F344 TPlanet_ForceGoodsScarcity }
procedure TPlanet.ForceGoodsScarcity(StartEvent: Boolean; GoodsMask: TItemTypeMask);
var
  Kind: Byte;
begin
  for Kind := 0 to 7 do
    if Kind in GoodsMask then
    begin
      Goods[Kind].PriceState := aConst.GoodsMarket[Kind].MaxPrice;
      Goods[Kind].Count := Min(Goods[Kind].Count, aConst.GoodsMarket[Kind].BaseStock div 10);
      Goods[Kind].PurchasePrice := System.Round(Goods[Kind].PriceState);
      Goods[Kind].BaseSalePrice := Max(Int64(1), System.Round(Goods[Kind].PriceState * 0.98 - 1));
      if StartEvent then
      begin
        GoodsScarcityTicks[Kind] := System.Round(30 * aConst.GalaxyDifficultyTuning[aGalaxy.Galaxy.DifficultyLevels[1]].GoodsEventDurationFactor);
        GoodsSurplusTicks[Kind] := 0;
      end
      else if GoodsScarcityTicks[Kind] > 0 then Dec(GoodsScarcityTicks[Kind]);
    end;
end;
{ @end $77F344 }

{ @routine $77F510 TPlanet_ForceGoodsSurplus }
procedure TPlanet.ForceGoodsSurplus(StartEvent: Boolean; GoodsMask: TItemTypeMask);
var
  Kind: Byte;
begin
  for Kind := 0 to 7 do
    if Kind in GoodsMask then
    begin
      Goods[Kind].PriceState := aConst.GoodsMarket[Kind].MinPrice;
      Goods[Kind].Count := Max(Goods[Kind].Count, Min(Goods[Kind].Count + aConst.GoodsMarket[Kind].BaseStock div 5, aConst.GoodsMarket[Kind].BaseStock * 3));
      Goods[Kind].PurchasePrice := System.Round(Goods[Kind].PriceState);
      Goods[Kind].BaseSalePrice := Max(Int64(1), System.Round(Goods[Kind].PriceState * 0.98 - 1));
      if StartEvent then
      begin
        GoodsSurplusTicks[Kind] := System.Round(30 * aConst.GalaxyDifficultyTuning[aGalaxy.Galaxy.DifficultyLevels[1]].GoodsEventDurationFactor);
        GoodsScarcityTicks[Kind] := 0;
      end
      else if GoodsSurplusTicks[Kind] > 0 then Dec(GoodsSurplusTicks[Kind]);
    end;
end;
{ @end $77F510 }

{ @routine $77F71C TPlanet_CountBailablePrisoners }
function TPlanet.CountBailablePrisoners: Integer;
var
  i: Integer;
  Ship: TShip;
begin
  Result := 0;
  for i := 0 to CurrentStar.Ships.Count - 1 do
  begin
    Ship := CurrentStar.Ships[i];
    if (Ship.CurrentPlanet = Self) and
      ((Ship.ScriptShip = nil) or ((TObject(Ship.ScriptShip) as TScriptShip).State.StateKind = sskNormalAI)) and
      Ship.IsInPrison and (Ship.GetPrisonTermRemaining > 0) then Inc(Result);
  end;
end;
{ @end $77F71C }

{ @routine $77F7B8 TPlanet_GetGovernmentBackgroundGraph }
function TPlanet.GetGovernmentBackgroundGraph: WideString;
begin
  Result := 'GI,Bm.';
  if IsMainPiratePlanet then Result := Result + 'Gov.PirateBG'
  else
  begin
    Result := Result + 'City.' + aConst.OwnerInfo[RaceToOwner(GetPlayer.CurrentPlanet.RaceId)].InternalName;
    if OwnerId = Byte(oiPirate) then Result := Result + 'Pirate';
  end;
end;
{ @end $77F7B8 }

{ @routine $77F89C TPlanet_BuildNonCivilTreasureHintText }
function TPlanet.BuildNonCivilTreasureHintText: WideString;
var
  Index: Integer;
  Score: Double;
  Item: TItem;
begin
  if (OwnerId <> Byte(oiUninhabited)) or (SurfaceLootEntries = nil) or (SurfaceLootEntries.Count = 0) then
  begin
    Result := LocalizedText('Planet.NotCivil.Treasure.Nothing');
    Exit;
  end;
  Score := 0;
  for Index := 0 to SurfaceLootEntries.Count - 1 do
  begin
    Item := PPlanetSurfaceLootEntry(SurfaceLootEntries[Index]).Item;
    if Item is TGoods then
      Score := Score + Item.Cost * aConst.GoodsMarket[Ord(Item.ItemType)].AveragePrice * 0.000001
    else if Byte(Item.ItemType) in [Ord(t_Weapon1)..Ord(t_CustomWeapon)] then
      Score := Score + Item.Cost * GetAverageItemSize(Byte(Item.ItemType)) / Math.Max(Item.Weight, 1) *
        TEquipment(Item).GetLevel * TWeapon(Item).GetWeaponInfo^.TechLevel * 0.000025
    else if Byte(Item.ItemType) in [Ord(t_Hull)..Ord(t_DefGenerator)] then
      Score := Score + Item.Cost * GetAverageItemSize(Byte(Item.ItemType)) / Math.Max(Item.Weight, 1) *
        Sqr(TEquipment(Item).GetLevel) * 0.000025
    else if Item is TMicroModule then
      Score := Score + 121 / (aConst.MicroModuleTemplates[TMicroModule(Item).MicroModuleIndex - 1].Priority + 20)
    else if Item is TArtefact then
      Score := Score + (GetAverageItemSize(Byte(Item.ItemType)) * 0.5 / Math.Max(Item.Weight, 1) + 0.5) * 10
    else if (Item is TEquipmentWithActCode) and TEquipmentWithActCode(Item).DisplayAsArtefact then
      Score := Score + 10
    else if Item is TUselessItem then Score := Score + 1
    else Score := Score + 0.001;
  end;
  if Score >= 15 then Result := LocalizedText('Planet.NotCivil.Treasure.Lots')
  else if Score >= 5 then Result := LocalizedText('Planet.NotCivil.Treasure.Many')
  else if Score >= 1 then Result := LocalizedText('Planet.NotCivil.Treasure.Some')
  else Result := LocalizedText('Planet.NotCivil.Treasure.Few');
end;
{ @end $77F89C }

{ @routine $77FEEC TPlanet_BuildGovernmentGreeting }
function TPlanet.BuildGovernmentGreeting: WideString;
{ UnusedText is explicitly initialized/finalized by the native routine.
  PirateClanInCurStar, PirateClanInToStar and ToStarControlByPirates are loaded
  configuration fields but are not consulted here; population tests use only
  the five ordinary ship types. }
var
  Rules: array of TGovGreetingsInfo;
  HighIndex: Integer;
  SwapA, SwapB: TGovGreetingsInfo;
  UnusedText, Greeting: WideString;
  Attempt, NearStarIndex, I, ShipCount, Minimum, RuleIndex, BestPriority, Priority: Integer;
  Good: Byte;
  Rejected, FoundPlanet: Boolean;
  Star: TStar;
  Planet: TPlanet;
  ShipType: Byte;
  CountMask: TGreetingCountMask;
  Ship: TShip;
  CoalitionPresent, DominatorsPresent, PiratesPresent, PlayerPartyPresent, CustomPresent: Boolean;

  // @nested $77FD70 PrepareRules
  procedure PrepareRules; // @addr 0x77FD70 @ida "void __cdecl $name(void *ParentFrame);" @note "Nested helper with caller-popped static link. Copies managed 0x44-byte greeting rules into ParentFrame-4; high index is at -8 and Self at -0C. Swaps each index 0..high div 2 with a seeded random index in 0..high; seed is Self.Id + 7*index + CurrentTurn div 7. Requires a nonempty rule table."
  var
    I, J: Integer;
  begin
    SetLength(Rules, GovernmentGreetingCount);
    for I := 0 to HighIndex do Rules[I] := GovernmentGreetingDefinitions[I];
    for I := 0 to HighIndex div 2 do
    begin
      J := SeededRandomIntRange(0, HighIndex, Id + 7 * I + aGalaxy.Galaxy.CurrentTurn div 7);
      SwapA := Rules[J];
      SwapB := Rules[I];
      Rules[I] := SwapA;
      Rules[J] := SwapB;
    end;
  end;

begin
  Result := '';
  UnusedText := '';
  BestPriority := -1;
  Priority := -1;
  CurrentStar.GetControlPresence(PlayerPartyPresent, CoalitionPresent, DominatorsPresent, PiratesPresent, CustomPresent);
  Minimum := 0;
  HighIndex := GovernmentGreetingCount - 1;
  PrepareRules;
  RuleIndex := SeededRandomIntRange(0, HighIndex, (Integer(Id) * aGalaxy.Galaxy.CurrentTurn) div 20);
  for Attempt := 0 to HighIndex do
  begin
    Greeting := '';
    IncrementWrapped(RuleIndex, Minimum, HighIndex);
    if BestPriority > 0 then
    begin
      Priority := Rules[RuleIndex].Priority;
      if Priority * SeededRandomIntRange(1, 100, Id + RuleIndex * (aGalaxy.Galaxy.CurrentTurn div 20)) <
         BestPriority * SeededRandomIntRange(1, 100, Id + RuleIndex * (aGalaxy.Galaxy.CurrentTurn div 20) * 3) then Continue;
    end;
    if (Rules[RuleIndex].PlayerRace <> []) and not (GetPlayer.PilotRace in Rules[RuleIndex].PlayerRace) then Continue;
    if (Rules[RuleIndex].PlayerStatus <> []) and not (Byte(GetPlayer.GetDominantCareer) in Rules[RuleIndex].PlayerStatus) then Continue;
    if (Rules[RuleIndex].PlayerRating <> []) and not (GetPlayer.GetRangerRatingBand in Rules[RuleIndex].PlayerRating) then Continue;
    if (Rules[RuleIndex].PlayerRank <> []) and not (GetPlayer.Rank in Rules[RuleIndex].PlayerRank) then Continue;
    if (Rules[RuleIndex].PlayerPirateRank <> []) and not (GetPlayer.PirateRank in Rules[RuleIndex].PlayerPirateRank) then Continue;
    Good := 50;
    if Rules[RuleIndex].Goods <> 42 then Good := Rules[RuleIndex].Goods;
    Greeting := LocalizedColorText('GovGreetings.' + Rules[RuleIndex].Name + '.Text');
    if (Rules[RuleIndex].CurPlanetRace <> []) and not (RaceId in Rules[RuleIndex].CurPlanetRace) then Continue;
    if Rules[RuleIndex].CurPlanetPirateClan <> 2 then
    begin
      if (Rules[RuleIndex].CurPlanetPirateClan = 0) and (OwnerId <> Byte(oiPirate)) then Continue;
      if (Rules[RuleIndex].CurPlanetPirateClan = 1) and (OwnerId = Byte(oiPirate)) then Continue;
    end;
    if Rules[RuleIndex].CurPlanetRaceIsPlayerRace <> 2 then
    begin
      if (Rules[RuleIndex].CurPlanetRaceIsPlayerRace = 0) and (GetPlayer.PilotRace <> RaceId) then Continue;
      if (Rules[RuleIndex].CurPlanetRaceIsPlayerRace = 1) and (GetPlayer.PilotRace = RaceId) then Continue;
    end;
    if (Rules[RuleIndex].CurPlanetRelations <> []) and not (Byte(GetRelationLevelToShip(GetPlayer)) in Rules[RuleIndex].CurPlanetRelations) then Continue;
    if Good <> 50 then
    begin
      if Rules[RuleIndex].CurPlanetGoodsPermit <> 2 then
      begin
        if (Rules[RuleIndex].CurPlanetGoodsPermit = 0) and (not GoodsLegalOnPlanet[Good, RaceId, Ord(Government)]) then Continue;
        if (Rules[RuleIndex].CurPlanetGoodsPermit = 1) and (GoodsLegalOnPlanet[Good, RaceId, Ord(Government)] = True) then Continue;
      end;
      if (Rules[RuleIndex].CurPlanetGoodsCnt <> []) and not (aGalaxy.Galaxy.ClassifyGoodsQuantity(Goods[Good].Count, Good) in Rules[RuleIndex].CurPlanetGoodsCnt) then Continue;
      if (Rules[RuleIndex].CurPlanetGoodsSale <> []) and not (aGalaxy.Galaxy.ClassifyGoodsPrice(GetPlayer.ShopGoodsPurchasePrice(Good, nil), Good) in Rules[RuleIndex].CurPlanetGoodsSale) then Continue;
      if (Rules[RuleIndex].CurPlanetGoodsBuy <> []) and not (aGalaxy.Galaxy.ClassifyGoodsPrice(GetPlayer.ShopGoodsSellPrice(Good, nil), Good) in Rules[RuleIndex].CurPlanetGoodsBuy) then Continue;
    end;
    if (Rules[RuleIndex].CurPlanetEconomy <> []) and not (Byte(Economy) in Rules[RuleIndex].CurPlanetEconomy) then Continue;
    if (Rules[RuleIndex].CurPlanetGovernment <> []) and not (Byte(Government) in Rules[RuleIndex].CurPlanetGovernment) then Continue;
    Rejected := False;
    for ShipType := 0 to 4 do
    begin
      case ShipType of
        0: CountMask := Rules[RuleIndex].KlingInCurStar;
        1: CountMask := Rules[RuleIndex].RangerInCurStar;
        3: CountMask := Rules[RuleIndex].PirateInCurStar;
        4: CountMask := Rules[RuleIndex].WarriorInCurStar;
        2: CountMask := Rules[RuleIndex].TransportInCurStar;
      else RaiseWideMessage('function TPlanet.GovGreeting:WideString;');
      end;
      if CountMask <> [] then
      begin
        ShipCount := 0;
        for I := 0 to CurrentStar.Ships.Count - 1 do
        begin
          Ship := TShip(CurrentStar.Ships[I]);
          if not Ship.HasScriptStateText and (Ship.TypeNameOverrideKey = '') and (Ship.TypeId = ShipType) then Inc(ShipCount);
        end;
        ShipCount := Min(10, ShipCount);
        if not (ShipCount in CountMask) then
        begin
          Rejected := True;
          Break;
        end;
      end;
    end;
    if Rejected then Continue;
    if Rules[RuleIndex].CurStarInBattle <> 2 then
    begin
      if (Rules[RuleIndex].CurStarInBattle = 0) and (not (Boolean(CurrentStar.Battle) and DominatorsPresent)) then Continue;
      if (Rules[RuleIndex].CurStarInBattle = 1) and (Boolean(CurrentStar.Battle) and DominatorsPresent) then Continue;
    end;
    if Rules[RuleIndex].CurStarInBattlePirates <> 2 then
    begin
      if (Rules[RuleIndex].CurStarInBattlePirates = 0) and (not (Boolean(CurrentStar.Battle) and PiratesPresent)) then Continue;
      if (Rules[RuleIndex].CurStarInBattlePirates = 1) and (Boolean(CurrentStar.Battle) and PiratesPresent) then Continue;
    end;
    if Rules[RuleIndex].CoalitionAlreadyDefeated <> 2 then
    begin
      if (Rules[RuleIndex].CoalitionAlreadyDefeated = 0) and (aGalaxy.Galaxy.CoalitionDefeatedTurn = 0) then Continue;
      if (Rules[RuleIndex].CoalitionAlreadyDefeated = 1) and (aGalaxy.Galaxy.CoalitionDefeatedTurn <> 0) then Continue;
    end;
    if Rules[RuleIndex].DominatorsAlreadyDefeated <> 2 then
    begin
      if (Rules[RuleIndex].DominatorsAlreadyDefeated = 0) and (aGalaxy.Galaxy.HasUnresolvedDominatorSeries([dsBlazer, dsKeller, dsTerron])) then Continue;
      if (Rules[RuleIndex].DominatorsAlreadyDefeated = 1) and (not aGalaxy.Galaxy.HasUnresolvedDominatorSeries([dsBlazer, dsKeller, dsTerron])) then Continue;
    end;
    if Rules[RuleIndex].ToPlanetRace <> [] then
    begin
      FoundPlanet := False;
      for NearStarIndex := 0 to 7 do
      begin
        Star := TObject(CurrentStar.StarDistances[NearStarIndex].Star) as TStar;
        if not Star.IsConstellationVisible then Continue;
        if Star.Constellation.Id = 20 then Continue;
        if Star.Status.CustomFaction <> '' then Continue;
        if Rules[RuleIndex].ToPlanetInCurStar <> 2 then
        begin
          if (Rules[RuleIndex].ToPlanetInCurStar = 0) and (CurrentStar <> Star) then Continue;
          if (Rules[RuleIndex].ToPlanetInCurStar = 1) and (CurrentStar = Star) then Continue;
        end;
        Rejected := False;
        for ShipType := 0 to 4 do
        begin
          case ShipType of
            0: CountMask := Rules[RuleIndex].KlingInToStar;
            1: CountMask := Rules[RuleIndex].RangerInToStar;
            3: CountMask := Rules[RuleIndex].PirateInToStar;
            4: CountMask := Rules[RuleIndex].WarriorInToStar;
            2: CountMask := Rules[RuleIndex].TransportInToStar;
          else RaiseWideMessage('function TPlanet.GovGreeting:WideString;');
          end;
          if CountMask <> [] then
          begin
            ShipCount := 0;
            for I := 0 to Star.Ships.Count - 1 do
            begin
              Ship := TShip(Star.Ships[I]);
              if not Ship.HasScriptStateText and (Ship.TypeNameOverrideKey = '') and (Ship.TypeId = ShipType) then Inc(ShipCount);
            end;
            ShipCount := Min(10, ShipCount);
            if not (ShipCount in CountMask) then
            begin
              Rejected := True;
              Break;
            end;
          end;
        end;
        if Rejected then Continue;
        if Rules[RuleIndex].ToStarControlByKling <> 2 then
        begin
          if (Rules[RuleIndex].ToStarControlByKling = 0) and (Star.ControlFaction <> sfDominators) then Continue;
          if (Rules[RuleIndex].ToStarControlByKling = 1) and (Star.ControlFaction <> sfCoalition) then Continue;
        end;
        if Rules[RuleIndex].ToStarInBattle <> 2 then
        begin
          if (Rules[RuleIndex].ToStarInBattle = 0) and (not Boolean(Star.Battle)) then Continue;
          if (Rules[RuleIndex].ToStarInBattle = 1) and (Boolean(Star.Battle)) then Continue;
        end;
        for I := 0 to Star.Planets.Count - 1 do
        begin
          Planet := TPlanet(Star.Planets[I]);
          if Planet = Self then Continue;
          if not (Planet.OwnerId in [Ord(oiMaloc)..Ord(oiGaal), Ord(oiPirate)]) then Continue;
          if not (Planet.RaceId in Rules[RuleIndex].ToPlanetRace) then Continue;
          if Rules[RuleIndex].ToPlanetRaceIsPlayerRace <> 2 then
          begin
            if (Rules[RuleIndex].ToPlanetRaceIsPlayerRace = 0) and (GetPlayer.PilotRace <> Planet.RaceId) then Continue;
            if (Rules[RuleIndex].ToPlanetRaceIsPlayerRace = 1) and (GetPlayer.PilotRace = Planet.RaceId) then Continue;
          end;
          if Rules[RuleIndex].ToPlanetRaceIsCurPlanetRace <> 2 then
          begin
            if (Rules[RuleIndex].ToPlanetRaceIsCurPlanetRace = 0) and (RaceId <> Planet.RaceId) then Continue;
            if (Rules[RuleIndex].ToPlanetRaceIsCurPlanetRace = 1) and (RaceId = Planet.RaceId) then Continue;
          end;
          if Rules[RuleIndex].ToPlanetRelations <> [] then
          begin
            if not (Byte(Planet.GetRelationLevelToShip(GetPlayer)) in Rules[RuleIndex].ToPlanetRelations) or
               (Planet.OwnerId = Byte(oiPirate)) then Continue;
          end;
          if Good <> 50 then
          begin
            if Rules[RuleIndex].ToPlanetGoodsPermit <> 2 then
            begin
              if (Rules[RuleIndex].ToPlanetGoodsPermit = 0) and (not GoodsLegalOnPlanet[Good, Planet.RaceId, Ord(Planet.Government)]) then Continue;
              if (Rules[RuleIndex].ToPlanetGoodsPermit = 1) and (GoodsLegalOnPlanet[Good, Planet.RaceId, Ord(Planet.Government)] = True) then Continue;
            end;
            if (Rules[RuleIndex].ToPlanetGoodsCnt <> []) and not (aGalaxy.Galaxy.ClassifyGoodsQuantity(Planet.Goods[Good].Count, Good) in Rules[RuleIndex].ToPlanetGoodsCnt) then Continue;
            if (Rules[RuleIndex].ToPlanetGoodsSale <> []) and not (aGalaxy.Galaxy.ClassifyGoodsPrice(GetPlayer.ShopGoodsPurchasePrice(Good, Planet), Good) in Rules[RuleIndex].ToPlanetGoodsSale) then Continue;
            if (Rules[RuleIndex].ToPlanetGoodsBuy <> []) and not (aGalaxy.Galaxy.ClassifyGoodsPrice(GetPlayer.ShopGoodsSellPrice(Good, Planet), Good) in Rules[RuleIndex].ToPlanetGoodsBuy) then Continue;
          end;
          if (Rules[RuleIndex].ToPlanetEconomy <> []) and not (Byte(Planet.Economy) in Rules[RuleIndex].ToPlanetEconomy) then Continue;
          if (Rules[RuleIndex].ToPlanetGovernment <> []) and not (Byte(Planet.Government) in Rules[RuleIndex].ToPlanetGovernment) then Continue;
          Greeting := ReplaceColoredToken(Greeting, '<ToPlanet>', Planet.Name, '<color=255,240,100>');
          Greeting := ReplaceColoredToken(Greeting, '<ToStar>', Planet.CurrentStar.Name, '<color=255,240,100>');
          if Good <> 50 then
          begin
            Greeting := ReplaceColoredToken(Greeting, '<ToPlanetGoodsCnt>', WideString(IntToStr(Planet.Goods[Good].Count)), '<color=255,240,100>');
            Greeting := ReplaceColoredToken(Greeting, '<ToPlanetGoodsSale>', WideString(IntToStr(GetPlayer.ShopGoodsPurchasePrice(Good, Planet))), '<color=255,240,100>');
            Greeting := ReplaceColoredToken(Greeting, '<ToPlanetGoodsBuy>', WideString(IntToStr(GetPlayer.ShopGoodsSellPrice(Good, Planet))), '<color=255,240,100>');
          end;
          FoundPlanet := True;
          Break;
        end;
        if FoundPlanet then Break;
      end;
      if not FoundPlanet then Continue;
    end;
    if Greeting <> '' then
    begin
      Result := Greeting;
      Result := ReplaceColoredToken(Result, '<PlayerRank>', GetPlayer.GetRankName, '<color=255,240,100>');
      Result := ReplaceColoredToken(Result, '<CurPlanet>', Name, '<color=255,240,100>');
      Result := ReplaceColoredToken(Result, '<CurStar>', CurrentStar.Name, '<color=255,240,100>');
      if Good <> 50 then
      begin
        Result := ReplaceColoredToken(Result, '<CurPlanetGoodsCnt>', WideString(IntToStr(Goods[Good].Count)), '<color=255,240,100>');
        Result := ReplaceColoredToken(Result, '<CurPlanetGoodsSale>', WideString(IntToStr(GetPlayer.ShopGoodsPurchasePrice(Good, nil))), '<color=255,240,100>');
        Result := ReplaceColoredToken(Result, '<CurPlanetGoodsBuy>', WideString(IntToStr(GetPlayer.ShopGoodsSellPrice(Good, nil))), '<color=255,240,100>');
      end;
      if Priority = -1 then BestPriority := Rules[RuleIndex].Priority
      else BestPriority := Priority;
      if BestPriority >= 50 then Break;
    end;
  end;
end;
{ @end $77FEEC }

end.
