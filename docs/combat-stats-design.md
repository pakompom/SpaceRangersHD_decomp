# Боевая статистика: навыки, статусы, статистика, truce и концовка

Проектный документ (read-only исследование, без изменений кода). Задача — разложить
кластер «боевые/корабельные статистики» на дешёвые полевые биндинги и на то, что
требует симуляции ходов/боя, и предложить порядок переноса. Код порта не менялся;
новый файл — только этот.

Ссылки на Pascal — по `SRHDW-release-2025-10-13/source`; номера строк в
`script/aScriptFun.pas`, `game/aShip.pas`, `game/aNormalShip.pas`,
`game/aRanger.pas`, `game/aPlayer.pas`, `game/aGalaxy.pas`,
`game/aGalaxyStruct.pas`, `game/aItem.pas`, `game/aConst.pas`, `GlobalsV.pas`.
Ссылки на порт — `port/cpp`.

## Что уже есть в порту

В порту уже есть два **чисто математических** боевых модуля, но они не привязаны
к кораблям и не читают поле корабля:

- `combat_status.cpp` — `CombatStatusEffects`, накопление/распад статусов
  (шок, кислота, магнит, блок оружия/дроидов, BW) и
  `apply_statuses_from_damage` (`src/game/combat/combat_status.cpp`).
- `weapon_damage.cpp` — `compute_weapon_damage`, `compute_shock_damage`,
  ремап/round-half-even/ГСЧ (`src/game/combat/weapon_damage.cpp`).

Это математика урона; **таблицы целей оружия/слотов, по-ходового боя и
привязки статусов к конкретному кораблю в порту нет**. `ShipInfo` не хранит
`Weapons[]`,`InterceptorTarget`, `Missiles`, `Order`, `CurrentStanding`.

Уже готовые биндинги этого кластера:

| Функция | Статус | Ссылка |
|---|---|---|
| `HullHP` | сделано в D26 | `script_fun.cpp:5756` |
| `HullDamage` (процент повреждения) | сделано в D18 | `script_fun.cpp:3699` |
| `ShipInFear` | сделано в D34 | `script_fun.cpp:3181` |
| `NoJump` | сделано в D35 | `script_fun.cpp:3298` |
| `NoLanding` | сделано в D35 | `script_fun.cpp:3276` |

Важно: бриф помечает `HullHP` как missing, но в текущем дереве он **уже
реализован** и покрыт тестом (`tests/game/script_fun/script_fun_tests.cpp:2877`).
`HullHP` возвращает **абсолютные** `THull.HullPoints` (`aScriptFun.pas:8873-8908`),
а не процент. Процент считает другой биндинг, `HullDamage`
(`aScriptFun.pas:1329-1343`, `100 - Round(HullPoints/Weight*100)`), и он тоже
уже есть. Поэтому предлагаемый в брифе «`HullHP` как `100*HullPoints/Weight`» —
это на самом деле `HullDamage`; смешивать их нельзя.

Готовые поля `ShipInfo` (`include/srhd/game/script_fun/script_fun.hpp`):

| Оригинал | Поле порта | Ссылка |
|---|---|---|
| `TShip.CurrentStar` | `star` (handle звезды) | `script_fun.hpp:358` |
| `TShip.CurrentPlanet` | `planet` (id планеты) | `script_fun.hpp:359` |
| `TShip.PartnerShip` | `partner` (handle, 0 = nil) | `script_fun.hpp:409` |
| `TNormalShip.PirateRank` | `pirate_rank` | `script_fun.hpp:411` |
| `TShip.RangerRelations[]` | `ranger_relations` | `script_fun.hpp:412` |
| `TNormalShip.Rank` / `RankPoints` | `rank` / `rank_points` | `script_fun.hpp:414-415` |
| `TNormalShip.PirateRankPoints` | `pirate_rank_points` | `script_fun.hpp:416` |
| `TShip.InFear` | `in_fear` | `script_fun.hpp:422` |
| `TShip.EnemyShip` | `enemy_ship` (handle, 0 = nil) | `script_fun.hpp:441` |
| `TShip.OwnerId` | `owner` | `script_fun.hpp:442` |
| `TShip.Speed` | `speed` | `script_fun.hpp:443` |
| `TShip.Inventory` / `GetHull` | `inventory` / `equipped_hull` | `script_fun.hpp:463-465` |
| `TStar.ControlFaction` | `StarInfo::control_faction` | `script_fun.hpp:550` |
| `TStar.Status.CustomFaction` | `StarInfo::custom_faction` | `script_fun.hpp:556` |

