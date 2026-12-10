# План реализации экономики и покупки кораблей (Buy*, ShipRefit): file-level

Планировочный документ (read-only исследование; код порта, `port/cpp`, общие
дизайн-доки и существующие статусы не менялись). Разворачивает
`docs/buy-ship-design.md` в конкретный, разрезанный на срезы план по файлам.
Новый файл — только этот.

Ссылки на Pascal — по `SRHDW-release-2025-10-13/source` (далее `source/...`,
номера строк сверены с исходником). Ссылки на порт — по `port/cpp/...`.

Главный вывод повторяет дизайн: **`Buy*` нельзя перенести «целиком» одним
срезом**. Экономику (бюджеты) можно выделить в чистый модуль уже сейчас; сами
`Buy*` требуют фабрики корабля «от планеты», а она упирается в три
отсутствующих слоя: конфигурацию размеров/серий корпусов, слоты/цены
оборудования и ростер рейнджеров. Поэтому срезы упорядочены так, чтобы
экономика и `ShipRefit` появились раньше полной генерации, а `BuyRanger` —
последним.

---

## 1. Что есть в порту и чего нет

### 1.1 Записи `script_fun`, на которые можно опереться

| Оригинал | Поле/функция порта | Ссылка |
|---|---|---|
| `TShip.TypeId` | `ShipInfo::type_id` | `script_fun.hpp:370-522`, `:417` |
| `TShip.OwnerId` | `ShipInfo::owner` (`k_owner_maloc=0`, `k_owner_pirate=7`) | `script_fun.hpp:489`, `:219-223` |
| `TShip.Money` | `ShipInfo::money` | `script_fun.hpp:375` |
| `TShip.CurrentStar`/`CurrentPlanet` | `ShipInfo::star`/`planet` | `script_fun.hpp:377-378` |
| `TShip.PilotRace` | `ShipInfo::pilot_race` | `script_fun.hpp:471` |
| `TShip.Inventory`/`GetHull` | `ShipInfo::inventory`/`equipped_hull` | `script_fun.hpp:510-512` |
| `TNormalShip.Rank`/`RankPoints` | `ShipInfo::rank`/`rank_points` | `script_fun.hpp:443-444` |
| `TNormalShip.PirateRank`/`PirateRankPoints` | `ShipInfo::pirate_rank`/`pirate_rank_points` | `script_fun.hpp:440`, `:445` |
| `TPirate.PirateType` | `ShipInfo::pirate_type` | `script_fun.hpp:446` |
| `TShip.BaseSkills[0..5]` | `ShipInfo::base_skills[6]` | `script_fun.hpp:451` |
| `TRanger.CareerStatus[0..2]` | `ShipInfo::career_status[3]` | `script_fun.hpp:452` |
| `TGalaxy.CurrentTurn` | `ScriptFunState::current_turn` | `script_fun.hpp:805` |
| `TGalaxy.RandomState` | `ScriptFunState::random_state` | `script_fun.hpp:801` |
| `TGalaxy.TechLevel` | `ScriptFunState::galaxy_tech_level` | `script_fun.hpp:815` |
| `TGalaxy.PirateClanCount`/`PirateCount` | `pirate_clan_count`/`pirate_count` | `script_fun.hpp:823-824` |
| `TPlanet.OwnerId`/`RaceId` | `PlanetInfo::owner`/`race` | `script_fun.hpp:534`, `:543` |
| `TPlanet.Orbit` | `PlanetInfo::orbit_radius`/`orbit_angle_degrees` | `script_fun.hpp:553-555` |
| `TStar.ControlFaction`/`CustomFaction` | `StarInfo::control_faction`/`custom_faction` | `script_fun.hpp:601`, `:608` |

Готовые создатели и помощники:

- `AddShip` (`script_fun.cpp:2222`) создаёт `ShipInfo` и handle, но **не**
  выставляет `type_id`, `owner`, `star`, `planet`, `pilot_race`, `inventory`.
- `AddPlanet` (`script_fun.cpp:2254`), `AddItemObject` (`:2547`).
- `CreateHull` (`script_fun.cpp:6027`), `CreateEquipment` (`:6060`),
  `create_generated_equipment` (`:1811`), `create_default_item_by_type`
  (`:1838`) — создают `ScriptItemObject`, но без серий корпусов и без таблиц
  характеристик (армор/цена/дальность не считаются).
- `ShipMoney` (`:2700`) читает/пишет `money`, но сеттер клампит только снизу
  (`std::max(0, arg)`, `:2705`); верхнего клампа `100000000` из
  `TShip.SetMoney` (`source/game/aShip.pas:1909-1925`) нет.
- `ShipOwner` (`:2749`) ведёт парные счётчики `pirate_clan_count`/`pirate_count`.
- `RaisePirateRank` (`:3386`), `ShipRank`/`ShipRankPoints` (`:3669`,`:3677`).
- `next_random_int_range` (`:587`), `next_random_unit_float` (`:612`),
  `remap_clamped` (`:637`), `delphi_round` (`:558`) — точные копии
  `NextRandomIntRange`/`NextRandomUnitFloat`/`RemapClamped`/`Round`
  (`source/core/aMyFunction.pas`).
- `ControlledSystems` (`:3494-3505`) уже считает звёзды фракции с пустым
  `custom_faction` — это прямой образец для `faction_control_percent`.

### 1.2 Что отсутствует и блокирует `Buy*`

