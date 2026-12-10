# Генерация галактики при старте игры: что нужно порту

Проектировочный документ (read-only исследование; код порта не менялся). Цель —
описать, что должен произвести стартовый проход генерации, чтобы в
`ScriptFunState` появились настоящие звёзды, созвездия и планеты, и какие
биндинги это разблокирует.

Ссылки на Pascal — по `SRHDW-release-2025-10-13/source` (далее `source/...`);
ссылки на порт — по `port/cpp/...`.

## 1. Короткий вывод

Порт уже умеет **хранить** нужные записи, но не умеет их **создавать**:

- `ScriptFunState::stars` и `::planets` есть, но заполняются только тестами и
  точечными вызовами (`AddStar`, `AddPlanet`);
- `StarInfo` имеет `x/y`, `control_faction`, `custom_faction`, `battle`,
  `random_state`, но не имеет членства в созвездии
  (`port/cpp/include/srhd/game/script_fun/script_fun.hpp:571-603`);
- `PlanetInfo` уже имеет `owner`, `race`, `orbit_radius`,
  `orbit_angle_degrees`, `orbital_velocity`, `invention_levels[20]`,
  `economy` (`script_fun.hpp:516-560`), но генерация их не заполняет;
- `ConstellationInfo` в порте отсутствует; его форма уже предложена в
  `docs/holes-constellations-design.md`.
- `galaxy::GalaxyState`/`write_galaxy` сериализуют только заголовок галактики и
  счётчики, без тел звёзд/планет/созвездий
  (`port/cpp/include/srhd/game/galaxy/galaxy_state.hpp:60-81`,
  `port/cpp/src/game/galaxy/galaxy_serialization.cpp:100-142`).

Поэтому для «настоящей» галактики нужен отдельный генератор, который по seed
и таблицам конфигурации выдаёт записи, а adapter копирует их в
`ScriptFunState`. Это разблокирует `GalaxySectors`, `StarToCon`, `ConStars`,
`ConStar`, `SectorVisible`, `ConNear`, делает осмысленным
`BuildListOfQuestPossibleLocations` и наполняет данными
`FindPlanetByAdvancement`.

## 2. Что должно появиться на выходе генерации

### 2.1 Звёзды

Для каждой из `GalaxyStarCount` звёзд (по умолчанию 73):

| Поле | Источник в оригинале | Зачем порту |
|---|---|---|
| `Id` 1-based | `TStar.Id`, `NextStarId` (`aGalaxy.pas:4474-4483`) | `GalaxyStar`, `StarDistances`, save |
| `Name` | `LanguageDataConfig['Star']`, индекс звезды (`aGalaxy.pas:4550-4551`) | `Name`, диалоги |
| `Position.X/Y` (`Single`) | `TStar.Position` (`aGalaxy.pas:622`), генерация `aGalaxy.pas:6458-6459` | `CoordX/CoordY`, `StarDistances` |
| `SystemRadius`, `Radius`, `SafeRadius`, `DamageRadius` | `Star.*`/`Star.Terron` из `GameDataConfig` (`aGalaxy.pas:4575-4580`) | карта, орбиты, бой |
| `ControlFaction` | сначала `sfCoalition` (`aGalaxy.pas:4598`), позже переопределяется (`fGameSettings.pas:459-491`) | `StarOwner`, `ControlledSystems`, `DistToNearestEnemySystem` |
| `CustomFaction` | пусто при генерации | `StarCustomFaction`, `BuildList...` |
| `Battle` | `0` (`aGalaxy.pas:4600`) | `BuildList...` |
| `RandomState` | `TStar.Create`, из `Galaxy.RandomState` (`aGalaxy.pas:4481-4483`) | `FindPlanet`, дальнейшие броски |
| `Constellation` | членство при раскладке (`aGalaxy.pas:7425-7429`) | `StarToCon`, tier/visible |
| `MapDiameter` | `ComputeMapDiameter` (`aGalaxy.pas:10616-10627`) | карта, автоспавн |

### 2.2 Созвездия

`ConstellationCount := 20` жёстко задан в `TGalaxy.Create`
(`aGalaxy.pas:846`); список `Constellations` создаётся при раскладке
(`aGalaxy.pas:6250-6254`).

| Поле | Источник | Зачем |
|---|---|---|
| `Id` 1..20 | `NextConstellationId`, `TConstellation.Create` (`aGalaxy.pas:7094-7099`) | `GalaxySectors` |
| `MapCenter` (`TPointF`) | `GenerateGalaxyLayout` (`aGalaxy.pas:6298-6375`) | геометрия/имя по позиции |
| `Stars` (список) | `AddStar` (`aGalaxy.pas:7425-7429`) | `ConStars`, `ConStar` |
| `AdjacentConstellations` | `BuildConstellationPolygonsAndAdjacency` (`aGalaxy.pas:6211-6222`) | `ConNear` |
| `Visible` | после генерации, по общей границе с домашним созвездием (`fGameSettings.pas:494-501`) | `SectorVisible`, `BuildList...` |
| `HomeDistanceTier` | `InitializeConstellationDistanceTiers` (`aGalaxy.pas:5987-6009`) | сложность/доминирование |
| контуры/полигоны | `OutlineSegments`, `OutlinePolygons` (`aGalaxy.pas:512-574`) | геометрия, `SharesOutlineSegment`, `HideSpecialConstellation` |

Важно: `TConstellation.GetName` берёт имя по **позиции** в
`Galaxy.Constellations`, а не по `Id` (`aGalaxy.pas:7816-7822`). Порядок
создания 1..20 должен сохраняться.

### 2.3 Планеты

Для каждой звезды `TStar.GenerateSystemContents` создаёт от 3 до 6 планет
(фиксированные исключения ниже). Для каждой планеты нужны:

| Поле | Источник | Зачем |
|---|---|---|
| `Id` 1-based | `TPlanet.Create`, из `Galaxy.RandomState` (`aPlanet.pas:255-264`) | `Galaxy.Planets`, save |
| `CurrentStar` | `InitGenerated` (`aPlanet.pas:349`) | `PlanetInfo::star` |
| `Name` | `LanguageDataConfig['PlanetName']` (`fGameSettings.pas:273-300`) | `Name` |
| `OwnerId`, `RaceId` | `InitGenerated` (`aPlanet.pas:547-586`) | `PlanetOwner`, `PlanetRace`, `FindPlanet` |
| `IsCoalitionOwned` | `UpdateOwnerFlags` после `OwnerId` | `PlanetInfo::coalition_owned` |
| `Economy` | бросок по весам (`aPlanet.pas:761-767`) | `PlanetEco`, торговля |
| `Government` | бросок + пороги расы (`aPlanet.pas:753-759`) | UI/события |
| `Orbit.Radius`, `Orbit.AngleDegrees`, `OrbitalVelocity` | `InitGenerated` (`aPlanet.pas:690-699`) | позиция планеты, `Dist/Angle`, travel |
| `Radius`, `GraphicRadius` | шаблон планеты (`aPlanet.pas:615-651`) | орбиты, `ComputeMapDiameter` |
| `InventionLevels[0..19]` | `PlanetInventionInfo` + boost (`aPlanet.pas:769-775`) | `FindPlanetByAdvancement`, наука |
| `ResearchLevelPercent/Step` | броски (`aPlanet.pas:774-775`) | дальнейшее исследование |
| `Population`, `Money`, товары | `InitGenerated` (`aPlanet.pas:767-790`) | экономика (для перечисленных биндингов не обязательно) |
| `IsMainPiratePlanet` | специальный режим 10 (`aPlanet.pas:522-526`) | `main_pirate_planet`, `SectorVisible` |

## 3. Генерация в оригинале

### 3.1 Вход и общий порядок

Новая игра запускается из `TfGameSettings2.StartNewGameGeneration`
(`screens/fGameSettings2.pas:1171-1183`): создаётся
`TThreadCreateNewGame`, затем `TThreadCreateNewGame.Execute`
(`screens/fGameSettings.pas:33+`). Именно `Execute`, а не `GenerateGalaxyLayout`,
является полным проходом создания кампании.

Ключевые стадии `Execute`:

| Stage | Что делает | Ссылка |
|---:|---|---|
| 0 | `Galaxy := TGalaxy.Create`; difficulty/custom rules; необязательный seed | `fGameSettings.pas:70-186` |
| 1 | создаёт `GalaxyStarCount` пустых `TStar` | `fGameSettings.pas:190-193` |
| — | `Galaxy.GenerateGalaxyLayout(PlayerRace)` | `fGameSettings.pas:195` |
| 2–4 | фоновые картинки звёзд, в т.ч. фиксированные индексы 0..4, 70, 71 | `fGameSettings.pas:198-222` |
| 5 | `GenerateSystemContents` для каждой звезды; поиск `HomePlanet` и `SpecialStar` | `fGameSettings.pas:226-270` |
| 6 | `HideSpecialConstellation`, `RefreshTechLevel`, `RebuildStarDistances` | `fGameSettings.pas:326-329` |
| 7 | создание игрока на `HomePlanet` | `fGameSettings.pas:331+` |
| 8–9 | создание лидеров доминиаторов (Terron/Blazer/Keller) и их флотов | `fGameSettings.pas:430-456` |
| 10–11 | перекраска части звёзд в `sfDominators`/`sfPirates` | `fGameSettings.pas:459-491` |
| 12 | текст-квесты, `InitializeConstellationDistanceTiers`, `Visible` | `fGameSettings.pas:494-501` |
| 13 | правка владельцев планет под фракции звёзд, спавн кораблей | `fGameSettings.pas:508-517` |
| 14 | станции/руины у домашней звезды | `fGameSettings.pas:548-553` |
| 15+ | симуляция прогресса рейнджеров, первые ходы, стартовые предметы | `fGameSettings.pas:556+` |

Для перечисленных в задаче биндингов нужны стадии 1–6 и часть 10–12. Полная
симуляция кампании (игрок, флоты, станции, 300 ходов) не нужна.

### 3.2 Seed, два RNG и порядок розыгрышей

Есть **два независимых потока**:

1. `Galaxy.RandomState` — LCG `NextRandomIntRange`:
   `Seed := Seed * 7981 + 567 + Seed div 7981`, затем fallback на
   `Seed*7281+517+Seed div 7181` (`source/core/aMyFunction.pas:201-218`).
   `NextRandomIntRange` сначала двигает seed, потом берёт остаток.
2. Глобальный Delphi `System.Random` через `RandomIntRange`/`System.Random`;
   он не трогает `Galaxy.RandomState` (`aMyFunction.pas:134-140`). В начале
   раскладки он переинициализируется:
   `System.RandSeed := aGalaxy.Galaxy.GenerationSeed` (`aGalaxy.pas:6249`).

Порядок для чистого старта:

1. `TGalaxy.Create`: `Randomize; GenerationSeed := RandomIntRange(100000, MaxInt);
   RandomState := GenerationSeed; ConstellationCount := 20`
   (`aGalaxy.pas:838-846`). Если включены custom rules и задан seed, поток
   перезаписывает `GenerationSeed`/`RandomState` (`fGameSettings.pas:74-78`).
2. Создание 73 звёзд: каждая `TStar.Create` делает
   `GenerationSeed := NextRandomIntRange(100000, MaxInt, Galaxy.RandomState);
   RandomState := GenerationSeed` (`aGalaxy.pas:4481-4483`). То есть до
   раскладки `Galaxy.RandomState` продвигается 73 раза.
3. `GenerateGalaxyLayout`: сбрасывает глобальный `RandSeed`, размещает
   20 созвездий и звёзды. Глобальный RNG используется для центров созвездий,
   координат звёзд и части перераспределения; `Galaxy.RandomState` — для
   `RaceOrder`/перестановок коалиций (`aGalaxy.pas:6275-6297`).
4. Фоновые картинки: `NextRandomIntRange(..., Galaxy.RandomState)`
   (`fGameSettings.pas:210-222`).