`ScriptFunState` уже держит `player_ship` (`:639`), `current_turn` (`:711`),
`in_prison`/`pirate_win_*` (`:738-740`), `no_jump` (`:716`). Звёзды и корабли
лежат общими векторами (`ships` `:616`, `stars` `:618`); «ростер звезды» —
производный (`StarShips` фильтрует `ship.star == star->handle`,
`script_fun.cpp:4077`), отдельного списка кораблей/ракет у звезды нет.

Чего нет и что понадобится кластеру:

- у `ShipInfo` нет `BaseSkills`, `CareerStatus`, счётчиков убийств, `HomePlanet`,
  `CreationTurn`, `TradeLossBalance`, `ContrabandProfit`, `TruceShip`;
- у `StarInfo` нет `Battle`/`Status.Battle`;
- нет `CurrentStanding`, `Order`/`OrderTarget`, `TRuins.FlyToStar`,
  `Galaxy.KellerTargetStar`, таблицы `Weapons[]`/ракет/интерсепторов;
- нет конфигурации хрупкости корпуса (`HullFragilityByType`,
  `HullLevelStats`, `HullFragilityByOwner`, `HullSeriesDefinitions`) —
  в `game/config` есть только `micro_module`, `weapon_info`, `names`;
- нет цикла `NextDay`, поэтому `TNormalShip.NextDay`/`TStar`-бой не
  воспроизводимы.

## Кластер функций

«Живых» — из брифа. «Поле» = чтение/запись сохранённого поля; «матем» = чистая
арифметика по полям; «симуляция» = нужен бой/ход/ростер/заказы.

| Функция | Живых | Что читает/пишет | Вердикт |
|---|---:|---|---|
| `ShipSkill` | 41 | `Ship.BaseSkills[0..5]`; для `*Cur` — `GetEffectiveSkillLevel` | поле + частичная матем |
| `TruceBetweenShips` | 32 | `PartnerShip`, `EnemyShip`, `TruceShip`, отношения, оружие/ракеты/заказы/ростер | в основном симуляция; есть дешёвое подмножество |
| `EndGame` | 19 | `GameEndReason`, `RequestedScreenId`, `RecordPlayerResult`, экраны | поле-флаг (эффект — UI) |
| `HullHP` | 4 | `THull.HullPoints`, `Weight` | **уже сделано (D26)** |
| `ShipStatus` | 9 | `TRanger.CareerStatus[Index]` | поле |
| `ShipStatistic` | 8 | счётчики `TNormalShip`/`TPlayer`, `HomePlanet`, `CreationTurn`, `CalculateMass` | в основном поле; `10/12` — движок |
| `AutoBattle` | 6 | глобал `PendingPlayerFollowTarget` | поле-флаг (эффект — бой) |
| `StarBattle` | 4 | `TStar.Battle` (`Byte`) | поле |
| `StarEnemyThreatLevel` | (если есть) | фракции, `Star.Ships`, `CurrentStanding`, `OrderTarget`, `TRuins.FlyToStar`, `KellerTargetStar` | симуляция |
| `HullDamageSuspectibility` | — | `THull.GetFragilityFactor` + таблицы конфигурации | матем + конфиг |
| `ShipInFear` | done | `TShip.InFear` | готово |
| `NoJump`/`NoLanding` | done | `TPlayer.NoJump`, `TPlanet/TRuins.NoLanding` | готово |

## Дешёвый верный набор

### `ShipSkill` (`aScriptFun.pas:7541-7580`)

Строковые ключи мапятся на `TPilotSkill` (`aShip.pas:62-70`):
`Accuracy`0, `Mobility`1, `Technical`2, `Trader`3, `Charm`4, `Leadership`5.
`*Cur` — тот же индекс, но чтение через `GetEffectiveSkillLevel`.

- База (`aScriptFun.pas:7573`): `Ship.BaseSkills[Byte(Skill)]`, поле `Byte`.
- Запись (`:7574-7578`): `BaseSkills[Skill] := Max(0, Min(6, Value))`.
- `Current` (`:7572`): `GetEffectiveSkillLevel` (`aShip.pas:13178-13314`)
  = `BaseSkills` + поправки эффектов здоровья + `GetTotalStatBonus(bonSkillN)`,
  клампится 0..6.

