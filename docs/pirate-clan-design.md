# Пиратский клан: ранги, тюрьма, статус и покупка кораблей

Проектный документ (read-only исследование, без изменений кода). Задача — разложить
кластер «пиратский клан» на дешёвые полевые биндинги и на то, что требует
экономики/симуляции ходов, и предложить порядок переноса. Код порта не менялся;
новый файл — только этот.

Ссылки на Pascal — по `SRHDW-release-2025-10-13/source`; номера строк в
`script/aScriptFun.pas`, `game/aNormalShip.pas`, `game/aPirate.pas`,
`game/aRanger.pas`, `game/aPlanet.pas`, `game/aGalaxy.pas`, `game/aConst.pas`.

## Что уже есть в порту

`ScriptFunState`/`ShipInfo` (`port/cpp/include/srhd/game/script_fun/script_fun.hpp`)
уже держат большую часть нужного «полевого» состояния, но не все поля кластера.

| Оригинал | Поле порта | Ссылка |
|---|---|---|
| `TNormalShip.PirateRank` | `ShipInfo::pirate_rank` | `script_fun.hpp:399` |
| `Ship.OwnerId` | `ShipInfo::owner` (`k_owner_pirate = 7`) | `script_fun.hpp:219,424` |
| `Ship.PartnerShip` / `PartnershipDaysRemaining` | `partner` / `partnership_days` (D21) | `script_fun.hpp:397-398` |
| `Ship.EnemyShip` | `enemy_ship` (D29) | `script_fun.hpp:423` |
| `Ship.CurrentStar` / `DockedTo` / `TRuins` | `star`, `docked_to`, `is_ruins` | `script_fun.hpp:345,378,381` |
| `TShip.Wealth` | поля нет | — |
| `TGalaxy.PirateClanCount` / `PirateCount` | `pirate_clan_count` / `pirate_count` | `script_fun.hpp:691-692` |
| `TPlanet` главного пиратского мира | `main_pirate_planet` (id) | `script_fun.hpp:667` |
| `TGalaxy.CurrentTurn` | `current_turn` | `script_fun.hpp:673` |
| `TPlayer.PirateClanReal` | `pirate_clan_real` | `script_fun.hpp:698` |

Уже перенесены два биндинга:

- `RaisePirateRank` — пишет `ShipInfo::pirate_rank`, явная запись не клампится,
  автоинкремент стоит на семи (`script_fun.cpp:3110-3119`;
  `aScriptFun.pas:5474-5489`).
- `ShipInPirateClan` — для игрока читает `pirate_clan_real`, иначе
  `owner == oiPirate` (`script_fun.cpp:3121-3132`; `aScriptFun.pas:5451-5460`).

`ShipOwner` уже повторяет счётчики клана при смене владельца у `stPirate`
(`script_fun.cpp:2477-2505`; `aScriptFun.pas:7493-7523`), `ShipMoney` пишет
`Money` (`script_fun.cpp:2428-2435`; `aScriptFun.pas:2008`).

Важная деталь модели: в оригинале `TPlayer.PirateClanReal` — это **`Boolean`**
(`aPlayer.pas:111`, сброс в `False` на `:332`), а не номер клана. Порт хранит
`uint32` (`script_fun.hpp:698`) и пока никем не пишет; `ShipInPirateClan`
возвращает `Ord(...)`, то есть 0/1. Комментарий «номер клана» в D34 неточен —
это флаг.

## Кластер функций

Живые вызовы — из брифа; счётчики `RankPoints`/`NextRankPoints` помечены `?`,
если в брифе их не было. «Дешёвая» = чтение/запись поля или константы;
«экономика» = нужен спавн корабля/бюджет/ход.