1. **Фабрика корабля от планеты.** Нет аналогов `T*.InitGenerated` и
   `TShip.CreateAndEquip*` (`source/game/aShip.pas:9369-9510`): нет помощников
   «создать предмет → положить в `inventory` → выставить `equipped_hull`».
2. **Экономика.** У `ScriptFunState` нет `max_ranger_wealth`,
   `average_ranger_capital`, `average_ranger_strength`, `best_ranger_strength`,
   `war_delta_win[3]`. (`GalaxyState` их хранит — `galaxy_state.hpp:66-69,105`,
   — но это save-модель, не `ScriptFunState`.)
3. **Ростер рейнджеров.** В порте нет `Galaxy.Rangers`, `CalculateWealth`,
   `CalculateStrength`, поэтому `MaxRangerWealth`/`AverageRangerCapital`/
   `BestRangerStrength` честно вывести не из чего. В исходнике они
   производные (`aGalaxy.pas:7891-7986`), но стартовые значения — константы
   `3000/3000/1/1` (`aGalaxy.pas:842-845`).
4. **Слоты и цены оборудования.** `BuyEquipmentAtLocation`
   (`source/game/aShip.pas:9121-9364`) требует `GetSlotCount`,
   `EvaluateItem`, `CalculateItemEffectiveness`, `CalculateResaleValue`,
   `EquipItem`, `OptimizeInventory`, `RefreshDerivedStats`. Порт хранит только
   `inventory`/`equipped_hull`; кэш слотов (`models::EquipmentCache`,
   `ship.hpp:53-58`) — часть save-модели, а не `ShipInfo`.
5. **Счётчики.** Нет `TransportCount`, `RangerCount`,
   `DaysSinceLastNpcShipSpawn` в `ScriptFunState`, нет
   `HomeRangerCount`/`HomeTransportCount` в `PlanetInfo`, нет
   `PlanetInfo::is_main_pirate_planet` (флаг есть только в `models::Planet`,
   `planet.hpp:99`; `ScriptFunState` держит `main_pirate_planet` как id,
   `script_fun.hpp:799`).
6. **Подтипы и карьера.** Нет полей `transport_type`, `warrior_type`,
   `preferred_career`, `eminent_progress`, `base_nodes`, `quests`,
   `aggression`, `smoothed_speed`, `seed`, `place_in_rating`,
   `total_experience`.    `CareerStatus`/`BaseSkills`/`ProgramCounts` есть
   (`script_fun.hpp:451-452`, `:433`).
7. **Конфиг размеров.** `HullBaseSize`, `FuelTanksBaseSize`, `EngineBaseSize`,
   `RadarBaseSize`, `ScannerBaseSize`, `CargoHookBaseSize`,
   `TotalSkillTrainingCost` читаются из `Main.dat` в
   `LoadDamageSkillQuestMarketConfiguration` (`aConst.pas:2387-2466`); в порте
   этих загрузчиков нет. `EquipmentSizeFactors = (2.0,1.5,1.0,0.7,0.5)`
   (`aConst.pas:1299`) — константа, её можно перенести сразу.
8. **Серии корпусов.** `Galaxy.SelectHullSeries` (`aGalaxy.pas:8646-8668`)
   читает `HullSeriesDefinitions`; таблицы в порте нет. Без неё корпус «от
   планеты» получает `hull_series = -1` (как уже делает `CreateHull`,
   `script_fun.cpp:6035-6045`).

---

## 2. Точные формулы экономики

### 2.1 Поля и стартовые значения

`TGalaxy.Create` (`source/game/aGalaxy.pas:842-846`):

```
AverageRangerCapital := 3000;
MaxRangerWealth      := 3000;
AverageRangerStrength := 1;
BestRangerStrength   := 1;
```

`WarDeltaWin[0..2] := 0` (`aGalaxy.pas:1069-1071`; поле — `aGalaxy.pas:255`).

Пересчёт (в оригинале — из ростера, в порте пока недоступен):

- `RefreshRangerWealthStats` (`aGalaxy.pas:7891-7944`):
  `MaxRangerWealth := max(Wealth)` по неисключённым рейнджерам;
  `AverageRangerCapital := Round(Total / Count)` (при
  `SpecialSimulationMode <> 0` — `100000000`); `CoalitionDefeatedTurn <> 0`
  добавляет пиратов `PirateType = 0 && OwnerId = oiPirate`.
- `RefreshRangerStrengthStats` (`aGalaxy.pas:7947-7986`):
  `BestRangerStrength := max(Strength)`, `AverageRangerStrength := Total/Count`.
- `CalculateWealth` (`aShip.pas:2441-2471`): `Money + Σ Item.Cost` по
  `Inventory`/`Artefacts` + `Σ CargoGoods.TotalCost` (+ storage/deposit игрока).
- `CalculateStrength` (`aShip.pas:2514-2520`):
  `CalculateAttackStrength * CalculateDefenseStrength * GetRepairStrengthFactor`.

### 2.2 `GetFactionControlPercent`

`aGalaxy.pas:8060-8071`:

```pascal
CountFactionStars(Faction):  // :8060-8066
  for Star in Stars:
    if (Star.Status.CustomFaction = '') and (Star.ControlFaction = Faction):
      Inc(Result)
GetFactionControlPercent(Faction):  // :8068-8071
  Result := Round(CountFactionStars(Faction) / Stars.Count * 100)
```

