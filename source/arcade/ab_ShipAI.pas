unit ab_ShipAI;

interface

uses GI_Tail, ab_Global, ab_Object, ab_Ship, ab_Zone, ab_Item, aItem;

const
  maneuver_unselected = -1;
  maneuver_approach = 0;
  maneuver_evade_close = 1;
  maneuver_flank = 2;
  maneuver_reverse_turn = 3;
  maneuver_match_reverse = 4;

type
  TabShipAI = class(TabShip) // @size $388
  public
    CurrentZone: PabZone; // @offset $2E0
    InsideCurrentZone: Boolean; // @offset $2E4
    CurrentZoneBearing: Double; // @offset $2E8
    CurrentZoneAngularRadius: Double; // @offset $2F0
    HeadingInsideCurrentZone: Boolean; // @offset $2F8
    TargetShip: TabShip; // @offset $2FC
    TargetBearing: TSphericalBearingDistance; // @offset $300
    ReverseTargetBearing: TSphericalBearingDistance; // @offset $310
    TargetPathClear: Boolean; // @offset $320
    RouteZone: PabZone; // @offset $324
    RouteBearing: Double; // @offset $328
    RouteAngularRadius: Double; // @offset $330
    HeadingInsideRoute: Boolean; // @offset $338
    DirectPathClear: Boolean; // @offset $339
    DirectBearing: TSphericalBearingDistance; // @offset $340
    DirectTargetLongitude: Double; // @offset $350
    DirectTargetPolarAngle: Double; // @offset $358
    Intent: Integer; // @offset $360 Native numeric intent; used by scripted/campaign steering.
    CombatManeuver: Integer; // @offset $364 am* selector; negative values request a new choice.
    ManeuverUntilTick: Integer; // @offset $368
    TargetBonus: TabItem; // @offset $36C
    BonusRouteZone: PabZone; // @offset $370
    AvoidanceZone: PabZone; // @offset $374
    DamagingZone: PabZone; // @offset $378
    LastDamageTick: Integer; // @offset $37C
    RecentHitCount: Integer; // @offset $380
    IncomingThreat: Boolean; // @offset $384
    RetreatRequested: Boolean; // @offset $385
    AIEnabled: Boolean; // @offset $386
    procedure ApplyDamage(Amount: Integer; Source: TabObject; Disrupt: Boolean); override; // @addr $6488D8
    procedure UpdateState; override; // @addr $649414
    procedure Advance; override; // @addr $649484
    constructor Create; // @addr $64837C
    destructor Destroy; override; // @addr $6483C4
    function GetRewardItem(Preview: Boolean): TItem; // @addr $648400
    procedure NoticeCollision; // @addr $6496F4
    procedure NoticeDamagingZone(Zone: PabZone); // @addr $64972C
    procedure ResetIntent; // @addr $64974C
    procedure DecideActions; // @addr $64978C
    procedure SetDirectDestination(Longitude: Single; PolarAngle: Single); // @addr $64A0F8
    procedure FollowDirectDestination; // @addr $64A1BC
    procedure AvoidImmediateObstacle; // @addr $64A22C
    procedure ClearRoute; // @addr $64A290
    procedure SetRoute(Target: PabZone); // @addr $64A2A0
    procedure FollowRoute; // @addr $64A2EC
    procedure ApproachTarget; // @addr $64A594
    function ScoreApproach: Integer; // @addr $64A648
    procedure EvadeCloseTarget; // @addr $64A668
    function ScoreCloseEvasion: Integer; // @addr $64A6C4
    procedure FlankTarget; // @addr $64A71C
    function ScoreFlanking: Integer; // @addr $64A7B8
    procedure ReverseTowardTarget; // @addr $64A8C8
    function ScoreReverseTurn: Integer; // @addr $64A8F4
    procedure MatchReversingTarget; // @addr $64A994
    function ScoreReverseFollowing: Integer; // @addr $64A99C
    function TryMoveToDestination(Zone: PabZone; Longitude: Double; PolarAngle: Double): Boolean; // @addr $64AA3C
    procedure SetAndFollowRoute(Target: PabZone); // @addr $64AB34
    procedure FollowDestinationRoute; // @addr $64AB94
  end;

implementation

uses Math, aMyFunction, ab_StopLine, GlobalsV, Globals, aGalaxy, aGalaxyEvent, aGalaxyStruct, aPlayer, aShip, aConst, aTranclucator, ab_Space, fShip2, Achievements, aNormalShip;

{ @routine $64837C TabShipAI_Create }
constructor TabShipAI.Create;
begin
  inherited Create;
  CombatManeuver := maneuver_unselected;
  AIEnabled := True;
end;
{ @end $64837C }

{ @routine $6483C4 TabShipAI_Destroy }
destructor TabShipAI.Destroy;
begin
  if RewardObject <> nil then
  begin
    RewardObject.Free;
    RewardObject := nil;
  end;
  inherited Destroy;
end;
{ @end $6483C4 }

{ @routine $648400 TabShipAI_GetRewardItem }
function TabShipAI.GetRewardItem(Preview: Boolean): TItem;
var
  Reward: TItem;
  LivingEnemies, Index, RepeatPenalty: Integer;
  SavedRandomState, SavedNextItemId: Cardinal;
  KellerPresent, UsedSubportal: Boolean;
  Event: TGalaxyEvent;
  Hole: THole;
  SavedChaoticRandom: Boolean;