5. `GenerateSystemContents` по звёздам в порядке индексов. Внутри:
   - выбор варианта звезды для не-фиксированных систем идёт через
     `RandomIntRange` (глобальный RNG, `aGalaxy.pas:4563`);
   - количество планет/астероидов — через `Star.RandomState`
     (`aGalaxy.pas:4587-4588,4612`);
   - `TPlanet.Create` вытягивает seed планеты из `Galaxy.RandomState`
     (`aPlanet.pas:257-264`);
   - вся `InitGenerated` планеты идёт от `Planet.RandomState` (орбита, владелец,
     экономика, наука, товары).
6. Дальнейшие стадии (игрок, доминиаторы, станции) двигают `Galaxy.RandomState`
   и глобальный RNG дальше; поэтому точная копия полной кампании требует
   повторения и этих стадий, а не только раскладки.

Следствие: **бит-в-бит детерминированной** является вся цепочка при явно
заданном `GenerationSeed`, но только если реализован Delphi `Random` и
воспроизведён порядок всех промежуточных розыгрышей. Ветка
`CustomRules.ChaoticRandom` вообще игнорирует переданный seed и берёт глобальный
`Random` (`aMyFunction.pas:141-151,201-218`), то есть ломает детерминизм.

### 3.3 Раскладка созвездий

`TGalaxy.GenerateGalaxyLayout` (`aGalaxy.pas:6229-6511`):

1. `System.RandSeed := Galaxy.GenerationSeed` (`:6249`).
2. Очищает и создаёт `ConstellationCount` (20) созвездий (`:6250-6254`).
3. Считает минимальную дистанцию и площади:
   `MinimumConstellationDistance := Round(Sqrt(GalaxySizeY*GalaxySizeY /
   ConstellationCount) * 0.75)`, `MinimumArea`/`MaximumArea` от
   `GalaxySizeX*GalaxySizeY/ConstellationCount` (`:6255-6257`).
4. До 1000 попыток строит прямоугольную сетку 5×5 (`:6260-6272`), перемешивает
   `RaceOrder[0..7]` (`:6275-6287`), переставляет коалиционные позиции, пока не
   выполнится `PlayerRace` в `HumanPosition` (`:6288-6297`).
5. Восемь первых созвездий ставятся по фиксированным якорям у краёв/центра
   карты с добавкой `RandomIntRange(0,2)` (`:6298-6330`); двадцатое (скрытое)
   ставится рядом со специальным соседом (`:6331-6339`); созвездия 8..18
   получают случайные центры с отбраковкой по краям, сетке и минимальной
   дистанции, до 100 попыток (`:6341-6375`).
6. `BuildConstellationPolygonsAndAdjacency(WorkingPolygon)` (`:6377`) растит
   контуры и строит соседство (`:6171-6222`):
   - `Step := 3`; каждому созвездию `GenerateBoundaryRaySamples(128)` (`:6174-6180`);
   - первые 8 растут `Steps + 20`, остальные `Steps`, где
     `Steps := Trunc(GalaxySizeY / Sqrt(ConstellationCount) / Step * 0.5) + 1`
     (`:6181-6190`);
   - полигоны извлекаются `ExtractFollowingGroup` (`:6211-6214`);
   - соседство добавляется **в обе стороны** при общей границе
     (`:6215-6222`):
     ```pascal
     if Constellation.SharesOutlineSegment(Other) then begin
       Constellation.AddAdjacentConstellation(Other);
       Other.AddAdjacentConstellation(Constellation);
     end;
     ```
7. Проверяет площадь (`MinimumArea..MaximumArea`), самопересечения, пересечения
   контуров и долю строго осевых связей; при провале — новая попытка
   (`:6388-6411`).

`AddAdjacentConstellation` подавляет дубликаты
(`aGalaxy.pas:7432-7438`), а `SharesOutlineSegment` считает созвездие соседом
самому себе (`aGalaxy.pas:7440-7451`), из-за чего домашнее созвездие обязано
попасть в tier 0.

`HideSpecialConstellation` (`aGalaxy.pas:6515-7069`) находит
`IdToConstellation(20)` (`:6549`), выбирает лучшего соседа по площади контура,
переносит в него контуры скрытого созвездия и оставляет скрытое в списке
(`:7052-7053`). Поэтому `GalaxySectors` по-прежнему возвращает 20 элементов,
а звёзды 70/71 остаются в скрытом созвездии.

### 3.4 Раскладка звёзд и членство

После построения контуров `GenerateGalaxyLayout` размещает звёзды (до 50
попыток, `aGalaxy.pas:6415-6508`):

1. Очищает списки звёзд всех созвездий и обнуляет координаты (`:6416-6424`).
2. Назначает `ConstellationIndex` (`:6427-6449`):
   ```pascal
   if (I = 70) or (I = 71) then ConstellationIndex := Constellations.Count - 1
   else begin
     if I < 65 then ConstellationIndex := I mod 18
     else begin
       ConstellationIndex := 18;
       if I > 68 then ConstellationIndex := I mod (Constellations.Count - 1);
     end;
     if (I > Galaxy.Stars.Count / 1.46) and (System.Random < 0.6) then ...
   end;
   ```
   То есть базовая карта: индексы 0..64 → `I mod 18`, 65..68 → 18,
   69 → `69 mod 19 = 12`, 70/71 → 19 (скрытое). Для `I > ~50` при
   `System.Random < 0.6` созвездие может быть заменено на созвездие с
   наибольшей площадью на звезду (`:6434-6449`).
3. `Constellation.AddStar(Star)` добавляет звезду в список и пишет обратную
   ссылку `Star.Constellation := Self` (`aGalaxy.pas:7425-7429`).
4. Координаты: `Star.Position.X/Y` тянутся глобальным `RandomIntRange` внутри
   `OutlineBounds` (`aGalaxy.pas:6458-6459`), затем отбраковка:
   - отступы от края карты: X 8..`GalaxySizeX-8`, Y 5..`GalaxySizeY-8`;
   - точка должна лежать в полигоне созвездия (`Constellation.ContainsPoint`);
   - не ближе к контуру (`IsPointNearOutline`);
   - минимум 4 единицы до уже размещённых звёзд;
   - обычно не дальше `FuelRange` от предыдущих (для связности), либо после
     20 попыток допускается `MinimumStarDistance`;
   - `MinimumStarDistance := Round(Sqrt(Constellation.GetOutlineArea /
     (Stars.Count div Constellations.Count)) * 0.5)`;
   - `FuelRange := CalculateGeneratedFuelCapacity(
     Round(FuelTanksBaseSize * EquipmentSizeFactors[5]), 1)`
     (`aGalaxy.pas:6450-6478`).