| Функция | Живых | Что читает/пишет | Вердикт |
|---|---:|---|---|
| `ShipRank` | 9 | `TNormalShip.Rank` (`Byte`) | дешёвая |
| `ShipRankPoints` | ? | `TNormalShip.RankPoints` (`Word`), чтение+запись | дешёвая |
| `ShipNextRankPoints` | ? | `CoalitionRankPointThresholds[Rank]` | дешёвая |
| `ShipPirateRankPoints` | 14 | `TNormalShip.PirateRankPoints` (`Cardinal`), чтение+запись | дешёвая |
| `ShipNextPirateRankPoints` | 14 | `PirateRankPointThresholds[PirateRank]` | дешёвая |
| `PirateType` | 4 | `TPirate.PirateType` либо 0 | дешёвая |
| `ShipOnSidePirateClan` | — (в порту нет) | `OwnerId = oiPirate` | дешёвая |
| `ShipJoinsClan` | 2 | `TypeId`, `OwnerId`, `PirateClanCount/PirateCount`, `PirateClanReal` | дешёвая |
| `ShipInPrison` | 11 | `TPlayer.InPrison`, `TRanger/TPirate.PrisonTermRemaining`, `CurrentPlanet` | дешёвая |
| `ShipStatus` | 9 | `TRanger.CareerStatus[Index]` | дешёвая |
| `ShipStatistic` | 8 | счётчики `TNormalShip`/`TPlayer`, `HomePlanet`, `CreationTurn`, `CalculateMass`, `TradeLossBalance`, `ContrabandProfit` | в основном дешёвая; `12`/`10` — движок |
| `ShipWealth` | 6 | `TShip.Wealth` (кэш) | дешёвая, но значение не пересчитывается |
| `ShipKillFactionInCurSystem` | 7 | `TNormalShip.CurrentSystemKills`, `RefreshCurrentStanding` | дешёвая; refresh — no-op |
| `PirateWin` | 17 | `Galaxy.PirateWinType/PirateWinTurn`, `CurrentTurn` | дешёвая (см. ниже) |
| `BuyPirate` | 16 | `TPlanet.BuyPirate` → `TPirate.InitGenerated` | экономика |
| `BuyTransport` | 18 | `TPlanet.SpawnTransport` | экономика |
| `BuyWarrior` | 7 | `TPlanet.BuyWarrior` (Warrior или Pirate) | экономика |
| `BuyRanger` | 1 | `TPlanet.BuyRanger` → `TRanger.InitializeAtPlanet` | экономика |

Отдельно: `PirateWin` **не** разрешает исход боя — он только фиксирует тип
концовки и ход. Это видно из тела (`aScriptFun.pas:11044-11051`):

```
av[0].SetInt(Galaxy.PirateWinType);
if (High(av) > 0) and (av[1].GetInt >= 1) and (av[1].GetInt <= 5) then
begin
  Galaxy.PirateWinTurn := Galaxy.CurrentTurn;
  Galaxy.PirateWinType := av[1].GetInt;
end;
```

Последствия (атаки клана, исход игры) живут в других местах
(`aGalaxy.pas:10204,10299,10413`, `aPlanet.pas:2185`). Поэтому биндинг дешёвый,
но «экономической» является его интерпретация движком.

## Что можно сделать без новой симуляции

Это точный дешёвый набор; всё — поля или константы, без `TGalaxy` и ходов.

- `ShipRank(ship)` → `Rank`, ровно один аргумент (`aScriptFun.pas:1638-1646`).
- `ShipRankPoints(ship[, p])` → чтение/запись `RankPoints`; запись в `Word`
  усекается до 16 бит (`:1649-1659`).
- `ShipNextRankPoints(ship)` → `CoalitionRankPointThresholds[Rank]`
  (`:1661-1669`; таблица `aConst.pas:1076`).
- `ShipPirateRankPoints(ship[, p])` → чтение/запись `PirateRankPoints`
  (`Cardinal`, без усечения, `:5428-5438`).
- `ShipNextPirateRankPoints(ship)` → `PirateRankPointThresholds[PirateRank]`
  (`:5440-5448`; `aConst.pas:1079`).
- `PirateType(ship)` → `PirateType`, если объект `TPirate`, иначе 0
  (`:12553-12561`); фактически гейт `TypeId = stPirate (3)`.
- `ShipOnSidePirateClan(ship)` → `ord(OwnerId = oiPirate)`
  (`:5463-5471`); без особого случая для игрока, в отличие от
  `ShipInPirateClan`.
- `ShipJoinsClan(ship)` (`:6343-6357`):
  - если `TypeId = stPirate` и `OwnerId <> oiPirate`, то
    `Inc(PirateClanCount); Dec(PirateCount)`;
  - затем `OwnerId := oiPirate` (даже для не-пиратского типа счётчики не
    трогаются);
  - если `ship` — игрок, `PirateClanReal := True`.
- `ShipInPrison(ship)` (`:11375-11400`): результат 0, если `CurrentPlanet = nil`;
  для игрока читает `TPlayer.InPrison` (запись игнорируется); для
  `stRanger`/`stPirate` читает `PrisonTermRemaining` и, если есть 3-й
  аргумент, пишет его; прочие типы — 0.
