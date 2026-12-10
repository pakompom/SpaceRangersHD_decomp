unit aRanger;

interface

uses Classes, EC_BlockPar, EC_Buf, aConst, aGalaxy, aGalaxyStruct, aItem, aNormalShip, aPlanet, aShip;

type
  PQuest = ^TQuest;
  PPlayerOldQuest = ^TPlayerOldQuest;
  TRelationChangeMode = (
    relation_change_cap = 0, relation_change_floor = 1, relation_change_add = 2,
    relation_change_subtract = 3, relation_change_subtract_floor_20 = 4
  ); // @size 0x1

  TRangerCareerValues = array[TRangerCareer] of TPercent;
  TRangerCareerCounters = array[TRangerCareer] of Byte;

  TRangerProgramMask = set of TProgramIndex; // @size 2 Bits 0..11 select program IDs.
  {$Z4}
  TQuestTextKind = (quest_text_offer = 0, quest_text_completion = 1, quest_text_protected_ship_lost = 2); // @size 0x4

  TQuest = record // @size 0x24
    QuestType: TQuestKind; // @offset 0x00
    QuestNumber: Word; // @offset 0x02
    Planet: TPlanet; // @offset 0x04
    DeadlineTurn: Integer; // @offset 0x08
    RewardMoney: Integer; // @offset 0x0C
    ObjectiveTarget: TObject; // @offset 0x10  Can also reference an item, as well as a planet, ship or star.
    Successful: Boolean; // @offset 0x14
    Description: WideString; // @offset 0x18
    CompletionText: WideString; // @offset 0x1C
    SpecialCompletionText: WideString; // @offset 0x20  Protected ship lost after success.
  end;

  TPlayerOldQuest = record // @size 0x10
    Planet: TPlanet; // @offset 0x00
    Description: WideString; // @offset 0x04
    Successful: Boolean; // @offset 0x08
    Declined: Boolean; // @offset 0x09  Permanently declined offer.
    QuestType: TQuestKind; // @offset 0x0A
    QuestNumber: Word; // @offset 0x0C
  end;
  TRanger = class(TNormalShip) // @size 0x560
  public
    PlaceInRating: Word; // @offset 0x510  One-based experience ranking.
    ExcludedFromRating: Boolean; // @offset 0x512  Excludes strength/title eligibility; placement sorting still assigns a position.
    CareerStatus: TRangerCareerValues; // @offset 0x513  TRangerCareer order.
    EminentProgress: TRangerCareerCounters; // @offset 0x516  TRangerCareer order.
    PendingCareerActivity: TRangerCareerCounters; // @offset 0x519  Trader, pirate, warrior.
    PreferredCareer: TRangerCareer; // @offset 0x51C  AI preference; may differ from GetDominantCareer.
    Aggression: Byte; // @offset 0x51D  Initialized in 0..100.
    Quests: TList; // @offset 0x520  Owned PQuest records.
    PrisonTermRemaining: Cardinal; // @offset 0x524
    LastDockedNonPlanetLocation: TShip; // @offset 0x528
    BaseNodes: Integer; // @offset 0x52C
    ProgramCounts: array[TProgramIndex] of Integer; // @offset 0x530

    destructor Destroy; override; // @addr 0x0070154C @note "Requires registered ranger/home-planet state. Removes quests and relation-column entries, adjusts the player index and refreshes galaxy ratings."
    procedure InitializeAtPlanet(Planet: TPlanet; InitialMoney: Integer); virtual; // @addr 0x00701A40 @slot 0xD0 @note "For a fresh inherited TNormalShip instance; creates loadout, career, quests and relation entries and registers it in the galaxy."
    procedure SaveToBuffer(Buffer: TBufEC); override; // @addr 0x007024E8 @slot 0x00
    procedure LoadFromBuffer(Buffer: TBufEC; Galaxy: TGalaxy); override; // @addr 0x00702764 @slot 0x04 @note "Creates the quest list and loads IDs for later resolution; rejects quest counts above 10000."
    procedure ResolveLoadedReferences(Galaxy: TGalaxy); override; // @addr 0x00702A48 @slot 0x08 @note "Resolves quest targets by quest type and LastDockedNonPlanetLocation."
    procedure ClearObjectReferences; override; // @addr 0x00702B80 @slot 0x0C @note "Finalizes and removes quest records and clears LastDockedNonPlanetLocation after inherited reference cleanup."
    procedure NextDay; override; // @addr 0x00702BE4 @slot 0x18
    procedure NextDayLogic; override; // @addr 0x00702E4C @slot 0x1C
    procedure AssignWeaponTargetsInStar; override; // @addr 0x00709B1C @slot 0x20
    function GetName: WideString; override; // @addr 0x00703DDC @slot 0x24
    function GetFullName(const Separator: WideString): WideString; override; // @addr 0x00703DF0 @slot 0x28
    function GetGreetingShipCategory: TGreetingShipCategory; override; // @addr 0x00703F90 @slot 0x30 @note "Returns the ranger category used by ship-greeting filters."
    function GetHomeStar: TStar; override; // @addr 0x00703DD4 @slot 0x34 @note "Requires HomePlanet."
    function GetDominantCareer: TRangerCareer; override; // @addr 0x00703F94 @slot 0x38 @note "Ties favor trader, then pirate."
    function GetStrengthScaledPirateStatus: TPercent; override; // @addr 0x007042EC @slot 0x3C @note "Rounded pirate career status times StrengthInBestRanger, clamped to 0..100."
    function GetDesiredCargoFreeSpace: Integer; override; // @addr 0x00704330 @slot 0x40
    function GetEstimatedMemoryUsage: Integer; override; // @addr 0x007045CC @slot 0x44 @note "Native estimate omits quest/program allocations."
    procedure RefuelAtLocation; override; // @addr 0x00704718 @slot 0x48 @note "Only buys a full refill when its positive cost is affordable."
    function AdjustItemEvaluation(Item: TItem; PriceMode: Byte; Effectiveness: Single): Single; override; // @addr 0x0070CDC8 @slot 0x50
    function EvaluateStatBonus(BonusKind: TEquipmentBonusKind; Value: Integer): Single; override; // @addr 0x0070D378 @slot 0x54
    function EvaluateWeaponDamage(Weapon: TWeapon; IncludeAdditiveBonuses: Boolean; BaseDamage: Single): Single; override; // @addr 0x0070E0D4 @slot 0x58
    procedure RepairBrokenEquipmentAtLocation; override; // @addr 0x007072DC @slot 0x60 @note "Repairs eligible installed items even without sufficient money; subtracts cost only when Money is strictly greater."
    procedure BuildReachablePlanetQueue; override; // @addr 0x007060D8 @slot 0x64 @note "Replaces PlanetQueue; excludes LastDockedPlanet. A scripted system encountered in distance order ends the scan."
    function CanQueueReachablePlanet(Planet: TPlanet): Boolean; override; // @addr 0x00706208 @slot 0x68
    function RelationToNonRanger(Ship: TShip): Byte; override; // @addr 0x007073E4 @slot 0x80
    function RelationToRanger(Ranger: Pointer): Byte; override; // @addr 0x007075F0 @slot 0x74 @note "Two female human pilots receive 100; otherwise reads the stored galaxy-indexed relation."
    procedure ChangeRelationToRanger(Ranger: Pointer; Amount: Integer); override; // @addr 0x00707640 @slot 0x78 @note "Applies the target's Charisma to positive changes, clamps to 0..100, and may break partnership or select an enemy."
    procedure ReactToAttack(Attacker: TShip); override; // @addr 0x00707788 @slot 0x7C @note "Sets EnemyShip and penalizes relations with the attacking ranger or its controlling ranger."
    procedure SelectEnemyShipInStar; override; // @addr 0x0070A154 @slot 0x6C @note "May attempt extortion and assign weapon targets; preserves a prior enemy when no replacement qualifies."
    procedure EngageEnemyShip; override; // @addr 0x0070A5A8 @slot 0x70
    function RecomputeFearState: Boolean; override; // @addr 0x007078F4 @slot 0x84 @note "Updates InFear and can replace EnemyShip; special simulation mode clears fear."
    function AcceptsRansomDemandFrom(Ship: TShip): Boolean; override; // @addr 0x00707F7C @slot 0x88
    function TrustsAttackRequester(Ship: TShip): Boolean; override; // @addr 0x00708D54 @slot 0x8C @note "Relation of at least 30."
    function AcceptsAppealFrom(Ship: TShip): Boolean; override; // @addr 0x00708D6C @slot 0x90 @note "Tests relation plus a relative-strength score against 120; used by TfTalk.RequestProtection and RequestPreserveItems."
    function AcceptPickupItem(Item: TItem): Boolean; override; // @addr 0x0070EB34 @slot 0x94 @note "Always true."
    function AcceptPickupDistance(Item: TItem; Distance: Double): Boolean; override; // @addr 0x0070EB38 @slot 0x98
    procedure ProcessCombatDialogue; override; // @addr 0x0070A738 @slot 0xA0
    procedure ReactToExtortionDemand(Ranger: Pointer); override; // @addr 0x0070A7F8 @slot 0xA4 @note "Can reduce ship/home-planet relations and adds pirate career activity to the requester."
    function BuildMoneyExtortionResponse(OtherShip: TShip; var Response: WideString; DemandedAmount: Integer): Boolean; override; // @addr 0x0070AA98 @slot 0xA8 @note "May execute payment and truce, or open the player's response dialogue; not a text-only query."
    function BuildCargoExtortionResponse(OtherShip: TShip; var Response: WideString): Boolean; override; // @addr 0x0070B2F0 @slot 0xAC @note "Successful requests jettison cargo and establish a truce."
    function BuildTrucePaymentResponse(OtherShip: TShip; var Response: WideString; OfferedAmount: Integer): Boolean; override; // @addr 0x0070B950 @slot 0xB0 @note "Acceptance transfers OfferedAmount from OtherShip to Self and establishes a truce."
    function BuildAttackRequestResponse(Requester: TShip; var Response: WideString; Target: TShip): Boolean; override; // @addr 0x0070BE58 @slot 0xB4 @note "May change relations/career activity even on refusal; acceptance issues a joint attack."
    function AcceptPartnershipOffer(OtherShip: TShip; var Response: WideString; PaymentAmount: Integer): Boolean; override; // @addr 0x0070C874 @slot 0xB8 @note "Calls the eligibility method, then sets PartnerShip/duration and transfers payment. Requires a ranger requester."
    function BuildPartnershipOfferResponse(OtherShip: TShip; var Response: WideString; PaymentAmount: Integer): Boolean; override; // @addr 0x0070C4B0 @slot 0xBC @note "Checks eligibility and formats refusal text; OtherShip must be a ranger. Success does not clear preexisting Response."
    procedure RefreshCurrentStanding; override; // @addr 0x0070EBF8 @slot 0xC4
    procedure RegisterInGalaxyRelations; // @addr 0x00702380 @note "Appends Self and relation entries; requires an unregistered ranger with initialized lists."
    function ProcessPendingPlayerFollowTargeting: Boolean; // @addr 0x00703C9C @note "True only for the pending auto-equip branch; normal follow/weapon assignment returns false."
    function GetCareerSimilarity(Values: TRangerCareerValues): TPercent; // @addr 0x00703FD4 @ida "unsigned __int8 __userpurge $name@<al>(TRanger *Self@<eax>, unsigned int Values@<^0>);" @note "Values occupies the low three bytes of one stack slot; result is the average of 100 minus each career-distance."
    function GetCharacterName: WideString; // @addr 0x0070403C @note "Selects the closest configured ShipCharacter profile; equal similarities retain the earlier profile."
    function GetObjectInfoText(Instance: TObject): WideString; // @addr 0x007043BC @note "Dispatches by object class and radar distance; unsupported objects yield unknown object."
    function CountWingmen: Integer; // @addr 0x00704608 @note "Counts galaxy star-list ships whose PartnerShip is Self; includes docked ships."
    function NeedsStrengthCatchup: Boolean; // @addr 0x00704688
    function NeedsWealthCatchup: Boolean; // @addr 0x007046D0 @note "Either the absolute or relative career threshold can trigger catch-up."
    procedure SimulateUnseenProgression; // @addr 0x00704770 @note "Can grant money, experience, equipment, awards and simulated kills; requires the unseen-day threshold, a player and unresolved Dominators."
    procedure AddTraderCareerActivity(Amount: Byte); // @addr 0x007052D8 @note "Saturates at 100."
    procedure AddPirateCareerActivity(Amount: Byte); // @addr 0x007052FC @note "Saturates at 100."
    procedure AddWarriorCareerActivity(Amount: Byte); // @addr 0x00705320 @note "Saturates at 100."
    procedure ClearPendingCareerActivity; // @addr 0x00705344
    procedure ProcessCareerActivityAndEminentProgress; // @addr 0x007054B4 @note "Clears pending activity even when an NPC already holds a featured title. New titles require a non-excluded ranger in the upper half of the ranking and an undefeated Coalition."
    procedure HalveAllRangerEminentProgress(Career: TRangerCareer); // @addr 0x00705D58 @note "Affects every galaxy ranger, including excluded entries."
    function OrderBestQueuedTradePlanet: Boolean; // @addr 0x00705DBC
    function SelectBestTradePlanetFromQueue: TPlanet; // @addr 0x00705DF0
    function SelectRandomPlanetFromQueue: TPlanet; // @addr 0x007060A4 @note "Borrowed result, nil for an empty queue."
    procedure SelectIdleFreeFlightDestination(UnusedMode: Byte); // @addr 0x00706234 @note "The native UnusedMode comparison has no branch effect. Chooses travel toward combat opportunities only with no cargo, a gripper and a full hull."
    function TryOrderTravelToShipTypeLocation(ShipType: TShipType): Boolean; // @addr 0x00706638 @note "Native distant-system branch tests ships in the current system, rather than the candidate system."
    procedure SelectNearestReachableDestination; // @addr 0x007067B4 @note "Can follow a partner's travel order; otherwise favors short travel to a suitable planet, station or peaceful system."
    procedure SelectAlternateReachableDestination; // @addr 0x00706B90 @note "Excludes the last docked planet/station and can favor leaving their system."
    procedure SellCargoGoods; // @addr 0x00706DD4
    procedure BuyProfitableGoods; // @addr 0x00706E60
    function FindBestQueuedSellPlanetProfitScore(Good: Byte; var BestPlanet: TPlanet; UnitCost: Double): Byte; // @addr 0x00707104 @note "Skips queue index 0. Leaves BestPlanet unchanged unless a candidate improves the score; UnitCost must be nonzero."
    procedure ApplyIllegalGoodsTradeRelationsPenalty(TotalTradeValue: Integer); // @addr 0x00707208
    procedure TryOfferRansomToPursuer; // @addr 0x00707CA4
    procedure ApplyAttackReputationChanges(Victim: TShip; Severity: Double); // @addr 0x00708048 @note "Propagates reactions among nearby ships/planets; can update player achievements. Script-bound victims suppress the relation pass."
    procedure ApplyExtortionReputationPenalty(Victim: TShip); // @addr 0x007085DC @note "Also adds pirate career activity and improves the main pirate planet's relation."
    procedure TryRecruitWingman; // @addr 0x007087F8
    procedure CheckForPartnershipBreakup; // @addr 0x00708BEC
    function ProcessPrisonAndHostileCheck: Boolean; // @addr 0x007091A8 @note "Returns whether imprisonment blocks this turn; may imprison, release or update standing."
    procedure ChangeGlobalRelations(Scope: TObject; Mode: TRelationChangeMode; Amount: Byte; HullTypeMask: THullShipTypeMask; OwnerMask: TOwnerMask); // @addr 0x007092B8
    procedure ChangeShipRelations(Scope: TObject; Mode: TRelationChangeMode; Amount: Byte; HullTypeMask: THullShipTypeMask; OwnerMask: TOwnerMask); // @addr 0x00709428 @note "Scope filters by ship, star or sector; nil selects all. Bulk changes skip scripted ships for which HasScriptControl is true. Masks use ShipToHullType categories and owner IDs, not TShip.TypeId."
    procedure ChangePlanetRelations(Scope: TObject; Mode: TRelationChangeMode; Amount: Byte; OwnerMask: TOwnerMask); // @addr 0x007095EC @ida "void __userpurge $name(TRanger *Self@<eax>, TObject *Scope@<edx>, TRelationChangeMode Mode@<cl>, unsigned __int8 Amount@<^4>, unsigned __int8 OwnerMask@<^0>);" @note "Scope filters by planet, star or sector; nil selects all. Only coalition planets are affected. OwnerMask uses owner IDs as bits."
    function GlobalRelationsShips(Scope: TObject; HullTypeMask: THullShipTypeMask; OwnerMask: TOwnerMask): Byte; // @addr 0x00709880 @note "Averages stored relations for matching ships; empty selection returns 50. A single ship uses its virtual RelationToRanger."
    function GlobalRelationsPlanets(Scope: TObject; OwnerMask: TOwnerMask): Byte; // @addr 0x007099EC @note "Averages Coalition planets in matching stars/sectors; empty selection returns 50. A planet Scope does not narrow this native scan."
    function GetProgramName(ProgramIndex: TProgramIndex): WideString; // @addr 0x0070CA44
    function GetProgramInfoText(ProgramIndex: TProgramIndex): WideString; // @addr 0x0070CAD8
    function HasProgram(ProgramIndex: TProgramIndex): Boolean; // @addr 0x0070CC08 @note "Does not mask or validate ProgramIndex."
    function CountProgramsInFilter(Filter: TRangerProgramMask): Integer; // @addr 0x0070CC18 @note "Sums owned quantities for bits 0..11; higher bits are ignored. Native signed 32-bit additions wrap on overflow."
    function SelectRandomProgramIdFromFilter(Filter: TRangerProgramMask): TProgramIndex; // @addr 0x0070CC48 @note "Selects an allowed ID regardless of inventory counts; deterministic system/turn seed. Empty filter returns zero after 10000 attempts."
    function SelectProgramReward: TProgramIndex; // @addr 0x0070CCAC @note "Favors program 5 until enough copies exist; otherwise selects among IDs 6..11."
    function GetProgramRewardCount(ProgramIndex: TProgramIndex): Integer; // @addr 0x0070CD04 @note "At least one; uses galaxy seed, turn and difficulty."
    procedure ProcessQuestTimersAndOutcomes; // @addr 0x0070ECB4
    function CountFailedQuests(OwnerId: TOwnerId; QuestTypes: TQuestTypes): Integer; // @addr 0x0070F348 @note "Uses player history."
    procedure CheckQuestFailureAward(Quest: PQuest; QuestTypes: TQuestTypes); // @addr 0x0070F56C
    procedure TryTurnInQuests; // @addr 0x0070F5D0
    procedure ArchiveQuest(Index: Integer); // @addr 0x0070F60C
    function TryTurnInAnyQuest(var ResponseText: WideString): Boolean; // @addr 0x0070F69C
    function TryTurnInQuest(Index: Integer; var ResponseText: WideString): Boolean; // @addr 0x0070FF68
    function GrantPlanetQuestReward(Difficulty: Integer; var ExperienceAwarded: Integer): WideString; // @addr 0x00711AB0 @note "Requires CurrentPlanet. Grants an award, program, item or module plus experience and relation effects. The hidden WideString result is cleared on entry; NPC result is empty."
    function GenerateQuestOffer(var Quest: TQuest; var ResponseText: WideString): Boolean; // @addr 0x00712A28 @note "Requires CurrentPlanet."
    function BuildQuestText(Quest: TQuest; Kind: TQuestTextKind): WideString; // @addr 0x00715FEC
    procedure PublishQuestStatus(Quest: PQuest; Outcome: Integer); // @addr 0x00716F7C @note "Outcome: 0=active, positive=completed, negative=failed."
    procedure ProcessShipDestructionQuests(Ship: TShip); // @addr 0x007175D4
    function HasQuestOfType(QuestType: TQuestKind): Boolean; // @addr 0x00717D28
    function ShouldKeepShipForQuests(Ship: TShip): Boolean; // @addr 0x00717D64 @note "Player-only; pending history can also preserve unrelated ships."
    procedure RefreshPlayerQuestTargets; // @addr 0x00717E28 @note "Does nothing for NPC rangers."
  end;

var
  PendingPlayerFollowTarget: TShip = nil; // @addr 0x0080FF70
  PlayerAutomaticControl: Boolean = False; // @addr 0x0080FF74  Auto-equips in the follow helper and uses NPC dialogue branches for the player.
  PlayerEquipmentBrokenThisTurn: Boolean = False; // @addr $80FF78 Set by equipped-item breakage; ShouldContinuePlayerTravel checks it.
  RangerSkillBonusEvaluationWeights: array[TRangerCareer] of array[bonus_accuracy..bonus_leadership] of Integer = (
    (70, 70, 100, 100, 50, 50),
    (100, 80, 80, 80, 70, 50),
    (80, 100, 100, 80, 50, 80)); // @addr $80FF7C Career, then bonus_accuracy..bonus_leadership.
  RangerSlotBonusEvaluationWeights: array[TRangerCareer] of array[bonus_radar_slots..bonus_afterburner_slots] of Integer = (
    (150, 80, 100, 500, 100, 75, 30, 30),
    (100, 150, 150, 500, 150, 150, 30, 50),
    (120, 120, 200, 500, 200, 100, 30, 30)); // @addr $80FFC4 Career, then bonus_radar_slots..bonus_afterburner_slots.
  PlayerOldQuests: TList; // @addr 0x0081B8B0  Owned PPlayerOldQuest records.

{$IFDEF DECOMP_METADATA}
type
  PQuestHistoryList = ^TList;
{$ENDIF}

implementation

uses TextQuest, EC_Cache, EC_CacheBuf, aTransport, aAsteroid, aMissile, aKling, aRuins, Windows, aWarrior, aTranclucator, aPirate, SysUtils, Math, EC_Str, Achievements, Globals, GlobalsV, aMyFunction, aPlayer, aGalaxyEvent, GR_Main;

{ @routine $70154C TRanger_Destroy }
destructor TRanger.Destroy;
var
  I, J, RangerIndex: Integer;
  Planet: TPlanet;
  Quest: PQuest;
  OldQuest: PPlayerOldQuest;
  Star: TStar;
  Ship: TShip;
begin
  Dec(HomePlanet.HomeRangerCount);
  if Quests <> nil then
    for I := Quests.Count - 1 downto 0 do
    begin
      Quest := Quests[I];
      Quests.Delete(I);
      Dispose(Quest);
    end;
  if GetPlayer = Self then
  begin
    for I := PlayerOldQuests.Count - 1 downto 0 do
    begin
      OldQuest := PlayerOldQuests[I];
      PlayerOldQuests.Delete(I);
      Dispose(OldQuest);
    end;
    PlayerOldQuests.Clear;
  end;
  RangerIndex := Galaxy.Rangers.IndexOf(Self);
  for I := 0 to Galaxy.Stars.Count - 1 do
  begin
    Star := Galaxy.Stars[I];
    for J := 0 to Star.Ships.Count - 1 do
    begin
      Ship := Star.Ships[J];
      if Ship.TypeId in [ship_ranger..ship_pirate, station_ranger_center..station_custom] then
        if Ship <> Self then Ship.RangerRelations.Delete(RangerIndex);
    end;
  end;
  for I := 0 to Galaxy.Planets.Count - 1 do
  begin
    Planet := Galaxy.Planets[I];
    Planet.RangerRelations.Delete(RangerIndex);
  end;
  if Galaxy.PlayerRangerIndex = RangerIndex then
  begin
    Galaxy.PlayerRangerIndex := -1;
    SetPlayer(nil, Galaxy);
  end
  else if Galaxy.PlayerRangerIndex > RangerIndex then Dec(Galaxy.PlayerRangerIndex);
  Galaxy.Rangers.Delete(RangerIndex);
  if Galaxy.WealthiestRanger = Self then Galaxy.RefreshRangerWealthStats;
  if Galaxy.StrongestRanger = Self then Galaxy.RefreshRangerStrengthStats;
  Galaxy.RefreshRangerRatingPlaces;
  inherited Destroy;
end;
{ @end $70154C }

{ @routine $701A40 TRanger_InitializeAtPlanet }
procedure TRanger.InitializeAtPlanet(Planet: TPlanet; InitialMoney: Integer);
var
  I, J: Integer;
  OtherPlanet: TPlanet;
  ProgramIndex: TProgramIndex;
  Star: TStar;
  Ship: TShip;
  Ranger: TRanger;

  // @nested $701794 SelectName
  procedure SelectName(Config: TBlockParEC); // @addr 0x00701794 @note "Caller-popped static link; ranger at -4. Tries unused race/faction names and appends an ID suffix when exhausted."
  var
    Index, I, J, LastIndex, FirstIndex: Integer;
    Used: Boolean;
    Other: TRanger;
    Block: TBlockParEC;
  begin
    if (Config <> nil) and (Config.CountBlocks('Ranger') <> 0) then
    begin
      Block := Config.GetBlock('Ranger');
      if OwnerId = RaceToOwner(PilotRace) then Block := Block.GetBlock(OwnerToSys(OwnerId))
      else
      begin
        if Block.CountBlocks(OwnerToSys(OwnerId)) > 0 then Block := Block.GetBlock(OwnerToSys(OwnerId));
        if Block.CountBlocks(OwnerToSys(RaceToOwner(PilotRace))) > 0 then Block := Block.GetBlock(OwnerToSys(RaceToOwner(PilotRace)));
      end;
      FirstIndex := 0;
      LastIndex := Block.GetParamCount - 1;
      Index := NextRandomIntRange(FirstIndex, LastIndex, RandomState);
      for I := FirstIndex to LastIndex do
      begin
        Name := Block.GetParamValue(Index);
        Used := False;
        for J := 0 to Galaxy.Rangers.Count - 1 do
        begin
          Other := Galaxy.Rangers[J];
          if (Self <> Other) and (Other.Name = Name) then
          begin
            Used := True;
            Break;
          end;
        end;
        if not Used then Break;
        IncrementWrapped(Index, FirstIndex, LastIndex);
        if I = LastIndex then Name := Name + ' ' + '-' + IntToStr(Id mod 100 + 1) + '-';
      end;
    end;
  end;

begin
  HomePlanet := Planet;
  CurrentPlanet := HomePlanet;
  CurrentStar := CurrentPlanet.CurrentStar;
  CurrentStar.Ships.Add(Self);
  TypeId := ship_ranger;
  PilotRace := HomePlanet.RaceId;
  OwnerId := RaceToOwner(PilotRace);
  SetMoney(InitialMoney);
  Aggression := SeededRandomIntRange(0, 100, Seed * Cardinal(Galaxy.CurrentTurn));
  LastDockedPlanet := nil;
  LastDockedNonPlanetLocation := nil;
  BaseNodes := 200;
  for ProgramIndex := Low(ProgramCounts) to High(ProgramCounts) do ProgramCounts[ProgramIndex] := 0;
  case NextRandomIntRange(0, 100, RandomState) of
    0..39: PreferredCareer := career_trader;
    40..49: PreferredCareer := career_pirate;
    50..100: PreferredCareer := career_warrior;
  end;
  case PreferredCareer of
    career_trader:
    begin
      CareerStatus[career_trader] := 90;
      CareerStatus[career_pirate] := 5;
      CareerStatus[career_warrior] := 5;
      EminentProgress[career_trader] := 90;
      EminentProgress[career_pirate] := 0;
      EminentProgress[career_warrior] := 0;
      if NextRandomUnitFloat(RandomState) < 0.5 then Inc(BaseSkills[skill_maneuverability]);
      Inc(BaseSkills[skill_technical]);
      if NextRandomUnitFloat(RandomState) < 0.5 then Inc(BaseSkills[skill_technical]);
      Inc(BaseSkills[skill_trading]);
      if NextRandomUnitFloat(RandomState) < 0.5 then Inc(BaseSkills[skill_trading]);
      if NextRandomUnitFloat(RandomState) < 0.5 then Inc(BaseSkills[skill_charisma]);
    end;
    career_pirate:
    begin
      CareerStatus[career_trader] := 30;
      CareerStatus[career_pirate] := 40;
      CareerStatus[career_warrior] := 30;
      EminentProgress[career_trader] := 0;
      EminentProgress[career_pirate] := 70;
      EminentProgress[career_warrior] := 0;
      Inc(BaseSkills[skill_accuracy]);
      Inc(BaseSkills[skill_accuracy]);
      if NextRandomUnitFloat(RandomState) < 0.5 then Inc(BaseSkills[skill_maneuverability]);
      if NextRandomUnitFloat(RandomState) < 0.5 then Inc(BaseSkills[skill_maneuverability]);
      if NextRandomUnitFloat(RandomState) < 0.5 then Inc(BaseSkills[skill_trading]);
      if NextRandomUnitFloat(RandomState) < 0.5 then Inc(BaseSkills[skill_trading]);
      Inc(BaseSkills[skill_charisma]);
      if NextRandomUnitFloat(RandomState) < 0.5 then Inc(BaseSkills[skill_charisma]);
      if NextRandomUnitFloat(RandomState) < 0.5 then Inc(BaseSkills[skill_leadership]);
    end;
    career_warrior:
    begin
      CareerStatus[career_trader] := 30;
      CareerStatus[career_pirate] := 30;
      CareerStatus[career_warrior] := 40;
      EminentProgress[career_trader] := 0;
      EminentProgress[career_pirate] := 0;
      EminentProgress[career_warrior] := 90;
      if NextRandomUnitFloat(RandomState) < 0.5 then Inc(BaseSkills[skill_maneuverability]);
      if NextRandomUnitFloat(RandomState) < 0.5 then Inc(BaseSkills[skill_maneuverability]);
      if NextRandomUnitFloat(RandomState) < 0.5 then Inc(BaseSkills[skill_trading]);
      if NextRandomUnitFloat(RandomState) < 0.5 then Inc(BaseSkills[skill_accuracy]);
      if NextRandomUnitFloat(RandomState) < 0.5 then Inc(BaseSkills[skill_technical]);
      if NextRandomUnitFloat(RandomState) < 0.5 then Inc(BaseSkills[skill_technical]);
      if NextRandomUnitFloat(RandomState) < 0.5 then Inc(BaseSkills[skill_leadership]);
      if NextRandomUnitFloat(RandomState) < 0.2 then Inc(BaseSkills[skill_leadership]);
    end;
  end;
  ClearPendingCareerActivity;
  Name := '';
  SelectName(ModShipNameConfig);
  if Length(GetName) = 0 then SelectName(LanguageDataConfig.GetBlock('ShipName'));
  ChameleonActive := False;
  GraphDominator := Galaxy.GraphDominatorSurfacesEnabled and not (Self is TPlayer);
  CreateAndEquipHull(Round(HullBaseSize * EquipmentSizeFactors[5]), 1, RaceToOwner(PilotRace), SelectRandomHullSeries, HomePlanet.OwnerId = owner_pirate);
  CreateAndEquipFuelTanks(Round(FuelTanksBaseSize * EquipmentSizeFactors[5]), 1, OwnerId);
  CreateAndEquipEngine(Round(EquipmentSizeFactors[NextRandomIntRange(1, 2, RandomState)] * EngineBaseSize), NextRandomIntRange(1, 2, RandomState), OwnerId);
  if GetSlotCountForItemType(item_cargo_hook) > 0 then CreateAndEquipCargoHook(CargoHookBaseSize, NextRandomIntRange(1, 2, RandomState), OwnerId);
  if GetSlotCount(slot_weapon) > WeaponCount then CreateAndEquipWeapon(item_industrial_laser, WeaponInfos[item_industrial_laser].AverageSize, 1, OwnerId);
  if GetSlotCountForItemType(item_radar) > 0 then CreateAndEquipRadar(Round(EquipmentSizeFactors[NextRandomIntRange(2, 4, RandomState)] * RadarBaseSize), 1, OwnerId);
  RefreshDerivedStats(True);
  RefreshCurrentStanding;
  SmoothedSpeed := Speed;
  SmoothedEnemySpeed := Speed;
  BuyEquipmentAtLocation(True);
  BuyEquipmentAtLocation(True);
  BuyEquipmentAtLocation(True);
  BuyEquipmentAtLocation(True);
  for I := 0 to Galaxy.Planets.Count - 1 do
  begin
    OtherPlanet := Galaxy.Planets[I];
    OtherPlanet.RangerRelations.Add(Pointer(OwnerRelations[RaceToOwner(OtherPlanet.RaceId), RaceToOwner(PilotRace)]));
  end;
  Galaxy.Rangers.Add(Self);
  for I := 0 to Galaxy.Stars.Count - 1 do
  begin
    Star := Galaxy.Stars[I];
    for J := 0 to Star.Ships.Count - 1 do
    begin
      Ship := Star.Ships[J];
      if (Ship.TypeId in [ship_ranger..ship_pirate, station_ranger_center..station_custom]) and (Ship <> Self) then
        Ship.RangerRelations.Add(Pointer(OwnerRelations[RaceToOwner(Ship.PilotRace), RaceToOwner(PilotRace)]));
    end;
  end;
  for I := 0 to Galaxy.Rangers.Count - 1 do
  begin
    Ranger := Galaxy.Rangers[I];
    RangerRelations.Add(Pointer(OwnerRelations[RaceToOwner(PilotRace), RaceToOwner(Ranger.PilotRace)]));
  end;
  Galaxy.RefreshRangerRatingPlaces;
  Quests := TList.Create;
  PrisonTermRemaining := 0;
end;
{ @end $701A40 }

{ @routine $702380 TRanger_RegisterInGalaxyRelations }
procedure TRanger.RegisterInGalaxyRelations;
var
  Planet: TPlanet;
  I, J: Integer;
  Ranger: TRanger;
  Star: TStar;
  Ship: TShip;
begin
  for I := 0 to Galaxy.Planets.Count - 1 do
  begin
    Planet := Galaxy.Planets[I];
    Planet.RangerRelations.Add(Pointer(OwnerRelations[RaceToOwner(Planet.RaceId), OwnerId]));
  end;
  Galaxy.Rangers.Add(Self);
  for I := 0 to Galaxy.Stars.Count - 1 do
  begin
    Star := Galaxy.Stars[I];
    for J := 0 to Star.Ships.Count - 1 do
    begin
      Ship := Star.Ships[J];
      if (Ship.TypeId in [ship_ranger..ship_pirate, station_ranger_center..station_custom]) then begin
        if Ship = Self then Continue;
        Ship.RangerRelations.Add(Pointer(OwnerRelations[Ship.OwnerId, OwnerId]));
      end;
    end;
  end;
  for I := 0 to Galaxy.Rangers.Count - 1 do
  begin
    Ranger := Galaxy.Rangers[I];
    RangerRelations.Add(Pointer(OwnerRelations[OwnerId, Ranger.OwnerId]));
  end;
end;
{ @end $702380 }

{ @routine $7024E8 TRanger_SaveToBuffer }
procedure TRanger.SaveToBuffer(Buffer: TBufEC);
var
  I, Count: Integer;
  Quest: PQuest;
  ProgramIndex: TProgramIndex;