В порте это ровно перебор `ScriptFunState::stars`, как в `ControlledSystems`
(`script_fun.cpp:3494-3505`). `Stars.Count = 0` в оригинале делит на ноль;
порт должен вернуть `0` (документированное решение, см. §7).

### 2.3 Бюджеты `Buy*`

Общее: `MoneyPercent` по умолчанию `100` (в SF-оболочках); произведение —
`Round(Budget * 0.01 * MoneyPercent)`. **Потолок применяется до умножения на
`MoneyPercent`**, поэтому `MoneyPercent > 100` может превысить «потолок»
(например, 800000·2 = 1 600 000).

`NextRandomUnitFloat` (`aMyFunction.pas:234`) и `RemapClamped` (`:737`) —
портовые `next_random_unit_float`/`remap_clamped`. `Round` — банковское
(`delphi_round`). Порядок бросков ГСЧ обязателен: он двигает `random_state`
планеты.

**`TPlanet.BuyRanger`** (`source/game/aPlanet.pas:3742-3759`):

```
Inc(HomeRangerCount);
if CurrentTurn < 300 then
  Budget := MaxRangerWealth
else
  Budget := Min(Int64(AverageRangerCapital),
                Round(RemapClamped(NextRandomUnitFloat(RandomState),0,1,0.4,0.6) * MaxRangerWealth));
if Budget > 500000 then Budget := 500000;
Budget := Round(Budget * 0.01 * MoneyPercent);
```

ГСЧ: `0` бросков при `CurrentTurn < 300`, иначе ровно `1×` `NextRandomUnitFloat`.

**`TPlanet.SpawnTransport`** (`aPlanet.pas:3761-3782`):

```
Budget := Round(RemapClamped(NextRandomUnitFloat(RandomState),0,1,0.2,0.4) * MaxRangerWealth);
if Budget > 600000 then Budget := 600000;
Budget := Round(Budget * 0.01 * MoneyPercent);
```

Ветвление подтипа:
`Kind = 0` → `InitGenerated(Self,Budget,ttTransport,True)` (случайный подтип);
`Kind = 3` → `ttTransport`; `Kind = 4` → `ttLiner`; иначе → `ttDiplomat`,
`RandomizeSubType = False`.

**`TPlanet.BuyPirate`** (`aPlanet.pas:3785-3799`):

```
Budget := Round(RemapClamped(NextRandomUnitFloat(RandomState),0,1,0.3,0.5) * MaxRangerWealth);
if Budget > 800000 then Budget := 800000;
Budget := Round(Budget * 0.01 * MoneyPercent);
Pirate.InitGenerated(Self, Budget, 0);
```

**`TPlanet.BuyWarrior`** (`aPlanet.pas:3814-3852`). Ветка выбирается по
`OwnerId` **планеты**:

Пиратский владелец (`OwnerId = oiPirate`):

```
Budget := Round(RemapClamped(NextRandomUnitFloat(RandomState),0,1,0.3,0.5) * MaxRangerWealth);
if Budget > 800000 then Budget := 800000;
Budget := Round(RemapClamped(GetFactionControlPercent(sfDominators) +
                             GetFactionControlPercent(sfCoalition),
                             0,100, Budget*0.7, Budget*1.2));
if NextRandomUnitFloat(RandomState) > 0.2 then
  Budget := Round(RemapClamped(WarDeltaWin[2], -5,5, Budget*2, Budget*0.5));
Budget := Round(Budget * 0.01 * MoneyPercent);
Kind := NextRandomIntRange(0,9);
if Kind <= 3 then InitGenerated(Self,Budget,1)
else if Kind <= 7 then InitGenerated(Self,Budget,2)
else InitGenerated(Self,Budget,3);
```

ГСЧ: `2×` `NextRandomUnitFloat` (второй — всегда вычисляется, даже если
`<= 0.2`) + `1×` `NextRandomIntRange(0,9)`.

Коалиционный владелец:

```
Budget := Round(RemapClamped(NextRandomUnitFloat(RandomState),0,1,0.3,0.5) * MaxRangerWealth);
if Budget > 900000 then Budget := 900000;
Budget := Round(RemapClamped(GetFactionControlPercent(sfCoalition),0,100,
                             Budget*1.2, Budget*0.7));
if NextRandomUnitFloat(RandomState) > 0.2 then
  Budget := Round(RemapClamped(WarDeltaWin[0], -5,5, Budget*2, Budget*0.5));
Budget := Round(Budget * 0.01 * MoneyPercent);
Warrior.InitGenerated(Self, Budget, wtRegular);
```

Отличия от пиратской ветки: потолок `900000`, remap `Budget*1.2..Budget*0.7`
(убывающий), `WarDeltaWin[0]`, `wtRegular`, нет броска `NextRandomIntRange`.

Оба варианта заканчиваются `CurrentStar.DaysSinceLastNpcShipSpawn := 0`.

`ttTransport=0, ttLiner=1, ttDiplomat=2` (`source/game/aTransport.pas:9`);
`wtRegular=0, wtFlagship=1` (`source/game/aWarrior.pas:10-11`).

---

## 3. Что строит каждый `Buy*` и какие поля несёт `ShipInfo`

### 3.1 Общий каркас `InitGenerated`/`InitializeAtPlanet`