В порту нет ни `base_skills`, ни `IsHealthEffectActive`. Дешёвая честная часть —
**базовые навыки** (чтение/запись с клампом 0..6). `*Cur` можно сделать
частично: `clamp(base + total_stat_bonus(bonSkillN), 0, 6)`, где бонус берётся
из `ship.stat_bonus` плюс существующих `equipment_stat_bonus` по инвентарю,
без эффектов здоровья и магнитного статуса. Это надо явно пометить как
расхождение; полностью честный `*Cur` без health/combat-status невозможен.

### `ShipStatus` (`aScriptFun.pas:7874-7887`)

Только объект `TRanger`; читает `Ranger.CareerStatus[Index]` и, если есть 3-й
аргумент, пишет `av[3]` без клампа. `CareerStatus` — `array[0..2] of Byte`
(`aRanger.pas:49`) в порядке `rcTrader/rcPirate/rcWarrior`. `TPlayer` — наследник
`TRanger` (`aPlayer.pas:61`), поэтому игрок тоже подходит.

Дешёво: добавить `std::array<std::uint8_t,3> career_status{}` и гейт
`ship.type_id == k_ship_type_ranger`. Оригинал не проверяет `Index` (Byte
присваивается из `Integer` без проверки, `:7884`) — порт должен решить явно:
бросать ошибку вне 0..2 или повторять небезопасное поведение (см. риски).

### `ShipStatistic` (`aScriptFun.pas:1898-1995`)

`Obj is TNormalShip` (типы `stRanger/stTransport/stPirate/stWarrior`,
`aNormalShip.pas`; **не** `TKling`/`TTranclucator`, `aKling.pas:9`,
`aGalaxyStruct.pas:12-17`), для `kind` 10/11 допускается любой `TShip`
(`:1913-1914`). Поля — `aNormalShip.pas:23-37`, `aShip.pas` (`CreationTurn`,
`HomePlanet`, `CalculatedMass`):

| kind | Поле | Вердикт |
|---:|---|---|
| 0..6 | `TotalShipKillCount`, `PirateKillCount`, `DominatorKillCount`, `LiberatedSystemCount`, `CivilianKillCount`, `MilitaryKillCount`, `RangerKillCount` | поле |
| 7 | `TPlayer.BlackHoleKillCount` (только игрок) | поле на состоянии |
| 8 | `TPlayer.HyperspaceKillCount` (только игрок) | поле на состоянии |
| 9 | `TradeLossBalance` | поле |
| 10 | `HomePlanet` (чтение+запись; при записи переселяет `Warriors`) | поле + не моделируется `Warriors` |
| 11 | `CreationTurn` | поле |
| 12 | `NormalShip.CalculateMass` (`aShip.pas:5955-5974`) | нужен `CargoFreeSpace`/`THull.CalculateMass` |
| 13 | `ContrabandProfit` | поле |

Значения по умолчанию у `TNormalShip.Create` — нули
(`aNormalShip.pas:88-103`); `HomePlanet`/`CreationTurn` в `TShip` — ссылка/ход.
`7/8` читаются только когда `GetPlayer = NormalShip` (`:1960-1971`).

### `StarBattle` (`aScriptFun.pas:8374-8386`)

`Star.Battle` — `Byte` (`aGalaxy.pas:37`, свойство `:634`), у нила 0. Чистое
поле: добавить `StarInfo::battle` и биндинг «прочитать». Семантика поля
(бой в системе) создаётся движком; порт хранит только значение.

### `AutoBattle` (`aScriptFun.pas:891-896`)

Пишет глобал `PendingPlayerFollowTarget: TShip` (`aRanger.pas:171`), который
движок читает в `ProcessPendingPlayerFollowTargeting` (`aRanger.pas:835-863`)
и при `TruceWithShip` обнуляет (`aShip.pas:5269`). В порту это можно хранить
как `ScriptFunState::pending_player_follow_target` (handle, 0 = nil): биндинг
честен как **запись состояния**, но эффекта (следование/наведение) нет.

### `EndGame` (`aScriptFun.pas:10995-11010`)