begin
  inherited SaveToBuffer(Buffer);
  Buffer.AddAnsiChar(AnsiChar(CareerStatus[career_trader]));
  Buffer.AddAnsiChar(AnsiChar(CareerStatus[career_pirate]));
  Buffer.AddAnsiChar(AnsiChar(CareerStatus[career_warrior]));
  Buffer.AddAnsiChar(AnsiChar(EminentProgress[career_trader]));
  Buffer.AddAnsiChar(AnsiChar(EminentProgress[career_pirate]));
  Buffer.AddAnsiChar(AnsiChar(EminentProgress[career_warrior]));
  Buffer.AddAnsiChar(AnsiChar(PreferredCareer));
  Buffer.AddAnsiChar(AnsiChar(Aggression));
  Count := Quests.Count;
  Buffer.AddWideChar(WideChar(Count));
  for I := 0 to Count - 1 do
  begin
    Quest := PQuest(Quests[I]);
    Buffer.AddAnsiChar(AnsiChar(Quest.QuestType));
    Buffer.AddWideChar(WideChar(Quest.QuestNumber));
    Buffer.AddIntegerValue(Quest.DeadlineTurn);
    Buffer.AddIntegerValue(Quest.RewardMoney);
    if Quest.Planet = nil then Buffer.AddDWord(0) else Buffer.AddDWord(Quest.Planet.Id);
    if Quest.ObjectiveTarget is TPlanet then Buffer.AddDWord((Quest.ObjectiveTarget as TPlanet).Id)
    else if Quest.ObjectiveTarget is TShip then Buffer.AddDWord((Quest.ObjectiveTarget as TShip).Id)
    else if Quest.ObjectiveTarget is TArtefact then Buffer.AddDWord((Quest.ObjectiveTarget as TArtefact).Id)
    else if Quest.ObjectiveTarget is TStar then Buffer.AddDWord((Quest.ObjectiveTarget as TStar).Id)
    else Buffer.AddDWord(0);
    Buffer.AddBoolean(Quest.Successful);
    Buffer.AddWideStringZ(Quest.Description);
    Buffer.AddWideStringZ(Quest.CompletionText);
    Buffer.AddWideStringZ(Quest.SpecialCompletionText);
  end;
  Buffer.AddAnsiChar(AnsiChar(PendingCareerActivity[career_trader]));
  Buffer.AddAnsiChar(AnsiChar(PendingCareerActivity[career_pirate]));
  Buffer.AddAnsiChar(AnsiChar(PendingCareerActivity[career_warrior]));
  Buffer.AddDWord(PrisonTermRemaining);
  if LastDockedNonPlanetLocation = nil then Buffer.AddDWord(0)
  else Buffer.AddDWord(LastDockedNonPlanetLocation.Id);
  Buffer.AddIntegerValue(BaseNodes);
  for ProgramIndex := Low(ProgramCounts) to High(ProgramCounts) do Buffer.AddIntegerValue(ProgramCounts[ProgramIndex]);
  Buffer.AddBoolean(ExcludedFromRating);
end;
{ @end $7024E8 }

{ @routine $702764 TRanger_LoadFromBuffer }
procedure TRanger.LoadFromBuffer(Buffer: TBufEC; Galaxy: TGalaxy);
var
  I, Count: Integer;
  Quest: PQuest;
  ProgramIndex: TProgramIndex;
begin
  inherited LoadFromBuffer(Buffer, Galaxy);
  if (LoadedSaveVersion < 139) and (CreationTurn < 666) then CreationTurn := 667;
  CareerStatus[career_trader] := Buffer.GetByte;
  CareerStatus[career_pirate] := Buffer.GetByte;
  CareerStatus[career_warrior] := Buffer.GetByte;
  EminentProgress[career_trader] := Buffer.GetByte;
  EminentProgress[career_pirate] := Buffer.GetByte;
  EminentProgress[career_warrior] := Buffer.GetByte;
  PreferredCareer := TRangerCareer(Buffer.GetByte);
  Aggression := Buffer.GetByte;
  { Native loading uses the custom list; fresh initialization uses TList. }
  Quests := TObjectList.Create;
  Count := Buffer.GetWord;
  { The signed lower bound is retained even though GetWord cannot return it. }
  if (Count < 0) or (Count > MaxSavedListCount) then raise EAbort.Create('Err in FQuests load');
  for I := 0 to Count - 1 do
  begin
    New(Quest);
    Quests.Add(Quest);
    Quest.QuestType := TQuestKind(Buffer.GetByte);
    Quest.QuestNumber := Buffer.GetWord;
    Quest.DeadlineTurn := Buffer.GetInt32;
    Quest.RewardMoney := Buffer.GetInt32;
    Quest.Planet := TPlanet(Buffer.GetUInt32);
    Quest.ObjectiveTarget := TObject(Buffer.GetUInt32);
    Quest.Successful := Buffer.GetBoolean;
    Quest.Description := Buffer.ReadWideString;
    Quest.CompletionText := Buffer.ReadWideString;
    Quest.SpecialCompletionText := Buffer.ReadWideString;
    if LoadedSaveVersion <= 141 then Buffer.GetUInt32;
  end;
  PendingCareerActivity[career_trader] := Buffer.GetByte;
  PendingCareerActivity[career_pirate] := Buffer.GetByte;
  PendingCareerActivity[career_warrior] := Buffer.GetByte;
  if LoadedSaveVersion >= 60 then PrisonTermRemaining := Buffer.GetUInt32
  else PrisonTermRemaining := Buffer.GetByte;
  LastDockedNonPlanetLocation := TShip(Buffer.GetUInt32);
  BaseNodes := Buffer.GetInt32;
  if LoadedSaveVersion < 49 then
  begin
    ProgramCounts[program_keller_call] := 0;
    for ProgramIndex := program_logical_negation to High(ProgramCounts) do ProgramCounts[ProgramIndex] := Buffer.GetInt32;
  end
  else
    for ProgramIndex := Low(ProgramCounts) to High(ProgramCounts) do ProgramCounts[ProgramIndex] := Buffer.GetInt32;
  if LoadedSaveVersion >= 110 then ExcludedFromRating := Buffer.GetBoolean;
end;
{ @end $702764 }

{ @routine $702A48 TRanger_ResolveLoadedReferences }
procedure TRanger.ResolveLoadedReferences(Galaxy: TGalaxy);
var
  I, Count: Integer;
  Quest: PQuest;
begin
  inherited ResolveLoadedReferences(Galaxy);
  Count := Quests.Count;
  for I := 0 to Count - 1 do
  begin
    Quest := PQuest(Quests[I]);
    Quest.Planet := Galaxy.IdToPlanet(Cardinal(Quest.Planet)) as TPlanet;
    case Quest.QuestType of
      quest_kind_deliver_letter: Quest.ObjectiveTarget := Galaxy.IdToPlanet(Cardinal(Quest.ObjectiveTarget)) as TPlanet;
      quest_kind_destroy_ship: Quest.ObjectiveTarget := Galaxy.IdToShip(Cardinal(Quest.ObjectiveTarget), True) as TShip;
      quest_kind_text_adventure: Quest.ObjectiveTarget := Galaxy.IdToPlanet(Cardinal(Quest.ObjectiveTarget)) as TPlanet;
      quest_kind_defend_system: Quest.ObjectiveTarget := TObject(Galaxy.IdToStar(Cardinal(Quest.ObjectiveTarget))) as TStar;
      quest_kind_protect_ship: Quest.ObjectiveTarget := Galaxy.IdToShip(Cardinal(Quest.ObjectiveTarget), True) as TShip;
    end;
  end;
  LastDockedNonPlanetLocation := Galaxy.IdToShip(Cardinal(LastDockedNonPlanetLocation), False) as TShip;
end;
{ @end $702A48 }

{ @routine $702B80 TRanger_ClearObjectReferences }
procedure TRanger.ClearObjectReferences;
var
  I: Integer;
  Quest: PQuest;
begin
  inherited ClearObjectReferences;
  for I := Quests.Count - 1 downto 0 do
  begin
    Quest := PQuest(Quests[I]);
    Quests.Delete(I);
    Dispose(Quest);
  end;
  Quests.Clear;
  LastDockedNonPlanetLocation := nil;
end;
{ @end $702B80 }

{ @routine $702BE4 TRanger_NextDay }
procedure TRanger.NextDay;
begin
  inherited NextDay;
  try
    if IsFemaleHumanPilot then PreferredCareer := career_trader;
    ProcessCareerActivityAndEminentProgress;
    ProcessQuestTimersAndOutcomes;
    if GetPlayer = Self then
    begin
      PlayerEquipmentBrokenThisTurn := False;
      if not ProcessPendingPlayerFollowTargeting then Exit;
    end;
    if (ScriptShip <> nil) and HasScriptControl then
    begin
      ScriptNextDay;
      if ScriptShip <> nil then
      begin
        if PrisonTermRemaining > 0 then ProcessPrisonAndHostileCheck;
        Exit;
      end;
    end;
    NextDayLogic;
    if (ScriptShip <> nil) and not HasScriptControl then ScriptNextDay;
  except
    on E: Exception do
    begin
      AppendLogLineThreadSafe(E.ClassName + ' ' + E.Message);
      raise Exception.Create('Error in procedure TRanger.NextDay ' + GetFullName(' '));
    end;
  end;
end;
{ @end $702BE4 }

{ @routine $702E4C TRanger_NextDayLogic }
procedure TRanger.NextDayLogic;
var
  Location: TPlanet;
  Stage: Integer;
begin
  Stage := 0;
  try
    if CurrentPlanet <> nil then
    begin
      Stage := 1;
      if CurrentPlanet.OwnerId in [owner_maloc..owner_gaal, owner_pirate] then
      begin
        Stage := 2;
        TryTurnInQuests;
        if ProcessPrisonAndHostileCheck then Exit;
        RefuelAtLocation;
        RepairBrokenEquipmentAtLocation;
        AutoEquipInventory;
        OptimizeInventory;
        BuildReachablePlanetQueue;
        SellCargoGoods;
        RefuelAtLocation;
        ReloadWeaponAmmo;
        if not RepairHullAtLocation then
        begin
          BuyEquipmentAtLocation(False);
          RestoreEssentialEquipment;
          if not ScanForCollectableItems and NeedsWealthCatchup and (CountWingmen = 0) and (PartnerShip = nil) then BuyProfitableGoods;
          if GetPlayer <> Self then SimulateUnseenProgression;
          TrainSkillsAutomatically;
          OrderTakeoff;
        end;
      end
      else OrderTakeoff;
      Exit;
    end;
    Stage := 3;
    if DockedTo <> nil then
    begin
      Stage := 4;
      if not (DockedTo.TypeId in [station_ranger_center..station_custom]) then
      begin
        if DockedTo.InNormalSpace then OrderTakeoff else OrderNone(False);
        Exit;
      end;
      SynchronizeDockedLocation;
      case DockedTo.TypeId of
        station_ranger_center:
        begin
          DepositCarriedNodes;
          TrainSkillsAutomatically;
        end;
        station_military_base: if (Rank < 6) or ((GetPlayer <> nil) and (GetPlayer.Rank >= 7)) then TryPromoteRank;
      end;
      if GetPlayer <> Self then SimulateUnseenProgression;
      RepairBrokenEquipmentAtLocation;
      AutoEquipInventory;
      OptimizeInventory;
      BuildReachablePlanetQueue;
      SellCargoGoods;
      RefuelAtLocation;
      ReloadWeaponAmmo;
      if Galaxy.FindMilitaryBaseInTransit = DockedTo then Exit;
      if not RepairHullAtLocation then
      begin
        BuyEquipmentAtLocation(False);
        RestoreEssentialEquipment;
        RepairBrokenEquipmentAtLocation;
        if DockedTo.InNormalSpace then OrderTakeoff else OrderNone(False);
      end;
      Exit;
    end;
    Stage := 5;
    if not InNormalSpace then Exit;
    Stage := 7;
    if (GetPlayer <> Self) and ((Integer(Seed) + Galaxy.CurrentTurn) mod 53 = 0) then SimulateUnseenProgression;
    AutoApplyMicroModules;
    BuildReachablePlanetQueue;
    if RecomputeFearState then TryOfferRansomToPursuer;
    AssignWeaponTargetsInStar;
    CheckForPartnershipBreakup;
    TryRecruitWingman;
    if PartnerShip <> nil then
    begin
      if not InFear then
      begin
        if ((OrderTarget = PartnerShip) or (OrderTarget = PartnerShip.OrderTarget)) and not OrderAbsolute and
          ((OrderTarget = PartnerShip) or not (Order in [order_none, order_move])) then
        begin
          TryCollectBestFloatingItem(0);
          if TryMirrorPartnerTravelOrders then Exit;
        end;
      end
      else if (Order in [order_land, order_jump]) and ((OrderTarget = PartnerShip.OrderTarget) or (EstimateOrderTravelTurns < 4)) then Exit;
    end;
    if (EnemyShip <> nil) and (OrderTarget = EnemyShip) and (EnemyShip.CurrentPlanet <> nil) and
      (NextRandomUnitFloat(RandomState) < 0.2) then OrderNone(False);
    ProcessCombatDialogue;
    AfterburnerActive := False;
    if InFear then
    begin
      Stage := 8;
      if PartnerShip <> nil then
      begin
        if PartnerShip.CurrentStar = CurrentStar then SelectAlternateReachableDestination
        else if (PartnerShip.CurrentStar.ControlFaction = faction_coalition) and (PartnerShip.CurrentStar.Status.HostileFaction = '') then
        begin
          if (PartnerShip.Order = order_jump) and (PartnerShip.OrderTarget is TStar) and
            (PartnerShip.OrderTarget <> CurrentStar) and (PartnerShip.OrderTarget <> PartnerShip.CurrentStar) and
            ((PartnerShip.OrderTarget as TStar).ControlFaction = faction_coalition) and
            ((PartnerShip.OrderTarget as TStar).Status.HostileFaction = '') then
          begin
            OrderJump(PartnerShip.OrderTarget as TStar, True);
            Exit;
          end;
          OrderJump(PartnerShip.CurrentStar, True);
          Exit;
        end
        else SelectAlternateReachableDestination;
      end
      else
      begin
        SelectAlternateReachableDestination;
        if GetCarriedNodeCount > 0 then TryOrderTravelToShipTypeLocation(station_ranger_center);
        if (BlazerShip <> nil) and (BlazerShip.CurrentStar = CurrentStar) and BlazerShip.InNormalSpace and (Aggression < 40) then NavigateToEscapePlanet(True);
        if (Order <> order_land) and (Order <> order_jump) then EngageEnemyShip
        else
        begin
          if (EstimateOrderTravelTurns > 4) and (EnemyShip <> nil) and (EnemyShip.OrderTarget = Self) and
            (EnemyShip.TypeId in [ship_ranger, ship_pirate]) and (EnemyShip.EstimateOrderTravelTurns < 3) and
            (NextRandomUnitFloat(RandomState) < 0.2) and ((Integer(Seed) + Galaxy.CurrentTurn) mod 2 = 0) then
            if JettisonCargoGoodsTowardTargetValue(Max(200, Galaxy.ComputeScaledMiniMoney(OwnerId) div 2)) then NotifyFearCargoDrop(EnemyShip);
        end;
      end;
      if (Order = order_land) or (Order = order_jump) then UpdateAfterburnerState;
    end
    else
    begin
      Stage := 9;
      if PartnerShip <> nil then
      begin
        if (PartnerShip.CurrentStar = CurrentStar) and (PartnerShip.Order in [order_none, order_move]) and not OrderAbsolute then TryCollectBestFloatingItem(2)
        else TryCollectBestFloatingItem(0);
        if (PartnerShip.CurrentStar = CurrentStar) and not OrderAbsolute then
        begin
          if (PartnerShip.EnemyShip <> nil) and
            ((PartnerShip.OrderTarget = PartnerShip.EnemyShip) or (PartnerShip.EnemyShip.OrderTarget = PartnerShip)) and
            (not IsFemaleHumanPilot or not PartnerShip.EnemyShip.IsFemaleHumanPilot) then
          begin
            EnemyShip := PartnerShip.EnemyShip;
            EngageEnemyShip;
          end
          else if (EnemyShip <> nil) and EnemyShip.InNormalSpace and (PartnerShip.OrderTarget is TShip) and
            (PartnerShip.GetRelationLevelToShip(PartnerShip.OrderTarget as TShip) = relation_level_hostile) and
            (PartnerShip.GetRelationLevelToShip(EnemyShip) = relation_level_hostile) then EngageEnemyShip;
        end;
        if (Order = order_follow_ship) and (OrderTarget <> PartnerShip) and (GetRelationLevelToShip(OrderTarget as TShip) <> relation_level_hostile) then OrderNone(False);
        if (Order = order_none) and HasCargoGoods and (GetDesiredCargoFreeSpace > CargoFreeSpace) then SelectNearestReachableDestination;
        if Order = order_none then
          if (GetHull.Weight - GetDesiredCargoFreeSpace < GetCarriedItemWeight) or
            ((GetHullIntegrityPercent < 70) and HasHullDamageOrBrokenEquippedItems) then SelectNearestReachableDestination;
        if (Order = order_none) and (HasInactiveDirectEquipment <> 0) and (GetDesiredCargoFreeSpace > CargoFreeSpace) then SelectNearestReachableDestination;
        if (Order = order_none) or (OrderTarget = PartnerShip) or ((Order = order_jump) and not OrderAbsolute) then TryMirrorPartnerTravelOrders;
        if (Order = order_none) and CanRefuel then SelectNearestReachableDestination;
        if (Order = order_none) and (GetCarriedNodeCount > 0) then TryOrderTravelToShipTypeLocation(station_ranger_center);
        if (Order = order_none) and CanPromoteRank then TryOrderTravelToShipTypeLocation(station_military_base);
      end
      else
      begin
        if not TryCollectBestFloatingItem(50) and not OrderAbsolute then
        begin
          SelectEnemyShipInStar;
          EngageEnemyShip;
        end;
        if (Order = order_none) and (GetCarriedNodeCount > 0) then TryOrderTravelToShipTypeLocation(station_ranger_center);
        if (Order = order_none) and CanPromoteRank then TryOrderTravelToShipTypeLocation(station_military_base);
        if (Order = order_none) and HasCargoGoods and (GetDesiredCargoFreeSpace > CargoFreeSpace) then
          if NeedsWealthCatchup then OrderBestQueuedTradePlanet
          else SelectNearestReachableDestination;
        if Order = order_none then
          if (GetHull.Weight - GetDesiredCargoFreeSpace < GetCarriedItemWeight) or
            HasHullDamageOrBrokenEquippedItems or CanRefuel then SelectNearestReachableDestination;
        if (Order = order_none) and (HasInactiveDirectEquipment <> 0) and (GetDesiredCargoFreeSpace > CargoFreeSpace) then SelectNearestReachableDestination;
      end;
      if (Order = order_none) and not InFear then SelectIdleFreeFlightDestination(0);
      if Order = order_none then
      begin
        Location := SelectBestTradePlanetFromQueue;
        if (Location = nil) and (GetHull.HullPoints < GetHull.Weight) then Location := SelectRandomPlanetFromQueue;
        if Location <> nil then
          if CurrentStar = Location.CurrentStar then OrderLanding(Location, False)
          else OrderJump(Location.CurrentStar, False);
      end;
    end;
    if Order = order_none then NavigateToEscapePlanet(False);
    if Order = order_none then OrderRandomFreeFlightMove;
  except
    on E: Exception do
    begin
      AppendLogLineThreadSafe(E.ClassName + ' ' + E.Message);
      raise Exception.Create('Error in procedure TRanger.NextDayLogic ' + GetFullName(' ') + ' label = ' + IntToStr(Stage));
    end;
  end;
end;
{ @end $702E4C }

{ @routine $703C9C TRanger_ProcessPendingPlayerFollowTargeting }
function TRanger.ProcessPendingPlayerFollowTargeting: Boolean;
var
  I: Integer;
  Weapon: TWeapon;
begin
  if PlayerAutomaticControl then
  begin
    Result := True;
    AutoEquipInventory;
    Exit;
  end;
  if (EnemyShip <> nil) and (EnemyShip.CurrentStar <> CurrentStar) then EnemyShip := nil;
  if PendingPlayerFollowTarget <> nil then
  begin
    if PendingPlayerFollowTarget.InNormalSpace and InNormalSpace and (PendingPlayerFollowTarget.CurrentStar = CurrentStar) then
    begin
      OrderFollowShip(PendingPlayerFollowTarget, follow_min_weapon_range, False);
      for I := 1 to WeaponCount do
      begin
        Weapon := Weapons[I];
        if IsEquipmentUsable(Weapon) and (not (Weapon.GetWeaponInfo.ShotType in [shot_torpedo..shot_rocket]) or (Weapon.Ammo > 0)) and
          (GetWeaponRange(Weapon) * GetWeaponRange(Weapon) >= PointDistanceSquared(Position, PendingPlayerFollowTarget.Position)) then
          Weapon.Target := PendingPlayerFollowTarget
        else Weapon.Target := nil;
      end;
    end
    else PendingPlayerFollowTarget := nil;
  end;
  Result := False;
end;
{ @end $703C9C }

{ @routine $703DD4 TRanger_GetHomeStar }
function TRanger.GetHomeStar: TStar;
begin
  Result := HomePlanet.CurrentStar;
end;
{ @end $703DD4 }

{ @routine $703DDC TRanger_GetName }
function TRanger.GetName: WideString;
begin
  Result := Name;
end;
{ @end $703DDC }

{ @routine $703DF0 TRanger_GetFullName }
function TRanger.GetFullName(const Separator: WideString): WideString;
var
  Path, Text: WideString;
begin
  if TypeNameOverrideKey = '' then
    Result := LocalizedText('ShipType.' + OwnerToSys(RaceToOwner(PilotRace)) + '.' + GetTypeNameKey) + Separator + Name
  else
  begin
    Path := 'ShipType.' + OwnerToSys(RaceToOwner(PilotRace)) + '.' + TypeNameOverrideKey;
    if LanguageDataConfig.CountParamsByPath(Path) > 0 then Text := LocalizedText(Path)
    else Text := LocalizedText('ShipType.TypeName.' + TypeNameOverrideKey);
    if Text <> '' then Result := Text + Separator + Name else Result := Name;
  end;
end;
{ @end $703DF0 }

{ @routine $703F90 TRanger_GetGreetingShipCategory }
function TRanger.GetGreetingShipCategory: TGreetingShipCategory;
begin
  Result := greeting_ship_ranger;
end;
{ @end $703F90 }

{ @routine $703F94 TRanger_GetDominantCareer }
function TRanger.GetDominantCareer: TRangerCareer;
var
  Maximum: Integer;
begin
  Maximum := Max(Max(CareerStatus[career_trader], CareerStatus[career_pirate]), CareerStatus[career_warrior]);
  if Maximum = CareerStatus[career_trader] then Result := career_trader
  else if Maximum = CareerStatus[career_pirate] then Result := career_pirate
  else Result := career_warrior;
end;
{ @end $703F94 }

{ @routine $703FD4 TRanger_GetCareerSimilarity }
function TRanger.GetCareerSimilarity(Values: TRangerCareerValues): TPercent;
var
  TraderSimilarity, PirateSimilarity, WarriorSimilarity: Integer;
begin
  TraderSimilarity := 100 - Abs(CareerStatus[career_trader] - Values[career_trader]);
  PirateSimilarity := 100 - Abs(CareerStatus[career_pirate] - Values[career_pirate]);
  WarriorSimilarity := 100 - Abs(CareerStatus[career_warrior] - Values[career_warrior]);
  Result := (TraderSimilarity + PirateSimilarity + WarriorSimilarity) div 3;
end;
{ @end $703FD4 }

{ @routine $70403C TRanger_GetCharacterName }
function TRanger.GetCharacterName: WideString;
var
  I, Best: Integer;
  Values: TRangerCareerValues;
  Text, Path: WideString;
begin
  Best := 0;
  Result := 'Error in CharacterName';
  Path := 'ShipCharacter';
  if (TypeNameOverrideKey <> '') and (LanguageDataConfig.CountBlocks(Path + TypeNameOverrideKey) > 0) then Path := Path + TypeNameOverrideKey
  else if IsFemaleHumanPilot then Path := Path + 'Female';
  for I := 0 to LanguageDataConfig.GetBlock(Path).GetParamCount - 1 do
  begin
    Text := LanguageDataConfig.GetBlock(Path).GetParamValue(I);
    Values[career_trader] := StrToInt(TrimWideString(ExtractDelimitedPartW(Text, 0, ',')));
    Values[career_pirate] := StrToInt(TrimWideString(ExtractDelimitedPartW(Text, 1, ',')));
    Values[career_warrior] := StrToInt(TrimWideString(ExtractDelimitedPartW(Text, 2, ',')));
    if GetCareerSimilarity(Values) > Best then
    begin
      Best := GetCareerSimilarity(Values);
      Result := TrimWideString(ExtractDelimitedPartW(Text, 3, ','));
    end;
  end;
end;
{ @end $70403C }

{ @routine $7042EC TRanger_GetStrengthScaledPirateStatus }
function TRanger.GetStrengthScaledPirateStatus: TPercent;
begin
  Result := Round(RemapClamped(CareerStatus[career_pirate] * StrengthInBestRanger, 0.0, 100.0, 0.0, 100.0));
end;
{ @end $7042EC }

{ @routine $704330 TRanger_GetDesiredCargoFreeSpace }
function TRanger.GetDesiredCargoFreeSpace: Integer;
begin
  case PreferredCareer of
    career_trader: Result := Trunc(GetHull.Weight * 0.15) + 30;
    career_pirate: Result := Trunc(GetHull.Weight * 0.1) + 40;
    career_warrior: Result := Trunc(GetHull.Weight * 0.1) + 30;
  else Result := 50;
  end;
end;
{ @end $704330 }

{ @routine $7043BC TRanger_GetObjectInfoText }
function TRanger.GetObjectInfoText(Instance: TObject): WideString;
begin
  if Instance is TStar then Result := (Instance as TStar).Name
  else if Instance is TPlanet then Result := (Instance as TPlanet).GetInfoText(False)
  else if Instance is TItem then
  begin
    if GetRadarRange < PointDistance(Position, (Instance as TItem).Position) then
      Result := (Instance as TItem).GetSmallInfoText
    else Result := (Instance as TItem).GetDisplayName;
  end
  else if Instance is TShip then
  begin
    if GetRadarRange < PointDistance(Position, (Instance as TShip).Position) then
      Result := (Instance as TShip).GetName
    else Result := (Instance as TShip).GetSpaceInfoText;
  end
  else if Instance is TAsteroid then
  begin
    if GetRadarRange < PointDistance(Position, (Instance as TAsteroid).Position) then
      Result := (Instance as TAsteroid).GetDisplayName
    else Result := (Instance as TAsteroid).GetInfoText;
  end
  else Result := 'unknown object';
end;
{ @end $7043BC }

{ @routine $7045CC TRanger_GetEstimatedMemoryUsage }
function TRanger.GetEstimatedMemoryUsage: Integer;
begin
  Result := inherited GetEstimatedMemoryUsage;
  Result := Result + RangerRelations.InstanceSize + RangerRelations.Count * 4;
  Result := Result + Length(Name) * 2;
end;
{ @end $7045CC }

{ @routine $704608 TRanger_CountWingmen }
function TRanger.CountWingmen: Integer;
var
  I, J: Integer;
  Star: TStar;
  Ship: TShip;
begin
  Result := 0;
  for I := 0 to Galaxy.Stars.Count - 1 do
  begin
    Star := Galaxy.Stars[I];
    for J := 0 to Star.Ships.Count - 1 do
    begin
      Ship := Star.Ships[J];
      if Ship.PartnerShip = Self then Inc(Result);
    end;
  end;
end;
{ @end $704608 }

{ @routine $704688 TRanger_NeedsStrengthCatchup }
function TRanger.NeedsStrengthCatchup: Boolean;
begin
  Result := (Strength / Galaxy.AverageRangerStrength < CareerTuning[PreferredCareer].MinimumStrengthToAverageRatio) or
    (StrengthInBestRanger < CareerTuning[PreferredCareer].MinimumStrengthToBestRatio);
end;
{ @end $704688 }

{ @routine $7046D0 TRanger_NeedsWealthCatchup }
function TRanger.NeedsWealthCatchup: Boolean;
begin
  Result := (Wealth / Galaxy.AverageRangerCapital < CareerTuning[PreferredCareer].MinimumWealthToAverageRatio) or
    (WealthInBestRanger < CareerTuning[PreferredCareer].MinimumWealthToBestRatio);
end;
{ @end $7046D0 }

{ @routine $704718 TRanger_RefuelAtLocation }
procedure TRanger.RefuelAtLocation;
begin
  if (GetFuelTanks <> nil) and (GetFullRefuelCost > 0) and (GetFullRefuelCost <= Money) then
  begin
    SetMoney(Money - GetFullRefuelCost);
    GetFuelTanks.Fuel := GetFuelTanks.Capacity;
  end;
end;
{ @end $704718 }

{ @routine $704770 TRanger_SimulateUnseenProgression }
procedure TRanger.SimulateUnseenProgression;
var Award: Byte;
begin
  if DaysSincePlayerSeen < 50 * GalaxyDifficultyTuning[Galaxy.DifficultyLevels[7]].QuestTimeAndExperienceFactor then Exit;
  if GetPlayer = nil then Exit;
  if not Galaxy.HasUnresolvedDominatorSeries([series_blazer, series_keller, series_terron]) then Exit;
  if NextRandomUnitFloat(RandomState) < 0.05 then TryPromoteRank;
  if (Money < 50000) and (NextRandomUnitFloat(RandomState) < 0.6) and
    (NextRandomFloatRange(0, 1, RandomState) > WealthInBestRanger) then
    case Round(GetPlayer.WealthInBestRanger * 100) of
      0..20: SetMoney(Money + Galaxy.ComputeScaledAverageMoney(owner_human));
      21..40: SetMoney(Money + Galaxy.ComputeScaledAverageMoney(owner_human));
      41..60: SetMoney(Money + Galaxy.ComputeScaledAverageMoney(owner_human));
      61..90: SetMoney(Money + Galaxy.ComputeScaledBigMoney(owner_human));
      91..100: SetMoney(Money + Galaxy.ComputeScaledHugeMoney(owner_human));
    end;
  if ((NextRandomUnitFloat(RandomState) < 0.05) and (NeedsStrengthCatchup or (NextRandomUnitFloat(RandomState) < 0.3))) or
    (NextRandomUnitFloat(RandomState) < 0.01) then begin
    if (NextRandomFloatRange(0, 0.7, RandomState) > WealthInBestRanger) and (Money < 25000) then
      SetMoney(Money + Galaxy.ComputeScaledBigMoney(owner_human))
    else if (NeedsStrengthCatchup and (NextRandomUnitFloat(RandomState) < 0.5)) or (NextRandomUnitFloat(RandomState) < 0.05) then
      ImproveRandomEquipment(True);
  end;
  if (NextRandomUnitFloat(RandomState) < 0.02) and (NeedsStrengthCatchup or (NextRandomUnitFloat(RandomState) < 0.001)) then GenerateExtraWeapon;
  if ((CurrentStar.ShipTypeCounts[ship_dominator] > 0) and (NextRandomUnitFloat(RandomState) < 0.2)) or
    ((CurrentStar.ShipTypeCounts[ship_dominator] > 0) and (GetPlayer <> nil) and
      (GetPlayer.PlaceInRating < Galaxy.Rangers.Count div 3) and (NextRandomUnitFloat(RandomState) < 0.5)) or
    ((Galaxy.CurrentTurn < GalaxyWarmupTurns) and ((NextRandomUnitFloat(RandomState) < 0.4) or
      ((Integer(Seed) mod 5 = 0) and (NextRandomUnitFloat(RandomState) < 0.8)))) then begin
    Inc(TotalShipKillCount);
    Inc(DominatorKillCount);
    Inc(CurrentSystemKills.Dominator);
    AddRankPoints(NextRandomIntRange(DominatorShipDefinitions[dominator_shtip].RankPoints, DominatorShipDefinitions[dominator_equantor].RankPoints, RandomState));
    GainExperience(NextRandomIntRange(250, 500, Galaxy.RandomState), experience_unscaled);
    AddWarriorCareerActivity(4);
    if (Galaxy.CurrentTurn < GalaxyWarmupTurns) and (((DominatorKillCount mod 13 = 0) and (NextRandomUnitFloat(RandomState) < 0.3)) or
      (DominatorKillCount mod 20 = 0)) then begin
      Inc(LiberatedSystemCount);
      AddRankPoints(30);
      GainExperience(NextRandomIntRange(500, 1000, Galaxy.RandomState), experience_unscaled);
      AddAward(SelectAward(PickRandomEquipmentOwner(RandomState), [award_liberation], [ship_dominator..station_custom]));
    end;
  end
  else if (NextRandomUnitFloat(RandomState) < 0.1) and ((GetDominantCareer <> career_pirate) or (NextRandomUnitFloat(RandomState) < 0.1)) then begin
    Inc(TotalShipKillCount);
    Inc(PirateKillCount);
    AddRankPoints(10);
    if NextRandomUnitFloat(RandomState) < 0.1 then begin
      Inc(TotalShipKillCount);
      Inc(PirateKillCount);
      AddRankPoints(10);
    end;
    AddWarriorCareerActivity(2);
  end
  else if (NextRandomUnitFloat(RandomState) < 0.2) and ((GetDominantCareer = career_pirate) or (NextRandomUnitFloat(RandomState) < 0.2)) then begin
    Inc(TotalShipKillCount);
    if PreferredCareer = career_pirate then AddPirateCareerActivity(2) else AddPirateCareerActivity(1);
  end;
  if (NextRandomUnitFloat(RandomState) < 0.09) or
    ((GetPlayer <> nil) and (GetPlayer.PlaceInRating < Galaxy.Rangers.Count div 3) and
      ((GetPlayer.PlaceInRating < PlaceInRating) or (NextRandomUnitFloat(RandomState) < 0.4)) and (NextRandomUnitFloat(RandomState) < 0.3)) or
    ((Galaxy.CurrentTurn < GalaxyWarmupTurns) and (NextRandomUnitFloat(RandomState) < 0.3)) then begin
    case Round(RemapClamped(GetPlayer.PlaceInRating, 1, Galaxy.Rangers.Count, 0, 100)) of
      0..20: GainExperience(NextRandomIntRange(100, 1000, RandomState), experience_unscaled);
      21..40: GainExperience(NextRandomIntRange(100, 500, RandomState), experience_unscaled);
      41..60: GainExperience(NextRandomIntRange(100, 500, RandomState), experience_unscaled);
      61..80: GainExperience(NextRandomIntRange(100, 500, RandomState), experience_unscaled);
      81..100: GainExperience(NextRandomIntRange(100, 500, RandomState), experience_unscaled);
    end;
    if CurrentStar.ShipTypeCounts[ship_dominator] > 0 then GainExperience(NextRandomIntRange(100, 500, RandomState), experience_unscaled);
  end;
  if (Rank < 5) and (GetPlayer.Rank > Byte(Rank + 1)) and (NextRandomUnitFloat(RandomState) < 0.05) then begin
    AddRankPoints(NextRandomIntRange(2, 20, RandomState));
    Inc(TotalShipKillCount);
    Inc(PirateKillCount);
    Inc(TotalShipKillCount);
    Inc(PirateKillCount);
  end;
  if CurrentPlanet <> nil then begin
    if ((GetPlayer.AwardIds <> nil) and ((AwardIds = nil) or (AwardIds.Count < Min(5, GetPlayer.AwardIds.Count))) and
        (NextRandomUnitFloat(RandomState) < 0.1)) or
      ((GetPlayer.AwardIds <> nil) and ((AwardIds = nil) or (GetPlayer.AwardIds.Count + 5 > AwardIds.Count)) and
        (NextRandomUnitFloat(RandomState) < 0.004)) or
      ((GetPlayer.AwardIds = nil) and ((AwardIds = nil) or (AwardIds.Count < 4)) and (NextRandomUnitFloat(RandomState) < 0.006)) or
      (((AwardIds = nil) or (DominatorKillCount div 10 > AwardIds.Count)) and (NextRandomUnitFloat(RandomState) < 0.004)) then begin
      case GetDominantCareer of
        career_trader: Award := SelectAward(RaceToOwner(CurrentPlanet.RaceId), [award_accomplishment, award_secret_mission, award_cowardice, award_planet_battle], [ship_dominator..station_custom]);
        career_pirate: Award := SelectAward(RaceToOwner(CurrentPlanet.RaceId), [award_accomplishment, award_secret_mission, award_cowardice, award_perfidy, award_planet_battle], [ship_dominator..station_custom]);
        career_warrior: Award := SelectAward(RaceToOwner(CurrentPlanet.RaceId), [award_accomplishment, award_secret_mission, award_planet_battle], [ship_dominator..station_custom]);
        else Award := AwardNotFound;
      end;
      if Award <> AwardNotFound then AddAward(Award);
    end;
    if (Galaxy.TechLevel > 3) and (NextRandomUnitFloat(RandomState) < 0.1) and
      ((Galaxy.TechLevel > 5) or (NextRandomUnitFloat(RandomState) < 0.2)) and
      (((GetPlayer.StrengthInBestRanger > 0.9) and (StrengthInBestRanger < 0.7)) or (StrengthInBestRanger < 0.3)) then GenerateExtraWeapon;
  end;