5. Проверка связности: запрещены пары с `Abs(dx) < 7` и `Abs(dy) < 2`; нужно
   не менее 3 прыжков в пределах `FuelRange`; затем
   `BuildConstellationStarGraphs` (`aGalaxy.pas:6480-6508`).

Важно: `FuelTanksBaseSize`, `FuelCapacityByLevel` и `EquipmentSizeFactors[5]`
приходят из конфигурации оборудования (см. §3.7). Без неё `FuelRange` точно не
воспроизводится.

### 3.5 Содержимое систем: звёзды → планеты

`TStar.GenerateSystemContents` (`aGalaxy.pas:4542-4637`):

- имя: `NameIndex := Galaxy.Stars.IndexOf(Self) mod
  LanguageDataConfig.GetBlock('Star').GetParamCount` (`:4550-4551`);
- определение звезды: `Star.Terron`, `Star.04` для индекса 2, иначе взвешенный
  выбор по `StyleStar`/`Star` (`:4552-4574`);
- `Radius`, `SafeRadius`, `DamageRadius`, `SystemRadius` из блока (`:4575-4580`);
- количество планет (`:4582-4591`):

| Индекс звезды | `TotalPlanets` | `InhabitedCountOrSpecialMode` |
|---:|---:|---:|
| 2 | 7 | 0 (Solar) |
| 0, 1, 3, 4 | 6 | 3 |
| 70 | 3 | 10 (главная пиратская планета) |
| 71 | 5 | 11 (пиратская) |
| остальные | `NextRandomIntRange(3,6,RandomState)` | `Round(TotalPlanets div 2 + NextRandomIntRange(0,1,RandomState))`, затем cap `2*Total/3` и `<=3` |

- каждая планета: `TPlanet.Create`, `InitGenerated(Self, TotalPlanets,
  Inhabited)`, добавление в `Star.Planets` и `Galaxy.Planets`
  (`:4592-4597`);
- `ControlFaction := sfCoalition`, `Battle := 0`, случайная
  `DominatorSeries`, астероиды, `RefreshMapDiameterAndStats` (`:4598-4636`).

`TPlanet.InitGenerated` (`aPlanet.pas:311-1000`):

- для `InhabitedCountOrSpecialMode = 0` — Solar-ветка: фиксированные орбиты и
  владельцы по номеру планеты (`:349-520`);
- иначе владелец/раса по индексу созвездия, **не** по `Id` (`:547-565`):

| Индексы созвездий | Раса/владелец |
|---|---|
| 0, 6 | Maloc |
| 1, 5 | Peleng |
| 2, 7 | Human |
| 3, 8 | Feyan |
| 4, 9 | Gaal |
| иначе | случайно 0..4 |

  затем возможна балансировка на наименее представленную расу (`:568-586`);
- орбита: первая планета `Radius + Star.SystemRadius + 350`, следующие
  `PreviousOrbit.Radius + PreviousRadius + Radius + 200 +
  Round(200 - RemapClamped(Star.Planets.Count,1,6,0,200))` (`:690-696`);
- `Orbit.AngleDegrees := NextRandomIntRange(0,359,RandomState)`;
  `OrbitalVelocity := (NextRandomIntRange(0,1,RandomState)*2 - 1) *
  (4.5 - Star.Planets.Count/2)` (`:697-699`);
- `Government` — случайное 0..4, затем пороги
  `PlanetRaceMarket[RaceId].GovernmentRollThresholds` (`:753-759`);
- `Economy` — бросок по весам. При выключенных custom rules веса равны 1/1/1:
  `GetAgriculturalPlanetWeight` и т.д. (`aGalaxy.pas:9937-9965`). В самой
  `InitGenerated` второй порог ошибочно снова использует
  `AgriculturalPlanetWeight` (`aPlanet.pas:761-767`) — это надо повторить
  буквально, если нужна совместимость;
- наука (`:769-775`):
  ```pascal
  for Invention := 0 to 19 do InventionLevels[Invention] := PlanetInventionInfo[Invention].InitialLevel;
  CurrentInvention := 0;
  CurrentInventionPoints := 0;
  ResearchLevelPercent := 30;
  BoostInventionLevels(aConst.PlanetRaceMarket[RaceId].InitialInventionBoostCount);
  ResearchLevelPercent := NextRandomIntRange(20, 40, RandomState);
  ResearchLevelStep := NextRandomIntRange(5, 10, RandomState);
  ```
  `PlanetInventionInfo` — все `InitialLevel = 1`, `RequiredMainTechLevel`
  1..8 (`aConst.pas:1301-1321`); `InitialInventionBoostCount` — 5..9 по расе
  (`aConst.pas:878-950`). `BoostInventionLevels` двигает текущий трек и вызывает
  `SelectCurrentInvention`, который тратит броски `NextRandomIntRange(0,19,
  RandomState)` (`aPlanet.pas:3635-3680`). При стартовом
  `ResearchLevelPercent = 30` условие `30 > Round(level*12.5)` разрешает
  выбрать трек уровня 1 или 2 (уровень 3 уже не проходит), а сам
  `BoostInventionLevels` инкрементирует выбранный трек, поэтому стартовые
  уровни после boost — 1..3 (при отсутствии внешних модификаторов).

`ComputeMapDiameter` (`aGalaxy.pas:10616-10627`):

```pascal
if Planets.Count > 0 then begin
  Planet := TPlanets[Planets.Count - 1];
  Result := Round(Planet.Orbit.Radius + Planet.Radius + 800) * 2;
end else Result := (SystemRadius + 800) * 2;
```