begin
  Result := nil;
  if (GetPlayer <> nil) and (PlayerArcadeShip <> nil) then
    if RewardObject <> nil then
    begin
      if (RewardObject is TArtefact) and not Preview then
      begin
        Result := TItem(RewardObject);
        RewardObject := nil;
      end;
    end
    else if not RandomRewardsDisabled then
    begin
      UsedSubportal := False;
      RepeatPenalty := 0;
      if (GetPlayer.Order = order_black_hole) and (GetPlayer.OrderTarget <> nil) and (GetPlayer.OrderTarget is THole) then
      begin
        Hole := GetPlayer.OrderTarget as THole;
        for Index := Galaxy.GalaxyEvents.Count - 1 downto 0 do
        begin
          Event := Galaxy.GalaxyEvents[Index];
          if (Event.EventType = 'PlayerUsesSubportal') and (Event.GetData(0) = Integer(Hole.Id)) and (Event.GetData(1) = Hole.CreatedTurn) then
          begin
            UsedSubportal := True;
            Break;
          end;
        end;
      end;
      if UsedSubportal then
        for Index := Galaxy.GalaxyEvents.Count - 1 downto 0 do
        begin
          Event := Galaxy.GalaxyEvents[Index];
          if Event.Turn + SubportalRewardPenaltyTurns < Galaxy.CurrentTurn then Break;
          if Event.EventType = 'PlayerJumpsThroughSubportal' then Inc(RepeatPenalty, SubportalRewardPenalty);
        end;
      Reward := nil;
      LivingEnemies := 0;
      KellerPresent := False;
      for Index := 0 to PlayerArcadeShip.Enemies.Count - 1 do
      begin
        if (KellerArcadeShip <> nil) and (PlayerArcadeShip.Enemies[Index] = KellerArcadeShip) and (KellerArcadeShip <> Self) then KellerPresent := True;
        if (TObject(PlayerArcadeShip.Enemies[Index]) is TabShip) and (TabShip(PlayerArcadeShip.Enemies[Index]).Health > 0) then Inc(LivingEnemies);
      end;
      Index := 0;
      SavedRandomState := RandomState;
      RandomState := InitialRandomSeed;
      SavedChaoticRandom := False;
      SavedNextItemId := 0;
      if Galaxy <> nil then
      begin
        SavedChaoticRandom := Galaxy.CustomRules.ChaoticRandom;
        Galaxy.CustomRules.ChaoticRandom := False;
        SavedNextItemId := Galaxy.NextItemId;
      end;
      if (ArcadeKellerDefeats = 0) and not KellerPresent and (GetPlayer.Order = order_black_hole) and
        ((LivingEnemies = 0) or Preview) and
        ((LivingEnemies + GetPlayer.BlackHoleKillCount < 20) or (RandomRange(0, 100) > RepeatPenalty + 30)) then
      begin
        while Reward = nil do
        begin
          Inc(Index);
          Reward := CreateRandomLootItem(loot_arcade_battle, owner_uninhabited, AdvanceRandomSeed(RandomState));
          if GetPlayer.HasMatchingArtefactOrCustomItem(Reward) and (Index < 5) then
          begin
            Reward.Free;
            Reward := nil;
            Galaxy.NextItemId := SavedNextItemId;
          end
          else if (GetPlayer.GetBaseCargoHookPower > 0) and (GetPlayer.GetBaseCargoHookPower < Reward.Weight) and
            (LivingEnemies + GetPlayer.BlackHoleKillCount < 5) and (Index < 5) then
          begin
            Reward.Free;
            Reward := nil;
            Galaxy.NextItemId := SavedNextItemId;
          end
          else Break;
        end;
        if Reward is TArtefactTranclucator then
          ((Reward as TArtefactTranclucator).Ship as TTranclucator).OwnerShip := GetPlayer;
      end;
      RandomState := SavedRandomState;
      if Galaxy <> nil then
      begin
        Galaxy.CustomRules.ChaoticRandom := SavedChaoticRandom;
        if Preview then Galaxy.NextItemId := SavedNextItemId;
      end;
      if UsedSubportal and not Preview and (LivingEnemies = 0) then AddGalaxyEvent('PlayerJumpsThroughSubportal');
      Result := Reward;
    end;
end;
{ @end $648400 }

{ @routine $6488D8 TabShipAI_ApplyDamage }
procedure TabShipAI.ApplyDamage(Amount: Integer; Source: TabObject; Disrupt: Boolean);
var
  Index, Attempts: Integer;
  Item: TEquipment;
  Reward: TItem;
  // Native has 16 unreferenced bytes between Reward and LivingEnemies,
  // and another 16 between RewardScale and SavedNextItemId. Original
  // local types and allocation remain unresolved.
  Unused20, Unused24, Unused28, Unused2C: Integer;
  LivingEnemies: Integer;
  RewardScale: Single;
  Unused38, Unused3C, Unused40, Unused44: Integer;
  SavedNextItemId: Cardinal;
  Event: TGalaxyEvent;
  ItemType: TItemType;
  Weight, Level: Integer;
  Info: PWeaponInfo;
  MinSize, MaxSize: Single;
  MinLevel, MaxLevel, WeaponTech: Integer;

  // @nested $6488C0 AddArcadeRewardToList
  procedure AddArcadeRewardToList(Item: TObject); // @addr $6488C0 @calls "0x00648B92,0x00648C0F,0x006490FC,0x006492BC"
  begin
    ArcadeBattleScreen.ListedObjects.Add(Item);
  end;