Каждый создатель выставляет: `HomePlanet`, `CurrentPlanet`, `CurrentStar`,
добавляет корабль в `CurrentStar.Ships`, `TypeId`, `PilotRace = planet.RaceId`,
`OwnerId` (обычно `RaceToOwner(PilotRace)`, см. `aConst.pas:1637-1656`;
для 0..4 — тождество), `SetMoney(Budget)`, `Rank`/`PirateRank` и очки,
имя из конфига, корпус + топливо/двигатель/радар (+ оружие/крюк по слотам),
`RefreshDerivedStats`, `RefreshCurrentStanding`, `SmoothedSpeed`. Затем —
`BuyEquipmentAtLocation` N раз.

### 3.2 `TTransport.InitGenerated` (`source/game/aTransport.pas:87-166`)

- Счётчики: `Inc(Galaxy.TransportCount)`, `Inc(Planet.HomeTransportCount)`.
- `TypeId = stTransport`; подтип — либо аргумент, либо бросок
  `NextRandomIntRange(0,100)`: `0..45 ttTransport`, `46..79 ttLiner`,
  `80..100 ttDiplomat`.
- При `GetPlayer <> nil`: `Rank = NextRandomIntRange(0, player.Rank)` с клампом
  `3`; `AddRankPoints(NextRandomIntRange(0, CoalitionRankPointThresholds[Rank] div 2))`;
  `GainExperience`, если не включён zero-start.
- Корпус: `I = 3` (`ttTransport`), `4` (`ttLiner`), `5` (`ttDiplomat`);
  `CreateAndEquipHull(Round(HullBaseSize*EquipmentSizeFactors[I]),1,OwnerId,SelectRandomHullSeries, planet.OwnerId=oiPirate)`.
- Топливо `Round(FuelTanksBaseSize*EquipmentSizeFactors[5])`, двигатель
  `Round(EngineBaseSize*EquipmentSizeFactors[1])`.
- Крюк — если `NextRandomIntRange(1,10) > 9` и есть слот. Оружие
  `t_Weapon1` — если `GetSlotCount(sskWeapon) > WeaponCount`. Радар —
  `Round(EquipmentSizeFactors[NextRandomIntRange(2,4)]*RadarBaseSize)`.
- `TrainSkillsAutomatically`; `BuyEquipmentAtLocation` ×2.
- Отношения: по одному `RangerRelations.Add(OwnerRelations[OwnerId, Ranger.OwnerId])`
  на каждого рейнджера.

### 3.3 `TPirate.InitGenerated` (`source/game/aPirate.pas:98-195`)

- Счётчики: `HasHull = GetHull <> nil` (у свежего `False`); `Inc(PirateClanCount)`
  если `HasHull` или планета пиратская, иначе `Inc(PirateCount)`.
- `TypeId = stPirate`; `PirateType = Kind` (аргумент `BuyPirate` = `0`;
  `BuyWarrior` передаёт `1/2/3`).
- При отсутствии корпуса: `PilotRace` = `planet.RaceId`, либо при
  `IsMainPiratePlanet` — `OwnerToRace(PickRandomEquipmentOwner(planet.RandomState))`;
  `OwnerId = oiPirate`, если планета пиратская, иначе `RaceToOwner(PilotRace)`.
- Ранги: `Rank = NextRandomIntRange(0, player.Rank)` clamp `3`;
  `AddRankPoints`; при `OwnerId = oiPirate` —
  `PirateRank = NextRandomIntRange(0, player.PirateRank)` clamp `3`,
  `AddPirateRankPoints`.
- Корпус: `CreateAndEquipHull(Round(HullBaseSize*EquipmentSizeFactors[5]),1,
  RaceToOwner(PilotRace)|OwnerId, SelectRandomHullSeries, OwnerId=oiPirate)`;
  топливо `ESF[5]`; двигатель `ESF[NextRandomIntRange(1,2)]`; крюк по слоту;
  оружие `t_Weapon1`; радар `ESF[NextRandomIntRange(2,4)]`.
- `BuyEquipmentAtLocation` ×3 (свежий корпус), плюс ×2 при `PirateType <> 0`
  (итого 5 для воина-пирата).
- Отношения: `RangerRelations.Add(Min(50, OwnerRelations[OwnerId, Ranger.OwnerId] - 20))`.
- `PrisonTermRemaining = 0`, `RaidPressure = 0`.

### 3.4 `TWarrior.InitGenerated` (`source/game/aWarrior.pas:98-205`)

- `TypeId = stWarrior`, `WarriorType = Kind`; при `wtFlagship` —
  `Dec(Galaxy.RangerSpawnQuotas[PilotRace])`.
- Техуровень корпуса: `StrongestRanger.GetHull.TechLevel`, иначе `4`
  (`aWarrior.pas:130-131`).
- `wtFlagship`-ветка: корпус `Round(3*HullBaseSize*ESF[5])` c
  `SelectTechLevel(3,8)`; топливо/двигатель ×2 размера; три оружия `t_Weapon3`
  (×2 размер, `DetailImprovement := 3`, `Improve(ikAny)`); радар и сканер ×2.
- Обычная ветка: корпус `Round(HullBaseSize*ESF[5])` c
  `Min(TechLevel, SelectTechLevel(1,6))`; топливо; двигатель; оружие
  `t_Weapon1`, затем `t_Weapon3`; радар.
- Перегруз: если `GetCargoFreeSpace < 0`, `Hull.Weight += Abs(free)+10`,
  `HullPoints := Weight`.
- `TrainSkillsAutomatically`; `BuyEquipmentAtLocation` ×5 (×8 для флагмана).

### 3.5 `TRanger.InitializeAtPlanet` (`source/game/aRanger.pas:246-416`)

