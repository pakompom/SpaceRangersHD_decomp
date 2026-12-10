# Покупка и генерация кораблей у планеты: BuyTransport/BuyPirate/BuyWarrior/BuyRanger и ShipRefit

Проектный документ (read-only исследование, без изменений кода). Задача — отделить
в кластере «покупка/спавн корабля у планеты» дешёвые полевые/скриптовые части от
того, что требует фабрики кораблей, конфигурации предметов и экономики, и
предложить порядок переноса. Код порта не менялся; новый файл — только этот.

Ссылки на Pascal — по `SRHDW-release-2025-10-13/source`; номера строк в
`script/aScriptFun.pas`, `game/aPlanet.pas`, `game/aRanger.pas`,
`game/aTransport.pas`, `game/aWarrior.pas`, `game/aPirate.pas`, `game/aShip.pas`,
`game/aGalaxy.pas`, `game/aGalaxyStruct.pas`, `game/aConst.pas`,
`core/aMyFunction.pas`. Ссылки на порт — `port/cpp`.

## Что уже есть в порту

`ScriptFunState`/`ShipInfo` (`port/cpp/include/srhd/game/script_fun/script_fun.hpp`)
уже держат часть «полевого» состояния корабля, но не всё, что нужно генерации.

| Оригинал | Поле/функция порта | Ссылка |
|---|---|---|
| `TShip.TypeId` | `ShipInfo::type_id` | `script_fun.hpp:408` |
| `TShip.OwnerId` | `ShipInfo::owner` (`k_owner_maloc = 0`, `k_owner_pirate = 7`) | `script_fun.hpp:461`, `:219-220` |
| `TShip.Money` | `ShipInfo::money` | `script_fun.hpp:367` |
| `TShip.CurrentStar` / `CurrentPlanet` | `ShipInfo::star` / `planet` | `script_fun.hpp:368-369` |
| `TShip.PilotRace` | `ShipInfo::pilot_race` | `script_fun.hpp:443` |
| `TShip.Inventory` / `GetHull` | `ShipInfo::inventory` / `equipped_hull` | `script_fun.hpp:482-484` |
| `TNormalShip.Rank`/`RankPoints`/`PirateRankPoints` | `rank`/`rank_points`/`pirate_rank_points` | `script_fun.hpp:433-435` |
| `TPirate.PirateType` | `ShipInfo::pirate_type` | `script_fun.hpp:436` |
| `TGalaxy.CurrentTurn` | `ScriptFunState::current_turn` | `script_fun.hpp:730` |
| `TGalaxy.RandomState` | `ScriptFunState::random_state` | `script_fun.hpp:726` |
| `TGalaxy.TechLevel` | `ScriptFunState::galaxy_tech_level` | `script_fun.hpp:740` |
| `TGalaxy.PirateClanCount`/`PirateCount` | `pirate_clan_count`/`pirate_count` | `script_fun.hpp:748-749` |
| `TPlanet.OwnerId`/`RaceId` | `PlanetInfo::owner`/`race` | `script_fun.hpp:506`, `:515` |

Уже перенесённые функции и помощники, на которые можно опереться:

- `AddShip`/`AddPlanet`/`AddItemObject` (`script_fun.cpp:2128`, `:2160`, `:2362`) —
  создают записи и объектные handle, но `AddShip` **не** выставляет
  `type_id`, `owner`, `star`, `planet`, `pilot_race`, `inventory`.
- `CreateHull` (`script_fun.cpp:5033`), `CreateEquipment` (`:5066`),
  `create_generated_equipment` (`:1717`), `create_default_item_by_type` (`:1744`) —
  создают записи `ScriptItemObject`; таблиц серий корпусов и характеристик
  оборудования у порта нет (генерируется только вес/уровень/владелец).
- `ShipMoney` (`:2515`), `ShipOwner` (`:2564`) — чтение/запись `money`/`owner`.
- `ShipFreeSpace`/`ShipFuel`/`ShipRefuel`/`ShipRepairEq` (`:3138-3186`),
  `RaisePirateRank` (`:3201`), `ShipRank`/`ShipRankPoints` (`:3484-3494`).