end;
{ @end $704770 }

{ @routine $7052D8 TRanger_AddTraderCareerActivity }
procedure TRanger.AddTraderCareerActivity(Amount: Byte);
begin
  if Cardinal(PendingCareerActivity[career_trader]) + Amount < 100 then Inc(PendingCareerActivity[career_trader], Amount)
  else PendingCareerActivity[career_trader] := 100;
end;
{ @end $7052D8 }

{ @routine $7052FC TRanger_AddPirateCareerActivity }
procedure TRanger.AddPirateCareerActivity(Amount: Byte);
begin
  if Cardinal(PendingCareerActivity[career_pirate]) + Amount < 100 then Inc(PendingCareerActivity[career_pirate], Amount)
  else PendingCareerActivity[career_pirate] := 100;
end;
{ @end $7052FC }

{ @routine $705320 TRanger_AddWarriorCareerActivity }
procedure TRanger.AddWarriorCareerActivity(Amount: Byte);
begin
  if Cardinal(PendingCareerActivity[career_warrior]) + Amount < 100 then Inc(PendingCareerActivity[career_warrior], Amount)
  else PendingCareerActivity[career_warrior] := 100;
end;
{ @end $705320 }

{ @routine $705344 TRanger_ClearPendingCareerActivity }
procedure TRanger.ClearPendingCareerActivity;
begin
  PendingCareerActivity[career_trader] := 0;
  PendingCareerActivity[career_pirate] := 0;
  PendingCareerActivity[career_warrior] := 0;
end;
{ @end $705344 }

{ @routine $7054B4 TRanger_ProcessCareerActivityAndEminentProgress }
procedure TRanger.ProcessCareerActivityAndEminentProgress;
var
  Delta: Integer;
  Text: WideString;
  Amount: Integer;
  // @nested $70535C IncreaseRangerCareerAxis
  procedure IncreaseRangerCareerAxis(var Selected, OtherA, OtherB: TPercent; Amount: Integer); // @addr 0x0070535C @calls "0x007055E3,0x00705683,0x007057E1,0x00705881,0x007059DD,0x00705A80" @ida "void __usercall $name(unsigned __int8 *Selected@<eax>, unsigned __int8 *OtherA@<edx>, unsigned __int8 *OtherB@<ecx>, int Amount@<^0>, void *ParentFrame@<^4>);" @stackpop 0x4 @note "Raises Selected up to 100 and proportionally reduces the other axes when needed."
  var
    Smaller, Larger: PByte;
    Reduction, SmallReduction, LargeReduction: Integer;
  begin
    Reduction := Amount;
    if Cardinal(Selected) + OtherA + OtherB < 100 then Reduction := Max(0, Selected + OtherA + OtherB + (Reduction - 100));
    if OtherA + OtherB < Reduction then Reduction := OtherA + OtherB;
    Selected := Max(Selected, Min(100, Selected + Amount));
    if Reduction > 0 then
    begin
      if OtherA >= OtherB then
      begin
        Smaller := @OtherB;
        Larger := @OtherA;
      end
      else
      begin
        Smaller := @OtherA;
        Larger := @OtherB;
      end;
      SmallReduction := Round(Reduction / (OtherA + OtherB) * Smaller^);
      LargeReduction := Round(Reduction / (OtherA + OtherB) * Larger^);
      if SmallReduction + LargeReduction > Reduction then Dec(LargeReduction);
      if SmallReduction + LargeReduction < Reduction then Inc(SmallReduction);
      if Smaller^ < SmallReduction then
      begin
        Larger^ := OtherA + OtherB - Reduction;
        Smaller^ := 0;
      end
      else if Larger^ < LargeReduction then
      begin
        Smaller^ := OtherA + OtherB - Reduction;
        Larger^ := 0;
      end
      else
      begin
        Dec(Smaller^, SmallReduction);
        Dec(Larger^, LargeReduction);
      end;
    end;
  end;

begin
  if (GetPlayer <> Self) and ((Galaxy.EminentCareerShips[career_trader] = Self) or (Galaxy.EminentCareerShips[career_pirate] = Self) or (Galaxy.EminentCareerShips[career_warrior] = Self)) then
  begin
    ClearPendingCareerActivity;
    Exit;
  end;
  if PendingCareerActivity[career_trader] > 0 then
  begin
    Delta := PendingCareerActivity[career_trader];
    if GetPlayer = Self then
    begin
      Amount := TradeExperience;
      TradeExperience := 0;
    end
    else Amount := Round(RemapClamped(Delta, 1.0, 100.0, 10.0, 100.0));
    if IsHealthEffectActive(stimulant_business_mark) then Amount := Round(Amount * 1.5);
    GainExperience(Amount, experience_trader_career);
    if Delta mod 2 <> 0 then Inc(Delta);
    Delta := Min(8, Delta);
    Delta := Delta div 2;
    IncreaseRangerCareerAxis(CareerStatus[career_trader], CareerStatus[career_pirate], CareerStatus[career_warrior], Delta);
    if (Galaxy.EminentCareerShips[career_trader] <> Self) and (PlaceInRating < Galaxy.Rangers.Count div 2) and
      (Galaxy.CoalitionDefeatedTurn = 0) and not ExcludedFromRating then
    begin
      if EminentProgress[career_trader] + Delta * 2 >= 100 then
      begin
        if CareerStatus[career_trader] < 60 then IncreaseRangerCareerAxis(CareerStatus[career_trader], CareerStatus[career_pirate], CareerStatus[career_warrior], (60 - CareerStatus[career_trader]) div 2 + 1);
        Amount := RoundAndTruncateToTens(NextRandomIntRange(100, 250, RandomState) / GalaxyDifficultyTuning[Galaxy.DifficultyLevels[7]].GoodsEventDurationFactor);
        Text := FormatText2(PickLocalizedTextVariant('GalaxyNews.EminentRangers.EminentTrader', Seed * Cardinal(Galaxy.CurrentTurn div 10)),
          TextHighlightColorTag, '<Name>', Name, '<Points>', IntToStr(Amount));
        if GetPlayer = Self then Galaxy.AddPlanetNewsWithPlayerBubble(news_eminent_trader, Text)
        else Galaxy.AddPlanetNews(news_eminent_trader, Text);
        EminentProgress[career_trader] := 0;
        HalveAllRangerEminentProgress(career_trader);
        GainExperience(Amount, experience_unscaled);
        Galaxy.EminentCareerShips[career_trader] := Self;
      end
      else Inc(EminentProgress[career_trader], Delta * 2);
    end;
  end;
  if PendingCareerActivity[career_pirate] > 0 then
  begin
    Delta := PendingCareerActivity[career_pirate];
    if Delta mod 2 <> 0 then Inc(Delta);
    Delta := Min(8, Delta);
    Delta := Delta div 2;
    IncreaseRangerCareerAxis(CareerStatus[career_pirate], CareerStatus[career_trader], CareerStatus[career_warrior], Delta);
    if (Galaxy.EminentCareerShips[career_pirate] <> Self) and (PlaceInRating < Galaxy.Rangers.Count div 2) and
      (Galaxy.CoalitionDefeatedTurn = 0) and not ExcludedFromRating then
    begin
      if EminentProgress[career_pirate] + Delta * 2 >= 100 then
      begin
        if CareerStatus[career_pirate] < 60 then IncreaseRangerCareerAxis(CareerStatus[career_pirate], CareerStatus[career_trader], CareerStatus[career_warrior], (60 - CareerStatus[career_pirate]) div 2 + 1);
        Amount := RoundAndTruncateToTens(NextRandomIntRange(250, 1000, RandomState) * GalaxyDifficultyTuning[Galaxy.DifficultyLevels[7]].GoodsEventDurationFactor);
        Text := FormatText2(PickLocalizedTextVariant('GalaxyNews.EminentRangers.EminentPirate', Seed * Cardinal(Galaxy.CurrentTurn div 10)),
          TextHighlightColorTag, '<Name>', Name, '<Points>', IntToStr(Amount));
        if GetPlayer = Self then Galaxy.AddPlanetNewsWithPlayerBubble(news_eminent_pirate, Text)
        else Galaxy.AddPlanetNews(news_eminent_pirate, Text);
        EminentProgress[career_pirate] := 0;
        HalveAllRangerEminentProgress(career_pirate);
        RemoveExperience(Amount);
        Galaxy.EminentCareerShips[career_pirate] := Self;
      end
      else Inc(EminentProgress[career_pirate], Delta * 2);
    end;
  end;
  if PendingCareerActivity[career_warrior] > 0 then
  begin
    Delta := PendingCareerActivity[career_warrior];
    if Delta mod 2 <> 0 then Inc(Delta);
    Delta := Min(8, Delta);
    Delta := Delta div 2;
    IncreaseRangerCareerAxis(CareerStatus[career_warrior], CareerStatus[career_trader], CareerStatus[career_pirate], Delta);
    if (Galaxy.EminentCareerShips[career_warrior] <> Self) and (PlaceInRating < Galaxy.Rangers.Count div 2) and
      (Galaxy.CoalitionDefeatedTurn = 0) and not ExcludedFromRating then
    begin
      if EminentProgress[career_warrior] + Delta * 2 >= 100 then
      begin
        if CareerStatus[career_warrior] < 60 then IncreaseRangerCareerAxis(CareerStatus[career_warrior], CareerStatus[career_trader], CareerStatus[career_pirate], (60 - CareerStatus[career_warrior]) div 2 + 1);
        Amount := RoundAndTruncateToTens(NextRandomIntRange(250, 1000, RandomState) / GalaxyDifficultyTuning[Galaxy.DifficultyLevels[7]].GoodsEventDurationFactor);
        Text := FormatText2(PickLocalizedTextVariant('GalaxyNews.EminentRangers.EminentWarrior', Seed * Cardinal(Galaxy.CurrentTurn div 10)),
          TextHighlightColorTag, '<Name>', Name, '<Points>', IntToStr(Amount));
        if GetPlayer = Self then Galaxy.AddPlanetNewsWithPlayerBubble(news_eminent_warrior, Text)
        else Galaxy.AddPlanetNews(news_eminent_warrior, Text);
        EminentProgress[career_warrior] := 0;
        HalveAllRangerEminentProgress(career_warrior);
        GainExperience(Amount, experience_unscaled);
        Galaxy.EminentCareerShips[career_warrior] := Self;
      end
      else Inc(EminentProgress[career_warrior], Delta * 2);
    end;
  end;
  ClearPendingCareerActivity;
end;
{ @end $7054B4 }

{ @routine $705D58 TRanger_HalveAllRangerEminentProgress }
procedure TRanger.HalveAllRangerEminentProgress(Career: TRangerCareer);
var
  I: Integer;
  Ranger: TRanger;
begin
  for I := 0 to Galaxy.Rangers.Count - 1 do
  begin
    Ranger := Galaxy.Rangers[I];
    Ranger.EminentProgress[Career] := Round(Ranger.EminentProgress[Career] * 0.5);
  end;
end;
{ @end $705D58 }

{ @routine $705DBC TRanger_OrderBestQueuedTradePlanet }
function TRanger.OrderBestQueuedTradePlanet: Boolean;
var
  Planet: TPlanet;
begin
  Planet := SelectBestTradePlanetFromQueue;
  if Planet <> nil then
  begin
    if CurrentStar = Planet.CurrentStar then OrderLanding(Planet, False)
    else OrderJump(Planet.CurrentStar, False);
    Result := True;
  end
  else Result := False;
end;
{ @end $705DBC }

{ @routine $705DF0 TRanger_SelectBestTradePlanetFromQueue }
function TRanger.SelectBestTradePlanetFromQueue: TPlanet;
var
  Good: Byte;
  BestScore, Profit, PurchaseProfit: Single;
  I: Integer;
  BestPlanet, Planet: TPlanet;
begin
  BestScore := 0;
  BestPlanet := nil;
  for I := 0 to PlanetQueue.Count - 1 do
  begin
    Planet := PlanetQueue[I];
    if Planet.OwnerId in [owner_maloc..owner_gaal, owner_pirate] then
    begin
      Profit := 0;
      PurchaseProfit := 1;
      for Good := Low(TGoodsIndex) to High(TGoodsIndex) do
      begin
        if CargoGoods[Good].Count > 0 then
        begin
          if ShopGoodsSellPrice(Good, Planet) > GetAverageCargoCost(Good) then
            Profit := Profit + (ShopGoodsSellPrice(Good, Planet) - GetAverageCargoCost(Good)) * CargoGoods[Good].Count;
        end
        else if GoodsMarket[Good].AveragePrice * 0.7 > ShopGoodsPurchasePrice(Good, Planet) then
          PurchaseProfit := PurchaseProfit + Min(Money div ShopGoodsPurchasePrice(Good, Planet), Min(CargoFreeSpace, Planet.Goods[Good].Count)) *
            (GoodsMarket[Good].AveragePrice - ShopGoodsPurchasePrice(Good, Planet));
      end;
      Profit := Profit + Min(Profit, PurchaseProfit);
      Profit := Profit - RemapClamped(CurrentStar.ThreatLevel, 0, 100, 0, 0.5) * Profit;
      Profit := Profit - RemapClamped(CurrentStar.TrafficLevel, 50, 100, 0, 0.8) * Profit;
      if Planet.CurrentStar = CurrentStar then Profit := 1.6 * Profit;
      if Profit > BestScore then
      begin
        BestScore := Profit;
        BestPlanet := Planet;
      end;
    end;
  end;
  Result := BestPlanet;
end;
{ @end $705DF0 }

{ @routine $7060A4 TRanger_SelectRandomPlanetFromQueue }
function TRanger.SelectRandomPlanetFromQueue: TPlanet;
begin
  if PlanetQueue.Count > 0 then Result := PlanetQueue[NextRandomIntRange(0, PlanetQueue.Count - 1, RandomState)]
  else Result := nil;
end;
{ @end $7060A4 }

{ @routine $7060D8 TRanger_BuildReachablePlanetQueue }
procedure TRanger.BuildReachablePlanetQueue;
var
  I, J: Integer;
  Star: TStar;
  Planet: TPlanet;
begin
  ClearPlanetQueue;
  PlanetQueue := TList.Create;
  if Speed = 0 then Exit;
  if Galaxy.SpecialSimulationMode <> 0 then Exit;
  for I := 0 to Galaxy.Stars.Count - 1 do
  begin
    Star := CurrentStar.StarDistances[I].Star as TStar;
    if (I > 0) and (CurrentStar.StarDistances[I].Distance > JumpRange) then Break;
    if Star.Constellation.Id = 20 then Continue;
    if Star.Status.HostileFaction <> '' then Exit;
    for J := 0 to Star.Planets.Count - 1 do
    begin
      Planet := Star.Planets[J];
      if (Planet.OwnerId in [owner_maloc..owner_gaal, owner_pirate]) and CanQueueReachablePlanet(Planet) and (Planet <> LastDockedPlanet) then
        PlanetQueue.Add(Planet);
    end;
  end;
end;
{ @end $7060D8 }

{ @routine $706208 TRanger_CanQueueReachablePlanet }
function TRanger.CanQueueReachablePlanet(Planet: TPlanet): Boolean;
begin
  Result := (Planet.OwnerId <> owner_dominator) and (InFear or (Planet.GetRelationLevelToShip(Self) > relation_level_hostile));
end;
{ @end $706208 }

{ @routine $706234 TRanger_SelectIdleFreeFlightDestination }
procedure TRanger.SelectIdleFreeFlightDestination(UnusedMode: Byte);
const
  CoalitionShipTypes = [ship_ranger..ship_tranclucator];
  DominatorShipType = [ship_dominator];
var
  I, CareerThreshold: Integer;
  Star, NextStar: TStar;
  Good: Byte;
  EnemyStrength, FriendlyStrength: Single;
  ShipCount: Integer;
begin
  for Good := Low(TGoodsIndex) to High(TGoodsIndex) do
    if CargoGoods[Good].Count > 0 then Exit;
  if GetCargoHook = nil then Exit;
  if GetHull.Weight > GetHull.HullPoints then Exit;
  case PreferredCareer of
    career_trader: CareerThreshold := 3;
    career_pirate: CareerThreshold := 1;
    career_warrior: CareerThreshold := 0;
  else CareerThreshold := 0;
  end;
  if UnusedMode = 0 then;
  NextStar := nil;
  for I := 1 to Galaxy.Stars.Count - 1 do
  begin
    Star := CurrentStar.StarDistances[I].Star as TStar;
    if Star.Constellation.Id = 20 then Continue;
    if CurrentStar.StarDistances[I].Distance > JumpRange then Break;
    if not ((BlazerShip = nil) or (BlazerShip.CurrentStar <> Star) or
      ((Aggression >= 20) and ((Star.CountShipsByTypeMask(CoalitionShipTypes) <= 6) or (NextRandomUnitFloat(RandomState) >= 0.95)) and
      not AcceptsRansomDemandFrom(BlazerShip) and ((Star.ControlFaction = faction_coalition) or (GetFuelTanks.Fuel div 2 >= CurrentStar.StarDistances[I].Distance)))) then Continue;
    if Star.Ships.Count > 20 then Continue;
    ShipCount := Star.CountShipsByTypeMask(CoalitionShipTypes);
    FriendlyStrength := Star.SumBestRangerRelativeStrength(CoalitionShipTypes);
    EnemyStrength := Star.SumBestRangerRelativeStrength(DominatorShipType);
    if (Star.ControlFaction = faction_dominators) and
      (((GetFuelTanks.Fuel div 2 > CurrentStar.StarDistances[I].Distance) and (ShipCount > 0)) or
      ((ShipCount > 4) and (ShipCount > Star.ShipTypeCounts[ship_dominator]) and (FriendlyStrength > EnemyStrength))) then
    begin
      if Star.Battle <> 0 then
      begin
        OrderJump(Star, False);
        Exit;
      end;
      if NextStar = nil then NextStar := Star;
    end;
    if (Star.ControlFaction = faction_dominators) and (FriendlyStrength + StrengthInBestRanger + 2 > EnemyStrength) and
      (GetFuelTanks.Fuel div 2 > CurrentStar.StarDistances[I].Distance) then
    begin
      if FriendlyStrength + StrengthInBestRanger > EnemyStrength then
      begin
        OrderJump(Star, False);
        Exit;
      end;
      if NextStar = nil then NextStar := Star;
    end;
    if (Star.Battle <> 0) and (Star.ControlFaction = faction_coalition) and
      ((Star.Ships.Count div 2 > Star.ShipTypeCounts[ship_dominator]) or (ShipCount > CareerThreshold + 4) or
      (GetFuelTanks.Fuel div 2 > CurrentStar.StarDistances[I].Distance) or (FriendlyStrength + StrengthInBestRanger > EnemyStrength)) then
    begin
      OrderJump(Star, False);
      Exit;
    end;
  end;
  if NextStar = nil then
    for I := 1 to Galaxy.Stars.Count - 1 do
    begin
      Star := CurrentStar.StarDistances[I].Star as TStar;
      if (Star.Constellation.Id <> 20) and (Star.ControlFaction <> faction_coalition) and (Star.CountShipsByTypeMask(CoalitionShipTypes) <= 12) and
        ((BlazerShip = nil) or (BlazerShip.CurrentStar <> Star) or ((Aggression >= 30) and (Star.CountShipsByTypeMask(CoalitionShipTypes) <= 6))) then
      begin
        NextStar := FindNextStarTowardDestination(Star, True);
        if NextStar <> nil then Break;
      end;
    end;
  if NextStar <> nil then OrderJump(NextStar, False);
end;
{ @end $706234 }

{ @routine $706638 TRanger_TryOrderTravelToShipTypeLocation }
function TRanger.TryOrderTravelToShipTypeLocation(ShipType: TShipType): Boolean;
var
  I, J: Integer;
  Star: TStar;
  Ship: TShip;
begin
  if CurrentStar.ShipTypeCounts[ShipType] > 0 then
    for I := 0 to CurrentStar.Ships.Count - 1 do
    begin
      Ship := CurrentStar.Ships[I];
      if (Ship.TypeId = ShipType) and Ship.InNormalSpace and Ship.CanDock(Self) then
      begin
        OrderLanding(Ship, True);
        Result := True;
        Exit;
      end;
    end;
  for I := 1 to Galaxy.Stars.Count - 1 do
  begin
    Star := CurrentStar.StarDistances[I].Star as TStar;
    if Star.ShipTypeCounts[ShipType] <> 0 then
    begin
      if Star.ShipTypeCounts[ship_ranger] > 13 then Continue;
      if CurrentStar.StarDistances[I].Distance > GetEngine.JumpRange then Break;
      if Star.Constellation.Id = 20 then Continue;
      { Native scans the current system here, even though Star is a remote candidate. }
      for J := 0 to CurrentStar.Ships.Count - 1 do
      begin
        Ship := CurrentStar.Ships[J];
        if (Ship.TypeId = ShipType) and Ship.InNormalSpace then
        begin
          OrderJump(Star, True);
          Result := True;
          Exit;
        end;
      end;
    end;
  end;
  Result := False;
end;
{ @end $706638 }

{ @routine $7067B4 TRanger_SelectNearestReachableDestination }
procedure TRanger.SelectNearestReachableDestination;
var
  I: Integer;
  Star: TStar;
  Planet: TPlanet;
  Ship: TShip;
  CurrentTurns, Turns: Integer;
  BestTarget: TObject;
  BestTurns: Integer;
begin
  if Galaxy.SpecialSimulationMode <> 0 then Exit;
  if PartnerShip <> nil then
  begin
    if PartnerShip.CurrentStar = CurrentStar then
    begin
      if (Order = order_land) and (PartnerShip.OrderTarget = OrderTarget) then Exit;
      if PartnerShip.Order = order_land then
      begin
        if CanRefuel or (HasCargoGoods and (GetDesiredCargoFreeSpace > CargoFreeSpace)) or
          (PartnerShip.OrderTarget is TRuins) or (GetHull.Weight - GetDesiredCargoFreeSpace < GetCarriedItemWeight) or
          (GetHullIntegrityPercent < 70) or HasHullDamageOrBrokenEquippedItems then
        begin
          if not (PartnerShip.OrderTarget is TRuins) or (PartnerShip.OrderTarget as TRuins).CanDock(Self) then
            OrderLanding(PartnerShip.OrderTarget, True);
          Exit;
        end;
      end
      else if PartnerShip.Order = order_jump then
      begin
        Star := PartnerShip.OrderTarget as TStar;
        if (Star.ControlFaction = faction_coalition) and (Star.Status.HostileFaction = '') then
        begin
          OrderJump(Star, False);
          Exit;
        end;
      end;
    end
    else
    begin
      if (PartnerShip.Order = order_jump) and (PartnerShip.OrderTarget is TStar) and (PartnerShip.OrderTarget <> CurrentStar) then
        OrderJump(PartnerShip.OrderTarget as TStar, True)
      else OrderJump(PartnerShip.CurrentStar, True);
      Exit;
    end;
  end;
  if Order in [order_land, order_jump, order_black_hole] then
  begin
    CurrentTurns := EstimateOrderTravelTurns;
    BestTarget := OrderTarget;
    BestTurns := CurrentTurns;
  end
  else
  begin
    CurrentTurns := 1000;
    BestTarget := nil;
    BestTurns := CurrentTurns;
  end;
  for I := 0 to CurrentStar.Planets.Count - 1 do
  begin
    Planet := CurrentStar.Planets[I];
    if CanQueueReachablePlanet(Planet) and (Planet.OwnerId in [owner_maloc..owner_gaal, owner_pirate]) then
    begin
      Turns := EstimateTravelTurnsToObject(Planet);
      if BestTurns > Turns then
      begin
        BestTurns := Turns;
        BestTarget := Planet;
      end;
    end;
  end;
  for I := 0 to CurrentStar.Ships.Count - 1 do
  begin
    Ship := CurrentStar.Ships[I];
    if (Ship.TypeId in [station_ranger_center..station_custom]) and Ship.CanDock(Self) then
    begin
      Turns := EstimateTravelTurnsToObject(Ship);
      if BestTurns > Turns then
      begin
        BestTurns := Turns;
        BestTarget := Ship;
      end;
    end;
  end;
  if not (BestTarget is TPlanet) and not (BestTarget is TShip) then
  for I := 1 to Galaxy.Stars.Count - 1 do
  begin
    if CurrentStar.StarDistances[I].Distance > JumpRange then Break;
    Star := CurrentStar.StarDistances[I].Star as TStar;
    if (Star.ControlFaction <> faction_dominators) and (Star.Constellation.Id <> 20) and (Star.Status.HostileFaction = '') then
    begin
      Turns := EstimateTravelTurnsToObject(Star);
      if BestTurns > Turns then
      begin
        BestTurns := Turns;
        BestTarget := Star;
      end;
    end;
  end;
  if (BestTarget <> nil) and (BestTarget <> OrderTarget) then
    if BestTarget is TPlanet then OrderLanding(BestTarget, False)
    else if BestTarget is TShip then OrderLanding(BestTarget, False)
    else if BestTarget is TStar then OrderJump(BestTarget as TStar, False);
end;
{ @end $7067B4 }

{ @routine $706B90 TRanger_SelectAlternateReachableDestination }
procedure TRanger.SelectAlternateReachableDestination;
var
  I: Integer;
  Star: TStar;
  Planet: TPlanet;
  Ship: TShip;
  CurrentTurns, Turns: Integer;
  BestTarget: TObject;
  BestTurns, LeavingBonus: Integer;
begin
  if Galaxy.SpecialSimulationMode <> 0 then Exit;
  if Order in [order_land, order_jump, order_black_hole] then
  begin
    CurrentTurns := EstimateOrderTravelTurns;
    BestTarget := OrderTarget;
    BestTurns := CurrentTurns;
  end
  else
  begin
    CurrentTurns := 1000;
    BestTarget := nil;
    BestTurns := CurrentTurns;
  end;
  for I := 0 to CurrentStar.Planets.Count - 1 do
  begin
    Planet := CurrentStar.Planets[I];
    if (Planet <> LastDockedPlanet) and CanQueueReachablePlanet(Planet) and (Planet.OwnerId in [owner_maloc..owner_gaal, owner_pirate]) then
    begin
      Turns := EstimateTravelTurnsToObject(Planet);
      if BestTurns > Turns then
      begin
        BestTurns := Turns;
        BestTarget := Planet;
      end;
    end;
  end;
  for I := 0 to CurrentStar.Ships.Count - 1 do
  begin
    Ship := CurrentStar.Ships[I];
    if (Ship <> LastDockedNonPlanetLocation) and (Ship.TypeId in [station_ranger_center..station_custom]) and Ship.CanDock(Self) then
    begin
      Turns := EstimateTravelTurnsToObject(Ship);
      if BestTurns > Turns then
      begin
        BestTurns := Turns;
        BestTarget := Ship;
      end;
    end;
  end;
  LeavingBonus := 0;
  if (GetHullIntegrityPercent > 70) and (((LastDockedNonPlanetLocation <> nil) and (LastDockedNonPlanetLocation.CurrentStar = CurrentStar)) or
    ((LastDockedPlanet <> nil) and (LastDockedPlanet.CurrentStar = CurrentStar))) then Inc(LeavingBonus, 10);
  for I := 1 to Galaxy.Stars.Count - 1 do
  begin
    if CurrentStar.StarDistances[I].Distance > JumpRange then Break;
    Star := CurrentStar.StarDistances[I].Star as TStar;
    if (Star.ControlFaction <> faction_dominators) and (Star.Constellation.Id <> 20) and (Star.Status.HostileFaction = '') then
    begin
      Turns := EstimateTravelTurnsToObject(Star) - LeavingBonus;
      if BestTurns > Turns then
      begin
        BestTurns := Turns;
        BestTarget := Star;
      end;
    end;
  end;
  if (BestTarget <> nil) and (BestTarget <> OrderTarget) then
    if BestTarget is TPlanet then OrderLanding(BestTarget, False)
    else if BestTarget is TShip then OrderLanding(BestTarget, False)
    else if BestTarget is TStar then OrderJump(BestTarget as TStar, False);
end;
{ @end $706B90 }

{ @routine $706DD4 TRanger_SellCargoGoods }
procedure TRanger.SellCargoGoods;
var
  Good: Byte;
  Cost: Single;
  BestPlanet: TPlanet;
begin
  for Good := Low(TGoodsIndex) to High(TGoodsIndex) do
    if CargoGoods[Good].Count <> 0 then
    begin
      Cost := GetAverageCargoCost(Good);
      if (ShopGoodsSellPrice(Good, nil) > Cost) or (FindBestQueuedSellPlanetProfitScore(Good, BestPlanet, Cost) < 80) or not NeedsWealthCatchup then
        SellGoodsToLocation(Good, CargoGoods[Good].Count);
    end;
  RefreshDerivedStats(True);
end;
{ @end $706DD4 }

{ @routine $706E60 TRanger_BuyProfitableGoods }
procedure TRanger.BuyProfitableGoods;
var
  Good, BestGood: Byte;
  Count: Integer;
  KeepBuying: Boolean;
  BestRatio: Double;
  BestPlanet: TPlanet;
begin
  KeepBuying := True;
  while (Money > 0) and KeepBuying do
  begin
    BestRatio := 0;
    BestGood := 0;
    for Good := Low(TGoodsIndex) to High(TGoodsIndex) do
      if ((CurrentPlanet.Goods[Good].Count > 0) and ((GoodsMarket[Good].AveragePrice * 1.1 > ShopGoodsPurchasePrice(Good, nil)) and
          (GoodsMarket[Good].AveragePrice / ShopGoodsPurchasePrice(Good, nil) > BestRatio) and
          (FindBestQueuedSellPlanetProfitScore(Good, BestPlanet, ShopGoodsPurchasePrice(Good, nil)) > 50))) and (Min(CargoFreeSpace, CurrentPlanet.Goods[Good].Count) * ShopGoodsPurchasePrice(Good, nil) > Min(Money * 0.2, Wealth * 0.05)) then
              begin
                BestRatio := GoodsMarket[Good].AveragePrice / ShopGoodsPurchasePrice(Good, nil);
                BestGood := Good;
              end;
    if BestRatio > 0 then
    begin
      Count := Min(Trunc(Money / ShopGoodsPurchasePrice(BestGood, nil)), CargoFreeSpace);
      if Count > 0 then
      begin
        Count := Min(CurrentPlanet.Goods[BestGood].Count, Count);
        BuyGoodsFromLocation(BestGood, Count);
      end
      else KeepBuying := False;
    end
    else KeepBuying := False;
    RefreshDerivedStats(True);
  end;
end;
{ @end $706E60 }

{ @routine $707104 TRanger_FindBestQueuedSellPlanetProfitScore }
function TRanger.FindBestQueuedSellPlanetProfitScore(Good: Byte; var BestPlanet: TPlanet; UnitCost: Double): Byte;
var
  I: Integer;
  Planet: TPlanet;
  Score: Double;
begin
  Result := 0;
  for I := 1 to PlanetQueue.Count - 1 do
  begin
    Planet := PlanetQueue[I];
    if Planet.CurrentStar = CurrentStar then
      Score := RemapClamped(ShopGoodsSellPrice(Good, Planet) / UnitCost, 1, 1.4, 0, 100)
    else
      Score := RemapClamped(ShopGoodsSellPrice(Good, Planet) / UnitCost, 1, 2, 0, 100);
    if Result < Score then
    begin
      BestPlanet := Planet;
      Result := Round(Score);
    end;
  end;
end;
{ @end $707104 }

{ @routine $707208 TRanger_ApplyIllegalGoodsTradeRelationsPenalty }
procedure TRanger.ApplyIllegalGoodsTradeRelationsPenalty(TotalTradeValue: Integer);
begin
  if CurrentPlanet <> nil then
  begin
    CurrentPlanet.ChangeRelationToRanger(Self, -Round(RemapClamped(TotalTradeValue,
      Galaxy.AverageRangerCapital div 30, Galaxy.AverageRangerCapital div 7, 20, 70)));
    if GetPlayer = Self then AddPirateCareerActivity(4)
    else if NextRandomUnitFloat(RandomState) < 0.2 then AddPirateCareerActivity(4);
  end;
end;
{ @end $707208 }

{ @routine $7072DC TRanger_RepairBrokenEquipmentAtLocation }
procedure TRanger.RepairBrokenEquipmentAtLocation;
var
  I, Cost: Integer;
  Equipment, Artefact: TEquipment;
begin
  for I := Inventory.Count - 1 downto 0 do
  begin
    Equipment := Inventory[I];
    if (not (Equipment is TWeapon) or (TWeapon(Equipment).GetWeaponInfo.Availability <> availability_not_sold_node_repair)) and
      CanRepairEquipmentTech(Equipment) and ((Equipment.BrokenFlag <> 0) or (Equipment.ConditionPercent < 50)) and
      (Equipment.EquippedFlag <> 0) then
    begin
      Cost := Equipment.CalculateRepairCost;
      { Native repair proceeds even when there is not enough money. }
      if Money > Cost then SetMoney(Money - Cost);
      Equipment.Repair;
    end;
  end;
  if CanRepairArtefactsAtLocation then
    for I := 0 to Artefacts.Count - 1 do
    begin
      Artefact := Artefacts[I];
      if ((Artefact.BrokenFlag <> 0) or (Artefact.ConditionPercent < 50)) and (Artefact.EquippedFlag <> 0) then
      begin
        Cost := Artefact.CalculateRepairCost;
        if Money > Cost then SetMoney(Money - Cost);
        Artefact.Repair;
      end;
    end;
end;
{ @end $7072DC }

{ @routine $7073E4 TRanger_RelationToNonRanger }
function TRanger.RelationToNonRanger(Ship: TShip): Byte;
begin
  if (CurrentStanding = standing_coalition_active) and (Ship.CurrentStanding = standing_pirate_military) then
  begin
    Result := 0;
    Exit;
  end;
  if (CurrentStanding = standing_pirate_active) and (Ship.CurrentStanding = standing_coalition_military) then
  begin
    Result := 0;
    Exit;
  end;
  case Ship.TypeId of
    ship_transport:
      if PreferredCareer = career_trader then Result := 90
      else if PreferredCareer = career_warrior then
        Result := OwnerRelations[RaceToOwner(PilotRace), RaceToOwner(Ship.PilotRace)]
      else
        Result := OwnerRelations[RaceToOwner(PilotRace), RaceToOwner(Ship.PilotRace)] shr 1;
    ship_pirate:
      begin
        if PreferredCareer = career_pirate then
          Result := OwnerRelations[RaceToOwner(PilotRace), RaceToOwner(Ship.PilotRace)]
        else
          Result := OwnerRelations[RaceToOwner(PilotRace), RaceToOwner(Ship.PilotRace)] shr 1;
        if (Ship.OwnerId = owner_pirate) and (Galaxy.CoalitionDefeatedTurn = 0) then
          if (Cardinal(Galaxy.GetFactionControlPercent(faction_pirates)) * 2 > Cardinal(Galaxy.GetFactionControlPercent(faction_coalition)) * 3) and
            (Galaxy.GetFactionControlPercent(faction_pirates) > 7) then Result := 10;
      end;
    ship_warrior: Result := Byte((Ship as TWarrior).HomePlanet.RangerRelations[Galaxy.Rangers.IndexOf(Self)]);
    station_dominion:
      if PreferredCareer = career_trader then Result := 40
      else if PreferredCareer = career_warrior then Result := 45
      else Result := 50;
  else
    if Ship.TypeId in [ship_dominator, ship_tranclucator] then Result := 50
    else Result := 100;
  end;
end;
{ @end $7073E4 }

{ @routine $7075F0 TRanger_RelationToRanger }
function TRanger.RelationToRanger(Ranger: Pointer): Byte;
begin
  if IsFemaleHumanPilot and TShip(Ranger).IsFemaleHumanPilot then Result := 100
  else Result := Byte(RangerRelations[Galaxy.Rangers.IndexOf(TObject(Ranger) as TRanger)]);
end;
{ @end $7075F0 }

