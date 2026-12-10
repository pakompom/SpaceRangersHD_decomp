# План реализации генерации галактики (file-level)

Планировочный документ (read-only исследование; существующие файлы, `port/cpp`
и общие дизайн-доки не менялись). Разворачивает высокоуровневый
`docs/galaxy-generation-design.md` в конкретный план по файлам и срезам.

Ссылки на Pascal — по `SRHDW-release-2025-10-13/source` (далее `source/...`),
ссылки на порт — по `port/cpp/...`. Все номера строк сверены с исходником.

Цель — получить **чистый детерминированный генератор** (`GeneratedGalaxy`) и
**мост** в `ScriptFunState`, который заполняет уже существующие записи
`StarInfo`/`PlanetInfo`/`ConstellationInfo`. Точная бит-в-бит карта не является
целью первого прохода: Delphi `System.Random` в предоставленных исходниках
недоступен (см. §2.3), поэтому геометрия помечается как документированное
расхождение.

---

## 1. Что уже есть

### 1.1 Записи `script_fun`, которые заполнит генератор

| Запись | Поля, нужные генерации | Где |
|---|---|---|
| `StarInfo` | `id`, `handle`, `name`, `x/y` (`int32`), `control_faction`, `custom_faction`, `battle`, `random_state`, `constellation` (handle) | `port/cpp/include/srhd/game/script_fun/script_fun.hpp:579-612` |
| `PlanetInfo` | `id`, `handle`, `name`, `star` (index), `owner`, `race`, `coalition_owned`, `no_landing`, `invention_levels[20]`, `economy`, `orbit_radius`, `orbit_angle_degrees`, `orbital_velocity`, `galaxy_id` | `script_fun.hpp:524-565` |
| `ConstellationInfo` | `id`, `handle`, `name`, `visible`, `stars` (handles), `adjacent` (handles), `home_distance_tier` | `script_fun.hpp:635-643` |
| `ScriptFunState` | `stars`, `planets`, `constellations`, `objects`, `next_planet_id`, `main_pirate_planet`, `random_state`, `player_race`, `galaxy_tech_level`, `current_turn` | `script_fun.hpp:688-927` |

Готовые helper'ы, которые будет вызывать мост:

- `AddStar(name, x, y)` — `script_fun.hpp:867-868`, реализация `script_fun.cpp:2285-2296`;
- `AddPlanet(name)` — `script_fun.hpp:865`, реализация `script_fun.cpp:2254-2269`
  (сам выставляет `galaxy_id` из `next_planet_id` и `coalition_owned`);
- `AddConstellation(name)` — `script_fun.hpp:912`, реализация `script_fun.cpp:2438-2446`;
- `AssignStarToConstellation(con, star)` — `script_fun.hpp:913-914`, реализация
  `script_fun.cpp:2448-2457` (заполняет обе стороны, `stars.push_back` в порядке вызова);
- `RegisterObject` — `script_fun.cpp:2318-2327`;
- `delphi_round` (`std::nearbyint`, кругление к чётному) — **file-local**,
  `script_fun.cpp:558-560`; мосту нужен свой эквивалент.

`update_planet_owner_flags` (выводит `coalition_owned` из `owner`) —
`script_fun.cpp:267`; вызывается внутри `AddPlanet`.

### 1.2 Загрузчики конфигов, которые уже есть

- `resources::ConfigTree` — `port/cpp/include/srhd/resources/config_tree.hpp:27-105`.
  Умеет `load_from_encrypted_dat_file` (`:85`) для `CFG/<Lang>/Lang.dat` и
  `CFG/<lang>/Main.dat`; реальные файлы проверяются в
  `port/cpp/tests/resources/resources_tests.cpp:518-534`.
- `game::config::load_micro_module_templates(const ConfigTree&)`
  — `include/srhd/game/config/micro_module.hpp:163-164`.
- `game::config::load_weapon_templates` — `include/srhd/game/config/weapon_info.hpp`.
- `game::config::load_hull_fragility` — `include/srhd/game/config/hull_fragility.hpp`.
- `game::config::k_item_type_names` / `k_ship_type_names` — статические таблицы,
  `src/game/config/names.cpp`.
- Слайс уже грузит `CFG/Eng/Lang.dat` и читает `MicroModuls` и
  `Items.Hull/Weapon`: `port/cpp/tools/srhd_vita_slice.cpp:508-552`.
  Блоки генерации (`Star`, `PlanetName`, `Constellations.*`, `Data.Star`,
  `SE.Planet`) пока **не** читаются — их надо добавить (§3).

### 1.3 Чего у порта нет

- `StarInfo::x/y` — `int32` (`script_fun.hpp:583-584`), а `TStar.Position` —
  `TPointF`/`Single` (`aGalaxy.pas:620`). Субъединичная точность теряется.
- Нет полей `StarInfo::radius`, `system_radius`, `safe_radius`,
  `damage_radius`, `map_diameter`, `background_image`.
- Нет `PlanetInfo::radius`, `government`; `owner` хранится, но `race`,
  `invention_levels`, `economy`, орбита заполняются только тестами.
- `ConstellationInfo` не хранит `MapCenter`/полигоны — только скриптовую часть.
- Нет слоя, который по seed создаёт тела; `ScriptFunState` заполняется
  точечными `Add*`.

---

## 2. Точный алгоритм генерации

Полный проход новой игры — `TThreadCreateNewGame.Execute`
(`source/screens/fGameSettings.pas:33+`), а не `GenerateGalaxyLayout`. Ниже —
шаги от `TGalaxy.Create` до заполненной галактики, в порядке исполнения.

### 2.1 Константы и производные значения

| Константа | Значение | Где |
|---|---:|---|
| `ConstellationCount` | 20 | `aGalaxy.pas:846` |
| `GalaxyStarCount` | 73 | `aConst.pas:219`, читается из `Constellations.GalaxyCountStars` `aConst.pas:1549-1551` |
| `GalaxySizeX` | 145 | `aConst.pas:221`, `aConst.pas:1555-1557` |
| `GalaxySizeY` | 100 | `aConst.pas:220`, `aConst.pas:1552-1554` |

Производные (при дефолтах; формулы точные):

```
MinimumConstellationDistance = Round(Sqrt(GalaxySizeY*GalaxySizeY / ConstellationCount) * 0.75)
                             = Round(Sqrt(10000/20) * 0.75) = Round(16.77) = 17   -- aGalaxy.pas:6255
MinimumArea = GalaxySizeX*0.52*GalaxySizeY / ConstellationCount = 145*0.52*100/20 = 377.0      -- :6256
MaximumArea = GalaxySizeX*1.5*GalaxySizeY    / ConstellationCount = 145*1.5*100/20 = 1087.5    -- :6257
Steps       = Trunc(GalaxySizeY / Sqrt(ConstellationCount) / 3 * 0.5) + 1 = 4                  -- :6181
```