- `TypeId = stRanger`; `Aggression := SeededRandomIntRange(0,100, Seed*CurrentTurn)`
  (не `Galaxy.RandomState`!); `BaseNodes = 200`; `ProgramCounts` обнуляются.
- Карьера: `NextRandomIntRange(0,100)`: `0..39 rcTrader`, `40..49 rcPirate`,
  `50..100 rcWarrior`. Для каждой — фиксированные `CareerStatus[3]`,
  `EminentProgress[3]` и серия `NextRandomUnitFloat < 0.5` инкрементов
  `BaseSkills[0..5]`.
- Имя из `ModShipNameConfig`/`LanguageDataConfig` (уникальность по ростеру).
- Корпус `Round(HullBaseSize*ESF[5])`, топливо, двигатель
  `ESF[NextRandomIntRange(1,2)]`, крюк по слоту, оружие `t_Weapon1` по слоту,
  радар `ESF[NextRandomIntRange(2,4)]`.
- `BuyEquipmentAtLocation` ×4.
- Отношения: планетам (`OwnerRelations[RaceToOwner(Other.RaceId), RaceToOwner(PilotRace)]`),
  затем всем кораблям типов `stRanger..stPirate` и станций, затем всем
  рейнджерам; `Galaxy.Rangers.Add(Self)`; `RefreshRangerRatingPlaces`;
  `Quests := TList.Create`; `PrisonTermRemaining = 0`.

### 3.6 `ShipRefit` (`source/script/aScriptFun.pas:12669-12688`)

```
av[0] := 0;
if High(av) > 2 and av[3] > Ship.Money then Ship.SetMoney(av[3]);
Ship.BuyEquipmentAtLocation(True);
if High(av) > 1 and Ship.GetHull.Weight < av[2] then
begin Ship.GetHull.Weight := av[2]; Ship.GetHull.HullPoints := av[2]; end;
Ship.RefreshDerivedStats(True);
av[0] := 1;
```

`TShip.SetMoney` клампит `0..100000000`
(`source/game/aShip.pas:1909-1925`). Порт обязан повторить верхний кламп (в
`ShipMoney` его нет).

### 3.7 Поля, которые должен нести возвращённый `ShipInfo`

Минимум для скриптов (`ShipOwner`/`ShipMoney`/`ShipType`/`ShipStar`/`ShipDestroy`):

- `id`, `handle`, `name`;
- `type_id` (`stRanger=1`, `stTransport=2`, `stPirate=3`, `stWarrior=4`,
  `aGalaxyStruct.pas:11-16`; константы порта — §4.3);
- `owner` (`RaceToOwner(planet.race)` или `oiPirate`);
- `money`, `star` (по конвенции порта), `planet` (handle планеты),
  `pilot_race = planet.race`;
- `inventory[0]` = корпус (handle) и `equipped_hull` = тот же handle; вес и
  `hull_points` корпуса.

Полная версия дополнительно: `transport_type`/`warrior_type`/`pirate_type`;
`rank`/`rank_points` и `pirate_rank`/`pirate_rank_points`;
`career_status[3]`/`base_skills[6]` (рейнджер); `ranger_relations`;
`creation_turn`/`home_planet`; `seed`; `speed`; счётчики
(`transport_count`/`home_transport_count`, `pirate_count`/`pirate_clan_count`,
`home_ranger_count`, `days_since_last_npc_ship_spawn = 0`) и, для полной
точности, `preferred_career`/`eminent_progress`/`base_nodes`/`quests`/
`aggression`/`smoothed_speed`.

---

## 4. Предлагаемый модуль `srhd_game_economy` + мост

Разделение — как у `srhd_game_generation`/`srhd_game_travel`: чистый модуль без
`ScriptFunState`, и отдельный мост/биндинги в `script_fun`.

### 4.1 Файлы и сборка

```
port/cpp/include/srhd/game/economy/economy.hpp
port/cpp/src/game/economy/economy.cpp
port/cpp/tests/game/economy/economy_tests.cpp
```

`CMakeLists.txt` (рядом с `srhd_game_travel`/`srhd_game_generation`,
`CMakeLists.txt:202-222`):

```cmake
add_library(srhd_game_economy STATIC
  src/game/economy/economy.cpp
)
target_include_directories(srhd_game_economy PUBLIC include)
target_compile_features(srhd_game_economy PUBLIC cxx_std_17)
target_compile_options(srhd_game_economy PRIVATE -Wall -Wextra -Wpedantic)
```

Модуль — только STL (как `srhd_game_generation`). Подключается к
`srhd_game_script_fun` (`CMakeLists.txt:224-230`) в тот срез, где появляются
биндинги. Тест `economy_tests` регистрируется по образцу `generation_tests`
(`CMakeLists.txt:339-342`).

### 4.2 Записи и API (чистые функции)