- `next_random_unit_float` (`:582`), `remap_clamped` (`:607`) — точные копии
  `NextRandomUnitFloat`/`RemapClamped` (`core/aMyFunction.pas:234`, `:737`).
- `ShipImproveItems` (`:6635`) — пример честного *частичного* переноса: он
  вызывает `ImproveRandomEquipment`, но пропускает `RefreshDerivedStats` и
  подгонку груза, потому что этих моделей в порту нет.

Чего нет и что понадобится кластеру:

- фабрики корабля: `TPlanet.Buy*` → `InitGenerated`/`InitializeAtPlanet`
  (корпус, топливо, двигатель, радар, оружие, экипировка, имя, ранги,
  отношения, счётчики);
- таблиц `HullSeriesDefinitions`, `PlanetEquipmentOfferQuotas`,
  `EquipmentInventionIndices`, `EquipmentSizeFactors`, `HullBaseSize` и т.п.;
- слота/кэша оружия и оборудования (`TShip.Weapons`, `RebuildEquipmentCache`) —
  без них не работают `GetSlotCount`, `CalculateStrength`, `RefreshDerivedStats`;
- экономики: `MaxRangerWealth`, `AverageRangerCapital`, `WarDeltaWin`,
  `AverageRangerStrength`, `BestRangerStrength`, ростера рейнджеров;
- счётчиков `HomeRangerCount`, `HomeTransportCount`, `TransportCount`,
  `DaysSinceLastNpcShipSpawn`;
- типовых полей `TransportType`, `WarriorType`, `TRanger.CareerStatus`,
  `BaseSkills`, `PreferredCareer`, `Quests`, `BaseNodes`;
- `Strenght`/`Wealth` и их относительных рейтингов (`CalculateStrength`,
  `CalculateWealth`, `UpdateBestRangerRelativeRatings`).

## Кластер функций

Живые вызовы — из брифа (в дереве нет игрового корпуса `.scr`, поэтому счётчики
не перепроверяются здесь). «Дешёвая» = поле/константа/аргумент; «генерация» =
нужен целый корабль; «экономика» = нужен бюджет/ростер/ход.

| Функция | Живых | Что вызывает/читает | Вердикт |
|---|---:|---|---|
| `BuyTransport` | 18 | `TPlanet.SpawnTransport` → `TTransport.InitGenerated` | генерация + экономика |
| `BuyPirate` | 16 | `TPlanet.BuyPirate` → `TPirate.InitGenerated` | генерация + экономика |
| `BuyWarrior` | 7 | `TPlanet.BuyWarrior` → `TWarrior`/`TPirate.InitGenerated` | генерация + экономика |
| `BuyRanger` | 1 | `TPlanet.BuyRanger` → `TRanger.InitializeAtPlanet` | генерация + экономика |
| `ShipRefit` | 20 | `BuyEquipmentAtLocation`, рост корпуса, `RefreshDerivedStats` | нужен магазин; дешёвая оболочка возможна |

Помощники (не скриптовые биндинги, но обязательные для `Buy*`):