begin
  if Health <= 0 then Exit;
  if (Galaxy <> nil) and (Galaxy.KellerLeaveTurn > 0) and (KellerArcadeShip = Self) then Exit;
  inherited ApplyDamage(Amount, Source, Disrupt);
  LastDamageTick := ArcadeTickCount;
  Inc(RecentHitCount);
  if (GetPlayer <> nil) and (Health <= 0) and (PlayerArcadeShip <> nil) and (Enemies.IndexOf(PlayerArcadeShip) < 0) then
  begin
    if Galaxy <> nil then
      if ScriptLabel <> '' then
      begin
        Event := AddGalaxyEvent('LabeledShipKilledInAB');
        Event.AddTextData(ScriptLabel);
      end;
    Exit;
  end;
  if (GetPlayer <> nil) and (Health <= 0) and (PlayerArcadeShip <> nil) and (Enemies.IndexOf(PlayerArcadeShip) >= 0) then
  begin
    Galaxy.CheckIntegrityChecksum1(619);
    LivingEnemies := 0;
    for Index := 0 to PlayerArcadeShip.Enemies.Count - 1 do
      if (TObject(PlayerArcadeShip.Enemies[Index]) is TabShip) and (TabShip(PlayerArcadeShip.Enemies[Index]).Health > 0) then Inc(LivingEnemies);
    RandomState := InitialRandomSeed;
    if GetPlayer.Order = order_black_hole then
    begin
      Inc(GetPlayer.BlackHoleKillCount);
      TryAddAchievementProgress('HOLEMAN', 1);
    end
    else
    begin
      Inc(GetPlayer.HyperspaceKillCount);
      TryAddAchievementProgress('HOLEMAN', 1);
      if GetPlayer.InHyperspace and (GetPlayer.OwnerId <> owner_pirate) then GetPlayer.AddRankPoints(2);
    end;
    if (Galaxy <> nil) and (ScriptLabel <> '') then
    begin
      Event := AddGalaxyEvent('LabeledShipKilledInAB');
      Event.AddTextData(ScriptLabel);
    end;
    Reward := GetRewardItem(False);
    if Reward <> nil then
    begin
      if KellerArcadeShip = Self then
      begin
        GetPlayer.ScriptItemsAct(event_arcade_item_drop, Reward, nil, 0);
        ArcadeKellerReward := Reward;
      end
      else
      begin
        ClearPlayerHoldEntries;
        GetPlayer.ScriptItemsAct(event_arcade_item_drop, Reward, nil, 0);
        if Reward is TArtefact then GetPlayer.Artefacts.Insert(0, Reward)
        else GetPlayer.Inventory.Add(Reward);
      end;
      AddArcadeRewardToList(Reward);
    end
    else if RewardObject <> nil then
    begin
      ClearPlayerHoldEntries;
      GetPlayer.ScriptItemsAct(event_arcade_item_drop, RewardObject, nil, 0);
      if RewardObject is TArtefact then GetPlayer.Artefacts.Insert(0, RewardObject)
      else GetPlayer.Inventory.Add(RewardObject);
      AddArcadeRewardToList(RewardObject);
      RewardObject := nil;
      GetPlayer.RefreshDerivedStats(True);
    end
    else if ((LivingEnemies = 0) or
      ((LivingEnemies = 1) and (RandomRange(0, 100) * LuckScale > 50)) or
      ((LivingEnemies >= 2) and (RandomRange(0, 100) * LuckScale > 60))) and not RandomRewardsDisabled then
    begin
      Attempts := 0;
      RewardScale := Galaxy.GetArcadeDropValueModifier * RemapClamped(LivingEnemies, 0, 5, 1.56, 0.26) *
        GalaxyDifficultyTuning[Galaxy.DifficultyLevels[7]].ArcadeRewardScale;
      if GetPlayer.Order = order_black_hole then
      begin
        if LivingEnemies = 0 then RewardScale := RewardScale * 3
        else RewardScale := 1.2 * RewardScale;
      end
      else RewardScale := RemapClamped(CurrentArcadeSpace.Danger + CurrentArcadeSpace.ApproachDanger, 50, 250, 0.3, 2) * RewardScale;
      MinSize := RemapClamped(Galaxy.TechLevel, 3, 8, EquipmentSizeFactors[4], EquipmentSizeFactors[5]);
      MaxSize := RemapClamped(Galaxy.TechLevel, 3, 8, EquipmentSizeFactors[2], EquipmentSizeFactors[4]);
      MinLevel := Round(RemapClamped(Galaxy.TechLevel, 3, 8, 0, 0.75) * 7 + 1);
      MaxLevel := Round(RemapClamped(Galaxy.TechLevel, 1, 7, 0.5, 1) * 7 + 1);
      SavedNextItemId := Galaxy.NextItemId;
      while True do
      begin
        if RandomRange(1, 110) > 70 then
        begin
          WeaponTech := RandomRange(Max(1, Galaxy.TechLevel - 1), Min(8, Galaxy.TechLevel + 1));
          Info := Galaxy.SelectWeaponInfo(RandomRange(1, 100000), [availability_unrestricted],
            Min(WeaponTech + 1, 8), Max(1, WeaponTech - 1));
          Weight := RandomRange(Round(Info.AverageSize * MinSize), Round(Info.AverageSize * MaxSize));
          Level := RandomRange(MinLevel, MaxLevel);
          Item := CreateGeneratedWeapon(Info, Weight, Level, owner_uninhabited);
        end
        else
        begin
          ItemType := TItemType(PickRandomItemType([item_fuel_tanks..item_defense_generator]));
          Weight := RandomRange(Round(GetAverageItemSize(ItemType) * MinSize), Round(GetAverageItemSize(ItemType) * MaxSize));
          Level := RandomRange(MinLevel, MaxLevel);
          Item := CreateGeneratedEquipment(ItemType, Weight, Level, owner_uninhabited);
        end;
        Item.ConditionPercent := SeededRandomFloatRange(Item.Id * (Attempts + 11) * 123, 10, 100);
        Inc(Attempts);
        if Attempts > 10000 then
        begin
          ClearPlayerHoldEntries;
          GetPlayer.ScriptItemsAct(event_arcade_item_drop, Item, nil, 0);
          GetPlayer.Inventory.Insert(1, Item);
          GetPlayer.RefreshDerivedStats(True);
          AddArcadeRewardToList(Item);
          Break;
        end;
        if (GetPlayer.GetBaseCargoHookPower > 0) and (GetPlayer.GetBaseCargoHookPower < Item.Weight) and
          (GetPlayer.BlackHoleKillCount + GetPlayer.HyperspaceKillCount < 17) then
        begin
          Item.Free;
          Galaxy.NextItemId := SavedNextItemId;
          Continue;
        end;
        if ((Item.GetConditionAdjustedCost < Max(800, GetPlayer.Wealth * RemapClamped(Attempts, 0, 500, 0.01 * RewardScale, 0.03 * RewardScale))) and
          ((Item.GetConditionAdjustedCost > GetPlayer.Wealth * 0.008 * RewardScale) or (Attempts > 500))) <> False then
        begin
          ClearPlayerHoldEntries;
          GetPlayer.ScriptItemsAct(event_arcade_item_drop, Item, nil, 0);
          GetPlayer.Inventory.Insert(1, Item);
          GetPlayer.RefreshDerivedStats(True);
          AddArcadeRewardToList(Item);
          Break;
        end;
        Item.Free;
        Galaxy.NextItemId := SavedNextItemId;
      end;
    end;
    if KellerArcadeShip = Self then Inc(ArcadeKellerDefeats);
    Galaxy.PrimeIntegrityChecksum1(620);
    Exit;
  end;
  if Source <> nil then
  begin
    if (TargetShip <> Source) and (Source is TabShip) and (Enemies.IndexOf(Source) >= 0) then
      if (TargetShip = nil) or (DistanceTo(TargetShip) > MaximumWeaponRange) then TargetShip := Source as TabShip;
    Exit;
  end;