{ @routine $707640 TRanger_ChangeRelationToRanger }
procedure TRanger.ChangeRelationToRanger(Ranger: Pointer; Amount: Integer);
var
  Relation: Byte;
  NewRelation, Index: Integer;
begin
  Index := Galaxy.Rangers.IndexOf(TObject(Ranger) as TRanger);
  Relation := Byte(RangerRelations[Index]);
  if (TShip(Ranger).GetEffectiveSkillLevel(skill_charisma) > 0) and (Amount > 0) then
    Inc(Amount, Round(Amount * (TShip(Ranger).GetEffectiveSkillLevel(skill_charisma)) * 0.2));
  NewRelation := Relation + Amount;
  if NewRelation < 0 then Relation := 0
  else if NewRelation > 100 then Relation := 100
  else Relation := NewRelation;
  RangerRelations[Index] := Pointer(Relation);
  if (PartnerShip = Ranger) and (Relation <= RelationNormalMin) then
  begin
    CheckForPartnershipBreakup;
    Relation := Byte(RangerRelations[Index]);
  end;
  if (Relation < RelationBadMin) and ((EnemyShip = nil) or (EnemyShip.CurrentStar <> CurrentStar)) then EnemyShip := TShip(Ranger);
  if GetPlayer = Ranger then
  begin
    if RandomIntRange(0, 100) = 0 then SysUtils.Sleep(1);
    if (Byte(RangerRelations[Index]) <> Relation) and not GR_Main.CCInterface.GetTamperDetected then
      GR_Main.CCInterface.SetTamperDetected(True);
  end;
end;
{ @end $707640 }

{ @routine $707788 TRanger_ReactToAttack }
procedure TRanger.ReactToAttack(Attacker: TShip);
begin
  EnemyShip := Attacker;
  if Attacker.TypeId = ship_ranger then
    ChangeRelationToRanger(Attacker, Round(RemapClamped(GetHull.HullPoints, GetHull.Weight * 0.5, GetHull.Weight, -80, -20)));
  if (Attacker.PartnerShip <> nil) and (Attacker.PartnerShip.TypeId = ship_ranger) then
    ChangeRelationToRanger(Attacker.PartnerShip, Round(RemapClamped(GetHull.HullPoints, GetHull.Weight * 0.5, GetHull.Weight, -80, -20)));
  if (Attacker is TTranclucator) and (TTranclucator(Attacker).OwnerShip <> nil) and (TTranclucator(Attacker).OwnerShip.TypeId = ship_ranger) then
    ChangeRelationToRanger(TTranclucator(Attacker).OwnerShip, Round(RemapClamped(GetHull.HullPoints, GetHull.Weight * 0.5, GetHull.Weight, -80, -20)));
end;
{ @end $707788 }

{ @routine $7078F4 TRanger_RecomputeFearState }
function TRanger.RecomputeFearState: Boolean;
var
  I, AttackerCount: Integer;
  Ship: TShip;
  HullThreshold, Threat: Double;
begin
  if Galaxy.SpecialSimulationMode <> 0 then
  begin
    Result := False;
    InFear := Result;
    Exit;
  end;
  if (CurrentPlanet <> nil) or (DockedTo <> nil) then
  begin
    Result := (EnemyShip <> nil) and (EnemyShip.CurrentStar = CurrentStar) and (EnemyShip.Strength > Strength);
    InFear := Result;
    Exit;
  end;
  if HasNoUsableWeapons and (EnemyShip <> nil) and (EnemyShip.CurrentStar = CurrentStar) then
  begin
    Result := True;
    InFear := True;
    Exit;
  end;
  Result := (GetHull.Weight * (1 - RemapClamped(Aggression, 0, 100, 0.7, 0.9)) > GetHull.HullPoints) or
    ((EnemyShip <> nil) and ((EnemyShip.OrderTarget = Self) or (EnemyShip = GetPlayer)) and AcceptsRansomDemandFrom(EnemyShip));
  if not Result then
  begin
    Threat := 0;
    AttackerCount := 0;
    HullThreshold := RemapClamped(GetHull.HullPoints, 50, GetHull.Weight, 0, 3);
    for I := 0 to CurrentStar.Ships.Count - 1 do
    begin
      Ship := CurrentStar.Ships[I];
      if Ship.InNormalSpace and (Ship <> Self) then
      begin
        if Ship = EnemyShip then
        begin
          Threat := Threat + Ship.ChanceToWin(Self);
          Inc(AttackerCount);
        end
        else if ((((Ship.EnemyShip = Self) and (Ship.OrderTarget = Self)) or (Ship.OwnerId = owner_dominator)) and
          (PointDistanceSquared(Position, Ship.Position) < 1440000)) or
          ((Ship.RelationToShip(Self) < RelationBadMin) and (PointDistanceSquared(Position, Ship.Position) < 360000)) then
        begin
          Inc(AttackerCount);
          Threat := Threat + Ship.ChanceToWin(Self);
          if (EnemyShip = nil) or (EnemyShip.CurrentStar <> CurrentStar) or EnemyShip.IsOutsideStarSpace then EnemyShip := Ship
          else if (EnemyShip <> Ship) and (OrderTarget <> EnemyShip) then
            if PointDistanceSquared(EnemyShip.Position, Position) > PointDistanceSquared(Ship.Position, Position) then EnemyShip := Ship;
        end;
      end;
    end;
    if Threat + (AttackerCount - 1) * Threat * 0.3 > HullThreshold + RemapClamped(Aggression, 0, 100, 0, 1) then Result := True;
  end;
  if (GetPlayer = PartnerShip) and (GetHullIntegrityPercent > 35) and (GetPlayer.CurrentStar = CurrentStar) and
    GetPlayer.InNormalSpace and OrderAbsolute then Result := False;
  InFear := Result;
end;
{ @end $7078F4 }

{ @routine $707CA4 TRanger_TryOfferRansomToPursuer }
procedure TRanger.TryOfferRansomToPursuer;
var
  Text: WideString;
  Amount: Integer;
  MaximumOffer, MinimumOffer: Single;
  Accepted: Boolean;
  OtherShip: TShip;
begin
  if InNormalSpace and (EnemyShip <> nil) and (EnemyShip.OrderTarget = Self) and (EnemyShip.TruceShip <> Self) and
    (Money > 100) and not CanEscapePursuer(EnemyShip) and not (EnemyShip.TypeId in NonNegotiatingShipTypes) then
    if (PointDistanceSquared(Position, EnemyShip.Position) <= EnemyShip.GetMaxWeaponRange * EnemyShip.GetMaxWeaponRange) and
      (((Galaxy.CurrentTurn * Integer(EnemyShip.Id) mod 3 = 0) and (NextRandomUnitFloat(RandomState) > 0.2)) or
      (GetHullIntegrityPercent < 20)) and not NoTalk and not EnemyShip.NoTalk then
    begin
      MaximumOffer := Min(Money, GetWealthScaledAmount(1));
      MinimumOffer := Min(Money, (GetWealthScaledAmount(4) + EnemyShip.GetWealthScaledAmount(4)) * 0.5);
      Amount := Round(Max(100, RemapClamped(GetHull.HullPoints, 0, GetHull.Weight, MinimumOffer, MaximumOffer)));
      OtherShip := EnemyShip;
      Accepted := OtherShip.BuildTrucePaymentResponse(Self, Text, Amount);
      if (GetPlayer <> OtherShip) and (GetPlayer.CurrentStar = CurrentStar) then NotifyTruceOffer(OtherShip, Text, Amount);
      if Accepted and RecomputeFearState then TryOfferRansomToPursuer;
    end;
end;
{ @end $707CA4 }

{ @routine $707F7C TRanger_AcceptsRansomDemandFrom }
function TRanger.AcceptsRansomDemandFrom(Ship: TShip): Boolean;
var
  LicenseFactor: Single;
begin
  if (GetPlayer = Ship) and (GetPlayer.PirateLicenseTicks > 0) then LicenseFactor := 1.15
  else LicenseFactor := 1;
  Result := ((80 * LicenseFactor > GetHullIntegrityPercent) and
    (1 * LicenseFactor > ChanceToWin(Ship) + Aggression * 0.005)) or (0.2 * LicenseFactor > ChanceToWin(Ship));
end;
{ @end $707F7C }

{ @routine $708048 TRanger_ApplyAttackReputationChanges }
procedure TRanger.ApplyAttackReputationChanges(Victim: TShip; Severity: Double);
var
  I, J, LastStar: Integer;
  Effect: Single;
  Star: TStar;
  Planet: TPlanet;
  Ship: TShip;
begin
  if (GetPlayer = Self) and (Victim.CurrentStanding <> standing_custom) then
  begin
    if Victim is TKling then
    begin
      if (Victim as TKling).KlingType = dominator_bertor then TrySetAchievementProgress('BERTORSLAYER', GetPlayer.DominatorKillsByType[dominator_bertor]);
      case (Victim as TKling).DominatorSeries of
        series_blazer: TryAddAchievementProgress('REDKILLS', 1);
        series_terron: TryAddAchievementProgress('GREENKILLS', 1);
        series_keller: TryAddAchievementProgress('BLUEKILLS', 1);
      end;
    end;
    if Victim.TypeId = ship_warrior then TryAddAchievementProgress('WARRIORKILLS', 1);
    if Victim.TypeId = station_pirate_base then TryAddAchievementProgress('COUNTERTERRORIST', 1)
    else if (Victim.TypeId = station_medical_base) and (CurrentStar.ControlFaction <> faction_pirates) then TryAddAchievementProgress('TERRORIST', 1)
    else if Victim.TypeId in [station_ranger_center, station_military_base..station_business_center] then TryAddAchievementProgress('TERRORIST', 1);
  end;
  if Self = Victim then Exit;
  if Victim.HasScriptBindings then Exit;
  if GetPlayer = Self then LastStar := Galaxy.Stars.Count - 1
  else LastStar := Galaxy.Stars.Count div 3;
  for I := 0 to LastStar do
  begin
    Star := CurrentStar.StarDistances[I].Star as TStar;
    if (Star.ControlFaction <> faction_dominators) or (Star.Battle <> 0) then
    begin
      Effect := RemapClamped(I, 0, LastStar, 0.5, 0.05) * Severity;
      if (Victim.OwnerId = owner_dominator) or (Victim.OwnerId = owner_pirate) then Effect := 0.05 * Effect
      else if GetPlayer <> Self then Effect := 0.1 * Effect;
      if Victim is TRuins then Effect := Effect * 3;
      if (Victim is TWarrior) and ((Victim as TWarrior).WarriorType = warrior_flagship) then Effect := Effect * 2;
      for J := 0 to Star.Ships.Count - 1 do
      begin
        Ship := Star.Ships[J];
        if (Ship <> Victim) and not Ship.IsHullDestroyed and (Ship.TypeId in [ship_ranger..ship_pirate]) then
          Ship.ChangeRelationToRanger(Self, Round((50 - Ship.RelationToShip(Victim)) * Effect));
      end;
      if Star.Status.HostileFaction = '' then
        for J := 0 to Star.Planets.Count - 1 do
        begin
          Planet := Star.Planets[J];
          if Planet.IsCoalitionOwned then
            Planet.ChangeRelationToRanger(Self, Round((50 - Planet.RelationToShip(Victim)) * Effect));
        end;
    end;
  end;
  Effect := Severity * 0.5;
  if Victim.CurrentStar.ControlFaction <> faction_pirates then Effect := Effect * 0.5;
  if Victim is TRuins then Effect := Effect * 3
  else if Victim.OwnerId <> owner_pirate then Effect := 0.05 * Effect;
  if GetPlayer <> Self then Effect := 0.1 * Effect;
  if (Galaxy.CoalitionDefeatedTurn <> 0) and (CurrentStar.Battle = 0) then Effect := 0.2 * Effect;
  if MainPiratePlanet <> nil then
    MainPiratePlanet.ChangeRelationToRanger(Self, Round((50 - MainPiratePlanet.RelationToShip(Victim)) * Effect));
  if (Victim.HomePlanet <> nil) and Victim.HomePlanet.IsCoalitionOwned and (Victim.HomePlanet.CurrentStar.Status.HostileFaction = '') then
    Victim.HomePlanet.ChangeRelationToRanger(Self, Round((50 - Victim.HomePlanet.RelationToShip(Victim)) / 2));
end;
{ @end $708048 }

{ @routine $7085DC TRanger_ApplyExtortionReputationPenalty }
procedure TRanger.ApplyExtortionReputationPenalty(Victim: TShip);
var
  I, J, LastStar, Activity: Integer;
  Effect: Single;
  Star: TStar;
  Planet: TPlanet;
  Ship: TShip;
begin
  if GetPlayer = Self then Activity := 8 else Activity := 1;
  AddPirateCareerActivity(Activity);
  LastStar := Galaxy.Stars.Count div 3;
  for I := 0 to LastStar do
  begin
    Star := CurrentStar.StarDistances[I].Star as TStar;
    if (Star.ControlFaction <> faction_coalition) and (Star.Battle = 0) then Continue;
    if (Star.Status.HostileFaction <> '') and (Star.Battle = 0) then Continue;
    Effect := RemapClamped(I, 0, LastStar, 0.3, 0.05);
    if GetPlayer <> Self then Effect := 0.1 * Effect;
    for J := 0 to Star.Ships.Count - 1 do
    begin
      Ship := Star.Ships[J];
      if not (Ship.TypeId in [ship_ranger..ship_pirate]) then Continue;
      if (I <> 0) or ((Ship <> Self) and (Ship <> Victim)) then
        Ship.ChangeRelationToRanger(Self, Round((50 - Ship.RelationToShip(Victim)) * Effect));
    end;
    for J := 0 to Star.Planets.Count - 1 do
    begin
      Planet := Star.Planets[J];
      if Planet.IsCoalitionOwned then
        Planet.ChangeRelationToRanger(Self, Round((50 - Planet.RelationToShip(Victim)) * Effect));
    end;
  end;
  if MainPiratePlanet <> nil then MainPiratePlanet.ChangeRelationToRanger(Self, 1);
end;
{ @end $7085DC }

{ @routine $7087F8 TRanger_TryRecruitWingman }
procedure TRanger.TryRecruitWingman;
var
  I, Offers, MaxDistance, Amount: Integer;
  Ship: TShip;
  Ranger: TRanger;
  Text: WideString;
begin
  if (Integer(GetEffectiveSkillLevel(skill_leadership)) > CountWingmen) and (PartnerShip = nil) and
    (Wealth div 20 <= Money) and (Wealth >= Galaxy.AverageRangerCapital * 1.1) and
    (Strength >= 1.1 * Galaxy.AverageRangerStrength) and not HasScriptControl then
  begin
    MaxDistance := Max(GetRadarRange * GetRadarRange, 250000);
    Offers := 0;
    for I := 0 to CurrentStar.Ships.Count - 1 do
    begin
      Ship := CurrentStar.Ships[I];
      if (Ship.TypeId = ship_ranger) and Ship.InNormalSpace and ((Ship.OwnerId = owner_pirate) = (OwnerId = owner_pirate)) and not Ship.HasScriptControl then
      begin
        Ranger := Ship as TRanger;
        if (Ranger <> Self) and (Ranger.PartnerShip <> Self) and (Ranger <> EnemyShip) and (Ranger.EnemyShip <> Self) and
          (GetPlayer <> Ranger) and (MaxDistance >= PointDistanceSquared(Position, Ranger.Position)) and
          (Ranger.RelationToShip(Self) >= RelationNormalMin) and ((NextRandomUnitFloat(RandomState) >= 0.7) or (Rank >= Ranger.Rank)) and
          (PlaceInRating <= Ranger.PlaceInRating) then
        begin
          Amount := Min(Round(Money * 0.7), Ranger.Wealth div 8);
          if not Ranger.BuildPartnershipOfferResponse(Self, Text, Amount) and (NextRandomUnitFloat(RandomState) > 0.1) then Continue;
          if (Ranger.AcceptPartnershipOffer(Self, Text, Amount) or (NextRandomUnitFloat(RandomState) > 0.8)) and
            (GetPlayer.CurrentStar = CurrentStar) then
          begin
            NotifyPartnershipOffer(Ship, Text, Amount);
            Break;
          end;
          Inc(Offers);
          if Offers = 3 then Break;
        end;
      end;
    end;
  end;
end;
{ @end $7087F8 }

{ @routine $708BEC TRanger_CheckForPartnershipBreakup }
procedure TRanger.CheckForPartnershipBreakup;
var
  Leader: TShip;
  // @nested $708B4C CanNotifyPartner
  function CanNotifyPartner: Boolean; // @addr $708B4C @calls "0x00708C12,0x00708C7C,0x00708CFC" @ida "unsigned __int8 __usercall $name@<al>(void *ParentFrame@<^0>);" @stackpop 0 @note "Nested in the partnership check; caller-popped static link."
  begin
    if (CurrentStar <> PartnerShip.CurrentStar) or not InNormalSpace or not PartnerShip.InNormalSpace then
    begin
      Result := False;
      Exit;
    end;
    if CanContactShip(PartnerShip) then
    begin
      Result := True;
      Exit;
    end;
    if not PartnerShip.NoTalk or (PartnerShip <> GetPlayer) then
    begin
      Result := False;
      Exit;
    end;
    PartnerShip.NoTalk := False;
    Result := CanContactShip(PartnerShip);
    PartnerShip.NoTalk := True;
  end;

begin
  if PartnerShip <> nil then
    if PartnershipDaysRemaining < 1 then
  begin
    if CanNotifyPartner then
    begin
      Leader := PartnerShip;
      if (Order = order_follow_ship) and (OrderTarget = PartnerShip) then OrderNone(False);
      PartnerShip := nil;
      NotifyPartnershipExpired(Leader);
    end;
  end
  else if RelationToShip(PartnerShip) < RelationNormalMin then
  begin
    if CanNotifyPartner then
    begin
      Leader := PartnerShip;
      if (Order = order_follow_ship) and (OrderTarget = PartnerShip) then OrderNone(False);
      PartnerShip := nil;
      NotifyPartnerBreak(Leader);
    end;
  end
  else if (EnemyShip <> nil) and (EnemyShip.PartnerShip <> nil) and (EnemyShip.PartnerShip = PartnerShip) then
    if CanNotifyPartner then
  begin
    Leader := PartnerShip;
    if (Order = order_follow_ship) and (OrderTarget = PartnerShip) then OrderNone(False);
    PartnerShip := nil;
    NotifyPartnerRebellion(Leader);
  end;
end;
{ @end $708BEC }

{ @routine $708D54 TRanger_TrustsAttackRequester }
function TRanger.TrustsAttackRequester(Ship: TShip): Boolean;
begin
  Result := RelationToShip(Ship) >= RelationNormalMin;
end;
{ @end $708D54 }

{ @routine $708D6C TRanger_AcceptsAppealFrom }
function TRanger.AcceptsAppealFrom(Ship: TShip): Boolean;
begin
  Result := RelationToShip(Ship) +
    RemapClamped(Ship.Strength, 0.9 * Strength, Strength * 3.0, 0.0, 100.0) > 120.0;
end;
{ @end $708D6C }

{ @routine $7091A8 TRanger_ProcessPrisonAndHostileCheck }
function TRanger.ProcessPrisonAndHostileCheck: Boolean;
var
  I: Integer;
  Warrior: TShip;

  // @nested $708DFC Imprison
  procedure Imprison; // @addr 0x00708DFC @ida "void __cdecl $name(void *ParentFrame);" @note "Caller-popped static link; ranger -4, blocked-turn output -5. Female human pilots have their resulting prison term cleared."
  var
    I: Integer;
    Ship: TShip;
    Text: WideString;
  begin
    PrisonTermRemaining := Round(RemapClamped(CareerStatus[career_pirate], 0.0, 100.0, 61.0, 140.0));
    CurrentSystemKills.Normal := 0;
    CurrentSystemKills.Pirate := 0;
    if CurrentPlanet.OwnerId = owner_pirate then
    begin
      if MainPiratePlanet <> nil then MainPiratePlanet.ChangeRelationToRanger(Self, 80)
      else CurrentPlanet.ChangeRelationToRanger(Self, 80);
    end
    else
    begin
      CurrentPlanet.ChangeRelationToRanger(Self, 80);
      ChangePlanetRelations(nil, relation_change_floor, 45, PlanetOwnerMasks.Coalition);
    end;
    Result := True;
    for I := 0 to CurrentStar.Ships.Count - 1 do
    begin
      Ship := CurrentStar.Ships[I];
      if (Ship.TypeId = ship_warrior) and (Self = Ship.EnemyShip) then
      begin
        Ship.EnemyShip := nil;
        if Self = Ship.OrderTarget then Ship.OrderNone(False);
      end;
    end;
    if IsFemaleHumanPilot then begin
      PrisonTermRemaining := 0;
      Exit;
    end;
    Text := PickLocalizedTextVariant('GalaxyNews.GoToPrison.' + GetTypeNameKey, Seed + Cardinal(Galaxy.CurrentTurn div 10));
    ReplaceTextToken(Text, '<Star>', CurrentStar.Name, TextHighlightColorTag);
    ReplaceTextToken(Text, '<Planet>', CurrentPlanet.Name, TextHighlightColorTag);
    ReplaceTextToken(Text, '<Month>', IntToStr(PrisonTermRemaining div 30), TextHighlightColorTag);
    ReplaceTextToken(Text, '<Name>', GetName, TextHighlightColorTag);
    ReplaceTextToken(Text, '<FullName>', GetFullName(' '), TextHighlightColorTag);
    if (GetPlayer.CurrentStar = CurrentStar) and GetPlayer.InNormalSpace and (Galaxy.CoalitionDefeatedTurn = 0) then
      Galaxy.AddPlanetNewsWithPlayerBubble(news_imprisonment, Text)
    else Galaxy.AddPlanetNews(news_imprisonment, Text);
  end;

begin
  Result := False;
  if CurrentPlanet <> nil then
  begin
    if PrisonTermRemaining > 0 then
    begin
      if (CurrentStar.Battle <> 0) and (Galaxy.CurrentTurn - CurrentStar.LastDominatorPresenceTurn <= 1) then
      begin
        PrisonTermRemaining := 0;
        Result := False;
        RefreshCurrentStanding;
      end
      else
      begin
        Dec(PrisonTermRemaining);
        if PrisonTermRemaining = 0 then
        begin
          Result := False;
          RefreshCurrentStanding;
        end
        else Result := True;
      end;
    end
    else if CurrentPlanet.GetRelationLevelToShip(Self) = relation_level_hostile then
    begin
      Imprison;
      RefreshCurrentStanding;
    end
    else
      for I := 0 to CurrentPlanet.Warriors.Count - 1 do
      begin
        Warrior := CurrentPlanet.Warriors[I];
        if Warrior.EnemyShip = Self then
        begin
          Imprison;
          RefreshCurrentStanding;
          Break;
        end;
      end;
  end;
end;
{ @end $7091A8 }

{ @routine $7092B8 TRanger_ChangeGlobalRelations }
procedure TRanger.ChangeGlobalRelations(Scope: TObject; Mode: TRelationChangeMode; Amount: Byte; HullTypeMask: THullShipTypeMask; OwnerMask: TOwnerMask);
begin
  ChangeShipRelations(Scope, Mode, Amount, HullTypeMask, OwnerMask);
  ChangePlanetRelations(Scope, Mode, Amount, OwnerMask);
end;
{ @end $7092B8 }

{ @routine $709428 TRanger_ChangeShipRelations }
procedure TRanger.ChangeShipRelations(Scope: TObject; Mode: TRelationChangeMode; Amount: Byte; HullTypeMask: THullShipTypeMask; OwnerMask: TOwnerMask);
var Previous: Byte; Ship: TShip; RangerIndex, I, J: Integer; Star: TStar;
  // @nested $7092FC ApplyToShip
  procedure ApplyToShip; // @addr 0x007092FC @ida "void __cdecl $name(void *ParentFrame);" @note "Caller-popped static link; mode -1, previous relation -2, target ship -8, ranger index -12, ranger -16, amount +16."
  begin
    case Mode of
      relation_change_cap: if Previous > Amount then Ship.RangerRelations[RangerIndex] := Pointer(Amount);
      relation_change_floor: if Previous < Amount then Ship.RangerRelations[RangerIndex] := Pointer(Amount);
      relation_change_add: Ship.ChangeRelationToRanger(Self, Amount);
      relation_change_subtract: Ship.ChangeRelationToRanger(Self, -Amount);
      relation_change_subtract_floor_20: if Previous > 20 then
        if Previous - Amount < 20 then Ship.RangerRelations[RangerIndex] := Pointer(20)
        else Ship.ChangeRelationToRanger(Self, -Amount);
    end;
    Exit;
  end;
begin
  RangerIndex := Galaxy.Rangers.IndexOf(Self);
  if Scope is TShip then begin
    Ship := Scope as TShip;
    if (ShipToHullType(Ship) in HullTypeMask) and (Ship.OwnerId in OwnerMask) then begin
      Previous := Byte(Ship.RangerRelations[RangerIndex]);
      ApplyToShip;
    end;
  end
  else for I := 0 to Galaxy.Stars.Count - 1 do begin
    Star := Galaxy.Stars[I];
    if Scope is TConstellation then
      if (Scope as TConstellation) <> Star.Constellation then Continue;
    if Scope is TStar then
      if (Scope as TStar) <> Star then Continue;
    for J := 0 to Star.Ships.Count - 1 do begin
      Ship := Star.Ships[J];
      if (Ship.ScriptShip <> nil) and Ship.HasScriptControl then Continue;
      if (ShipToHullType(Ship) in HullTypeMask) and (Ship.OwnerId in OwnerMask) and
        (Ship.RangerRelations.Count >= 1) then begin
        Previous := Byte(Ship.RangerRelations[RangerIndex]);
        ApplyToShip;
      end;
    end;
  end;
end;
{ @end $709428 }

{ @routine $7095EC TRanger_ChangePlanetRelations }
procedure TRanger.ChangePlanetRelations(Scope: TObject; Mode: TRelationChangeMode; Amount: Byte; OwnerMask: TOwnerMask);
var
  I, J, RangerIndex: Integer;
  Star: TStar;
  Planet: TPlanet;
  Previous: TPercent;
  Event: TGalaxyEvent;
begin
  RangerIndex := Galaxy.Rangers.IndexOf(Self);
  for I := 0 to Galaxy.Stars.Count - 1 do
  begin
    Star := Galaxy.Stars[I];
    if (Scope is TConstellation) and ((Scope as TConstellation) <> Star.Constellation) then Continue;
    if (Scope is TStar) and ((Scope as TStar) <> Star) then Continue;
    for J := 0 to Star.Planets.Count - 1 do
    begin
      Planet := Star.Planets[J];
      if not (Planet.OwnerId in OwnerMask) or not Planet.IsCoalitionOwned then Continue;
      if (Scope is TPlanet) and ((Scope as TPlanet) <> Planet) then Continue;
      Previous := TPercent(Planet.RangerRelations[RangerIndex]);
      case Mode of
        relation_change_cap: if Previous > Amount then Planet.RangerRelations[RangerIndex] := Pointer(Amount);
        relation_change_floor: if Previous < Amount then Planet.RangerRelations[RangerIndex] := Pointer(Amount);
        relation_change_add: Planet.ChangeRelationToRanger(Self, Amount);
        relation_change_subtract: Planet.ChangeRelationToRanger(Self, -Amount);
        relation_change_subtract_floor_20:
          if Previous > 20 then
            if Previous - Amount < 20 then Planet.RangerRelations[RangerIndex] := Pointer(20)
            else Planet.ChangeRelationToRanger(Self, -Amount);
      end;
    end;
  end;
  if GetPlayer = Self then
  begin
    GetPlayer.AchievementStats.CheckHaterAchievement;
    if Scope <> nil then Exit;
    Event := AddGalaxyEvent('GlobalChangeToPlayerReputation');
    Event.AddData(Ord(Mode));
    Event.AddData(Amount);
    Event.AddData(Byte(OwnerMask));
  end;
end;
{ @end $7095EC }

{ @routine $709880 TRanger_GlobalRelationsShips }
function TRanger.GlobalRelationsShips(Scope: TObject; HullTypeMask: THullShipTypeMask; OwnerMask: TOwnerMask): Byte;
var I, J, RangerIndex, Total, Count: Integer; Star: TStar; Ship: TShip; Previous: TPercent;
begin
  if Scope is TShip then begin
    Result := (Scope as TShip).RelationToRanger(Self);
    Exit;
  end;
  RangerIndex := Galaxy.Rangers.IndexOf(Self);
  Total := 0;
  Count := 0;
  for I := 0 to Galaxy.Stars.Count - 1 do begin
    Star := Galaxy.Stars[I];
    if Scope is TConstellation then
      if (Scope as TConstellation) <> Star.Constellation then Continue;
    if Scope is TStar then
      if (Scope as TStar) <> Star then Continue;
    for J := 0 to Star.Ships.Count - 1 do begin
      Ship := Star.Ships[J];
      if (ShipToHullType(Ship) in HullTypeMask) and (Ship.OwnerId in OwnerMask) then begin
        Inc(Count);
        Previous := TPercent(Ship.RangerRelations[RangerIndex]);
        Inc(Total, Previous);
      end;
    end;
  end;
  if Count <> 0 then Result := Total div Count else Result := 50;
end;
{ @end $709880 }

{ @routine $7099EC TRanger_GlobalRelationsPlanets }
function TRanger.GlobalRelationsPlanets(Scope: TObject; OwnerMask: TOwnerMask): Byte;
var I, J, RangerIndex, Total, Count: Integer; Star: TStar; Planet: TPlanet; Previous: TPercent;
begin
  RangerIndex := Galaxy.Rangers.IndexOf(Self);
  Total := 0;
  Count := 0;
  for I := 0 to Galaxy.Stars.Count - 1 do begin
    Star := Galaxy.Stars[I];
    if Scope is TConstellation then
      if (Scope as TConstellation) <> Star.Constellation then Continue;
    if Scope is TStar then
      if (Scope as TStar) <> Star then Continue;
    for J := 0 to Star.Planets.Count - 1 do begin
      Planet := Star.Planets[J];
      if (Planet.OwnerId in OwnerMask) and Planet.IsCoalitionOwned then begin
        Inc(Count);
        Previous := TPercent(Planet.RangerRelations[RangerIndex]);
        Inc(Total, Previous);
      end;
    end;
  end;
  if Count <> 0 then Result := Total div Count else Result := 50;
end;
{ @end $7099EC }

{ @routine $709B1C TRanger_AssignWeaponTargetsInStar }
procedure TRanger.AssignWeaponTargetsInStar;
var
  I, J, AssignedCount: Integer;
  Ship: TShip;
  Weapon: TWeapon;
  Asteroid: TAsteroid;
  Distance: Single;
  Missile: TMissile;
begin
  for I := 1 to WeaponCount do
  begin
    Weapon := Weapons[I];
    Weapon.Target := nil;
  end;
  AssignedCount := 0;
  if CurrentStar.Battle <> 0 then
    for I := 0 to CurrentStar.Ships.Count - 1 do
    begin
      Ship := CurrentStar.Ships[I];
      if (Ship.OwnerId = owner_dominator) and Ship.InNormalSpace then
      begin
    for J := 1 to WeaponCount do
    begin
      Weapon := Weapons[J];
      if ((not (Weapon.GetWeaponInfo.ShotType in [shot_torpedo, shot_missile, shot_rocket])) or (Weapon.Ammo <> 0)) and (Weapon.Target = nil) and IsEquipmentUsable(Weapon) then
        if PointDistanceSquared(Position, Ship.Position) <= Sqr(GetWeaponRange(Weapon)) then
        begin
          Weapon.Target := Ship;
          Inc(AssignedCount);
          if WeaponCount = AssignedCount then Exit;
        end;
    end;
      end;
    end;
  if (EnemyShip <> nil) and (EnemyShip.CurrentStar = CurrentStar) and EnemyShip.InNormalSpace then
  begin
    for J := 1 to WeaponCount do
    begin
      Weapon := Weapons[J];
      if ((not (Weapon.GetWeaponInfo.ShotType in [shot_torpedo, shot_missile, shot_rocket])) or (Weapon.Ammo <> 0)) and (Weapon.Target = nil) and IsEquipmentUsable(Weapon) then
        if PointDistanceSquared(Position, EnemyShip.Position) <= Sqr(GetWeaponRange(Weapon)) then
        begin
          Weapon.Target := EnemyShip;
          Inc(AssignedCount);
          if WeaponCount = AssignedCount then Exit;
        end;
    end;
  end;
  for I := 0 to CurrentStar.Ships.Count - 1 do
  begin
    Ship := CurrentStar.Ships[I];
    if not Ship.IsOutsideStarSpace and (Ship <> Self) and ((RelationToShip(Ship) < RelationBadMin) or (Ship = EnemyShip) or (Ship.EnemyShip = Self)) and
      (Ship.LiberationGroup = nil) and (TruceShip <> Ship) and ((GetPlayer <> Ship) or (GetPlayer.TruceShip <> Self)) then
    begin
      { Native can replace an existing weapon target in this pass. }
    for J := 1 to WeaponCount do
    begin
      Weapon := Weapons[J];
      if ((not (Weapon.GetWeaponInfo.ShotType in [shot_torpedo, shot_missile, shot_rocket])) or (Weapon.Ammo <> 0)) and IsEquipmentUsable(Weapon) then
      begin
        if not (PointDistanceSquared(Position, Ship.Position) <= Sqr(GetWeaponRange(Weapon))) then Continue;
        Weapon.Target := Ship;
        Inc(AssignedCount);
        if WeaponCount = AssignedCount then Exit;
      end;
    end;
    end;
  end;
  for I := 0 to CurrentStar.Missiles.Count - 1 do
  begin
    Missile := CurrentStar.Missiles[I];
    if (Missile.Target = Self) and (Missile.OwnerShip <> Self) then
    begin
    for J := 1 to WeaponCount do
    begin
      Weapon := Weapons[J];
      if not (Weapon.GetWeaponInfo.ShotType in [shot_torpedo, shot_missile, shot_rocket]) and (Weapon.Target = nil) and IsEquipmentUsable(Weapon) then
        if PointDistanceSquared(Position, Missile.Position) <= Sqr(GetWeaponRange(Weapon)) then
        begin
          Weapon.Target := Missile;
          Inc(AssignedCount);
          if WeaponCount = AssignedCount then Exit;
          Break;
        end;
    end;
    end;
  end;
  if IsEquipmentUsable(GetCargoHook) and not OrderAbsolute then
    for I := 0 to CurrentStar.Asteroids.Count - 1 do
    begin
      Asteroid := CurrentStar.Asteroids[I];
      if Asteroid.MineralCount <= CargoFreeSpace then
      begin
        Distance := PointDistanceSquared(Position, Asteroid.Position);
        if Distance <= AsteroidTargetRangeSquared then
        begin
    for J := 1 to WeaponCount do
    begin
      Weapon := Weapons[J];
      if not (Weapon.GetWeaponInfo.ShotType in [shot_area_damage..shot_rocket]) and IsEquipmentUsable(Weapon) then
        if Distance <= Sqr(GetWeaponRange(Weapon)) then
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
  if (GetPlayer <> nil) and (GetPlayer.CurrentStar = CurrentStar) and GetPlayer.InNormalSpace and GetPlayer.ChameleonActive and
    IsPlayerChameleonEffectiveAgainstSelf then
  begin
    for J := 1 to WeaponCount do
    begin
      Weapon := Weapons[J];
      if ((not (Weapon.GetWeaponInfo.ShotType in [shot_torpedo, shot_missile, shot_rocket])) or (Weapon.Ammo <> 0)) and (Weapon.Target = nil) and IsEquipmentUsable(Weapon) then
        if PointDistanceSquared(Position, GetPlayer.Position) <= Sqr(GetWeaponRange(Weapon)) then
        begin
          Weapon.Target := GetPlayer;
          Inc(AssignedCount);
          if WeaponCount = AssignedCount then Exit;
        end;
    end;
  end;
end;
{ @end $709B1C }

{ @routine $70A154 TRanger_SelectEnemyShipInStar }
procedure TRanger.SelectEnemyShipInStar;
var
  I: Integer;
  Ship, PreviousEnemy: TShip;
  Chance, BestChance: Double;
  HasPriorityTarget: Boolean;