| Помощник | Ссылка | Что делает |
|---|---|---|
| `TPlanet.BuyRanger` | `aPlanet.pas:3742-3760` | бюджет, `Inc(HomeRangerCount)`, `TRanger.InitializeAtPlanet` |
| `TPlanet.SpawnTransport` | `aPlanet.pas:3761-3783` | бюджет, `TTransport.InitGenerated` |
| `TPlanet.BuyPirate` | `aPlanet.pas:3785-3809` | бюджет, `TPirate.InitGenerated(...,0)` |
| `TPlanet.BuyWarrior` | `aPlanet.pas:3814-3850` | бюджет, `TWarrior` либо `TPirate` (kind 1/2/3) |
| `TRanger.InitializeAtPlanet` | `aRanger.pas:246-400` | карьера, навыки, корпус/экипировка, отношения, квесты |
| `TTransport.InitGenerated` | `aTransport.pas:87-166` | счётчики, имя, корпус/экипировка, экипировка у планеты |
| `TPirate.InitGenerated` | `aPirate.pas:98-166` | счётчики, имя, ранги, корпус/экипировка |
| `TWarrior.InitGenerated` | `aWarrior.pas:98-205` | тип, ранг, техуровень от `StrongestRanger`, корпус/экипировка |
| `TShip.BuyEquipmentAtLocation` | `aShip.pas:9121-9364` | магазин/оценка/покупка/экипировка |
| `TPlanet.GenerateEquipmentOffer` | `aPlanet.pas:4670-4728` | генерация одного предложения |
| `TPlanet.BuildEquipmentOfferBatch` | `aPlanet.pas:4729-4752` | пакет предложений по квотам |

### Точная семантика скриптовых оболочек

- `SF_BuyPirate` (`aScriptFun.pas:4426-4446`): `MoneyPercent = 100`, при
  `High(av) > 1` берётся `av[2]`; `Planet = av[1]`; при `Planet <> nil`
  временно `IsMainPiratePlanet := False`, вызывает `BuyPirate`, затем
  восстанавливает флаг и пишет handle в `av[0]`. При `nil`-планете результат
  не меняется.
- `SF_BuyTransport` (`aScriptFun.pas:4449-4477`): `Kind` берётся только при
  `High(av) > 1` (`0→3`, `1→4`, `2→5`, иначе `0`); `MoneyPercent` — только при
  `High(av) > 2` (`av[3]`), иначе 100; затем `SpawnTransport(Kind, MoneyPercent)`.
- `SF_BuyRanger` (`aScriptFun.pas:7891-7908`) и `SF_BuyWarrior`
  (`:7910-7927`): `MoneyPercent` при `High(av) > 1`, иначе 100; вызов
  `TPlanet.BuyRanger`/`BuyWarrior`.
- `SF_ShipRefit` (`aScriptFun.pas:12669-12688`): `av[0] := 0`; если
  `High(av) > 2` и `av[3] > Ship.Money` — `Ship.SetMoney(av[3])`;
  `BuyEquipmentAtLocation(True)`; если `High(av) > 1` и
  `GetHull.Weight < av[2]` — `Weight := av[2]`, `HullPoints := av[2]`;
  `RefreshDerivedStats(True)`; `av[0] := 1`.

Важно: `High(av)` — верхний индекс открытого массива, т.е. `argc - 1`; `av[0]` —
результат, аргументы с `av[1]`.

### Точные бюджеты (до генерации)

`RemapClamped`/`NextRandomUnitFloat` — те же, что уже есть в порту
(`script_fun.cpp:582,607`). `MoneyPercent` умножается в конце как
`Round(Budget * 0.01 * MoneyPercent)`.

- `BuyRanger` (`aPlanet.pas:3746-3757`):
  `CurrentTurn < 300` → `Budget = MaxRangerWealth`, иначе
  `Min(AverageRangerCapital, Round(RemapClamped(rand,0,1,0.4,0.6) * MaxRangerWealth))`;
  потолок `500000`; `Inc(HomeRangerCount)`; `DaysSinceLastNpcShipSpawn := 0`.
- `SpawnTransport` (`aPlanet.pas:3767-3780`):
  `Budget = Round(RemapClamped(rand,0,1,0.2,0.4) * MaxRangerWealth)`;
  потолок `600000`; ветвление `Kind` — `0` (случайный подтип), `3`
  (`ttTransport`), `4` (`ttLiner`), иначе (`ttDiplomat`).
- `BuyPirate` (`aPlanet.pas:3791-3805`):
  `Budget = Round(RemapClamped(rand,0,1,0.3,0.5) * MaxRangerWealth)`;
  потолок `800000`; `InitGenerated(...,0)`.
