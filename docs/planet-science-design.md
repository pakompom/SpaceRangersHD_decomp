# Планетная наука: уровни изобретений и запросы к ним

Проектный документ (read-only исследование, без изменений кода). Задача — разложить
кластер «планетная наука» на дешёвые полевые биндинги и на то, что требует
генерации/симуляции исследования, и предложить порядок переноса. Код порта не
менялся; новый файл — только этот.

Ссылки на Pascal — по `SRHDW-release-2025-10-13/source`; номера строк в
`script/aScriptFun.pas`, `game/aPlanet.pas`, `game/aConst.pas`,
`game/aGalaxy.pas`, `game/aGalaxyStruct.pas`. Ссылки на порт — по
`port/cpp/include/...` и `port/cpp/src/...`.

## Что уже есть в порту

### Слой `script_fun`

`PlanetInfo` (`script_fun.hpp:477-510`) уже содержит планету, владельца, расу и
орбиту, но не содержит научного состояния.

| Оригинал | Поле порта | Ссылка |
|---|---|---|
| `TPlanet.Id` / указатель | `PlanetInfo::id`, `::handle` | `script_fun.hpp:478-479` |
| `TPlanet.CurrentStar` | `PlanetInfo::star` (`-1` = nil) | `script_fun.hpp:486` |
| `TPlanet.OwnerId` | `PlanetInfo::owner` (`6` = необитаемая) | `script_fun.hpp:487` |
| `TPlanet.RaceId` | `PlanetInfo::race` | `script_fun.hpp:496` |
| `TPlanet.IsCoalitionOwned` | `PlanetInfo::coalition_owned` | `script_fun.hpp:497` |
| `TPlanet.Orbit.Radius/AngleDegrees` | `orbit_radius`, `orbit_angle_degrees` | `script_fun.hpp:502-503` |
| `TPlanet.OrbitalVelocity` | `orbital_velocity` | `script_fun.hpp:504` |
| `TPlanet.EquipmentShop` | `equipment_shop` | `script_fun.hpp:509` |

`StarInfo` (`script_fun.hpp:528-559`) уже имеет `x`/`y`, `control_faction`,
`custom_faction` и `random_state`. `star_distances()` (`script_fun.cpp:618-648`)
строит `TStar.StarDistances` на лету: все звёзды, включая себя, с
`Round(sqrt(dx²+dy²))`, сортировка по возрастанию. Это уже используется
`StarNearbyStars` / `StarNearbyStarsDist` / `DistToNearestEnemySystem`
(`script_fun.cpp:4230-4290`).

`ShipInfo` (`script_fun.hpp:352-475`) имеет `type_id` (`script_fun.hpp:389`) и
`star`, но не имеет `OrderTarget`.

### Слой моделей и сейвов

Важно: научные поля уже есть в `models::Planet`, но это отдельный слой, не
`script_fun`.

| Оригинал | Поле модели | Ссылка |
|---|---|---|
| `InventionLevels[0..19]` | `models::Planet::invention_levels` | `include/srhd/game/models/planet.hpp:68` |
| `CurrentInvention` | `current_invention` | `planet.hpp:69` |
| `CurrentInventionPoints` | `current_invention_points` (`float`) | `planet.hpp:70` |
| `ResearchLevelPercent` | `research_level_percent` | `planet.hpp:71` |
| `ResearchLevelStep` | `research_level_step` | `planet.hpp:72` |
| `Population` | `population` | `planet.hpp:73` |
| `Economy` | `economy` (`PlanetEconomy`) | `planet.hpp:74` |
| `Warriors` | `warriors` (`std::vector<PlanetWarrior>`) | `planet.hpp:82` |
| `RandomState` | `random_state` | `planet.hpp:53` |

`read_planet` / `write_planet` уже читают и пишут уровни изобретений, включая
миграцию старых сейвов (`src/game/models/planet.cpp:63-85`). То есть формат
сейва трогать не нужно.

### Чего нет в `script_fun`