- `ShipStatus(ship, index[, value])` (`:7874-7889`): только `TRanger`,
  читает/пишет `CareerStatus[index]`. `index` в оригинале присваивается в
  `Byte` без проверки диапазона — порт должен решить явно (см. риски).
- `ShipWealth(ship)` (`:11477-11485`): ровно один аргумент, читает кэш
  `TShip.Wealth`; `CalculateWealth` (`aShip.pas:2441-2472`) не переносится,
  поэтому поле честно только настолько, насколько его кто-то выставил.
- `ShipKillFactionInCurSystem(ship, kind[, value])` (`:12765-12795`):
  `kind = -1` → `CurrentSystemKills.Custom`, `0..3` → `Normal/Dominator/
  Pirate/Custom`; запись вызывает `RefreshCurrentStanding` (в порту no-op).
- `PirateWin([type])` (`:11044-11051`): читает тип; при `1..5` пишет
  `PirateWinTurn = CurrentTurn` и `PirateWinType`; нулевой ход оставляет
  метку времени нулевой.
- `ShipStatistic(ship, kind[, value])` (`:1898-1993`): дешёвы `0..9, 11, 13`
  (счётчики, `TradeLossBalance`, `CreationTurn`, `ContrabandProfit`), `7/8` —
  только для игрока (`BlackHoleKillCount`/`HyperspaceKillCount`).
  `12` (`CalculateMass`) и `10` (переезд `Warriors` при записи `HomePlanet`) —
  движковые, их лучше отложить.

Предлагаемые поля `ShipInfo` (имена условные):

| Поле | Тип | Оригинал |
|---|---|---|
| `rank` | `uint8`/`int32` | `TNormalShip.Rank` (`aNormalShip.pas:33`) |
| `rank_points` | `uint16` | `TNormalShip.RankPoints` (`:34`) |
| `pirate_rank_points` | `uint32` | `TNormalShip.PirateRankPoints` (`:37`) |
| `pirate_type` | `uint8` | `TPirate.PirateType` (`aPirate.pas:12`) |
| `prison_term_remaining` | `int32` | `TRanger.pas:55` / `TPirate.pas:11` |
| `career_status` | `std::array<uint8,3>` | `TRanger.CareerStatus` (`aRanger.pas:49`) |
| `wealth` | `int32` | `TShip.Wealth` (`aShip.pas:100`) |
| `total_ship_kill_count`, `pirate_kill_count`, `dominator_kill_count`, `liberated_system_count`, `civilian_kill_count`, `military_kill_count`, `ranger_kill_count` | `int32` | `aNormalShip.pas:23-29` |
| `trade_loss_balance`, `contraband_profit` | `int32` | `aShip.pas:131,133` |
| `creation_turn` | `int32` | `aShip.pas:112` |
| `home_planet` | `uint32` | `TShip.HomePlanet` |
| `current_system_kills` | 4×`uint16` (`Normal/Dominator/Pirate/Custom`) | `aNormalShip.pas:15-20,30` |

Плюс состояние игрока/галактики: `ScriptFunState::in_prison` (`bool`,
`aPlayer.pas:63`), `black_hole_kill_count`, `hyperspace_kill_count`
(`aPlayer.pas:66-67`), `pirate_win_type`, `pirate_win_turn`
(`aGalaxy.pas:268-269`). `current_turn`, `pirate_clan_count`, `pirate_count`,
`main_pirate_planet` уже есть.

Таблицы-константы (`aConst.pas:1076,1079`) стоит положить рядом с
`k_ship_type_pirate` в `script_fun.hpp`:

```
CoalitionRankPointThresholds = {100,250,450,700,1000,1500,2000,0}
PirateRankPointThresholds    = {100,250,450,700,1000,1500,3000,0}
```

Также нужны `k_ship_type_ranger = 1`, `k_ship_type_transport = 2`,
`k_ship_type_warrior = 4` (`aGalaxyStruct.pas:12-15`).

## Что требует экономики/симуляции

**Покупка/спавн кораблей.** Все четыре `Buy*` идут через `TPlanet` и создают
корабль с бюджетом, именем, корпусом, снаряжением и регистрацией в звезде:

- `TPlanet.BuyPirate` (`aPlanet.pas:3785-3809`) — `TPirate.Create` +
  `InitGenerated(Planet, Budget, 0)`; бюджет из
  `Galaxy.MaxRangerWealth` и `RandomState`, потолок 800000.