`BuildConstellationPolygonsAndAdjacency` даёт первым 8 созвездиям
`Steps + 20 = 24` шага роста, затем `Inc(Steps,20)` и остальным тоже `24`
(`aGalaxy.pas:6182-6190`), т.е. при дефолтах все 20 растут одинаково.

### 2.2 Два RNG-потока

Поток **A — `Galaxy.RandomState`** (`NextRandomIntRange`):

```
Seed := Seed * 7981 + 567 + Seed div 7981;
if Seed = OldSeed then Seed := Seed * 7281 + 517 + Seed div 7181;
Result := Seed mod Cardinal(upper - lower + 1) + lower;   -- aMyFunction.pas:201-214
```

`NextRandomUnitFloat` имеет **другие** константы
(`Seed*7981+5671`, fallback `*5331+3417`, `Frac(Seed/10011001)`) —
`aMyFunction.pas:234-246`; `NextRandomFloatRange` — `*7931`, fallback `*7311`
(`aMyFunction.pas:218-230`). Это надо переносить буквально.

Поток **A** используется для: seed'ов звёзд (`aGalaxy.pas:4481`), seed'ов
планет (`aPlanet.pas:262`), числа планет/обитаемых (`aGalaxy.pas:4587-4588`),
`DominatorSeries` (`:4601`), астероидов (`:4609-4619`), фонов (`fGameSettings.pas:210-222`),
имён планет (`:290`), перекраски фракций (`:471-487`) и всей `InitGenerated`
планеты (орбита/владелец/экономика/наука — `RandomState` планеты).

Поток **B — Delphi `System.Random`** через `RandomIntRange`:

```
Result := Random(BoundB - BoundA + 1) + BoundA;   -- aMyFunction.pas:134-138
```

Он переинициализируется в начале раскладки:
`System.RandSeed := aGalaxy.Galaxy.GenerationSeed` (`aGalaxy.pas:6249`).
Используется для: выбора варианта звезды (`aGalaxy.pas:4563`), центров
созвездий (`:6300-6351`), координат звёзд (`:6458-6459`), перераспределения
созвездия при `I > 50` (`:6434`).

### 2.3 Восстановимость Delphi `System.Random` — **нет**

`source/runtime/System.pas` только **объявляет** `RandSeed` (`:61`),
`Randomize` (`:69`), `RandomRange` (`:71`), `RandomUnitExtended` (`:73`); тел и
алгоритма LCG в предоставленных исходниках нет. Следовательно, поток **B**
из этих исходников **не восстановим**, и точная бит-в-бит карта невозможна.

**Решение (документированное расхождение):** собственный seeded PRNG с
**тем же порядком вызовов**, что и `System.Random`, но с явно зафиксированной
константой, например Delphi-совместимый 32-битный LCG
`seed := seed*0x08088405 + 1`, `value := (uint64(seed) * n) >> 32`. Это
реконструкция из общих знаний о Delphi RTL, **не** из `source/`; поэтому:

- помечается как `SystemRandomSubstitute` и фиксируется в шапке `generation.cpp`;
- тесты проверяют **структурные инварианты**, а не golden-координаты;
- при появлении реального `System.Random` его можно подставить без изменения
  порядка вызовов.

Поток **A** воспроизводим полностью; его уже частично повторяют
`core::step_random_seed`/`seeded_random_int_range` (`src/core/rng.cpp`) и
`simulation::detail::next_int_range` (`src/game/simulation/detail/random.cpp`),
но `core::random_int_range` — **не** `NextRandomIntRange` (там нет `+ Seed div 7981`),
поэтому генератор должен брать `simulation::detail`-подобную формулу или свою.

### 2.4 Порядок розыгрышей (нумерованные шаги)

1. **`TGalaxy.Create`** (`aGalaxy.pas:772-871`): `Randomize;
   GenerationSeed := RandomIntRange(100000, MaxInt); RandomState := GenerationSeed;
   ConstellationCount := 20` (`:838-846`); создаются списки; счётчики
   `NextConstellationId=1`, `NextStarId=1`, `NextPlanetId=1` (`:862-865`).
   При явном seed (`CustomRules.Enabled` и непустой seed)
   `GenerationSeed`/`RandomState` перезаписываются
   (`fGameSettings.pas:73-78`).

2. **Создание 73 `TStar`** (`fGameSettings.pas:190-194`): каждый
   `TStar.Create` делает
   `GenerationSeed := NextRandomIntRange(100000, MaxInt, Galaxy.RandomState);
   RandomState := GenerationSeed` (`aGalaxy.pas:4477-4483`). То есть поток **A**
   продвигается 73 раза ещё **до** раскладки. `Id` — 1-based (`:4479-4480`).

3. **`GenerateGalaxyLayout(PlayerRace)`** (`aGalaxy.pas:6229-6511`):
   1. `System.RandSeed := GenerationSeed` (`:6249`).
   2. Очистка и создание 20 созвездий (`:6250-6254`); расчёт
      `MinimumConstellationDistance`/`MinimumArea`/`MaximumArea` (`:6255-6257`).
   3. До 1000 попыток (`:6259, :6412-6413`): построение сетки 5×5
      (`Coordinate := 5 ... SplitChainByPoints`, `:6264-6273`); перемешивание
      `RaceOrder[0..7]` через поток **A** (`:6274-6287`); обмены коалиционных
      позиций, пока `PlayerRace = RaceOrder[HumanPosition]` (`:6288-6297`).
   4. Восемь первых созвездий ставятся по фиксированным якорям с
      `RandomIntRange(0,2)` (поток **B**) (`:6298-6330`); скрытое созвездие
      `Constellations.Count-1` ставится рядом со специальным соседом
      (`:6331-6340`); созвездия `8..Count-2` получают случайные центры с
      отбраковкой по краям/сетке/`MinimumConstellationDistance` до 100 попыток
      (`:6341-6375`).
   5. `BuildConstellationPolygonsAndAdjacency` (`:6377`) — см. шаг 4.
   6. `NormalizeOutlineSegmentOrder`, `BuildConstellationOutlineJunctions`,
      `SimplifyConstellationOutline` (`:6382-6385`); проверка площади,
      самопересечений, пересечений контуров и доли осевых связей
      (`AxisLinks*7 > TotalLinks` → невалидно) (`:6388-6411`).