- `PlanetInfo` не имеет `invention_levels[20]`, `current_invention`,
  `current_invention_points`, `research_level_percent`, `research_level_step`,
  `population`, `economy`, `warriors`, `random_state`.
- `ScriptFunState` не имеет `KellerTargetStar` (есть только
  `keller_research_star` — это `KellerResearchTargetStarId`,
  `script_fun.hpp:749`, `script_fun.cpp:4360-4364`).
- `StarInfo` не имеет `Battle` и видимости созвездия. В `turn_extra` есть
  `ConstellationSnapshot::visible` (`turn_extra.hpp:24`) и агрегат
  `stars_in_battle` (`turn_extra.hpp:140`), но они не привязаны к
  `ScriptFunState`.
- `ShipInfo` не имеет `OrderTarget`.
- `StarToCon` не портирован (объявление `aScriptFun.pas:60`, реализация
  `aScriptFun.pas:1699`), а `BuildListOfQuestPossibleLocations` опирается на
  `Candidate.IsConstellationVisible`, то есть на `Star.Constellation.Visible`
  (`aGalaxy.pas:10996-11000`).

## Модель оригинала

### Поля `TPlanet`

```
InventionLevels: array[0..19] of Byte;  // aPlanet.pas:53, слот 7 — главный техуровень
CurrentInvention: Byte;                 // aPlanet.pas:54
CurrentInventionPoints: Single;         // aPlanet.pas:55
ResearchLevelPercent: Byte;             // aPlanet.pas:56, потолок выбора
ResearchLevelStep: Byte;                // aPlanet.pas:57, шаг подъёма потолка
Population: Integer;                    // aPlanet.pas:58
Economy: TPlanetEconomy;                // aPlanet.pas:59
Warriors: TObjectList;                  // aPlanet.pas:71, список TShip
RandomState: Cardinal;                  // aPlanet.pas:44 (через Create/GenerationSeed)
```

`TPlanet.Create` (`aPlanet.pas:255-271`) обнуляет поля объекта и создаёт списки;
`RandomState := GenerationSeed`. Реальные уровни появляются только в
`InitGenerated` / `InitGeneratedUninhabited`:

- все 20 уровней := `PlanetInventionInfo[i].InitialLevel` (все `1`),
  `CurrentInvention := 0`, `CurrentInventionPoints := 0`,
  `ResearchLevelPercent := 30` (`aPlanet.pas:769-772`, `:1121-1124`);
- `BoostInventionLevels(PlanetRaceMarket[RaceId].InitialInventionBoostCount)`
  (`aPlanet.pas:773`, `:1125`);
- затем `ResearchLevelPercent := NextRandomIntRange(20, 40, RandomState)`,
  `ResearchLevelStep := NextRandomIntRange(5, 10, RandomState)`
  (`aPlanet.pas:774-775`, `:1126-1127`);
- `CustomRules.ExtraInventions` раз добавляет `CurrentInventionPoints := 101` и
  вызывает `AdvanceInventionProgress` (`aPlanet.pas:981-985`);
- доминаторский прокси ставит все 20 уровней в `8` (`aPlanet.pas:990-996`).

Таблица треков: `PlanetInventionInfo[0..19]` (`aConst.pas:1301-1315`):
`InitialLevel = 1` у всех; `RequiredMainTechLevel` — `1` для 0..8, затем `2, 3,
4, 4, 5, 5, 6, 6, 7, 7, 8` для 9..19. Имена: Hull, FuelTanks, Engine, Radar,
Scaner, RepairRobot, CargoHook, Tech, Weapon1..Weapon12.

### Живое исследование

- `BoostInventionLevels(Count)` (`aPlanet.pas:3635-3645`): `Count` раз
  `Inc(InventionLevels[CurrentInvention])`, обнуляет очки и вызывает
  `SelectCurrentInvention`. В отличие от `AdvanceInventionProgress`, здесь нет
  `Min(8, ...)`.
