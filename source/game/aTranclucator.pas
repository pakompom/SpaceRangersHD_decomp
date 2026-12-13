unit aTranclucator;

interface

uses aConst, EC_Buf, aGalaxy, aGalaxyStruct, aPlanet, aShip;

type
  TTranclucatorCollectionKind = (
    collect_other = 0, collect_artefacts = 1, collect_micromodules = 2, collect_equipment = 3,
    collect_misc_items = 4, collect_goods = 5, collect_stackables = 6
  ); // @size 0x1
  {$Z4}
  TTranclucatorStorageKind = (storage_planet = 1, storage_station = 2); // @size 0x4

  TTranclucator = class(TShip) // @size 0x4EC
  public
    ArtefactSize: Integer; // @offset 0x4D0
    ArtefactSystemName: WideString; // @offset 0x4D4
    OwnerShip: TShip; // @offset 0x4D8  Script.Proprietor.
    FollowOwner: Boolean; // @offset 0x4DC  Script.Docking.
    SeekItems: Boolean; // @offset 0x4DD
    AutoArrange: Boolean; // @offset 0x4DE
    StoreOnLanding: Boolean; // @offset 0x4DF  Script.LandStorage; also applies when docked to a station.
    CollectionPermissions: array[TTranclucatorCollectionKind] of Boolean; // @offset $4E0 Script.SeekPermitNone through SeekPermitNode.
    StoragePermissions: array[TTranclucatorStorageKind] of Boolean; // @offset $4E7 Planet and station storage switches.
    procedure SaveToBuffer(Buffer: TBufEC); override; // @addr $5A8F24 @slot 0x00
    procedure LoadFromBuffer(Buffer: TBufEC; Galaxy: TGalaxy); override; // @addr $5A9090 @slot 0x04
    procedure ResolveLoadedReferences(Galaxy: TGalaxy); override; // @addr $5A9224 @slot 0x08
    procedure ClearObjectReferences; override; // @addr $5A9258 @slot 0x0C
    procedure NextDay; override; // @addr 0x005A9268 @slot 0x18
    procedure NextDayLogic; override; // @addr 0x005A92BC @slot 0x1C
    procedure AssignWeaponTargetsInStar; override; // @addr $5AA4BC @slot 0x20
    function GetName: WideString; override; // @addr 0x005A96AC @slot 0x24
    function GetFullName(const Separator: WideString): WideString; override; // @addr 0x005A96CC @slot 0x28
    function GetGreetingShipCategory: TGreetingShipCategory; override; // @addr $5A98C0 @slot 0x30
    function GetHomeStar: TStar; override; // @addr $5A98C8 @slot 0x34
    function GetDominantCareer: TRangerCareer; override; // @addr 0x005A98C4 @slot 0x38 @note "Always career_warrior."
    function GetStrengthScaledPirateStatus: TPercent; override; // @addr $5A98CC @slot 0x3C
    function GetDesiredCargoFreeSpace: Integer; override; // @addr 0x005A98D0 @slot 0x40
    procedure RefuelAtLocation; override; // @addr 0x005A990C @slot 0x48 @note "Fills installed fuel tanks without charging Money."
    function EvaluateStatBonus(BonusKind: TEquipmentBonusKind; Value: Integer): Single; override; // @addr $5AAD14 @slot 0x54
    procedure RepairBrokenEquipmentAtLocation; override; // @addr $5A9934 @slot 0x60
    procedure BuildReachablePlanetQueue; override; // @addr $5AA114 @slot 0x64
    function CanQueueReachablePlanet(Planet: TPlanet): Boolean; override; // @addr 0x005AA118 @slot 0x68
    procedure SelectEnemyShipInStar; override; // @addr $5AA974 @slot 0x6C
    procedure EngageEnemyShip; override; // @addr $5AA980 @slot 0x70
    function RelationToRanger(Ranger: Pointer): Byte; override; // @addr $5AA998 @slot 0x74
    procedure ChangeRelationToRanger(Ranger: Pointer; Amount: Integer); override; // @addr $5AA99C @slot 0x78
    procedure ReactToAttack(Attacker: TShip); override; // @addr $5AA9A0 @slot 0x7C
    function RelationToNonRanger(Ship: TShip): Byte; override; // @addr $5AA984 @slot 0x80
    function RecomputeFearState: Boolean; override; // @addr $5AA9DC @slot 0x84
    function AcceptsRansomDemandFrom(Ship: TShip): Boolean; override; // @addr $5AA9E0 @slot 0x88
    function TrustsAttackRequester(Ship: TShip): Boolean; override; // @addr $5AA9E4 @slot 0x8C
    function AcceptsAppealFrom(Ship: TShip): Boolean; override; // @addr $5AA9F0 @slot 0x90
    procedure ProcessCombatDialogue; override; // @addr $5AA9FC @slot 0xA0
    procedure ReactToExtortionDemand(Ranger: Pointer); override; // @addr $5AAA00 @slot 0xA4
    function BuildMoneyExtortionResponse(OtherShip: TShip; var Response: WideString; DemandedAmount: Integer): Boolean; override; // @addr $5AAA04 @slot 0xA8
    function BuildCargoExtortionResponse(OtherShip: TShip; var Response: WideString): Boolean; override; // @addr $5AAA50 @slot 0xAC
    function BuildTrucePaymentResponse(OtherShip: TShip; var Response: WideString; OfferedAmount: Integer): Boolean; override; // @addr $5AAA94 @slot 0xB0
    function BuildAttackRequestResponse(Requester: TShip; var Response: WideString; Target: TShip): Boolean; override; // @addr $5AAAE0 @slot 0xB4
    function AcceptPartnershipOffer(OtherShip: TShip; var Response: WideString; PaymentAmount: Integer): Boolean; override; // @addr $5AABA4 @slot 0xB8
    function BuildPartnershipOfferResponse(OtherShip: TShip; var Response: WideString; PaymentAmount: Integer): Boolean; override; // @addr $5AABE8 @slot 0xBC
    procedure RefreshCurrentStanding; override; // @addr $5AAC2C @slot 0xC4
    constructor Create; // @addr 0x005A88BC
    destructor Destroy; override; // @addr 0x005A8918
    procedure ClearCollectionPermissions; // @addr 0x005A8940
    procedure SetCollectionPermission(Kind: TTranclucatorCollectionKind; Enabled: Boolean); // @addr 0x005A8954
    function GetCollectionPermission(Kind: TTranclucatorCollectionKind): Boolean; // @addr 0x005A8960
    procedure ResetStoragePermissions; // @addr 0x005A896C @note "Enables planets and disables stations."
    procedure SetStoragePermission(Kind: TTranclucatorStorageKind; Enabled: Boolean); // @addr 0x005A898C
    function GetStoragePermission(Kind: TTranclucatorStorageKind): Boolean; // @addr 0x005A89A4 @note "Unknown kinds return false."
    procedure Init(AOwnerShip: TShip; Faction: TOwnerId; BasicEquipment: Boolean); // @addr $5A8ACC
    function CanFollowOwnerInCurrentStar: Boolean; // @addr 0x005A98D4 @note "Checks FollowOwner, owner presence, shared star and owner hyperspace state; does not require docking."
    procedure TransferUnequippedCargo(Destination: TShip); // @addr 0x005A9A04 @note "Moves unequipped inventory and artefacts plus all goods; refreshes Self and the destination player's storage bubbles."
    procedure StoreUnequippedCargoAt(Location: TObject); // @addr $5A9B10
    function UnloadCargoForPlayerOwner: Boolean; // @addr $5A9C40
    function TryLandForStorage: Boolean; // @addr $5A9CD4
    function ConvertToStoredArtefact: Boolean; // @addr $5A9E84
    procedure UpdateFreeFlightOrder; // @addr $5AA034
    function TryCollectPreferredFloatingLoot(MaxTravelDays: Integer): Boolean; // @addr 0x005AA11C @note "Returns whether a move order is active; nearby pickups can be queued even when the result is false."
    procedure EquipEssentialInventory; // @addr $5AA38C
  end;