С аргументом: `GameEndReason := av[1]`, `RequestedScreenId := screenGameEnd (27)`,
`RequestClose(1)`. Без аргумента: `ScoreScreen.RecordPlayerResult(GetPlayer<>nil)`,
`AboutScreen.ReturnToScores := True`, `RequestedScreenId := screenAbout (31)`,
`RequestClose(1)`. Значения экранов — `GlobalsV.pas:28-55`.

Дешёво и честно как **состояние**: `game_end_reason`, `requested_screen`
(0 = `screenNone`, 27/31), флаг `about_return_to_scores`. Запись очков и
`RequestClose` не имеют аналога в порте и будут no-op; это надо зафиксировать.

### `HullDamageSuspectibility` (`aScriptFun.pas:8911-8925`)

`Round(Hull.GetFragilityFactor([TDamageKind(av[2])]) * 100)`.
`THull.GetFragilityFactor` (`aItem.pas:2392-2426`) — это
`HullFragilityByType[HullType] *
HullLevelStats[TechLevel].Fragility[DamageClass] *
HullFragilityByOwner[DamageClass, OwnerId]`, дальше множители
`PirateBuilt`, `MicroModule`, `SpecialModule`, `ExtraSpecials`, `HullSeries`.
Таблицы — `aConst.pas:1458-1464,1512`; классификация флагов —
`ClassifyWeaponDamageFlags` (`aConst.pas:3313`).

В порту есть поля корпуса (`hull_type`, `hull_series`, `level`,
`micro_module_index`, `special_module_index`, `pirate_built`, `owner`,
`extra_specials`; `script_fun.hpp:271-330`), но **нет самих таблиц хрупкости**
и `HullFragilityByOwner/HullSeriesDefinitions`. Без конфигурации это не
воспроизводимо; чистая формула подходит для отдельного модуля после загрузки
конфигурации (см. ниже).

## `TruceBetweenShips` / `TruceWithShip`

### Что делает оригинал

`SF_TruceBetweenShips` (`aScriptFun.pas:11354-11371`) разрешает пары через
`PartnerShip`:

- `Partner1 = Ship1.PartnerShip`, `Partner2 = Ship2.PartnerShip`;
- если у обоих есть партнёры и они враги — `Partner1.TruceWithShip(Partner2)`;
- если `Partner1` и `Ship2` враги — `Partner1.TruceWithShip(Ship2)`;
- если `Ship1` и `Partner2` враги — `Ship1.TruceWithShip(Partner2)`;
- всегда `Ship1.TruceWithShip(Ship2)`.

`TShip.TruceWithShip` (`aShip.pas:5265-5310`) делает:

1. обнуление `PendingPlayerFollowTarget`, если это Self/аргумент;
2. **взаимный** сброс `EnemyShip`: `if EnemyShip = Ship then nil` и
   `if Ship.EnemyShip = Self then nil`;
3. `Self.TruceShip := Ship`; и **только если аргумент — игрок**, ещё
   `GetPlayer.TruceShip := Self` (то есть `TruceShip` в общем случае
   **не взаимный** — выставляется на вызывающем, плюс обратный только игроку);
4. сброс целей оружия Self и аргумента по этому кораблю (`Weapons[].Target`);
5. сброс интерсепторов (`InterceptorTarget`, `ClearIncomingInterceptors`);
6. отношения рейнджеров: если `Self` — рейнджер и `Ship.RelationToRanger(Self) < 10`,
   `Ship.ChangeRelationToRanger(Self, 10)`; если `Ship` — рейнджер,
   `Self.ChangeRelationToRanger(Ship, 30)`;
7. отмена заказа `soFollowShip` на партнёра + `NextDay` и `RefreshDerivedStats`;
8. `ClearCombatStatusSourceReferences` у обоих;
9. сброс `RaidPressure` у пиратов;
10. обход `CurrentStar.Ships`: партнёры Self/аргумента и `TTranclucator` с
    `OwnerShip` Self/аргумента рекурсивно мирятся;
11. обход `CurrentStar.Missiles`: ракеты, летящие в аргумент/от него, теряют цель.

`RelationToRanger`/`ChangeRelationToRanger` — методы `TRanger`
(`aRanger.pas:1929-1967`); индекс — `Galaxy.Rangers.IndexOf(Ranger)`, значение
хранится в `RangerRelations` (`Byte`, 0..100), положительное изменение
усиливается харизмой рейнджера, а `< 10` может выставить `EnemyShip`.