- `BuyWarrior` (`aPlanet.pas:3821-3846`):
  - при `OwnerId = oiPirate`: пират; тот же базовый бюджет `0.3..0.5`,
    потолок `800000`; затем
    `Budget = Round(RemapClamped(FactionControl(sfDominators)+FactionControl(sfCoalition),0,100,Budget*0.7,Budget*1.2))`;
    если `rand > 0.2` — `RemapClamped(WarDeltaWin[2],-5,5,Budget*2,Budget*0.5)`;
    `Kind = NextRandomIntRange(0,9)`: `<=3 → 1`, `<=7 → 2`, иначе `3`.
  - иначе воин: базовый бюджет `0.3..0.5`, потолок `900000`;
    `Budget = Round(RemapClamped(FactionControl(sfCoalition),0,100,Budget*1.2,Budget*0.7))`;
    если `rand > 0.2` — `RemapClamped(WarDeltaWin[0],-5,5,Budget*2,Budget*0.5)`;
    `InitGenerated(...,wtRegular)`.
  - в обоих случаях `DaysSinceLastNpcShipSpawn := 0`.

`GetFactionControlPercent` (`aGalaxy.pas:8068-8071`) —
`Round(CountFactionStars(Faction) / Stars.Count * 100)`; звёзды с
`Status.CustomFaction <> ''` не считаются (`aGalaxy.pas:8060-8066`).
Экономические поля и их стартовые значения:
`AverageRangerCapital = 3000`, `MaxRangerWealth = 3000`,
`AverageRangerStrength = 1`, `BestRangerStrength = 1`
(`aGalaxy.pas:842-845`); `WarDeltaWin[0..2] = 0`
(`aGalaxy.pas:1069-1071`, поле — `:255`). `MaxRangerWealth`/
`AverageRangerCapital` в оригинале пересчитываются из ростера рейнджеров
(`RefreshRangerWealthStats`, `aGalaxy.pas:7891-7944`), `BestRangerStrength` — из
их силы (`RefreshRangerStrengthStats`, `:7947-7986`).

## Что можно сделать дешёво и точно

Дешёвых **полных** `Buy*` нет: каждая оболочка сразу начинает генерацию корабля,
а не оборачивает `CreateHull`+`ShipOwner`. Это видно по первым же строкам:

- `TRanger.InitializeAtPlanet` (`aRanger.pas:246-400`) заводит карьеру
  (`CareerStatus`, `PreferredCareer`, `BaseSkills`), выбирает имя, строит
  корпус/топливо/двигатель/крюк/оружие/радар (`:372-377`), делает четыре
  `BuyEquipmentAtLocation` (`:382-385`), отношения с планетами/кораблями/
  рейнджерами и `Quests`;
- `TPirate.InitGenerated` (`aPirate.pas:98-166`) ведёт счётчики, имя, ранги,
  отношения и до пяти `BuyEquipmentAtLocation`;
- `TWarrior.InitGenerated` (`aWarrior.pas:98-205`) берёт техуровень от
  `Galaxy.StrongestRanger`, строит 3–5 предметов и делает 5–8
  `BuyEquipmentAtLocation`;
- `TTransport.InitGenerated` (`aTransport.pas:87-166`) ведёт
  `TransportCount`/`HomeTransportCount`, имя, ранги, корпус/двигатель/радар и
  два `BuyEquipmentAtLocation`.

Дешёвые и точные **части**:

- разбор аргументов и `nil`-планета у всех пяти оболочек;
- арифметика бюджета по уже имеющимся `next_random_unit_float`/`remap_clamped`,
  если подать экономические поля; потолки и `MoneyPercent`;
- `GetFactionControlPercent`, если считать по `StarInfo::control_faction`
  (порт уже так делает в `ControlledSystems`, `script_fun.cpp:3319-3332`);
- хвост `ShipRefit` **после** магазина: поднятие денег, рост
  `GetHull.Weight`/`HullPoints`, возврат `1`.