`TGalaxy.RebuildStarDistances` (`aGalaxy.pas:2639-2647`) вызывает
`TStar.RebuildStarDistances` (`aGalaxy.pas:11061-11084`): для каждой звезды
строится массив всех звёзд с `Round(PointDistance)`, сортировка по возрастанию.
Порт уже повторяет это в `star_distances` (`script_fun.cpp:646-663`), но по
целым `StarInfo::x/y`.

### 3.6 Соседство, видимость и домашний tier

После `HideSpecialConstellation` и создания игрока:

- `InitializeConstellationDistanceTiers` (`aGalaxy.pas:5987-6009`):
  домашнее созвездие и все, кто делит с ним контур, получают tier 0; остальные
  — 3; двумя проходами соседи tier 0/1 получают 1/2; созвездия лидеров
  доминиаторов принудительно 3. Требует `GetPlayer.HomePlanet`.
- Видимость (`fGameSettings.pas:494-501`): `Visible := True` только у созвездий,
  `SharesOutlineSegment(GetPlayer.HomePlanet.CurrentStar.Constellation)`.
- `SectorVisible` читает/пишет `TConstellation.Visible`; при установке 1 у
  главной пиратской планеты вызывает `RestoreHiddenForm` (**геометрию** можно
  отложить) (`aScriptFun.pas:8853-8870`).
- `TStar.IsConstellationVisible` — просто `Constellation.Visible`
  (`aGalaxy.pas:10996-11001`).

### 3.7 Внешние данные, без которых нет точной генерации

В `source/` **нет** самих таблиц данных; они лежат в `CFG/<lang>/Lang.dat` и
`CFG/Main.dat` (блок `Data`):

| Данные | Где читаются | Что задают |
|---|---|---|
| `Constellations.GalaxyCountStars`, `GalaxySizeX`, `GalaxySizeY` | `aConst.pas:1550-1559` | 73, 145, 100 |
| `Data.Star.*`, `Data.Star.Terron`, `Data.Star.04`, `Data.StyleStar` | `aGalaxy.pas:4552-4580` | радиусы звезды, safe/damage radius, варианты |
| `Star` (список имён) | `aGalaxy.pas:4550-4551` | имена звёзд |
| `PlanetName` | `fGameSettings.pas:273-300` | имена планет |
| `Data.SE.Planet` | `Globals.pas:945-972` | `Radius`, `Style` шаблонов планет |
| `Data.SE.Sputnik` | `aPlanet.pas:452-453,703` | спутники |
| `Constellations.Name.*` | `aGalaxy.pas:7816-7822` | имена созвездий |
| equipment config (`AverageSize`, fuel capacity) | `aConst.pas:2440`, `aItem.pas:2510-2512` | `FuelTanksBaseSize`, `FuelRange` |

Жёстко в исходнике (можно перенести как константы): `ConstellationCount = 20`,
`PlanetInventionInfo`, `PlanetRaceMarket`, `EquipmentSizeFactors`,
`GeneratedSatelliteBaseRadius = 13`, `MaximumSatelliteTemplateRadius = 60`
(`GlobalsV.pas:233-234`).

## 4. Предлагаемый модуль

### 4.1 Файлы и сборка

Рекомендуется отдельный чистый модуль, не трогающий `script_fun`:

```
port/cpp/include/srhd/game/galaxy/generation.hpp
port/cpp/src/game/galaxy/generation.cpp
port/cpp/tests/game/galaxy/generation_tests.cpp
```

Его можно добавить в существующий target `srhd_game_galaxy`
(`port/cpp/CMakeLists.txt:70-77`) или вынести в
`srhd_game_galaxy_generation`. Чистая часть зависит только от стандартной
библиотеки; загрузчик конфигурации можно сделать отдельным слоем поверх
`srhd_resources`.

### 4.2 API

```cpp
namespace srhd::game::galaxy {

struct StarTemplate {
  std::u16string name;          // Star config
  std::int32_t radius = 0;      // Star.Radius
  float safe_radius = 0.0f;
  float damage_radius = 0.0f;
  std::int32_t system_radius = 0;
};

struct PlanetTemplate {
  std::int32_t radius = 0;
  std::uint8_t style = 0;       // SE.Planet.Style
};

struct InventionTrack {
  std::uint8_t initial_level = 1;          // PlanetInventionInfo[i].InitialLevel
  std::uint8_t required_main_tech = 1;     // RequiredMainTechLevel
};

struct RaceMarket {
  std::uint8_t initial_invention_boost = 5; // PlanetRaceMarket[r].InitialInventionBoostCount
  std::array<std::uint8_t, 5> government_roll_thresholds{}; // aConst
};

struct GenerationConfig {
  std::uint32_t star_count = 73;      // Constellations.GalaxyCountStars
  std::int32_t size_x = 145;          // Constellations.GalaxySizeX
  std::int32_t size_y = 100;          // Constellations.GalaxySizeY
  std::uint8_t constellation_count = 20;
  std::uint8_t player_race = 2;       // oiHuman
  bool chaotic_random = false;

  std::vector<StarTemplate> star_templates;    // Star / Star.Terron
  std::vector<PlanetTemplate> planet_templates;// SE.Planet
  std::vector<std::u16string> star_names;      // Lang.dat Star
  std::array<std::vector<std::u16string>, 8> planet_names; // PlanetName by owner
  std::vector<std::u16string> constellation_names;         // Constellations.Name

  std::array<InventionTrack, 20> invention_tracks{};
  std::array<RaceMarket, 5> race_market{};  // PlanetRaceMarket[0..4]
  std::array<float, 5> equipment_size_factors{2.0f, 1.5f, 1.0f, 0.7f, 0.5f};
  int fuel_tank_base_size = 0;              // equipment config
  std::array<std::uint8_t, 9> fuel_capacity_by_level{}; // equipment config
  int agricultural_weight = 1;
  int mixed_weight = 1;
  int industrial_weight = 1;
};

struct GeneratedStar {
  std::uint32_t id = 0;              // 1-based, NextStarId order
  std::u16string name;
  float x = 0.0f;                    // TStar.Position, Single
  float y = 0.0f;
  std::int32_t system_radius = 0;
  std::int32_t radius = 0;
  float safe_radius = 0.0f;
  float damage_radius = 0.0f;
  std::int32_t map_diameter = 0;
  std::int32_t control_faction = 0;  // sfCoalition initially
  std::u16string custom_faction;
  std::int32_t battle = 0;
  std::uint32_t random_state = 0;
  int constellation = -1;            // index into constellations, -1 = none
};

struct GeneratedPlanet {
  std::uint32_t id = 0;              // 1-based, creation order
  int star = -1;                     // index into stars
  std::u16string name;
  float orbit_radius = 0.0f;
  float orbit_angle_degrees = 0.0f;
  float orbital_velocity = 0.0f;
  std::int32_t radius = 0;
  std::uint8_t owner = 6;            // oiUninhabited
  std::uint8_t race = 0;
  std::uint8_t government = 0;
  std::uint8_t economy = 0;          // TPlanetEconomy
  std::array<std::uint8_t, 20> invention_levels{};
  std::uint8_t research_level_percent = 0;
  std::uint8_t research_level_step = 0;
  bool is_main_pirate_planet = false;
};

struct GeneratedConstellation {
  std::uint32_t id = 0;              // 1..20
  float center_x = 0.0f;             // TConstellation.MapCenter
  float center_y = 0.0f;
  bool visible = false;
  std::uint8_t home_distance_tier = 3;
  std::vector<int> stars;            // indices into stars, order of AddStar
  std::vector<int> adjacent;         // indices into constellations, symmetric
};

struct GeneratedGalaxy {
  std::uint32_t generation_seed = 0;
  std::vector<GeneratedStar> stars;
  std::vector<GeneratedPlanet> planets;
  std::vector<GeneratedConstellation> constellations;
  int home_star = -1;
  int home_planet = -1;
  int main_pirate_planet = -1;
};

GeneratedGalaxy generate_galaxy(std::uint32_t seed,
                                const GenerationConfig& config);

} // namespace srhd::game::galaxy
```