4. **Геометрия созвездий** (`BuildConstellationPolygonsAndAdjacency`,
   `aGalaxy.pas:6171-6225`): `Step := 3` (`:6174`); каждому созвездию
   `GenerateBoundaryRaySamples(128)` (`:6179`); `Steps` по формуле выше
   (`:6181`); рост лучей по `Step` с остановкой на чужой группе (`:6191-6210`);
   извлечение полигонов `ExtractFollowingGroup` (`:6211-6214`); соседство
   добавляется **симметрично**:
   ```pascal
   if Constellation.SharesOutlineSegment(Other) then begin
     Constellation.AddAdjacentConstellation(Other);
     Other.AddAdjacentConstellation(Constellation);
   end;                                              -- aGalaxy.pas:6219-6222
   ```
   `SharesOutlineSegment` считает созвездие соседом себе (`:7440-7443`),
   `AddAdjacentConstellation` подавляет дубликаты (`:7432-7436`),
   `ResetGeneratedMapShape` очищает `Adjacent`/`Stars` (`:7452-7459`).

5. **Назначение членства** (`aGalaxy.pas:6425-6449`), до координат:
   ```pascal
   if (I = 70) or (I = 71) then ConstellationIndex := Constellations.Count - 1  // 19
   else begin
     if I < 65 then ConstellationIndex := I mod 18
     else begin
       ConstellationIndex := 18;
       if I > 68 then ConstellationIndex := I mod (Constellations.Count - 1);    // I mod 19
     end;
     if (I > Galaxy.Stars.Count / 1.46) and (System.Random < 0.6) then
       { выбрать созвездие с максимальной площадью на звезду }
   end;                                               -- :6427-6446
   ```
   `73/1.46 = 50.0`, значит перераспределение включается при `I >= 51`.
   `AddStar` пишет обратную ссылку `Star.Constellation` (`:7425-7429`).

6. **Координаты звёзд** (`aGalaxy.pas:6450-6477`): `Bounds := OutlineBounds`,
   `MinimumStarDistance := Round(Sqrt(area / (Stars.Count div Constellations.Count)) * 0.5)`
   (`:6452`), `FuelRange := CalculateGeneratedFuelCapacity(Round(FuelTanksBaseSize *
   EquipmentSizeFactors[5]), 1)` (`:6453`). Координаты тянутся потоком **B**
   внутри границ (`:6458-6459`) и отбраковываются: отступы X `8..GalaxySizeX-8`,
   Y `5..GalaxySizeY-8`, `Constellation.ContainsPoint`, `not IsPointNearOutline`,
   `NearestDistance >= 4`, `<= FuelRange` (или `Attempts >= 20` при
   `NearestDistance >= MinimumStarDistance`) (`:6460-6476`). **Замечание:**
   `PlayerRace <> ConstellationIndex` (`:6475`) сравнивает байт расы с индексом
   созвездия — повторить буквально.

7. **Связность** (`aGalaxy.pas:6479-6507`): запрещены пары с
   `Abs(dx) < 7.0` и `Abs(dy) < 2.0` (`:6489-6490`); нужно ≥ 3 «прыжков» в
   пределах `FuelRange` (`:6494-6505`); затем `BuildConstellationStarGraphs`
   (`:6506-6507`). До 50 попыток (`:6508-6509`).

8. **`GenerateSystemContents`** по звёздам в порядке индексов
   (`fGameSettings.pas:230-269`):
   - имя: `NameIndex := Stars.IndexOf(Self) mod LanguageDataConfig.GetBlock('Star').GetParamCount`
     (`aGalaxy.pas:4550-4552`);
   - вариант звезды: `Star.Terron`/`Star.04` для индекса 2, иначе взвешенный
     выбор по `StyleStar`/`Star.Priority` через поток **B** (`:4553-4573`);
   - `Radius`/`SafeRadius`/`DamageRadius`/`SystemRadius := Radius` (`:4575-4580`);
   - количество планет (`:4582-4591`):

     | Индекс | `TotalPlanets` | `Inhabited` |
     |---|---:|---:|
     | 2 | 7 | 0 (Solar) |
     | 0..4 | 6 | 3 |
     | 70 | 3 | 10 (главная пиратская) |
     | 71 | 5 | 11 |
     | иначе | `NextRandomIntRange(3,6,RandomState)` | см. ниже |

     Для «иначе»: `Inhabited := Round(Total div 2 + NextRandomIntRange(0,1,RandomState))`,
     затем `if Inhabited > 2*Total/3 then Inhabited := Round(2*Total/3)`,
     затем `if Inhabited > 3 then Inhabited := 3` (`:4588-4590`);
   - на каждую планету `TPlanet.Create` (поток **A** продвигается для seed'а
     планеты, `aPlanet.pas:262`) и `InitGenerated(Self, TotalPlanets, Inhabited)`
     **до** добавления в `Planets`/`Galaxy.Planets` (`aGalaxy.pas:4592-4597`).
     Поэтому внутри `InitGenerated` `Star.Planets.Count` = число уже готовых
     планет (0-based текущей);
   - `ControlFaction := sfCoalition`, `Battle := 0`,
     `DominatorSeries := NextRandomIntRange(0,2,RandomState)` (`:4598-4601`);
   - астероиды (`:4607-4632`, не нужны для биндингов), в конце
     `RefreshMapDiameterAndStats` (`:4636`).

9. **`TPlanet.InitGenerated`** (`aPlanet.pas:311-...`):
   - ветка Solar для `Inhabited = 0`: фиксированные орбиты/владельцы по
     `Star.Planets.Count` (`:347-514`);
   - иначе владелец/раса по индексу **позиционного** созвездия
     (`FindConstellationIndexForStar` через `ContainsPoint`, `aGalaxy.pas:5975-5983`):
     `0,6 → Maloc`, `1,5 → Peleng`, `2,7 → Human`, `3,8 → Feyan`, `4,9 → Gaal`,
     иначе `NextRandomIntRange(0,4,RandomState)` (`aPlanet.pas:547-560`);
     затем возможна балансировка на наименее представленную расу (`:562-586`).
     **Важно:** это `ContainsPoint`, а не сохранённый `Star.Constellation`;
   - орбита: первая `Radius + Star.SystemRadius + 350`, далее
     `Prev.Orbit.Radius + Prev.Radius + Radius + 200 +
     Round(200 - RemapClamped(Star.Planets.Count,1,6,0,200))` (`:690-696`);
   - `OrbitalVelocity := (NextRandomIntRange(0,1,RandomState)*2 - 1) *
     (4.5 - Star.Planets.Count/2)`; `Orbit.AngleDegrees :=
     NextRandomIntRange(0,359,RandomState)` (`:697-698`);
   - `Government := NextRandomIntRange(0,4,RandomState)`, затем пороги
     `PlanetRaceMarket[RaceId].GovernmentRollThresholds` от `pgDemocracy downto
     pgAnarchy` (`:753-759`);
   - `Economy`: `EconomyRoll := NextRandomIntRange(1, Ag+Mixed+Industrial, RandomState)`;
     `<= Ag → Agricultural`, `<= Ag+Ag → Mixed` (**буквальный баг: вес Ag
     прибавлен дважды**), иначе `Industrial` (`:761-766`);
   - наука: `InventionLevels[0..19] := PlanetInventionInfo[i].InitialLevel` (=1),
     `CurrentInvention := 0`, `CurrentInventionPoints := 0`,
     `ResearchLevelPercent := 30`, `BoostInventionLevels(PlanetRaceMarket[RaceId].InitialInventionBoostCount)`,
     затем `ResearchLevelPercent := NextRandomIntRange(20,40,RandomState)`,
     `ResearchLevelStep := NextRandomIntRange(5,10,RandomState)` (`:769-775`).