var
  TranclucatorSkillBonusWeights: array[bonus_accuracy..bonus_leadership] of Integer = (100, 100, 80, 80, 60, 60); // @addr $80F4F0
  TranclucatorSlotBonusWeights: array[bonus_radar_slots..bonus_afterburner_slots] of Integer = (100, 100, 200, 100, 200, 75, 10, 30); // @addr $80F508 @indexrefs "0x005AB0A9,0x005AB0E3,0x005AB11A,0x005AB146,0x005AB198,0x005AB1CF,0x005AB1FB,0x005AB225,0x005AB25A,0x005AB286,0x005AB2B0,0x005AB2E5,0x005AB311,0x005AB33B,0x005AB370,0x005AB3B5,0x005AB3E3,0x005AB454,0x005AB4A7,0x005AB4D5,0x005AB538,0x005AB563"

implementation

uses EC_Struct, Classes, SysUtils, Math, GR_Main, GlobalsV, aMyFunction, aItem, aPlayer, aRuins, aScript, aAsteroid;

{ @routine $5A88BC TTranclucator_Create }
constructor TTranclucator.Create;
begin
  inherited Create;
  ClearCollectionPermissions;
  ResetStoragePermissions;
  AutoArrange := False;
  StoreOnLanding := False;
  ArtefactSize := 0;
end;
{ @end $5A88BC }

{ @routine $5A8918 TTranclucator_Destroy }
destructor TTranclucator.Destroy;
begin
  inherited Destroy;
end;
{ @end $5A8918 }

{ @routine $5A8940 TTranclucator_ClearCollectionPermissions }
procedure TTranclucator.ClearCollectionPermissions;
var Kind: TTranclucatorCollectionKind;
begin
  for Kind := Low(TTranclucatorCollectionKind) to High(TTranclucatorCollectionKind) do
    CollectionPermissions[Kind] := False;
end;
{ @end $5A8940 }

{ @routine $5A8954 TTranclucator_SetCollectionPermission }
procedure TTranclucator.SetCollectionPermission(Kind: TTranclucatorCollectionKind; Enabled: Boolean);
begin
  CollectionPermissions[Kind] := Enabled;
end;
{ @end $5A8954 }

{ @routine $5A8960 TTranclucator_GetCollectionPermission }
function TTranclucator.GetCollectionPermission(Kind: TTranclucatorCollectionKind): Boolean;
begin
  Result := CollectionPermissions[Kind];
end;
{ @end $5A8960 }

{ @routine $5A896C TTranclucator_ResetStoragePermissions }
procedure TTranclucator.ResetStoragePermissions;
var Kind: TTranclucatorStorageKind;
begin
  for Kind := Low(TTranclucatorStorageKind) to High(TTranclucatorStorageKind) do StoragePermissions[Kind] := False;
  SetStoragePermission(storage_planet, True);
end;
{ @end $5A896C }

{ @routine $5A898C TTranclucator_SetStoragePermission }
procedure TTranclucator.SetStoragePermission(Kind: TTranclucatorStorageKind; Enabled: Boolean);
begin
  case Kind of
    storage_planet: StoragePermissions[storage_planet] := Enabled;
    storage_station: StoragePermissions[storage_station] := Enabled;
  end;
end;
{ @end $5A898C }

{ @routine $5A89A4 TTranclucator_GetStoragePermission }
function TTranclucator.GetStoragePermission(Kind: TTranclucatorStorageKind): Boolean;
begin
  Result := False;
  case Kind of
    storage_planet: Result := StoragePermissions[storage_planet];
    storage_station: Result := StoragePermissions[storage_station];
  end;
end;
{ @end $5A89A4 }

{ @routine $5A8ACC TTranclucator_Init }
procedure TTranclucator.Init(AOwnerShip: TShip; Faction: TOwnerId; BasicEquipment: Boolean);
var
  WeaponType: TItemType;
  MaximumHullSize: Integer;

  // @nested $5A89C4 RandomHullLevel
  function RandomHullLevel: Integer; // @addr $5A89C4 @calls "0x005A8CBF"
  begin
    Result := NextRandomIntRange(1, Round(RemapClamped(Galaxy.TechLevel, 3, 8, 1, 8)), RandomState);
  end;

  // @nested $5A8A24 RandomEquipmentLevel
  function RandomEquipmentLevel: Integer; // @addr $5A8A24 @calls "0x005A8CD7,0x005A8D13,0x005A8D3A,0x005A8D61"
  begin
    Result := NextRandomIntRange(1, Round(RemapClamped(Galaxy.TechLevel, 3, 8, 1, 4)), RandomState);
  end;

  // @nested $5A8A84 RandomEquipmentSize
  function RandomEquipmentSize(BaseSize: Integer): Integer; // @addr $5A8A84 @calls "0x005A8BE6,0x005A8C31,0x005A8CE6,0x005A8D22,0x005A8D49,0x005A8D70,0x005A8DBA"
  begin
    Result := NextRandomIntRange(Round(BaseSize * EquipmentSizeFactors[3]),
      Round(BaseSize * EquipmentSizeFactors[4]), RandomState);
  end;