Требования к функции:

- **чистая**: никаких глобальных RNG, статических состояний и обращений к
  `ScriptFunState`;
- детерминированная: `generate_galaxy(s, c)` дважды даёт одинаковый
  `GeneratedGalaxy`;
- не создаёт handle'ов и `ScriptObject` — это работа adapter'а;
- хранит float-координаты, чтобы adapter сам решил, округлять ли их в
  `StarInfo::x/y` или добавить float-поля позже.

### 4.3 Фазы внутри `generate_galaxy`

1. `init_rng(seed)`: `galaxy_random_state = seed`, `system_random_state = seed`.
2. Создать `star_count` звёзд с `id = 1..N`; каждой выдать
   `random_state = next_int_range(100000, MaxInt, galaxy_random_state)`.
3. Создать 20 созвездий с `id = 1..20`, построить/упростить области, заполнить
   `adjacent` симметрично.
4. Разложить звёзды: назначить `constellation` по правилам §3.4, разместить
   координаты, проверить минимальные дистанции и связность.
5. Для каждой звезды в порядке индексов сгенерировать планеты по правилам
   §3.5 (с фиксированными исключениями 0..4, 70, 71).
6. Назначить `home_star`/`home_planet` (первая планета гонки `player_race`,
   как в `fGameSettings.pas:239-247`; упрощённый режим может игнорировать
   `CustomRules.StartInCenter`, `fGameSettings.pas:302-324`), заполнить
   `home_distance_tier` и `visible` от домашнего созвездия.
7. Посчитать `map_diameter` для каждой звезды.
8. Вернуть `GeneratedGalaxy`.

### 4.4 Что берётся из конфига, а что можно захардкодить

| Данные | Источник | Обязательность |
|---|---|---|
| `star_count`, `size_x/y`, `constellation_count` | Lang.dat + `aGalaxy.pas:846` | обязательны для совпадения карты |
| `StarTemplate`, `PlanetTemplate` | Main.dat `Data.Star`, `SE.Planet` | нужны радиусы/орбиты; без них — fallback |
| имена звёзд/планет/созвездий | Lang.dat | не влияют на биндинги, но нужны для `Name` |
| `PlanetInventionInfo`, `PlanetRaceMarket`, `EquipmentSizeFactors` | `aConst.pas` | можно перенести константами |
| `FuelTanksBaseSize`, `FuelCapacityByLevel` | equipment config | влияют на `FuelRange` и раскладку |
| `GovernmentRollThresholds`, веса экономик | `aConst.pas`/custom rules | влияют на `Government`/`Economy` |

## 5. Как это потребляет `script_fun`

Сначала нужен слой, предложенный в `docs/holes-constellations-design.md`:

- `ConstellationInfo { id, handle, visible, name, stars, adjacent,
  home_distance_tier }`;
- `StarInfo::constellation` (handle, 0 = nil);
- `ScriptFunState::constellations`;
- `ScriptObjectKind::kConstellation` и `AddConstellation` /
  `AssignStarToConstellation`.

Затем adapter (можно в отдельном `galaxy_bridge.cpp`, чтобы генератор не
зависел от `script_fun`):

1. Очистить `state.stars`, `state.planets`, `state.constellations`,
   `state.objects` (и связанные `next_*_id`), как при старте новой игры.
2. Для каждого `GeneratedStar` вызвать `AddStar(name, Round(x), Round(y))` или
   эквивалент, затем выставить `id`, `random_state`, `control_faction`,
   `custom_faction`, `battle`, `constellation` (handle).
   `Round` — `delphi_round` (round-half-even), как в
   `script_fun.cpp:519-524`.
3. Для каждого `GeneratedPlanet` вызвать `AddPlanet(name)`, затем заполнить
   `star` (handle), `owner`, `race`, `coalition_owned`, `economy`,
   `invention_levels`, `orbit_radius`, `orbit_angle_degrees`,
   `orbital_velocity`. `AddPlanet` уже выставляет `galaxy_id` по
   `next_planet_id` (`script_fun.cpp:2176-2197`), поэтому порядок планет
   должен совпадать с порядком создания в оригинале.