10. **Наука, детали**: `PlanetInventionInfo` — все `InitialLevel = 1`,
    `RequiredMainTechLevel` 1..8 (`aConst.pas:1301-1321`);
    `InitialInventionBoostCount` = 5,6,7,8,9 для рас 0..4
    (`aConst.pas:880,897,914,931,948`). `BoostInventionLevels` инкрементирует
    текущий трек и вызывает `SelectCurrentInvention` (`aPlanet.pas:3635-3644`);
    последний тянет `NextRandomIntRange(0,19,RandomState)`, проверяет
    `ResearchLevelPercent > Round(InventionLevels[Track]*12.5)`,
    `RequiredMainTechLevel <= InventionLevels[7]`, `InventionLevels[Track] <=
    InventionLevels[7]` и `NextRandomUnitFloat(RandomState) <= Chance` (Chance
    растёт с 0.03) (`aPlanet.pas:3648-3677`). При стартовом
    `ResearchLevelPercent = 30` выбираются треки уровня 1..2; после boost
    стартовые уровни 1..3.

11. **`HomePlanet`/`SpecialStar`** (`fGameSettings.pas:226-268`): `HomePlanet`
    — первая планета с `OwnerId = RaceToOwner(PlayerRace)`; `SpecialStar` —
    самая дальняя от дома звезда (тай-брейк по близости к краю карты), `nil`
    на момент первого прохода. Из-за `if Star <> SpecialStar` в цикле
    `SpecialStar` генерируется позже как **Terron-система**
    (`GenerateSystemContents(True)`, `:233-238`), т.е. порядок «сначала обычная,
    потом перегенерация Terron» — существенная тонкость.

12. **Имена планет** (`fGameSettings.pas:270-301`): последняя звезда
    переименовывается в `SpecialStar.Name`; пустые имена планет заполняются из
    пулов `LanguageDataConfig.GetBlock('PlanetName').GetBlock(OwnerInfo[OwnerId].InternalName)`
    с удалением использованных; для первых 5 звёзд `K := 0`, иначе случайный
    индекс потоком **A** (`:290`); fallback `Star.Name + '-' + (J+1)`.

13. **`HideSpecialConstellation`** (`aGalaxy.pas:6515-7069`): находит
    `IdToConstellation(20)` (`:6549`), выбирает лучшего соседа по площади,
    переносит контуры скрытого созвездия в соседа, но **оставляет** скрытое в
    списке (`:7052-7053`). `GalaxySectors` по-прежнему возвращает 20, звёзды
    70/71 остаются в скрытом.

14. **`RefreshTechLevel`**, **`RebuildStarDistances`**
    (`fGameSettings.pas:328-329`): `TGalaxy.RebuildStarDistances`
    (`aGalaxy.pas:2640-2647`) вызывает `TStar.RebuildStarDistances`
    (`:11061-11082`): массив всех звёзд с `Round(PointDistance)`, сортировка по
    возрастанию, сам себе — 0.

15. **`InitializeConstellationDistanceTiers`** и **`Visible`**
    (`fGameSettings.pas:494-501`; `aGalaxy.pas:5987-6010`): домашнее созвездие
    и делящие с ним контур получают tier 0, остальные 3; двумя проходами
    соседи tier 0/1 получают 1/2; созвездия лидеров доминиаторов
    принудительно 3 (`:6007-6009`). `Visible := True` только у созвездий,
    `SharesOutlineSegment(HomePlanet.CurrentStar.Constellation)` (`:497-501`).

> Замечания к порядку, обязательные для детерминизма: поток **A**
> продвигается 73× при создании звёзд, затем планеты продвигают его в порядке
> создания, а фоны (`fGameSettings.pas:210-222`) и имена планет (`:290`)
> продвигают его **между** раскладкой и содержимым систем. Любое добавление
> или удаление броска сдвигает всё последующее.

---

## 3. Данные и конфиги

Что нужно генератору, откуда это в оригинале, и что реально доступно порту.

| Данные | Источник в оригинале | Файл | Порт сейчас | Рекомендация |
|---|---|---|---|---|
| `Constellations.GalaxyCountStars/GalaxySizeX/Y` | `aConst.pas:1549-1557` | `Lang.dat` | нет | читать `Lang.dat`, дефолты 73/145/100 |
| Имена звёзд (список `Star`) | `aGalaxy.pas:4550-4552` | `Lang.dat` | нет | загрузчик `Star` |
| `Star.*`, `Star.Terron`, `Star.04`, `StyleStar` | `aGalaxy.pas:4553-4573` | **`Main.dat`** (`GameDataConfig`) | нет | загрузчик `Data.Star`/`StyleStar` или fallback |
| `SE.Planet` (радиусы/шаблоны) | `Globals.pas` (см. дизайн §3.7) | **`Main.dat`** | нет | загрузчик `SE.Planet` или fallback |
| `SE.Sputnik` | `aPlanet.pas:452-453,703` | **`Main.dat`** | нет | не нужен для биндингов |
| `PlanetName` (пулы по владельцу + `Solar`) | `aPlanet.pas:350,596`; `fGameSettings.pas:271-301` | `Lang.dat` | нет | загрузчик `PlanetName` |
| `Constellations.Name.N` | `aGalaxy.pas:7820` | `Lang.dat` | нет | загрузчик, ключ `Name.<index+1>` |
| `PlanetInventionInfo` | `aConst.pas:1301-1321` | исходник | — | **константа** |
| `PlanetRaceMarket` (boost + thresholds) | `aConst.pas:878-959` | исходник | — | **константа** |
| `EquipmentSizeFactors` | `aConst.pas:1299` | исходник | — | **константа** (см. ниже) |
| `FuelTanksBaseSize`, `FuelCapacityByLevel` | `aConst.pas:2440-2442` | equipment config | нет | нужен загрузчик для точного `FuelRange`, иначе fallback |
| `GoodsMarket` (стоки/цены) | `aConst.pas` | исходник | **есть** в `ScriptFunState::goods_market` `script_fun.hpp:758-762` | использовать |
| Имена `Month.*` | `aConst`/`Lang.dat` | `Lang.dat` | **есть** в `state.month_names` `script_fun.hpp:741-743` | не относится к генерации |