### Что порт может смоделировать точно

- `nil`-аргументы и `nil`-партнёры (тихо ничего не делать);
- обнулить `Ship1.enemy_ship`, если он указывает на `Ship2`, и наоборот;
- добавить `truce_ship` (handle, 0 = nil) и выставить `Self.TruceShip`
  (у вызывающего; обратно — только если аргумент это `player_ship`);
- при желании — партнёрские вызовы `SF_TruceBetweenShips` (они сводятся к тем
  же операциям, партнёры уже есть в `ShipInfo::partner`);
- обнулить `pending_player_follow_target`, если он совпал.

### Что порт не может без движка

- цели оружия/ракет и интерсепторов — нет таблиц `Weapons[]`, `Missiles`,
  `InterceptorTarget`;
- заказы `soFollowShip` и `NextDay`/`RefreshDerivedStats` — нет модели заказов
  и хода;
- рекурсию по `CurrentStar.Ships` для `TTranclucator` — нет типа
  транклукатора/`OwnerShip`;
- боевые статусы (`ClearCombatStatusSourceReferences`) — модуль статусов есть,
  но не привязан к кораблю;
- `RaidPressure` пиратов;
- отношения рейнджеров **в исходном индексе**: в порту нет `Galaxy.Rangers`,
  поэтому нельзя вычислить `Galaxy.Rangers.IndexOf`. `ranger_relations` в порте
  индексируется тем числом, что передал скрипт (`script_fun.cpp:3863-3884`);
  для bump'а нужен канонический индекс, которого нет. Вариант — индексировать
  по `ship.id`/handle и зафиксировать расхождение, либо отложить bump.

Рекомендация: сделать **сокращённое верное подмножество** `TruceBetweenShips`:
`nil`-гейты, взаимный сброс `EnemyShip`, `truce_ship` (с игровым обратным
правилом), партнёрские пары. Bump отношений и всё, что требует оружия/ракет/
заказов/ростера, — отложить и явно задокументировать. Если нужен bump — только
редуцированный (по стабильному id рейнджера) с пометкой расхождения.

## Что требует симуляции

- `StarEnemyThreatLevel` (`aScriptFun.pas:9948-10002`): читает
  `Star.ControlFaction`, `Star.Status.CustomFaction`, `Star.Battle`,
  `Galaxy.KellerTargetStar` (`aGalaxy.pas:249`), `Star.Ships`
  (`aGalaxy.pas:627`), `Ship.CurrentStanding` (`aGalaxyStruct.pas:24-31`),
  `Ship.CurrentPlanet.OwnerId`, `Ship.OrderTarget` (`aShip.pas:167`) и
  `TRuins.FlyToStar` (`aRuins.pas:35`), а также `Star.StarDistances`. В порту
  нет `CurrentStanding`, `OrderTarget`, `FlyToStar`, `KellerTargetStar`;
  дистанции есть как helper (`script_fun.cpp:630`), но этого мало. **Отложить.**
- `ShipStatistic` kind 12 (`CalculateMass`): нужны `CargoFreeSpace`
  (`aShip.pas:109`), `THull.CalculateMass` (`aItem.pas:2384`), артефакты/
  статбонусы/эффекты. **Отложить.**
- `ShipStatistic` kind 10 (переселение `TWarrior` в `HomePlanet.Warriors`):
  запись `home_planet` дешёвая, а список `Warriors` не моделируется.
- Остаток `TruceWithShip`: оружие, ракеты, интерсепторы, заказы, ход,
  транклукаторы, боевые статусы.
- `HullDamageSuspectibility`: нужна загрузка таблиц хрупкости/серий/уровней.
- Эффекты `AutoBattle` и `EndGame`: наведение/следование и смена экрана/очки —
  UI/бой, а не поле.

## Предлагаемый дизайн порта

Поля, которые стоит добавить (имена условные):

`ShipInfo`:

| Поле | Тип | Оригинал |
|---|---|---|
| `base_skills` | `std::array<uint8_t,6>` | `TShip.BaseSkills` (`aShip.pas:127`) |
| `career_status` | `std::array<uint8_t,3>` | `TRanger.CareerStatus` (`aRanger.pas:49`) |
| `total_ship_kill_count`, `pirate_kill_count`, `dominator_kill_count`, `liberated_system_count`, `civilian_kill_count`, `military_kill_count`, `ranger_kill_count` | `int32` | `aNormalShip.pas:23-37` |
| `trade_loss_balance`, `contraband_profit` | `int32` | `aShip.pas:131,133` |
| `creation_turn` | `int32` | `TShip.CreationTurn` (`aShip.pas:112`) |
| `home_planet` | `uint32` (handle) | `TShip.HomePlanet` (`aShip.pas:98`) |
| `truce_ship` | `uint32` (handle, 0 = nil) | `TShip.TruceShip` |

`StarInfo`:

| Поле | Тип | Оригинал |
|---|---|---|
| `battle` | `int32` (в оригинале `Byte`) | `TStar.Status.Battle` (`aGalaxy.pas:37`) |

`ScriptFunState`:

| Поле | Тип | Оригинал |
|---|---|---|
| `game_end_reason` | `int32` | `GameEndReason` |
| `requested_screen` | `int32` (0/27/31) | `RequestedScreenId` (`GlobalsV.pas:204-216`) |
| `about_return_to_scores` | `bool` | `AboutScreen.ReturnToScores` |
| `pending_player_follow_target` | `uint32` (handle) | `PendingPlayerFollowTarget` (`aRanger.pas:171`) |
| `black_hole_kill_count`, `hyperspace_kill_count` | `int32` | `TPlayer.*` (`aPlayer.pas:66-67`) |

Константы: `k_screen_game_end = 27`, `k_screen_about = 31`,
`k_ship_type_transport = 2`, `k_ship_type_warrior = 4` (для распознавания
`TNormalShip`), индексы навыков/карьер.

### Рекомендуемый первый D-срез (D39-A, чистые поля)

Один последовательный коммит в `script_fun.cpp/.hpp`:

1. `ShipSkill` — базовые навыки (чтение/запись, кламп 0..6) + ключи
   `Accuracy..Leadership`; `*Cur` — редуцированно (база + статбонусы, без
   health/status) с комментарием-расхождением.
2. `ShipStatus` — `career_status` + гейт `stRanger`, решение по `Index`.
3. `ShipStatistic` — дешёвые `0..9,11,13`; `7/8` только для игрока;
   `10` — только чтение/запись `home_planet` (без `Warriors`).
4. `StarBattle` + `StarInfo::battle`.
5. `EndGame` — `game_end_reason`/`requested_screen`/`about_return_to_scores`.
6. `AutoBattle` — `pending_player_follow_target`.

### Второй D-срез (D39-B, truce-подмножество)

`TruceBetweenShips` в объёме «взаимный `EnemyShip` + `truce_ship` + игровое
обратное правило + партнёрские пары». Всё остальное — отложить.

### Отложить

- `StarEnemyThreatLevel` (нужны standing/order/flyto/Keller/ростер);
- `HullDamageSuspectibility` — сначала отдельный модуль/конфиг хрупкости,
  потом тонкая привязка;
- `ShipStatistic` `12` (`CalculateMass`) и `10`-часть `Warriors`;
- полный `TruceWithShip` (оружие/ракеты/интерсепторы/заказы/ход/транклукаторы/
  боевые статусы);
- любые эффекты `AutoBattle`/`EndGame` (наведение, смена экрана, очки).

## План тестов (детерминированные)

Стиль — `tests/game/script_fun/script_fun_tests.cpp` (например
`test_rank_and_pirate_status`, `:3788`). Все новые кейсы — в том же файле.

- `ShipSkill`: по умолчанию все 0; запись `3` → чтение `3`; запись `9` → `6`;
  запись `-1` → `0`; ключи `Accuracy/Mobility/Technical/Trader/Charm/Leadership`
  и их `*Cur`; неизвестный ключ — ошибка; `*Cur` возвращает `0..6`.
- `ShipStatus`: `stRanger` читает/пишет `career_status[1]`; не-рейнджер
  бросает ошибку; `Index = 3` — зафиксировать выбранное поведение (ошибка).
- `ShipStatistic`: round-trip `0..9,11,13`; `7/8` только для игрока (для
  не-игрока — 0); `10` читает/пишет `home_planet`; `12` — отложен (ожидаемая
  ошибка/0 по решению); неизвестный `kind` — ошибка.
- `StarBattle`: по умолчанию 0; запись поля (через состояние/создатель) →
  чтение; `StarBattle(0)` → 0.