begin
  TypeId := ship_tranclucator;
  if AOwnerShip <> nil then
  begin
    OwnerShip := AOwnerShip;
    CurrentStar := AOwnerShip.CurrentStar;
    CurrentStar.Ships.Add(Self);
  end
  else
  begin
    OwnerShip := nil;
    CurrentStar := nil;
  end;
  OwnerId := Faction;
  HomePlanet := nil;
  CurrentPlanet := nil;
  Position := MakePointF(0, 0);
  MovementDirection := 0;
  Name := '';
  ChameleonActive := False;
  GraphDominator := Galaxy.GraphDominatorSurfacesEnabled;
  if BasicEquipment then
  begin
    CreateAndEquipHull(Round(NextRandomIntRange(200, 300, RandomState) * HullCapacityScale), 1, OwnerId, -1, False);
    CreateAndEquipFuelTanks(10, 1, OwnerId);
    CreateAndEquipEngine(RandomEquipmentSize(EngineBaseSize), 2, OwnerId);
    WeaponType := TItemType(NextRandomIntRange(0, 2, RandomState) + Ord(item_industrial_laser));
    CreateAndEquipWeapon(WeaponType, RandomEquipmentSize(WeaponInfos[WeaponType].AverageSize), 1, OwnerId);
  end
  else
  begin
    MaximumHullSize := Round(RemapClamped(Galaxy.TechLevel, 3, 8, 300, 800) * HullCapacityScale);
    CreateAndEquipHull(NextRandomIntRange(Round(HullCapacityScale * 200), MaximumHullSize, RandomState), RandomHullLevel, OwnerId, -1, False);
    CreateAndEquipEngine(RandomEquipmentSize(EngineBaseSize), RandomEquipmentLevel, OwnerId);
    CreateAndEquipFuelTanks(10, 1, OwnerId);
    CreateAndEquipDefGenerator(RandomEquipmentSize(DefGeneratorBaseSize), RandomEquipmentLevel, OwnerId);
    CreateAndEquipRepairRobot(RandomEquipmentSize(RepairRobotBaseSize), RandomEquipmentLevel, OwnerId);
    CreateAndEquipCargoHook(RandomEquipmentSize(CargoHookBaseSize), RandomEquipmentLevel, OwnerId);
    WeaponType := TItemType(NextRandomIntRange(0, 2, RandomState) + Ord(item_industrial_laser));
    CreateAndEquipWeapon(WeaponType, RandomEquipmentSize(WeaponInfos[WeaponType].AverageSize), 1, OwnerId);
    BaseSkills[skill_accuracy] := NextRandomIntRange(0, Round(RemapClamped(Galaxy.TechLevel, 3, 8, 0, 6)), RandomState);
    BaseSkills[skill_maneuverability] := NextRandomIntRange(0, Round(RemapClamped(Galaxy.TechLevel, 3, 8, 0, 6)), RandomState);
    BaseSkills[skill_technical] := NextRandomIntRange(0, Round(RemapClamped(Galaxy.TechLevel, 3, 8, 0, 6)), RandomState);
  end;
  TechKnowledge := 8;
  if GetCargoFreeSpace < 0 then GetHull.Weight := GetHull.Weight + Abs(GetCargoFreeSpace);
  RefreshGraphicSize;
  RefreshDerivedStats(True);
  RefreshCurrentStanding;
end;
{ @end $5A8ACC }

{ @routine $5A8F24 TTranclucator_SaveToBuffer }
procedure TTranclucator.SaveToBuffer(Buffer: TBufEC);
var Kind: TTranclucatorCollectionKind;
    StorageKind: TTranclucatorStorageKind;
begin
  inherited SaveToBuffer(Buffer);
  if OwnerShip = nil then Buffer.AddDWord(0) else Buffer.AddDWord(OwnerShip.Id);
  Buffer.AddBoolean(FollowOwner);
  Buffer.AddBoolean(SeekItems);
  Buffer.AddBoolean(AutoArrange);
  Buffer.AddIntegerValue(ArtefactSize);
  if ArtefactSystemName = '' then Buffer.AddBoolean(False)
  else
  begin
    Buffer.AddBoolean(True);
    Buffer.AddWideStringZ(ArtefactSystemName);
  end;
  for Kind := Low(TTranclucatorCollectionKind) to High(TTranclucatorCollectionKind) do
    Buffer.AddBoolean(CollectionPermissions[Kind]);
  for StorageKind := Low(TTranclucatorStorageKind) to High(TTranclucatorStorageKind) do Buffer.AddBoolean(StoragePermissions[StorageKind]);
  Buffer.AddBoolean(StoreOnLanding);
end;
{ @end $5A8F24 }

{ @routine $5A9090 TTranclucator_LoadFromBuffer }
procedure TTranclucator.LoadFromBuffer(Buffer: TBufEC; Galaxy: TGalaxy);
var
  I, OldItemCount: Integer;
  Kind: TTranclucatorCollectionKind;
  StorageKind: TTranclucatorStorageKind;

  // @nested $5A9000 ReadOldPermission
  procedure ReadOldPermission(ItemType: TItemType); // @addr $5A9000 @calls "0x005A91C9"
  var Enabled: Boolean;
  begin
    Enabled := Buffer.GetBoolean;
    case ItemType of
      item_food: CollectionPermissions[collect_goods] := Enabled;
      item_custom_artefact: CollectionPermissions[collect_artefacts] := Enabled;
      item_fuel_tanks: CollectionPermissions[collect_equipment] := Enabled;
      item_nodes: CollectionPermissions[collect_stackables] := Enabled;
      item_misc: CollectionPermissions[collect_misc_items] := Enabled;
      item_micro_module: CollectionPermissions[collect_micromodules] := Enabled;
    end;
  end;

begin
  inherited LoadFromBuffer(Buffer, Galaxy);
  OwnerShip := TShip(Buffer.GetUInt32);
  FollowOwner := Buffer.GetBoolean;
  SeekItems := Buffer.GetBoolean;
  AutoArrange := Buffer.GetBoolean;
  ArtefactSize := Buffer.GetInt32;
  if LoadedSaveVersion < 129 then Buffer.GetByte;
  if (LoadedSaveVersion >= 86) then
    if Buffer.GetBoolean then ArtefactSystemName := Buffer.ReadWideString;
  if LoadedSaveVersion >= 131 then
    for Kind := Low(TTranclucatorCollectionKind) to High(TTranclucatorCollectionKind) do
      CollectionPermissions[Kind] := Buffer.GetBoolean
  else
  begin
    if LoadedSaveVersion < 78 then OldItemCount := 68
    else if LoadedSaveVersion < 96 then OldItemCount := 72
    else if LoadedSaveVersion < 127 then OldItemCount := 73
    else OldItemCount := 74;
    for I := 0 to OldItemCount - 1 do ReadOldPermission(MigrateSavedItemType(I));
  end;
  for StorageKind := Low(TTranclucatorStorageKind) to High(TTranclucatorStorageKind) do StoragePermissions[StorageKind] := Buffer.GetBoolean;
  StoreOnLanding := Buffer.GetBoolean;
end;
{ @end $5A9090 }

{ @routine $5A9224 TTranclucator_ResolveLoadedReferences }
procedure TTranclucator.ResolveLoadedReferences(Galaxy: TGalaxy);
begin
  OwnerShip := Galaxy.IdToShip(Integer(OwnerShip), True) as TShip;
  inherited ResolveLoadedReferences(Galaxy);
end;
{ @end $5A9224 }

{ @routine $5A9258 TTranclucator_ClearObjectReferences }
procedure TTranclucator.ClearObjectReferences;
begin
  OwnerShip := nil;
  inherited ClearObjectReferences;
end;
{ @end $5A9258 }

{ @routine $5A9268 TTranclucator_NextDay }
procedure TTranclucator.NextDay;
begin
  inherited NextDay;
  if (ScriptShip <> nil) and HasScriptControl then
  begin
    ScriptNextDay;
    if ScriptShip <> nil then Exit;
  end;
  NextDayLogic;
  if (ScriptShip <> nil) and not HasScriptControl then ScriptNextDay;
end;
{ @end $5A9268 }