```cpp
namespace srhd::game::economy {

struct EconomyConfig {
  std::int32_t max_ranger_wealth = 3000;       // aGalaxy.pas:843
  std::int32_t average_ranger_capital = 3000;  // aGalaxy.pas:842
  float average_ranger_strength = 1.0f;        // aGalaxy.pas:844
  float best_ranger_strength = 1.0f;           // aGalaxy.pas:845
  std::int32_t current_turn = 0;               // TGalaxy.CurrentTurn
  std::array<std::int32_t, 3> war_delta_win{0, 0, 0};  // aGalaxy.pas:1069-1071
};

// Доли фракций считает мост (из StarInfo::control_faction/custom_faction),
// модуль получает уже готовые проценты.
struct WarriorBudget {
  bool pirate = false;   // ветка BuyWarrior по OwnerId планеты
  std::int32_t budget = 0;
  std::int32_t pirate_kind = 0;  // 1/2/3 для пиратской ветки, 0 иначе
};

// ГСЧ: тот же шаг, что next_random_int_range/next_random_unit_float.
std::int32_t faction_control_percent(int held, int total);  // Round(held/total*100)

std::int32_t ranger_budget(const EconomyConfig&, std::uint32_t& seed,
                           std::int32_t money_percent);
std::int32_t transport_budget(const EconomyConfig&, std::uint32_t& seed,
                              std::int32_t money_percent);
std::int32_t pirate_budget(const EconomyConfig&, std::uint32_t& seed,
                           std::int32_t money_percent);
WarriorBudget warrior_budget(const EconomyConfig&, bool planet_is_pirate,
                             std::int32_t coalition_percent,
                             std::int32_t dominators_percent,
                             std::uint32_t& seed, std::int32_t money_percent);

} // namespace srhd::game::economy
```

Требования: чистота (без статики/глобального RNG), детерминизм, `seed`
передаётся по ссылке и шагает ровно как в §2.3. Копии
`next_random_unit_float`/`next_random_int_range`/`remap_clamped`/`delphi_round`
переносятся в `economy.cpp` (это уже проверенные формулы из
`script_fun.cpp:558-655`); после появления среза B1 `script_fun` может
переиспользовать их через `economy.hpp`, а не держать второй набор.

### 4.3 Поля/константы, которые добавляются в `script_fun`

- `ScriptFunState` (рядом с `current_turn`/`galaxy_tech_level`,
  `script_fun.hpp:805-824`): `economy::EconomyConfig economy;`,
  `transport_count`, `ranger_count`, `days_since_last_npc_ship_spawn`.
- `PlanetInfo` (`script_fun.hpp:524-568`): `home_ranger_count`,
  `home_transport_count`, `is_main_pirate_planet`.
- Константы типов рядом с `k_ship_type_pirate`/`k_ship_type_ranger`
  (`script_fun.hpp:241-244`): `k_ship_type_transport = 2`,
  `k_ship_type_warrior = 4`, `k_ship_type_tranclucator = 5`; подтипы
  `k_transport_type_transport/liner/diplomat`, `k_warrior_type_regular/flagship`.
- Помощник `faction_control_percent(state, faction)` считает `held`/`total` по
  `ScriptFunState::stars` (как `ControlledSystems`) и зовёт
  `economy::faction_control_percent`.

### 4.4 Мост (биндинги)

Это не отдельная библиотека, а реализация внутри `srhd_game_script_fun`:
новый файл `port/cpp/src/game/script_fun/buy_ship.cpp` (+ внутренний
`buy_ship.hpp`) или блок в `script_fun.cpp` рядом с `ShipImproveItems`
(`script_fun.cpp:7629`). Здесь живут:

- `sf_buy_transport`, `sf_buy_pirate`, `sf_buy_warrior`, `sf_buy_ranger`,
  `sf_ship_refit` — точный разбор `av` и `nil`-семантика
  (`aScriptFun.pas:4426-4477`, `:7891-7927`, `:12669-12688`);
- фабрика «корабль от планеты» (`create_ship_at_planet`): бюджет из
  `economy::*`, затем `AddShip`, выставление полей, `create_and_equip_*`
  (внутренние аналоги `TShip.CreateAndEquip*`, `aShip.pas:9369-9510`), ранги,
  имя, отношения, счётчики, `DaysSinceLastNpcShipSpawn = 0`;
- `TShip.SetMoney`-совместимый сеттер с клампом `0..100000000`.

Мост читает только поля `ScriptFunState`, поэтому `script_fun` не тянет
`TGalaxy`; экономику можно позже переключить на `GalaxyState.economy` без
изменения формул.

---

## 5. Срезы B1..B4

Каждый срез — самостоятельный шаг с тестами; более поздние срезы не начинать,
пока не закрыт предыдущий.

### B1 — экономические поля и помощники (без биндингов)

- **Файлы:** `include/srhd/game/economy/economy.hpp`,
  `src/game/economy/economy.cpp`, `tests/game/economy/economy_tests.cpp`,
  `CMakeLists.txt`; поля/константы в `script_fun.hpp`.
- **Scope:** `EconomyConfig` с дефолтами `3000/3000/1/1/0`, `war_delta_win{0}`;
  `faction_control_percent`; четыре бюджетные функции §2.3 с точным порядком
  ГСЧ; константы типов/подтипов; счётчики в `ScriptFunState`/`PlanetInfo`;
  `is_main_pirate_planet`.
- **Тесты:** дефолты; `faction_control_percent` (2 из 4 → 50, `custom_faction`
  исключается, `total = 0` → 0); для каждого бюджета — ручной эталон
  `remap_clamped(next_random_unit_float(...))`, потолки `500000/600000/800000/
  900000`, `MoneyPercent` `100/200/0`; пиратская/коалиционная ветки воина;
  одинаковый `seed` — одинаковый результат и одинаковое число бросков.
- **Разблокирует:** паритет бюджетов и подготовку полей; биндинги ещё
  отсутствуют, `Buy*` остаются непортированными.

### B2 — `ShipRefit` (дешёвая оболочка)