Важные уточнения:

- **`Constellations.Name`, а не `Sector.*`.** `TConstellation.GetName`
  использует `LocalizedText('Constellations.Name.' + IntToStr(Index+1))`
  (`aGalaxy.pas:7816-7822`), ключ по **позиции** в списке, а не по `Id`.
  `Sector.*` и `Month.*` в генерации не участвуют.
- **`EquipmentSizeFactors` — `array[1..5]`** (`aConst.pas:80`), значения
  `(2.0, 1.5, 1.0, 0.7, 0.5)`, поэтому индекс `[5] = 0.5`, `[1] = 2.0`.
  В `GenerationConfig` нельзя класть 0-based `std::array<float,5>` без
  пересчёта — нужны либо именованные поля, либо 1-based helper.
  Ошибка в этом сдвиге ломает `FuelRange` и раскладку.
- **`RaceId` по умолчанию 0.** `TPlanet.Create` (`aPlanet.pas:255-268`) не
  присваивает `RaceId`; классовые поля Delphi обнулены, значит у необитаемой
  планеты `RaceId = 0` (Maloc), и наука использует `PlanetRaceMarket[0]`.
  Мост должен сохранять это поведение (не бросать по `OwnerId=6`).
- **`FindConstellationIndexForStar` = `ContainsPoint`.** Владелец/раса планеты
  зависит от геометрического попадания, а не от заранее назначенного
  `Star.Constellation`. Минимальный генератор без полигонов должен либо
  реализовать простое разбиение (Voronoi/сетка), либо использовать индекс
  `star.constellation` как замену — это **расхождение**, его надо явно
  пометить.

Классификация:

- **Константы** (переносить как код): 20, 73/145/100 (дефолты),
  `PlanetInventionInfo`, `PlanetRaceMarket`, `EquipmentSizeFactors[1..5]`,
  тождества `Owner↔Race` 0..4, таблица числа планет.
- **Конфиг из `Lang.dat`**: имена звёзд/планет/созвездий,
  `Constellations.Galaxy*`.
- **Конфиг из `Main.dat`**: `Data.Star`, `StyleStar`, `SE.Planet`,
  `SE.Sputnik`.
- **Синтетика (fallback)**: радиусы звёзд/планет и имена, если файлов нет.

Порт технически **может** читать оба файла (`ConfigTree::load_from_encrypted_dat_file`),
но загрузчиков этих блоков пока нет — их надо добавить (§4).

---

## 4. Модуль

### 4.1 Файлы и сборка

```
port/cpp/include/srhd/game/galaxy/generation.hpp
port/cpp/src/game/galaxy/generation.cpp
port/cpp/include/srhd/game/galaxy/generation_config.hpp
port/cpp/src/game/galaxy/generation_config.cpp
port/cpp/tests/game/galaxy/generation_tests.cpp
```

Библиотека `srhd_game_generation` (STATIC) в `CMakeLists.txt` рядом с
`srhd_game_galaxy` (`CMakeLists.txt:70-77`):

- `generation.cpp` зависит только от `srhd_core` (RNG) и стандартной библиотеки;
- `generation_config.cpp` зависит от `srhd_resources` (`ConfigTree`);
- **не** линкует `srhd_game_script_fun` — генератор чистый.

Тест `generation_tests` регистрируется по образцу `galaxy_tests`
(`CMakeLists.txt:332-335`).

### 4.2 Записи и API

```cpp
namespace srhd::game::galaxy {

enum class GeneratedSystemKind { kNormal, kSolar, kTerron, kPirateMain, kPirate };

struct GeneratedStar {
  std::uint32_t id = 0;            // 1-based, порядок создания
  std::u16string name;
  float x = 0.0f, y = 0.0f;        // TStar.Position (Single)
  std::int32_t system_radius = 0;
  std::int32_t radius = 0;
  float safe_radius = 0.0f;
  float damage_radius = 0.0f;
  std::int32_t map_diameter = 0;
  std::int32_t background_image = -1;
  std::int32_t control_faction = 0;   // sfCoalition при генерации
  std::u16string custom_faction;      // пусто
  std::int32_t battle = 0;
  std::uint32_t random_state = 0;     // TStar.RandomState
  std::int32_t constellation = -1;    // индекс в constellations, -1 = нет
};

struct GeneratedPlanet {
  std::uint32_t id = 0;            // 1-based, порядок создания
  std::int32_t star = -1;          // индекс в stars
  std::u16string name;
  GeneratedSystemKind kind = GeneratedSystemKind::kNormal;
  float orbit_radius = 0.0f;
  float orbit_angle_degrees = 0.0f;
  float orbital_velocity = 0.0f;
  std::int32_t radius = 0;
  std::uint8_t owner = 6;          // oiUninhabited
  std::uint8_t race = 0;           // RaceId (0 у необитаемых)
  std::uint8_t government = 0;
  std::uint8_t economy = 0;        // TPlanetEconomy
  std::array<std::uint8_t, 20> invention_levels{};
  std::uint8_t research_level_percent = 0;
  std::uint8_t research_level_step = 0;
  bool is_main_pirate_planet = false;
};

struct GeneratedConstellation {
  std::uint32_t id = 0;            // 1..20
  float center_x = 0.0f, center_y = 0.0f;   // MapCenter
  bool visible = false;
  std::uint8_t home_distance_tier = 3;
  std::vector<int> stars;          // индексы в stars, порядок AddStar
  std::vector<int> adjacent;       // индексы созвездий, симметрично
};

struct GeneratedGalaxy {
  std::uint32_t generation_seed = 0;
  std::uint32_t galaxy_random_state = 0;  // финальное значение потока A
  std::vector<GeneratedStar> stars;
  std::vector<GeneratedPlanet> planets;
  std::vector<GeneratedConstellation> constellations;
  int home_star = -1;
  int home_planet = -1;
  int special_star = -1;
  int main_pirate_planet = -1;
};

struct GenerationConfig {
  std::uint32_t star_count = 73;
  std::int32_t size_x = 145;
  std::int32_t size_y = 100;
  std::uint8_t constellation_count = 20;
  std::uint8_t player_race = 2;    // oiHuman
  // 5 значений как в aConst (1-based [1..5]); явная функция доступа:
  std::array<float, 5> equipment_size_factors{2.0f, 1.5f, 1.0f, 0.7f, 0.5f};
  int fuel_tank_base_size = 0;                 // 0 = fallback
  std::array<std::uint8_t, 9> fuel_capacity_by_level{};
  std::array<int, 3> economy_weights{1, 1, 1}; // Ag/Mixed/Industrial
  std::array<RaceMarket, 5> race_market{};     // из aConst
  std::array<InventionTrack, 20> invention_tracks{};
  std::array<std::vector<std::u16string>, 8> planet_names; // по owner 0..7
  std::vector<std::u16string> star_names;
  std::vector<std::u16string> constellation_names;
  std::vector<StarTemplate> star_templates;    // Data.Star / fallback
  std::vector<PlanetTemplate> planet_templates;
};

GeneratedGalaxy generate_galaxy(std::uint32_t seed,
                                const GenerationConfig& config);

// отдельный слой (зависит от srhd_resources)
GenerationConfig load_generation_config(
    const resources::ConfigTree& language,
    const resources::ConfigTree* main_data = nullptr);

} // namespace srhd::game::galaxy
```