4. Для каждого `GeneratedConstellation` добавить `ConstellationInfo` с
   `id`, `visible`, `home_distance_tier`, преобразовать индексы звёзд и
   соседей в handle'ы; заполнить `StarInfo::constellation` и
   `ConstellationInfo::stars`/`adjacent` в обе стороны.
5. Выставить `state.main_pirate_planet` (handle планеты с
   `is_main_pirate_planet`), `state.player_race`, `state.galaxy_tech_level`
   (если считается) и текущее состояние RNG, если adapter его переносит.

### Что разблокируется

| Биндинг/путь | Что даёт генерация | Остаточные требования |
|---|---|---|
| `GalaxySectors` (`aScriptFun.pas:8794-8807`) | 20 `ConstellationInfo` | — |
| `StarToCon` (`:1698-1704`) | `StarInfo::constellation` | — |
| `ConStars`/`ConStar` (`:1733-1760`) | `ConstellationInfo::stars` + handles | — |
| `SectorVisible` (`:8853-8870`) | `visible`, membership | `RestoreHiddenForm` можно no-op |
| `ConNear` (`:1706-1731`) | симметричный `adjacent` | — |
| `BuildListOfQuestPossibleLocations` (`:10005-10060`) | `battle=0`, `custom_faction=""`, `ControlFaction`, `IsConstellationVisible`, `StarDistances` | `KellerTargetStar` (в порте отсутствует) и `OrderTarget` для последних фильтров |
| `FindPlanetByAdvancement` (`aScriptFun.pas:11587+`) | ненулевые `invention_levels`, `owner`, `economy` | `PlanetInfo` уже готов (`script_fun.cpp:4088-4135`) |
| `StarNearbyStars`, `DistToNearestEnemySystem`, `ControlledSystems` | настоящие координаты/фракции | — |
| `StarOwner`, `StarCustomFaction` | `control_faction`/`custom_faction` | — |
| орбитальные `Dist`/`Angle`, travel | `orbit_radius`/`orbit_angle` | точность координат (см. §8) |

`BuildListOfQuestPossibleLocations` разблокируется **не полностью**: он также
проверяет `Galaxy.KellerTargetStar <> Candidate` и наличие
`TShip.OrderTarget` у доминиаторских кораблей. Генерация даёт видимость,
дистанции, фракции и `Battle = 0`, но эти два поля надо добавлять отдельно.

## 6. Тестовый план

Тесты — `port/cpp/tests/game/galaxy/generation_tests.cpp`, CTest target
`generation_tests`.

1. **Детерминированность**: `generate_galaxy(123456, cfg)` дважды даёт
   полностью равные `GeneratedGalaxy` (все поля, порядок векторов); другой seed
   даёт другой результат.
2. **Счётчики**: `stars.size() == cfg.star_count` (73),
   `constellations.size() == 20`, id звёзд и созвездий 1-based и без пропусков.
3. **Членство**:
   - каждая звезда имеет `constellation` в `[0,19]`;
   - звёзды 70 и 71 в последнем (скрытом) созвездии;
   - для каждой звезды `constellation.stars` содержит её индекс, и обратное
     соответствие совпадает;
   - зафиксировать golden-карту для выбранного seed (из-за ветки
     перераспределения при `I > ~50` нельзя проверять только `I mod 18`).
4. **Соседство**: для каждого `a` из `b.adjacent` выполняется `b` из
   `a.adjacent`; нет self-edge и дубликатов; `adjacent` ссылается только на
   существующие индексы.
5. **Tier/visible**: домашнее созвездие имеет tier 0 и `visible = true`;
   tier всех созвездий 0..3; `visible` не выставлен у созвездий, не делящих
   границу с домашним; `visible => tier == 0`.
6. **Дистанции**: `star_distances` (или будущий `RebuildStarDistances`) для
   каждой звезды содержит все 73 записи, отсортирован по возрастанию,
   сам себе — 0, `d(a,b) == d(b,a)`.
7. **Планеты**:
   - количество на звезду: индекс 2 → 7, 0/1/3/4 → 6, 70 → 3, 71 → 5,
     остальные 3..6;
   - `orbit_radius` строго возрастает в пределах звезды;
   - `orbit_angle_degrees` в 0..359; `|orbital_velocity| <= 4.5`;
   - `owner` в 0..7, `race` в 0..4 (или 0 для необитаемых), `economy` 0..2;
   - `invention_levels[i]` в 1..3 для стартовой генерации;
   - `map_diameter == Round(last_orbit_radius + last_radius + 800) * 2`,
     иначе `(system_radius + 800) * 2`.
8. **Adversarial**: `star_count < 8` или `constellation_count != 20` должны
   либо отклоняться, либо явно документироваться как упрощённый режим
   (`BuildConstellationPolygonsAndAdjacency` требует минимум 8 созвездий,
   `aGalaxy.pas:327`).

## 7. Интеграционный чек-лист

1. Чистый генератор + тесты; без `script_fun` и без загрузки конфигов
   (fallback-таблицы).
2. Загрузчик `GenerationConfig` из `Lang.dat`/`Main.dat` (или временные
   встроенные таблицы) — отдельным слоем.
3. `ConstellationInfo`, `StarInfo::constellation`, `kConstellation`,
   `AddConstellation`/`AssignStarToConstellation` по
   `docs/holes-constellations-design.md`.
4. Adapter `apply_generated_galaxy(const GeneratedGalaxy&, ScriptFunState&)`.
5. Биндинги созвездий: `GalaxySectors`, `StarToCon`, `ConStars`, `ConStar`,
   `SectorVisible`, `ConNear`; `SectorVisible` без `RestoreHiddenForm`.
6. Тест на `BuildListOfQuestPossibleLocations` поверх сгенерированной
   галактики; отметить отсутствие `KellerTargetStar`/`OrderTarget`.
7. Тест `FindPlanetByAdvancement` на ненулевых уровнях.
8. Подключение к host/slice: сгенерировать галактику при старте, заполнить
   `ScriptFunState`, прогнать корпус/слайс; только после зелёных тестов.