{ @routine $5A92BC TTranclucator_NextDayLogic }
procedure TTranclucator.NextDayLogic;
var Stage: Integer;
begin
  Stage := 1;
  try
    if (GetEngine = nil) or (GetFuelTanks = nil) then EquipEssentialInventory;
    Stage := 2;
    if AutoArrange or (OwnerShip = nil) then
    begin
      AutoEquipInventory;
      AutoEquipArtefacts;
    end;
    RepairBrokenEquipmentAtLocation;
    Stage := 3;
    if IsOnPlanet or IsDockedToShip then
    begin
      Stage := 4;
      if StoreOnLanding then
      begin
        Stage := 5;
        if not ConvertToStoredArtefact then UnloadCargoForPlayerOwner;
      end
      else
      begin
        Stage := 6;
        UnloadCargoForPlayerOwner;
        if CargoFreeSpace < 0 then
        begin
          Stage := 7;
          DropCargoUntilNotOverloaded;
          if CargoFreeSpace < 0 then ConvertToStoredArtefact else OrderTakeoff;
        end;
      end;
      Stage := 8;
    end
    else if InNormalSpace then
    begin
      Stage := 9;
      AssignWeaponTargetsInStar;
      Stage := 10;
      if CargoFreeSpace < 0 then
      begin
        Stage := 11;
        DropCargoUntilNotOverloaded;
      end
      else if not (SeekItems and (CargoFreeSpace > 0) and TryCollectPreferredFloatingLoot(50)) then
        if not (SeekItems and TryLandForStorage) then
          if FollowOwner and (OwnerShip <> nil) then
          begin
            Stage := 12;
            OrderFollowShip(OwnerShip, follow_close, False);
          end
          else
          begin
            Stage := 13;
            if not OrderAbsolute then UpdateFreeFlightOrder;
          end;
    end;
  except
    on E: Exception do
    begin
      AppendLogLineThreadSafe(E.ClassName + ' ' + E.Message);
      raise Exception.Create(AnsiString('Error in procedure TTranclucator.NextDayLogic ' + GetFullName(' ') + ' label = ' + WideString(IntToStr(Stage))));
    end;
  end;
end;
{ @end $5A92BC }

{ @routine $5A96AC TTranclucator_GetName }
function TTranclucator.GetName: WideString;
begin
  Result := GetFullName(' ');
end;
{ @end $5A96AC }

{ @routine $5A96CC TTranclucator_GetFullName }
function TTranclucator.GetFullName(const Separator: WideString): WideString;
var Path, DisplayName, TypeName: WideString;
begin
  if Name <> '' then DisplayName := Name
  else DisplayName := LookupLocalizedTextByKey('Artefacts.ArtTranclucator.Name') + '-' + WideString(IntToStr(Id));
  if TypeNameOverrideKey = '' then Result := DisplayName
  else
  begin
    Path := 'ShipType.' + ShipTypeNames[ship_tranclucator].Name + '.' + TypeNameOverrideKey;
    if LanguageDataConfig.CountParamsByPath(Path) > 0 then TypeName := LocalizedText(Path)
    else TypeName := LocalizedText('ShipType.TypeName.' + TypeNameOverrideKey);
    if TypeName <> '' then Result := TypeName + Separator + Name
    else Result := Name;
  end;
end;
{ @end $5A96CC }

{ @routine $5A98C0 TTranclucator_GetGreetingShipCategory }
function TTranclucator.GetGreetingShipCategory: TGreetingShipCategory;
begin
  Result := greeting_ship_transport; // Native default category, also used for transports.
end;
{ @end $5A98C0 }

{ @routine $5A98C4 TTranclucator_GetDominantCareer }
function TTranclucator.GetDominantCareer: TRangerCareer;
begin
  Result := career_warrior;
end;
{ @end $5A98C4 }

{ @routine $5A98C8 TTranclucator_GetHomeStar }
function TTranclucator.GetHomeStar: TStar;
begin
  Result := nil;
end;
{ @end $5A98C8 }

{ @routine $5A98CC TTranclucator_GetStrengthScaledPirateStatus }
function TTranclucator.GetStrengthScaledPirateStatus: TPercent;
begin
  Result := 100;
end;
{ @end $5A98CC }

{ @routine $5A98D0 TTranclucator_GetDesiredCargoFreeSpace }
function TTranclucator.GetDesiredCargoFreeSpace: Integer;
begin
  Result := 0;
end;
{ @end $5A98D0 }

{ @routine $5A98D4 TTranclucator_CanFollowOwnerInCurrentStar }
function TTranclucator.CanFollowOwnerInCurrentStar: Boolean;
begin
  Result := FollowOwner and (OwnerShip <> nil) and (OwnerShip.CurrentStar = CurrentStar) and not OwnerShip.InHyperspace;
end;
{ @end $5A98D4 }

{ @routine $5A990C TTranclucator_RefuelAtLocation }
procedure TTranclucator.RefuelAtLocation;
begin
  if GetFuelTanks <> nil then GetFuelTanks.Fuel := GetFuelTanks.Capacity;
end;
{ @end $5A990C }

{ @routine $5A9934 TTranclucator_RepairBrokenEquipmentAtLocation }
procedure TTranclucator.RepairBrokenEquipmentAtLocation;
begin
  if (GetEngine <> nil) and ((GetEngine.BrokenFlag <> 0) or (GetEngine.ConditionPercent < 1)) then
  begin
    GetEngine.ConditionPercent := 1;
    GetEngine.BrokenFlag := 0;
  end;
  if (GetFuelTanks <> nil) and ((GetFuelTanks.BrokenFlag <> 0) or (GetFuelTanks.ConditionPercent < 1)) then
  begin
    GetFuelTanks.ConditionPercent := 1;
    GetFuelTanks.BrokenFlag := 0;
  end;
end;
{ @end $5A9934 }

{ @routine $5A9A04 TTranclucator_TransferUnequippedCargo }
procedure TTranclucator.TransferUnequippedCargo(Destination: TShip);
var
  I: Integer;
  Item: TEquipment;
  Artefact: TArtefact;
  Good: Byte;

  // @nested $5A99D8 AddGoods
  procedure AddGoods(Good: Byte; Quantity, Cost: Integer); // @addr $5A99D8 @note "Nested helper; caller-popped static link, destination at ParentFrame-4."
  begin
    if Quantity > 0 then
    begin
      Inc(Destination.CargoGoods[Good].Count, Quantity);
      Inc(Destination.CargoGoods[Good].TotalCost, Cost);
    end;
  end;

begin
  for I := Inventory.Count - 1 downto 0 do
  begin
    Item := Inventory[I];
    if Item.EquippedFlag <> 0 then Continue;
    Inventory.Delete(Inventory.IndexOf(Item));
    Destination.Inventory.Add(Item);
  end;
  for I := Artefacts.Count - 1 downto 0 do
  begin
    Artefact := Artefacts[I];
    if Artefact.EquippedFlag <> 0 then Continue;
    Artefacts.Delete(Artefacts.IndexOf(Artefact));
    Destination.Artefacts.Add(Artefact);
  end;
  for Good := Low(TGoodsIndex) to High(TGoodsIndex) do
    with CargoGoods[Good] do
    begin
      AddGoods(Good, Count, TotalCost);
      Count := 0;
      TotalCost := 0;
      PurchasedCount := 0;
      PurchasedTotalCost := 0;
    end;
  RefreshDerivedStats(True);
  if GetPlayer = Destination then GetPlayer.RefreshStorageBubbles;
end;
{ @end $5A9A04 }

{ @routine $5A9B10 TTranclucator_StoreUnequippedCargoAt }
procedure TTranclucator.StoreUnequippedCargoAt(Location: TObject);
var Good: Byte;
    I: Integer;
    Item: TEquipment;
    Artefact: TArtefact;