Одиночные части `Buy*` не дают пригодного результата: без генерации вернуть
нечего. Поэтому «дешёвый точный поднабор» для `Buy*` — только бюджетные
помощники и `nil`-семантика, но не сами биндинги.

### Какие поля должен нести возвращённый корабль

Минимум, чтобы скрипт мог им пользоваться (`ShipOwner`, `ShipMoney`, `ShipType`,
`ShipStar`, `ShipDestroy`):

- `id`/`handle`, `name`;
- `type_id`: `stRanger=1`, `stTransport=2`, `stPirate=3`, `stWarrior=4`
  (`aGalaxyStruct.pas:11-16`);
- `owner`: `RaceToOwner(planet.race)` (`aConst.pas:1637-1656`, для 0..4 —
  тождество), либо `oiPirate` для пиратского владельца;
- `money` = бюджет; `star` = `planet.star`; `planet` = id планеты;
  `pilot_race` = `planet.race`;
- `inventory[0]` = корпус (handle), `equipped_hull` = тот же handle;
  вес/`hull_points` корпуса.

Полная версия дополнительно требует: уникального имени из конфигурации,
`transport_type`/`warrior_type`/`pirate_type`, рангов и `PirateRankPoints`,
`CareerStatus`/`BaseSkills`/`Quests` для рейнджера, отношений
(`ranger_relations`), счётчиков (`TransportCount`, `HomeTransportCount`,
`PirateClanCount`/`PirateCount`, `HomeRangerCount`,
`DaysSinceLastNpcShipSpawn`), `RandomState`, слотов/кэша оборудования и
пересчитанных `Speed`/`Strength`/`Wealth`.

## Что требует генерации/экономики

Полная генерация блокируется не одним, а тремя независимыми слоями:

1. **Конфигурация.** `SelectRandomHullSeries` (`aGalaxy.pas:8640-8668`) читает
   `HullSeriesDefinitions`; `GenerateEquipmentOffer` (`aPlanet.pas:4670-4728`)
   — `EquipmentInventionIndices`, `EquipmentSizeFactors`, `GetAverageItemSize`;
   `BuildEquipmentOfferBatch` (`:4729-4752`) — `PlanetEquipmentOfferQuotas`
   (`aConst.pas:964-968`). В порту этих таблиц нет.
2. **Модель корабля/предметов.** `BuyEquipmentAtLocation` (`aShip.pas:9121-9364`)
   опирается на слоты, `EvaluateItem`, `CalculateItemEffectiveness`,
   `CalculateResaleValue`, `EquipItem`, `OptimizeInventory`,
   `RefreshDerivedStats`. Порт хранит только `inventory`/`equipped_hull`, без
   слотов и оценок.
3. **Экономика/ростер.** `MaxRangerWealth`, `AverageRangerCapital`,
   `BestRangerStrength` — производные от `Galaxy.Rangers` и
   `CalculateWealth`/`CalculateStrength` (`aShip.pas:2441-2471`,
   `aGalaxy.pas:7891-7986`). В порту нет ни ростера, ни `Wealth`/`Strength`,
   поэтому честно вычислить их не из чего.

Отсюда: **без экономики и генерации `Buy*` не воспроизводимы честно.** Любая
реализация, которая просто создаёт `ShipInfo` с типом/владельцем/деньгами, —
приближение, а не порт поведения: она не даёт экипировки, рангов, отношений и
счётчиков, то есть у скрипта будет корабль-пустышка.

## Минимальная модель (если генерацию всё же делать)

Отдельный модуль (например, `game/ship_generation`), не зависящий от
`ScriptFunState`: на вход — снимок контекста, на выход — спецификация корабля.

Контекст:

- `planet.race`, `planet.owner`, `planet.star`, `is_main_pirate_planet`;
- `current_turn`, `galaxy_tech_level`;
- `max_ranger_wealth`, `average_ranger_capital` (по умолчанию 3000),
  `war_delta_win[3]` (по умолчанию 0), `average_ranger_strength`/
  `best_ranger_strength` (по умолчанию 1);