begin
  if (EnemyShip <> nil) and (EnemyShip.CurrentStar = CurrentStar) then Exit;
  if UsableWeaponCount = 0 then Exit;
  if (PartnerShip <> nil) and (PartnerShip.EnemyShip <> nil) and
    ((PartnerShip.OrderTarget = PartnerShip.EnemyShip) or (PartnerShip.EnemyShip.OrderTarget = PartnerShip)) and
    (not IsFemaleHumanPilot or not PartnerShip.EnemyShip.IsFemaleHumanPilot) then
  begin
    EnemyShip := PartnerShip.EnemyShip;
    Exit;
  end;
  if PreferredCareer = career_pirate then
    if (GetPlayer.QuestTargetDefendShip <> nil) and (GetPlayer.QuestTargetDefendShip.CurrentStar = CurrentStar) and
      (GetPlayer.QuestTargetDefendShip <> Self) and GetPlayer.QuestTargetDefendShip.InNormalSpace and
      (GetPlayer.QuestTargetDefendShip <> TruceShip) and (GetPlayer.QuestTargetDefendShip.ScriptShip = nil) then
    begin
      EnemyShip := GetPlayer.QuestTargetDefendShip;
      AssignWeaponTargetsInStar;
      Exit;
    end;
  PreviousEnemy := EnemyShip;
  EnemyShip := nil;
  BestChance := 0;
  HasPriorityTarget := False;
  for I := 0 to CurrentStar.Ships.Count - 1 do
  begin
    Ship := CurrentStar.Ships[I];
    if HasPriorityTarget and (Ship.TargetingRestriction <> 6) then Continue;
    if (Ship = Self)
    then Continue;
    if Ship.IsOutsideStarSpace
    then Continue;
    if (TruceShip = Ship)
    then Continue;
    if (Ship.TargetingRestriction in [1..4])
    then Continue;
    if (IsFemaleHumanPilot and Ship.IsFemaleHumanPilot)
    then Continue;
    if ((Ship.PartnerShip <> nil) and (Ship.PartnerShip.CurrentStar = CurrentStar))
    then Continue;
    if (Ship.LiberationGroup <> nil)
    then Continue;
    Chance := ChanceToWin(Ship);
    if (Ship.TargetingRestriction = 6) and (PreferredCareer = career_pirate) and not HasPriorityTarget then
    begin
      BestChance := Chance;
      HasPriorityTarget := True;
      EnemyShip := Ship;
      Continue;
    end;
    if Ship.OwnerId = owner_dominator then
    begin
      if (Chance < BestChance) and (NextRandomUnitFloat(RandomState) > 0.5) then Continue;
    end
    else
    begin
      if (Chance < BestChance)
      then Continue;
      if ((Chance < 0.3) and (StrengthInBestRanger < 0.8))
      then Continue;
      if (PreferredCareer = career_pirate) and (GetDesiredCargoFreeSpace <= CargoFreeSpace) and (GetCargoHook <> nil) then
      begin
        if NextRandomIntRange(0, 30, RandomState) + 60 < RelationToShip(Ship) then Continue;
        if (RelationToShip(Ship) >= RelationGoodMin) and ((Aggression * 0.01 + Chance < 2) or (NextRandomUnitFloat(RandomState) > 0.2)) then Continue;
      end
      else begin
        if (CurrentStar.Battle <> 0)
        then Continue;
        if (RelationToShip(Ship) >= RelationBadMin)
        then Continue;
      end;
      if ((Chance < 1) and not IsTargetStillPursuable(Ship))
      then Continue;
      if ((Ship.TypeId = ship_ranger) and (Chance < 0.9) and (GetPlayer <> Ship))
      then Continue;
    end;
    EnemyShip := Ship;
    BestChance := Chance;
  end;
  if EnemyShip <> nil then
  begin
    if (EnemyShip.TargetingRestriction = 6) or not CanContactShip(EnemyShip) then Exit;
    if not TryExtortShip(EnemyShip) then
    begin
      AssignWeaponTargetsInStar;
      Exit;
    end;
  end;
  EnemyShip := PreviousEnemy;
end;
{ @end $70A154 }

{ @routine $70A5A8 TRanger_EngageEnemyShip }
procedure TRanger.EngageEnemyShip;
var Enemy: TShip;
begin
  if Order = order_follow_ship then OrderNone(False);
  if (EnemyShip <> nil) and (EnemyShip.CurrentStar = CurrentStar) then
    if EnemyShip.InNormalSpace then
    begin
      OrderFollowShip(EnemyShip, follow_min_weapon_range, False);
      if ChanceToWin(EnemyShip) < 0.8 then RequestAlliesAttackShip(EnemyShip);
    end
    else if (ChanceToWin(EnemyShip) > 3) and (GetHullIntegrityPercent > 70) and (EnemyShip.GetHullIntegrityPercent > 70) then
    begin
      if EnemyShip.CurrentPlanet <> nil then
      begin
        if (EnemyShip is TRanger) and ((EnemyShip as TRanger).PrisonTermRemaining > 0) then
        begin
          EnemyShip := nil;
          OrderNone(False);
          Exit;
        end;
        Enemy := EnemyShip;
        if (Enemy is TPirate) and ((Enemy as TPirate).PrisonTermRemaining > 0) then
        begin
          EnemyShip := nil;
          OrderNone(False);
          Exit;
        end;
        OrderMove(Enemy.CurrentPlanet.GetPosition, False);
      end
      else if EnemyShip.DockedTo <> nil then OrderMove(EnemyShip.DockedTo.Position, False);
    end;
end;
{ @end $70A5A8 }

{ @routine $70A738 TRanger_ProcessCombatDialogue }
procedure TRanger.ProcessCombatDialogue;
begin
  if (EnemyShip <> nil) and (OrderTarget = EnemyShip) and ((Integer(Seed) + Galaxy.CurrentTurn) mod 4 = 0) and
    not AcceptsRansomDemandFrom(EnemyShip) then TryExtortShip(EnemyShip);
  if (EnemyShip <> nil) and (OrderTarget = EnemyShip) and ((Integer(Seed) + Galaxy.CurrentTurn) mod 6 = 0) and
    (ChanceToWin(EnemyShip) < 1.1) and (GetHullIntegrityPercent > 30) then RequestAlliesAttackShip(EnemyShip);
end;
{ @end $70A738 }

{ @routine $70A7F8 TRanger_ReactToExtortionDemand }
procedure TRanger.ReactToExtortionDemand(Ranger: Pointer);
begin
  if (GetPlayer = Ranger) or (NextRandomUnitFloat(RandomState) < 0.05) then
  begin
    ChangeRelationToRanger(Ranger, -15);
    HomePlanet.ChangeRelationToRanger(Ranger, -5);
    (TObject(Ranger) as TRanger).AddPirateCareerActivity(2);
  end;
end;
{ @end $70A7F8 }

{ @routine $70AA98 TRanger_BuildMoneyExtortionResponse }
function TRanger.BuildMoneyExtortionResponse(OtherShip: TShip; var Response: WideString; DemandedAmount: Integer): Boolean;
var NextDemandTurn: Integer; LicenseFactor: Single;
  // @nested $70A864 AcceptMoneyDemand
  procedure AcceptMoneyDemand; // @addr 0x0070A864 @ida "void __cdecl $name(void *ParentFrame);" @note "Caller-popped static link; paying ranger -4, requester -8, amount +8."
  var Event: TGalaxyEvent;
  begin
    AddTraderCareerActivity(4);
    AbductedByPirateClan := False;
    if GetPlayer = OtherShip then begin
      LastPlayerExtortionTurn := Galaxy.CurrentTurn;
      Event := AddGalaxyEvent('PlayerExtortsMoney');
      Event.AddData(DemandedAmount);
      Event.AddData(Ord(TypeId));
      Event.AddData(CurrentStar.Id);
      Event.AddData(Id);
      Event.AddData(Ord(OwnerId));
      Event.AddTextData(GetName);
      Event.AddTextData(TypeNameOverrideKey);
      if GetPlayer.PirateLicenseTicks > 0 then begin
        GetPlayer.SetMoney(GetPlayer.Money + Round(DemandedAmount * 0.9));
        Inc(GetPlayer.PendingPirateLicenseCash, Round(DemandedAmount * 0.1));
        if GetPlayer.PendingPirateLicenseCash > MaxMonetaryValue then GetPlayer.PendingPirateLicenseCash := MaxMonetaryValue;
      end else GetPlayer.SetMoney(GetPlayer.Money + DemandedAmount);
    end else OtherShip.SetMoney(OtherShip.Money + DemandedAmount);
    SetMoney(Money - DemandedAmount);
    OtherShip.TruceWithShip(Self);
    if OtherShip is TRanger then (OtherShip as TRanger).ApplyExtortionReputationPenalty(Self);
    if OtherShip.OwnerId = owner_pirate then TNormalShip(OtherShip).AddPirateRankPoints(2);
  end;
begin
  Result := False;
  if (GetPlayer = OtherShip) and (GetPlayer.PirateLicenseTicks > 0) then LicenseFactor := 1.15 else LicenseFactor := 1;
  NextDemandTurn := LastPlayerExtortionTurn + 30;
  if OtherShip is TRanger then ReactToExtortionDemand(OtherShip);
  if ((GetPlayer <> OtherShip) or (PlayerAutomaticControl <> False)) and ((EnemyShip = nil) or (CurrentStar <> EnemyShip.CurrentStar)) then EnemyShip := OtherShip;
  if (GetPlayer = Self) and not PlayerAutomaticControl then begin
    if OtherShip.ShowPlayerDialogue(talk_event_demand_money, FormatText1(OtherShip.LookupTalkText('Talk.Money.Send'), TextHighlightColorTag, '<Money>', IntToStr(DemandedAmount)), DemandedAmount) <> 0 then begin
      AcceptMoneyDemand;
      Result := True;
      PlayerStar.InterruptLongTravel := True;
      GetPlayer.ScriptItemsAct(event_ship_talked_with_player, OtherShip, nil, 0);
    end;
  end
  else if OtherShip.TruceShip = Self then Response := LookupVisibleTalkText('Talk.Truce.WeAlreadyHavePact', OtherShip)
  else if (GetPlayer = OtherShip) and PlayerExtortionPactActive then Response := LookupVisibleTalkText('Talk.Truce.WeAlreadyHavePact', OtherShip)
  else if (GetPlayer = OtherShip) and (Galaxy.CurrentTurn < NextDemandTurn) then Response := LookupVisibleTalkText('Talk.Truce.WeAlreadyHavePact', OtherShip)
  else if not AcceptsRansomDemandFrom(OtherShip) then Response := LookupVisibleTalkText('Talk.Money.' + GetTypeNameKey + 'No', OtherShip)
  else if CanEscapePursuer(OtherShip) then Response := LookupVisibleTalkText('Talk.Money.' + GetTypeNameKey + 'LongDistance', OtherShip)
  else if DemandedAmount > RemapClamped(GetWinChancePercent(OtherShip) * LicenseFactor, 0, 100, GetWealthScaledAmount(4), GetWealthScaledAmount(2)) then
    Response := LookupVisibleTalkText('Talk.Money.' + GetTypeNameKey + 'SumIsVeryBig', OtherShip)
  else if Money < DemandedAmount then Response := LookupVisibleTalkText('Talk.Money.AnswerNotMoney', OtherShip)
  else begin
    Response := LookupVisibleTalkText('Talk.Money.' + GetTypeNameKey + 'Ok', OtherShip);
    AcceptMoneyDemand;
    Result := True;
  end;
end;
{ @end $70AA98 }

{ @routine $70B2F0 TRanger_BuildCargoExtortionResponse }
function TRanger.BuildCargoExtortionResponse(OtherShip: TShip; var Response: WideString): Boolean;
var Forced: Boolean; NextDemandTurn: Integer;
  // @nested $70B010 AcceptCargoDemand
  procedure AcceptCargoDemand; // @addr 0x0070B010 @ida "void __cdecl $name(void *ParentFrame);" @note "Caller-popped static link; paying ranger -4, requester -8. Drops goods and can set the player pact flag."
  var Good: Byte; Pass, Count, TotalValue, LowValue, HighValue: Integer; Enough: Boolean; Divisor: Single; Event: TGalaxyEvent;
  begin
    AddTraderCareerActivity(4);
    AbductedByPirateClan := False;
    TotalValue := 0;
    Enough := False;
    LowValue := GetWealthScaledAmount(1);
    HighValue := GetWealthScaledAmount(4);
    for Pass := 1 to 3 do begin
      for Good := Low(TGoodsIndex) to High(TGoodsIndex) do
        if CargoGoods[Good].Count > 0 then begin
          Divisor := RemapClamped(CargoGoods[Good].Count * GoodsMarket[Good].AveragePrice, LowValue, HighValue, 2, 8);
          Count := Max(Int64(1), Round(CargoGoods[Good].Count / Divisor));
          Inc(TotalValue, Count * GoodsMarket[Good].AveragePrice);
          DropGoodsIntoSpace(Good, Count);
          if TotalValue > HighValue then begin Enough := True; Break; end;
        end;
      if Enough then Break;
    end;
    OtherShip.TruceWithShip(Self);
    if GetPlayer = OtherShip then begin
      LastPlayerExtortionTurn := Galaxy.CurrentTurn;
      Event := AddGalaxyEvent('PlayerExtortsGoods');
      Event.AddData(TotalValue);
      Event.AddData(Ord(TypeId));
      Event.AddData(CurrentStar.Id);
      Event.AddData(Id);
      Event.AddData(Ord(OwnerId));
      Event.AddTextData(GetName);
      Event.AddTextData(TypeNameOverrideKey);
    end;
    if GetPlayer = OtherShip then PlayerExtortionPactActive := True;
    OtherShip.OrderMove(Position, True);
    if OtherShip is TRanger then (OtherShip as TRanger).ApplyExtortionReputationPenalty(Self);
    if OtherShip.OwnerId = owner_pirate then TNormalShip(OtherShip).AddPirateRankPoints(2);
  end;
begin
  Result := False;
  if OtherShip is TRanger then ReactToExtortionDemand(OtherShip);
  if ((GetPlayer <> OtherShip) or (PlayerAutomaticControl <> False)) and ((EnemyShip = nil) or (CurrentStar <> EnemyShip.CurrentStar)) then EnemyShip := OtherShip;
  if (GetPlayer = Self) and not PlayerAutomaticControl then begin
    if OtherShip.ShowPlayerDialogue(talk_event_demand_goods, OtherShip.LookupTalkText('Talk.Goods.Send'), 0) <> 0 then begin
      AcceptCargoDemand;
      Result := True;
      PlayerStar.InterruptLongTravel := True;
      GetPlayer.ScriptItemsAct(event_ship_talked_with_player, OtherShip, nil, 0);
    end;
  end else begin
    Forced := (GetPlayer = OtherShip) and OtherShip.IsHealthEffectActive(stimulant_one_eyed_khamas);
    NextDemandTurn := LastPlayerExtortionTurn + 30;
  if OtherShip.TruceShip = Self then Response := LookupVisibleTalkText('Talk.Goods.WeAlreadyHavePact', OtherShip)
  else if (GetPlayer = OtherShip) and PlayerExtortionPactActive then Response := LookupVisibleTalkText('Talk.Goods.WeAlreadyHavePact', OtherShip)
  else if (GetPlayer = OtherShip) and (Galaxy.CurrentTurn < NextDemandTurn) then Response := LookupVisibleTalkText('Talk.Goods.WeAlreadyHavePact', OtherShip)
  else if not AcceptsRansomDemandFrom(OtherShip) and not Forced then Response := LookupVisibleTalkText('Talk.Goods.' + GetTypeNameKey + 'No', OtherShip)
  else if CanEscapePursuer(OtherShip) and not Forced then Response := LookupVisibleTalkText('Talk.Goods.' + GetTypeNameKey + 'LongDistance', OtherShip)
  else if not HasCargoGoods then Response := LookupVisibleTalkText('Talk.Goods.AnswerNotGoods', OtherShip)
  else begin
    Response := LookupVisibleTalkText('Talk.Goods.' + GetTypeNameKey + 'Ok', OtherShip);
    AcceptCargoDemand;
    if GetPlayer = OtherShip then PlayerExtortionPactActive := True;
    Result := True;
  end;
  end;
end;
{ @end $70B2F0 }

{ @routine $70B950 TRanger_BuildTrucePaymentResponse }
function TRanger.BuildTrucePaymentResponse(OtherShip: TShip; var Response: WideString; OfferedAmount: Integer): Boolean;
var Text: WideString; NextDemandTurn: Integer;
  // @nested $70B710 AcceptTrucePayment
  procedure AcceptTrucePayment; // @addr 0x0070B710 @ida "void __cdecl $name(void *ParentFrame);" @note "Caller-popped static link; payer -4, receiving ranger -8, amount +8."
  var Event: TGalaxyEvent;
  begin
    OtherShip.SetMoney(OtherShip.Money - OfferedAmount);
    if GetPlayer = Self then begin
      Event := AddGalaxyEvent('PlayerAcceptsMoneyForTruce');
      Event.AddData(OfferedAmount);
      Event.AddData(Ord(OtherShip.TypeId));
      Event.AddData(OtherShip.CurrentStar.Id);
      Event.AddData(OtherShip.Id);
      Event.AddData(Ord(OtherShip.OwnerId));
      Event.AddTextData(OtherShip.GetName);
      Event.AddTextData(OtherShip.TypeNameOverrideKey);
      if (GetPlayer.PirateLicenseTicks > 0) and (OtherShip.TypeId <> ship_pirate) and
        ((OtherShip.TypeId <> ship_ranger) or (OtherShip.GetDominantCareer <> career_pirate)) then begin
        SetMoney(Money + Round(OfferedAmount * 0.9));
        Inc(GetPlayer.PendingPirateLicenseCash, Round(OfferedAmount * 0.1));
        if GetPlayer.PendingPirateLicenseCash > MaxMonetaryValue then GetPlayer.PendingPirateLicenseCash := MaxMonetaryValue;
      end else SetMoney(Money + OfferedAmount);
    end else SetMoney(Money + OfferedAmount);
    if (OwnerId = owner_pirate) and (OtherShip is TRanger) then AddPirateRankPoints(2);
    if (OwnerId = owner_pirate) and (OtherShip is TTransport) then AddPirateRankPoints(1);
    TruceWithShip(OtherShip);
  end;
begin
  Result := False;
  NextDemandTurn := LastPlayerExtortionTurn + 30;
  if OtherShip is TRanger then (OtherShip as TRanger).AddTraderCareerActivity(1);
  if (GetPlayer = Self) and not PlayerAutomaticControl then begin
    if TurnsSinceLastRequestToPlayer < 7 then Exit;
    Text := OtherShip.LookupTalkText('Talk.Truce.' + OtherShip.GetTypeNameKey + 'Send');
    if OtherShip.ShowPlayerDialogue(talk_event_offer_truce, FormatText1(Text, TextHighlightColorTag, '<Money>', IntToStr(OfferedAmount)), 0) <> 0 then begin
      AcceptTrucePayment;
      Result := True;
      PlayerStar.InterruptLongTravel := True;
      GetPlayer.ScriptItemsAct(event_ship_talked_with_player, OtherShip, nil, 0);
    end;
  end
  else if OtherShip.TruceShip = Self then Response := LookupVisibleTalkText('Talk.Truce.WeAlreadyHavePact', OtherShip)
  else if (GetPlayer = OtherShip) and PlayerExtortionPactActive then Response := LookupVisibleTalkText('Talk.Truce.WeAlreadyHavePact', OtherShip)
  else if (GetPlayer = OtherShip) and (Galaxy.CurrentTurn < NextDemandTurn) then Response := LookupVisibleTalkText('Talk.Truce.WeAlreadyHavePact', OtherShip)
  else if RecomputeFearState or ((ChanceToWin(OtherShip) < 1) and (GetHullIntegrityPercent < 40)) or (ChanceToWin(OtherShip) < 0.25) or
    (OfferedAmount > RemapClamped(GetWinChancePercent(OtherShip), 0, 100, GetWealthScaledAmount(1), GetWealthScaledAmount(3))) then begin
    Response := LookupVisibleTalkText('Talk.Truce.' + GetTypeNameKey + 'Ok', OtherShip);
    AcceptTrucePayment;
    Result := True;
  end else Response := LookupVisibleTalkText('Talk.Truce.' + GetTypeNameKey + 'No', OtherShip);
end;
{ @end $70B950 }

{ @routine $70BE58 TRanger_BuildAttackRequestResponse }
function TRanger.BuildAttackRequestResponse(Requester: TShip; var Response: WideString; Target: TShip): Boolean;
  // @nested $70BD80 AcceptAttackRequest
  procedure AcceptAttackRequest; // @addr 0x0070BD80 @ida "void __cdecl $name(void *ParentFrame);" @note "Caller-popped static link; ranger -4, requester -8, text output -12, Boolean output -13, target +8."
  begin
    Response := LookupVisibleTalkText('Talk.Attack.' + GetTypeNameKey + 'Ok', Requester);
    SetJointAttackTarget(Requester, Target);
    Result := True;
  end;
begin
  Result := False;
  if Requester is TRanger then begin
    if Target.TypeId in [ship_ranger..ship_pirate] then Target.ChangeRelationToRanger(Requester, -20);
    if (Target.OwnerId = owner_dominator) or (Target.TypeId = ship_pirate) then (Requester as TRanger).AddWarriorCareerActivity(1)
    else (Requester as TRanger).AddPirateCareerActivity(8);
  end;
  if (GetPlayer = Self) and not PlayerAutomaticControl then begin
    if Requester.ShowPlayerDialogue(talk_event_attack, FormatText1(Requester.LookupTalkText('Talk.Attack.' + Requester.GetTypeNameKey + 'Send'),
      TextHighlightColorTag, '<Target>', Target.GetName + GetLocalObjectLink(Target, False)), 0) <> 0 then begin
      SetJointAttackTarget(Requester, Target);
      Result := True;
      PlayerStar.InterruptLongTravel := True;
      GetPlayer.ScriptItemsAct(event_ship_talked_with_player, Requester, nil, 0);
    end;
  end
  else if (PartnerShip = Requester) or ((OrderTarget = Target) and (GetRelationLevelToShip(Target) = relation_level_hostile)) then AcceptAttackRequest
  else if TruceShip = Target then Response := FormatText1(LookupVisibleTalkText('Talk.Attack.WeAlreadyHavePact', Requester), TextHighlightColorTag, '<Target>', Target.GetName)
  else if ((RelationToShip(Target) >= RelationExcellentMin) or ((RelationToShip(Target) >= RelationNormalMin) and (PreferredCareer <> career_pirate))) and (PartnerShip <> Requester) then begin
    if not (Target is TTranclucator) then Response := LookupVisibleTalkText('Talk.Attack.' + GetTypeNameKey + 'WeFriends', Requester)
    else if TTranclucator(Target).OwnerShip = Self then Response := LookupVisibleTalkText('Talk.Attack.' + GetTypeNameKey + 'ItsMyTranc', Requester)
    else if TTranclucator(Target).OwnerShip = Requester then Response := LookupVisibleTalkText('Talk.Attack.' + GetTypeNameKey + 'ItsYourTranc', Requester)
    else Response := LookupVisibleTalkText('Talk.Attack.' + GetTypeNameKey + 'WeFriendsTranc', Requester);
  end else if AcceptsRansomDemandFrom(Target) or InFear then Response := LookupVisibleTalkText('Talk.Attack.' + GetTypeNameKey + 'Fear', Requester)
  else if not TrustsAttackRequester(Requester) then Response := LookupVisibleTalkText('Talk.Attack.' + GetTypeNameKey + 'Suspect', Requester)
  else if HasLockedOrFollowOrder and (PartnerShip <> Requester) then Response := LookupVisibleTalkText('Talk.Attack.' + GetTypeNameKey + 'HaveBusiness', Requester)
  else AcceptAttackRequest;
end;
{ @end $70BE58 }

{ @routine $70C4B0 TRanger_BuildPartnershipOfferResponse }
function TRanger.BuildPartnershipOfferResponse(OtherShip: TShip; var Response: WideString; PaymentAmount: Integer): Boolean;
begin
  Result := False;
  if RelationToShip(OtherShip) < 45 then Response := LookupVisibleTalkText('Talk.Partner.Suspect', OtherShip)
  else if PartnerShip <> nil then
    Response := FormatText1(LookupVisibleTalkText('Talk.Partner.AlreadyHavePartner', OtherShip), TextHighlightColorTag, '<Partner>', (PartnerShip as TRanger).Name)
  else if CountWingmen > 0 then Response := LookupVisibleTalkText('Talk.Partner.ILeader', OtherShip)
  else if (OtherShip is TRanger) and (Integer(OtherShip.GetEffectiveSkillLevel(skill_leadership)) <= (OtherShip as TRanger).CountWingmen) then
    Response := LookupVisibleTalkText('Talk.Partner.NeedLeadership', OtherShip)
  else if (OtherShip is TNormalShip) and ((OtherShip as TNormalShip).Rank < Rank) then
    Response := LookupVisibleTalkText('Talk.Partner.YouNeedInMoreRank', OtherShip)
  else if CalculatePartnershipMonths(PaymentAmount, OtherShip) = 0 then Response := LookupVisibleTalkText('Talk.Partner.SmallMoney', OtherShip)
  else Result := True;
  Response := FormatText1(Response, TextHighlightColorTag, '<Ranger>', (OtherShip as TRanger).Name);
end;
{ @end $70C4B0 }

{ @routine $70C874 TRanger_AcceptPartnershipOffer }
function TRanger.AcceptPartnershipOffer(OtherShip: TShip; var Response: WideString; PaymentAmount: Integer): Boolean;
begin
  if BuildPartnershipOfferResponse(OtherShip, Response, PaymentAmount) then
  begin
    PartnershipDaysRemaining := 30 * CalculatePartnershipMonths(PaymentAmount, OtherShip);
    Response := FormatText2(LookupVisibleTalkText('Talk.Partner.Ok', OtherShip), TextHighlightColorTag,
      '<Month>', IntToStr(CalculatePartnershipMonths(PaymentAmount, OtherShip)), '<Ranger>', (OtherShip as TRanger).Name);
    PartnerShip := OtherShip;
    OrderAbsolute := False;
    Result := True;
    SetMoney(Money + PaymentAmount);
    OtherShip.SetMoney(OtherShip.Money - PaymentAmount);
    if GetPlayer = OtherShip then GetPlayer.AchievementStats.CheckMasterAchievement;
  end
  else Result := False;
end;
{ @end $70C874 }

{ @routine $70CA44 TRanger_GetProgramName }
function TRanger.GetProgramName(ProgramIndex: TProgramIndex): WideString;
begin
  Result := LocalizedText('Programms.' + ProgramNames[ProgramIndex] + '.Name');
end;
{ @end $70CA44 }

{ @routine $70CAD8 TRanger_GetProgramInfoText }
function TRanger.GetProgramInfoText(ProgramIndex: TProgramIndex): WideString;
begin
  Result := FormatText1(LocalizedText('Programms.' + ProgramNames[ProgramIndex] + '.Text'),
    TextHighlightColorTag, '<Count>', IntToStr(ProgramCounts[ProgramIndex]));
end;
{ @end $70CAD8 }

{ @routine $70CC08 TRanger_HasProgram }
function TRanger.HasProgram(ProgramIndex: TProgramIndex): Boolean;
begin
  Result := ProgramCounts[ProgramIndex] > 0;
end;
{ @end $70CC08 }

{ @routine $70CC18 TRanger_CountProgramsInFilter }
function TRanger.CountProgramsInFilter(Filter: TRangerProgramMask): Integer;
var
  I: TProgramIndex;
begin
  Result := 0;
  for I := Low(ProgramCounts) to High(ProgramCounts) do
    if I in Filter then Inc(Result, ProgramCounts[I]);
end;
{ @end $70CC18 }

{ @routine $70CC48 TRanger_SelectRandomProgramIdFromFilter }
function TRanger.SelectRandomProgramIdFromFilter(Filter: TRangerProgramMask): TProgramIndex;
var
  ProgramId: TProgramIndex;
  Attempt: Integer;
begin
  Attempt := 0;
  Result := program_keller_call;
  while True do
  begin
    Inc(Attempt);
    if Attempt > 10000 then Break;
    ProgramId := TProgramIndex(SeededRandomIntRange(Ord(Low(ProgramCounts)), Ord(High(ProgramCounts)), CurrentStar.GenerationSeed * (Galaxy.CurrentTurn div 65) + Attempt));
    if ProgramId in Filter then
    begin
      Result := ProgramId;
      Break;
    end;
  end;
end;
{ @end $70CC48 }

{ @routine $70CCAC TRanger_SelectProgramReward }
function TRanger.SelectProgramReward: TProgramIndex;
const
  BasicProgram = [program_intercom];
  OtherPrograms = [program_shipwreck..program_disconnection];
begin
  if (CountProgramsInFilter(BasicProgram) = 0) or (CountProgramsInFilter(BasicProgram) < RandomIntRange(3, 10)) then Result := program_intercom
  else Result := SelectRandomProgramIdFromFilter(OtherPrograms);
end;
{ @end $70CCAC }

{ @routine $70CD04 TRanger_GetProgramRewardCount }
function TRanger.GetProgramRewardCount(ProgramIndex: TProgramIndex): Integer;
begin
  if ProgramIndex = program_intercom then
    Result := Round(SeededRandomIntRange(12, 20, Galaxy.GenerationSeed + Cardinal(Galaxy.CurrentTurn div 35)) /
      GalaxyDifficultyTuning[Galaxy.DifficultyLevels[7]].QuestTimeAndExperienceFactor)
  else
    Result := Round(SeededRandomIntRange(1, 3, Galaxy.GenerationSeed + Cardinal(Galaxy.CurrentTurn div 35)) /
      GalaxyDifficultyTuning[Galaxy.DifficultyLevels[7]].GoodsEventDurationFactor);
  Result := Max(1, Result);
end;
{ @end $70CD04 }

{ @routine $70CDC8 TRanger_AdjustItemEvaluation }
function TRanger.AdjustItemEvaluation(Item: TItem; PriceMode: Byte; Effectiveness: Single): Single;
const
  NoFlags = [];
var
  MoneyPenalty, EffectivenessScale, WeightPenalty, FragilityScale: Single;
  Price: Integer;
  DesiredFreeFraction, DesiredMoneyFraction, HullValueScale: Single;
begin
  case PreferredCareer of
    career_warrior: begin DesiredMoneyFraction := 0.05; FragilityScale := 1.2; HullValueScale := 1.5 end;
    career_pirate: begin DesiredMoneyFraction := 0.07; FragilityScale := 1; HullValueScale := 1 end;
    career_trader: begin DesiredMoneyFraction := 0.1; FragilityScale := 0.8; HullValueScale := 0.5 end;
  else
    DesiredMoneyFraction := 0.1;
    FragilityScale := 1;
    HullValueScale := 1;
  end;
  if Item.ItemType in [item_fuel_tanks, item_radar, item_scanner] then
    FragilityScale := FragilityScale * 0.5;
  DesiredFreeFraction := Max(0.01, Min(0.99, GetDesiredCargoFreeSpace / Max(100, GetHull.Weight)));
  MoneyPenalty := Sqr((1 / Max(0.01, SmoothedMoneyFraction) - 1) / (1 / DesiredMoneyFraction - 1)) /
    Max(SmoothedWealth * 0.05, 1000);
  EffectivenessScale := 2 / Max(10, SmoothedEquipmentEffectiveness);
  WeightPenalty := Sqr((1 / Max(0.01, SmoothedFreeCapacityFraction) - 1) / (1 / DesiredFreeFraction - 1)) /
    Max(10, GetHull.Weight * 0.1);
  MoneyPenalty := MoneyPenalty * 0.01 * (100 + SeededRandomIntRange(-20, 20, Id + Seed));
  EffectivenessScale := EffectivenessScale * 0.01 * (100 + SeededRandomIntRange(-20, 20, Id * 3 + Seed));
  WeightPenalty := WeightPenalty * 0.01 * (100 + SeededRandomIntRange(-20, 20, Id * 5 + Seed));
  case PriceMode of
    4: begin
      Price := Item.Cost;
      MoneyPenalty := MoneyPenalty * RemapClamped(EquipmentPriceSensitivity, 0, 1, 0.2, 1);
    end;
    3: begin
      Price := Item.CalculateResaleValue(GetEffectiveSkillLevel(skill_trading));
      MoneyPenalty := MoneyPenalty * RemapClamped(EquipmentPriceSensitivity, 0, 1, 0.2, 1);
    end;
    1: Price := -Item.Cost;
    2: Price := 0;
    0: begin
      Price := 0;
      WeightPenalty := 0;
      FragilityScale := 0;
    end;
  else
    Price := 0;
    WeightPenalty := 0;
  end;
  if Item.ItemType <> item_hull then
    Result := Effectiveness * EffectivenessScale * (1 + (2 - TEquipment(Item).GetFragilityFactor(NoFlags)) * FragilityScale) -
      Item.Weight * WeightPenalty - Price * MoneyPenalty
  else
    Result := (HullValueScale * Item.Weight / Max(0.01, TEquipment(Item).GetFragilityFactor(NoFlags)) + Effectiveness) * EffectivenessScale +
      Item.Weight * WeightPenalty - Price * 0.25 * MoneyPenalty;
end;
{ @end $70CDC8 }

{ @routine $70D378 TRanger_EvaluateStatBonus }
function TRanger.EvaluateStatBonus(BonusKind: TEquipmentBonusKind; Value: Integer): Single;
const
  ScannerFlags = [damage_flag_scanner_bonus..damage_flag_droid_block];
  NoFlags = [];