begin
  if not (Location is TPlanet) or ((Location as TPlanet).OwnerId in [owner_maloc..owner_gaal, owner_pirate]) then
  begin
    for I := Inventory.Count - 1 downto 0 do
    begin
      Item := Inventory[I];
      if Item.EquippedFlag <> 0 then Continue;
      GetPlayer.AddItemToPlayerStorage(Item, Location, -1);
      Inventory.Delete(Inventory.IndexOf(Item));
    end;
    for I := Artefacts.Count - 1 downto 0 do
    begin
      Artefact := Artefacts[I];
      if Artefact.EquippedFlag <> 0 then Continue;
      GetPlayer.AddItemToPlayerStorage(Artefact, Location, -1);
      Artefacts.Delete(Artefacts.IndexOf(Artefact));
    end;
    for Good := Low(TGoodsIndex) to High(TGoodsIndex) do
      with CargoGoods[Good] do
      begin
        GetPlayer.AddGoodsToPlayerStorage(Good, Count, TotalCost, Location, -1);
        Count := 0;
        TotalCost := 0;
        PurchasedCount := 0;
        PurchasedTotalCost := 0;
      end;
    RefreshDerivedStats(True);
    GetPlayer.RefreshStorageBubbles;
  end;
end;
{ @end $5A9B10 }

{ @routine $5A9C40 TTranclucator_UnloadCargoForPlayerOwner }
function TTranclucator.UnloadCargoForPlayerOwner: Boolean;
begin
  Result := False;
  if (OwnerShip <> nil) and (GetPlayer <> nil) and (GetPlayer = OwnerShip) then
  begin
    if IsOnPlanet then
    begin
      StoreUnequippedCargoAt(CurrentPlanet);
      if CargoFreeSpace >= 0 then OrderTakeoff;
      Result := True;
    end
    else if IsDockedToShip then
    begin
      StoreUnequippedCargoAt(DockedTo);
      if (CargoFreeSpace >= 0) and DockedTo.InNormalSpace then OrderTakeoff
      else OrderNone(False);
      Result := True;
    end;
  end;
end;
{ @end $5A9C40 }

{ @routine $5A9CD4 TTranclucator_TryLandForStorage }
function TTranclucator.TryLandForStorage: Boolean;
var I: Integer;
    Location: TObject;
    Planet: TPlanet;
    Ship: TShip;
    Distance, BestDistance: Double;
begin
  Result := False;
  if OwnerShip = nil then Exit;
  if GetPlayer = nil then Exit;
  if GetPlayer <> OwnerShip then Exit;
  if not HasLooseNonScriptItemsOrGoods then Exit;
  BestDistance := 10000;
  Location := nil;
  if GetStoragePermission(storage_planet) then
    for I := 0 to CurrentStar.Planets.Count - 1 do
    begin
      Planet := CurrentStar.Planets[I];
      if not (Planet.OwnerId in [owner_maloc..owner_gaal, owner_pirate]) or (Planet.GetRelationLevelToShip(GetPlayer) < relation_level_normal) then Continue;
      Distance := PointDistance(Position, Planet.GetPosition);
      if BestDistance >= Distance then
      begin
        Location := Planet;
        BestDistance := Distance;
      end;
    end;
  if GetStoragePermission(storage_station) then
    for I := 0 to CurrentStar.Ships.Count - 1 do
    begin
      Ship := CurrentStar.Ships[I];
      if not (Ship is TRuins) or (Ship.GetRelationLevelToShip(GetPlayer) < relation_level_normal) or not Ship.CanDock(Self) then Continue;
      Distance := PointDistance(Position, Ship.Position);
      if BestDistance >= Distance then
      begin
        Location := Ship;
        BestDistance := Distance;
      end;
    end;
  if Location <> nil then
  begin
    OrderLanding(Location, True);
    Result := True;
  end;
end;
{ @end $5A9CD4 }

{ @routine $5A9E84 TTranclucator_ConvertToStoredArtefact }
function TTranclucator.ConvertToStoredArtefact: Boolean;
var I, Index: Integer;
    Location: TObject;
    Artefact: TArtefactTranclucator;
begin
  Result := False;
  StoreOnLanding := False;
  SeekItems := False;
  FollowOwner := False;
  if IsOnPlanet then Location := CurrentPlanet
  else if IsDockedToShip then Location := DockedTo
  else Exit;
  if (OwnerShip <> nil) and (not (Location is TPlanet) or ((Location as TPlanet).OwnerId in [owner_maloc..owner_gaal, owner_pirate])) then
  begin
    EnemyShip := nil;
    TruceShip := nil;
    PartnerShip := nil;
    OrderNone(False);
    AfterburnerActive := False;
    for I := 1 to WeaponCount do Weapons[I].Target := nil;
    if ScriptShip <> nil then (ScriptShip as TScriptShip).Script.UnbindShip(Self);
    if CurrentStar <> nil then
    begin
      Index := CurrentStar.Ships.IndexOf(Self);
      if Index >= 0 then CurrentStar.Ships.Delete(Index);
    end;
    CurrentStar := nil;
    DockedTo := nil;
    CurrentPlanet := nil;
    if GetEngine <> nil then GetEngine.OutputPercent := 100;
    StoreUnequippedCargoAt(Location);
    Artefact := TArtefactTranclucator.Create;
    Artefact.InitTranclucator(GetHull.OwnerId, OwnerShip, Self);
    OwnerShip.AddItemToPlayerStorage(Artefact, Location, -1);
    GetPlayer.RefreshStorageBubbles;
    OwnerShip.RefreshDerivedStats(True);
    ScriptItemsAct(event_pack_tranclucator, Artefact, Location, 0);
    GetPlayer.ScriptItemsAct(event_pack_tranclucator, Artefact, Location, 0);
    Result := True;
  end;
end;
{ @end $5A9E84 }

{ @routine $5AA034 TTranclucator_UpdateFreeFlightOrder }
procedure TTranclucator.UpdateFreeFlightOrder;
begin
  if (EnemyShip <> nil) and (EnemyShip.CurrentStar = CurrentStar) and EnemyShip.InNormalSpace then
    OrderFollowShip(EnemyShip, follow_min_weapon_range, False)
  else if (OwnerShip <> nil) and (OwnerShip.CurrentStar = CurrentStar) and OwnerShip.InNormalSpace then
  begin
    with OwnerShip do
      if (Order = order_follow_ship) and (EnemyShip = OrderTarget) and (EnemyShip <> Self) then
        Self.OrderFollowShip(EnemyShip, follow_min_weapon_range, False)
      else Self.OrderFollowShip(Self.OwnerShip, follow_close, False);
  end
  else if (OwnerShip <> nil) and (OwnerShip.CurrentStar = CurrentStar) and (OwnerShip.CurrentPlanet <> nil) then
    OrderMove(OwnerShip.CurrentPlanet.GetPosition, False)
  else OrderRandomFreeFlightMove;
end;
{ @end $5AA034 }

{ @routine $5AA114 TTranclucator_BuildReachablePlanetQueue }
procedure TTranclucator.BuildReachablePlanetQueue;
begin

end;
{ @end $5AA114 }

{ @routine $5AA118 TTranclucator_CanQueueReachablePlanet }
function TTranclucator.CanQueueReachablePlanet(Planet: TPlanet): Boolean;
begin
  Result := False;