- **Файлы:** `script_fun.cpp` (регистрация + `sf_ship_refit`).
- **Scope:** `require_min_argc(...,1)`, `av[0]=0`; при `argc>3` —
  `SetMoney`-кламп `0..100000000`; `BuyEquipmentAtLocation(True)` — явный no-op
  с комментарием; при `argc>2` — поднять `inventory[0]`/`equipped_hull`
  `weight`/`hull_points` до `av[2]`; `RefreshDerivedStats(True)` — no-op;
  `av[0]=1`. `nil`-корабль — исключение (`require_ship`), как разыменование в
  оригинале.
- **Тесты:** `av[0]=1`; деньги растут только если аргумент больше и клампятся
  сверху; `weight`/`hull_points` растут только вверх; `call` записан; `nil` —
  исключение; две `отсечки` (деньги отдельно от корпуса).
- **Разблокирует:** 20 живых вызовов `ShipRefit` без фабрики. Расхождение —
  отсутствие `BuyEquipmentAtLocation`/`RefreshDerivedStats` — фиксируется в
  комментарии и в отчёте среза.

### B3 — `BuyPirate` / `BuyWarrior` / `BuyTransport`

Срез делится на два подшага (внутри B3, без переименования фаз):

**B3.0 — фабрика корабля от планеты (предусловие).**
`create_ship_at_planet` + `create_and_equip_*` в `buy_ship.cpp`: корпус,
топливо, двигатель, крюк/оружие/радар по слотам. Размеры берутся из
`HullBaseSize`/`FuelTanksBaseSize`/`EngineBaseSize`/`RadarBaseSize`/
`CargoHookBaseSize` и `EquipmentSizeFactors` (§1.2 п. 7). До загрузчика
`Main.dat` допустим явный fallback-конфиг размеров в `EconomyConfig`, помеченный
как расхождение; `SelectHullSeries` → `hull_series = -1` (как `CreateHull`)
либо минимальная детерминированная замена. Слоты — прямой счётчик слотов
корпуса (`GetSlotCount` пока нет) с fallback на `DefaultHullSlotCounts`
(`aConst.pas:1111`). `TrainSkillsAutomatically`/`RefreshDerivedStats` —
no-op до появления модели навыков/статов.

**B3.1 — биндинги.**
- **Файлы:** `buy_ship.cpp`, `script_fun.cpp`, `script_fun.hpp`, `economy.*`.
- **Scope:** `BuyPirate`/`BuyWarrior`/`BuyTransport` по §3.2-3.4, включая
  счётчики (`pirate_count`/`pirate_clan_count`, `transport_count`/
  `home_transport_count`, `days_since_last_npc_ship_spawn = 0`), ранги по
  `player_rank`/`player_pirate_rank`, отношения, подтипы.
  `BuyEquipmentAtLocation` — явный no-op (или частичная покупка, если к этому
  моменту появится магазин); это документированное расхождение.
- **Тесты:** бюджет/тип/владелец/`planet`/`star`/`pilot_race`/`money` из
  фиксированного seed; `BuyTransport` kind `0→3,1→4,2→5,прочее→0` и
  `MoneyPercent` только при 4 аргументах; счётчики меняются ровно на
  ожидаемое; `nil`-планета → результат `0`, `random_state` не меняется;
  детерминизм двух прогонов; `SF_BuyPirate` не оставляет
  `is_main_pirate_planet = false`.
- **Разблокирует:** 41 живой вызов (`BuyTransport` 18 + `BuyPirate` 16 +
  `BuyWarrior` 7) как «скелетные», но с точной экономикой и идентичностью.

### B4 — `BuyRanger`

- **Файлы:** `buy_ship.cpp`, `script_fun.cpp`.
- **Scope:** `TRanger.InitializeAtPlanet` (§3.5): карьера (`career_status`,
  `preferred_career`, `base_nodes`, `eminent_progress`), навыки, имя, корпус/
  экипировка, `BuyEquipmentAtLocation` ×4 (no-op/частично), отношения,
  `quests`, `place_in_rating`. `Inc(home_ranger_count)` до бюджета, потолок
  `500000`, `DaysSinceLastNpcShipSpawn = 0`.
- **Тесты:** ветка `CurrentTurn < 300` (0 бросков) vs `>= 300` (1 бросок);
  бюджет/потолок/`MoneyPercent`; `career_status` и `base_skills` из
  фиксированного seed; `home_ranger_count` +1; отношения к планете/кораблям/
  рейнджерам; `quests` создан; детерминизм.
- **Разблокирует:** единственный живой вызов `BuyRanger`.

### Что принципиально не моделируется сейчас

- Точные `HullSeriesDefinitions`/`SelectHullSeries`, `WeaponInfos`,
  `EquipmentInventionIndices`, `PlanetEquipmentOfferQuotas` — нет таблиц.
- `BuyEquipmentAtLocation` целиком (оценка/покупка/экипировка/оптимизация) —
  нет слотов, оценок и цен.
- `RefreshDerivedStats` (`Speed`/`Strength`/`Wealth`) и
  `RefreshRangerStrengthStats`/`RefreshRangerWealthStats` — нет ростера и
  статов.
- `TrainSkillsAutomatically`, `RefreshCurrentStanding`, `GainExperience`,
  `SelectUniqueName` по всему ростеру — нет соответствующих моделей.
- Точный `Aggression := SeededRandomIntRange(..., Seed*CurrentTurn)` — в
  `ShipInfo` нет `Seed`.