begin
  Result := 0;
  if Value = 0 then Exit;
  case BonusKind of
    bonus_armor: Result := Value * 200;
    bonus_fuel_capacity: Result := Value * 2.5;
    bonus_speed: Result := Value;
    bonus_jump_range: Result := Value * 25;
    bonus_radar_range: Result := Value * 0.063;
    bonus_scanner_power: Result := Value * 5 + Value * 20 * CountWeaponsByDamageFlags(ScannerFlags);
    bonus_repair_points: Result := Value * 10 / Max(0.1, GetHull.GetFragilityFactor(NoFlags));
    bonus_hook_power: Result := (Min(Value, HullBaseSize * EquipmentSizeFactors[5]) + Value * 0.1) * 1.5;
    bonus_defense: Result := Value * 5 * 100 / Max(5, 100 - Value) * 45 / Max(5, 45 - Value);
    bonus_energy_damage: Result := Value * 10;
    bonus_splinter_damage: Result := Value * 10;
    bonus_missile_damage: Result := Value * 10 * (0.1 + ShortInt(GetRadarRange > 0) * 0.9);
    bonus_weapon_range: Result := Value * Sqr(Max(100, SmoothedEnemySpeed) / Max(100, SmoothedSpeed));
    bonus_hook_range: Result := Value * 0.15;
    bonus_mass: Result := RemapClamped(Value + GetHull.Weight * 0.1, HullMassEvaluationStart, HullMassEvaluationEnd, 1, 0.333) * 5000;
    bonus_radar_slots:
      if (GetSlotCount(slot_radar) = 0) and (Value > 0) then Result := RangerSlotBonusEvaluationWeights[PreferredCareer, BonusKind] * 0.3
      else if (GetRadar <> nil) and (Value < 0) then Result := -RangerSlotBonusEvaluationWeights[PreferredCareer, BonusKind] - RangerSlotBonusEvaluationWeights[PreferredCareer, bonus_weapon_slots] * CountMissileWeapons
      else if (GetSlotCount(slot_radar) = 1) and (Value < 0) then Result := RangerSlotBonusEvaluationWeights[PreferredCareer, BonusKind] * -0.3;
    bonus_scanner_slots:
      if (GetSlotCount(slot_scanner) = 0) and (Value > 0) then Result := RangerSlotBonusEvaluationWeights[PreferredCareer, BonusKind] * 0.3
      else if (GetScanner <> nil) and (Value < 0) then Result := -RangerSlotBonusEvaluationWeights[PreferredCareer, BonusKind] - CountWeaponsByDamageFlags(ScannerFlags) * 0.1 * RangerSlotBonusEvaluationWeights[PreferredCareer, bonus_weapon_slots]
      else if (GetSlotCount(slot_scanner) = 1) and (Value < 0) then Result := RangerSlotBonusEvaluationWeights[PreferredCareer, BonusKind] * -0.3;
    bonus_repair_robot_slots:
      if (GetSlotCount(slot_repair_robot) = 0) and (Value > 0) then Result := RangerSlotBonusEvaluationWeights[PreferredCareer, BonusKind] * 0.3
      else if (GetRepairRobot <> nil) and (Value < 0) then Result := -RangerSlotBonusEvaluationWeights[PreferredCareer, BonusKind]
      else if (GetSlotCount(slot_repair_robot) = 1) and (Value < 0) then Result := RangerSlotBonusEvaluationWeights[PreferredCareer, BonusKind] * -0.3;
    bonus_cargo_hook_slots:
      if (GetSlotCount(slot_cargo_hook) = 0) and (Value > 0) then Result := RangerSlotBonusEvaluationWeights[PreferredCareer, BonusKind] * 0.3
      else if (GetCargoHook <> nil) and (Value < 0) then Result := -RangerSlotBonusEvaluationWeights[PreferredCareer, BonusKind]
      else if (GetSlotCount(slot_cargo_hook) = 1) and (Value < 0) then Result := RangerSlotBonusEvaluationWeights[PreferredCareer, BonusKind] * -0.3;
    bonus_defense_slots:
      if (GetSlotCount(slot_defense_generator) = 0) and (Value > 0) then Result := RangerSlotBonusEvaluationWeights[PreferredCareer, BonusKind] * 0.3
      else if (GetDefGenerator <> nil) and (Value < 0) then Result := -RangerSlotBonusEvaluationWeights[PreferredCareer, BonusKind]
      else if (GetSlotCount(slot_defense_generator) = 1) and (Value < 0) then Result := RangerSlotBonusEvaluationWeights[PreferredCareer, BonusKind] * -0.3;
    bonus_weapon_slots:
      begin
        if (GetSlotCount(slot_weapon) < 5) and (Value > 0) then
          Result := Min(Value, 5 - GetSlotCount(slot_weapon)) * RangerSlotBonusEvaluationWeights[PreferredCareer, BonusKind];
        if Value < 0 then Result := Max(Value, -GetSlotCount(slot_weapon)) * RangerSlotBonusEvaluationWeights[PreferredCareer, BonusKind];
        if CountEquippedWeapons > Max(Value + GetSlotCount(slot_weapon), 1) then
          Result := Result - (RangerSlotBonusEvaluationWeights[PreferredCareer, BonusKind] * 0.6) * (CountEquippedWeapons - Max(1, Value + GetSlotCount(slot_weapon)));
      end;
    bonus_artefact_slots:
      begin
        if (GetSlotCount(slot_artefact) < DefaultHullSlotCounts[slot_artefact]) and (Value > 0) then
          Result := Min(Value, DefaultHullSlotCounts[slot_artefact] - GetSlotCount(slot_artefact)) * RangerSlotBonusEvaluationWeights[PreferredCareer, BonusKind];
        if Value < 0 then Result := Max(Value, -GetSlotCount(slot_artefact)) * RangerSlotBonusEvaluationWeights[PreferredCareer, BonusKind];
        if Artefacts <> nil then
          if Artefacts.Count > Max(Value + GetSlotCount(slot_artefact), 0) then Result := -1000;
      end;
    bonus_afterburner_slots:
      if (GetSlotCount(slot_afterburner) = 0) and (Value > 0) then Result := RangerSlotBonusEvaluationWeights[PreferredCareer, BonusKind]
      else if (GetSlotCount(slot_afterburner) = 1) and (Value < 0) then Result := -RangerSlotBonusEvaluationWeights[PreferredCareer, BonusKind];
    bonus_accuracy..bonus_leadership:
      begin
        if Value > 0 then
          Result := Min(6 - GetEffectiveSkillLevel(EquipmentBonusSkills[BonusKind]), Value) * RangerSkillBonusEvaluationWeights[PreferredCareer, BonusKind];
        if (Value > 0) and (Value + GetEffectiveSkillLevel(EquipmentBonusSkills[BonusKind]) > 6) then
          Result := Result + (RangerSkillBonusEvaluationWeights[PreferredCareer, BonusKind] * 0.05) * (Value + GetEffectiveSkillLevel(EquipmentBonusSkills[BonusKind]) - 6);
        if Value < 0 then
          Result := Min(GetEffectiveSkillLevel(EquipmentBonusSkills[BonusKind]), -Value) * -RangerSkillBonusEvaluationWeights[PreferredCareer, BonusKind];
        if (Value < 0) and (Value + GetEffectiveSkillLevel(EquipmentBonusSkills[BonusKind]) < 0) then
          Result := Result + (RangerSkillBonusEvaluationWeights[PreferredCareer, BonusKind] * 0.03) * (Value + GetEffectiveSkillLevel(EquipmentBonusSkills[BonusKind]));
      end;
  else Result := 0;
  end;
  if (PreferredCareer = career_warrior) and
    (BonusKind in [bonus_armor, bonus_radar_range, bonus_repair_points, bonus_defense, bonus_weapon_range]) then Result := Result * 1.3;
  if (PreferredCareer = career_pirate) and
    (BonusKind in [bonus_speed, bonus_energy_damage, bonus_splinter_damage, bonus_mass]) then Result := Result * 1.3;
  if (PreferredCareer = career_trader) and
    (BonusKind in [bonus_fuel_capacity, bonus_jump_range]) then Result := Result * 1.3;
  if BonusKind in [bonus_accuracy..bonus_leadership] then
    Result := Result * 0.01 * (100 + SeededRandomIntRange(-60, 60, Ord(BonusKind) * 131 + Seed)) *
      RaceSkillEvaluationFactors[PilotRace, EquipmentBonusSkills[BonusKind]]
  else
    Result := Result * 0.01 * (100 + SeededRandomIntRange(-15, 15, Ord(BonusKind) * 131 + Seed));
end;
{ @end $70D378 }

{ @routine $70E0D4 TRanger_EvaluateWeaponDamage }
function TRanger.EvaluateWeaponDamage(Weapon: TWeapon; IncludeAdditiveBonuses: Boolean; BaseDamage: Single): Single;
const
  ScannerFlags = [damage_flag_scanner_bonus..damage_flag_droid_block];
  ShockFlags = [damage_flag_shock];
  AcidFlags = [damage_flag_acid];
var
  ScannerFactor, StatusFactor: Single;
  Flags: TDamageFlagSet;
  SpeedFactor: Single;
  I, ShotTotal: Integer;
begin
  Flags := Weapon.GetDamageFlags;
  if (Flags * ScannerFlags <> []) and (GetScanner <> nil) and (GetRadar <> nil) then
    ScannerFactor := RemapClamped(GetScannerPower - DefenseDamageFactorToPercent(GetGeneratedDefenseDamageFactor(Galaxy.TechLevel)) + 1, -5, 10, 0.1, 2)
  else ScannerFactor := 0;
  Result := BaseDamage * GetWeaponArtefactDamageFactor(Weapon);
  if damage_flag_life_steal in Flags then Result := Result * 1.5;
  if damage_flag_shock in Flags then Result := Result * (1.15 + CountWeaponsByDamageFlags(ShockFlags) * 0.07 - ShortInt(PreferredCareer = career_warrior) * 0.05);
  if damage_flag_acid in Flags then Result := Result * (1.25 - ShortInt(PreferredCareer = career_warrior) * 0.05);
  if damage_flag_magnetic in Flags then Result := Result * (1.25 - ShortInt(PreferredCareer = career_warrior) * 0.05);
  if (PreferredCareer = career_trader) and (damage_flag_equipment_wear in Flags) then Result := Result * 1.05;
  StatusFactor := 1;
  if damage_flag_scanner_bonus in Flags then StatusFactor := StatusFactor * (1 + ScannerFactor * 0.1);
  if damage_flag_bonus_to_damaged_hull in Flags then StatusFactor := StatusFactor * (1 + ScannerFactor * 0.1);
  if damage_flag_engine_wear in Flags then Result := Result * (1 + ScannerFactor * (0.1 + ShortInt(PreferredCareer = career_trader) * 0.1));
  StatusFactor := StatusFactor - 1;
  if IncludeAdditiveBonuses then
  begin
    if (PreferredCareer = career_pirate) and (CountActiveArtefacts(artefact_decelerate) > 0) and (damage_flag_splinter in Flags) then
      Result := Result + (2 + 2 * Ord(CanBoostArtefact(artefact_decelerate, Weapon, False))) * CountActiveArtefacts(artefact_decelerate);
    if (PreferredCareer = career_pirate) and (damage_flag_engine_slow in Flags) then Result := Result + 2;
    if (PreferredCareer = career_trader) and (damage_flag_equipment_wear in Flags) then Result := Result + 1;
    Result := Result + Integer(CountWeaponsByDamageFlags(AcidFlags)) * Weapon.GetShotCount;
    if damage_flag_acid in Flags then
    begin
      ShotTotal := 1;
      for I := 1 to CountEquippedWeapons do Inc(ShotTotal, Weapons[I].GetShotCount);
      Result := Result + ShotTotal * 3;
    end;
    if damage_flag_extra_loot in Flags then Result := Result + ScannerFactor * (5 + 5 * Ord(PreferredCareer = career_pirate));
    if damage_flag_force_cargo_drop in Flags then Result := Result + ScannerFactor * (5 + 5 * Ord(PreferredCareer = career_pirate));
    if damage_flag_engine_wear in Flags then Result := Result + ScannerFactor * (1 + Ord(PreferredCareer = career_trader));
    if damage_flag_weapon_block in Flags then Result := Result + ScannerFactor * (5 + 5 * Ord(PreferredCareer = career_trader));
    if damage_flag_droid_block in Flags then Result := Result + ScannerFactor * 5;
  end;
  SpeedFactor := Max(100, SmoothedEnemySpeed) * GetHull.Weight / (HullBaseSize * Max(100, SmoothedSpeed * EquipmentSizeFactors[1]));
  case PreferredCareer of
    career_warrior:
      case Weapon.GetWeaponInfo.ShotType of
        shot_rocket: Result := Result * 0.8 * Weapon.GetShotCount * (1 + StatusFactor);
        shot_missile: Result := Result * (0.8 + Weapon.GetWeaponInfo.SecondaryDamageRadius * 0.5 * 0.01 + StatusFactor) * Weapon.GetShotCount;
        shot_torpedo: Result := Result * (1 + Weapon.GetWeaponInfo.SecondaryDamageRadius * 0.5 * 0.01 + StatusFactor);
        shot_chain: Result := Result * (1.1 + (Weapon.GetShotCount - 1) * 0.2) * (1 + StatusFactor);
        shot_splash: Result := Result * (1 + Weapon.GetWeaponInfo.SecondaryDamageRadius * 1.0 * 0.01 * SpeedFactor + StatusFactor);
        shot_explode_on_kill: Result := Result * (1 + Weapon.GetWeaponInfo.SecondaryDamageRadius * 0.1 * 0.01 * SpeedFactor + StatusFactor);
        shot_area_damage: Result := Result * (1 + Weapon.Range * 1.3 * 0.01 * SpeedFactor + StatusFactor);
      else Result := Result * (1 + StatusFactor);
      end;
    career_pirate:
      case Weapon.GetWeaponInfo.ShotType of
        shot_rocket: Result := Result * 0.6 * Weapon.GetShotCount * (1 + StatusFactor);
        shot_missile: Result := Result * (0.6 + Weapon.GetWeaponInfo.SecondaryDamageRadius * 0.1 * 0.01 + StatusFactor) * Weapon.GetShotCount;
        shot_torpedo: Result := Result * (1 + Weapon.GetWeaponInfo.SecondaryDamageRadius * 0.1 * 0.01 + StatusFactor);
        shot_chain: Result := Result * (1.1 + (Weapon.GetShotCount - 1) * 0.2) * (1 + StatusFactor);
        shot_splash: Result := Result * (1 + Weapon.GetWeaponInfo.SecondaryDamageRadius * 0.2 * 0.01 * SpeedFactor + StatusFactor);
        shot_area_damage: Result := Result * (1 + Weapon.Range * 0.16 * 0.01 * SpeedFactor + StatusFactor);
      else Result := Result * (1 + StatusFactor);
      end;
    career_trader:
      case Weapon.GetWeaponInfo.ShotType of
        shot_rocket: Result := Result * 1.2 * Weapon.GetShotCount * (1 + StatusFactor);
        shot_missile: Result := Result * (1.2 + Weapon.GetWeaponInfo.SecondaryDamageRadius * 0.2 * 0.01 + StatusFactor) * Weapon.GetShotCount;
        shot_torpedo: Result := Result * (1 + Weapon.GetWeaponInfo.SecondaryDamageRadius * 0.2 * 0.01 + StatusFactor);
        shot_chain: Result := Result * (1.1 + (Weapon.GetShotCount - 1) * 0.2) * (1 + StatusFactor);
        shot_splash: Result := Result * (1 + Weapon.GetWeaponInfo.SecondaryDamageRadius * 0.1 * 0.01 * SpeedFactor + StatusFactor);
        shot_area_damage: Result := Result * (1 + Weapon.Range * 0.16 * 0.01 * SpeedFactor + StatusFactor);
      else Result := Result * (1 + StatusFactor);
      end;
  end;
  Result := Result * Weapon.GetAttackCount;
  Result := Result * 0.01 * (100 + SeededRandomIntRange(-20, 20, Seed + Weapon.GetWeaponInfo.TypeHash));
end;
{ @end $70E0D4 }

{ @routine $70EB34 TRanger_AcceptPickupItem }
function TRanger.AcceptPickupItem(Item: TItem): Boolean;
begin
  Result := True;
end;
{ @end $70EB34 }

{ @routine $70EB38 TRanger_AcceptPickupDistance }
function TRanger.AcceptPickupDistance(Item: TItem; Distance: Double): Boolean;
begin
  if Speed < 1 then
  begin
    Result := False;
    Exit;
  end;
  if Item.ItemType = item_nodes then
    Result := (Item.Weight >= 30) or (Distance / Speed <= 3.0)
  else Result := (Speed * 1.2 >= Distance) or (Item.Cost >= RemapClamped(Distance / Speed, 1.0, 10.0, 0.01, 0.05) * Wealth);
end;
{ @end $70EB38 }

{ @routine $70EBF8 TRanger_RefreshCurrentStanding }
procedure TRanger.RefreshCurrentStanding;
var
  Owner: TOwnerId;
  StandingMode: TStandingOverride;
begin
  StandingMode := GetScriptStandingOverrideMode;
  if StandingMode = override_custom_faction then
  begin
    CurrentStanding := standing_custom;
    Exit;
  end;
  if StandingMode = override_fixed then Exit;
  if (GetPlayer <> nil) and (GetPlayer = PartnerShip) then Owner := GetPlayer.OwnerId
  else Owner := OwnerId;
  if IsInPrison then CurrentStanding := standing_neutral
  else if (Owner <> owner_pirate) or (Galaxy.PirateWinType = 3) then
  begin
    if (CurrentSystemKills.Pirate > 0) or (CurrentStar.ControlFaction = faction_coalition) then CurrentStanding := standing_coalition_active
    else CurrentStanding := standing_coalition_passive;
  end
  else if (CurrentSystemKills.Normal > 0) or (CurrentStar.ControlFaction = faction_pirates) then CurrentStanding := standing_pirate_active
  else CurrentStanding := standing_pirate_passive;
end;
{ @end $70EBF8 }

{ @routine $70ECB4 TRanger_ProcessQuestTimersAndOutcomes }
procedure TRanger.ProcessQuestTimersAndOutcomes;
var
  I: Integer;
  Quest: PQuest;
  Text: WideString;
begin
  for I := Quests.Count - 1 downto 0 do
  begin
    Quest := PQuest(Quests[I]);
    if Galaxy.CurrentTurn >= Quest.DeadlineTurn then
    begin
      if (Quest.QuestType in [quest_kind_deliver_letter, quest_kind_destroy_ship, quest_kind_text_adventure]) and not Quest.Successful then
      begin
        if (Quest.QuestType = quest_kind_text_adventure) and (CurrentScreenId = screen_text_quest) and
          (Quest.ObjectiveTarget is TPlanet) and (GetPlayer.CurrentPlanet = (Quest.ObjectiveTarget as TPlanet)) then Continue;
        PublishQuestStatus(Quest, -1);
        if (Quest.Planet.OwnerId = owner_pirate) and (MainPiratePlanet <> nil) and (MainPiratePlanet.GetRelationLevelToShip(Self) > relation_level_bad) then
        begin
          if MainPiratePlanet.GetRelationLevelToShip(Self) = relation_level_normal then MainPiratePlanet.SetRelationLevelToRanger(Self, relation_level_bad);
          if MainPiratePlanet.GetRelationLevelToShip(Self) = relation_level_good then MainPiratePlanet.SetRelationLevelToRanger(Self, relation_level_normal);
          if MainPiratePlanet.GetRelationLevelToShip(Self) >= relation_level_excellent then MainPiratePlanet.SetRelationLevelToRanger(Self, relation_level_good);
        end;
        if Quest.Planet.GetRelationLevelToShip(Self) > relation_level_bad then Quest.Planet.SetRelationLevelToRanger(Self, relation_level_bad);
        Text := PickLocalizedTextVariant('GalaxyNews.Quest.Failure.Time', Seed * Cardinal(Galaxy.CurrentTurn div 10));
        ReplaceTextToken(Text, '<Quest>', Quest.Description, TextHighlightColorTag);
        ReplaceTextToken(Text, '<Planet>', Quest.Planet.Name, TextHighlightColorTag);
        ReplaceTextToken(Text, '<Star>', Quest.Planet.CurrentStar.Name, TextHighlightColorTag);
        ReplaceTextToken(Text, '<Relation>', Quest.Planet.GetRelationLevelTextToShip(Self), TextHighlightColorTag);
        if Quest.QuestType = quest_kind_deliver_letter then TryAddAchievementProgress('POSTMAN', 1);
        AddOrUpdatePlayerBubble(message_galaxy_news, Galaxy.CurrentTurn, Text, '');
        CheckQuestFailureAward(Quest, [quest_kind_deliver_letter, quest_kind_destroy_ship, quest_kind_text_adventure]);
        ArchiveQuest(I);
      end
      else if (Quest.QuestType in [quest_kind_defend_system, quest_kind_protect_ship]) and not Quest.Successful then
      begin
        case Quest.QuestType of
        quest_kind_defend_system:
        begin
          if Quest.Planet <> nil then
          begin
            Text := PickLocalizedTextVariant('GalaxyNews.Quest.Successful.DefSystem', Galaxy.GenerationSeed * Cardinal(Galaxy.CurrentTurn div 10));
            ReplaceTextToken(Text, '<Star>', Quest.Planet.CurrentStar.Name, TextHighlightColorTag);
          end
          else
          begin
            Text := PickLocalizedTextVariant('GalaxyNews.Quest.Successful.DefSystemRuins', Galaxy.GenerationSeed * Cardinal(Galaxy.CurrentTurn div 10));
            ReplaceTextToken(Text, '<Star>', (Quest.ObjectiveTarget as TStar).Name, TextHighlightColorTag);
          end;
        end;
        quest_kind_protect_ship:
        begin
          if Quest.Planet <> nil then Text := PickLocalizedTextVariant('GalaxyNews.Quest.Successful.DefShip', Galaxy.GenerationSeed * Cardinal(Galaxy.CurrentTurn div 10))
          else Text := PickLocalizedTextVariant('GalaxyNews.Quest.Successful.DefShipRuins', Galaxy.GenerationSeed * Cardinal(Galaxy.CurrentTurn div 10));
          ReplaceTextToken(Text, '<Ship>', (Quest.ObjectiveTarget as TShip).GetName, TextHighlightColorTag);
        end;
        end;
        ReplaceTextToken(Text, '<Player>', GetPlayer.Name, TextHighlightColorTag);
        { Native code still dereferences Planet after the nil-planet text branches. }
        ReplaceTextToken(Text, '<Planet>', Quest.Planet.Name, TextHighlightColorTag);
        AddOrUpdatePlayerBubble(message_galaxy_news, Galaxy.CurrentTurn, Text, '');
        Quest.Successful := True;
        PublishQuestStatus(Quest, 0);
      end
      else PublishQuestStatus(Quest, 0);
    end
    else PublishQuestStatus(Quest, 0);
  end;
end;
{ @end $70ECB4 }

{ @routine $70F348 TRanger_CountFailedQuests }
function TRanger.CountFailedQuests(OwnerId: TOwnerId; QuestTypes: TQuestTypes): Integer;
var
  I: Integer;
  Quest: PPlayerOldQuest;
begin
  Result := 0;
  for I := 0 to PlayerOldQuests.Count - 1 do
  begin
    Quest := PPlayerOldQuest(PlayerOldQuests[I]);
    if Quest.Successful or Quest.Declined or (Quest.Planet.OwnerId <> OwnerId) or not (Quest.QuestType in QuestTypes) then Continue;
    Inc(Result);
  end;
end;
{ @end $70F348 }

{ @routine $70F56C TRanger_CheckQuestFailureAward }
procedure TRanger.CheckQuestFailureAward(Quest: PQuest; QuestTypes: TQuestTypes);
var
  FailureCount: Integer;

  // @nested $70F3A4 GrantQuestFailureMilestoneAward
  procedure GrantQuestFailureMilestoneAward(InitialThreshold, Multiplier, FailureCount: Integer; OwnerId: TOwnerId); // @addr 0x0070F3A4 @calls "0x0070F5C4" @ida "void __usercall $name(int InitialThreshold@<eax>, int Multiplier@<edx>, int FailureCount@<ecx>, unsigned __int8 OwnerId@<^0>, void *ParentFrame@<^4>);" @stackpop 0x4 @note "Caller-popped static link; ranger -4. Awards only at an exact geometric milestone, checking at most ten thresholds."
  var
    I, Threshold, Award: Integer;
    Text: WideString;
  begin
    Threshold := InitialThreshold;
    for I := 1 to 10 do
    begin
      if FailureCount < Threshold then Exit;
      if FailureCount = Threshold then
      begin
        Award := SelectAward(OwnerId, [award_cowardice], [ship_dominator..station_custom]);
        if Award <> AwardNotFound then
        begin
          AddAward(Award);
          if GetPlayer = Self then
          begin
            Text := PickLocalizedTextVariant('GalaxyNews.BadReward.FailQuest', Seed + Cardinal(Galaxy.CurrentTurn div 10));
            ReplaceTextToken(Text, '<Reward>', GetAwardInfo(Award).Name, TextHighlightColorTag);
            AddOrUpdatePlayerBubble(message_galaxy_news, Galaxy.CurrentTurn, Text, '');
          end;
        end;
        Exit;
      end;
      Threshold := Min(Threshold * Multiplier, 10000000);
    end;
  end;

begin
  if (Galaxy.CoalitionDefeatedTurn = 0) then
    if (Quest.Planet <> nil) then
  begin
    FailureCount := CountFailedQuests(Quest.Planet.OwnerId, QuestTypes) + 1;
    if FailureCount > 0 then GrantQuestFailureMilestoneAward(3, 2, FailureCount, RaceToOwner(Quest.Planet.RaceId));
  end;
end;
{ @end $70F56C }

{ @routine $70F5D0 TRanger_TryTurnInQuests }
procedure TRanger.TryTurnInQuests;
var
  Text: WideString;
begin
  TryTurnInAnyQuest(Text);
end;
{ @end $70F5D0 }

{ @routine $70F60C TRanger_ArchiveQuest }
procedure TRanger.ArchiveQuest(Index: Integer);
var
  OldQuest: PPlayerOldQuest;
  Quest: PQuest;
begin
  Quest := PQuest(Quests[Index]);
  if GetPlayer = Self then
  begin
    New(OldQuest);
    OldQuest.QuestType := Quest.QuestType;
    OldQuest.QuestNumber := Quest.QuestNumber;
    OldQuest.Planet := Quest.Planet;
    OldQuest.Description := Quest.Description;
    OldQuest.Successful := Quest.Successful;
    OldQuest.Declined := False;
    PlayerOldQuests.Add(OldQuest);
  end;
  Quests.Delete(Index);
  Dispose(Quest);
  RefreshPlayerQuestTargets;
end;
{ @end $70F60C }

{ @routine $70F69C TRanger_TryTurnInAnyQuest }
function TRanger.TryTurnInAnyQuest(var ResponseText: WideString): Boolean;
var
  I: Integer;
begin
  Result := False;
  ResponseText := '';
  for I := 0 to Quests.Count - 1 do
    if TryTurnInQuest(I, ResponseText) then
    begin
      Result := True;
      Exit;
    end;
end;
{ @end $70F69C }

{ @routine $70FF68 TRanger_TryTurnInQuest }
function TRanger.TryTurnInQuest(Index: Integer; var ResponseText: WideString): Boolean;
const RewardPrograms = [program_shipwreck..program_disconnection];
var
  Quest: PQuest;
  GenerationSeed, Experience: Integer;
  Event: TGalaxyEvent;
  MinimumPriority, RewardKind, Quantity, ModuleIndex: Integer;
  Award: Byte;
  AwardWeight, ProgramWeight, ArtefactWeight, ModuleWeight: Single;
  RewardItem: TItem;
  RewardText: WideString;
  ProgramIndex: TProgramIndex;
  ModuleItem: TMicroModule;
  Factions: WideString;
  // @nested $70F6E4 ConsumeQuestDeliveryItem
  function ConsumeQuestDeliveryItem: Boolean; // @addr 0x0070F6E4 @ida "bool __cdecl $name(void *ParentFrame);" @note "Caller-popped static link; ranger -4, quest -8. Removes/frees matching delivery cargo; true also when this planet quest requires no item."
  var I: Integer; Item: TItem;
  begin
    for I := 1 to Inventory.Count - 1 do begin
      Item := Inventory[I];
      if Item.ItemType = item_misc then begin
        if ((Quest.QuestType = quest_kind_deliver_letter) and
          (LocalizedColorText('Quest.SendLetter.' + IntToStr(Quest.QuestNumber) + '.SysName') = (Item as TUselessItem).ConfigBlockName)) or
          ((Quest.QuestType = quest_kind_text_adventure) and
          (LocalizedColorText('PlanetQuest.ItemForPlanetQuest.' + IntToStr(Quest.QuestNumber)) = (Item as TUselessItem).ConfigBlockName)) then begin
          Inventory.Delete(I);
          Item.Free;
          RefreshDerivedStats(True);
          Result := True;
          Exit;
        end;
      end;
    end;
    if (Quest.QuestType = quest_kind_text_adventure) and
      ((LookupLocalizedTextByKey('PlanetQuest.ItemForPlanetQuest.' + IntToStr(Quest.QuestNumber)) = 'None') or
       (LookupLocalizedTextByKey('PlanetQuest.ItemForPlanetQuest.' + IntToStr(Quest.QuestNumber)) = '')) then Result := True else Result := False;
  end;
  // @nested $70F9D0 FinalizeSuccessfulQuestTurnIn
  procedure FinalizeSuccessfulQuestTurnIn; // @addr 0x0070F9D0 @ida "void __cdecl $name(void *ParentFrame);" @note "Caller-popped static link; ranger -4, quest -8, seed input -12, experience -16, response output -20, event -24, quest index -28. Grants experience, archives the quest and updates relations."
  begin
    Experience := RoundAndTruncateToTens(SeededRandomFloatRange((GenerationSeed + Galaxy.CurrentTurn) div 100 + 123, 0.7, 1.5) *
      (Galaxy.ScaleIntByTechLevel(QuestExperience[Quest.QuestType], 2 * QuestExperience[Quest.QuestType]) /
        GalaxyDifficultyTuning[Galaxy.DifficultyLevels[7]].QuestTimeAndExperienceFactor));
    GainExperience(Experience, experience_unscaled);
    if GetPlayer = Self then begin
      ResponseText := ResponseText + #13#10 + ' ' + #13#10 + WrapTextInColor(LocalizedColorText('PlanetCongratulations.Quest.AddPoints'), DarkGreenColorTag);
      ReplaceTextToken(ResponseText, '<Points>', IntToStr(Experience), '');
    end else ResponseText := '';
    if GetPlayer = Self then begin
      Event := AddGalaxyEvent('PlayerFinishesQuest');
      Event.AddData(Ord(Quest.QuestType));
      Event.AddData(Quest.QuestNumber);
      Event.AddData(Quest.RewardMoney);
      Event.AddData(Experience);
    end;
    if (GetPlayer = Self) and (CurrentPlanet <> nil) then begin
      ReplaceTextToken(ResponseText, '<Star>', CurrentPlanet.CurrentStar.Name, TextHighlightColorTag);
      ReplaceTextToken(ResponseText, '<Planet>', CurrentPlanet.Name, TextHighlightColorTag);
    end;
    PublishQuestStatus(Quest, 1);
    if GetPlayer = Self then begin
      ReplaceTextToken(ResponseText, '<Ranger>', Name, TextHighlightColorTag);
      ReplaceTextToken(ResponseText, '<Money>', IntToStr(Quest.RewardMoney), TextHighlightColorTag);
    end;
    if Quest.QuestType = quest_kind_defend_system then TryAddAchievementProgress('GUARD', 1);
    if Quest.QuestType = quest_kind_deliver_letter then TryAddAchievementProgress('DELIVERY', 1);
    ArchiveQuest(Index);
    RefreshPlayerQuestTargets;
  if CurrentPlanet <> nil then CurrentPlanet.ChangeRelationToRanger(Self, Max(0, 70 - CurrentPlanet.RelationToShip(Self)));
  if (CurrentPlanet.OwnerId = owner_pirate) and (MainPiratePlanet <> nil) then begin
    if MainPiratePlanet.GetRelationLevelToShip(Self) = relation_level_hostile then MainPiratePlanet.SetRelationLevelToRanger(Self, relation_level_bad);
    if MainPiratePlanet.GetRelationLevelToShip(Self) = relation_level_bad then MainPiratePlanet.SetRelationLevelToRanger(Self, relation_level_normal);
    if MainPiratePlanet.GetRelationLevelToShip(Self) = relation_level_normal then MainPiratePlanet.SetRelationLevelToRanger(Self, relation_level_good);
    if MainPiratePlanet.GetRelationLevelToShip(Self) = relation_level_good then MainPiratePlanet.SetRelationLevelToRanger(Self, relation_level_excellent);
    // Native calls the ranger's own virtual method here, after upgrading the planet relation.
    if MainPiratePlanet.GetRelationLevelToShip(Self) >= relation_level_excellent then
      ChangeRelationToRanger(Self, Max(0, 100 - MainPiratePlanet.RelationToShip(Self)));
  end;
    TryAddAchievementProgress('AGENT', 1);
  end;