- `EndGame`: `EndGame(5)` → `game_end_reason = 5`, `requested_screen = 27`;
  `EndGame()` → `requested_screen = 31`, `about_return_to_scores = true`,
  `RecordPlayerResult` — no-op.
- `AutoBattle`: `AutoBattle(ship)` → `pending_player_follow_target = handle`;
  `AutoBattle(0)` → 0.
- Truce (D39-B): два корабля с взаимным `enemy_ship` → после вызова оба 0 и
  `truce_ship` вызывающего = аргумент; если аргумент — игрок, у игрока
  `truce_ship` = вызывающий; `nil`/`nil` не падает; если `enemy_ship` был
  третьим — не трогаем; партнёрские пары.
- `HullDamageSuspectibility`: при отсутствии конфигурации — 0/ошибка (после
  появления модуля — табличные значения).

## Порядок интеграции

- [ ] Добавить в `script_fun.hpp` константы экранов/типов, поля `ShipInfo`/
      `StarInfo`/`ScriptFunState` (таблицы выше).
- [ ] D39-A: `ShipSkill` (база + редуцированный `*Cur`), `ShipStatus`,
      `ShipStatistic` (`0..9,11,13`, `7/8`, `10`-поле), `StarBattle`,
      `EndGame`, `AutoBattle`.
- [ ] Тесты D39-A; прогнать `script_fun_tests` и `ctest` (Release и ASan, как
      в D37/D38).
- [ ] D39-B: сокращённый `TruceBetweenShips` + тесты; зафиксировать
      расхождения (`TruceShip` не взаимный, кроме игрока; отношения/оружие/
      ракеты/заказы не трогаются).
- [ ] Отдельный standalone-модуль для чистой математики хрупкости
      (`Hull.GetFragilityFactor`) **до** привязки `HullDamageSuspectibility`:
      сначала таблицы в `game/config` (по образцу `micro_module`/`weapon_info`),
      затем биндинг.
- [ ] `StarEnemyThreatLevel` — только после появления `CurrentStanding`,
      `OrderTarget`, `FlyToStar`, `KellerTargetStar` и роста кораблей звезды.
- [ ] Зафиксировать известные расхождения: `*Cur` без health/status;
      `EndGame` не пишет очки/не закрывает экран; `AutoBattle` без наведения;
      truce без оружия/ракет/заказов; `ShipStatistic 12` и `10`-`Warriors`
      отложены.
- [ ] Правки дешёвых биндингов — **одна последовательная серия** в
      `script_fun.cpp/.hpp`; чистая математика (`HullDamageSuspectibility`) —
      отдельным модулем и не блокирует D39-A/B.

## Риски и открытые вопросы

- `HullHP` уже есть и возвращает абсолютные `HullPoints`; бриф описывает его
  как «`100*HullPoints/Weight`», что на самом деле `HullDamage` (тоже есть).
  Нужно подтвердить, что менять `HullHP` не требуется.
- `ShipSkill *Cur`: health-эффекты и магнитный статус в порту не моделируются.
  Принимать редуцированное значение или возвращать базовое? Нужно решение.
- `ShipStatus`: оригинал не проверяет `Index` (Byte без клампа). Бросать
  ошибку вне `0..2` или повторять небезопасное поведение?
- `ShipStatistic`: как определять `TNormalShip` при `type_id = 0` по умолчанию?
  Ввести явный признак `is_normal_ship` или считать все корабли, кроме
  `stKling`/`stTranclucator`?
- `TruceShip`: подтвердить, что нужен именно односторонний `truce_ship` плюс
  обратный только игроку (как в оригинале), а не «взаимный».
- Отношения рейнджеров: в порту нет `Galaxy.Rangers`, поэтому
  `RelationToRanger(IndexOf)` не воспроизводим. Редуцировать по id или
  отложить bump?
- `EndGame`/`AutoBattle` без UI/боя — достаточно ли хранить поля, или их
  лучше отложить до появления соответствующих подсистем?
- `HullDamageSuspectibility`: где хранить `HullFragilityByType/HullLevelStats/
  HullFragilityByOwner/HullSeriesDefinitions` и `ClassifyWeaponDamageFlags`?
  Нужен отдельный конфиг-загрузчик, аналогичный `micro_module`/`weapon_info`.