- `SelectCurrentInvention` (`aPlanet.pas:3648-3679`): внешний цикл, `Chance`
  начинается с `0.03` и растёт на `0.03`; на каждой итерации случайный индекс
  `NextRandomIntRange(0,19,RandomState)`, затем 20 шагов `IncrementWrapped`;
  трек подходит, если
  `ResearchLevelPercent > Round(InventionLevels[Track] * 12.5)`,
  `PlanetInventionInfo[Track].RequiredMainTechLevel <= InventionLevels[7]`,
  `InventionLevels[Track] <= InventionLevels[7]` и
  `NextRandomUnitFloat(RandomState) <= Chance`. Если `Chance > 1.2`, исключение.
- `AdvanceInventionProgress` (`aPlanet.pas:3681-3730`): если все 20 уровней
  `>= 8` — выход. `Progress := CalculateInventionProgressRate` умножается на
  `GalaxyDifficultyTuning[Galaxy.DifficultyLevels[4]].InventionProgressScale`
  (`aPlanet.pas:3693`; `DifficultyLevels[4]` — `DifTech`,
  `aGalaxy.pas:2142`). Очки прибавляются; при `CurrentInventionPoints > 100`
  (строго) текущий трек увеличивается с `Min(8, ...)`, очки обнуляются. Если все
  уровни стали `8` — выход. Иначе поднимается потолок: если есть разрешённые
  треки — не поднимать; иначе среднее `InventionLevels*12.5` по трекам с
  `RequiredMainTechLevel <= InventionLevels[7]`; если
  `ResearchLevelPercent < Average`, потолок растёт на `ResearchLevelStep`
  (до `100`); затем `SelectCurrentInvention`.
- `CalculateInventionProgressRate` (`aPlanet.pas:3734-3738`):
  `RemapClamped(Radius, 60, 100, 0.7, 1.3) *
   PlanetEconomyInfo[Economy].InventionProgressScale *
   PlanetRaceMarket[RaceId].InventionProgressScale`.
  Экономические множители: Agriculture `0.7`, Mixed `1.0`, Industrial `1.4`
  (`aConst.pas:382-385`). Расовые: например `0.85/5`, `0.95/6`, `1.0/7`,
  `1.1/8` (`aConst.pas:878-935`).

В срезе `PlanetBoostInventions` нужен именно этот контур: таблицы, потолок,
`RandomState`, `Radius`, `Economy`, `RaceId` и `DifficultyLevels[4]`.

## Кластер функций

Живые вызовы `30` / `26` / `21` — из брифа для трёх функций; для остальных
счётчики в брифе не указаны и здесь не выдумываются.

| Функция | Живых | Что читает/пишет | Вердикт |
|---|---:|---|---|
| `PlanetPopulation` | — | `TPlanet.Population` (`Int`), чтение+запись (`aScriptFun.pas:8552`) | дешёвая: поле |
| `PlanetEco` | — | `TPlanet.Economy`, `Ord`/запись без проверки диапазона (`aScriptFun.pas:8616`) | дешёвая: поле |
| `PlanetCurInvention` | — | `CurrentInvention` (`Byte`), чтение+запись (`aScriptFun.pas:8726`) | дешёвая: поле |
| `PlanetCurInventionPoints` | — | `CurrentInventionPoints` (`Single`), чтение+запись (`aScriptFun.pas:8738`) | дешёвая: поле |
| `PlanetInventionLevel` | — | `InventionLevels[Index]` (`Byte`), чтение+запись, без проверки индекса (`aScriptFun.pas:8750`) | дешёвая: массив |
| `PlanetBoostInventions` | — | `Count` (по умолчанию `1`) × `AdvanceInventionProgress` (`aScriptFun.pas:8764`) | нужна симуляция исследования |
| `PlanetWarriors` | — | `Warriors.Count` или `Warriors[Index]` как handle корабля (`aScriptFun.pas:8777`) | дешёвая по логике, нужен список/мост ship-handle |
| `FindPlanetByAdvancement` | 30 | `OwnerId`, `Star.ControlFaction`, `CustomFaction`, `InventionLevels[0..19]` (`aScriptFun.pas:11583`) | дешёвая: только массив |
| `BuildListOfQuestPossibleLocations` | 26 | `StarDistances`, `ControlFaction`, `CustomFaction`, `Battle`, `KellerTargetStar`, `IsConstellationVisible`, `Ships`/`stKling`/`OrderTarget` (`aScriptFun.pas:10006`) | не дешёвая: нужен galaxy/star/ship-модель, не наука |
| `StarListToTransitPlanetList` | 21 | позиции звёзд, `Star.Planets`, `OwnerId`, веса/штрафы, массив (`aScriptFun.pas:11642`) | дешёвая на текущих полях; нужна аккуратная запись массива |