begin
  GenerationSeed := 0;
  if CurrentPlanet <> nil then GenerationSeed := CurrentPlanet.GenerationSeed;
  if DockedTo <> nil then GenerationSeed := DockedTo.Seed;
  Result := False;
  Quest := Quests[Index];
  case Quest.QuestType of
    quest_kind_deliver_letter:
      if ((Quest.ObjectiveTarget as TPlanet) = CurrentPlanet) and ConsumeQuestDeliveryItem then begin
        Result := True;
        Quest.Successful := True;
        SetMoney(Money + Quest.RewardMoney);
        ResponseText := Quest.CompletionText;
        Factions := LookupLocalizedTextByKey('Quest.SendLetter.' + IntToStr(Quest.QuestNumber) + '.ToRace');
        if (CurrentPlanet.OwnerId = owner_pirate) and (Pos('OnlyNonPirate', Factions) > 0) then begin
          ResponseText := LookupLocalizedTextByKey('Quest.GenericCongratPirate');
          ReplaceTextToken(ResponseText, '<Player>', Name, TextHighlightColorTag);
          ReplaceTextToken(ResponseText, '<Money>', IntToStr(Quest.RewardMoney), TextHighlightColorTag);
        end;
        if (CurrentPlanet.OwnerId <> owner_pirate) and (Pos('OnlyPirate', Factions) > 0) then begin
          ResponseText := LookupLocalizedTextByKey('Quest.GenericCongratCoal');
          ReplaceTextToken(ResponseText, '<Player>', Name, TextHighlightColorTag);
          ReplaceTextToken(ResponseText, '<Money>', IntToStr(Quest.RewardMoney), TextHighlightColorTag);
        end;
        RewardText := LookupLocalizedTextOrEmpty('Quest.SendLetter.' + IntToStr(Quest.QuestNumber) + '.GovernmentAward');
      end;
    quest_kind_destroy_ship:
      if (Quest.Planet <> nil) and (Quest.Planet = CurrentPlanet) and Quest.Successful then begin
        Result := True;
        SetMoney(Money + Quest.RewardMoney);
        ResponseText := Quest.CompletionText;
        Factions := LookupLocalizedTextByKey('Quest.KillShip.' + IntToStr(Quest.QuestNumber) + '.PlanetRace');
        if (CurrentPlanet.OwnerId = owner_pirate) and (Pos('OnlyNonPirate', Factions) > 0) then begin
          ResponseText := LookupLocalizedTextByKey('Quest.GenericCongratPirate');
          ReplaceTextToken(ResponseText, '<Player>', Name, TextHighlightColorTag);
          ReplaceTextToken(ResponseText, '<Money>', IntToStr(Quest.RewardMoney), TextHighlightColorTag);
        end;
        if (CurrentPlanet.OwnerId <> owner_pirate) and (Pos('OnlyPirate', Factions) > 0) then begin
          ResponseText := LookupLocalizedTextByKey('Quest.GenericCongratCoal');
          ReplaceTextToken(ResponseText, '<Player>', Name, TextHighlightColorTag);
          ReplaceTextToken(ResponseText, '<Money>', IntToStr(Quest.RewardMoney), TextHighlightColorTag);
        end;
        RewardText := LookupLocalizedTextOrEmpty('Quest.KillShip.' + IntToStr(Quest.QuestNumber) + '.GovernmentAward');
      end;
    quest_kind_text_adventure:
      if (Quest.Planet = CurrentPlanet) and (Quest.Successful or ConsumeQuestDeliveryItem) then begin
        Result := True;
        Quest.Successful := True;
        SetMoney(Money + Quest.RewardMoney);
        ResponseText := Quest.CompletionText;
        RewardText := 'Reward,Programms,Artefact';
      end;
    quest_kind_defend_system:
      if (Quest.Planet <> nil) and (Quest.Planet = CurrentPlanet) and Quest.Successful then begin
        Result := True;
        SetMoney(Money + Quest.RewardMoney);
        ResponseText := Quest.CompletionText;
        Factions := LookupLocalizedTextByKey('Quest.DefSystem.' + IntToStr(Quest.QuestNumber) + '.PlanetRace');
        if (CurrentPlanet.OwnerId = owner_pirate) and (Pos('OnlyNonPirate', Factions) > 0) then begin
          ResponseText := LookupLocalizedTextByKey('Quest.GenericCongratPirate');
          ReplaceTextToken(ResponseText, '<Player>', Name, TextHighlightColorTag);
          ReplaceTextToken(ResponseText, '<Money>', IntToStr(Quest.RewardMoney), TextHighlightColorTag);
        end;
        if (CurrentPlanet.OwnerId <> owner_pirate) and (Pos('OnlyPirate', Factions) > 0) then begin
          ResponseText := LookupLocalizedTextByKey('Quest.GenericCongratCoal');
          ReplaceTextToken(ResponseText, '<Player>', Name, TextHighlightColorTag);
          ReplaceTextToken(ResponseText, '<Money>', IntToStr(Quest.RewardMoney), TextHighlightColorTag);
        end;
        RewardText := LookupLocalizedTextOrEmpty('Quest.DefSystem.' + IntToStr(Quest.QuestNumber) + '.GovernmentAward');
      end;
    quest_kind_protect_ship:
      if (Quest.Planet <> nil) and (Quest.Planet = CurrentPlanet) and Quest.Successful then begin
        Result := True;
        SetMoney(Money + Quest.RewardMoney);
        if Quest.ObjectiveTarget = nil then ResponseText := Quest.SpecialCompletionText else ResponseText := Quest.CompletionText;
        Factions := LookupLocalizedTextByKey('Quest.DefShip.' + IntToStr(Quest.QuestNumber) + '.PlanetRace');
        if (CurrentPlanet.OwnerId = owner_pirate) and (Pos('OnlyNonPirate', Factions) > 0) then begin
          ResponseText := LookupLocalizedTextByKey('Quest.GenericCongratPirate');
          ReplaceTextToken(ResponseText, '<Player>', Name, TextHighlightColorTag);
          ReplaceTextToken(ResponseText, '<Money>', IntToStr(Quest.RewardMoney), TextHighlightColorTag);
        end;
        if (CurrentPlanet.OwnerId <> owner_pirate) and (Pos('OnlyPirate', Factions) > 0) then begin
          ResponseText := LookupLocalizedTextByKey('Quest.GenericCongratCoal');
          ReplaceTextToken(ResponseText, '<Player>', Name, TextHighlightColorTag);
          ReplaceTextToken(ResponseText, '<Money>', IntToStr(Quest.RewardMoney), TextHighlightColorTag);
        end;
        RewardText := LookupLocalizedTextOrEmpty('Quest.DefShip.' + IntToStr(Quest.QuestNumber) + '.GovernmentAward');
      end;
  end;
  if not Result then Exit;
  if SeededRandomUnitFloat((GenerationSeed + Galaxy.CurrentTurn) div 51 + 1767) < RemapClamped(Galaxy.TechLevel, 3, 8, 0.1, 0.5) then begin
    FinalizeSuccessfulQuestTurnIn;
    Exit;
  end;
  AwardWeight := FindTextPosW('Reward', RewardText);
  ProgramWeight := FindTextPosW('Programms', RewardText);
  ArtefactWeight := FindTextPosW('Artefact', RewardText);
  ModuleWeight := FindTextPosW('Nod', RewardText);
  if AwardWeight > 0 then
    if AwardIds = nil then AwardWeight := 80
    else AwardWeight := RemapClamped(AwardIds.Count, 0, 15, 80, 10);
  if HasProgram(program_intercom) and (ProgramWeight > 0) then ProgramWeight := RemapClamped(CountProgramsInFilter(RewardPrograms), 0, 10, 80, 10)
  else ProgramWeight := 0;
  if ArtefactWeight > 0 then ArtefactWeight := RemapClamped(Artefacts.Count, 1, 5, 80, 10);
  if ModuleWeight > 0 then ModuleWeight := RandomIntRange(10, 90);
  if (AwardWeight = 0) and (ProgramWeight = 0) and (ArtefactWeight = 0) and (ModuleWeight = 0) then begin
    FinalizeSuccessfulQuestTurnIn;
    Exit;
  end;
  if AwardWeight > 0 then AwardWeight := AwardWeight * SeededRandomIntRange(5, 25, GenerationSeed + Galaxy.CurrentTurn div 33 + 667);
  if ProgramWeight > 0 then ProgramWeight := ProgramWeight * SeededRandomIntRange(5, 25, GenerationSeed + Galaxy.CurrentTurn div 41 + 767);
  if ArtefactWeight > 0 then ArtefactWeight := ArtefactWeight * SeededRandomIntRange(5, 25, GenerationSeed + Galaxy.CurrentTurn div 57 + 967);
  if ModuleWeight > 0 then ModuleWeight := ModuleWeight * SeededRandomIntRange(5, 25, GenerationSeed + Galaxy.CurrentTurn div 77 + 1967);
  if (AwardWeight > 0) and (AwardWeight >= Max(ModuleWeight, Max(ProgramWeight, ArtefactWeight))) then RewardKind := 1
  else if (ProgramWeight > 0) and (ProgramWeight >= Max(ModuleWeight, Max(AwardWeight, ArtefactWeight))) then RewardKind := 2
  else if (ArtefactWeight > 0) and (ArtefactWeight >= Max(ModuleWeight, Max(AwardWeight, ProgramWeight))) then RewardKind := 3
  else if (ModuleWeight > 0) and (ModuleWeight >= Max(ArtefactWeight, Max(AwardWeight, ProgramWeight))) then RewardKind := 4
  else begin
    FinalizeSuccessfulQuestTurnIn;
    Exit;
  end;
  case RewardKind of
    1: begin
      if CurrentPlanet <> nil then Award := SelectAward(RaceToOwner(CurrentPlanet.RaceId), [award_accomplishment, award_secret_mission], [ship_dominator..station_custom])
      else Award := SelectAward(DockedTo.OwnerId, [award_accomplishment, award_secret_mission], [ship_dominator..station_custom]);
      if Award <> AwardNotFound then begin
        AddAward(Award);
        if GetPlayer = Self then begin
          ResponseText := ResponseText + #13#10 + LocalizedColorText('PlanetCongratulations.Quest.AddReward');
          ReplaceTextToken(ResponseText, '<Reward>', GetAwardInfo(Award).Name, TextHighlightColorTag);
        end else ResponseText := '';
      end;
    end;
    2: begin
      ProgramIndex := SelectRandomProgramIdFromFilter(RewardPrograms);
      Quantity := SeededRandomIntRange(1,
        Round(RemapClamped(CountProgramsInFilter(RewardPrograms), 2, 10, GalaxyDifficultyTuning[Galaxy.DifficultyLevels[7]].MaximumQuestProgramRewardCount, 1)),
        Integer(ProgramIndex) + CurrentStar.GenerationSeed * (Galaxy.CurrentTurn div 25));
      Inc(ProgramCounts[ProgramIndex], Quantity);
      if GetPlayer = Self then begin
        ResponseText := ResponseText + #13#10 + LocalizedColorText('PlanetCongratulations.Quest.AddProgramms');
        ReplaceTextToken(ResponseText, '<Programm>', GetProgramName(ProgramIndex), TextHighlightColorTag);
        ReplaceTextToken(ResponseText, '<Count>', IntToStr(Quantity), TextHighlightColorTag);
      end else ResponseText := '';
    end;
    3: begin
      if CurrentPlanet <> nil then RewardItem := CreateRandomLootItem(loot_reward, CurrentPlanet.OwnerId, (Integer(CurrentPlanet.GenerationSeed) + Galaxy.CurrentTurn) div 50 + 172334671)
      else RewardItem := CreateRandomLootItem(loot_reward, DockedTo.OwnerId, (Integer(DockedTo.Seed) + Galaxy.CurrentTurn) div 50 + 172334671);
      if RewardItem is TArtefactTranclucator then TTranclucator(TArtefactTranclucator(RewardItem).Ship).OwnerShip := Self;
      if RewardItem is TArtefact then Artefacts.Add(RewardItem) else Inventory.Add(RewardItem);
      if GetPlayer = Self then begin
        GetPlayer.ScriptItemsAct(event_government_item_reward, RewardItem, nil, 0);
        ResponseText := ResponseText + #13#10 + LocalizedColorText('PlanetCongratulations.Quest.AddArtefact') + #13#10 + RewardItem.GetDescriptionText;
        ReplaceTextToken(ResponseText, '<Artefact>', RewardItem.GetDisplayName, TextHighlightColorTag);
      end else ResponseText := '';
    end;
    4: begin
      Experience := 0;
      repeat
        MinimumPriority := Round(RemapClamped(Galaxy.TechLevel, 3, 8, 70, 20));
        if CurrentPlanet <> nil then ModuleIndex := Galaxy.SelectMicroModule(MinimumPriority, Min(MinimumPriority + 30, 100), Galaxy.CurrentTurn div 77 + 17 * Experience + CurrentPlanet.Id, CurrentPlanet)
        else ModuleIndex := Galaxy.SelectMicroModule(MinimumPriority, Min(MinimumPriority + 30, 100), Galaxy.CurrentTurn div 77 + 17 * Experience + DockedTo.Id, DockedTo);
        Inc(Experience);
        if Experience > 50 then Break;
      until GetPlayer.NeedsMicroModule(ModuleIndex + 1);
      ModuleItem := TMicroModule.Create;
      ModuleItem.Init(ModuleIndex);
      if GetPlayer = Self then begin
        GetPlayer.ScriptItemsAct(event_government_item_reward, ModuleItem, nil, 0);
        Event := AddGalaxyEvent('PlayerReceivesMMAsReward');
        Event.AddData(ModuleItem.Id);
        Event.AddData(ModuleItem.MicroModuleIndex - 1);
      end;
      Inventory.Add(ModuleItem);
      if GetPlayer = Self then begin
        if CurrentPlanet.OwnerId = owner_pirate then
          ResponseText := ResponseText + #13#10 + LocalizedColorText('PlanetCongratulations.Quest.AddNodPirate') + #13#10 + ModuleItem.GetInfoText(TextHighlightColorTag, nil)
        else ResponseText := ResponseText + #13#10 + LocalizedColorText('PlanetCongratulations.Quest.AddNod') + #13#10 + ModuleItem.GetInfoText(TextHighlightColorTag, nil);
        ReplaceTextToken(ResponseText, '<Nod>', MicroModuleTemplates[ModuleIndex].Name, TextHighlightColorTag);
      end else ResponseText := '';
    end;
  end;
  FinalizeSuccessfulQuestTurnIn;
end;
{ @end $70FF68 }

{ @routine $711AB0 TRanger_GrantPlanetQuestReward }
function TRanger.GrantPlanetQuestReward(Difficulty: Integer; var ExperienceAwarded: Integer): WideString;
const RewardPrograms = [program_shipwreck..program_disconnection];
var
  Amount, MinimumPriority, RewardKind, Quantity, ModuleIndex: Integer;
  Award: Byte;
  AwardWeight, ProgramWeight, ArtefactWeight, ModuleWeight: Single;
  RewardItem: TItem;
  ProgramIndex: TProgramIndex;
  ModuleItem: TMicroModule;
  Event: TGalaxyEvent;
begin
  Result := '';
  AwardWeight := 1;
  ProgramWeight := 1;
  ArtefactWeight := 1;
  ModuleWeight := 1;
  if AwardWeight > 0 then
    if AwardIds = nil then AwardWeight := 80
    else AwardWeight := RemapClamped(AwardIds.Count, 0, 25, 80, 10);
  if HasProgram(program_intercom) and (ProgramWeight > 0) then ProgramWeight := RemapClamped(CountProgramsInFilter(RewardPrograms), 0, 10, 80, 10);
  if ArtefactWeight > 0 then ArtefactWeight := RemapClamped(Artefacts.Count, 0, 5, 40, 5);
  if ModuleWeight > 0 then ModuleWeight := RandomIntRange(40, 95);
  if (AwardWeight = 0) and (ProgramWeight = 0) and (ArtefactWeight = 0) and (ModuleWeight = 0) then Exit;
  if AwardWeight > 0 then AwardWeight := AwardWeight * SeededRandomIntRange(5, 25, CurrentPlanet.GenerationSeed + Galaxy.CurrentTurn div 33 + 667);
  if ProgramWeight > 0 then ProgramWeight := ProgramWeight * SeededRandomIntRange(5, 25, CurrentPlanet.GenerationSeed + Galaxy.CurrentTurn div 41 + 767);
  if ArtefactWeight > 0 then ArtefactWeight := ArtefactWeight * SeededRandomIntRange(5, 25, CurrentPlanet.GenerationSeed + Galaxy.CurrentTurn div 57 + 149671);
  if ModuleWeight > 0 then ModuleWeight := ModuleWeight * SeededRandomIntRange(5, 25, CurrentPlanet.GenerationSeed + Galaxy.CurrentTurn div 77 + 1967);
  if (AwardWeight > 0) and (AwardWeight >= Max(ModuleWeight, Max(ProgramWeight, ArtefactWeight))) then RewardKind := 1
  else if (ProgramWeight > 0) and (ProgramWeight >= Max(ModuleWeight, Max(AwardWeight, ArtefactWeight))) then RewardKind := 2
  else if (ArtefactWeight > 0) and (ArtefactWeight >= Max(ModuleWeight, Max(AwardWeight, ProgramWeight))) then RewardKind := 3
  else if (ModuleWeight > 0) and (ModuleWeight >= Max(ArtefactWeight, Max(AwardWeight, ProgramWeight))) then RewardKind := 4
  else Exit;
  case RewardKind of
    1: begin
      Award := SelectAward(RaceToOwner(CurrentPlanet.RaceId), [award_planet_battle], [ship_dominator..station_custom]);
      if Award <> AwardNotFound then begin
        AddAward(Award);
        if GetPlayer = Self then begin
          Result := Result + #13#10 + LocalizedColorText('PlanetCongratulations.Quest.AddReward');
          ReplaceTextToken(Result, '<Reward>', GetAwardInfo(Award).Name, TextHighlightColorTag);
        end else Result := '';
      end;
    end;
    2: begin
      ProgramIndex := SelectRandomProgramIdFromFilter(RewardPrograms);
      Quantity := SeededRandomIntRange(1,
        Round(RemapClamped(CountProgramsInFilter(RewardPrograms), 2, 10, GalaxyDifficultyTuning[Galaxy.DifficultyLevels[7]].MaximumQuestProgramRewardCount, 1)),
        Integer(ProgramIndex) + CurrentStar.GenerationSeed * (Galaxy.CurrentTurn div 25));
      Inc(ProgramCounts[ProgramIndex], Quantity);
      if GetPlayer = Self then begin
        Result := Result + #13#10 + LocalizedColorText('PlanetCongratulations.Quest.AddProgramms');
        ReplaceTextToken(Result, '<Programm>', GetProgramName(ProgramIndex), TextHighlightColorTag);
        ReplaceTextToken(Result, '<Count>', IntToStr(Quantity), TextHighlightColorTag);
      end else Result := '';
    end;
    3: begin
      RewardItem := CreateRandomLootItem(loot_reward, CurrentPlanet.OwnerId, (Integer(CurrentPlanet.GenerationSeed) + Galaxy.CurrentTurn) div 50 + 172334671);
      if RewardItem is TArtefactTranclucator then TTranclucator(TArtefactTranclucator(RewardItem).Ship).OwnerShip := Self;
      if RewardItem is TArtefact then Artefacts.Add(RewardItem) else Inventory.Add(RewardItem);
      if GetPlayer = Self then begin
        GetPlayer.ScriptItemsAct(event_government_item_reward, RewardItem, nil, 0);
        Result := Result + #13#10 + LocalizedColorText('PlanetCongratulations.Quest.AddArtefact') + #13#10 + RewardItem.GetDescriptionText;
        ReplaceTextToken(Result, '<Artefact>', RewardItem.GetDisplayName, TextHighlightColorTag);
      end else Result := '';
    end;
    4: begin
      Amount := 0;
      MinimumPriority := Round(RemapClamped(Galaxy.TechLevel, 3, 8, 70, 0));
      repeat
        ModuleIndex := Galaxy.SelectMicroModule(MinimumPriority, Min(MinimumPriority + 30, 100), Galaxy.CurrentTurn div 77 + 17 * Amount + CurrentPlanet.Id, CurrentPlanet);
        Inc(Amount);
        if Amount > 50 then Break;
      until GetPlayer.NeedsMicroModule(ModuleIndex + 1);
      ModuleItem := TMicroModule.Create;
      ModuleItem.Init(ModuleIndex);
      if GetPlayer = Self then begin
        GetPlayer.ScriptItemsAct(event_government_item_reward, ModuleItem, nil, 0);
        Event := AddGalaxyEvent('PlayerReceivesMMAsReward');
        Event.AddData(ModuleItem.Id);
        Event.AddData(ModuleItem.MicroModuleIndex - 1);
      end;
      Inventory.Add(ModuleItem);
      if GetPlayer = Self then begin
        if CurrentPlanet.OwnerId = owner_pirate then
          Result := Result + #13#10 + LocalizedColorText('PlanetCongratulations.Quest.AddNodPirate') + #13#10 + ModuleItem.GetInfoText(TextHighlightColorTag, nil)
        else Result := Result + #13#10 + LocalizedColorText('PlanetCongratulations.Quest.AddNod') + #13#10 + ModuleItem.GetInfoText(TextHighlightColorTag, nil);
        ReplaceTextToken(Result, '<Nod>', MicroModuleTemplates[ModuleIndex].Name, TextHighlightColorTag);
      end else Result := '';
    end;
  end;
  Amount := RoundAndTruncateToTens(SeededRandomFloatRange((Integer(CurrentPlanet.GenerationSeed) + Galaxy.CurrentTurn) div 100 + $707D5B, 0.7, 1.5) *
    (Galaxy.ScaleIntByTechLevel(QuestExperience[quest_kind_text_adventure], 2 * QuestExperience[quest_kind_text_adventure]) / GalaxyDifficultyTuning[Galaxy.DifficultyLevels[7]].QuestTimeAndExperienceFactor));
  case Difficulty of
    1: Amount := Amount * 2;
    2: Amount := Round(Amount * 0.9);
    3: Amount := Round(Amount * 0.6);
  end;
  GainExperience(Amount, experience_unscaled);
  ExperienceAwarded := Amount;
  if GetPlayer = Self then begin
    Result := Result + #13#10 + ' ' + #13#10 + WrapTextInColor(LocalizedColorText('PlanetCongratulations.Quest.AddPoints'), DarkGreenColorTag);
    ReplaceTextToken(Result, '<Points>', IntToStr(Amount), '');
  end else Result := '';
  if CurrentPlanet <> nil then CurrentPlanet.ChangeRelationToRanger(Self, Max(0, 70 - CurrentPlanet.RelationToShip(Self)));
  if (CurrentPlanet.OwnerId = owner_pirate) and (MainPiratePlanet <> nil) then begin
    if MainPiratePlanet.GetRelationLevelToShip(Self) = relation_level_hostile then MainPiratePlanet.SetRelationLevelToRanger(Self, relation_level_bad);
    if MainPiratePlanet.GetRelationLevelToShip(Self) = relation_level_bad then MainPiratePlanet.SetRelationLevelToRanger(Self, relation_level_normal);
    if MainPiratePlanet.GetRelationLevelToShip(Self) = relation_level_normal then MainPiratePlanet.SetRelationLevelToRanger(Self, relation_level_good);
    if MainPiratePlanet.GetRelationLevelToShip(Self) = relation_level_good then MainPiratePlanet.SetRelationLevelToRanger(Self, relation_level_excellent);
    // Native calls the ranger's own virtual method here, after upgrading the planet relation.
    if MainPiratePlanet.GetRelationLevelToShip(Self) >= relation_level_excellent then
      ChangeRelationToRanger(Self, Max(0, 100 - MainPiratePlanet.RelationToShip(Self)));
  end;
end;
{ @end $711AB0 }

{ @routine $712A28 TRanger_GenerateQuestOffer }
function TRanger.GenerateQuestOffer(var Quest: TQuest; var ResponseText: WideString): Boolean;
var
  I, J, K, Attempts, Interval, QuestNumber, MaximumQuest, FirstStar: Integer;
  Star: TStar;
  Planet: TPlanet;
  ExistingQuest: PQuest;
  Target, DefendedShip: TShip;
  TextQuest: TTextQuest;
  Control: TCacheControlEC;
  Buffer: TCBufEC;
  Found: Boolean;
  ShipTypes, UnusedText, FromFactions, ToFactions: WideString;
begin
  Result := False;
  ResponseText := '';
  for I := 0 to Quests.Count - 1 do begin
    ExistingQuest := Quests[I];
    if CurrentPlanet = ExistingQuest.Planet then begin
      ResponseText := PickLocalizedTextVariant('FormGov.DontQuest.YouHaveQuest', CurrentPlanet.GenerationSeed * (Galaxy.CurrentTurn div 5) + 165856);
      Exit;
    end;
  end;
  if CurrentPlanet.GetRelationLevelToShip(Self) < relation_level_good then begin
    ResponseText := PickLocalizedTextVariant('FormGov.DontQuest.Distrust', CurrentPlanet.GenerationSeed * (Galaxy.CurrentTurn div 5) + 23236);
    Exit;
  end;
  if (CurrentPlanet.CurrentStar.Battle <> 0) and (CurrentPlanet.OwnerId = owner_pirate) then begin
    ResponseText := PickLocalizedTextVariant('FormGov.DontQuest.WarInSystemPirate', CurrentPlanet.GenerationSeed * (Galaxy.CurrentTurn div 5) + 118123);
    Exit;
  end;
  if CurrentPlanet.CurrentStar.Battle <> 0 then begin
    ResponseText := PickLocalizedTextVariant('FormGov.DontQuest.WarInSystem', CurrentPlanet.GenerationSeed * (Galaxy.CurrentTurn div 5) + 118123);
    Exit;
  end;
  Interval := 10;
  if not ((FractionalQuotient(CurrentPlanet.GenerationSeed, Galaxy.CurrentTurn + 100) >= 1.5) and (ForcedPlanetQuestId < 0)) then
  begin
    if (not HasQuestOfType(quest_kind_deliver_letter) and (ForcedPlanetQuestId < 0)) and (FractionalQuotient(CurrentPlanet.GenerationSeed, (Galaxy.CurrentTurn + 111) div Interval) < PlanetGovernmentMarket[CurrentPlanet.Government].QuestOfferProbabilities[quest_kind_deliver_letter]) then begin
      Attempts := 0;
      repeat
        Inc(Attempts);
        I := SeededRandomIntRange(Galaxy.Stars.Count div 6, Galaxy.Stars.Count div 3, (Attempts + Galaxy.CurrentTurn) div Interval);
        Star := CurrentStar.StarDistances[I].Star as TStar;
        if (Star.ShipTypeCounts[ship_dominator] <= 0) and (Star.Constellation.Id <> 20) and Star.IsConstellationVisible then
          for J := 0 to Star.Planets.Count - 1 do begin
            Planet := Star.Planets[J];
            if (Planet.OwnerId in [owner_maloc..owner_gaal, owner_pirate]) and not Planet.NoLanding and (Planet.GetRelationLevelToShip(Self) > relation_level_hostile) then begin
              MaximumQuest := StrToInt(AnsiString(LanguageDataConfig.GetParamByPathOrMarker('Quest.SendLetter.Count'))) - 1;
              QuestNumber := SeededRandomIntRange(0, MaximumQuest, (Integer(CurrentPlanet.GenerationSeed) + Galaxy.CurrentTurn) div Interval);
              Found := False;
              UnusedText := '';
              for K := 0 to MaximumQuest do begin
                FromFactions := LookupLocalizedTextByKey('Quest.SendLetter.' + IntToStr(QuestNumber) + '.FromRace');
                ToFactions := LookupLocalizedTextByKey('Quest.SendLetter.' + IntToStr(QuestNumber) + '.ToRace');
                if (Pos(OwnerToSys(RaceToOwner(CurrentPlanet.RaceId)), FromFactions) > 0) and
                  ((CurrentPlanet.OwnerId = owner_pirate) or (Pos('OnlyPirate', FromFactions) <= 0)) and
                  ((CurrentPlanet.OwnerId <> owner_pirate) or (Pos('OnlyNonPirate', FromFactions) <= 0)) and
                  (Pos(OwnerToSys(RaceToOwner(Planet.RaceId)), ToFactions) > 0) and
                  ((Planet.OwnerId = owner_pirate) or (Pos('OnlyPirate', ToFactions) <= 0)) and
                  ((Planet.OwnerId <> owner_pirate) or (Pos('OnlyNonPirate', ToFactions) <= 0)) and
                  ((LanguageDataConfig.CountParamsByPath('Quest.SendLetter.' + IntToStr(QuestNumber) + '.PlayerRace') = 0) or
                  (Pos(OwnerToSys(RaceToOwner(GetPlayer.PilotRace)), LookupLocalizedTextByKey('Quest.SendLetter.' + IntToStr(QuestNumber) + '.PlayerRace')) > 0)) and (not Galaxy.HasPlayerQuestHistory(quest_kind_deliver_letter, QuestNumber)) and MatchesCareerName(GetDominantCareer, LookupLocalizedTextByKey('Quest.SendLetter.' + IntToStr(QuestNumber) + '.Status')) then begin
                  Found := True;
                  Break;
                end;
                QuestNumber := SeededRandomIntRange(0, MaximumQuest, (Integer(CurrentPlanet.GenerationSeed) + Galaxy.CurrentTurn) div Interval + 37 * K);
              end;
              if Found then begin
                Quest.QuestType := quest_kind_deliver_letter;
                Quest.Planet := CurrentPlanet;
                Quest.Successful := False;
                Quest.DeadlineTurn := QuestTuning[Quest.QuestType].BaseDuration + 15 * (CurrentStar.StarDistances[I].Distance div 20 + 1);
                if IsHealthEffectActive(stimulant_absolute_status) then Quest.DeadlineTurn := Round(Quest.DeadlineTurn * 1.5);
                Quest.DeadlineTurn := Galaxy.CurrentTurn + Round(Quest.DeadlineTurn / GalaxyDifficultyTuning[Galaxy.DifficultyLevels[5]].QuestTimeAndExperienceFactor);
                Quest.RewardMoney := QuestTuning[Quest.QuestType].BaseRewardMoney + Round(QuestTuning[Quest.QuestType].RewardCapitalPercent * Min(Galaxy.AverageRangerCapital * 0.01, GetPlayer.Wealth * 0.01));
                Quest.RewardMoney := Round(Quest.RewardMoney * GalaxyDifficultyTuning[Galaxy.DifficultyLevels[5]].QuestMoneyFactor);
                if IsHealthEffectActive(stimulant_doubleplex) then Quest.RewardMoney := Round(Quest.RewardMoney * SeededRandomFloatRange((Integer(CurrentPlanet.GenerationSeed) + Galaxy.CurrentTurn) div Interval, 1.3, 2.3));
                Quest.RewardMoney := Quest.RewardMoney + Round(Quest.RewardMoney * GetEffectiveSkillLevel(skill_charisma) * 0.1);
                Quest.RewardMoney := RoundAndTruncateToHundreds(Quest.RewardMoney);
                Quest.ObjectiveTarget := Planet;
                Quest.QuestNumber := QuestNumber;
                Quest.CompletionText := LocalizedColorText('Quest.SendLetter.' + IntToStr(QuestNumber) + '.Status');
                RefreshPlayerQuestTargets;
                Result := True;
                Exit;
              end;
            end;
          end;
      until Attempts > 20;
    end;
    if (not HasQuestOfType(quest_kind_destroy_ship) and (Galaxy.CurrentTurn > 665) and (ForcedPlanetQuestId < 0)) and (FractionalQuotient(CurrentPlanet.GenerationSeed, (Galaxy.CurrentTurn + 222) div Interval) < PlanetGovernmentMarket[CurrentPlanet.Government].QuestOfferProbabilities[quest_kind_destroy_ship]) then
      for I := Min(20, Galaxy.Stars.Count - 1) downto 1 do begin
        Star := CurrentStar.StarDistances[I].Star as TStar;
        if (Star.Constellation.Id <> 20) and Star.IsConstellationVisible and (Star.ControlFaction <> faction_dominators) and (Star.Status.HostileFaction = '') then
          for J := 0 to Star.Ships.Count - 1 do begin
            Target := Star.Ships[J];
            if (Target.TypeId in [ship_ranger..ship_pirate]) and (Target <> Self) and (Target.ScriptShip = nil) and not Target.DestroyQueued and
              (Target.GetHull.HullPoints >= Target.GetHull.Weight / 1.5) then begin
              case Target.TypeId of
                ship_ranger: begin
                  if (CurrentPlanet.GetRelationLevelToShip(Target) > relation_level_bad) or Target.IsInPrison then Continue;
                end;
                ship_transport: begin
                  case (Target as TTransport).TransportType of
                    transport_standard: if (CurrentPlanet.GetRelationLevelToShip(Target) > relation_level_normal) and (Target.GetTurnSeedFraction(10) < 0.99) then Continue;
                    transport_liner: if (CurrentPlanet.GetRelationLevelToShip(Target) > relation_level_normal) and (Target.GetTurnSeedFraction(10) < 0.99) then Continue;
                    transport_diplomat: if (CurrentPlanet.GetRelationLevelToShip(Target) > relation_level_normal) and (Target.GetTurnSeedFraction(10) < 0.99) then Continue;
                  end;
                end;
                ship_pirate: begin
                  if ((CurrentPlanet.GetRelationLevelToShip(Target) > relation_level_normal) and (Target.GetTurnSeedFraction(10) < 0.99)) or Target.IsInPrison then Continue;
                end;
              end;
              MaximumQuest := StrToInt(AnsiString(LanguageDataConfig.GetParamByPathOrMarker('Quest.KillShip.Count'))) - 1;
              QuestNumber := SeededRandomIntRange(0, MaximumQuest, (Integer(CurrentPlanet.GenerationSeed) + Galaxy.CurrentTurn) div Interval);
              Found := False;
              for K := 0 to MaximumQuest do begin
                FromFactions := LookupLocalizedTextByKey('Quest.KillShip.' + IntToStr(QuestNumber) + '.PlanetRace');
                if (Pos(OwnerToSys(RaceToOwner(CurrentPlanet.RaceId)), FromFactions) > 0) and
                  ((CurrentPlanet.OwnerId = owner_pirate) or (Pos('OnlyPirate', FromFactions) <= 0)) and
                  ((CurrentPlanet.OwnerId <> owner_pirate) or (Pos('OnlyNonPirate', FromFactions) <= 0)) and
                  ((Pos(OwnerToSys(Target.OwnerId), LookupLocalizedTextByKey('Quest.KillShip.' + IntToStr(QuestNumber) + '.ShipRace')) > 0) or
                  ((Target is TPirate) and ((Target as TPirate).PirateType = 0) and (Target.OwnerId = owner_pirate) and
                  (Pos(OwnerToSys(RaceToOwner(Target.PilotRace)), LookupLocalizedTextByKey('Quest.KillShip.' + IntToStr(QuestNumber) + '.ShipRace')) > 0))) and
                  ((LanguageDataConfig.CountParamsByPath('Quest.KillShip.' + IntToStr(QuestNumber) + '.PlayerRace') = 0) or
                  (Pos(OwnerToSys(RaceToOwner(GetPlayer.PilotRace)), LookupLocalizedTextByKey('Quest.KillShip.' + IntToStr(QuestNumber) + '.PlayerRace')) > 0)) and (not Galaxy.HasPlayerQuestHistory(quest_kind_destroy_ship, QuestNumber)) and MatchesCareerName(GetDominantCareer, LookupLocalizedTextByKey('Quest.KillShip.' + IntToStr(QuestNumber) + '.Status')) then begin
                  ShipTypes := LookupLocalizedTextByKey('Quest.KillShip.' + IntToStr(QuestNumber) + '.ShipType');
                  case Target.TypeId of
                    ship_ranger: begin
                      if Pos('Ranger', ShipTypes) > 0 then Found := True;
                    end;
                    ship_transport: begin
                      case (Target as TTransport).TransportType of
                        transport_standard: if Pos('Transport', ShipTypes) > 0 then Found := True;
                        transport_liner: if Pos('Liner', ShipTypes) > 0 then Found := True;
                        transport_diplomat: if Pos('Diplomat', ShipTypes) > 0 then Found := True;
                      end;
                    end;
                    ship_pirate: begin
                      if Pos('Pirate', ShipTypes) > 0 then Found := True;
                    end;
                  end;
                  if ShipTypes = 'Any' then Found := True;
                  if Found then Break;
                end;
                QuestNumber := SeededRandomIntRange(0, MaximumQuest, (Integer(CurrentPlanet.GenerationSeed) + Galaxy.CurrentTurn) div Interval + 47 * K);
              end;
              if Found then begin
                Quest.QuestType := quest_kind_destroy_ship;
                Quest.Planet := CurrentPlanet;
                Quest.Successful := False;
                Quest.DeadlineTurn := QuestTuning[Quest.QuestType].BaseDuration + Round(RemapClamped(Target.Wealth, GetPlayer.Wealth div 2, 2 * GetPlayer.Wealth, 0, 30) + PointDistance(CurrentStar.Position, Target.CurrentStar.Position));
                if IsHealthEffectActive(stimulant_absolute_status) then Quest.DeadlineTurn := Round(Quest.DeadlineTurn * 1.5);
                Quest.DeadlineTurn := Galaxy.CurrentTurn + Round(Quest.DeadlineTurn / GalaxyDifficultyTuning[Galaxy.DifficultyLevels[5]].QuestTimeAndExperienceFactor);
                Quest.RewardMoney := QuestTuning[Quest.QuestType].BaseRewardMoney + Round((QuestTuning[Quest.QuestType].RewardCapitalPercent * Min(Galaxy.AverageRangerCapital * 0.01, GetPlayer.Wealth * 0.01)) * RemapClamped(Target.Wealth, GetPlayer.Wealth div 2, 2 * GetPlayer.Wealth, 0.8, 1.2));
                Quest.RewardMoney := Round(Quest.RewardMoney * GalaxyDifficultyTuning[Galaxy.DifficultyLevels[5]].QuestMoneyFactor);
                if IsHealthEffectActive(stimulant_doubleplex) then Quest.RewardMoney := Round(Quest.RewardMoney * SeededRandomFloatRange((Integer(CurrentPlanet.GenerationSeed) + Galaxy.CurrentTurn) div Interval, 1.3, 2.3));
                Quest.RewardMoney := Quest.RewardMoney + Round(Quest.RewardMoney * GetEffectiveSkillLevel(skill_charisma) * 0.1);
                Quest.RewardMoney := RoundAndTruncateToHundreds(Quest.RewardMoney);
                Quest.ObjectiveTarget := Target;
                Quest.QuestNumber := QuestNumber;
                Result := True;
                RefreshPlayerQuestTargets;
                Exit;
              end;
            end;
          end;
      end;
    FirstStar := 10;
    if ForcedPlanetQuestId >= 0 then FirstStar := 0;
    if (not HasQuestOfType(quest_kind_text_adventure)) and ((ForcedPlanetQuestId >= 0) or (FractionalQuotient(CurrentPlanet.GenerationSeed, (Galaxy.CurrentTurn + 333) div Interval) < PlanetGovernmentMarket[CurrentPlanet.Government].QuestOfferProbabilities[quest_kind_text_adventure])) then
      for I := FirstStar to Galaxy.Stars.Count - 1 do begin
        Star := CurrentStar.StarDistances[I].Star as TStar;
        if (Star.ShipTypeCounts[ship_dominator] <= 0) and (Star.Battle = 0) and (Star.ControlFaction <> faction_dominators) and (Star.Status.HostileFaction = '') and
          (Star.Constellation.Id <> 20) and Star.IsConstellationVisible then
          for J := 0 to Star.Planets.Count - 1 do begin
            Planet := Star.Planets[J];
            if ((not Planet.NoLanding and (Planet.OwnerId <> owner_dominator) and (Planet.TextQuestId <> -1)) and (Planet.GetRelationLevelToShip(Self) > relation_level_hostile)) and ((LanguageDataConfig.GetBlockByPath('PlanetQuest.PlanetQuest').CountParams(IntToStr(Planet.TextQuestId)) > 0) and
              ((ForcedPlanetQuestId < 0) or (Planet.TextQuestId = ForcedPlanetQuestId))) then begin
              TextQuest := TTextQuest.Create;
              Control := nil;
              try
                Control := TCBufControlEC.Create;
                GlobalCache.ResetControl(Control);
                Control.SetCacheKey('PlanetQuest.' + IntToStr(Planet.TextQuestId));
                Buffer := AcquireOrCreateBuffer(Control);
                TextQuest.LoadFromReader(Buffer.Buffer, True);
              finally
                if Control <> nil then begin Control.Release; Control.Free; end;
              end;
              // Rejected quests share the TextQuest cleanup below.
              repeat
                if ForcedPlanetQuestId < 0 then begin
                  if not (
                    (((CurrentPlanet.RaceId = owner_maloc) and (quest_race_maloc in TextQuest.IssuerRaces)) or
                    ((CurrentPlanet.RaceId = owner_peleng) and (quest_race_peleng in TextQuest.IssuerRaces)) or
                    ((CurrentPlanet.RaceId = owner_human) and (quest_race_human in TextQuest.IssuerRaces)) or
                    ((CurrentPlanet.RaceId = owner_feyan) and (quest_race_feyan in TextQuest.IssuerRaces)) or
                    ((CurrentPlanet.RaceId = owner_gaal) and (quest_race_gaal in TextQuest.IssuerRaces))) and
                    (((Planet.OwnerId = owner_uninhabited) and (quest_race_uninhabited in TextQuest.TargetRaces)) or
                    ((quest_race_maloc in TextQuest.TargetRaces) and (Planet.OwnerId = owner_maloc)) or
                    ((quest_race_peleng in TextQuest.TargetRaces) and (Planet.OwnerId = owner_peleng)) or
                    ((quest_race_human in TextQuest.TargetRaces) and (Planet.OwnerId = owner_human)) or
                    ((quest_race_feyan in TextQuest.TargetRaces) and (Planet.OwnerId = owner_feyan)) or
                    ((quest_race_gaal in TextQuest.TargetRaces) and (Planet.OwnerId = owner_gaal)) or ((TextQuest.TargetRaces = []) and (CurrentPlanet.OwnerId = Planet.OwnerId))) and
                    not Galaxy.HasPlayerQuestHistory(quest_kind_text_adventure, Planet.TextQuestId) and
                    (((quest_career_trader in TextQuest.PlayerCareers) and (GetDominantCareer = career_trader)) or
                    ((quest_career_pirate in TextQuest.PlayerCareers) and (GetDominantCareer = career_pirate)) or
                    ((quest_career_warrior in TextQuest.PlayerCareers) and (GetDominantCareer = career_warrior))) and
                    (((quest_race_maloc in TextQuest.PlayerRaces) and (PilotRace = owner_maloc)) or
                    ((quest_race_peleng in TextQuest.PlayerRaces) and (PilotRace = owner_peleng)) or
                    ((quest_race_human in TextQuest.PlayerRaces) and (PilotRace = owner_human)) or
                    ((quest_race_feyan in TextQuest.PlayerRaces) and (PilotRace = owner_feyan)) or
                    ((quest_race_gaal in TextQuest.PlayerRaces) and (PilotRace = owner_gaal)))
                    ) then Break;
                  if not (TextQuest.Difficulty < Galaxy.InterpolateSingleByTechLevel(0, 71) + 30 * Max(1, GalaxyDifficultyTuning[Galaxy.DifficultyLevels[5]].GoodsEventDurationFactor)) then Break;
                end;
                Quest.QuestType := quest_kind_text_adventure;
                Quest.Planet := CurrentPlanet;
                Quest.Successful := False;
                Quest.DeadlineTurn := 15 * (CurrentStar.StarDistances[I].Distance div 20 + 1);
                if not TextQuest.CompleteOnFinish then Quest.DeadlineTurn := Quest.DeadlineTurn * 2;
                Quest.DeadlineTurn := Quest.DeadlineTurn + QuestTuning[Quest.QuestType].BaseDuration;
                if IsHealthEffectActive(stimulant_absolute_status) then Quest.DeadlineTurn := Round(Quest.DeadlineTurn * 1.5);
                Quest.DeadlineTurn := Galaxy.CurrentTurn + Round(Quest.DeadlineTurn / GalaxyDifficultyTuning[Galaxy.DifficultyLevels[5]].QuestTimeAndExperienceFactor);
                Quest.RewardMoney := Round((QuestTuning[Quest.QuestType].RewardCapitalPercent * Min(Galaxy.AverageRangerCapital * 0.01, GetPlayer.Wealth * 0.01)) * RemapClamped(TextQuest.Difficulty, 50, 100, 1, 2.1)) + QuestTuning[Quest.QuestType].BaseRewardMoney;
                Quest.RewardMoney := Round(Quest.RewardMoney * GalaxyDifficultyTuning[Galaxy.DifficultyLevels[5]].QuestMoneyFactor);
                if IsHealthEffectActive(stimulant_doubleplex) then Quest.RewardMoney := Round(Quest.RewardMoney * SeededRandomFloatRange((Integer(CurrentPlanet.GenerationSeed) + Galaxy.CurrentTurn) div Interval, 1.3, 2.3));
                Quest.RewardMoney := Quest.RewardMoney + Round(Quest.RewardMoney * GetEffectiveSkillLevel(skill_charisma) * 0.1);
                Quest.RewardMoney := RoundAndTruncateToHundreds(Quest.RewardMoney);
                Quest.ObjectiveTarget := Planet;
                Quest.QuestNumber := Planet.TextQuestId;
                Result := True;
                RefreshPlayerQuestTargets;
                TextQuest.Free;
                Exit;
              until True;
              TextQuest.Free;
            end;
          end;
      end;
    if (not HasQuestOfType(quest_kind_defend_system) and (ForcedPlanetQuestId < 0) and (CurrentStar.ShipTypeCounts[ship_dominator] = 0)) and (FractionalQuotient(CurrentPlanet.GenerationSeed, (Galaxy.CurrentTurn + 444) div Interval) < PlanetGovernmentMarket[CurrentPlanet.Government].QuestOfferProbabilities[quest_kind_defend_system]) then
      for I := 0 to CurrentStar.Ships.Count - 1 do begin
        if CurrentStar.ShipTypeCounts[ship_pirate] < 2 then Break;
        Target := CurrentStar.Ships[I];
        if (CurrentStar.ShipTypeCounts[ship_pirate] >= 3) or ((Target.TypeId = ship_pirate) and (Target.OrderTarget is TTransport)) then begin
          MaximumQuest := StrToInt(AnsiString(LanguageDataConfig.GetParamByPathOrMarker('Quest.DefSystem.Count'))) - 1;
          QuestNumber := SeededRandomIntRange(0, MaximumQuest, (Integer(CurrentPlanet.GenerationSeed) + Galaxy.CurrentTurn) div Interval);
          Found := False;
          for K := 0 to MaximumQuest do begin
            FromFactions := LookupLocalizedTextByKey('Quest.DefSystem.' + IntToStr(QuestNumber) + '.PlanetRace');
            if (Pos(OwnerToSys(RaceToOwner(CurrentPlanet.RaceId)), FromFactions) > 0) and
              ((CurrentPlanet.OwnerId = owner_pirate) or (Pos('OnlyPirate', FromFactions) <= 0)) and
              ((CurrentPlanet.OwnerId <> owner_pirate) or (Pos('OnlyNonPirate', FromFactions) <= 0)) and ((LanguageDataConfig.CountParamsByPath('Quest.DefSystem.' + IntToStr(QuestNumber) + '.PlayerRace') = 0) or
              (Pos(OwnerToSys(RaceToOwner(GetPlayer.PilotRace)), LookupLocalizedTextByKey('Quest.DefSystem.' + IntToStr(QuestNumber) + '.PlayerRace')) > 0)) and (not Galaxy.HasPlayerQuestHistory(quest_kind_defend_system, QuestNumber)) and MatchesCareerName(GetDominantCareer, LookupLocalizedTextByKey('Quest.DefSystem.' + IntToStr(QuestNumber) + '.Status')) then begin
              Found := True;
              Break;
            end;
            QuestNumber := SeededRandomIntRange(0, MaximumQuest, (Integer(CurrentPlanet.GenerationSeed) + Galaxy.CurrentTurn) div Interval + 57 * K);
          end;
          if Found then begin
            Quest.QuestType := quest_kind_defend_system;
            Quest.Planet := CurrentPlanet;
            Quest.Successful := False;
            Quest.DeadlineTurn := QuestTuning[Quest.QuestType].BaseDuration + SeededRandomIntRange(-10, 10, CurrentPlanet.GenerationSeed);
            if IsHealthEffectActive(stimulant_absolute_status) then Quest.DeadlineTurn := Round(Quest.DeadlineTurn / 1.5);
            Quest.DeadlineTurn := Galaxy.CurrentTurn + Round(Quest.DeadlineTurn * GalaxyDifficultyTuning[Galaxy.DifficultyLevels[5]].QuestTimeAndExperienceFactor);
            Quest.RewardMoney := QuestTuning[Quest.QuestType].BaseRewardMoney + Round(QuestTuning[Quest.QuestType].RewardCapitalPercent * Min(Galaxy.AverageRangerCapital * 0.01, GetPlayer.Wealth * 0.01));
            Quest.RewardMoney := Round(Quest.RewardMoney * GalaxyDifficultyTuning[Galaxy.DifficultyLevels[5]].QuestMoneyFactor);
            if IsHealthEffectActive(stimulant_doubleplex) then Quest.RewardMoney := Round(Quest.RewardMoney * SeededRandomFloatRange((Integer(CurrentPlanet.GenerationSeed) + Galaxy.CurrentTurn) div Interval, 1.3, 2.3));
            Quest.RewardMoney := Quest.RewardMoney + Round(Quest.RewardMoney * GetEffectiveSkillLevel(skill_charisma) * 0.1);
            Quest.RewardMoney := RoundAndTruncateToHundreds(Quest.RewardMoney);
            Quest.ObjectiveTarget := CurrentPlanet.CurrentStar;
            Quest.QuestNumber := QuestNumber;
            Result := True;
            RefreshPlayerQuestTargets;
            Exit;
          end;
        end;
      end;
    if (not HasQuestOfType(quest_kind_protect_ship) and (ForcedPlanetQuestId < 0)) and (FractionalQuotient(CurrentPlanet.GenerationSeed, (Galaxy.CurrentTurn + 555) div Interval) < PlanetGovernmentMarket[CurrentPlanet.Government].QuestOfferProbabilities[quest_kind_protect_ship]) then
      for I := 0 to Min(20, Galaxy.Stars.Count - 1) do begin
        Star := CurrentStar.StarDistances[I].Star as TStar;
        if (Star.ShipTypeCounts[ship_dominator] <= 0) and (Star.ShipTypeCounts[ship_pirate] >= 1) and (Star.Constellation.Id <> 20) and Star.IsConstellationVisible then
          for J := 0 to Star.Ships.Count - 1 do begin
            Target := Star.Ships[J];
            if GetPlayer = Target then Continue;
            DefendedShip := Target;
            if not (Target.TypeId in [ship_ranger..ship_pirate]) or (Target = Self) or (Target.ScriptShip <> nil) then Continue;
            if ((Target.TypeId = ship_pirate) or (Star.ShipTypeCounts[ship_pirate] < 2)) and
              ((Target.EnemyShip = nil) or (Target.EnemyShip.OrderTarget <> Target) or (Target.EnemyShip.TypeId <> ship_pirate)) then Continue;
            if (((I <= 0) or (CurrentPlanet = DefendedShip.HomePlanet)) and (CurrentPlanet.OwnerId = DefendedShip.OwnerId) and
              (CurrentPlanet.GetRelationLevelToShip(DefendedShip) >= relation_level_bad) and
              ((DefendedShip.Order <> order_jump) or (DefendedShip.EstimateOrderTravelTurns >= 6))) and ((DefendedShip.GetHull.HullPoints >= DefendedShip.GetHull.Weight * 0.6) and not DefendedShip.DestroyQueued) then begin
              MaximumQuest := StrToInt(AnsiString(LanguageDataConfig.GetParamByPathOrMarker('Quest.DefShip.Count'))) - 1;
              QuestNumber := SeededRandomIntRange(0, MaximumQuest, (Integer(CurrentPlanet.GenerationSeed) + Galaxy.CurrentTurn) div Interval);
              Found := False;
              for K := 0 to MaximumQuest do begin
                FromFactions := LookupLocalizedTextByKey('Quest.DefShip.' + IntToStr(QuestNumber) + '.PlanetRace');
                if ((Pos(OwnerToSys(RaceToOwner(CurrentPlanet.RaceId)), FromFactions) > 0) and
                  ((CurrentPlanet.OwnerId = owner_pirate) or (Pos('OnlyPirate', FromFactions) <= 0)) and
                  ((CurrentPlanet.OwnerId <> owner_pirate) or (Pos('OnlyNonPirate', FromFactions) <= 0)) and (not Galaxy.HasPlayerQuestHistory(quest_kind_protect_ship, QuestNumber)) and ((LanguageDataConfig.CountParamsByPath('Quest.DefShip.' + IntToStr(QuestNumber) + '.PlayerRace') = 0) or
                  (Pos(OwnerToSys(RaceToOwner(GetPlayer.PilotRace)), LookupLocalizedTextByKey('Quest.DefShip.' + IntToStr(QuestNumber) + '.PlayerRace')) > 0)) and MatchesCareerName(GetDominantCareer, LookupLocalizedTextByKey('Quest.DefShip.' + IntToStr(QuestNumber) + '.Status'))) and (((I = 0) and (LookupLocalizedTextByKey('Quest.DefShip.' + IntToStr(QuestNumber) + '.InThisSystem') = 'Yes')) or
                  ((I > 0) and (LookupLocalizedTextByKey('Quest.DefShip.' + IntToStr(QuestNumber) + '.InThisSystem') = 'No'))) then begin
                  ShipTypes := LookupLocalizedTextByKey('Quest.DefShip.' + IntToStr(QuestNumber) + '.ShipType');
                  case DefendedShip.TypeId of
                    ship_ranger: begin
                      if Pos('Ranger', ShipTypes) > 0 then Found := True;
                    end;
                    ship_transport: begin
                      case (DefendedShip as TTransport).TransportType of
                        transport_standard: if Pos('Transport', ShipTypes) > 0 then Found := True;
                        transport_liner: if Pos('Liner', ShipTypes) > 0 then Found := True;
                        transport_diplomat: if Pos('Diplomat', ShipTypes) > 0 then Found := True;
                      end;
                    end;
                    ship_pirate: begin
                      if Pos('Pirate', ShipTypes) > 0 then Found := True;
                    end;
                  end;
                  if ShipTypes = 'Any' then Found := True;
                  if Found then Break;
                end;
                QuestNumber := SeededRandomIntRange(0, MaximumQuest, (Integer(CurrentPlanet.GenerationSeed) + Galaxy.CurrentTurn) div Interval + 67 * K);
              end;
              if not Found then Continue;
              Quest.QuestType := quest_kind_protect_ship;
              Quest.Planet := CurrentPlanet;
              Quest.Successful := False;
              Quest.DeadlineTurn := QuestTuning[Quest.QuestType].BaseDuration + SeededRandomIntRange(-10, 10, CurrentPlanet.GenerationSeed);
              if IsHealthEffectActive(stimulant_absolute_status) then Quest.DeadlineTurn := Round(Quest.DeadlineTurn / 1.5);
              Quest.DeadlineTurn := Galaxy.CurrentTurn + Round(Quest.DeadlineTurn * GalaxyDifficultyTuning[Galaxy.DifficultyLevels[5]].QuestTimeAndExperienceFactor);
              Quest.RewardMoney := QuestTuning[Quest.QuestType].BaseRewardMoney + Round(QuestTuning[Quest.QuestType].RewardCapitalPercent * Min(Galaxy.AverageRangerCapital * 0.01, GetPlayer.Wealth * 0.01));
              Quest.RewardMoney := Round(Quest.RewardMoney * GalaxyDifficultyTuning[Galaxy.DifficultyLevels[5]].QuestMoneyFactor);
              if IsHealthEffectActive(stimulant_doubleplex) then Quest.RewardMoney := Round(Quest.RewardMoney * SeededRandomFloatRange((Integer(CurrentPlanet.GenerationSeed) + Galaxy.CurrentTurn) div Interval, 1.3, 2.3));
              Quest.RewardMoney := Quest.RewardMoney + Round(Quest.RewardMoney * GetEffectiveSkillLevel(skill_charisma) * 0.1);
              Quest.RewardMoney := RoundAndTruncateToHundreds(Quest.RewardMoney);
              Quest.ObjectiveTarget := DefendedShip;
              Quest.QuestNumber := QuestNumber;
              Result := True;
              RefreshPlayerQuestTargets;
              Exit;
            end;
          end;
      end;
  end;
  ResponseText := PickLocalizedTextVariant('FormGov.DontQuest.WeDontHaveQuest', CurrentPlanet.GenerationSeed * (Galaxy.CurrentTurn div 5) + 1895643);