- `TPlanet.BuyRanger` (`:3742-3760`) — `TRanger.InitializeAtPlanet`; бюджет из
  `MaxRangerWealth`/`AverageRangerCapital` (до 300-го хода — `MaxRangerWealth`).
- `TPlanet.SpawnTransport` (`:3761-3783`) — `TTransport.InitGenerated`; `Kind`
  0/1/2 из скрипта превращается в 3/4/5 (`ttTransport/ttLiner/ttDiplomat`).
- `TPlanet.BuyWarrior` (`:3814-3850`) — при `OwnerId = oiPirate` создаёт
  `TPirate` с `PirateType = 1/2/3`, иначе `TWarrior`; бюджет зависит от
  `GetFactionControlPercent` и `WarDeltaWin`.

`TPirate.InitGenerated` (`aPirate.pas:132-166`) добавляет счётчики
`PirateClanCount/PirateCount`, выбирает уникальное имя, строит корпус/топливо/
двигатель, а для клана раздаёт стартовые `PirateRank` и `PirateRankPoints`.
`TRanger.InitializeAtPlanet` (`aRanger.pas:61,245`) создаёт карьеру,
квесты и записи отношений. Всё это — фабрика кораблей и экономика порта, а не
поле.

**Накопление очков.** Отдельного «начисления за ход» в этом кластере нет:
`PirateRankPoints` растёт из боевых наград `AddPirateRankPoints`
(`aNormalShip.pas:1288-1295`) в `ProcessShipKill` (`:814,884,959,1017`) и
инициализируется при спавне (`aPirate.pas:161`). Для порта это означает, что
даже «дешёвые» `ShipPirateRankPoints` только читают/пишут счётчик; начислять его
некому, пока нет боя/наград.

**Экономика клана по ходам.** `PirateClanCount/PirateCount` читают условия
спавна (`aPlanet.pas:2337`), `MainPiratePlanet` управляет атаками/производством
(`aPlanet.pas:2185`, `aGalaxy.pas:9632-9633`), `PirateWinType` — гейт концовок.
`TPirate.NextDayLogic` (`aPirate.pas:239`) и `TPlanet.NextDay` обрабатывают
корабль за ходом. У порта нет ни `TGalaxy`, ни по-системного списка кораблей,
ни цикла `NextDay`, поэтому эти ветки не воспроизводимы без новой модели.

**Минимальная модель, если экономику всё же делать:** отдельный модуль
(например, `game/pirate_clan`), который держит `current_turn`,
`pirate_win_type/turn`, `pirate_clan_count/pirate_count`, `main_pirate_planet`
(borrowed, сохраняется после `PirateWin(3)`, `aPlanet.pas:200`),
`max_ranger_wealth`/`average_ranger_capital`, `war_delta_win[3]`, проценты
фракций, и умеет создавать корабль (тип/владелец/home star) и прогонять
ходовой спавн. Script-fun не должен зависеть от него напрямую — только через
поля состояния.

## Предлагаемый дизайн порта

Порт не имеет `TGalaxy` и ходового цикла; поэтому граница проходит ровно по
`Buy*`: их не трогаем, пока нет фабрики кораблей. `PirateWin` при этом
дешёвый — это два поля и `current_turn`, а не разрешение боя.

Рекомендуемый первый D-срез (один последовательный коммит, правит
`script_fun.cpp/.hpp`):

1. `ShipRank`, `ShipRankPoints`, `ShipNextRankPoints`.
2. `ShipPirateRankPoints`, `ShipNextPirateRankPoints`.
3. `PirateType`, `ShipOnSidePirateClan`, `ShipJoinsClan` — последний заодно
   впервые пишет `pirate_clan_real` и счётчики клана.
4. `ShipInPrison` — `in_prison`, `prison_term_remaining`, гейт по типу и
   `CurrentPlanet`.

Второй срез (тоже дешёвый, но более «широкий»): `ShipStatus`, `ShipWealth`,
`ShipKillFactionInCurSystem`, `PirateWin`, `ShipStatistic` (индексы `0..9,11,13`
и `7/8` для игрока). Отложить: `ShipStatistic` `10` (список `Warriors`) и `12`
(`CalculateMass`), а также все `Buy*`.

Отложить полностью до отдельного модуля: `BuyPirate`, `BuyTransport`,
`BuyWarrior`, `BuyRanger`, ходовой спавн и любые счётчики «за ход». Это
честнее, чем подделывать спавн без экономики.

## План тестов