`PlanetPopulation`, `PlanetEco`, `PlanetCurInvention`, `PlanetCurInventionPoints`
проверяют `Planet <> nil`; `PlanetInventionLevel`, `PlanetBoostInventions` и
`PlanetWarriors` — нет. `PlanetEco` пишет `TPlanetEconomy(av[2].GetInt)` без
проверки диапазона; `PlanetInventionLevel` индексирует массив без проверки.

## Семантика по функциям

### `FindPlanetByAdvancement(percent[, faction])`

Реализация — `aScriptFun.pas:11583-11640`. Аргументы: `av[1]` — процент,
`av[2]` — фракция (если есть), иначе `0`. `percent` зажимается в `[0, 100]`.

`CalcValue` (`aScriptFun.pas:11587-11593`) считает по выбранной планете:

```
Score := 0
for i := 0 to 19: Score += InventionLevels[i]
for i := 0 to 7:  Score += 2 * InventionLevels[i]
Score += 8 * InventionLevels[7] + 4 * InventionLevels[0] + 2 * InventionLevels[5]
```

Эквивалентные веса: трек 0 — `7`, трек 5 — `5`, трек 7 — `11`, треки 1..6
кроме 5 — `3`, треки 8..19 — `1`. Эту эквивалентность можно использовать как
проверку, но переносить надо исходные три цикла.

Алгоритм:

1. `MaxScore := 0`, `MinScore := 1000`.
2. Первый проход по всем звёздам: если `Faction < 0` — все звёзды; иначе
   `Star.ControlFaction = Faction` и `Star.Status.CustomFaction = ''`.
   Для каждой планеты звезды с `OwnerId <> oiUninhabited` (6) считает `Score`,
   обновляет `MaxScore`/`MinScore`.
3. `TargetScore := MinScore + Round(Percent * (MaxScore - MinScore) / 100)`.
4. Второй проход в том же порядке: выбирает планету с минимальным
   `Abs(Score - TargetScore)`; при равенстве остаётся первая (`<`, не `<=`).
5. Возвращает handle лучшей планеты; если подходящих планет нет,
   `BestPlanet = nil` и возвращается `0`.