Требования к `generate_galaxy`:

- чистая: без глобального RNG, статики, `ScriptFunState` и handle'ов;
- детерминированная: `generate_galaxy(s,c)` дважды даёт равный `GeneratedGalaxy`;
- хранит float-координаты, решение об округлении — на мосте;
- **не** моделирует `HideSpecialConstellation` геометрически в G1..G4 (см. §6);
- `equipment_size_factors` индексируется как 1-based (helper
  `size_factor(config, i)` = `config.equipment_size_factors[i-1]`).

---

## 5. Мост в `ScriptFunState`

Файлы:

```
port/cpp/include/srhd/game/galaxy/bridge.hpp
port/cpp/src/game/galaxy/bridge.cpp
```

Библиотека `srhd_game_generation_bridge` (или часть `srhd_game_generation`)
линкует `srhd_game_generation` + `srhd_game_script_fun`. Генератор от
`script_fun` не зависит.

API:

```cpp
namespace srhd::game::galaxy {
void apply_generated_galaxy(const GeneratedGalaxy& galaxy,
                            script_fun::ScriptFunState& state);
}
```

Порядок (повторяет `TGalaxy` + `AddStar`/`AddPlanet`/`AddConstellation`):

1. **Сброс**: очистить `state.stars/planets/constellations/objects/items/...`,
   сбросить `next_ship_id`, `next_planet_id`, `main_pirate_planet`,
   `current_turn = 0`, `state.random_state = galaxy.generation_seed`,
   `state.player_race`; задать `galaxy_tech_level` (0, если не считается).
   Отдельного `ScriptFunState::clear()` нет — очистка выполняется в мосте явно.
2. **Созвездия**: для каждого `GeneratedConstellation` в порядке `id`
   `AddConstellation(name)` (имя из конфига или пустое), сохранить
   `con_handle[id-1]`; выставить `visible`, `home_distance_tier`.
   `AddConstellation` даёт `id = index+1`, что совпадает с порядком 1..20
   (`script_fun.cpp:2438-2446`).
3. **Звёзды**: для каждого `GeneratedStar` в порядке `id`
   `AddStar(name, delphi_round(x), delphi_round(y))`; сохранить
   `star_handle[id-1]`; выставить `random_state`, `control_faction`,
   `custom_faction`, `battle`, `constellation = con_handle[c]` (0 если нет).
   `delphi_round` — собственный аналог `std::nearbyint`
   (см. `script_fun.cpp:558-560`; тот файл-local, не переиспользуется).
4. **Членство**: для каждого созвездия в порядке `GeneratedConstellation::stars`
   вызвать `AssignStarToConstellation(con_handle[c], star_handle[s])`; порядок
   вызова задаёт `ConstellationInfo::stars` так же, как `AddStar` в оригинале.
5. **Планеты**: для каждого `GeneratedPlanet` в порядке `id` (порядок создания
   = порядок `Galaxy.Planets`) вызвать `AddPlanet(name)`; затем выставить
   `star = star handle?` — **осторожно**: `PlanetInfo::star` в порте это
   `int32` индекс/id, а `script_fun` хранит `PlanetInfo::star` как число
   (`script_fun.hpp:533`); выставить согласно принятой в порте конвенции
   (см. `PlanetToStar`, `star_distances`), `owner`, `race`, `economy`,
   `coalition_owned`, `no_landing`, `invention_levels`, `orbit_radius`,
   `orbit_angle_degrees`, `orbital_velocity`. `galaxy_id` уже выставлен
   `AddPlanet` (`next_planet_id`, монотонно), поэтому порядок планет обязан
   совпадать с оригиналом.
