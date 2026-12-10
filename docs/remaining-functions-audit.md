# Аудит оставшихся функций script-fun для корпуса миссий

## Как получены данные

Источник — вывод инструмента по реальному корпусу `scripts.pkg`:

```
/tmp/srhd-d-build/srhd_script_symbols /tmp/pkgx/DATA/scripts.pkg
containers 40
missing functions 52
missing variables 107
```

Счётчик рядом с функцией — число **живых вызовов** в этом корпусе (не
статических упоминаний). Ниже разобраны все 52 функции. Вердикты:

- **(a) дешёвая/верная сейчас** — логика тривиальна, нужны только уже
  существующие поля или небольшое поле в `ScriptFunState`/`ShipInfo`
  (`script_fun.hpp:276-889`);
- **(b) нужна смоделированная подсистема, дизайн уже есть** — назван doc;
- **(c) нужна симуляция/генерация/бой, которых ещё нет** и дизайна под них нет;
- **(d) вне области** — UI, экраны, рендер, мини-игры.

## Итоговые цифры

| Категория | Функций | Живых вызовов |
|---|---:|---:|
| (a) дешёвая сейчас | 25 | 145 |
| (b) блокирована дизайном | 14 | 170 |
| (c) блокирована неготовой симуляцией | 5 | 54 |
| (d) вне области (UI/экраны/мини-игры) | 8 | 48 |
| **Всего** | **52** | **417** |

Итого «дешёвых сейчас» — **25 функций / 145 вызовов**; заблокированных
(b + c + d) — **27 функций / 272 вызова**.

## Полная таблица (по убыванию живых вызовов)