- `faction_control_percent(sfCoalition/sfDominators/sfPirates)` — считать из
  `StarInfo::control_faction` и `custom_faction`, как `ControlledSystems`;
- `strongest_ranger_hull_tech` (для воина; при отсутствии — 4,
  `aWarrior.pas:130-131`);
- `player_rank`, `player_pirate_rank` (для рангов транспорта/пирата/воина);
- ГСЧ (`random_state`), шагающий ровно как `NextRandomUnitFloat`/
  `NextRandomIntRange`.

Спецификация/создание: тип, владелец, имя, деньги, home/current planet/star,
подтип (`TransportType`/`WarriorType`/`PirateType`), корпус + базовые
топливо/двигатель/радар/крюк/оружие, ранги, отношения, счётчики. Экономику
держать на `ScriptFunState` (или отдельном `EconomyState`), чтобы `script_fun`
не тянул `TGalaxy`; биндинги читают только поля.

Пока нет `HullSeriesDefinitions` и магазина, модуль должен уметь «скелетный»
режим: корпус фиксированного размера, без оружия/радара/сканера, без
`BuyEquipmentAtLocation`. Это приемлемо только как временная заглушка, которую
надо явно помечать в отчёте о расхождениях.

## Предлагаемый дизайн порта

Граница та же, что в `pirate-clan-design.md`: `Buy*` не подделывать, пока нет
фабрики. Рекомендуемый порядок:

1. **Экономические примитивы (дешёво, без биндингов).** Добавить в
   `ScriptFunState`/`script_fun.hpp` поля
   `max_ranger_wealth`, `average_ranger_capital`, `war_delta_win[3]`,
   `average_ranger_strength`, `best_ranger_strength` (значения по умолчанию
   3000/3000/0/1/1) и помощник `faction_control_percent(state, faction)`.
   Плюс константы `k_ship_type_transport = 2`, `k_ship_type_warrior = 4`,
   `k_ship_type_tranclucator = 5` рядом с `k_ship_type_pirate`/
   `k_ship_type_ranger` (`script_fun.hpp:238-241`). Всё покрыть тестами; биндинги
   не менять.
2. **`ShipRefit` — дешёвая оболочка.** Реализовать разбор аргументов, поднятие
   денег с клампом `SetMoney` (`aShip.pas:1909-1925`, 0..100000000), рост
   `inventory[0]`/`equipped_hull` (`weight`, `hull_points`), возврат `1`.
   `BuyEquipmentAtLocation(True)` и `RefreshDerivedStats(True)` — явные no-op с
   комментарием; `nil`-корабль — исключение (оригинал разыменовывает без
   проверки). Это 20 живых вызовов и единственная часть кластера, которую можно
   дать без фабрики, честно оговорив расхождение.
3. **Фабрика корабля (отдельный модуль), затем BuyPirate/BuyWarrior/
   BuyTransport.** Сначала генератор с контекстом и ГСЧ-паритетом; биндинги
   добавлять по одному, с проверкой детерминизма. Пират/воин — раньше
   транспорта, транспорт — раньше рейнджера (у рейнджера карьера/квесты/
   отношения — самый большой хвост).
4. **`BuyRanger` — последним** или отдельной задачей: нужны `CareerStatus`,
   `BaseSkills`, `PreferredCareer`, `BaseNodes`, `Quests`, отношения и
   `RefreshRangerRatingPlaces` (`aRanger.pas:246-400`).

Что отложить: полный `BuyEquipmentAtLocation`, генерацию предложений и
`RefreshDerivedStats` до появления конфигурации предметов и слотов. Если нужен
«чтобы не падало» стоп-гэп, допустим скелетный `Buy*` за флагом, но он не
должен считаться принятым портом поведения.

## План тестов (детерминированный)

В `tests/game/script_fun/script_fun_tests.cpp` (стиль `test_ship_service`,
`:3547`):