`Round` здесь — Delphi `System.Round` (banker's rounding); в порту уже есть
`delphi_round` (`script_fun.cpp:528-531`). Функция детерминирована: RNG не
использует.

### `StarListToTransitPlanetList(list, origin, destination, extra[, w0..w4, penaltyArray, penaltyPercent])`

Реализация — `aScriptFun.pas:11642-11740`.

- `BaseDistance := 10`, `Limit := 10 + av[4]`.
- `DirectDistance := Round(PointDistance(Origin.Position, Destination.Position))`.
- Веса `Weights[0..4]` из `av[5..9]`, если `High(av) > 8`, иначе все `100`.
- Если `High(av) > 10`, `av[10]` обязан быть массивом, а
  `Penalty := av[11].GetInt / 100` (вещественное деление). `av[10]` — массив
  планет-штрафов.
- Для каждой звезды из массива:
  `Detour := Round(Distance(Star, Destination)) +
             Round(Distance(Star, Origin)) - DirectDistance + BaseDistance`.
- Для каждой планеты звезды с `Integer(OwnerId) < 5` (коалиционные владельцы
  0..4):
  `Score := Detour * Weights[OwnerId] / 100` (вещественное деление).
  Если есть массив штрафов, для каждого его элемента `K`:
  если `элемент = Planet` (указатель/handle) **или** `элемент = Planet.Id`,
  то `Score := Score * Penalty`.
- Выбор лучшей планеты:
  `(BestPlanet = nil) and (Limit >= Score) and (Score > 0)` **или**
  `(Score < BestScore) and (Score > 0)`.
  То есть лимит проверяется только на первой подходящей планете; дальше важна
  только меньшая положительная оценка.
- Если звезда — `Origin` или `Destination`, либо лучшей планеты нет, элемент
  массива удаляется (индекс не растёт). Иначе вместо звезды записывается
  handle лучшей планеты, в параллельный список оценок добавляется `BestScore`,
  индекс растёт.
- После обхода `Count := list.Count`; если `Count > 0`, массив и оценки
  сортируются по возрастанию `Score` (bubble с `Count-1` до `I`; сравнение
  строгое `<`, равные оценки не меняются местами). Если `Count = 0`, в массив
  добавляется одна пустая ячейка `vkEmpty`.
- Возвращает `Count`.

Функция не использует изобретения и RNG. В порту уже есть позиции звёзд,
`space::point_distance`, `delphi_round` и массивы (`ArrayData::items`,
`Value::from_dword`). Главная работа — точно воспроизвести удаление/замену
ячеек и сравнение штрафов одновременно с handle и `Planet.Id`.

### `BuildListOfQuestPossibleLocations(list, star, minDistance, maxDistance[, exclude...])`

Реализация — `aScriptFun.pas:10006-10086`.

- `av[1]`: если `vkEmpty` — создать массив; если не массив — исключение;
  затем очистить (в оригинале `Clear` даёт длину 0, не placeholder).
- Идти по `Star.StarDistances` начиная с индекса `1` (пропуская себя), пока
  `Distance <= MaxDistance`. Для кандидата требуется:
  `Distance >= MinDistance`, `ControlFaction = sfCoalition`,
  `CustomFaction = ''`, `Battle = 0`,
  `Galaxy.KellerTargetStar <> Candidate`, `Candidate.IsConstellationVisible`.
- Дополнительные аргументы `av[5..High]` — звёзды-исключения (сравнение по
  handle).
- Удалить из списка звёзды, у которых есть хотя бы один корабль с
  `TypeId = stKling`.
- Затем по всем звёздам: для каждой доминаторской звезды и каждого `stKling`
  корабля с `OrderTarget is TStar` удалить этого `TStar` из списка.
- Вернуть `Count`; если `0`, добавить пустую ячейку.

В порту эта функция **не может быть faithful-срезом сейчас**: нужны
`Star.Battle`, `IsConstellationVisible`/созвездия, `Galaxy.KellerTargetStar`,
а также `Ship.OrderTarget` и семантика `Star.Ships`. Наука здесь не нужна.

## Что требует только `InventionLevels`, а что — исследования

| Функция | Нужен только `InventionLevels[0..19]` | Нужна симуляция исследования |
|---|---|---|
| `PlanetInventionLevel` | да (чтение/запись одного слота) | нет |
| `FindPlanetByAdvancement` | да (`CalcValue`, проходы по звёздам) | нет |
| `PlanetCurInvention` | нет, нужно поле `CurrentInvention` | нет |
| `PlanetCurInventionPoints` | нет, нужно поле `CurrentInventionPoints` | нет |
| `PlanetPopulation` / `PlanetEco` | нет, нужны `Population` / `Economy` | нет |
| `PlanetWarriors` | нет, нужен список `Warriors` | нет |
| `PlanetBoostInventions` | нет | да: `SelectCurrentInvention`, `AdvanceInventionProgress`, `RandomState`, таблицы |
| `StarListToTransitPlanetList` | не нужен вовсе | нет |
| `BuildListOfQuestPossibleLocations` | не нужен вовсе | нет (нужна galaxy/star/ship-модель) |

Итог: `FindPlanetByAdvancement` и `PlanetInventionLevel` — честный срез после
появления массива. `PlanetBoostInventions` — единственная функция кластера,
которая требует живого research-симулятора. Остальные — поля/массивы или
несвязанная galaxy-модель.

## Предлагаемый дизайн порта

### Поля

По сложившейся схеме `script_fun` не зависит от `models` и хранит собственные
копии полей (так сделано с goods, `script_fun.hpp:28-43`). Поэтому предлагается
зеркалировать научные поля в `PlanetInfo`, а не тянуть `models::Planet`:

```cpp
inline constexpr std::size_t k_planet_invention_track_count = 20;

struct PlanetInfo {
  // ...
  std::array<std::uint8_t, k_planet_invention_track_count> invention_levels{};
  std::uint8_t current_invention = 0;
  float current_invention_points = 0.0f;
  std::uint8_t research_level_percent = 0;
  std::uint8_t research_level_step = 0;
  std::uint32_t population = 0;
  std::uint8_t economy = 0;          // TPlanetEconomy, без зависимости от models
  std::vector<std::uint32_t> warriors;  // handles ShipInfo, 0 = nil
  // только для research-среза:
  std::uint32_t random_state = 0;    // TPlanet.RandomState
};
```

Причины:

- типы совпадают с `models::Planet` (`uint8_t[20]`, `uint8_t`, `float`,
  `uint32_t`), поэтому возможен прямой обмен при загрузке сейва/рантайме;
- `economy` лучше хранить как целое без проверки диапазона, потому что
  `PlanetEco` пишет любое `Int` в enum без валидации;
- `warriors` — handle'ы `ShipInfo`, а не `PlanetWarrior`/`models::Ship`:
  `PlanetWarriors` в оригинале возвращает указатель `TShip`, а скриптовый слой
  порта оперирует handle'ами.

Дефолты должны повторять `TPlanet.Create` (нули), а не
`InitGenerated` (`InitialLevel = 1`): заполнение реальными уровнями — дело
загрузчика сейва или генератора. `AddPlanet` в порту сейчас создаёт планету без
генерации, поэтому нули — корректный аналог «до InitGenerated».

### Чистый скоринг

`FindPlanetByAdvancement` стоит начать с чистой функции, не зависящей от
`ScriptFunState`:

```cpp
std::int32_t planet_advancement_score(
    const std::array<std::uint8_t, k_planet_invention_track_count>& levels);
```

Её можно оставить header-only в `script_fun.hpp` или в небольшом
`include/srhd/game/script_fun/planet_science.hpp` (без нового `.cpp` и без
правок CMake). Тесты тогда проверяют и саму формулу, и биндинг. Второй чистой
функцией позже может стать `planet_invention_progress_rate(...)`, но её нельзя
отрывать от таблиц `PlanetEconomyInfo` / `PlanetRaceMarket`.

### Запись массива

Обе array-функции должны писать напрямую в `std::shared_ptr<ArrayData>`:

- получить `data = array_argument(av[1], "...")`;
- `BuildList`: `data->items.clear()` (не `ArrayClear`, который оставляет
  placeholder);
- `StarList`: замена `data->items[i] = Value::from_dword(planet_handle)`,
  удаление `items.erase(items.begin() + i)`;
- пустой результат: `data->items.push_back(Value())` (`vkEmpty`);
- параллельные оценки `StarList` держать в локальном `std::vector<double>` и
  сортировать вместе с `items`; выделять `PDouble` как оригинал не нужно.

Для штрафов `StarList` надо проверять **оба** варианта, как оригинал:
`cell.as_dword() == planet->handle` или `cell.as_dword() == planet->id`.

### Порядок срезов

Рекомендуемый первый срез (условно D39):

1. `script_fun.hpp`: константа `k_planet_invention_track_count`, поля
   `invention_levels`, `current_invention`, `current_invention_points`,
   `research_level_percent`, `research_level_step`, `population`, `economy`,
   `warriors` в `PlanetInfo`.
2. Чистая `planet_advancement_score`.
3. Биндинги `PlanetPopulation`, `PlanetEco`, `PlanetCurInvention`,
   `PlanetCurInventionPoints`, `PlanetInventionLevel`, `PlanetWarriors`,
   `FindPlanetByAdvancement`.
4. Тесты на поля, формулу и выбор планеты.

Затем отдельными срезами:

5. `StarListToTransitPlanetList` — не требует новых научных полей, но требует
   аккуратной работы с массивами и handle/id.
6. `BuildListOfQuestPossibleLocations` — после появления `Star.Battle`,
   видимости созвездий (`StarToCon`/`Constellation`), `KellerTargetStar` и
   `Ship.OrderTarget`.
7. `PlanetBoostInventions` + `AdvanceInventionProgress` +
   `SelectCurrentInvention` — после появления `RandomState` в `PlanetInfo` и
   таблиц `PlanetInventionInfo`, `PlanetEconomyInfo`, `PlanetRaceMarket`,
   `GalaxyDifficultyTuning`.

Такой порядок даёт максимум живых вызовов (`FindPlanetByAdvancement`, 30) за
минимум новой модели и оставляет research-симулятор последним.

## План тестов (детерминированный)

Тесты — в существующем `tests/game/script_fun/script_fun_tests.cpp`
(добавить функцию и вызов в `main`, `script_fun_tests.cpp:4145-4205`).
RNG в `FindPlanetByAdvancement`, `StarListToTransitPlanetList` и `BuildList`
не участвует, поэтому сценарии полностью детерминированы.

1. `planet_advancement_score`:
   - все нули → `0`;
   - все единицы → `20 + 16 + 8 + 4 + 2 = 50`;
   - массив с `levels[0] = 8`, `levels[5] = 8`, `levels[7] = 8` — проверить
     вклад весов `7/5/11` и отсутствие двойного счёта;
   - граничные `8` во всех слотах → `8 * 50 = 400`.
2. `PlanetInventionLevel`: чтение и запись валидного индекса, независимость
   слотов.
3. `PlanetCurInvention` / `PlanetCurInventionPoints`: чтение/запись, `float`
   без потерь для типичных значений.
4. `PlanetPopulation` / `PlanetEco`: чтение/запись для `Economy = 0, 1, 2`;
   nil-планета оставляет результат `0`.
5. `PlanetWarriors`: count, handle по индексу, индекс вне диапазона → `0`.
6. `FindPlanetByAdvancement`:
   - три звезды, у планет заранее заданные `invention_levels`;
   - `Faction < 0` (все звёзды), `Faction = 0` (только коалиция без
     `custom_faction`), звезда с `custom_faction` исключается при `Faction >= 0`
     и не исключается при `Faction < 0`;
   - `percent = 0`, `50`, `100`; отдельно проверить banker's rounding на
     нечётной разности `MaxScore - MinScore`;
   - необитаемые планеты (`owner = 6`) не участвуют;
   - при равенстве `Abs(Score - TargetScore)` выбирается первая планета;
   - нет подходящих планет → `0`.
7. `StarListToTransitPlanetList`:
   - фиксированные координаты звёзд, чтобы `Detour` был предсказуем;
   - владельцы `0..4` проходят, `5` (доминион) и `6` (необитаемая) — нет;
   - веса по умолчанию `100` и явные веса;
   - штраф по handle и по `Planet.Id` — оба варианта;
   - удаление `Origin`/`Destination`, звезды без подходящей планеты;
   - `Count = 0` → одна пустая ячейка;
   - сортировка по возрастанию и сохранение порядка равных оценок.
8. `BuildListOfQuestPossibleLocations` (после появления полей):
   - сортировка `star_distances`, отсечки `MinDistance`/`MaxDistance`;
   - `sfCoalition` + пустой `custom_faction` + `Battle = 0` +
     `IsConstellationVisible` + `KellerTargetStar` исключение;
   - дополнительные звёзды-исключения;
   - звезда со `stKling` удаляется; цель доминаторского `stKling` удаляется;
   - пустой результат → пустая ячейка.
9. `PlanetBoostInventions` / `AdvanceInventionProgress`:
   - фиксированный `RandomState`, ожидаемая последовательность уровней
     сверяется с Pascal-оракулом (или с записанным фикстурным прогоном);
   - `CurrentInventionPoints > 100` строго; ровно `100` не завершает трек;
   - уровень не превышает `8`; все `8` → no-op;
   - подъём `ResearchLevelPercent` на `ResearchLevelStep` только когда нет
     разрешённых треков, и не выше `100`;
   - `Count <= 0` в `PlanetBoostInventions` не делает итераций.

## Интеграционный чек-лист

- [ ] `script_fun.hpp`: `k_planet_invention_track_count`, поля `PlanetInfo`.
- [ ] `script_fun.hpp`: при необходимости `k_ship_type_kling = 6` и
      `k_owner_coalition_last = 4` (для `StarList`/`BuildList`).
- [ ] `script_fun.cpp`: pure helper `planet_advancement_score` рядом с другими
      helper'ами (до `make_script_fun_builtins`).
- [ ] `script_fun.cpp`: биндинги добавить в секцию planet/galaxy-запросов
      (рядом с `FindPlanet`/`ControlledSystems`, `script_fun.cpp:3204-3275`).
- [ ] `script_fun.cpp`: для array-функций использовать `array_argument` и
      `ArrayData::items`, без `ArrayClear` там, где оригинал делает `Clear`.
- [ ] `StarList`: `space::point_distance` + `delphi_round`; сравнение штрафов
      по handle и по `id`.
- [ ] `tests/game/script_fun/script_fun_tests.cpp`: новые функции тестов и
      вызовы в `main`.
- [ ] Прогнать `ctest` (Release и ASan) после каждого среза.
- [ ] `PlanetBoostInventions` не включать в первый срез: сначала таблицы и
      `RandomState`, иначе получится заглушка, а не faithful-перенос.

## Открытые вопросы

1. Где источник истины для научных полей миссионных планет: `PlanetInfo`
   (зеркало) или прямой мост к `models::Planet`/сейву? Сейчас `AddPlanet`
   ничего не синхронизирует.
2. Готовы ли владельцы порта добавить `random_state` в `PlanetInfo`? Без него
   `PlanetBoostInventions` нельзя сделать faithful: `SelectCurrentInvention`
   и `NextRandomUnitFloat` используют именно планетный RNG.
3. Где хранить таблицы `PlanetInventionInfo`, `PlanetEconomyInfo`,
   `PlanetRaceMarket`, `GalaxyDifficultyTuning` — как константы
   `script_fun`, как конфиг или в отдельном `science`-модуле?
4. Для `StarList`: скрипты кладут в массив штрафов handle планеты или её
   `Id`? Оригинал принимает оба варианта; порт должен покрыть оба, но corpus
   стоит проверить.
5. `BuildList` требует `Star.Battle`, `IsConstellationVisible`,
   `KellerTargetStar`, `Ship.OrderTarget`. Расширять `ScriptFunState` или
   прокидывать значения из `GalaxyState`/`turn_extra`? `StarToCon` и модель
   созвездий в `script_fun` отсутствуют.
6. `PlanetEco` и `PlanetInventionLevel` в оригинале не проверяют диапазон.
   Повторять ли неопределённое поведение / писать «сырое» значение, или
   добавить безопасную проверку (отклонение от оригинала)?
7. `PlanetWarriors`: как связать `models::Planet::warriors` (полные `Ship`) с
   `ShipInfo`-handle'ами? Нужен ли отдельный список handle'ов или обратный
   индекс?
8. `star_distances` порта использует `stable_sort`, а оригинальный
   `RebuildStarDistances` — выбор с обменом (`aGalaxy.pas:11061-11081`).
   Порядок звёзд с одинаковым расстоянием может отличаться; важно ли это для
   порядка массива в `BuildList`?