Детерминированные случаи на `script_fun_tests` (стиль
`tests/game/script_fun/script_fun_tests.cpp:3616`):

- `ShipRank`: по умолчанию 0; запись не предусмотрена (только чтение).
- `ShipRankPoints`: чтение/запись; усечение до `Word` (`70000 → 4464`).
- `ShipNextRankPoints`: значения таблицы для `rank = 0..7`, `0` на максимуме.
- `ShipPirateRankPoints`/`ShipNextPirateRankPoints`: то же для `Cardinal` и
  пиратской таблицы.
- `PirateType`: `stPirate` с `pirate_type = 3` → 3; `stRanger` → 0.
- `ShipOnSidePirateClan`: `owner = oiPirate` → 1; иначе 0; у игрока с
  `pirate_clan_real = 1`, но `owner <> oiPirate` → 0 (контраст с
  `ShipInPirateClan`).
- `ShipJoinsClan`: у `stPirate` с чужим владельцем `clan +1`, `pirate −1`,
  `owner = oiPirate`; повторный вызов счётчики не двигает; у не-пирата
  владелец меняется, счётчики — нет; у игрока `pirate_clan_real = 1`.
- `ShipInPrison`: `planet = -1` → 0; игрок с `in_prison` → 1 и запись
  игнорируется; `stRanger`/`stPirate` читают/пишут срок; `stTransport` → 0.
- `ShipStatus`: `stRanger` читает/пишет `career_status[1]`; не-рейнджер
  бросает ошибку; поведение при `index > 2` зафиксировать явно.
- `PirateWin`: по умолчанию 0; `PirateWin(3)` пишет `type = 3` и
  `turn = current_turn`; повторный вызов возвращает прежний тип; `0` и `6`
  игнорируются.
- `ShipWealth`: читает поле; `0` по умолчанию; отсутствие пересчёта —
  ожидаемое поведение, а не баг.
- `ShipKillFactionInCurSystem`: не-`TNormalShip` → 0; `-1` → `Custom`;
  `0..3` мапятся на `Normal/Dominator/Pirate/Custom`; запись меняет поле.
- `ShipStatistic`: round-trip дешёвых индексов; `7/8` только для игрока;
  неподдерживаемый `kind` бросает ошибку; `10`/`12` помечены как отложенные.

## Порядок интеграции

- [ ] Добавить в `script_fun.hpp` константы типов (`stRanger/stTransport/
      stWarrior`), таблицы порогов и поля `ShipInfo`/`ScriptFunState`.
- [ ] Первый срез: биндинги рангов/пиратских рангов, `PirateType`,
      `ShipOnSidePirateClan`, `ShipJoinsClan`, `ShipInPrison`.
- [ ] Тесты первого среза; прогнать `script_fun_tests` и `ctest`.
- [ ] Второй срез: `ShipStatus`, `ShipWealth`, `ShipKillFactionInCurSystem`,
      `PirateWin`, дешёвые индексы `ShipStatistic`.
- [ ] Зафиксировать как известные расхождения: `RefreshCurrentStanding` —
      no-op; `Wealth` не пересчитывается; `ShipStatistic 10/12` отложены;
      `pirate_clan_real` — флаг, а не номер клана.
- [ ] Любая экономика (`Buy*`, ходовой спавн) — отдельный standalone-модуль
      первым, затем тонкая привязка к script-fun; без `TGalaxy`/хода не
      начинать.

Все дешёвые биндинги правят один и тот же `script_fun.cpp/.hpp`, поэтому это
**одна последовательная серия**, а не параллельные правки. Экономический
модуль, наоборот, делается отдельно и не блокирует дешёвый срез.

## Риски и открытые вопросы

- Оригинал не проверяет диапазон `Rank`/`CareerStatus[Index]`; порт должен
  либо явно бросать ошибку, либо повторять небезопасное поведение. Нужно
  решение.
- `pirate_clan_real` в порту `uint32`, в оригинале `Boolean`. Менять ли тип на
  `bool` (затронет уже существующее поле D34)?
- `ShipWealth` без `CalculateWealth` — принимать кэш-поле (и фиксировать
  расхождение) или ждать экономику?
- Счётчики живых вызовов для `ShipRankPoints`/`ShipNextRankPoints` в брифе не
  указаны (`?`); при приоритизации стоит уточнить.
- `ShipStatistic` `10` требует модель `Warriors`/`HomePlanet`; `12` —
  `CalculateMass`. Делать ли их отдельным срезом или оставить на экономику?