end;
{ @end $6488D8 }

{ @routine $649414 TabShipAI_UpdateState }
procedure TabShipAI.UpdateState;
begin
  inherited UpdateState;
  InsideCurrentZone := ab_Zone_FindContainingOrNearest(State.LongitudeDegrees, State.PolarAngleDegrees, CurrentZone);
  HeadingInsideCurrentZone := False;
  CurrentZoneBearing := 0;
  if CurrentZone <> nil then
    if not InsideCurrentZone then
      HeadingInsideCurrentZone := ab_Zone_IsHeadingInside(State, CurrentZone, CurrentZoneBearing, CurrentZoneAngularRadius);
end;
{ @end $649414 }

{ @routine $649484 TabShipAI_Advance }
procedure TabShipAI.Advance;
var
  ForwardDistance, BackwardDistance: Double;
  Attempt, Index: Integer;
begin
  inherited Advance;
  if not AIEnabled or (Health <= 0) then Exit;
  if (ArcadeTickCount and 31) = 0 then RecentHitCount := 0;
  if (PlayerArcadeShip = Self) and not ArcadeAutopilotEnabled then Exit;
  if (WeaponCount > 1) and ((ArcadeTickCount and 31) = 0) and
    (Weapons[PrimaryWeapon].Ammo < Weapons[PrimaryWeapon].MaxAmmo / 4) then
    for Attempt := 0 to WeaponCount - 2 do
    begin
      Index := RandomRange(0, WeaponCount - 1);
      if (Weapons[Index].Ammo > Weapons[Index].MaxAmmo * 0.9) or
        (((Weapons[Index].Kind = 13) or (Weapons[Index].Kind = 14)) and
        (Weapons[Index].Ammo > Weapons[Index].MaxAmmo * 0.7)) then
      begin
        SelectWeapon(Index);
        Break;
      end;
    end;
  if (TargetShip <> nil) and (Enemies.IndexOf(TargetShip) < 0) then TargetShip := nil;
  if (TargetShip <> nil) and (TargetShip.Health <= 0) then TargetShip := nil;
  if (TargetShip <> nil) and (TargetShip.BonusTicks[arcade_effect_invisibility] > 0) and (TargetShip.RevealTicks <= 0) then TargetShip := nil;
  if TargetShip = nil then TargetShip := FindNearestEnemy(Self);
  if TargetShip <> nil then
  begin
    TargetBearing := BearingAndDistanceTo(TargetShip);
    ReverseTargetBearing := TargetShip.BearingAndDistanceTo(Self);
  end;
  TargetPathClear := False;
  if TargetShip <> nil then
  begin
    ab_StopLine_GetDistances(MakeSphericalBearingState(State.LongitudeDegrees, State.PolarAngleDegrees,
      WrapHeadingDegrees(State.BearingDegrees + TargetBearing.BearingDeltaDegrees)), ForwardDistance, BackwardDistance);
    TargetPathClear := TargetBearing.Distance < ForwardDistance;
  end;
  DecideActions;
end;
{ @end $649484 }

{ @routine $6496F4 TabShipAI_NoticeCollision }
procedure TabShipAI.NoticeCollision;
begin
  if (PlayerArcadeShip = Self) or (CurrentZone = nil) then
  begin
    AvoidanceZone := nil;
    Exit;
  end;
  AvoidanceZone := ab_Zone_RandomRoute(CurrentZone, 2);
end;
{ @end $6496F4 }

{ @routine $64972C TabShipAI_NoticeDamagingZone }
procedure TabShipAI.NoticeDamagingZone(Zone: PabZone);
begin
  if RandomIntRange(0, 10) = 0 then DamagingZone := Zone;
end;
{ @end $64972C }

{ @routine $64974C TabShipAI_ResetIntent }
procedure TabShipAI.ResetIntent;
begin
  Intent := 0;
  TargetShip := nil;
  TargetBonus := nil;
  BonusRouteZone := nil;
  AvoidanceZone := nil;
  DamagingZone := nil;
  LastDamageTick := 0;
  RetreatRequested := False;
end;
{ @end $64974C }