- **Бюджеты.** Зафиксировать `state.random_state` и экономические поля; для
  каждой формулы сравнить результат с ручным вычислением
  `remap_clamped(next_random_unit_float(...))`, включая потолки
  (500000/600000/800000/900000) и `MoneyPercent` (100/200/0).
- **Фракции.** `faction_control_percent`: 2 из 4 звёзд `sfCoalition` → 50;
  звезда с непустым `custom_faction` не считается; пустой `stars` не делит на
  ноль (оригинал делит — решение порта зафиксировать явно).
- **`BuyTransport` kind.** `0→3`, `1→4`, `2→5`, прочее→0; `MoneyPercent`
  читается только при 4 аргументах.
- **`nil`-планета.** Результат остаётся `0`, `random_state` не меняется
  (оригинал не заходит в `Buy*`).
- **`SF_BuyPirate`.** Временный `IsMainPiratePlanet := False` не утекает после
  вызова.
- **`ShipRefit`.** `av[0] = 1`; деньги поднимаются только если аргумент больше
  `money`; `weight`/`hull_points` растут только если аргумент больше текущего;
  клампы `0..100000000`; `nil`-корабль — исключение.
- **Скелетный `Buy*` (если делается).** У возвращённого корабля выставлены
  `type_id`, `owner`, `money`, `star`, `planet`, `pilot_race`,
  `inventory[0]`/`equipped_hull`; счётчики (`pirate_count`/`pirate_clan_count`,
  `transport_count`, `home_*`, `days_since_last_npc_ship_spawn = 0`) изменились
  ровно на ожидаемое.
- **Детерминизм.** Два прогона с одинаковым seed дают одинаковые бюджеты/типы;
  порядок вызовов влияет на `random_state` так же, как в оригинале.

## Чек-лист интеграции

- Правки — последовательным срезом в `script_fun.cpp`/`script_fun.hpp` (или
  сначала отдельный `src/game/generation/ship_factory.{hpp,cpp}` + тест, без
  зависимости от `ScriptFunState`).
- Константы типов (`k_ship_type_transport`, `k_ship_type_warrior`) и
  экономические поля — рядом с существующими (`script_fun.hpp:219-241`,
  `:730-749`), с комментариями-ссылками на исходник.
- Помощники ГСЧ/бюджета — рядом с `next_random_unit_float`/`remap_clamped`
  (`script_fun.cpp:582-620`); не заводить второй набор формул.
- Биндинги — рядом с `ShipImproveItems` (`script_fun.cpp:6635`) или после блока
  ship service (`:3130-3186`); обязательно `record_call`, `require_min_argc`,
  `resolve_planet`/`require_ship` с той же `nil`-семантикой, что в оригинале.
- Добавить новые тесты в список запуска (`script_fun_tests.cpp:4247-4266`).
- Прогнать `ctest` (Release и ASan); при наличии игрового корпуса — добавить
  блок `running buy ship` в Vita-корпус и сверить вывод `verify_vita_run.py`.
- Не менять общие документы (`acceptance-status.md`, `d3x-*.md` и т.п.) и
  `port/cpp` этой задачей.

## Открытые вопросы

- Как моделировать `TPlanet.IsMainPiratePlanet`: порт держит
  `ScriptFunState::main_pirate_planet` как id, а не флаг планеты. Для
  `SF_BuyPirate` нужен временный флаг; вводить `PlanetInfo::is_main_pirate_planet`
  или временно обнулять `state.main_pirate_planet`?
- `GetFactionControlPercent` при `Stars.Count = 0` в оригинале делит на ноль;
  порт должен вернуть 0 или бросить? (в документе предлагается 0).
- Нужен ли «скелетный» `Buy*` до появления фабрики, или честнее оставить
  биндинги отсутствующими, как сейчас?
- Где хранить экономику — в `ScriptFunState` или в отдельном
  `EconomyState`/`game/ship_generation`, если позже появится `TGalaxy`?