end;
{ @end $5AA118 }

{ @routine $5AA11C TTranclucator_TryCollectPreferredFloatingLoot }
function TTranclucator.TryCollectPreferredFloatingLoot(MaxTravelDays: Integer): Boolean;
var I: Integer;
    Item, TargetItem: TItem;
    HaveTarget: Boolean;
    Distance, BestDistance: Double;
begin
  Result := False;
  if IsEquipmentUsable(GetCargoHook) and (Speed >= 1) then
  begin
    HaveTarget := False;
    TargetItem := nil;
    BestDistance := 10000;
    for I := 0 to CurrentStar.Items.Count - 1 do
    begin
      Item := CurrentStar.Items[I];
      if (CalculateCargoHookPower(GetCargoHook) >= Item.Weight) and
        ((Item.ScriptItem = nil) or (TScriptItem(Item.ScriptItem).Name = '')) and
        not (Item is TArtefactTranclucator) then
      begin
        if Item is TGoods then
        begin
          if not CollectionPermissions[collect_goods] then Continue;
        end
        else if Item is TArtefact then
        begin
          if not CollectionPermissions[collect_artefacts] then Continue;
        end
        else if Item is TMicroModule then
        begin
          if not CollectionPermissions[collect_micromodules] then Continue;
        end
        else if Item is TCountableItem then
        begin
          if not CollectionPermissions[collect_stackables] then Continue;
        end
        else if Item is TUselessItem then
        begin
          if not CollectionPermissions[collect_misc_items] then Continue;
        end
        else if Item.ItemType in [item_fuel_tanks..item_custom_weapon] then
        begin
          if not CollectionPermissions[collect_equipment] then Continue;
        end
        else if not CollectionPermissions[collect_other] then Continue;
        if (CountOtherShipsTargetingItem(Item) <= 0) and (CargoFreeSpace - GetReservedPickupWeight >= Item.Weight) then
        begin
          if IsItemInPickupRange(Item) then AddPickupTarget(Item, False)
          else
          begin
            Distance := PointDistance(Position, Item.Position);
            if (MaxTravelDays >= Distance / Speed) and (BestDistance >= Distance) then
            begin
              TargetItem := Item;
              HaveTarget := True;
              BestDistance := Distance;
            end;
          end;
        end;
      end;
    end;
    if TargetItem <> nil then OrderMove(GetPickupApproachPosition(TargetItem.Position), True);
    if not HaveTarget and (Order = order_move) then OrderNone(False);
    if Order = order_move then Result := True;
  end;
end;
{ @end $5AA11C }

{ @routine $5AA38C TTranclucator_EquipEssentialInventory }
procedure TTranclucator.EquipEssentialInventory;
var I: Integer;
    Item: TItem;
begin
  for I := 1 to Inventory.Count - 1 do
  begin
    Item := Inventory[I];
    case Item.ItemType of
      item_fuel_tanks:
        if GetFuelTanks = nil then EquipItem(Item as TFuelTanks)
        else if GetFuelTanks.Weight > Item.Weight then
        begin
          UnequipSlot(GetFuelTanks.ItemType, 0);
          EquipItem(Item as TFuelTanks);
        end;
      item_engine:
        if GetEngine = nil then EquipItem(Item as TEngine)
        else if CalculateItemEffectiveness(Item) > CalculateItemEffectiveness(GetEngine) then
        begin
          UnequipSlot(GetEngine.ItemType, 0);
          EquipItem(Item as TEngine);
        end;
    end;
  end;
  RefreshDerivedStats(True);
end;
{ @end $5AA38C }

{ @routine $5AA4BC TTranclucator_AssignWeaponTargetsInStar }
procedure TTranclucator.AssignWeaponTargetsInStar;
var I, J, AssignedCount: Integer;
    Ship: TShip;
    Weapon: TWeapon;
    Distance: Double;
    Asteroid: TAsteroid;
begin
  for I := 1 to WeaponCount do
  begin
    Weapon := Weapons[I];
    Weapon.Target := nil;
  end;
  AssignedCount := 0;
  if OwnerShip <> nil then
  begin
    // The native code repeats the owner guard before following its enemy.
    if (OwnerShip <> nil) and (OwnerShip.EnemyShip <> nil) and (OwnerShip.EnemyShip <> Self) and
      (OwnerShip.EnemyShip.CurrentStar = CurrentStar) and OwnerShip.EnemyShip.InNormalSpace then
      for J := 1 to WeaponCount do
      begin
        Weapon := Weapons[J];
        if (Weapon.Target = nil) and IsEquipmentUsable(Weapon) and
          (PointDistanceSquared(Position, OwnerShip.EnemyShip.Position) <= Sqr(GetWeaponRange(Weapon))) then
        begin
          Weapon.Target := OwnerShip.EnemyShip;
          Inc(AssignedCount);
          if WeaponCount = AssignedCount then Exit;
        end;
      end;
    if (EnemyShip <> nil) and (EnemyShip.CurrentStar = CurrentStar) and EnemyShip.InNormalSpace then
      for J := 1 to WeaponCount do
      begin
        Weapon := Weapons[J];
        if (Weapon.Target = nil) and IsEquipmentUsable(Weapon) and
          (PointDistanceSquared(Position, EnemyShip.Position) <= Sqr(GetWeaponRange(Weapon))) then
        begin
          Weapon.Target := EnemyShip;
          Inc(AssignedCount);
          if WeaponCount = AssignedCount then Exit;
        end;
      end;
    if CurrentStar.Battle <> 0 then
      for I := 0 to CurrentStar.Ships.Count - 1 do
      begin
        Ship := CurrentStar.Ships[I];
        if (Ship.OwnerId = owner_dominator) and Ship.InNormalSpace then
        begin
          Distance := PointDistance(Position, Ship.Position);
          for J := 1 to WeaponCount do
          begin
            Weapon := Weapons[J];
            if (Weapon.Target = nil) and IsEquipmentUsable(Weapon) and (GetWeaponRange(Weapon) >= Distance) then
            begin
              Weapon.Target := Ship;
              Inc(AssignedCount);
              if WeaponCount = AssignedCount then Exit;
            end;
          end;
        end;
      end;
    for I := 0 to CurrentStar.Ships.Count - 1 do
    begin
      Ship := CurrentStar.Ships[I];
      if not Ship.InNormalSpace then Continue;
      if Ship = Self then Continue;
      if Ship = OwnerShip then Continue;
      if RelationToShip(Ship) >= RelationBadMin then
        if (Ship <> EnemyShip) and (Ship.EnemyShip <> Self) then Continue;
      for J := 1 to WeaponCount do
        begin
          Weapon := Weapons[J];
          if (Weapon.Target = nil) and IsEquipmentUsable(Weapon) and
            (PointDistanceSquared(Position, Ship.Position) <= Sqr(GetWeaponRange(Weapon))) then
          begin
            Weapon.Target := Ship;
            Inc(AssignedCount);
            if WeaponCount = AssignedCount then Exit;
          end;
        end;
    end;
    if CurrentStar = GetPlayer.CurrentStar then
      for I := 0 to CurrentStar.Asteroids.Count - 1 do
      begin
        Asteroid := CurrentStar.Asteroids[I];
        Distance := PointDistanceSquared(Position, Asteroid.Position);
        if Distance <= AsteroidTargetRangeSquared then
          for J := 1 to WeaponCount do
          begin
            Weapon := Weapons[J];
            if not (Weapon.GetWeaponInfo^.ShotType in [shot_area_damage..shot_rocket]) and
              (Weapon.Target = nil) and IsEquipmentUsable(Weapon) and (Sqr(GetWeaponRange(Weapon)) >= Distance) then
            begin
              Weapon.Target := Asteroid;
              Inc(AssignedCount);
              if WeaponCount = AssignedCount then Exit;
              Break;
            end;
          end;
      end;
  end;