end;
{ @end $712A28 }

{ @routine $715FEC TRanger_BuildQuestText }
function TRanger.BuildQuestText(Quest: TQuest; Kind: TQuestTextKind): WideString;
var Text, Suffix: WideString; TextQuest: TTextQuest; Control: TCacheControlEC; Buffer: TCBufEC;
begin
  case Quest.QuestType of
    quest_kind_deliver_letter: begin
      if Kind = quest_text_completion then Suffix := '.End'
      else Suffix := '.Start';
      Text := LocalizedColorText('Quest.SendLetter.' + IntToStr(Quest.QuestNumber) + Suffix);
      ReplaceTextToken(Text, '<ToPlanet>', (Quest.ObjectiveTarget as TPlanet).Name, TextHighlightColorTag);
      ReplaceTextToken(Text, '<ToStar>', (Quest.ObjectiveTarget as TPlanet).CurrentStar.Name, TextHighlightColorTag);
      if CurrentPlanet <> nil then
      ReplaceTextToken(Text, '<Parsec>', IntToStr(Round(PointDistance((Quest.ObjectiveTarget as TPlanet).CurrentStar.Position, CurrentPlanet.CurrentStar.Position))), TextHighlightColorTag)
      else
      ReplaceTextToken(Text, '<Parsec>', IntToStr(Round(PointDistance((Quest.ObjectiveTarget as TPlanet).CurrentStar.Position, CurrentStar.Position))), TextHighlightColorTag);
      ReplaceTextToken(Text, '<Date>', Galaxy.FormatTurnDate(Quest.DeadlineTurn), TextHighlightColorTag);
      ReplaceTextToken(Text, '<Day>', IntToStr(Quest.DeadlineTurn - Galaxy.CurrentTurn), TextHighlightColorTag);
      ReplaceTextToken(Text, '<Money>', IntToStr(Quest.RewardMoney), TextHighlightColorTag);
      if Quest.Planet <> nil then begin
      ReplaceTextToken(Text, '<FromPlanet>', Quest.Planet.Name, TextHighlightColorTag);
      ReplaceTextToken(Text, '<FromStar>', Quest.Planet.CurrentStar.Name, TextHighlightColorTag);
      end
      else
      ReplaceTextToken(Text, '<FromPlanet>', '*** Какая еще планета? Это база!!! ***', RedColorTag);
      Result := Text;
    end;
    quest_kind_destroy_ship: begin
      if Kind = quest_text_completion then Suffix := '.End'
      else Suffix := '.Start';
      Text := LocalizedColorText('Quest.KillShip.' + IntToStr(Quest.QuestNumber) + Suffix);
      ReplaceTextToken(Text, '<InStar>', (Quest.ObjectiveTarget as TShip).CurrentStar.Name, TextHighlightColorTag);
      ReplaceTextToken(Text, '<Date>', Galaxy.FormatTurnDate(Quest.DeadlineTurn), TextHighlightColorTag);
      ReplaceTextToken(Text, '<Day>', IntToStr(Quest.DeadlineTurn - Galaxy.CurrentTurn), TextHighlightColorTag);
      ReplaceTextToken(Text, '<Money>', IntToStr(Quest.RewardMoney), TextHighlightColorTag);
      if Quest.Planet <> nil then begin
      ReplaceTextToken(Text, '<FromPlanet>', Quest.Planet.Name, TextHighlightColorTag);
      ReplaceTextToken(Text, '<FromStar>', Quest.Planet.CurrentStar.Name, TextHighlightColorTag);
      end;
      ReplaceTextToken(Text, '<Ship>', (Quest.ObjectiveTarget as TShip).GetName, TextHighlightColorTag);
      ReplaceTextToken(Text, '<FullShip>', (Quest.ObjectiveTarget as TShip).GetFullName(' '), TextHighlightColorTag);
      Result := Text;
    end;
    quest_kind_text_adventure: begin
      TextQuest := TTextQuest.Create;
      Control := nil;
      try
        Control := TCBufControlEC.Create;
        GlobalCache.ResetControl(Control);
        Control.SetCacheKey('PlanetQuest.' + IntToStr(Quest.QuestNumber));
        Buffer := AcquireOrCreateBuffer(Control);
        TextQuest.LoadFromReader(Buffer.Buffer, True);
      finally
        if Control <> nil then begin
          Control.Release;
          Control.Free;
        end;
      end;
      if Kind = quest_text_completion then Text := TextQuest.QuestSuccessGovMessageText.Text
      else Text := TextQuest.QuestDescriptionText.Text;
      ReplaceTextToken(Text, '<Ranger>', GetPlayer.Name, TextHighlightColorTag);
      ReplaceTextToken(Text, '<ToPlanet>', (Quest.ObjectiveTarget as TPlanet).Name, TextHighlightColorTag);
      ReplaceTextToken(Text, '<ToStar>', (Quest.ObjectiveTarget as TPlanet).CurrentStar.Name, TextHighlightColorTag);
      ReplaceTextToken(Text, '<Parsec>', IntToStr(Round(PointDistance(Quest.Planet.CurrentStar.Position, (Quest.ObjectiveTarget as TPlanet).CurrentStar.Position))), TextHighlightColorTag);
      ReplaceTextToken(Text, '<Date>', Galaxy.FormatTurnDate(Quest.DeadlineTurn), TextHighlightColorTag);
      ReplaceTextToken(Text, '<Day>', IntToStr(Quest.DeadlineTurn - Galaxy.CurrentTurn), TextHighlightColorTag);
      ReplaceTextToken(Text, '<Money>', IntToStr(Quest.RewardMoney), TextHighlightColorTag);
      ReplaceTextToken(Text, '<FromPlanet>', Quest.Planet.Name, TextHighlightColorTag);
      ReplaceTextToken(Text, '<FromStar>', Quest.Planet.CurrentStar.Name, TextHighlightColorTag);
      ExpandLocalizedTextMarkup(Text);
      TextQuest.Free;
      Result := Text;
    end;
    quest_kind_defend_system: begin
      if Kind = quest_text_completion then Suffix := '.End'
      else Suffix := '.Start';
      Text := LocalizedColorText('Quest.DefSystem.' + IntToStr(Quest.QuestNumber) + Suffix);
      ReplaceTextToken(Text, '<Date>', Galaxy.FormatTurnDate(Quest.DeadlineTurn), TextHighlightColorTag);
      ReplaceTextToken(Text, '<Day>', IntToStr(Quest.DeadlineTurn - Galaxy.CurrentTurn), TextHighlightColorTag);
      ReplaceTextToken(Text, '<Money>', IntToStr(Quest.RewardMoney), TextHighlightColorTag);
      if Quest.Planet <> nil then begin
      ReplaceTextToken(Text, '<FromPlanet>', Quest.Planet.Name, TextHighlightColorTag);
      end
      else
      ReplaceTextToken(Text, '<FromPlanet>', '*** Какая еще планета? Это база!!! ***', RedColorTag);
      ReplaceTextToken(Text, '<FromStar>', (Quest.ObjectiveTarget as TStar).Name, TextHighlightColorTag);
      Result := Text;
    end;
    quest_kind_protect_ship: begin
      if Kind = quest_text_completion then Suffix := '.End'
      else if Kind = quest_text_protected_ship_lost then Suffix := '.Special'
      else Suffix := '.Start';
      Text := LocalizedColorText('Quest.DefShip.' + IntToStr(Quest.QuestNumber) + Suffix);
      ReplaceTextToken(Text, '<Date>', Galaxy.FormatTurnDate(Quest.DeadlineTurn), TextHighlightColorTag);
      ReplaceTextToken(Text, '<Day>', IntToStr(Quest.DeadlineTurn - Galaxy.CurrentTurn), TextHighlightColorTag);
      ReplaceTextToken(Text, '<Money>', IntToStr(Quest.RewardMoney), TextHighlightColorTag);
      if Quest.Planet <> nil then begin
      ReplaceTextToken(Text, '<FromPlanet>', Quest.Planet.Name, TextHighlightColorTag);
      ReplaceTextToken(Text, '<FromStar>', Quest.Planet.CurrentStar.Name, TextHighlightColorTag);
      end;
      ReplaceTextToken(Text, '<InStar>', (Quest.ObjectiveTarget as TShip).CurrentStar.Name, TextHighlightColorTag);
      ReplaceTextToken(Text, '<Ship>', (Quest.ObjectiveTarget as TShip).GetName, TextHighlightColorTag);
      ReplaceTextToken(Text, '<FullShip>', (Quest.ObjectiveTarget as TShip).GetFullName(' '), TextHighlightColorTag);
      if (Galaxy.TechLevel < 7) and (Suffix = '.Start') then Text := Text + #13#10 + LocalizedColorText('Quest.DefShip.AddText');
      Result := Text;
    end;
  end;
end;
{ @end $715FEC }

{ @routine $716F7C TRanger_PublishQuestStatus }
procedure TRanger.PublishQuestStatus(Quest: PQuest; Outcome: Integer);
var Text: WideString; Message: TMessagePlayer;
begin
  Text := '';
  if Outcome = 0 then begin
    if Quest.Successful then
      Text := Text + WrapTextInColor(LocalizedColorText('Quest.Info.CurQuests.Accepted'), TextHighlightColorTag) + #13#10
    else begin
      Text := Text + WrapTextInColor(LocalizedColorText('Quest.Info.CurQuests.NotAccepted'), TextHighlightColorTag) + #13#10;
      Text := Text + FormatText1(LocalizedColorText('Quest.Info.CountDay'), TextHighlightColorTag, '<Day>', IntToStr(Quest.DeadlineTurn - Galaxy.CurrentTurn)) + #13#10;
    end;
  end
  else if Outcome > 0 then
    Text := Text + WrapTextInColor(LocalizedColorText('Quest.Info.OldQuests.Accepted'), GreenColorTag) + #13#10
  else Text := Text + WrapTextInColor(LocalizedColorText('Quest.Info.OldQuests.NotAccepted'), RedColorTag) + #13#10;
  Text := Text + FormatText2(LocalizedColorText('Quest.Info.FromPlanet'), TextHighlightColorTag, '<Planet>', Quest.Planet.Name,
    '<System>', Quest.Planet.CurrentStar.Name) + #13#10;
  Text := Text + #13#10 + ' ' + #13#10 + Quest.Description;
  if Outcome = 0 then begin
    if Quest.Planet <> nil then begin
      Message := AddOrUpdatePlayerBubble(message_quest_active, Galaxy.CurrentTurn, Text, 'ZP_' + IntToStr(Quest.Planet.Id) + '_' + IntToStr(Quest.QuestNumber));
      if Quest.ObjectiveTarget <> nil then
        if Quest.ObjectiveTarget is TShip then Message.Targets[0].ShipId := TShip(Quest.ObjectiveTarget).Id
        else if Quest.ObjectiveTarget is TPlanet then Message.Targets[0].PlanetId := TPlanet(Quest.ObjectiveTarget).Id
        else if Quest.ObjectiveTarget is TStar then Message.Targets[0].PlanetId := Quest.Planet.Id;
    end;
  end
  else if Outcome > 0 then begin
    if Quest.Planet <> nil then AddOrUpdatePlayerBubble(message_quest_succeeded, Galaxy.CurrentTurn, Text, 'ZP_' + IntToStr(Quest.Planet.Id) + '_' + IntToStr(Quest.QuestNumber));
  end
  else if Quest.Planet <> nil then AddOrUpdatePlayerBubble(message_quest_cancelled, Galaxy.CurrentTurn, Text, 'ZP_' + IntToStr(Quest.Planet.Id) + '_' + IntToStr(Quest.QuestNumber));
end;
{ @end $716F7C }

{ @routine $7175D4 TRanger_ProcessShipDestructionQuests }
procedure TRanger.ProcessShipDestructionQuests(Ship: TShip);
var
  I, J: Integer;
  Ranger: TRanger;
  Quest: PQuest;
  Text: WideString;
begin
  for I := 0 to Galaxy.Rangers.Count - 1 do
  begin
    Ranger := Galaxy.Rangers[I];
    for J := Ranger.Quests.Count - 1 downto 0 do
    begin
      Quest := PQuest(Ranger.Quests[J]);
      if (Ship is TTransport) and Ship.InNormalSpace and not Ship.DestroyQueued and not Quest.Successful and
        (Quest.QuestType = quest_kind_defend_system) and ((Quest.ObjectiveTarget as TStar) = Ship.CurrentStar) then
      begin
          if (Quest.Planet <> nil) and (Quest.Planet.GetRelationLevelToShip(Self) > relation_level_bad) then
            Quest.Planet.SetRelationLevelToRanger(Ranger, relation_level_bad);
          { Native assumes Planet is present after the guarded update above. }
          if (Quest.Planet.OwnerId = owner_pirate) and (MainPiratePlanet <> nil) and (MainPiratePlanet.GetRelationLevelToShip(Self) > relation_level_bad) then
          begin
            if MainPiratePlanet.GetRelationLevelToShip(Self) = relation_level_normal then MainPiratePlanet.SetRelationLevelToRanger(Self, relation_level_bad);
            if MainPiratePlanet.GetRelationLevelToShip(Self) = relation_level_good then MainPiratePlanet.SetRelationLevelToRanger(Self, relation_level_normal);
            if MainPiratePlanet.GetRelationLevelToShip(Self) >= relation_level_excellent then MainPiratePlanet.SetRelationLevelToRanger(Self, relation_level_good);
          end;
          if GetPlayer = Ranger then
          begin
            Text := PickLocalizedTextVariant('GalaxyNews.Quest.Failure.DeadShipInDefSystem', Seed * Cardinal(Galaxy.CurrentTurn div 10));
            ReplaceTextToken(Text, '<Planet>', Quest.Planet.Name, TextHighlightColorTag);
            ReplaceTextToken(Text, '<Relation>', Quest.Planet.GetRelationLevelTextToShip(Ranger), TextHighlightColorTag);
            ReplaceTextToken(Text, '<Ship>', Ship.GetFullName(' '), TextHighlightColorTag);
            ReplaceTextToken(Text, '<Star>', (Quest.ObjectiveTarget as TStar).Name, TextHighlightColorTag);
            AddOrUpdatePlayerBubble(message_galaxy_news, Galaxy.CurrentTurn, Text, '');
          end;
        { The original calls these on Self, even while iterating another ranger's quests. }
        PublishQuestStatus(Quest, -1);
        ArchiveQuest(J);
      end;
      { Native continues reading Quest after that archive; retain the original ordering. }
      if (Ship.TypeId in [ship_ranger..ship_pirate]) and (Quest.QuestType = quest_kind_protect_ship) and (Ship = Quest.ObjectiveTarget) then
      begin
        if not Quest.Successful then
        begin
          if (Quest.Planet <> nil) and (Quest.Planet.GetRelationLevelToShip(Self) > relation_level_bad) then
            Quest.Planet.SetRelationLevelToRanger(Ranger, relation_level_bad);
          { Native assumes Planet is present after the guarded update above. }
          if (Quest.Planet.OwnerId = owner_pirate) and (MainPiratePlanet <> nil) and (MainPiratePlanet.GetRelationLevelToShip(Self) > relation_level_bad) then
          begin
            if MainPiratePlanet.GetRelationLevelToShip(Self) = relation_level_normal then MainPiratePlanet.SetRelationLevelToRanger(Self, relation_level_bad);
            if MainPiratePlanet.GetRelationLevelToShip(Self) = relation_level_good then MainPiratePlanet.SetRelationLevelToRanger(Self, relation_level_normal);
            if MainPiratePlanet.GetRelationLevelToShip(Self) >= relation_level_excellent then MainPiratePlanet.SetRelationLevelToRanger(Self, relation_level_good);
          end;
          if GetPlayer = Ranger then
          begin
            Text := PickLocalizedTextVariant('GalaxyNews.Quest.Failure.DeadDefShip', Seed * Cardinal(Galaxy.CurrentTurn div 10));
            ReplaceTextToken(Text, '<Planet>', Quest.Planet.Name, TextHighlightColorTag);
            ReplaceTextToken(Text, '<Relation>', Quest.Planet.GetRelationLevelTextToShip(Ranger), TextHighlightColorTag);
            ReplaceTextToken(Text, '<Ship>', Ship.GetFullName(' '), TextHighlightColorTag);
            ReplaceTextToken(Text, '<Star>', Ship.CurrentStar.Name, TextHighlightColorTag);
            AddOrUpdatePlayerBubble(message_galaxy_news, Galaxy.CurrentTurn, Text, '');
          end;
          PublishQuestStatus(Quest, -1);
          ArchiveQuest(J);
        end
        else
        begin
          Quest.SpecialCompletionText := GetPlayer.BuildQuestText(Quest^, quest_text_protected_ship_lost);
          Quest.ObjectiveTarget := nil;
          RefreshPlayerQuestTargets;
        end;
      end;
    end;
    for J := 0 to Ranger.Quests.Count - 1 do
    begin
      Quest := PQuest(Ranger.Quests[J]);
      if not Quest.Successful and (Quest.QuestType = quest_kind_destroy_ship) and (Ship = Quest.ObjectiveTarget) then
      begin
        if GetPlayer = Ranger then
        begin
          Text := PickLocalizedTextVariant('GalaxyNews.Quest.Successful.KillShip', Galaxy.GenerationSeed * Cardinal(Galaxy.CurrentTurn div 10));
          ReplaceTextToken(Text, '<Planet>', Quest.Planet.Name, TextHighlightColorTag);
          ReplaceTextToken(Text, '<Ship>', Ship.GetFullName(' '), TextHighlightColorTag);
          AddOrUpdatePlayerBubble(message_galaxy_news, Galaxy.CurrentTurn, Text, '');
        end;
        Quest.Successful := True;
        PublishQuestStatus(Quest, 0);
        Quest.ObjectiveTarget := nil;
        Ship.DestroyQueued := True;
        RefreshPlayerQuestTargets;
      end;
    end;
  end;
end;
{ @end $7175D4 }

{ @routine $717D28 TRanger_HasQuestOfType }
function TRanger.HasQuestOfType(QuestType: TQuestKind): Boolean;
var
  I: Integer;
  Quest: PQuest;
begin
  for I := 0 to Quests.Count - 1 do
  begin
    Quest := PQuest(Quests[I]);
    if Quest.QuestType = QuestType then
    begin
      Result := True;
      Exit;
    end;
  end;
  Result := False;
end;
{ @end $717D28 }

{ @routine $717D64 TRanger_ShouldKeepShipForQuests }
function TRanger.ShouldKeepShipForQuests(Ship: TShip): Boolean;
var
  I: Integer;
  Quest: PQuest;
  OldQuest: PPlayerOldQuest;
  Player: TPlayer;
begin
  Result := False;
  if GetPlayer <> Self then Exit;
  Player := GetPlayer;
  for I := 0 to Player.Quests.Count - 1 do
  begin
    Quest := Player.Quests[I];
    case Quest.QuestType of
      quest_kind_destroy_ship: Result := (Quest.ObjectiveTarget as TShip) = Ship;
      quest_kind_protect_ship: Result := (Quest.ObjectiveTarget as TShip) = Ship;
    end;
    if Result then Exit;
  end;
  if PlayerOldQuests.Count > 0 then
  begin
    OldQuest := PlayerOldQuests[PlayerOldQuests.Count - 1];
    if Pos(Ship.Name, OldQuest.Description) > 0 then Result := True;
  end;
end;
{ @end $717D64 }

{ @routine $717E28 TRanger_RefreshPlayerQuestTargets }
procedure TRanger.RefreshPlayerQuestTargets;
var
  I: Integer;
  Quest: PQuest;
  Player: TPlayer;
begin
  if GetPlayer <> Self then Exit;
  Player := GetPlayer;
  Player.QuestTargetKillShip := nil;
  Player.QuestTargetDefendShip := nil;
  Player.QuestTargetDefendStar := nil;
  for I := 0 to Player.Quests.Count - 1 do
  begin
    Quest := PQuest(Player.Quests[I]);
    if not Quest.Successful then
      case Quest.QuestType of
        quest_kind_destroy_ship: Player.QuestTargetKillShip := Quest.ObjectiveTarget as TShip;
        quest_kind_protect_ship: Player.QuestTargetDefendShip := Quest.ObjectiveTarget as TShip;
        quest_kind_defend_system: Player.QuestTargetDefendStar := TStar(Quest.ObjectiveTarget);
      end;
  end;
end;
{ @end $717E28 }

end.