{ @routine $64978C TabShipAI_DecideActions }
procedure TabShipAI.DecideActions;
const
  // These weapons wait until thrust drops or the ship starts turning.
  WeaponsRestrictedWhileCruising = [1, 2, 6, 8];
var
  Index, Score, BestScore: Integer;
  Enemy: TabObject;
  Bonus: TabItem;
  Zone: PabZone;
  Obj: TabObject;
  NearestDistance: Double;
  Info, ZoneInfo: TSphericalBearingDistance;
begin
  DirectPathClear := False;
  IncomingThreat := False;
  if PlayerArcadeShip = Self then
  begin
    NearestDistance := 1E30;
    for Index := 0 to Enemies.Count - 1 do
    begin
      Enemy := Enemies[Index];
      Info := Enemy.BearingAndDistanceTo(Self);
      with Info do
      begin
        NearestDistance := Min(NearestDistance, Distance);
        if (Enemy <> TargetShip) and (Abs(BearingDeltaDegrees) < 5) and (Distance < 400) then IncomingThreat := True;
      end;
    end;
  end;
  ClearRoute;
  if TargetShip <> nil then SetRoute((TargetShip as TabShipAI).CurrentZone);
  FollowDirectDestination;
  if TargetPathClear then
  begin
    if ArcadeTickCount > ManeuverUntilTick then CombatManeuver := maneuver_unselected;
    if (CombatManeuver = maneuver_approach) and (ScoreApproach < 0) then CombatManeuver := maneuver_unselected;
    if (CombatManeuver = maneuver_evade_close) and (ScoreCloseEvasion < 0) then CombatManeuver := maneuver_unselected;
    if (CombatManeuver = maneuver_flank) and (ScoreFlanking < 0) then CombatManeuver := maneuver_unselected;
    if (CombatManeuver = maneuver_reverse_turn) and (ScoreReverseTurn < 0) then CombatManeuver := maneuver_unselected;
    if (CombatManeuver = maneuver_match_reverse) and (ScoreReverseFollowing < 0) then CombatManeuver := maneuver_unselected;
    if CombatManeuver < 0 then
    begin
      BestScore := 0;
      Score := ScoreApproach;
      if Score > BestScore then
      begin
        BestScore := Score;
        CombatManeuver := maneuver_approach;
        ManeuverUntilTick := ArcadeTickCount + 100;
      end;
      Score := ScoreCloseEvasion;
      if Score > BestScore then
      begin
        BestScore := Score;
        CombatManeuver := maneuver_evade_close;
        ManeuverUntilTick := ArcadeTickCount + 100;
      end;
      Score := ScoreFlanking;
      if Score > BestScore then
      begin
        BestScore := Score;
        CombatManeuver := maneuver_flank;
        ManeuverUntilTick := ArcadeTickCount + 100;
      end;
      Score := ScoreReverseTurn;
      if Score > BestScore then
      begin
        BestScore := Score;
        CombatManeuver := maneuver_reverse_turn;
        ManeuverUntilTick := ArcadeTickCount + 100;
      end;
      Score := ScoreReverseFollowing;
      if Score > BestScore then
      begin
        CombatManeuver := maneuver_match_reverse;
        ManeuverUntilTick := ArcadeTickCount + 500;
      end;
    end;
    if CombatManeuver = maneuver_approach then ApproachTarget
    else if CombatManeuver = maneuver_evade_close then EvadeCloseTarget
    else if CombatManeuver = maneuver_flank then FlankTarget
    else if CombatManeuver = maneuver_reverse_turn then ReverseTowardTarget
    else if CombatManeuver = maneuver_match_reverse then MatchReversingTarget;
  end
  else
  begin
    CombatManeuver := maneuver_unselected;
    ManeuverUntilTick := 0;
    FollowRoute;
  end;
  if (AvoidanceZone = nil) and (ArcadeTickCount - LastDamageTick < 100) and
    ((RandomIntRange(0, 120) = 0) or
     ((BonusTicks[arcade_effect_weapons_disabled] > 0) and (RandomIntRange(0, 20) = 0)) or
     ((TargetShip = nil) and (RandomIntRange(0, 20) = 0)) or
     ((PlayerArcadeShip = Self) and (Health < MaxHealth * 0.3) and (RandomIntRange(0, 20) = 0))) then
    AvoidanceZone := ab_Zone_RandomRoute(CurrentZone, 2);
  if (AvoidanceZone <> nil) and
    ((AvoidanceZone = CurrentZone) or IncomingThreat or (RandomIntRange(0, 100) = 0) or (RecentHitCount >= 3) or
     not TryMoveToDestination(AvoidanceZone, AvoidanceZone.Longitude, AvoidanceZone.PolarAngle)) then AvoidanceZone := nil;
  while True do
  begin
    if not RetreatRequested then Break;
    if RandomIntRange(0, 50) <> 0 then Break;
    repeat
      Zone := ab_Zone_RandomRoute(CurrentZone, RandomIntRange(3, 4));
    until Zone <> AvoidanceZone;
    AvoidanceZone := Zone;
    Break;
  end;
  if (TargetBonus = nil) and not RetreatRequested and
    (((TargetShip = nil) and (RandomIntRange(0, 20) = 0)) or
     ((BonusTicks[arcade_effect_weapons_disabled] > 0) and (RandomIntRange(0, 20) = 0)) or
     ((PlayerArcadeShip <> Self) and (RandomIntRange(0, 500) = 0)) or
     ((Health < MaxHealth * 0.4) and (RandomIntRange(0, 80) = 0))) then
  begin
    if PlayerArcadeShip = Self then
    begin
      TargetBonus := ab_Item_FindRepairRoute(CurrentZone, BonusRouteZone);
      if TargetBonus = nil then TargetBonus := ab_Item_FindBonusRoute(CurrentZone, BonusRouteZone);
    end
    else
    begin
      TargetBonus := ab_Item_FindBonusRoute(CurrentZone, BonusRouteZone);
      if TargetBonus <> nil then
      begin
        Obj := FirstArcadeObject;
        while Obj <> nil do
        begin
          if (Obj <> Self) and (Obj is TabShipAI) and (TabShipAI(Obj).TargetBonus = TargetBonus) then
          begin
            TargetBonus := nil;
            Break;
          end;
          Obj := Obj.Next;
        end;
      end;
    end;
  end;
  if (TargetBonus <> nil) and
    ((RecentHitCount >= 3) or (IncomingThreat and (RandomIntRange(0, 50) = 0)) or
     not TryMoveToDestination(BonusRouteZone, TargetBonus.State.LongitudeDegrees, TargetBonus.State.PolarAngleDegrees)) then TargetBonus := nil;
  if RouteZone <> nil then
  begin
    Bonus := ab_Item_FindNearestBonus(RouteZone);
    if Bonus <> nil then
      with BearingAndDistanceTo(Bonus) do
        if Abs(BearingDeltaDegrees) < 75 then
        begin
          SetDirectDestination(Bonus.State.LongitudeDegrees, Bonus.State.PolarAngleDegrees);
          FollowDirectDestination;
        end;
  end;
  if (Enemies.Count <= 1) and (KellerArcadeShip <> nil) and (KellerArcadeShip.Health = 0) then
  begin
    SetDirectDestination(KellerArcadeShip.State.LongitudeDegrees, KellerArcadeShip.State.PolarAngleDegrees);
    FollowDirectDestination;
  end;
  if DamagingZone <> nil then
  begin
    ComputeSphericalBearingAndDistance(State.LongitudeDegrees, State.PolarAngleDegrees,
      State.BearingDegrees, DamagingZone.Longitude, DamagingZone.PolarAngle, SphereRadius, ZoneInfo.BearingDeltaDegrees, ZoneInfo.Distance);
    if Abs(ZoneInfo.BearingDeltaDegrees) < 90 then StopThrust else StartThrust;
    if ZoneInfo.Distance > (DamagingZone.Radius + ZoneRadius) * 1.4 then DamagingZone := nil
    else SetTurnInput(-ZoneInfo.BearingDeltaDegrees);
  end;
  AvoidImmediateObstacle;
  for Index := 0 to Enemies.Count - 1 do
  begin
    Enemy := Enemies[Index];
    Info := BearingAndDistanceTo(Enemy);
    with Info do
    begin
      if PrimaryWeapon >= 0 then
      begin
        if Weapons[PrimaryWeapon].Kind = 13 then FirePrimary
        else if Weapons[PrimaryWeapon].Kind = 14 then FirePrimaryAt(Enemy)
        else if Weapons[PrimaryWeapon].Kind = 12 then FirePrimaryAt(Enemy)
        else if Weapons[PrimaryWeapon].Kind = 17 then FirePrimary
        else if Abs(BearingDeltaDegrees) < 5 then
          if not (Weapons[PrimaryWeapon].Kind in WeaponsRestrictedWhileCruising) or (Thrust <= 1.25) or (Abs(TurnInput) >= 0.01) then FirePrimaryAt(Enemy);
      end;
      if SecondaryWeapon >= 0 then
      begin
        if Weapons[SecondaryWeapon].Kind = 13 then FireSecondary
        else if Weapons[SecondaryWeapon].Kind = 14 then FireSecondaryAt(Enemy)
        else if Weapons[SecondaryWeapon].Kind = 12 then FireSecondaryAt(Enemy)
        else if Abs(BearingDeltaDegrees) < 5 then
          if not (Weapons[SecondaryWeapon].Kind in WeaponsRestrictedWhileCruising) or (Thrust <= 1.25) or (Abs(TurnInput) >= 0.01) then FireSecondaryAt(Enemy);
      end;
    end;
  end;