| Функция | Живых вызовов | Вердикт |
|---|---:|---|
| `GameDateTxtByTurn` | 35 | **(a)** чистое `FormatGameTurnDate(turn)`; нужны только константы календаря/стартовой даты, полей нет |
| `MakeShipEnterStar` | 27 | **(b)** `orders-travel-design.md`: `order jump` + новые поля `transit_origin_star`, `movement_direction`, `last_docked_planet` |
| `OrderTakeOff` | 27 | **(b)** `orders-travel-design.md`: `OrderTakeoff` ставит `order=soTakeoff` и RNG-геометрию точки взлёта |
| `BuildListOfQuestPossibleLocations` | 26 | **(b)** `quest-locations-design.md` (+`planet-science-design.md`): кэш `StarDistances`, `KellerTargetStar`, dominator-заказы |
| `ShipFreeFlight` | 23 | **(c)** `NextDayLogic`/боевой AI не смоделированы |
| `ShipRefit` | 20 | **(b)** `buy-ship-design.md`: `BuyEquipmentAtLocation` + `RefreshDerivedStats` |
| `BuyTransport` | 18 | **(b)** `buy-ship-design.md`: `TPlanet.SpawnTransport` (генерация корабля) |
| `BuyPirate` | 16 | **(b)** `buy-ship-design.md`: `TPlanet.BuyPirate` (генерация + экономика) |
| `GetTalkType` | 16 | **(a)** поле `talk_type` (`Ord(TalkType)`) на `ScriptFunState` |
| `StateIs` | 16 | **(a)** имя состояния на привязке корабля (`script_state_name` в `ShipInfo`) |
| `GalaxyMoney` | 15 | **(c)** `ComputeScaled*Money(Owner)` считается из экономики владельца — её нет |
| `ShipCanJump` | 14 | **(b)** `ship-weapons-design.md` (+`orders-travel-design.md`): jump range/топливо/дистанции звёзд |
| `GetTalkShip` | 11 | **(a)** поле `talk_ship` (handle) на `ScriptFunState` |
| `StartVideo` | 10 | **(d)** проигрывание видео/экран |
| `PlayerQuestInProgress` | 9 | **(c)** списка квестов игрока (`GetPlayer.Quests`) нет |
| `ShipFace` | 9 | **(d)** портрет/ресурс-путь — экран/рендер |
| `StartTextQuest` | 9 | **(a)** очередь текст-квестов + переменная `GQuestStatus` |
| `DAddText` | 8 | **(d)** текст экрана диалога (ruins/talk/government) |
| `RangerBaseNodes` | 8 | **(a)** поле `base_nodes` у рейнджера |
| `BuyWarrior` | 7 | **(b)** `buy-ship-design.md`: `TPlanet.BuyWarrior` |
| `CreateABShip` | 7 | **(d)** аркадный бой (мини-игра) |
| `ExtremalTakeOff` | 7 | **(a)** флаг `script_takeoff_requested` (`bool`) |
| `ShipKillFactionInCurSystem` | 7 | **(a)** `CurrentSystemKills[4]`+`custom`; `RefreshCurrentStanding` — no-op |
| `BuyDomikExtremal` | 6 | **(b)** `buy-ship-design.md`: `SpawnDominatorShip` |
| `IsFilm` | 6 | **(d)** режим проигрывания (`map_mode_playback`) звёздной карты |
| `ShipWealth` | 6 | **(a)** кэш `wealth` (`TShip.Wealth`); пересчёт не нужен (`pirate-clan-design.md`) |
| `ScriptRun` | 5 | **(c)** запуск скрипта по имени (`Galaxy.Scripts`/script-host) не смоделирован |
| `StartRobots` | 5 | **(d)** планетарный бой роботов (мини-игра) |
| `OrderForsage` | 4 | **(b)** `orders-travel-design.md`: слот `afterburner` + `engine` |
| `ShipPartners` | 4 | **(a)** обход кораблей, у которых `partner == ship` |
| `TalkByAI` | 4 | **(a)** поле `talk_scripted` (`bool`) |
| `CapitalShipStats` | 3 | **(a)** поля hull `capital_ship`/`interceptors_enabled`/`energy`/`energy_max` |
| `GetAchievementHULL` | 3 | **(a)** инертное действие: запись/лог без игрового состояния |
| `GalaxyDiffLevels` | 2 | **(a)** массив `difficulty_levels[8]` + формула `(lvl+1)*50` |
| `GetAchievementCOALLITION` | 2 | **(a)** инертное действие (achievement) |
| `GetAchievementPIRATEWIN` | 2 | **(a)** инертное действие (achievement) |
| `GetRelationPlanet` | 2 | **(c)** `TPlanet.RelationToShip` не смоделирован |
| `OrderJumpHole` | 2 | **(b)** `orders-travel-design.md` (+`holes-constellations-design.md`): `OrderJumpHole(THole)` |
| `StartAB` | 2 | **(d)** аркадный бой (мини-игра) |
| `Terron` | 2 | **(a)** поле `terron_ship` (handle) на `ScriptFunState` |
| `BuyRanger` | 1 | **(b)** `buy-ship-design.md`: `TPlanet.BuyRanger` |
| `ConvertToABShip` | 1 | **(d)** аркадный бой (мини-игра) |
| `GetAchievementGIRLSHIRE` | 1 | **(a)** инертное действие (achievement) |
| `GetAchievementGIRLSQUEST` | 1 | **(a)** инертное действие (achievement) |
| `GetAchievementSHU` | 1 | **(a)** инертное действие (achievement) |
| `GetShipHomePlanet` | 1 | **(a)** `ShipInfo::home_planet` уже есть — чистый геттер |
| `Keller` | 1 | **(a)** поле `keller_ship` (handle) на `ScriptFunState` |
| `RuinsAllowModernization` | 1 | **(a)** поле `modernization_sponsor` (`bool`) у руин |
| `ShipChangeStar` | 1 | **(b)** `travel-simulation-design.md`: `TransferToStar` |
| `ShipCalcParam` | 1 | **(b)** `combat-stats-design.md`: `RefreshDerivedStats` |
| `ShipInCurScript` | 1 | **(a)** текущий скрипт привязки/флаг `current_script` |
| `ShipGroup` | 1 | **(a)** `ShipInfo::group` уже есть — чистый геттер |

## Рекомендуемый следующий срез

Порядок — по живому весу, всё в категории (a) или «(a) + одно поле».