end;
{ @end $5AA4BC }

{ @routine $5AA974 TTranclucator_SelectEnemyShipInStar }
procedure TTranclucator.SelectEnemyShipInStar;
begin
  EnemyShip := nil;
end;
{ @end $5AA974 }

{ @routine $5AA980 TTranclucator_EngageEnemyShip }
procedure TTranclucator.EngageEnemyShip;
begin

end;
{ @end $5AA980 }

{ @routine $5AA984 TTranclucator_RelationToNonRanger }
function TTranclucator.RelationToNonRanger(Ship: TShip): Byte;
begin
  if Ship.TypeId in [ship_dominator, ship_tranclucator] then Result := 50 else Result := 100;
end;
{ @end $5AA984 }

{ @routine $5AA998 TTranclucator_RelationToRanger }
function TTranclucator.RelationToRanger(Ranger: Pointer): Byte;
begin
  Result := 100;
end;
{ @end $5AA998 }

{ @routine $5AA99C TTranclucator_ChangeRelationToRanger }
procedure TTranclucator.ChangeRelationToRanger(Ranger: Pointer; Amount: Integer);
begin

end;
{ @end $5AA99C }

{ @routine $5AA9A0 TTranclucator_ReactToAttack }
procedure TTranclucator.ReactToAttack(Attacker: TShip);
begin
  if OwnerShip <> nil then begin
    if OwnerShip = Attacker then Exit;
    if (Attacker is TTranclucator) and (TTranclucator(Attacker).OwnerShip = OwnerShip) then Exit;
  end;
  EnemyShip := Attacker;
end;
{ @end $5AA9A0 }

{ @routine $5AA9DC TTranclucator_RecomputeFearState }
function TTranclucator.RecomputeFearState: Boolean;
begin
  Result := False;
end;
{ @end $5AA9DC }

{ @routine $5AA9E0 TTranclucator_AcceptsRansomDemandFrom }
function TTranclucator.AcceptsRansomDemandFrom(Ship: TShip): Boolean;
begin
  Result := False;
end;
{ @end $5AA9E0 }

{ @routine $5AA9E4 TTranclucator_TrustsAttackRequester }
function TTranclucator.TrustsAttackRequester(Ship: TShip): Boolean;
begin
  Result := Ship = OwnerShip;
end;
{ @end $5AA9E4 }

{ @routine $5AA9F0 TTranclucator_AcceptsAppealFrom }
function TTranclucator.AcceptsAppealFrom(Ship: TShip): Boolean;
begin
  Result := Ship = OwnerShip;
end;
{ @end $5AA9F0 }

{ @routine $5AA9FC TTranclucator_ProcessCombatDialogue }
procedure TTranclucator.ProcessCombatDialogue;
begin

end;
{ @end $5AA9FC }

{ @routine $5AAA00 TTranclucator_ReactToExtortionDemand }
procedure TTranclucator.ReactToExtortionDemand(Ranger: Pointer);
begin

end;
{ @end $5AAA00 }

{ @routine $5AAA04 TTranclucator_BuildMoneyExtortionResponse }
function TTranclucator.BuildMoneyExtortionResponse(OtherShip: TShip; var Response: WideString; DemandedAmount: Integer): Boolean;
begin
  Result := False;
  Response := 'Talk not supporting';
end;
{ @end $5AAA04 }

{ @routine $5AAA50 TTranclucator_BuildCargoExtortionResponse }
function TTranclucator.BuildCargoExtortionResponse(OtherShip: TShip; var Response: WideString): Boolean;
begin
  Result := False;
  Response := 'Talk not supporting';
end;
{ @end $5AAA50 }

{ @routine $5AAA94 TTranclucator_BuildTrucePaymentResponse }
function TTranclucator.BuildTrucePaymentResponse(OtherShip: TShip; var Response: WideString; OfferedAmount: Integer): Boolean;
begin
  Result := False;
  Response := 'Talk not supporting';
end;
{ @end $5AAA94 }

{ @routine $5AAAE0 TTranclucator_BuildAttackRequestResponse }
function TTranclucator.BuildAttackRequestResponse(Requester: TShip; var Response: WideString; Target: TShip): Boolean;
begin
  Result := True;
  Response := LookupVisibleTalkText('Talk.Tranclucator.Attack.Ok', Requester);
  SetJointAttackTarget(Requester, Target);
  FollowOwner := False;
  SeekItems := False;
end;
{ @end $5AAAE0 }

{ @routine $5AABA4 TTranclucator_AcceptPartnershipOffer }
function TTranclucator.AcceptPartnershipOffer(OtherShip: TShip; var Response: WideString; PaymentAmount: Integer): Boolean;
begin
  Result := False;
  Response := 'Not supporting';
end;
{ @end $5AABA4 }

{ @routine $5AABE8 TTranclucator_BuildPartnershipOfferResponse }
function TTranclucator.BuildPartnershipOfferResponse(OtherShip: TShip; var Response: WideString; PaymentAmount: Integer): Boolean;
begin
  Result := False;
  Response := 'Not supporting';
end;
{ @end $5AABE8 }

{ @routine $5AAC2C TTranclucator_RefreshCurrentStanding }
procedure TTranclucator.RefreshCurrentStanding;
var StandingMode: TStandingOverride;
begin
  StandingMode := GetScriptStandingOverrideMode;
  if StandingMode = override_custom_faction then
  begin
    CurrentStanding := standing_custom;
    Exit;
  end;
  if StandingMode = override_fixed then Exit;
  if OwnerShip = nil then
  begin
    CurrentStanding := standing_unaligned;
    Exit;
  end;
  OwnerShip.RefreshCurrentStanding;
  if (OwnerShip.CurrentStar = CurrentStar) or (OwnerShip.CurrentStanding in [standing_coalition_military, standing_pirate_military]) then
  begin
    CurrentStanding := OwnerShip.CurrentStanding;
    Exit;
  end;
  if OwnerShip.CurrentStanding in [standing_coalition_active, standing_coalition_passive] then
  begin
    if CurrentStar.ControlFaction in [faction_coalition, faction_dominators] then CurrentStanding := standing_coalition_active else CurrentStanding := standing_neutral;
    Exit;
  end;
  if OwnerShip.CurrentStanding in [standing_pirate_passive, standing_pirate_active] then
  begin
    if CurrentStar.ControlFaction in [faction_dominators, faction_pirates] then CurrentStanding := standing_pirate_active else CurrentStanding := standing_neutral;
    Exit;
  end;
  CurrentStanding := OwnerShip.CurrentStanding;
end;
{ @end $5AAC2C }