end;
{ @end $64978C }

{ @routine $64A0F8 TabShipAI_SetDirectDestination }
procedure TabShipAI.SetDirectDestination(Longitude, PolarAngle: Single);
var
  ForwardDistance, BackwardDistance: Double;
begin
  DirectTargetLongitude := Longitude;
  DirectTargetPolarAngle := PolarAngle;
  DirectPathClear := False;
  ComputeSphericalBearingAndDistance(State.LongitudeDegrees, State.PolarAngleDegrees, State.BearingDegrees,
    DirectTargetLongitude, DirectTargetPolarAngle, SphereRadius, DirectBearing.BearingDeltaDegrees, DirectBearing.Distance);
  ab_StopLine_GetDistances(MakeSphericalBearingState(State.LongitudeDegrees, State.PolarAngleDegrees,
    WrapHeadingDegrees(State.BearingDegrees + DirectBearing.BearingDeltaDegrees)), ForwardDistance, BackwardDistance);
  DirectPathClear := DirectBearing.Distance < ForwardDistance;
end;
{ @end $64A0F8 }

{ @routine $64A1BC TabShipAI_FollowDirectDestination }
procedure TabShipAI.FollowDirectDestination;
begin
  if not DirectPathClear then Exit;
  SetTurnInput(DirectBearing.BearingDeltaDegrees);
  if Abs(DirectBearing.BearingDeltaDegrees) < 45 then
    Thrust := RemapClamped(Abs(DirectBearing.BearingDeltaDegrees), 0, 45, 2.5, 0)
  else StopThrust;
end;
{ @end $64A1BC }