1. **`GameDateTxtByTurn` (35)** — ровно `FormatGameTurnDate(turn)`. Нужна
   таблица стартовой даты/календаря (`aConst`/`aGalaxy`), состояние
   `ScriptFunState` не требуется. Самый дешёвый крупный выигрыш.
2. **`StateIs` (16)** — нужен `std::u16string script_state_name` в `ShipInfo`
   (имя последнего `ChangeState` для этой привязки); сравнение с аргументами.
3. **`GetTalkType` (16)** — `std::int32_t talk_type = 0` в `ScriptFunState`.
4. **`GetTalkShip` (11)** — `std::uint32_t talk_ship = 0` (handle) в
   `ScriptFunState`.
5. **`StartTextQuest` (9)** — `std::vector<QueuedTextQuest>` (name, success,
   failure, script) в `ScriptFunState`; запись `GQuestStatus`. Пустой вызов
   возвращает длину очереди.
6. **`ShipKillFactionInCurSystem` (7)** — `std::array<std::int32_t,4>
   current_system_kills` + `custom` в `ShipInfo`; `RefreshCurrentStanding` —
   no-op. `kind = -1` → `custom`, иначе индекс `0..3`.
7. **`ShipWealth` (6)** — `std::int32_t wealth = 0` в `ShipInfo` (кэш, как в
   оригинале; пересчёт не требуется).
8. **`ShipPartners` (4)** — обход `ScriptFunState::ships`, фильтр
   `partner == ship`; `ShipInfo::partner` уже есть. Аргумент `wanted` — индекс.
9. **`CapitalShipStats` (3) / `GalaxyDiffLevels` (2)** — поля hull
   `capital_ship`, `interceptors_enabled`, `energy`, `energy_max` и массив
   `difficulty_levels[8]` в `ScriptFunState`.
10. **`ShipGroup` (1), `GetShipHomePlanet` (1), `Keller`/`Terron` (1+2),
    `RuinsAllowModernization` (1), `ExtremalTakeOff` (1)** — чистые геттеры из
    существующих полей или одно поле (`keller_ship`, `terron_ship`,
    `modernization_sponsor`, `script_takeoff_requested`).

## Что выглядит подозрительно

- **Нулевых счётчиков в списке нет.** Инструмент печатает только живые вызовы,
  поэтому отсутствие функции в списке **не значит**, что она реализована — она
  могла просто не встречаться в этом корпусе (или вызываться из немиссионных
  скриптов). Проверять «реализовано/нет» нужно по реестру биндингов
  (`script_fun.cpp`), а не по отсутствию в отчёте.
- **`CurShip` — 965 живых обращений** как missing *variable* (не функция).
  Корпус почти везде адресует корабль через `CurShip`; это самый частый символ
  вообще, важнее любой отдельной функции.
- **`GQuestStatus` (27), `GABStatus` (7), `GRobotStatus` (19)** — переменные-
  спутники `StartTextQuest`/`StartAB`/`StartRobots`. Без них эти функции
  бессмысленны, хотя сами функции почти дешёвые (кроме мини-игр AB/PB).
- **`GameDateTxtByTurn` замыкает топ при 35 вызовах**, будучи чистым
  форматированием даты — очевидный дешёвый приоритет.
- **Крупнейшие «дорогие» кластеры:** ходовая симуляция
  (`ShipFreeFlight` 23 + `OrderTakeOff` 27 + `MakeShipEnterStar` 27 = 77) и
  генерация/экономика (`BuyTransport` 18 + `BuyPirate` 16 + `BuyWarrior` 7 +
  `BuyDomikExtremal` 6 + `BuyRanger` 1 + `ShipRefit` 20 = 68).
- **Кластер вне области** заметен по весу: AB (2+7+1) + PB (5) + `StartVideo`
  (10) + `ShipFace` (9) = 34 вызова, из них 8 функций категории (d). Их
  реализация не приближает прохождение корпуса миссий.
- **Achievements — 6 функций / 11 вызовов**, все инертные (нет игрового
  состояния); разумно закрыть их общим no-op/логом вместе с (a).