9. Save/load: либо генерировать заново по seed при загрузке, либо добавить
   сериализацию `GeneratedGalaxy`/`ConstellationInfo`; текущий
   `write_galaxy` тела не хранит.

## 8. Известные сложности и реалистичная рекомендация

### Сложности

1. **Внешние таблицы отсутствуют в исходниках.** `Star`, `StyleStar`,
   `SE.Planet`, `SE.Sputnik`, `PlanetName`, `Constellations.*` лежат в
   `CFG/*/Lang.dat` и `CFG/Main.dat`. Без них нельзя получить оригинальные
   радиусы, имена и шаблоны; нужен либо загрузчик этих файлов, либо явные
   fallback-таблицы.
2. **Delphi `System.Random` не реализован в порте.** `core::random_int_range` и
   `simulation::detail::next_int_range` повторяют seeded/`NextRandomIntRange`
   ветки, но не глобальный `Random` с `System.RandSeed`.
   `System.Random`/`RandSeed` в предоставленном `source/runtime/System.pas`
   только объявлены. Бит-в-бит раскладка требует реализации DCC32 RNG или
   отказа от точного совпадения.
3. **Объём геометрии.** `GenerateGalaxyLayout` + `BuildConstellationPolygonsAndAdjacency`
   + `BuildConstellationOutlineJunctions` + `SimplifyConstellationOutline` +
   `HideSpecialConstellation` — сотни строк с плавающей геометрией и
   отбраковкой. Для биндингов достаточно упрощённого разбиения и графа
   соседства, но `ConNear`/`Visible` тогда будут «похожими», а не точными.
4. **Полный `TStar.GenerateSystemContents` + `TPlanet.InitGenerated`** — ещё
   около 700 строк: шаблоны планет, спутники, кольца, магазины, население,
   товары, поверхностный лут. Для перечисленных биндингов нужна только часть
   (владелец/раса/экономика/орбита/наука), но порядок бросков в оригинале
   зависит и от пропущенных частей.
5. **Специальные системы.** Индекс 2 — Solar, 0/1/3/4 — фиксированные
   коалиционные, 70/71 — пиратские, `SpecialStar` (Terron) выбирается как
   самая дальняя звезда от дома. Полная копия требует и этой логики.
6. **Фракции доминиаторов/пиратов** зависят от созданных лидеров
   (Terron/Blazer/Keller), их `StarDistances` и сложности
   (`fGameSettings.pas:430-491`). Без симуляции лидеров раскладка фракций
   будет приближённой.
7. **`StarInfo::x/y` — int, а `TStar.Position` — Single.** Порт теряет
   субъединичную точность; `StarDistances` и проверки попадания в полигон
   могут расходиться с оригиналом. Для биндингов это приемлемо, для точной
   карты — нет.
8. **Save format.** `GalaxyState` хранит только счётчики; `ConstellationInfo`
   и тела звёзд/планет не сериализуются. Если галактика должна
   восстанавливаться из save, нужен новый формат или повторная генерация по
   seed.
9. **Остаточные зависимости `BuildList...`.** `KellerTargetStar` и
   `Ship.OrderTarget` всё ещё отсутствуют; генерация их не создаёт.

### Минимальный и полный варианты

**Минимальный (рекомендуется первым):**

- новый `generation.{hpp,cpp}` с собственным детерминированным RNG;
- 73 звезды, 20 созвездий, 3–6 планет на звезду (с исключениями);
- раскладка: упрощённое разбиение карты (сетка/Вороной/жадное размещение) и
  граф соседства по общим границам или по ближайшим центрам;
- tier/visible от домашнего созвездия;
- орбиты/владелец/раса/экономика/наука по формулам §3.5;
- fallback-таблицы вместо `CFG`;
- adapter в `ScriptFunState` + биндинги созвездий.

Это даёт правдоподобную, воспроизводимую галактику и разблокирует все
перечисленные биндинги, хотя карта не будет совпадать с оригиналом
бит-в-бит.

**Полный:**

- точный порт `GenerateGalaxyLayout` со всей геометрией, `HideSpecialConstellation`,
  `InitializeConstellationDistanceTiers`;
- реализация Delphi `Random` и воспроизведение порядка всех розыгрышей;
- загрузка `Lang.dat`/`Main.dat` (`Star`, `StyleStar`, `SE.Planet`,
  `SE.Sputnik`, `PlanetName`, `Constellations.*`);
- точный `TStar.GenerateSystemContents` и `TPlanet.InitGenerated`;
- специальные системы, лидеры доминиаторов, фракции, `HomePlanet`, `SpecialStar`;
- сериализация сгенерированных данных.

Это большой объём; делать его имеет смысл только после того, как минимальный
вариант закроет биндинги и корпусные тесты.

## 9. Открытые вопросы

1. Всегда ли в целевом конфиге `GalaxyCountStars = 73` и `GalaxySize = 145×100`,
   или порт должен читать `Lang.dat`? От этого зависят все счётчики и тесты.
2. Есть ли в порте доступ к `CFG/Main.dat`/`Lang.dat` через существующий
   `resource_store`, или нужен отдельный загрузчик?
3. Нужна ли бит-в-бит совместимость раскладки, или достаточно
   детерминированной «похожей» карты? Это решает, реализовывать ли Delphi
   `Random` и точную геометрию.
4. Оставляем ли `StarInfo::x/y` целыми или добавляем float-координаты для
   точных дистанций и попадания в полигоны?
5. Моделируем ли скрытое созвездие id 20 как обычный элемент
   `Constellations` (как в оригинале), или скрываем его из `GalaxySectors`?
   Оригинал оставляет его в списке.
6. Включать ли в генератор выбор `HomePlanet`/`SpecialStar` и специальные
   системы (Solar, Terron, 70/71), или считать это отдельной кампанийной
   стадией?
7. Добавлять ли `KellerTargetStar` и `Ship.OrderTarget` сразу, чтобы
   `BuildListOfQuestPossibleLocations` был полностью эквивалентен, или
   ограничиться видимостью/дистанциями?
8. Нужна ли сериализация сгенерированной галактики, или при загрузке всегда
   можно перегенерировать её по `GenerationSeed`?