{ @routine $64A22C TabShipAI_AvoidImmediateObstacle }
procedure TabShipAI.AvoidImmediateObstacle;
begin
  if not ((Thrust > 0) and ((ObstacleLevels[0] >= 3) or (ObstacleLevels[1] >= 3) or (ObstacleLevels[7] >= 3))) then Exit;
  if ObstacleLevels[1] < ObstacleLevels[7] then SetTurnInput(100)
  else if ObstacleLevels[7] < ObstacleLevels[1] then SetTurnInput(-100);
end;
{ @end $64A22C }

{ @routine $64A290 TabShipAI_ClearRoute }
procedure TabShipAI.ClearRoute;
begin
  RouteZone := nil;
  HeadingInsideRoute := False;
end;
{ @end $64A290 }

{ @routine $64A2A0 TabShipAI_SetRoute }
procedure TabShipAI.SetRoute(Target: PabZone);
begin
  RouteZone := ab_Zone_GetRoute(CurrentZone, Target);
  HeadingInsideRoute := False;
  if RouteZone <> nil then
    HeadingInsideRoute := ab_Zone_IsHeadingInside(State, RouteZone, RouteBearing, RouteAngularRadius);
end;
{ @end $64A2A0 }

{ @routine $64A2EC TabShipAI_FollowRoute }
procedure TabShipAI.FollowRoute;
begin
  if RouteZone = nil then Exit;
  if HeadingInsideRoute and (RouteZone <> nil) then
  begin
    StartThrust;
    if Abs(RouteBearing) < RouteAngularRadius / 2 then SetTurnInput(0)
    else if RouteBearing < 0 then SetTurnInput(-100)
    else if RouteBearing > 0 then SetTurnInput(100);
    Exit;
  end;
  if (RouteZone <> nil) and not ab_StopLine_IsBlocked(State.LongitudeDegrees,
    State.PolarAngleDegrees, RouteZone.Longitude, RouteZone.PolarAngle) then
  begin
    if RouteBearing < 45 then StartThrust else StopThrust;
    if Abs(RouteBearing) < RouteAngularRadius / 2 then SetTurnInput(0)
    else if RouteBearing < 0 then SetTurnInput(-100)
    else if RouteBearing > 0 then SetTurnInput(100);
    Exit;
  end;
  if not InsideCurrentZone then
  begin
    if HeadingInsideCurrentZone then
    begin
      StartThrust;
      if Abs(CurrentZoneBearing) < CurrentZoneAngularRadius / 2 then SetTurnInput(0)
      else if CurrentZoneBearing < 0 then SetTurnInput(-100)
      else if CurrentZoneBearing > 0 then SetTurnInput(100);
      Exit;
    end;
    if CurrentZoneBearing < 0 then SetTurnInput(-100)
    else if CurrentZoneBearing > 0 then SetTurnInput(100);
    Exit;
  end;
  if RouteZone <> nil then
  begin
    if RouteBearing < 0 then SetTurnInput(-100)
    else if RouteBearing > 0 then SetTurnInput(100);
  end;
end;
{ @end $64A2EC }

{ @routine $64A594 TabShipAI_ApproachTarget }
procedure TabShipAI.ApproachTarget;
begin
  CombatManeuver := maneuver_approach;
  SetTurnInput(TargetBearing.BearingDeltaDegrees);
  if MinimumWeaponRange * 0.8 < TargetBearing.Distance then
  begin
    Thrust := RemapClamped(Abs(TargetBearing.BearingDeltaDegrees), 0, 180, 2.5, 0);
    Thrust := RemapClamped(TargetBearing.Distance, 100, 1000, 0.5, 1) * Thrust;
    Exit;
  end;
  StartReverseThrust;
end;
{ @end $64A594 }

{ @routine $64A648 TabShipAI_ScoreApproach }
function TabShipAI.ScoreApproach: Integer;
begin
  Result := 1;
  Inc(Result, RandomRange(-1, 1));
end;
{ @end $64A648 }

{ @routine $64A668 TabShipAI_EvadeCloseTarget }
procedure TabShipAI.EvadeCloseTarget;
begin
  CombatManeuver := maneuver_evade_close;
  if Abs(ReverseTargetBearing.BearingDeltaDegrees) < 20 then SetTurnInput(-TargetBearing.BearingDeltaDegrees)
  else SetTurnInput(TargetBearing.BearingDeltaDegrees);
  StartReverseThrust;
end;
{ @end $64A668 }

{ @routine $64A6C4 TabShipAI_ScoreCloseEvasion }
function TabShipAI.ScoreCloseEvasion: Integer;
begin
  Result := 0;
  if (TargetBearing.Distance < 200) and (Abs(TargetBearing.BearingDeltaDegrees) < 40) then
  begin
    Inc(Result);
    Inc(Result);
  end
  else if Abs(TargetBearing.BearingDeltaDegrees) > 90 then Result := -1;
end;
{ @end $64A6C4 }

{ @routine $64A71C TabShipAI_FlankTarget }
procedure TabShipAI.FlankTarget;
begin
  CombatManeuver := maneuver_flank;
  if TargetBearing.BearingDeltaDegrees > 0 then SetTurnInput(TargetBearing.BearingDeltaDegrees - 65)
  else SetTurnInput(TargetBearing.BearingDeltaDegrees + 65);
  StartThrust;
  Thrust := RemapClamped(TargetBearing.Distance, 100, 1000, 0.5, 1) * Thrust;
end;
{ @end $64A71C }

{ @routine $64A7B8 TabShipAI_ScoreFlanking }
function TabShipAI.ScoreFlanking: Integer;
begin
  Result := RandomRange(0, 2);
  if (Abs(ReverseTargetBearing.BearingDeltaDegrees) < 30) and (TargetBearing.Distance < 500) then
  begin
    Inc(Result);
    if Abs(TargetBearing.BearingDeltaDegrees) > Abs(ReverseTargetBearing.BearingDeltaDegrees) then Inc(Result);
    if (PlayerArcadeShip = Self) and (Health < Round(MaxHealth * 0.4)) then Inc(Result);
    if IncomingThreat then Inc(Result);
    Inc(Result, RandomRange(-1, 1));
  end;
  if TargetBearing.Distance > 500 then Dec(Result);
  if Health > MaxHealth * 0.7 then Dec(Result, 2);