Всё перечисленное — либо документированное расхождение в отчёте среза, либо
отдельная задача (магазин/конфиг предметов/ростер), не часть B1..B4.

---

## 6. Тест-план и чек-лист интеграции

### 6.1 Детерминированные тесты

- **Экономика (`economy_tests`):** дефолты `3000/3000/1/1`, `war_delta_win=0`;
  `faction_control_percent`; четыре бюджета с фиксированным `seed` и ручным
  эталоном; потолки; `MoneyPercent`; ветки воина; число/порядок бросков ГСЧ.
- **`ShipRefit`:** `av[0]=1`; рост денег/корпуса только вверх; кламп
  `0..100000000`; `nil` — исключение.
- **`Buy*`:** бюджет/тип/владелец/`star`/`planet`/`pilot_race`/`money`;
  kind/subtype; счётчики; `nil`-планета; `IsMainPiratePlanet` не протекает;
  два прогона с одним seed равны, с разным — нет.
- **Adversarial:** пустой `stars` → `faction_control_percent = 0`; `MoneyPercent
  = 0/200`; `BuyTransport` с 2 и 4 аргументами; `ShipRefit` без второго/третьего
  аргумента.

### 6.2 Чек-лист интеграции

- `srhd_game_economy` — STATIC, только STL; подключён к `srhd_game_script_fun`.
- Поля экономики и константы — рядом с существующими (`script_fun.hpp:241-244`,
  `:805-824`), с комментариями-ссылками на `aGalaxy.pas`.
- Бюджетные помощники — только в `economy.cpp`; в `script_fun.cpp` не заводить
  второй набор формул.
- Биндинги — `record_call`, `require_min_argc`, `resolve_planet`/`require_ship` с
  той же `nil`-семантикой, что в оригинале.
- `ShipRefit` — верхний кламп `SetMoney` (в `ShipMoney` его нет).
- Новые тесты — в список запуска `script_fun_tests.cpp:4726+` (или отдельный
  `economy_tests`), прогон `ctest` (Release и ASan).
- Общие документы (`acceptance-status.md`, `d3x-*.md`) и `port/cpp` этим
  планом не меняются.

---

## 7. Риски

1. **Ростер рейнджеров отсутствует.** `MaxRangerWealth`/`AverageRangerCapital`/
   `BestRangerStrength` нельзя вывести; старт — константы `3000/3000/1/1`.
   Пока ростер не появится (генерация `Galaxy.Rangers` + `CalculateStrength/
   Wealth`), `Buy*` используют дефолты — это расхождение, не порт.
2. **Цены/слоты/серии оборудования.** Без `HullSeriesDefinitions`,
   `PlanetEquipmentOfferQuotas`, `EvaluateItem`/`EquipItem` нет ни точного
   корпуса, ни `BuyEquipmentAtLocation`; B3 даёт «скелетный» корабль.
3. **Детерминизм ГСЧ.** Каждый бюджет двигает `random_state` планеты; лишний
   или пропущенный бросок (например, ленивая ветка `CurrentTurn < 300` или
   второй `NextRandomUnitFloat` в `BuyWarrior`) ломает всё последующее. Тесты
   обязаны фиксировать число и порядок бросков.
4. **`Seed`/`Aggression`.** `Aggression` рейнджера использует `Seed*CurrentTurn`,
   а не `Galaxy.RandomState`; в `ShipInfo` нет `seed`. Либо добавить поле, либо
   документировать приближение.
5. **Save/загрузка.** `GalaxyState` хранит экономику и счётчики
   (`galaxy_state.hpp:66-69,83-90,105`), но `ScriptFunState` — отдельная модель.
   Нужно решить, кто источник истины (save или `ScriptFunState`), иначе
   значения разойдутся после load.
6. **`IsMainPiratePlanet`.** В порте это id в `ScriptFunState`, а не флаг
   планеты; `SF_BuyPirate` требует временного флага. Добавление
   `PlanetInfo::is_main_pirate_planet` — минимальное решение, но надо
   синхронизировать с `state.main_pirate_planet`.
7. **Кламп денег.** `SF_ShipRefit` использует `SetMoney` с верхним клампом
   `100000000`; `ShipMoney` его не имеет. Нужен общий сеттер, иначе `ShipRefit`
   и `ShipMoney` разойдутся.

---

## Открытые вопросы

- Где хранить экономику: в `ScriptFunState` (как поля рядом с `current_turn`)
  или в отдельном `economy::EconomyConfig` внутри состояния — и кто пишет туда
  значения при load (`GalaxyState` vs `ScriptFunState`)?
- Нужен ли «скелетный» B3 (hull + базовые предметы, `BuyEquipmentAtLocation`
  no-op) за флагом, или честнее держать `Buy*` отсутствующими до появления
  магазина/серий корпусов?
- `PlanetInfo::is_main_pirate_planet`: добавлять поле или временно обнулять
  `state.main_pirate_planet` (только если он равен handle планеты)?
- `Seed` корабля: добавить `ShipInfo::seed` ради точного `Aggression`/имён или
  документировать приближение?
- `faction_control_percent` при `Stars.Count = 0`: возвращать `0` (предложение)
  или бросать, как деление на ноль в оригинале?
- Размеры `HullBaseSize`/`FuelTanksBaseSize`/... : переносить fallback-константы
  в `EconomyConfig` или ждать загрузчика `Main.dat` и не делать B3.0 до него?