6. **Соседство**: для каждого `GeneratedConstellation::adjacent` добавить
   `con_handle[a]` в `ConstellationInfo::adjacent` (симметрия уже в
   `GeneratedGalaxy`; мост только переводит индексы в handle'ы).
7. **Прочее**: `state.main_pirate_planet = planet_handle[g.main_pirate_planet]`;
   `state.player_race`; при желании `state.random_state =
   galaxy.galaxy_random_state`.

Что мост **теряет** (нужно отметить в коде):

- `GeneratedStar::radius/system_radius/safe_radius/damage_radius/map_diameter/
  background_image` — в `StarInfo` полей нет;
- `GeneratedPlanet::radius/government` — в `PlanetInfo` полей нет;
- `GeneratedConstellation::center_x/y` — в `ConstellationInfo` нет.
  Полигоны/центры остаются только в генераторе (для G2/G3 и будущей геометрии).
- `float → int` координат (`x/y`).

Если позже понадобятся радиусы/government, сначала расширить `StarInfo`/
`PlanetInfo`, затем добавить поля в мост.

---

## 6. Срезы G1..Gn

Каждый срез — отдельный коммит-подобный шаг с тестами `generation_tests`;
генератор остаётся чистым, мост подключается в G4.

### G1 — каркас, звёзды, координаты, фракции (наименьший проверяемый)

- **Scope**: `generation.hpp` + `generation.cpp`; `GenerationConfig` с
  дефолтами (73/145/100/20, race 2); внутренний `GalaxyRng` (поток **A** —
  точная формула, поток **B** — заменитель из §2.3); 73 `GeneratedStar` c
  `id = 1..73`, `random_state` через поток **A** (как `TStar.Create`),
  `control_faction = sfCoalition`, `battle = 0`, `custom_faction` пусто;
  координаты внутри `[8, size_x-8]×[5, size_y-8]` с отбраковкой:
  минимум 4 единицы между звёздами, запрет пар `|dx|<7 && |dy|<2`
  (`aGalaxy.pas:6460-6476,6489-6490`). Для G1 без полигонов координаты
  раскладываются по всей карте (равномерно/по сетке с отбраковкой);
  `constellation = -1`.
- **Тесты**: `stars.size() == 73`; id 1-based без пропусков; координаты в
  границах; попарные расстояния ≥ 4 (или документированный допуск);
  нет запрещённых близких пар; `random_state != 0`; повторный вызов с тем же
  seed даёт равный результат, другой seed — другой.
- **Разблокирует**: чистый детерминированный слой; подготавливает поток **A**
  и seed-порядок для G2/G3.

### G2 — созвездия: членство, соседство, видимость

- **Scope**: 20 `GeneratedConstellation` с `id = 1..20`, `center_x/y`
  (8 якорей + скрытое + случайные центры, `aGalaxy.pas:6298-6375`); членство
  по формуле §2.4 шаг 5 (с перераспределением при `I >= 51`); **упрощённое**
  соседство (по общим границам простого разбиения — сетка/Voronoi — или по
  ближайшим центрам) с обязательной симметрией; `visible`/`home_distance_tier`
  либо вычисляются helper'ом `compute_visibility(galaxy, home_star)` после
  выбора дома (в G3), либо принимают `home_star` параметром.
- **Тесты**: `constellations.size() == 20`; каждая звезда имеет индекс в
  `[0,19]`; звёзды 70/71 в последнем; `constellation.stars` содержит звезду и
  обратное соответствие совпадает; `adjacent` симметрично, без self-edge и
  дублей, ссылается только на существующие индексы; `home_distance_tier ∈ 0..3`;
  `visible ⇒ tier == 0`.
- **Разблокирует**: `GalaxySectors`, `StarToCon`, `ConStars`, `ConStar`,
  `ConNear`, `SectorVisible` (после моста G4).
- **Откладывается**: точные контуры, `BuildConstellationStarGraphs`,
  `HideSpecialConstellation`, валидация площадей/самопересечений.

### G3 — планеты: орбиты, владелец, раса, наука, экономика

- **Scope**: для каждой звезды 3..6 планет с исключениями (индекс 2 → 7/0,
  0..4 → 6/3, 70 → 3/10, 71 → 5/11) (`aGalaxy.pas:4582-4591`); владелец/раса
  по индексу созвездия (§2.4 шаг 9); орбита/угол/скорость (`:690-698`);
  government/economy (§2.4 шаги 9); наука + `BoostInventionLevels`/
  `SelectCurrentInvention` (`aPlanet.pas:769-775,3635-3677`); `radius` из
  fallback-шаблонов; `map_diameter` по `ComputeMapDiameter`
  (`aGalaxy.pas:10617-10627`); выбор `home_star`/`home_planet`/`special_star`
  (упрощённо, без `StartInCenter`); имена из `GenerationConfig`; tier/visible
  от домашнего созвездия.
- **Тесты**: число планет по индексам; `orbit_radius` строго возрастает в
  пределах звезды; `orbit_angle_degrees ∈ 0..359`; `|orbital_velocity| ≤ 4.5`;
  `owner ∈ 0..7`, `race ∈ 0..4` (0 для необитаемых); `economy ∈ 0..2`;
  `invention_levels[i] ∈ 1..3`; `map_diameter == Round(last.orbit_radius +
  last.radius + 800) * 2`, иначе `(system_radius+800)*2`; `main_pirate_planet`
  указывает на `is_main_pirate_planet`; домашнее созвездие `tier 0`,
  `visible = true`.
- **Разблокирует**: `FindPlanetByAdvancement`, `PlanetOwner`, `PlanetRace`,
  `PlanetEco`, орбитальные `Dist`/`Angle`, `main_pirate_planet`.
- **Откладывается**: спутники, кольца, товары/население, магазины,
  поверхностный лут, астероиды, `DominatorSeries`, `RefreshDerivedStats`.

### G4 — мост в `ScriptFunState` + слайс/проверка

- **Scope**: `bridge.hpp/.cpp`, `apply_generated_galaxy`; подключение в
  `srhd_vita_slice.cpp` (после загрузки `Lang.dat` —
  `tools/srhd_vita_slice.cpp:508-552`): один раз сгенерировать и применить
  галактику, затем прогнать существующие биндинги/корпус.
- **Тесты**: мост даёт `state.stars.size() == 73`,
  `state.planets.size() == Σ`, `state.constellations.size() == 20`;
  `StarInfo::constellation` и `ConstellationInfo::stars` согласованы в обе
  стороны; `adjacent` разрешается в handle'ы; `state.main_pirate_planet`
  указывает на валидную планету; после моста `GalaxySectors/StarToCon/
  ConStars/ConStar/ConNear/SectorVisible/GalaxyStar` дают ожидаемые значения.
- **Разблокирует**: реальные скриптовые пути вместо host-seeded записей.

### G5+ (реалистично откладывается)

- Точная геометрия `GenerateGalaxyLayout` (лучи, полигоны, `Steps`,
  `ExtractFollowingGroup`, валидация) и `BuildConstellationStarGraphs`.
- `HideSpecialConstellation` (слияние контуров, `RestoreHiddenForm`).
- Реальная реализация Delphi `System.Random` и бит-в-бит карта.
- Полная `TPlanet.InitGenerated` (спутники, кольца, магазины, население,
  товары, лут), астероиды, `DominatorSeries`.
- Фракции доминиаторов/пиратов (`fGameSettings.pas:430-491`, нужны лидеры).
- `RefreshTechLevel`, сериализация тел, float-координаты, `government`/радиусы
  в `ScriptFunState`.

---

## 7. Тесты

Все — в `port/cpp/tests/game/galaxy/generation_tests.cpp` (CTest target
`generation_tests`, регистрация как у `galaxy_tests`, `CMakeLists.txt:332-335`).

1. **Детерминированность (G1..G3)**: `generate_galaxy(123456, cfg)` дважды даёт
   полностью равный `GeneratedGalaxy` (все поля, порядок векторов); другой seed
   — другой результат.
2. **Счётчики (G1/G2/G3)**: `stars.size() == 73`,
   `constellations.size() == 20`; id звёзд/созвездий 1-based без пропусков;
   сумма планет по звёздам == `planets.size()`.
3. **Координаты (G1)**: `x ∈ [8, size_x-8]`, `y ∈ [5, size_y-8]`; попарные
   расстояния ≥ 4; нет пар `|dx| < 7 && |dy| < 2`.
4. **Членство (G2)**: каждая звезда в `[0,19]`; 70/71 в последнем;
   двусторонняя согласованность `stars`/звезда; golden-набор для выбранного
   seed (из-за перераспределения при `I >= 51` нельзя проверять только
   `I mod 18`).
5. **Соседство (G2)**: симметрия `b ∈ a.adjacent ⇔ a ∈ b.adjacent`; нет
   self-edge/дублей; только валидные индексы.
6. **Tier/visible (G3)**: домашнее созвездие tier 0 и visible; все tier ∈ 0..3;
   `visible ⇒ tier == 0`; невидимы созвездия без общей границы с домашним.
7. **Планеты (G3)**: числа по индексам (2→7, 0..4→6, 70→3, 71→5, иначе 3..6);
   орбиты возрастают; угол 0..359; `|velocity| ≤ 4.5`; `owner/race/economy`
   в диапазонах; `invention_levels` 1..3; `map_diameter` по формуле.
8. **Дистанции (G4)**: `star_distances` для каждой звезды содержит 73 записи,
   отсортированы, сам себе 0, `d(a,b) == d(b,a)` (порт уже умеет,
   `script_fun.cpp:659-676`).
9. **Adversarial**: `star_count < 8` или `constellation_count != 20` — либо
   отклонять, либо документировать как упрощённый режим
   (`BuildConstellationPolygonsAndAdjacency` требует ≥ 8 созвездий,
   `aGalaxy.pas:327`).
10. **Мост (G4)**: см. §6/G4; отдельно — мост не падает на пустых
    конфигах (`star_names`/`planet_names`/`constellation_names` пусты →
    синтетические имена).

---

## 8. Риски

1. **Delphi `System.Random` недоступен.** `runtime/System.pas` только
   объявляет `RandSeed/Randomize/RandomRange` (`:61-73`); алгоритма нет.
   Следствие: геометрия (центры, координаты, вариант звезды,
   перераспределение) не бит-в-бит. Митигация: заменитель с тем же порядком
   вызовов, помеченный как divergence (§2.3); тесты — инварианты, не golden.
2. **Большой объём кода.** Точная геометрия (`GenerateGalaxyLayout` +
   `BuildConstellationPolygonsAndAdjacency` + junctions/simplify +
   `HideSpecialConstellation`) — сотни строк плавающей геометрии;
   `GenerateSystemContents` + `InitGenerated` — ~700 строк. Срезы G1..G4
   сознательно обходят большую часть.
3. **Пробелы в конфигах.** `Data.Star`, `StyleStar`, `SE.Planet`, `SE.Sputnik`
   лежат в `Main.dat`, а загрузчиков нет; имена звёзд/планет/созвездий — в
   `Lang.dat`, загрузчиков тоже нет. Без них — только fallback-радиусы/имена.
4. **`int` против `float` координат.** `StarInfo::x/y` — `int32`
   (`script_fun.hpp:583-584`), `TStar.Position` — `Single` (`aGalaxy.pas:620`).
   Субъединичная точность теряется; `ContainsPoint`/`StarDistances` могут
   расходиться. Для биндингов приемлемо, для точной карты — нет.
5. **Save format.** `GalaxyState` хранит только счётчики, тела не
   сериализуются (`include/srhd/game/galaxy/galaxy_state.hpp:62-142`). Нужна
   либо перегенерация по seed, либо новый формат; мост и генератор должны
   учитывать, что источник истины — seed или сохранённые тела.
6. **Дублирование генерации и save.** Если сохранение редактирует тела
   (владельцы, уровни), перегенерация по seed их затрёт. Нужно решить
   приоритет: seed-канон или сохранённые тела.
7. **Хрупкость порядка RNG.** Любой лишний/пропущенный бросок сдвигает поток.
   Нужно документировать каждый бросок и сохранять порядок (73 seed'а звёзд,
   планеты, фоны, имена).
8. **`EquipmentSizeFactors` 1-based.** `array[1..5]`, `[5] = 0.5`,
   `[1] = 2.0` (`aConst.pas:80,1299`). Неверный индекс ломает `FuelRange`
   (`aGalaxy.pas:6453,6483`) и раскладку. `FuelRange` также зависит от
   `FuelTanksBaseSize`/`FuelCapacityByLevel`, которых у порта нет.
9. **`FindConstellationIndexForStar` = `ContainsPoint`.** Владелец/раса
   зависят от геометрии, не от `Star.Constellation`. Без полигонов нужен
   документированный суррогат (индекс членства), иначе расхождение в
   распределении рас.
10. **`HideSpecialConstellation` и tier.** Видимость/tier зависят от домашней
    планеты и общей границы (`fGameSettings.pas:494-501`); при упрощённом
    соседстве `ConNear`/`SectorVisible` будут «похожими», не точными.
11. **SpecialStar — перегенерация Terron.** Порядок «сначала `GenerateSystemContents(False)`,
    потом перегенерация как Terron» (`fGameSettings.pas:230-238`) важен для
    RNG; упрощённый режим его игнорирует — это надо явно пометить.
12. **`RaceId` по умолчанию 0.** Для необитаемых планет наука использует
    `PlanetRaceMarket[0]`; мост не должен «чинить» это значение.

---

## 9. Открытые вопросы

1. Нужна ли бит-в-бит карта (тогда реализуем Delphi `System.Random` и точную
   геометрию) или достаточно детерминированной «похожей» карты?
2. Оставляем ли `StarInfo::x/y` целыми или добавляем float-координаты?
3. Читаем ли `Main.dat` (`Data.Star`, `StyleStar`, `SE.Planet`) на Vita, или
   ограничиваемся `Lang.dat` + fallback-таблицами?
4. Скрытое созвездие id 20 моделируем как обычный элемент (как оригинал) или
   скрываем из `GalaxySectors`?
5. Реализуем ли `HomePlanet`/`SpecialStar`/`StartInCenter` полностью или
   упрощённо в G3?
6. Храним ли радиусы/government/map_diameter в `StarInfo`/`PlanetInfo` (нужно
   расширить записи) или это отдельная модель галактики?
7. Save: перегенерация по seed или сериализация `GeneratedGalaxy`?
8. Откуда брать `FuelTanksBaseSize`/`FuelCapacityByLevel` (какой блок
   equipment config) и включать ли точный `FuelRange` в первый проход?
9. Нужны ли `KellerTargetStar`/`Ship.OrderTarget` сразу, чтобы
   `BuildListOfQuestPossibleLocations` был полностью эквивалентен, или
   ограничиться видимостью/дистанциями/фракциями?