end;
{ @end $64A7B8 }

{ @routine $64A8C8 TabShipAI_ReverseTowardTarget }
procedure TabShipAI.ReverseTowardTarget;
begin
  CombatManeuver := maneuver_reverse_turn;
  SetTurnInput(TargetBearing.BearingDeltaDegrees);
  StartReverseThrust;
end;
{ @end $64A8C8 }

{ @routine $64A8F4 TabShipAI_ScoreReverseTurn }
function TabShipAI.ScoreReverseTurn: Integer;
begin
  Result := 0;
  if (Abs(TargetBearing.BearingDeltaDegrees) > 120) and
    ((ObstacleLevels[3] = 0) or (ObstacleLevels[4] = 0) or (ObstacleLevels[5] = 0)) then
  begin
    Inc(Result, 3);
    if (PlayerArcadeShip = Self) and (Health < Round(MaxHealth * 0.4)) then Inc(Result);
    Inc(Result, RandomRange(-2, 2));
  end
  else Result := -1;
end;
{ @end $64A8F4 }

{ @routine $64A994 TabShipAI_MatchReversingTarget }
procedure TabShipAI.MatchReversingTarget;
begin
  StartReverseThrust;
end;
{ @end $64A994 }

{ @routine $64A99C TabShipAI_ScoreReverseFollowing }
function TabShipAI.ScoreReverseFollowing: Integer;
begin
  Result := 0;
  if (Abs(TargetBearing.BearingDeltaDegrees) < 20) and (Abs(ReverseTargetBearing.BearingDeltaDegrees) < 30)
    and (ObstacleLevels[4] <= 1) and (TargetShip.Thrust < 0) then
  begin
    Inc(Result, 2);
    if MaximumWeaponRange * 0.7 < TargetBearing.Distance then Inc(Result, 2);
    Inc(Result, RandomRange(-1, 1));
  end
  else Result := -1;
end;
{ @end $64A99C }

{ @routine $64AA3C TabShipAI_TryMoveToDestination }
function TabShipAI.TryMoveToDestination(Zone: PabZone; Longitude, PolarAngle: Double): Boolean;
var
  ForwardDistance, BackwardDistance, Distance, Bearing: Double;
begin
  SetAndFollowRoute(Zone);
  ComputeSphericalBearingAndDistance(State.LongitudeDegrees,
    State.PolarAngleDegrees, State.BearingDegrees, Longitude, PolarAngle, SphereRadius, Bearing, Distance);
  ab_StopLine_GetDistances(MakeSphericalBearingState(State.LongitudeDegrees, State.PolarAngleDegrees,
    WrapHeadingDegrees(State.BearingDegrees + Bearing)), ForwardDistance, BackwardDistance);
  if Distance >= ForwardDistance then Result := RouteZone <> nil
  else
  begin
    SetTurnInput(Bearing);
    if Abs(Bearing) < 45 then Thrust := RemapClamped(Abs(Bearing), 0, 45, 2.5, 0)
    else StopThrust;
    Result := True;
  end;
end;
{ @end $64AA3C }

{ @routine $64AB34 TabShipAI_SetAndFollowRoute }
procedure TabShipAI.SetAndFollowRoute(Target: PabZone);
begin
  if Target = nil then RouteZone := nil
  else RouteZone := ab_Zone_GetRoute(CurrentZone, Target);
  HeadingInsideRoute := False;
  if RouteZone <> nil then
    HeadingInsideRoute := ab_Zone_IsHeadingInside(State, RouteZone, RouteBearing, RouteAngularRadius);
  FollowDestinationRoute;
end;
{ @end $64AB34 }

{ @routine $64AB94 TabShipAI_FollowDestinationRoute }
procedure TabShipAI.FollowDestinationRoute;
begin
  if RouteZone = nil then Exit;
  if HeadingInsideRoute and (RouteZone <> nil) then
  begin
    StartThrust;
    if Abs(RouteBearing) < RouteAngularRadius / 2 then SetTurnInput(0)
    else if RouteBearing < 0 then SetTurnInput(-100)
    else if RouteBearing > 0 then SetTurnInput(100);
    Exit;
  end;
  if (RouteZone <> nil) and not ab_StopLine_IsBlocked(State.LongitudeDegrees,
    State.PolarAngleDegrees, RouteZone.Longitude, RouteZone.PolarAngle) then
  begin
    if RouteBearing < 45 then StartThrust else StopThrust;
    if Abs(RouteBearing) < RouteAngularRadius / 2 then SetTurnInput(0)
    else if RouteBearing < 0 then SetTurnInput(-100)
    else if RouteBearing > 0 then SetTurnInput(100);
    Exit;
  end;
  if not InsideCurrentZone then
  begin
    if HeadingInsideCurrentZone then
    begin
      StartThrust;
      if Abs(CurrentZoneBearing) < CurrentZoneAngularRadius / 2 then SetTurnInput(0)
      else if CurrentZoneBearing < 0 then SetTurnInput(-100)
      else if CurrentZoneBearing > 0 then SetTurnInput(100);
      Exit;
    end;
    if CurrentZoneBearing < 0 then SetTurnInput(-100)
    else if CurrentZoneBearing > 0 then SetTurnInput(100);
    Exit;
  end;
  if RouteZone <> nil then
  begin
    if RouteBearing < 0 then SetTurnInput(-100)
    else if RouteBearing > 0 then SetTurnInput(100);
  end;
end;
{ @end $64AB94 }

end.