{ @routine $5AAD14 TTranclucator_EvaluateStatBonus }
function TTranclucator.EvaluateStatBonus(BonusKind: TEquipmentBonusKind; Value: Integer): Single;
const ScannableDamageFlags = [damage_flag_scanner_bonus..damage_flag_droid_block];
begin
  Result := 0;
  if Value = 0 then Exit;
  case BonusKind of
    bonus_armor: Result := Value * 200;
    bonus_fuel_capacity: Result := 0;
    bonus_speed: Result := Value;
    bonus_jump_range: Result := 0;
    bonus_radar_range: Result := 0;
    bonus_scanner_power: Result := Value * 20 * CountWeaponsByDamageFlags(ScannableDamageFlags);
    bonus_repair_points: Result := Value * 10 / Math.Max(0.1, GetHull.GetFragilityFactor([]));
    bonus_hook_power: Result := (Value * 0.1 + Math.Min(Value, HullBaseSize * EquipmentSizeFactors[5])) * 1.0;
    bonus_defense: Result := Value * 5 * 100 / Math.Max(5, 100 - Value) * 45 / Math.Max(5, 45 - Value);
    bonus_energy_damage: Result := Value * 10;
    bonus_splinter_damage: Result := Value * 10;
    bonus_missile_damage: Result := (Ord(GetRadarRange > 0) * 0.9 + 0.1) * (Value * 10);
    bonus_weapon_range: Result := Sqr(Math.Max(100, SmoothedEnemySpeed) / Math.Max(100, SmoothedSpeed)) * Value;
    bonus_hook_range: Result := Value * 0.1;
    bonus_mass: Result := RemapClamped(Value, HullMassEvaluationStart, HullMassEvaluationEnd, 1, 0.333) * 5000;
    bonus_radar_slots:
      if (GetSlotCount(slot_radar) = 0) and (Value > 0) then
        Result := TranclucatorSlotBonusWeights[BonusKind] * 0.3
      else if (GetRadar <> nil) and (Value < 0) then
        Result := -TranclucatorSlotBonusWeights[BonusKind] - TranclucatorSlotBonusWeights[bonus_weapon_slots] * CountMissileWeapons
      else if (GetSlotCount(slot_radar) = 1) and (Value < 0) then
        Result := TranclucatorSlotBonusWeights[BonusKind] * -0.3;
    bonus_scanner_slots:
      if (GetSlotCount(slot_scanner) = 0) and (Value > 0) then
        Result := TranclucatorSlotBonusWeights[BonusKind] * 0.3
      else if (GetScanner <> nil) and (Value < 0) then
        Result := -TranclucatorSlotBonusWeights[BonusKind] - CountWeaponsByDamageFlags(ScannableDamageFlags) * 0.1 * TranclucatorSlotBonusWeights[bonus_weapon_slots]
      else if (GetSlotCount(slot_scanner) = 1) and (Value < 0) then
        Result := TranclucatorSlotBonusWeights[BonusKind] * -0.3;
    bonus_repair_robot_slots:
      if (GetSlotCount(slot_repair_robot) = 0) and (Value > 0) then
        Result := TranclucatorSlotBonusWeights[BonusKind] * 0.3
      else if (GetRepairRobot <> nil) and (Value < 0) then
        Result := -TranclucatorSlotBonusWeights[BonusKind]
      else if (GetSlotCount(slot_repair_robot) = 1) and (Value < 0) then
        Result := TranclucatorSlotBonusWeights[BonusKind] * -0.3;
    bonus_cargo_hook_slots:
      if (GetSlotCount(slot_cargo_hook) = 0) and (Value > 0) then
        Result := TranclucatorSlotBonusWeights[BonusKind] * 0.3
      else if (GetCargoHook <> nil) and (Value < 0) then
        Result := -TranclucatorSlotBonusWeights[BonusKind]
      else if (GetSlotCount(slot_cargo_hook) = 1) and (Value < 0) then
        Result := TranclucatorSlotBonusWeights[BonusKind] * -0.3;
    bonus_defense_slots:
      if (GetSlotCount(slot_defense_generator) = 0) and (Value > 0) then
        Result := TranclucatorSlotBonusWeights[BonusKind] * 0.3
      else if (GetDefGenerator <> nil) and (Value < 0) then
        Result := -TranclucatorSlotBonusWeights[BonusKind]
      else if (GetSlotCount(slot_defense_generator) = 1) and (Value < 0) then
        Result := TranclucatorSlotBonusWeights[BonusKind] * -0.3;
    bonus_weapon_slots:
      begin
        if (GetSlotCount(slot_weapon) < 5) and (Value > 0) then
          Result := Math.Min(Value, 5 - GetSlotCount(slot_weapon)) * TranclucatorSlotBonusWeights[BonusKind];
        if Value < 0 then
          Result := Math.Max(Value, -GetSlotCount(slot_weapon)) * TranclucatorSlotBonusWeights[BonusKind];
        if CountEquippedWeapons > Math.Max(Value + GetSlotCount(slot_weapon), 1) then
          Result := Result - (CountEquippedWeapons - Math.Max(1, Value + GetSlotCount(slot_weapon))) * (TranclucatorSlotBonusWeights[BonusKind] * 0.6);
      end;
    bonus_artefact_slots:
      begin
        if (GetSlotCount(slot_artefact) < DefaultHullSlotCounts[slot_artefact]) and (Value > 0) then
          Result := Math.Min(Value, DefaultHullSlotCounts[slot_artefact] - GetSlotCount(slot_artefact)) * TranclucatorSlotBonusWeights[BonusKind];
        if Value < 0 then
          Result := Math.Max(Value, -GetSlotCount(slot_artefact)) * TranclucatorSlotBonusWeights[BonusKind];
        if (Artefacts <> nil) and (Artefacts.Count > Math.Max(Value + GetSlotCount(slot_artefact), 0)) then Result := -1000;
      end;
    bonus_afterburner_slots:
      if (GetSlotCount(slot_afterburner) = 0) and (Value > 0) then Result := TranclucatorSlotBonusWeights[BonusKind]
      else if (GetSlotCount(slot_afterburner) = 1) and (Value < 0) then Result := -TranclucatorSlotBonusWeights[BonusKind];
    bonus_accuracy..bonus_leadership:
      begin
        if Value > 0 then
          Result := Math.Min(6 - GetEffectiveSkillLevel(EquipmentBonusSkills[BonusKind]), Value) * TranclucatorSkillBonusWeights[BonusKind];
        if (Value > 0) and (Value + GetEffectiveSkillLevel(EquipmentBonusSkills[BonusKind]) > 6) then
          Result := (Value + GetEffectiveSkillLevel(EquipmentBonusSkills[BonusKind]) - 6) * (TranclucatorSkillBonusWeights[BonusKind] * 0.05) + Result;
        if Value < 0 then
          Result := Math.Min(GetEffectiveSkillLevel(EquipmentBonusSkills[BonusKind]), -Value) * -TranclucatorSkillBonusWeights[BonusKind];
        if (Value < 0) and (Value + GetEffectiveSkillLevel(EquipmentBonusSkills[BonusKind]) < 0) then
          Result := (Value + GetEffectiveSkillLevel(EquipmentBonusSkills[BonusKind])) * (TranclucatorSkillBonusWeights[BonusKind] * 0.03) + Result;
      end;
  else
    Result := 0;
  end;
end;
{ @end $5AAD14 }

end.
